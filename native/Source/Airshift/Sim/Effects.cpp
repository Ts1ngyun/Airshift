// Airshift | portable flight effects, shared by the native and UE renderers.
// Read-only game inputs. The same interpolated shot produces its nose, tail and light.
#include "Effects.h"
#include "LaunchData.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace air {
namespace fx {
namespace mesh {
#include "RoundDimensions.inl"
}

constexpr Vec3 up{0,0,1};
constexpr Vec3 wingTip(int side) {return {-3.14,side ? 5.31 : -5.31,-.035};}
constexpr double exposure=.04; // Bullet trail modules, seconds. Never caps flight time.

bool shell(Weapon w) {
    return w==Weapon::Tank || w==Weapon::LightTank || w==Weapon::Hauler;
}
// Local metre landmarks from the actual Viewer meshes. See
// Reports/effects/sources.py for an independent mesh readback.
struct Mount {Vec3 turret, barrel, tip;};
const Mount* socket(Weapon weapon) {
    static constexpr Mount aa{{-1.55979,-.01734,-.94660},{-1.14866,-.00834,-.18782},
                               {1.60253,-.00726,-.12517}};
    static constexpr Mount tank{{-1.70218,.00061,-.53514},{-.13126,0.,-.09123},
                                 {6.19,-.01273,-.11801}};
    static constexpr Mount lightTank{{-1.18599,-.00485,-.91217},{-.12619,0.,-.44956},
                                      {4.94,.00320,-.52892}};
    static constexpr Mount hauler{{-1.99891,-.01327,1.47341},{-1.43964,-.00172,2.44615},
                                   {2.58983,-.00586,2.24629}};
    switch(weapon) {
        case Weapon::AA20: case Weapon::AA30: return &aa;
        case Weapon::Tank: return &tank;
        case Weapon::LightTank: return &lightTank;
        case Weapon::Hauler: return &hauler;
        default: return nullptr;
    }
}
Transform bore(const Mount& m,Vec3 chassis,Quat frame,Vec3 target) {
    const Vec3 delta=frame.conj().rotate(target-chassis)-m.turret;
    const double pitch=clamp(std::atan2(delta.z,std::hypot(delta.x,delta.y)),-.14,1.42);
    const Quat az=Quat::euler(std::atan2(delta.y,delta.x),0.,0.);
    const Quat elevation=Quat::euler(0.,pitch,0.);
    const Vec3 local=m.barrel+elevation.rotate(m.tip-m.barrel);
    const Vec3 muzzle=m.turret+az.rotate(local-m.turret);
    return {chassis+frame.rotate(muzzle),(frame*az*elevation).unit()};
}
double illustration(Weapon w) {
    // World-space mesh length stays fixed, even nose-on. For normalized
    // substitute meshes these are presentation fits, not launch data.
    switch(w) {
        case Weapon::Stinger: return 1.49;
        case Weapon::AARadar: return 2.83;
        case Weapon::JetRadar: return 3.18;
        case Weapon::JetAir: case Weapon::AirMissile: return 2.67;
        case Weapon::Javelin: return mesh::javelinLength;
        case Weapon::AAPair: return 2.24;
        case Weapon::AT4: case Weapon::LaserAT4: return .91;
        case Weapon::Infantry: return mesh::rocketLength*.8;
        case Weapon::Vehicle: return mesh::rocketLength;
        case Weapon::Rocket70: return mesh::rocketLength*.94;
        case Weapon::Wire: case Weapon::FootWire: return mesh::wireLength*launch::wireScale;
        default: return 1.84;
    }
}
struct Tracer {
    std::uint32_t edge;
    double radius, coreLength, flash, power;
};
Tracer style(Weapon w) {
    switch(w) {
        case Weapon::MG762: return {0xffec9e,.070,10,.025,.52};
        case Weapon::Cannon20: return {0xffb054,.099,11,.030,.76};
        case Weapon::Cannon25: return {0xffdd8a,.116,14,.034,.92};
        case Weapon::Cannon30: return {0xff9439,.143,12,.040,1.08};
        case Weapon::AA20: return {0xffcf71,.092,8.1,.03,.83};
        case Weapon::AA30: return {0xffbe48,.162,14,.045,1.32};
        case Weapon::Runner20: return {0xff8139,.131,9,.030,1.02};
        case Weapon::Tank: return {0xffdc90,.119,21,.046,1.58};
        case Weapon::LightTank: return {0xff712a,.171,11,.045,1.44};
        case Weapon::Hauler: return {0xffac44,.122,15,.043,1.27};
        default: return {0xffb157,.118,10,.04,1.};
    }
}
Vec3 direction(Vec3 v) {
    return v.length2()>1.e-15 ? v.unit() : Vec3{1,0,0};
}
Quat facing(Vec3 d) {
    return Quat::euler(std::atan2(d.y,d.x),std::atan2(d.z,std::hypot(d.x,d.y)),0);
}
Quat follow(Quat old, Vec3 dir) {
    // Parallel transport the fin frame. No snapping to world-up when vertical.
    Vec3 axis=old.forward();
    const double w=1.+dot(axis,dir);
    if(w<1.e-10) return (Quat::axis(old.up(),pi)*old).unit();
    const Vec3 v=cross(axis,dir);
    return (Quat{w,v.x,v.y,v.z}.unit()*old).unit();
}
struct Random {
    std::uint32_t value=0;
    double sample() {
        value=1664525U*value+1013904223U;
        return value/4294967296.;
    }
    double between(double a,double b) { return mix(a,b,sample()); }
};
Vec3 eject(Vec3 origin, Vec3 velocity, double age) {
    // Aerodynamic damping and droop. Sampled analytically along each flare.
    return origin+velocity*(-std::expm1(-1.05*age)/1.05)-up*(4.905*age*age);
}
} // namespace fx

const Effects::Knot& Effects::Track::at(int age) const {
    const int n=static_cast<int>(path.size());
    return path[(head+n-age)%n];
}
void Effects::Track::record(Knot point) {
    const int n=static_cast<int>(path.size());
    if(!count || point.time>at(0).time+1.e-8) {
        head=(head+1)%n;
        count=std::min(count+1,n);
    }
    path[head]=point;
}

void Effects::reset() {
    trails_.clear(); pulses_.clear();marks_.clear();lights={};aftermath=0.;
    ticks_=ejectAt_=0; ejections_=wingHead_=wingTotal_=0;
    ordTime_=0.; current_=old_={};
    for(Surface* g:{&solid,&smoke,&additive}) {g->vertices.clear(); g->indices.clear();}
    rounds.clear();
}
void Effects::emit(Pulse pulse) {
    // Protect the renderer against pathological replay bursts. Visual caps
    // cannot affect flight, damage, audio, or the number of intact rounds.
    if(pulses_.size()>=384) pulses_.erase(pulses_.begin(),pulses_.begin()+32);
    pulses_.push_back(pulse);
}

void Effects::imprint(const Pulse& p,const Terrain& terrain) {
    using namespace fx;
    if(p.skin==ContactSkin::Air||p.skin==ContactSkin::Water||p.skin==ContactSkin::Aircraft)return;
    const bool wall=p.skin==ContactSkin::Metal||p.skin==ContactSkin::Concrete;
    const bool blast=p.kind==EventKind::Death||(!p.scrape&&(trailFor(p.weapon)!=Trail::Tracer||shell(p.weapon)));
    const double coating=wall?0.:terrain.overlay(p.pos.x,p.pos.y);
    Mark m;
    m.n=p.normal;
    m.centre=p.pos+up*coating+m.n*.008;
    m.birth=p.time;
    m.life=blast?8.:4.;
    m.grit=p.skin==ContactSkin::Earth&&coating==0.;
    m.seed=p.seed;
    m.depth=blast?.87:p.scrape?.53:.76;
    m.size=blast?(p.weapon==Weapon::Crash?4.4:2.31):p.scrape?.29:.22*style(p.weapon).power;
    const double stretch=p.scrape?4.6:1.+.58*(1.-std::abs(dot(p.dir,m.n)));
    Random r{p.seed^651033U};
    Vec3 along=p.dir-m.n*dot(p.dir,m.n);
    if(along.length2()<1.e-7)along=cross(m.n,std::abs(m.n.z)<.9?up:Vec3{1,0,0});
    along=along.unit();
    const Vec3 across=cross(m.n,along);
    // Test each edge independently. At a sharp corner the decal contracts
    // toward its centre instead of hovering beyond the wall or cliff face.
    for(int k=0;k<Mark::sides;++k){
        const double angle=k*(2.*pi/Mark::sides);
        const Vec3 d=(along*(std::cos(angle)*stretch)+across*std::sin(angle))*(m.size*r.between(.73,1.2));
        double span=1.;
        for(int attempt=0;attempt<4;++attempt,span*=.48){
            const Vec3 q=p.pos+d*span;
            if(wall){
                const auto h=terrain.sweep(q+m.n*.08,q-m.n*.12,0.,true,false);
                if(!h||dot(h.normal,m.n)<.92||h.depth>0.)continue;
                m.rim[k]=h.point+m.n*.008;
            }else{
                const double h=terrain.floor(q.x,q.y);
                if(h<.02||std::abs(h-q.z)>.19*span+.018)continue;
                m.rim[k]=Vec3{q.x,q.y,h+coating}+m.n*.009;
            }
            break;
        }
        if(span<.1)m.rim[k]=m.centre+d*.052;
    }
    if(marks_.size()==128)marks_.erase(marks_.begin());
    marks_.push_back(m);
}

void Effects::tick(const Jet& jet,const Ordnance& o,const WarningView* view,const Terrain* terrain,const Strike* strike) {
    using namespace fx;
    if(ordTime_>o.time+1.e-8) reset();
    ordTime_=o.time;
    const double now=static_cast<double>(++ticks_)*dt;
    old_=current_;
    const double target=jet.boost ? 1. : 0.;
    current_.burn=mix(current_.burn,target,-std::expm1(-dt*(jet.boost ? 16. : 9.)));
    current_.power=sat(jet.throttle);
    current_.load=smooth(.24,.71,std::hypot(jet.pitchRate,.72*jet.yawRate,.14*jet.rollRate))*
                  (1.-sat(jet.blend));
    if(ticks_==1) old_=current_;
    if(jet.cfg.aircraft!=0) wingTotal_=0;
    else if(!wingTotal_ || ticks_%2==0) {
        const Vec3 left=jet.pos+jet.rot.rotate(wingTip(0));
        if(wingTotal_ && (left-wings_[wingHead_].pos[0]).length2()>22.*22.) wingTotal_=0;
        const int n=static_cast<int>(wings_.size());
        wingHead_=(wingHead_+1)%n;
        wings_[wingHead_]={{left,jet.pos+jet.rot.rotate(wingTip(1))},now,current_.load};
        wingTotal_=std::min(n,wingTotal_+1);
    }

    std::erase_if(marks_,[&](const Mark& m){return now-dt>=m.birth+m.life;});
    std::erase_if(pulses_,[&](const Pulse& p){return now-dt>=p.time+p.life;});
    std::erase_if(trails_,[&](const Track& t){return now-t.seen>t.vapour.life+2.1*dt;});
    for(const Shot& s:o.shots) {
        const bool tracer=trailFor(s.weapon)==Trail::Tracer;
        auto it=std::find_if(trails_.begin(),trails_.end(),[&](const Track& t){return t.id==s.id;});
        if(it==trails_.end()) {
            Track& t=trails_.emplace_back();
            t.id=s.id;
            t.weapon=s.weapon;
            t.to=facing(direction(s.dir));
            t.record({s.prev,now-dt,std::max(0.,s.travel-(s.pos-s.prev).length())});
            it=trails_.end()-1;
        }
        Track& t=*it;
        t.vapour=tracer?WarningView::Vapour{0.,0.}:WarningView::trail(s,o.enhanced(),view);
        t.seen=now;
        t.from=t.to;
        // Orient dropped rounds along their path, not the still-horizontal
        // launch vector. For steered missiles the current guidance vector
        // remains authoritative (including a release or a flare diversion).
        const bool falling=s.weapon==Weapon::AT4||trailFor(s.weapon)==Trail::Plain;
        t.to=follow(t.from,direction(falling&&(s.pos-s.prev).length2()>1.e-8?s.pos-s.prev:s.dir));
        if(tracer||now-t.at(0).time>=2.*dt-1.e-8) t.record({s.pos,now,s.travel});
    }
    if(strike&&*strike) {
        Pulse p;
        p.kind=strike->severe||o.hp<=0?EventKind::Death:EventKind::Impact;
        p.weapon=Weapon::Crash;
        p.scrape=p.kind!=EventKind::Death;
        p.pos=strike->surface.point;
        p.normal=strike->surface.normal;
        p.skin=strike->surface.skin;
        p.dir=direction(strike->incoming);
        p.velocity=strike->incoming;
        p.force=clamp((strike->closing+.12*strike->sliding)/13.,.12,1.);
        p.seed=static_cast<std::uint32_t>(ticks_)*16807U+52589U;
        p.time=now-dt;
        p.life=p.scrape?1.15:2.4;
        if(terrain)imprint(p,*terrain);
        emit(p);
    }
    for(const CombatEvent& e:o.events) {
        if(e.weapon==Weapon::Crash&&strike&&*strike)continue;
        if(e.kind==EventKind::Flare) {
            if(e.enemy){
                // An opponent's flare fan never schedules ejections on our own jet.
                auto side=cross(Vec3{0,0,1},e.dir).unit();
                if(side.length2()<.5)side={0.,1.,0.};
                for(int hand:{-1,1})for(int i=0;i<5;++i){
                    Pulse p;
                    p.kind=EventKind::Flare;p.time=now-dt;
                    p.pos=e.pos-e.dir*(3.+.73*i)+side*(hand*1.26);
                    p.velocity=e.sourceVel*.62-e.dir*(10.+i*4.)+side*(hand*(20.+4.*i))+Vec3{0.,0.,(i-2)*5.};
                    p.life=1.72+i*.13;p.seed=std::uint32_t(ticks_+37*i+(hand+1)*319);
                    emit(p);
                }
                continue;
            }
            ejectAt_=ticks_;
            ejections_=5;
            continue;
        }
        Pulse p;
        p.kind=e.kind;
        p.weapon=e.weapon;
        p.pos=e.pos;
        p.dir=direction(e.dir);
        p.seed=static_cast<std::uint32_t>(e.id)*214013U+
               static_cast<std::uint32_t>(ticks_)*16807U+2595971U;
        p.distance=e.distance;
        p.time=now-dt;
        switch(e.kind) {
            case EventKind::Launch: case EventKind::Hot: {
                p.mounted=!e.enemy;
                if(p.mounted) {
                    p.local=jet.rot.conj().rotate(e.pos-jet.pos);
                    p.velocity=jet.vel;
                    // The F-45A sight ray starts near the axis. Show the flash
                    // outside the skin on the left shoulder, keeping physics intact.
                    if(jet.cfg.aircraft==0&&(p.weapon==Weapon::Cannon25||p.weapon==Weapon::Cannon30)
                       &&p.local.length()<1.5) {
                        p.local={2.11,-1.17,.52};
                        p.pos=jet.pos+jet.rot.rotate(p.local);
                    }
                    p.axis=jet.rot.conj().rotate(p.dir);
                } else if(const Mount* mount=socket(e.weapon)) {
                    p.local=e.pos;
                    p.mountRot=e.sourceRot;
                    p.velocity=e.sourceVel;
                    const auto muzzle=bore(*mount,p.local,p.mountRot,jet.pos);
                    p.pos=muzzle.pos;
                    p.dir=muzzle.rot.forward();
                }
                p.life=e.kind==EventKind::Hot ? .95 : e.weapon==Weapon::AA30 ? .9 :
                       trailFor(e.weapon)==Trail::Tracer ? .38 : .46;
                break;
            }
            case EventKind::Kill: case EventKind::Death:
                p.skin=ContactSkin::Aircraft;
                p.normal=-p.dir;
                p.life=2.4;
                break;
            case EventKind::Expire: case EventKind::Burst:
            case EventKind::Impact: case EventKind::Hit: {
                for(Track& t:trails_) if(t.id==e.id) {
                    t.record({e.pos,now,e.distance});
                    // Released smoke survives the frame that removes the body.
                    t.seen=now-dt;
                    break;
                }
                if(e.kind==EventKind::Expire) continue;
                // One collision can report both hit and kill, or impact and
                // damage. Select the strongest animation exactly once.
                bool fatal=false;
                for(const CombatEvent& related:o.events) {
                    if(related.id!=e.id) continue;
                    if(related.kind==EventKind::Death || related.kind==EventKind::Kill) fatal=true;
                    if(related.kind==EventKind::Damage && e.kind==EventKind::Impact) p.kind=EventKind::Hit;
                }
                if(fatal) continue;
                if(p.kind==EventKind::Hit) {
                    p.skin=ContactSkin::Aircraft;
                    p.normal=-p.dir;
                } else if(terrain&&e.kind==EventKind::Impact) {
                    // Ordinary projectiles can end up one step beyond the wall.
                    // Recast only the very last segment for surface artwork.
                    Vec3 a=e.hasSegment?e.segmentStart:e.pos-p.dir*.6;
                    const Vec3 d=direction(e.pos-a);
                    auto hit=terrain->sweep(a,e.pos+d*.12,0.);
                    if(hit) {
                        p.pos=hit.point;
                        p.normal=hit.normal;
                        p.skin=hit.skin;
                        p.dir=d;
                        imprint(p,*terrain);
                        if(!hit.structure()&&hit.skin!=ContactSkin::Water) {
                            const double coating=terrain->overlay(p.pos.x,p.pos.y);
                            p.pos.z+=coating;
                            if(coating>0.)p.skin=ContactSkin::Pavement;
                        }
                    }
                }
                p.velocity=p.dir*o.spec(e.weapon).speed;
                p.life=e.kind==EventKind::Burst ? 2.5 : 1.65;
                break;
            }
            default: continue;
        }
        emit(p);
    }

    if(ejections_ && ticks_>=ejectAt_) {
        Random r{static_cast<std::uint32_t>(ticks_)*214013U+2531011U};
        for(int side:{-1,1}) {
            Pulse p;
            p.kind=EventKind::Flare;
            p.time=now-dt;
            p.life=2.15;
            p.pos=jet.pos+jet.rot.rotate({jet.cfg.aircraft==0 ? -4.45 : -1.6,side*1.23,-.17});
            p.velocity=jet.vel*.69+jet.rot.rotate({-r.between(8.,19.),side*r.between(24.,45.),
                                                    r.between(-7.,15.)});
            p.seed=r.value;
            emit(p);
        }
        ejectAt_+=16;
        --ejections_;
    }
}

namespace fx {

using Tint=std::uint32_t;

Tint rgba(Tint rgb,double opacity) {
    return ((rgb&0xff0000U)>>16)|(rgb&0x00ff00U)|((rgb&0xffU)<<16)|
           (static_cast<Tint>(sat(opacity)*255.+.5)<<24);
}
Tint blendColor(Tint a,Tint b,double amount) {
    Tint c=0;
    for(int shift:{0,8,16})
        c|=static_cast<Tint>(mix((a>>shift)&255U,(b>>shift)&255U,sat(amount))+.5)<<shift;
    return c;
}
void vertex(Surface& g,Vec3 p,Vec3 n,Tint col,double a,float u=.5f,float v=.5f) {
    g.vertices.push_back({float(p.x),float(p.y),float(p.z),float(n.x),float(n.y),float(n.z),
                          u,v,rgba(col,a)});
}
void quad(Surface& g,std::uint32_t a,std::uint32_t b,std::uint32_t c,std::uint32_t d) {
    g.indices.insert(g.indices.end(),{a,b,c,c,b,d});
}

struct Ribbon {
    Surface& geo;
    Vec3 eye;
    Vec3 last{};
    bool start=true;
    std::size_t first=geo.vertices.size();
    std::uint32_t previous=0;
    ~Ribbon() {
        if(geo.vertices.size()==first+5) geo.vertices.resize(first);
    }
    void row(Vec3 p,Vec3 tangent,double width,Tint col,double opacity,double axialFade=0) {
        const Vec3 aim=direction(p-eye);
        Vec3 side=cross(tangent,aim);
        const double sine=side.length();
        opacity*=mix(1.,smooth(.013,.16,sine),axialFade);
        if(sine>.00001) side/=sine;
        else if(!start) side=last;
        else side=facing(tangent).right();
        if(dot(side,last)<0) side=-side;
        last=side;
        const std::uint32_t n=static_cast<std::uint32_t>(geo.vertices.size());
        constexpr double steps[]={-1.,-.40,0.,.40,1.}, weights[]={0.,.46,1.,.46,0.};
        for(std::uint32_t i=0;i<5;++i) {
            vertex(geo,p+side*(steps[i]*width),-aim,col,opacity*weights[i]);
            if(!start && i) quad(geo,previous+i-1,previous+i,n+i-1,n+i);
        }
        previous=n;
        start=false;
    }
};

// Closed rings with a smooth axial gradient. Coordinates are fractions of
// plume length/radius. The tips have a finite radius and zero coverage.
struct Band {double along,radius; Tint color; double alpha;};
void plume(Surface& mesh,Vec3 p,Vec3 d,Vec3 lateral,double length,double radius,double intensity,
           int slices,const std::initializer_list<Band>& rings) {
    if(length<=1.e-5 || radius<=1.e-5 || intensity<.002) return;
    const Vec3 a=direction(d);
    const Quat frame=facing(a);
    const Vec3 y=frame.right(),z=frame.up();
    const auto n=static_cast<std::uint32_t>(slices);
    std::array<Vec3,16> radial;
    for(std::uint32_t j=0;j<n;++j) {
        const double phase=j*(2*pi/n);
        radial[j]=y*std::cos(phase)+z*std::sin(phase);
    }
    bool first=true;
    for(const auto& b:rings) {
        const Vec3 centre=p+a*(length*b.along)+lateral*(b.along*b.along);
        const auto start=static_cast<std::uint32_t>(mesh.vertices.size());
        for(std::uint32_t j=0;j<n;++j)
            vertex(mesh,centre+radial[j]*(radius*b.radius),radial[j],b.color,b.alpha*intensity);
        if(!first) for(std::uint32_t j=0;j<n;++j) {
            const std::uint32_t next=(j+1)%n;
            quad(mesh,start-n+j,start-n+next,start+j,start+next);
        }
        first=false;
    }
}

void fragment(Surface& mesh,Vec3 tip,Vec3 d,double length,double radius,Tint side,Tint edge) {
    if(length<.0001) return;
    const Vec3 u=direction(d),v=facing(u).right(),w=cross(u,v);
    const Vec3 root=tip-u*length;
    const auto i=static_cast<std::uint32_t>(mesh.vertices.size());
    vertex(mesh,tip,u,edge,1);
    vertex(mesh,root+v*radius,v,side,1);
    vertex(mesh,root+(w*.86-v*.5)*radius,w,edge,1);
    vertex(mesh,root-(w*.86+v*.5)*radius,-v,side,1);
    mesh.indices.insert(mesh.indices.end(),{i,i+1,i+2,i,i+2,i+3,i,i+3,i+1,i+1,i+3,i+2});
}
} // namespace fx

struct Effects::Painter {
    Effects& state;
    const Camera& c;
    Surface& light;
    Surface& mist;
    Surface& opaque;
    Vec3 right, vertical, front;
    double now, alpha, projection;
    int quality;

    Painter(Effects& e,const Camera& camera,double a,int q) :
        state(e),c(camera),light(e.additive),mist(e.smoke),opaque(e.solid),
        right(c.rot.right()),vertical(c.rot.up()),front(c.rot.forward()),
        now(static_cast<double>(e.ticks_)*dt-(1.-sat(a))*dt+e.aftermath),
        alpha(sat(a)),projection(std::tan(clamp(c.vfov,20.,135.)*rad*.5)/std::tan(32.5*rad)),
        quality(std::clamp(q,0,2)) {}

    void billboard(Surface& g,Vec3 p,double rx,double ry,fx::Tint col,double opacity,
                   double tilt=0.,double fade=1.,bool cloud=false) const {
        if(opacity<.002 || rx<=.0001 || ry<=.0001) return;
        const double co=std::cos(tilt),si=std::sin(tilt);
        const Vec3 u=(right*co+vertical*si)*rx;
        const Vec3 v=(vertical*co-right*si)*ry;
        const auto start=static_cast<std::uint32_t>(g.vertices.size());
        // Three disjoint UV domains inside the same two draw batches:
        // smooth optics 0..0.4, untextured geometry 0.5, turbulent gas 0.6..1.
        const float a=cloud?.6f:0.f,b=cloud?1.f:.4f;
        fx::vertex(g,p-u+v,-front,col,opacity*fade,a,0);
        fx::vertex(g,p+u+v,-front,col,opacity,b,0);
        fx::vertex(g,p-u-v,-front,col,opacity*fade,a,1);
        fx::vertex(g,p+u-v,-front,col,opacity,b,1);
        fx::quad(g,start,start+1,start+2,start+3);
    }
    void streak(Vec3 start,Vec3 end,double width,fx::Tint col,double opacity) const {
        const Vec3 delta=end-start;
        const Vec3 ray=(start+end)*.5-c.pos;
        const Vec3 across=cross(delta,ray.unit());
        if(across.length2()<width*width) {
            billboard(light,end,width,width,col,opacity);return;
        }
        // Real depth at both ends, so a hot chip can pass behind a wing.
        const Vec3 q=across.unit()*width;
        const auto first=static_cast<std::uint32_t>(light.vertices.size());
        fx::vertex(light,start-q*.33,-front,col,opacity*.15,0,0);
        fx::vertex(light,start+q*.33,-front,col,opacity*.15,0,1);
        fx::vertex(light,end-q,-front,col,opacity,.4f,0);
        fx::vertex(light,end+q,-front,col,opacity,.4f,1);
        fx::quad(light,first,first+1,first+2,first+3);
    }
    void lamp(Vec3 centre,double energy) const {
        if(energy<.01)return;
        auto score=[&](Vec3 p,double e){return e/(25.+(p-c.pos).length2());};
        Lamp next{centre,energy};
        for(auto& prior:state.lights)
            if(score(next.pos,next.energy)>score(prior.pos,prior.energy))std::swap(prior,next);
    }
    void tracer(Weapon w,Vec3 pos,Vec3 dir,double travel,double speed,double visibility=1.,
                const Track* track=nullptr) const;
    void water(const Pulse& p,double age) const;
    void chips(const Pulse& p,double age,double radius) const;
    void flight(const Shot& shot,bool enabled) const;
    void trail(const Track& track,const Transform* body,double distance) const;
    void wire(const Transform& body) const;
    void fire(const Pulse& p) const;
    void collision(const Pulse& p) const;
    void mark(const Mark& m) const;
    void convoy(const Surroundings& scene) const;
    void flare(const Pulse& p) const;
    void engine(const Transform& nozzle) const;
    void wake() const;
};

void Effects::Painter::tracer(Weapon w,Vec3 pos,Vec3 dir,double travel,double speed,double visibility,const Track* track) const {
    using namespace fx;
    const Tracer look=style(w);
    const double dist=(pos-c.pos).length();
    // Only the outgoing round viewed almost directly down its path is
    // dimmed. An approaching AA stream retains its full lateral brightness.
    const double axis=c.pilot?smooth(.995,.99997,dot(dir,direction(pos-c.pos))):0.;
    const double fade=visibility*(1.-axis*.53)*smooth(c.pilot ? .7 : .35,c.pilot ? 9. : 3.8,dist);
    if(fade<.01) return;
    const double length=std::min(travel,std::max(.02,speed)*exposure);
    if(length<.005) return;
    const double core=std::min(look.coreLength,length);
    auto behind=[&](double extent) {
        if(!track)return pos-dir*extent;
        // Follow the shot's own recorded drop and velocity. The final
        // interpolated point can lie between two of the history samples.
        const double goal=travel-extent;
        Vec3 newer=pos;
        double nearTravel=travel;
        for(int k=0;k<track->count;++k) {
            const auto& node=track->at(k);
            if(node.travel>=nearTravel-1.e-7)continue;
            if(node.travel<=goal+1.e-7)return mix(node.pos,newer,sat((goal-node.travel)/(nearTravel-node.travel)));
            nearTravel=node.travel;newer=node.pos;
        }
        return newer;
    };
    // A close pass can otherwise put a 300 px flash over a 1080p sight.
    // Limit transverse thickness in image space, including shoulder zoom.
    const double width=std::min(look.radius*clamp(.0065*dist,1.,4.2)+dist*.00037,
                                dist*projection*(c.pilot ? .005-.0022*axis : .009));
    const bool white=w==Weapon::Cannon25 || w==Weapon::Cannon30;
    const Tint vapour=white ? 0xfffcf9 : 0xffce7b;
    // Short smoke envelope and a hotter, weapon-specific inner streak.
    // Their length is governed by visual exposure only.
    Ribbon ribbon{mist,c.pos};
    const double density=white?.34:w==Weapon::MG762?.12:.28;
    ribbon.row(pos,dir,width*.25,vapour,density*fade,.78);
    ribbon.row(behind(length*.22),dir,width*.65,vapour,density*.82*fade,.78);
    ribbon.row(behind(length*.71),dir,width*1.04,vapour,density*.47*fade,.78);
    ribbon.row(behind(length),dir,width*1.42,vapour,0.,.78);

    Ribbon hot{light,c.pos};
    auto row=[&](double s,double widthScale,double glow) {
        const Tint col=blendColor(0xfffdf7,look.edge,s*3.8);
        hot.row(behind(s*core),dir,width*.78*widthScale,col,glow*fade);
    };
    row(0,.15,.94);
    if(w==Weapon::Cannon25 || w==Weapon::Hauler) {
        row(.1,.98,1.); row(.47,.06,0.); row(.56,.06,0.); row(.62,.68,.59);
    } else if(w==Weapon::Runner20) {
        row(.1,1.,1.); row(.37,.08,0.); row(.43,.08,0.); row(.49,.76,.73);
        row(.68,.06,0.); row(.75,.06,0.); row(.80,.54,.45);
    } else if(w==Weapon::AA30) {
        row(.15,.33,.9); row(.32,1.23,.99); row(.36,.33,.54);
    } else if(w==Weapon::Cannon30 || w==Weapon::LightTank) {
        row(.1,.78,1.); row(.22,1.,.95); row(.34,.65,.8); row(.41,.33,.54);
    } else if(w==Weapon::Cannon20) {
        row(.21,1.,.94); row(.29,.35,.67);
    } else {
        row(.09,1.,.93); row(.32,.62,.68);
    }
    row(1.,.04,0.);
    // The luminous tip must survive an axial view without filling a cockpit.
    const double glow=std::min(width*(w==Weapon::AA30 ? 2.9 : 2.05),
                               dist*projection*(c.pilot ? .009-.0047*axis : .016));
    billboard(mist,pos,glow*.59,glow*.59,look.edge,.72*fade);
    billboard(light,pos,glow*1.95,glow*1.95,look.edge,.24*fade);
    billboard(light,pos,glow*.8,glow*.8,0xfff6de,.89*fade);
}

void Effects::Painter::wire(const Transform& body) const {
    using namespace fx;
    const Vec3 tail=body.point({-1,0,0}), aft=-body.rot.forward();
    const double d=(tail-c.pos).length();
    const double opacity=smooth(.5,3.5,d);
    if(opacity<.005 || body.scale<.01) return;
    // A visible two-lobed exhaust, independent of projectile scale and collision.
    // Fit the aft silhouette to the supplied cockpit reference near 40.8 s.
    // Keep an actual mesh plume. No warning sprite or always-on-top halo.
    const Vec3 side=body.rot.right(),up=body.rot.up();
    const double back=smooth(.25,.96,dot(direction(c.pos-tail),aft));
    const double wave=.060*std::sin(now*51.)+.038*std::sin(now*89.);
    const double lens=clamp(projection,.81,1.6);
    const double extent=std::min(d*.021*lens,(.038+d*(.0045+.015*back))*(1.+wave));
    const double length=std::min(d*.060,body.scale*1.57+extent*1.04)*(1.+wave);
    const int slices=6+2*quality;
    // A white-hot root sits immediately behind the common centre of the tail.
    plume(mist,tail,aft,{},length*.72,extent*.34,opacity,slices,
          {{0.,.24,0xffeac1,.95},{.21,1.,0xffce79,.96},{.65,.63,0xfb682b,.72},
           {1.,.04,0xcc4118,0.}});
    plume(light,tail,aft,{},length*.63,extent*.26,opacity,slices,
          {{0.,.32,0xffecd0,.88},{.38,1.,0xfffffa,.95},{.84,.47,0xffb465,.74},
           {1.,.04,0xff6614,0.}});
    for(int i:{-1,1}) {
        const double flutter=std::sin(now*53.+i*1.7);
        const auto bend=(side*(i*(1.+.07*std::sin(42.*now+i)))+
                         up*(.19+.10*std::sin(now*18.+i)+.045*flutter))*extent;
        const double span=length*(1.+.052*std::sin(now*39.+i));
        plume(mist,tail,aft,bend,span,extent*.23,opacity,slices,
              {{0.,.07,0xffefa1,.94},{.26,.83,0xffecb1,.97},{.52,1.,0xffb14f,.94},
               {.78,.71,0xf07631,.85},{.94,.38,0xe65c21,.48},{1.,.03,0xd54717,0.}});
        plume(light,tail,aft,bend*.84,span*.94,extent*.135,opacity,slices,
              {{0.,.08,0xffeeac,.71},{.22,.96,0xffe6be,.68},{.57,1.,0xffab54,.42},
               {.79,.63,0xe5681b,.17},{1.,.05,0xff5c18,0.}});
        // Tapered, unlit tongues keep the edge warm against bright terrain.
        // Advance along the same backward axis even in a steep dive.
        const double edge=.92+.20*flutter;
        plume(mist,tail,aft,bend*edge+up*(extent*(.12+.07*flutter)),span*.93,extent*.10,
              opacity,5,{{0.,.01,0xffce79,0.},{.63,.80,0xffb24d,.78},{.84,1.,0xfe8c36,.68},
              {1.,.04,0xe85219,0.}});
    }
}

void Effects::Painter::flight(const Shot& s,bool enabled) const {
    using namespace fx;
    const Vec3 pos=mix(s.prev,s.pos,alpha);
    const double travel=std::max(0.,s.travel-(s.pos-pos).length());
    const double distance=(pos-c.pos).length();
    const Vec3 d=direction(s.dir);
    const Trail mode=trailFor(s.weapon);
    const auto it=std::find_if(state.trails_.begin(),state.trails_.end(),
                               [&](const Track& t){return t.id==s.id && t.weapon==s.weapon;});
    const bool have=it!=state.trails_.end();
    if(mode==Trail::Tracer) {
        const Vec3 tangent=(s.pos-s.prev).length2()>1.e-9?(s.pos-s.prev).unit():d;
        if(shell(s.weapon)) {
            const double scale=std::min(mesh::shellLength,std::max(.01,travel));
            state.rounds.emplace_back(s.weapon,Transform{pos,facing(tangent),scale});
        } else {
            // FlightModels intentionally supplies no mesh for cannon rounds.
            // Keep a small solid slug even when luminous FX are disabled.
            const double radius=.018*style(s.weapon).power;
            fragment(opaque,pos,tangent,std::min(std::max(.005,travel),radius*7.),radius,0x665b48,0xd9ba83);
        }
        // Stable by round, independent of how many frames see it.
        const bool full=shell(s.weapon)||s.id%(s.weapon==Weapon::MG762?4:3)==1;
        if(enabled) tracer(s.weapon,pos,tangent,travel,s.speed,full?1.:.43,have?&*it:nullptr);
        return;
    }

    const Quat frame=have ? slerp(it->from,it->to,alpha) : facing(d);
    const Vec3 eye=direction(c.pos-pos);
    const double size=illustration(s.weapon);
    const double scale=std::min(size,std::max(.01,travel));
    const Transform body{pos,frame,scale};
    state.rounds.emplace_back(s.weapon,body);
    if(!enabled) return;
    if(mode==Trail::Fire) {
        wire(body);
        return;
    }
    if(have) trail(*it,&body,travel);
    if(mode==Trail::Point||mode==Trail::Plain) {
        const Vec3 tail=body.point({-1,0,0});
        const bool rocket=mode==Trail::Plain;
        const double fuel=rocket?.42:(s.weapon==Weapon::AT4?.19:1.15);
        const double thrust=(1.-smooth(fuel*.47,fuel,s.age))*smooth(.4,4.,distance);
        if(thrust>.005) {
            const double pulse=.92+.08*std::sin(s.id+now*78.);
            const double width=clamp(size*.065,.07,.16);
            const double length=(rocket?.89:1.36)*thrust*pulse;
            plume(mist,tail,-frame.forward(),{},length,width,thrust,6+quality,
                  {{0.,.48,0xfffedd,.91},{.19,1.,0xffdf94,.91},{.71,.55,0xf69032,.57},{1.,.04,0xf9732b,0.}});
            if(mode==Trail::Point)plume(light,tail,-frame.forward(),{},length*.83,width*.8,thrust,6+quality,
                  {{0.,.6,0xfffdf1,.84},{.25,1.,0xffe49a,.7},{1.,.06,0xff9834,0.}});
            lamp(tail,thrust*1.68);
        }
    }
    if(mode!=Trail::Point || distance<.5 || travel<.001) return;

    // A restrained warm centre plus daylight-coloured edge. Radar never
    // reaches this branch, even during terminal capture and after a diversion.
    const double aft=smooth(.91,.997,-dot(eye,frame.forward()));
    const Vec3 gleam=body.point({-aft,0,0})+eye*(scale*.028);
    const double pulse=.95+.05*std::sin(now*15.+s.id);
    const double radius=distance*std::min(.0088*projection,
                                         (.0066+.0022*(1.-smooth(32.,186.,distance)))*pulse);
    const double opacity=smooth(.5,2.7,distance);
    billboard(mist,gleam,radius*1.28,radius*1.28,0xe8810b,.71*opacity);
    billboard(mist,gleam,radius*.83,radius*.83,0xffdc32,.96*opacity);
    billboard(light,gleam,radius*2.19,radius*2.19,0xffb830,.23*opacity);
    billboard(light,gleam,radius*1.0,radius*1.0,0xffdf53,.77*opacity);
    billboard(light,gleam,radius*.52,radius*.52,0xffffdd,.94*opacity);
}

void Effects::Painter::trail(const Track& t,const Transform* body,double distance) const {
    using namespace fx;
    const bool white=trailFor(t.weapon)==Trail::Smoke;
    const double life=t.vapour.life;
    if(life<=0. || t.count<1) return;
    const double cutoff=body ? distance-body->scale : 1.e30;
    const int stride=3-quality;
    Ribbon ribbon{mist,c.pos};
    const Tint base=white ? 0xffffff : trailFor(t.weapon)==Trail::Plain ? 0xc3bbb0 : 0xe0e2df;
    const double density=white?.64:trailFor(t.weapon)==Trail::Plain?.49:.42;
    Vec3 previous{};
    double prevAge=0;
    auto row=[&](Vec3 at,Vec3 axis,double age,int sample) {
        const double dist=(at-c.pos).length();
        const double az=sample<0?0.:sample*.872+t.id*3.47;
        const double dispersion=smooth(0.,.23,age);
        const double drift=std::sin(az)+.34*std::cos(az*2.18);
        const double width=t.vapour.width*(.043+std::min(.85,.00148*dist*projection)+.45*std::sqrt(sat(age)))*
                           (1.+.23*drift*dispersion);
        const double fade=density*std::pow(sat(1.-age),1.38)*smooth(1.,5.5,dist)*
                          (1.-.19*dispersion*std::abs(drift));
        const Vec3 jitter=Vec3{.51*std::cos(az),std::sin(az),.87*std::cos(1.38*az)}*(width*dispersion*.285);
        ribbon.row(at+jitter,axis,width,base,fade,.933);
        if(sample>=0 && sample%(white?1:3)==0 && age<.92) {
            // A few soft tufts break up the silhouette but stay faint along
            // a straight end-on view where many layers overlap.
            const double seed=t.id*.62+sample*1.96;
            const Vec3 offset=Vec3{std::sin(seed),std::cos(seed),.45*std::sin(seed*.73)}*(width*.62);
            const double crossView=cross(axis,direction(at-c.pos)).length();
            const double radius=width*(1.48+quality*.126);
            billboard(mist,at+offset,radius*1.12,radius*.83,base,fade*(.054+.29*crossView),seed+age*.46,1.,true);
            if(white&&quality>0)billboard(mist,at-offset*.69,radius*.88,radius,base,fade*.23*crossView,seed+age*.73,1.,true);
        }
        previous=at;
        prevAge=age;
    };
    if(body && cutoff>0.) row(body->point({-1,0,0}),body->rot.forward(),0.,-1);
    // Downsample on fixed emission timestamps. A moving index measured
    // from the head makes the entire plume oscillate whenever a knot arrives.
    for(int j=0;j<t.count;++j) {
        const Knot& k=t.at(j);
        if(k.time>=now-1.e-8 || k.travel>=cutoff-1.e-7) continue;
        double age=(now-k.time)/life;
        const int sample=static_cast<int>(std::floor(k.time*.5/dt+.001));
        if(age<1.&&j<t.count-1&&sample%stride)continue;
        const double swirl=k.time*12.37+t.id*2.68;
        const double seconds=std::max(0.,now-k.time);
        const double wind=seconds*seconds;
        Vec3 p=k.pos+Vec3{.85+.65*std::sin(swirl),-.55+.64*std::cos(swirl),.83+.41*std::sin(1.43*swirl)}*wind;
        if(ribbon.start) {
            if(age>=1. || j+1>=t.count) break;
            row(p,direction(p-t.at(j+1).pos),age,sample);
            continue;
        }
        if(age>=1.) {
            p=mix(previous,p,sat((1.-prevAge)/std::max(.00001,age-prevAge)));
            age=1.;
        } else if(j==t.count-1) age=1.;
        if((previous-p).length2()>.00001) row(p,direction(previous-p),age,sample);
        if(age>=1.) break;
    }
}

void Effects::glints(const Camera& c,const Ordnance& ord,const WarningView& view,
                     const std::vector<Target>& targets,Vec3 player,double alpha,int quality){
    // world.js:261-278. A marker can only light up for its own active link.
    Painter paint{*this,c,alpha,quality};
    int index=0;
    for(const auto& t:targets)if(t.kind==Unit::Laser){
        const int marker=index++;
        if(!view.glint(t.pos,player,c.pos,ord.laserLinked(t.id),t.hp>0.,ord.hp<=0.||ord.time<5.-1.e-9,ord.enhanced()))continue;
        const double pulse=std::pow(std::max(0.,std::cos(ord.time*3.6+marker*2.4)),8.);
        const double radius=.5*clamp((c.pos-t.pos).length()*.055,1.5,44.)*(.58+pulse);
        paint.billboard(additive,t.pos,radius,radius,0xffe47e,.68+.32*pulse);
    }
}

void Effects::build(const Camera& c,const Ordnance& ord,double alpha,int quality,
                    const Transform& nozzle,bool enabled,const Surroundings* scene) {
    solid.name="FX_Solid";
    smoke.name="FX_Smoke";
    additive.name="FX_Additive";
    for(Surface* g:{&solid,&smoke,&additive}) {g->vertices.clear(); g->indices.clear();}
    rounds.clear();lights={};
    Painter paint{*this,c,alpha,quality};
    if(scene)paint.convoy(*scene);
    if(enabled)for(const Mark& m:marks_)paint.mark(m);
    if(aftermath<=0.)for(const Shot& s:ord.shots) paint.flight(s,enabled);
    if(!enabled) return;
    if(nozzle.scale>0 && ord.hp>0) {
        paint.engine(nozzle);
        paint.wake();
    }
    const double current=static_cast<double>(ticks_)*dt;
    for(const Track& t:trails_) if(aftermath>0.||t.seen<current-.5*dt) paint.trail(t,nullptr,0.);
    for(const Pulse& p:pulses_) {
        if(paint.now<p.time-1.e-8 || paint.now>=p.time+p.life) continue;
        if(p.kind==EventKind::Flare) paint.flare(p);
        else if(p.kind==EventKind::Launch || p.kind==EventKind::Hot) paint.fire(p);
        else paint.collision(p);
    }
}


void Effects::Painter::engine(const Transform& nozzle) const {
    using namespace fx;
    const double burn=mix(state.old_.burn,state.current_.burn,alpha);
    const double power=mix(state.old_.power,state.current_.power,alpha);
    const double vtol=1.-.72*sat(c.blend);
    const double pulse=1.+.024*std::sin(now*40.);
    const double length=(.19+.63*power+7.9*burn)*vtol*pulse*nozzle.scale;
    const double energy=.052+power*.18+1.14*burn;
    const Vec3 exit=nozzle.pos;
    const Vec3 aft=nozzle.rot.forward();
    const int slices=8+quality*4;
    const double radius=.53*nozzle.scale;
    const Tint throat=blendColor(0xff692a,0xf6dfff,burn);
    const Tint edge=blendColor(0xb13b43,0x8966f8,burn);
    const double endView=smooth(-.2,.6,dot(aft,direction(c.pos-exit)));
    const double angle=1.-.41*endView;

    // Nested translucent shells, a narrow hot throat and three shock cells.
    // This is drawn in nozzle space even while the nozzle slews into hover.
    plume(light,exit,aft,{},length,radius,energy*angle,slices,
          {{0.,.98,throat,.24},{.064,1.,throat,.20},{.19,.88,edge,.118},
           {.31,.94,edge,.103},{.44,.74,0x8258ee,.077},{.60,.81,0x7859ee,.065},
           {.78,.58,0x6757d8,.037},{1.,.47,0x5047ae,0.}});
    plume(light,exit,aft,{},length*.85,radius*.78,energy*angle,slices,
          {{0.,1.,throat,.22},{.15,.83,throat,.15},{.36,.65,0xedacfc,.094},
           {.71,.45,0x878eff,.042},{1.,.11,0x6e71fa,0.}});
    if(burn>.015) for(int i=0;i<3;i++) {
        const double phase=i*.302+.016*std::sin(now*2.+i);
        const double lobe=length*(.30-.013*i);
        const Vec3 at=exit+aft*(length*(.032+phase));
        const double fade=burn*angle*(1.-i*.25);
        plume(light,at,aft,{},lobe,radius*(.76-.116*i),fade,slices,
              {{0.,1.,0x8e80ee,0.},{.27,.60,0xcb90fc,.10},{.52,.22,0xffe0ee,.22},
               {.77,.55,0xba9df9,.11},{1.,.85,0x8d68de,0.}});
        billboard(light,at+aft*(lobe*.52),radius*.9,radius*.9,0xcbb0ff,.27*fade);
    }
    const Vec3 throatCentre=exit+aft*(.045*nozzle.scale);
    billboard(light,throatCentre,radius,radius,throat,energy*endView*.3);
    billboard(light,throatCentre,radius*(1.37+burn),radius*(1.37+burn),edge,energy*.107);
}

void Effects::Painter::wake() const {
    using namespace fx;
    if(c.pilot || c.blend>.72 || c.zoom>=.08 || state.wingTotal_<2) return;
    const double flow=1.-smooth(.012,.08,c.zoom);
    const double currentLoad=mix(state.old_.load,state.current_.load,alpha);
    const double burn=mix(state.old_.burn,state.current_.burn,alpha);
    const double nearAlpha=flow*(.38*currentLoad+.046*burn)*(1.-c.blend);
    const int n=static_cast<int>(state.wings_.size());
    if(nearAlpha<.002) {
        bool trailing=false;
        for(int j=0;j<state.wingTotal_;++j) {
            const Wing& sample=state.wings_[(state.wingHead_+n-j)%n];
            if(sample.load>.005 && now-sample.time<.455) {trailing=true; break;}
        }
        if(!trailing) return;
    }
    for(int side:{0,1}) {
        Ribbon strip{mist,c.pos};
        Vec3 last=c.bodyPos+c.bodyRot.rotate(wingTip(side));
        strip.row(last,c.bodyRot.forward(),.033,0xd4e9ff,nearAlpha,.67);
        for(int i=0;i<state.wingTotal_;i+=(quality ? 1 : 2)) {
            const Wing& point=state.wings_[(state.wingHead_+n-i)%n];
            const double life=(now-point.time)/.455;
            if(life<=.0001) continue;
            if(life>=1.) break;
            const Vec3 v=last-point.pos[side];
            if(v.length2()<1.e-6) continue;
            const double opacity=(.38*point.load+.046*burn)*std::pow(1.-life,1.4)*(1.-c.blend)*flow;
            strip.row(point.pos[side],direction(v),.033+.098*life,0xd4e9ff,opacity,.67);
            last=point.pos[side];
        }
    }
}


void Effects::Painter::fire(const Pulse& p) const {
    using namespace fx;
    const double age=std::max(0.,now-p.time);
    const bool hot=p.kind==EventKind::Hot;
    const bool gun=trailFor(p.weapon)==Trail::Tracer;
    const bool cockpit=p.mounted && c.pilot;
    Vec3 pivot=p.mounted ? c.bodyPos+c.bodyRot.rotate(p.local) : p.pos;
    Vec3 axis=p.mounted ? c.bodyRot.rotate(p.axis) : p.dir;
    if(!p.mounted) {
        if(const Mount* mount=socket(p.weapon)) {
            const Transform moving=bore(*mount,p.local+p.velocity*(age-dt),p.mountRot,c.bodyPos);
            pivot=moving.pos;
            axis=moving.rot.forward();
        }
    }
    const Tracer look=style(p.weapon);
    const double distance=(pivot-c.pos).length();
    const double size=look.power*(cockpit ? clamp(.053*distance,.08,.72) :
                                clamp(.0035*distance,.89,1.72));
    const double cabin=cockpit ? .32 : 1.;
    const double frontFade=smooth(.25,cockpit ? 1.75 : 2.5,distance);
    const double gain=cabin*frontFade;
    const bool aa=p.weapon==Weapon::AA30||p.weapon==Weapon::AA20;
    Random r{p.seed};

    if(hot) {
        const double t=age/p.life;
        const double fade=(1.-t)*(1.-t);
        const double glow=size*(.36+.1*std::sin(57.*age));
        billboard(light,pivot,glow,glow,0xff520e,.65*fade*gain);
        const Vec3 haze=pivot+up*(age*.78);
        billboard(mist,haze,size*(.17+.42*t),size*(.18+.8*t),0xaeb3bd,.38*fade*gain,t);
        return;
    }
    if(gun && age<look.flash) {
        const double t=age/look.flash;
        const double envelope=(1.-smooth(.15,1.,t))*gain;
        const double length=size*r.between(1.1,1.86)*(1.+.33*std::sin(t*pi));
        const double width=size*(aa ? .38 : .29)*(1.15-.48*t);
        const auto base=pivot+axis*width*.24;
        plume(light,base,axis,{},length,width,envelope,6+quality*2,
              {{0.,.48,0xffffed,.57},{.26,1.,0xfff0bc,.71},{.62,.58,look.edge,.41},
               {1.,.04,0xf86911,0.}});
        const Vec3 centre=base+axis*(length*.32);
        // The hot core lights nearby panels while the cooler outer cone
        // remains visible in full sun. No full-screen exposure pumping.
        lamp(pivot+axis*.46,(shell(p.weapon)?72.:aa?27.:18.)*look.power*envelope);
        plume(mist,base,axis,{},length*.92,width*.87,envelope,6+quality*2,
              {{0.,.39,0xfffbe0,.89},{.17,.73,0xffde9a,.93},{.54,.88,0xf88418,.54},
               {.84,.49,0xe95e10,.34},{1.,.02,0xb95311,0.}});
        plume(light,base,axis,{},length*.69,width*.49,envelope,6+quality*2,
              {{0.,.72,0xf5ebff,.91},{.17,1.,0xfff8dd,.88},{.53,.83,0xffef98,.77},
               {1.,.03,0xffaa3c,0.}});
        billboard(light,centre,width*3.85,width*3.5,look.edge,.28*envelope);
        billboard(light,centre,width*1.73,width*1.73,0xfff3d8,.67*envelope);
        const Quat q=facing(axis);
        const int rays=aa ? 7+quality*2 : 4+quality*2;
        for(int j=0;j<rays;++j) {
            const double angle=2.*pi*(j+r.sample()*.49)/rays+age*17.;
            const Vec3 side=q.right()*std::cos(angle)+q.up()*std::sin(angle);
            const Vec3 end=base+axis*(length*r.between(.5,1.21))+side*(width*r.between(.78,2.1));
            streak(mix(base,end,.17),end,width*r.between(.03,.13),look.edge,.62*envelope);
        }
    }

    if(!gun&&trailFor(p.weapon)!=Trail::Smoke&&age<.085){
        const double thrust=(1.-smooth(.024,.085,age))*gain;
        const double reach=clamp(.8+age*23.,.8,2.4)*look.power;
        const Vec3 mouth=pivot-axis*.28;
        plume(mist,mouth,-axis,{},reach,.17,thrust,6+quality,
              {{0.,.31,0xfffdd5,.90},{.19,.77,0xffdc87,.85},{.7,1.,0xe78f47,.37},{1.,.08,0xc5987b,0.}});
        plume(light,mouth,-axis,{},reach*.82,.12,thrust,6+quality,
              {{0.,.63,0xf6faff,.68},{.27,1.,0xffefae,.65},{.85,.47,0xff9124,.38},{1.,.03,0xfe7015,0.}});
        lamp(mouth-axis*.29,thrust*12.);
    }
    // Pressure leaves a puff where the shot was launched. The flash alone
    // rides with the mount. Radar launch haze is white and unlit throughout.
    const double u=age/p.life;
    const bool radar=trailFor(p.weapon)==Trail::Smoke;
    const double falloff=smooth(0.,.04,u)*(1.-smooth(.04,1.,u));
    const double diameter=gun ? look.power*(aa ? 2.05 : 1.25) : 1.30;
    const Tint color=radar ? 0xffffff : gun ? 0xb8b6af : 0xe1dcd4;
    Random gas{p.seed^1327U};
    const int count=gun ? 2+quality : 3+quality;
    for(int i=0;i<count;++i) {
        const Vec3 drift{gas.between(-.8,.8),gas.between(-.8,.8),gas.between(.55,1.8)};
        const Vec3 slip=p.velocity*((1.-std::exp(-age*9.))*.044);
        const Vec3 wash=up*(-(p.mounted&&c.blend>.55?1.9:0.)*age*age);
        const Vec3 at=p.pos+slip+wash+p.dir*(age*(gun ? 4.4 : -3.25))+drift*(diameter*age);
        const double scale=diameter*(.28+.59*std::sqrt(u))*gas.between(.68,1.17);
        const double fade=falloff*smooth(1.7,5.4,(at-c.pos).length())*(cockpit ? .18 : 1.);
        billboard(mist,at,scale,scale*.87,color,fade*(gun ? .24 : .38),gas.sample()*pi+age,1.,true);
    }
}

void Effects::Painter::flare(const Pulse& p) const {
    using namespace fx;
    const double age=std::max(0.,now-p.time);
    const double burn=1.28;
    const Vec3 pos=eject(p.pos,p.velocity,age);
    const double distance=(pos-c.pos).length();
    const double t=age/burn;
    const double wobble=(p.seed%713U)*.01;
    const double size=clamp(distance*.006,.18,1.1);
    if(t<1.) {
        const double fire=(1.-smooth(.46,1.,t))*smooth(.45,2.7,distance);
        const double glow=size*(1.+.19*std::sin(age*67.+wobble));
        billboard(mist,pos,glow*1.58,glow*1.58,0xff8c1e,.96*fire);
        billboard(light,pos,glow*5.4,glow*5.4,0xff691b,.35*fire);
        billboard(light,pos,glow*2.21,glow*2.21,0xffc763,.76*fire);
        billboard(light,pos,glow*.93,glow*.93,0xfffee3,fire);
        billboard(light,pos,glow*3.9,glow*.18,0xffefd4,.56*fire,.19+wobble);
        billboard(light,pos,glow*.14,glow*2.23,0xffd26b,.5*fire,.19+wobble);
        if(quality) {
            const auto prior=eject(p.pos,p.velocity,std::max(0.,age-.035));
            streak(prior,pos,glow*.39,0xffb832,fire);
        }
    }
    Ribbon ribbon{mist,c.pos};
    const double oldTime=std::max(0.,age-.88);
    const double fresh=std::min(burn,age);
    if(fresh<=oldTime) return;
    const int count=11+quality*6;
    for(int i=0;i<=count;++i) {
        const double at=mix(fresh,oldTime,static_cast<double>(i)/count);
        const double lapse=age-at;
        const Vec3 drift=Vec3{std::cos(at*8.+wobble),std::sin(at*4.+wobble),1.17}*(.28*lapse);
        const Vec3 centre=eject(p.pos,p.velocity,at)+drift;
        const Vec3 axis=direction(p.velocity*std::exp(-1.05*at)-up*(9.81*at));
        const double opacity=.68*(1.-smooth(0.,.88,lapse))*(1.-smooth(.81,burn,at))*
                             smooth(.001,.05,at)*smooth(1.,5.,(centre-c.pos).length());
        ribbon.row(centre,axis,.051+.67*lapse,0xffefd5,opacity,.53);
    }
}


void Effects::Painter::water(const Pulse& p,double age) const {
    using namespace fx;
    const bool crash=p.weapon==Weapon::Crash;
    const bool gun=trailFor(p.weapon)==Trail::Tracer&&!shell(p.weapon);
    const double size=crash?4.4:gun?.6*style(p.weapon).power:2.35;
    const double duration=crash?1.94:gun?.86:1.48;
    const double u=age/duration;
    if(u>=1.)return;
    const Vec3 lateral=p.dir-up*p.dir.z;
    const double fade=smooth(.5,3.5,(p.pos-c.pos).length())*(1.-smooth(.39,1.,u));
    const Vec3 foot=p.pos+up*.045;
    for(int ring=0;ring<2;++ring) {
        const double t=u-.084*ring;
        if(t<0.)continue;
        const double radius=size*(.12+2.89*std::sqrt(t));
        const int count=48+16*quality;
        const auto first=static_cast<std::uint32_t>(mist.vertices.size());
        for(int i=0;i<=count;++i) {
            const double a=2.*pi*i/count;
            const Vec3 axis{std::cos(a),std::sin(a),0};
            const double ripple=1.+.057*std::sin(a*7.+p.seed%91)+.035*std::cos(a*11.+1.4*t)+.09*dot(axis,lateral);
            const double island=.16+.74*smooth(-.39,.74,std::cos(a*4.+t)+.46*std::sin(a*15.-4.*t));
            const double alpha=fade*island*(.23+.11*std::cos(a*8.+9.*t))*(1.-t);
            for(int j=0;j<3;++j) {
                const double r=radius*ripple+size*(j-1)*(.075+t*.42);
                vertex(mist,foot+axis*std::max(.01,r)+up*(j==1?.032:0.),up,0xc1e4eb,j==1?alpha:0.);
                if(i&&j) {
                    const auto idx=first+static_cast<std::uint32_t>(3*i+j);
                    quad(mist,idx-4,idx-3,idx-1,idx);
                }
            }
        }
    }
    Random r{p.seed};
    const int drops=(gun?12:56)+quality*(gun?6:21);
    for(int j=0;j<drops;++j){
        const double a=r.sample()*2*pi;
        const Vec3 dir=Vec3{std::cos(a),std::sin(a),0}*r.between(.9,5.6)+lateral*1.52;
        const double born=r.between(.0,.064);
        const double speed=r.between(4.1,10.8);
        const double k=r.between(.53,1.13);
        const double t=u-born;
        if(t<0.)continue;
        const double z=t*(speed-t*11.);
        if(z<.01)continue;
        const Vec3 centre=foot+(dir*t+up*z)*size;
        const double width=(.054+.139*t)*k*size;
        const double f=fade*(1.-smooth(.08,.59,t));
        const Vec3 delta=dir+up*(speed-22.*t);
        Ribbon jet{mist,c.pos};
        jet.row(centre,delta,width*.28,0xf3ffff,.76*f);
        jet.row(centre-delta*(size*std::min(.04,t)),delta,width,0xe1f3fa,.86*f);
        jet.row(centre-delta*(size*std::min(.096,t)),delta,width*.62,0x99bfce,0.);
        billboard(mist,centre,width*1.4,width*1.18,0xeaeeee,f*.8,a);
        if(j%2==0){
            const Vec3 fog=foot+(dir*(.7*t)+up*(.14+1.12*t))*size;
            billboard(mist,fog,size*(.34+t),size*(.67+.78*t),0xbcd1d9,.59*f,a*.16,1.,true);
        }
        if(!gun&&j%3==1){
            const auto spray=foot+(dir*(.82*t)+up*(z*.72))*size;
            billboard(mist,spray,size*(.11+t*.32),size*(.22+z*.43),0xc8dfe0,.61*f,.26*std::cos(a),1.,true);
        }
    }
}
void Effects::Painter::chips(const Pulse& p,double age,double radius) const {
    using namespace fx;
    const bool hard=p.skin==ContactSkin::Metal||p.skin==ContactSkin::Aircraft||p.skin==ContactSkin::Pavement;
    const bool wreck=p.weapon==Weapon::Crash&&!p.scrape;
    const Vec3 n=p.normal;
    const Vec3 x=direction(cross(n,std::abs(n.z)<.91?up:Vec3{0,1,0})),y=cross(n,x);
    const Vec3 shear=p.dir-n*dot(p.dir,n);
    Random r{p.seed^98531U};
    const int count=(wreck?23:hard?7:9)+quality*(wreck?12:4);
    for(int i=0;i<count;++i){
        const double phase=r.sample()*2.*pi;
        const Vec3 axis=x*std::cos(phase)+y*std::sin(phase);
        const double t=age-r.between(.0,.036);
        const double life=r.between(.29,.88)*(wreck?1.74:1.);
        const double span=r.between(.17,.82);
        const double v=r.between(.38,1.);
        const double size=r.between(.037,.13)*(wreck?4.2:clamp(radius,.45,2.3));
        if(t<=0.||t>=life)continue;
        const Vec3 velocity=(axis*span+n*v+shear*(p.scrape?1.3:.69))*(wreck?23.:hard?13.:8.);
        const double air=1.18;
        Vec3 displacement=velocity*(-std::expm1(-air*t)/air)-up*(4.905*t*t);
        // Single low-energy rebound. Reject all fragments behind the face.
        const double depth=dot(displacement,n);
        if(depth<0.) {
            displacement-=n*(depth*1.18);
            if(depth< -1.15)continue;
        }
        const Vec3 tip=p.pos+n*.014+displacement;
        const auto roll=axis*std::cos(13.*t+phase)+n*std::sin(13.*t+phase);
        const double magnitude=size*(1.-smooth(.63,1.,t/life));
        if(magnitude<.005)continue;
        fragment(opaque,tip,roll,magnitude*1.37,magnitude*.32,hard?0x252729:0x544537,hard?0xb8a486:0x967f62);
        if(wreck&&i%3==1) {
            const auto at=tip-velocity*(.012*std::exp(-air*t));
            streak(at,tip,magnitude*.27,0xff842e,.56*(1.-t/life));
        }
    }
}
void Effects::Painter::convoy(const Surroundings& scene) const {
    using namespace fx;
    const auto& terrain=scene.terrain;
    const double reach=910.+quality*365.;
    const Vec3 sunDir{.47/.67,.58/.67,1.};
    for(size_t i=0;i<scene.targets.size();++i) {
        const auto& t=scene.targets[i];
        if(t.hp<=0||t.kind<Unit::AA||(t.kind>Unit::Hauler&&(t.kind!=Unit::Infantry||t.scenery)))continue;
        const auto* model=scene.models.actor(t);
        if(!model||model->silhouette.size()<4||model->silhouette.size()>48)continue;
        const auto& old=i<scene.previous.size()?scene.previous[i]:t;
        const bool blend=old.id==t.id&&old.hp>0&&(t.pos-old.pos).length2()<144.;
        const Vec3 pos=blend?mix(old.pos,t.pos,alpha):t.pos,delta=pos-c.pos;
        if(dot(delta,front)<-12.||delta.length2()>=reach*reach)continue;
        const Quat rot=blend?slerp(old.rot,t.rot,alpha):t.rot;
        const double sheet=terrain.overlay(pos.x,pos.y);
        const double ground=terrain.floor(pos.x,pos.y)+sheet;
        if(ground<=.01||std::abs(pos.z-ground)>6.)continue;
        const double visible=1.-smooth(reach*.54,reach,delta.length());
        const bool lit=!std::isfinite(terrain.trace(pos,pos+sunDir*865.));
        auto drape=[&](Vec3 v){
            v.z=terrain.floor(v.x,v.y)+sheet+.019;
            return v;
        };
        // Two distinct components: soft occlusion directly under the chassis
        // and a directional hull shadow only when the sun can reach the site.
        for(int level=0;level<=(lit?1:0);++level){
            std::array<Vec3,48> points{};
            size_t count=0;
            for(const Vec3& p:model->silhouette){
                Vec3 q=pos+rot.rotate(p);
                if(level)q-=sunDir*std::max(.0,q.z-ground);
                q.z=0.;points[count++]=q;
            }
            std::sort(points.begin(),points.begin()+count,[](Vec3 a,Vec3 b){
                return a.x!=b.x?a.x<b.x:a.y<b.y;
            });
            std::array<Vec3,96> hull{};
            size_t n=0;
            auto append=[&](Vec3 v,size_t lo) {
                while(n>=lo+2&&cross(hull[n-1]-hull[n-2],v-hull[n-1]).z<1.e-7)--n;
                hull[n++]=v;
            };
            for(size_t k=0;k<count;++k)append(points[k],0);
            const size_t lower=n-1;
            for(size_t k=count-1;k-->0;)append(points[k],lower);
            if(n<4)continue;
            --n;
            Vec3 centre{};
            for(size_t k=0;k<n;++k)centre+=hull[k];
            centre/=double(n);
            const auto base=std::uint32_t(mist.vertices.size());
            const double weight=(level?.53:.69)*visible;
            const Tint ink=level?0x17212a:0x0f1216;
            vertex(mist,drape(centre),up,ink,weight);
            for(size_t k=0;k<n;++k){
                const Vec3 d=hull[k]-centre;
                vertex(mist,drape(centre+d*(level?.90:.64)),up,ink,weight*(level?.96:.67));
                vertex(mist,drape(centre+d*(level?1.085:1.16)),up,ink,0.);
            }
            for(size_t k=0;k<n;++k){
                const auto a=base+1+2*std::uint32_t(k),b=base+1+2*std::uint32_t((k+1)%n);
                mist.indices.insert(mist.indices.end(),{base,a,b});quad(mist,a,a+1,b,b+1);
            }
        }
    }
}

void Effects::Painter::mark(const Mark& m) const {
    using namespace fx;
    const double age=now-m.birth;
    if(age<0.||age>=m.life)return;
    const Vec3 delta=m.centre-c.pos;
    const double cutoff=std::min(1240.,m.size*(505.+quality*155.));
    if(delta.length2()>=cutoff*cutoff||dot(delta,front)<-7.||dot(delta,m.n)>0.)return;
    const double strength=m.depth*(1.-smooth(m.life*.67,m.life,age))*
        (1.-smooth(cutoff*.54,cutoff,delta.length()));
    const Tint rim=m.grit?0x493d2c:0x44413b;
    const Tint ash=m.grit?0x322717:0x201e1c;
    const auto start=std::uint32_t(mist.vertices.size());
    vertex(mist,m.centre,m.n,0x110e0c,strength);
    Random rng{m.seed^190711U};
    for(const auto& q:m.rim){
        vertex(mist,mix(m.centre,q,rng.between(.23,.39)),m.n,ash,strength*rng.between(.69,.98));
        vertex(mist,mix(m.centre,q,rng.between(.54,.75)),m.n,rim,strength*rng.between(.18,.48));
        vertex(mist,q,m.n,rim,0.);
    }
    for(int k=0;k<Mark::sides;++k){
        const auto a=start+1+3*k,b=start+1+3*((k+1)%Mark::sides);
        mist.indices.insert(mist.indices.end(),{start,a,b});
        quad(mist,a,a+1,b,b+1);quad(mist,a+1,a+2,b+1,b+2);
    }
}

void Effects::Painter::collision(const Pulse& p) const {
    using namespace fx;
    const double age=std::max(0.,now-p.time);
    const bool kill=p.kind==EventKind::Kill || p.kind==EventKind::Death;
    const bool burst=p.kind==EventKind::Burst;
    if(p.skin==ContactSkin::Water){water(p,age);return;}
    const bool surface=p.skin!=ContactSkin::Air&&p.skin!=ContactSkin::Aircraft;
    const bool soil=p.skin==ContactSkin::Earth||p.skin==ContactSkin::Stone;
    const bool metal=p.kind==EventKind::Hit||p.skin==ContactSkin::Metal||p.scrape;
    const Vec3 normal=p.normal;
    auto outward=[&](Vec3 d){
        if(!surface)return d;
        const double inward=dot(d,normal);
        return d+normal*(std::max(0.,.18-inward)+.36*std::max(0.,-inward));
    };
    const bool gun=trailFor(p.weapon)==Trail::Tracer && !shell(p.weapon);
    const bool explosion=kill || burst || (!gun&&!p.scrape);
    const double dist=(p.pos-c.pos).length();
    const double opacity=smooth(1.1,5.,dist);
    const double clarity=clamp(dist/245.,1.,2.6);
    const double strength=style(p.weapon).power;
    const double radius=p.scrape?.45+1.06*p.force:kill?5.48:burst?2.79:!gun?3.45:(metal?1.01:.82)*strength;
    if((surface||p.skin==ContactSkin::Aircraft)&&age<1.6)chips(p,age,radius);
    if(age<(explosion?.41:.097)) {
        const double impulse=(explosion?(kill?650.:183.):soil?1.3:11.5)*strength;
        lamp(p.pos+normal*std::min(1.6,radius*.43),impulse*std::exp(-(explosion?9.1:34.)*age));
    }
    if(gun && !kill && age<exposure && p.distance>0.)
        tracer(p.weapon,p.pos,p.dir,p.distance,p.velocity.length(),.51*(1.-age/exposure));

    // Irregular overlapping hot lobes. Use both a warm alpha silhouette and
    // a smaller additive centre, so a pale sky doesn't wash the flash away.
    Random flame{p.seed^3557U};
    const int fireballs=kill?8+quality*2:explosion?5+quality:soil?0:metal?2:1;
    const double duration=kill?.42:burst?.23:explosion?.28:metal?.117:.075;
    if(age<duration*1.45) for(int j=0;j<fireballs;++j) {
        const double delay=j ? flame.between(.032,.38)*duration : 0.;
        const double life=j ? duration*flame.between(.63,1.04) : duration;
        const double t=(age-delay)/life;
        const Vec3 drift{flame.between(-1.,1.),flame.between(-1.,1.),flame.between(-.35,1.16)};
        const double speed=j ? flame.between(.71,1.5) : 0.;
        const double factor=j ? flame.between(.36,.80) : 1.15;
        const double spin=flame.sample()*pi;
        if(t<0. || t>=1.) continue;
        const Vec3 centre=p.pos+outward(drift)*(speed*radius*std::sqrt(t))+normal*(surface?.16*radius:0.);
        const double size=radius*factor*(.53+.63*std::sqrt(t))*std::min(1.4,clarity);
        const double fade=opacity*(1.-smooth(.01,1.,t));
        const Tint warm=blendColor(explosion?0xffb239:0xffca83,0xb32c0b,smooth(.04,.75,t));
        const double flicker=spin+.38*t;
        const double bright=fade*(1.-smooth(.12,.77,t));
        billboard(mist,centre,size*1.16,size*.93,warm,fade*.83,flicker,1.,true);
        billboard(light,centre,size*1.46,size*1.15,warm,bright*.40,flicker,1.,true);
        billboard(light,centre,size*.81,size*.76,0xffbc75,bright*.59,flicker,1.,true);
        billboard(light,centre,size*.51,size*.46,0xfff4d7,bright*(1.-smooth(.09,.52,t)),flicker,1.,true);
    }

    // The 30 mm reference hit has many short, individually directed orange
    // filaments. Sample velocity and position at the same sub-tick time.
    if(age<1.05) {
        const int basis=kill ? 82 : burst ? 47 : explosion ? 55 :
                        metal ? static_cast<int>(35.*strength) : 10;
        const int count=soil&&!explosion?2:basis*(7+4*quality)/10;
        Random debris{p.seed^11777U};
        for(int j=0;j<count;++j) {
            const double offset=debris.between(0.,kill ? .09 : .031);
            const double t=age-offset;
            const double life=debris.between(.16,.55)*(kill ? 1.48 : metal ? .87 : 1.);
            const double a=debris.sample()*2.*pi;
            const double slope=debris.between(burst ? -.78 : -.23,burst ? .78 : 1.23);
            const double speed=debris.between(20.,74.)*(kill ? 1.53 : (!metal && gun && !burst) ? .61 : 1.);
            const double salt=debris.sample();
            const double width=debris.between(.018,.056)*clarity;
            if(t<0. || t>=life) continue;
            const double u=t/life;
            Vec3 axis{std::cos(a)*std::cos(slope),std::sin(a)*std::cos(slope),std::sin(slope)};
            if(metal && !kill) axis=direction(axis-p.dir*(.17+.35*salt));
            if(surface) {
                const Vec3 tangent=p.dir-normal*dot(p.dir,normal);
                axis=direction(outward(axis)+tangent*(p.scrape?2.3:.38));
            }
            const double drag=3.25;
            const Vec3 velocity=axis*(speed*std::exp(-drag*t))-up*(9.81*t);
            const Vec3 centre=p.pos+axis*(speed*(-std::expm1(-drag*t)/drag))-up*(4.905*t*t);
            if(surface&&dot(centre-p.pos,normal)<0.)continue;
            const double glow=(1.-smooth(.23,1.,u))*smooth(.85,4.,(centre-c.pos).length());
            const Vec3 start=centre-velocity*((.021+.027*salt)*(.99-.51*u));
            const Tint color=blendColor(0xff7022,0xffefc5,salt*(1.-.54*u));
            streak(start,centre,width*(1.-.44*u),color,glow);
            billboard(light,centre,width*.8,width*.8,0xffcd73,.70*glow);
            if(explosion && j%5==0 && u<.78) {
                const Vec3 spin=Vec3{std::sin(salt+21.*t),std::cos(salt+25.*t),std::sin(a+17.*t)};
                fragment(opaque,centre,spin,(kill ? .37 : .18)*(1.-u),
                         (kill ? .14 : .065)*(1.-u),0x302928,0x86533b);
            }
        }
    }

    // Larger torn skin pieces tumble independently of the short spark
    // shower. Gravity and drag are sampled at visual time, with a contact
    // plane clip so the debris never exits through the wall behind the hit.
    if(kill&&p.weapon==Weapon::Crash&&age<1.46){
        Random flake{p.seed^933881U};
        const Vec3 localU=cross(normal,std::abs(normal.z)<.92?up:Vec3{0,1,0}).unit();
        const Vec3 localV=cross(normal,localU);
        const int pieces=6+quality*3;
        for(int k=0;k<pieces;++k){
            const double elapsed=age-flake.between(.0,.109);
            const double azimuth=flake.between(0.,2.*pi);
            const double ttl=flake.between(.81,1.31);
            const double out=flake.between(3.,13.);
            const double drift=flake.between(4.,15.);
            const double size=flake.between(.093,.48);
            const double tumble=flake.between(4.,20.);
            const double taper=flake.between(.25,.89);
            const auto tone=blendColor(0x1e2124,0x655e56,flake.sample());
            if(elapsed<0||elapsed>=ttl)continue;
            const Vec3 lateral=localU*std::cos(azimuth)+localV*std::sin(azimuth);
            const auto velocity=(normal*out+lateral*drift+up*2.11)*(.61+.39*p.force);
            const auto centre=p.pos+normal*size+velocity*(-std::expm1(-1.47*elapsed)/1.47)
                              -up*(4.905*elapsed*elapsed);
            if(dot(centre-p.pos,normal)<size*.42)continue;
            const auto twist=Quat::axis((normal+lateral)*.707,elapsed*tumble+azimuth);
            const auto span=size*(1.-smooth(.76,1.,elapsed/ttl));
            if(span<.016)continue;
            const Vec3 u=twist.rotate(localU)*span,v=twist.rotate(localV)*(span*taper);
            const auto normalFace=twist.rotate(normal);
            const double shade=.45+.52*std::abs(dot(Vec3{.47,.58,.67},normalFace));
            const auto index=std::uint32_t(opaque.vertices.size());
            const auto sideTone=blendColor(0x101318,tone,shade);
            vertex(opaque,centre-u-v*.81,normalFace,sideTone,1.);
            vertex(opaque,centre+u*.78-v,normalFace,sideTone,1.);
            vertex(opaque,centre-u*.24+v,normalFace,blendColor(sideTone,0xcca07e,.26),1.);
            vertex(opaque,centre+u+v*.63+normalFace*span*.18,normalFace,sideTone,1.);
            quad(opaque,index,index+1,index+2,index+3);
        }
    }
    // Dust rises after the hot impulse. A burst has a longer, darker smoke
    // component than a surface contact. It can persist after the entity dies.
    Random dust{p.seed^65537U};
    const int lobes=kill ? 13+quality*4 : explosion ? 7+quality*2 : metal ? 4+quality : 3;
    for(int j=0;j<lobes;++j) {
        const double offset=dust.between(.012,explosion ? .118 : .065);
        const double life=dust.between(burst ? 1.97 : kill ? 1.12 : .52,
                                       burst ? 2.37 : kill ? 2.23 : explosion ? 1.44 : .99);
        const double t=age-offset,u=t/life;
        const double extent=radius*dust.between(.69,1.53);
        const Vec3 impulse=Vec3{dust.between(-1.4,1.4),dust.between(-1.4,1.4),
                                dust.between(.21,1.7)}*radius;
        const double shape=dust.between(.85,1.3),salt=dust.sample();
        if(u<0. || u>=1.) continue;
        const Vec3 centre=p.pos+outward(impulse)*(-std::expm1(-t*1.42)/1.42)+
                          up*(2.2*t*t)+Vec3{.83,-.34,0}*(t*t)+normal*(surface?.08:0.);
        const double fade=smooth(0.,.103,u)*(1.-smooth(.13,1.,u))*
                          smooth(1.25,4.,(centre-c.pos).length());
        const double size=extent*(.33+1.15*std::sqrt(u));
        const Tint tone=explosion?blendColor(0x28272a,0x766f69,salt):
            soil?blendColor(0x70604c,0xc9b596,salt):blendColor(0x777778,0xd0c6bc,salt);
        const Tint color=explosion?blendColor(0x994125,tone,smooth(.007,.139,u)):tone;
        const double spin=salt*pi+t*.52;
        billboard(mist,centre,size,size*shape,color,fade*(explosion?.93:.67),spin,1.,true);
        if(quality) {
            const Vec3 side=(right*std::cos(spin)+vertical*std::sin(spin))*size*.59;
            billboard(mist,centre+side,size*.65,size*.71,tone,fade*.34,spin+.43,1.,true);
        }
    }
}

} // namespace air
