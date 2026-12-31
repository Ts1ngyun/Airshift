// Airshift | portable geometry + combat regression, no renderer or graphics API.
#include "Effects.h"
#include "LaunchData.h"
#include "Terrain.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace air;
namespace fs=std::filesystem;
int checks=0,groups=0;
const char* group="setup";
void scenario(const char* label) {
    std::cout<<"  "<<label<<'\n';
    group=label;
    ++groups;
}
void require(bool pass,const char* expression,int line) {
    ++checks;
    if(!pass) throw std::runtime_error(std::string(group)+" line "+std::to_string(line)+": "+expression);
}
#define VERIFY(arg) require(bool(arg),#arg,__LINE__)
constexpr Transform off{{},{},0.};
Vec3 point(const Vertex& v) {return {v.x,v.y,v.z};}
bool equal(Vec3 a,Vec3 b,double eps=1.e-7) {return (a-b).length()<eps;}
bool twin(const Surface& a,const Surface& b) {
    return a.indices==b.indices && a.vertices.size()==b.vertices.size() &&
           (a.vertices.empty() || !std::memcmp(a.vertices.data(),b.vertices.data(),
                                                a.vertices.size()*sizeof(Vertex)));
}
bool valid(const Surface& g,bool solid) {
    if(g.indices.size()%3 || (g.vertices.empty() && !g.indices.empty())) return false;
    for(const auto& v:g.vertices) {
        const Vec3 n{v.nx,v.ny,v.nz};
        if(!point(v).valid() || !n.valid() || std::abs(n.length()-1.)>.0001 ||
           !(v.u>=0 && v.v>=0 && v.u<=1 && v.v<=1) || point(v).length2()>1.e9 ||
           (solid && (v.color>>24)!=255U)) return false;
    }
    for(std::size_t i=0;i<g.indices.size();i+=3) {
        const auto a=g.indices[i],b=g.indices[i+1],d=g.indices[i+2];
        if(a>=g.vertices.size() || b>=g.vertices.size() || d>=g.vertices.size() ||
           a==b || b==d || a==d) return false;
        const auto unlit=[&](std::uint32_t k) {
            const auto& v=g.vertices[k];
            return v.u==.5f && v.v==.5f;
        };
        // Never stitch a UV sprite into a neighbouring ribbon.
        if(unlit(a)!=unlit(b) || unlit(a)!=unlit(d)) return false;
    }
    return true;
}
void geometry(const Effects& fx) {
    VERIFY(valid(fx.solid,true));
    VERIFY(valid(fx.smoke,false));
    VERIFY(valid(fx.additive,false));
    for(auto& [w,body]:fx.rounds) {
        VERIFY(w!=Weapon::None && body.pos.valid() && body.scale>0 && body.scale<=36.);
        VERIFY(std::abs(body.rot.length2()-1.)<1.e-8);
    }
}
Camera eye(Vec3 subject,Vec3 offset={0,-120,0}) {
    Camera camera;
    camera.pos=subject+offset;
    const Vec3 d=(-offset).unit();
    camera.rot=Quat::euler(std::atan2(d.y,d.x),std::atan2(d.z,std::hypot(d.x,d.y)),0);
    return camera;
}
double alphaSum(const Surface& g) {
    double out=0;
    for(auto& v:g.vertices) out+=(v.color>>24)/255.;
    return out;
}
std::size_t vertices(const Effects& f) {
    return f.solid.vertices.size()+f.smoke.vertices.size()+f.additive.vertices.size();
}
double axisExtent(const Surface& g,Vec3 origin,Vec3 axis) {
    double result=-1.e9;
    for(auto& v:g.vertices) if(v.u==.5f && v.v==.5f)
        result=std::max(result,dot(point(v)-origin,axis));
    return result;
}
std::pair<double,double> footprint(const Surface& g,const Camera& camera) {
    double left=1.e9,right=-1.e9,bottom=1.e9,top=-1.e9;
    for(const auto& v:g.vertices) {
        double x=0,y=0;
        if(!camera.project(point(v),1920,1080,x,y)) continue;
        left=std::min(x,left);
        right=std::max(x,right);
        top=std::max(y,top);
        bottom=std::min(y,bottom);
    }
    return {std::max(0.,right-left),std::max(0.,top-bottom)};
}
void step(Effects& fx,Ordnance& o,const Jet& jet,int times=1,const WarningView* view=nullptr) {
    for(int k=0;k<times;++k) {
        o.time+=dt;
        fx.tick(jet,o,view);
        o.events.clear();
    }
}
void straight(Effects& fx,Ordnance& o,Weapon w,int steps=130,const WarningView* view=nullptr) {
    Jet jet;
    Shot s;
    s.weapon=w;
    s.id=7;
    s.dir=s.launch={1,0,0};
    s.origin=s.pos={60,0,130};
    s.speed=o.spec(w).speed;
    s.owner=w==Weapon::FootWire ? Unit::Infantry : Unit::Heavy;
    s.enemy=w==Weapon::FootWire;
    if(view){
        if(w==Weapon::AARadar){s.owner=Unit::AA;s.type=5;s.enemy=true;}
        if(w==Weapon::JetRadar||w==Weapon::Rocket70||w==Weapon::JetAir)s.owner=Unit::Jet;
        if(w==Weapon::LaserAT4){s.type=2;s.owner=Unit::Infantry;s.enemy=true;}
    }
    for(int i=0;i<steps;++i) {
        s.prev=s.pos;
        s.age+=dt;
        s.travel+=dt*s.speed;
        s.pos=s.origin+s.dir*s.travel;
        o.shots={s};
        step(fx,o,jet,1,view);
    }
}

void models(const FlightModels& all,const Ordnance& base,const fs::path& dir) {
    scenario("24 weapon profiles x three quality levels x four views, LOD and exact tip placement");
    std::ofstream table;
    if(!dir.empty()) {
        table.open(dir/"profiles.csv");
        table<<"weapon,quality,aspect,range_m,rounds,solid_vertices,alpha_vertices,additive_vertices,"
               "additive_span_x_px,additive_span_y_px,alpha_span_x_px,alpha_span_y_px\n";
    }
    int bound=0,unbound=0;
    for(int k=1;k<=static_cast<int>(Weapon::Hauler);++k) {
        const Weapon w=static_cast<Weapon>(k);
        const Trail mode=trailFor(w);
        const Model* model=all.munition(w);
        if(model) {
            double tip=-100,tail=100;
            for(auto& part:model->parts) for(auto& v:part.geo.vertices) {
                tip=std::max(tip,double(v.x));
                tail=std::min(tail,double(v.x));
            }
            VERIFY(std::abs(tip)<1.e-6 && std::abs(tail+1.)<1.e-6);
            ++bound;
        } else {
            VERIFY(mode==Trail::Tracer);
            ++unbound;
        }
        Ordnance o=base;
        Effects fx;
        straight(fx,o,w,mode==Trail::Tracer ? 40 : 140);
        const Shot ref=o.shots[0];
        const Vec3 pos=mix(ref.prev,ref.pos,.625);
        const Vec3 offsets[]={{120,0,0},{0,5,1},{-230,0,0},{0,-750,100}};
        for(int q=0;q<3;++q) for(int index=0;index<4;++index) {
            const Vec3 offset=offsets[index];
            const Camera c=eye(pos,offset);
            fx.build(c,o,.625,q,off,true);
            geometry(fx);
            VERIFY(fx.rounds.size()==(model ? 1U : 0U));
            if(model) {
                const auto& [id,body]=fx.rounds[0];
                VERIFY(id==w && equal(body.pos,pos) && equal(body.rot.forward(),ref.dir));
                VERIFY(body.scale<=ref.travel);
                VERIFY(equal(body.point({-1,0,0}),pos-ref.dir*body.scale));
            }
            if(mode==Trail::Tracer) {
                VERIFY(!fx.additive.indices.empty() && !fx.smoke.indices.empty());
                VERIFY(std::abs(axisExtent(fx.smoke,pos,-ref.dir)-ref.speed*.04)<.001);
                if(index==1) {
                    VERIFY(footprint(fx.additive,c).second<54.);
                    Camera cockpit=c;
                    cockpit.pilot=true;
                    for(double fov:{35.,65.,86.}) {
                        cockpit.vfov=fov;
                        fx.build(cockpit,o,.625,q,off,true);
                        VERIFY(footprint(fx.additive,cockpit).second<34.);
                    }
                    fx.build(c,o,.625,q,off,true);
                }
            } else if(mode==Trail::Fire) {
                VERIFY(!fx.smoke.indices.empty() && !fx.additive.indices.empty());
                const Vec3 tail=fx.rounds[0].second.point({-1,0,0});
                VERIFY(std::abs(fx.rounds[0].second.scale-1.153496246338*launch::wireScale)<1.e-7);
                VERIFY((pos-tail).length()<.35);
                if(index==2){
                    const auto [width,height]=footprint(fx.smoke,c);
                    VERIFY(width>21. && width<64. && height<width);
                }
                for(const Surface* g:{&fx.smoke,&fx.additive}) {
                    const double forward=axisExtent(*g,tail,ref.dir);
                    VERIFY(std::abs(forward)<.0001);
                    VERIFY(axisExtent(*g,tail,-ref.dir)>.10);
                    VERIFY(std::all_of(g->vertices.begin(),g->vertices.end(),[](auto& v){return v.u==.5f;}));
                }
            } else {
                VERIFY(!fx.smoke.indices.empty());
                if(mode==Trail::Smoke) {
                    VERIFY(fx.additive.indices.empty() && alphaSum(fx.smoke)>0.);
                    VERIFY(std::all_of(fx.smoke.vertices.begin(),fx.smoke.vertices.end(),
                                       [](auto& v){return (v.color&0xffffffU)==0xffffffU;}));
                } else if(mode==Trail::Point) {
                    VERIFY(!fx.additive.indices.empty());
                    const auto [dx,dy]=footprint(fx.additive,c);
                    VERIFY(dx>=12 && dy>=9 && dx<=46 && dy<=44);
                } else VERIFY(fx.additive.indices.empty());
            }
            if(table.is_open()) {
                const auto [ax,ay]=footprint(fx.additive,c);
                const auto [sx,sy]=footprint(fx.smoke,c);
                table<<k<<','<<q<<','<<index<<','<<offset.length()<<','<<fx.rounds.size()<<','
                     <<fx.solid.vertices.size()<<','<<fx.smoke.vertices.size()<<','<<fx.additive.vertices.size()
                     <<','<<ax<<','<<ay<<','<<sx<<','<<sy<<'\n';
            }
            fx.build(c,o,.625,q,off,false);
            VERIFY(fx.smoke.indices.empty() && fx.additive.indices.empty());
            VERIFY(model ? fx.rounds.size()==1 : !fx.solid.indices.empty());
            VERIFY(equal(o.shots[0].pos,ref.pos) && o.shots[0].travel==ref.travel);
        }
    }
    VERIFY(bound==18 && unbound==6);
    std::cout<<"    288 profile/view combinations, "<<bound<<" model bindings, "<<unbound<<" solid slug profiles\n";
}

void flight(const Ordnance& base,const WarningView& settings) {
    scenario("identical wire flame geometry for both owners, transport through vertical and backward headings");
    Effects foot,helicopter;
    Ordnance a=base,b=base;
    // The handoff has different motor speeds. Present exactly the same
    // pose to both renderers for a byte comparison of the common plume.
    straight(helicopter,a,Weapon::Wire,80);
    b=a;
    b.shots[0].weapon=Weapon::FootWire;
    b.shots[0].enemy=true;
    b.shots[0].owner=Unit::Infantry;
    foot.tick(Jet{},b);
    const Camera c=eye(a.shots[0].pos);
    for(int i=0;i<79;++i) foot.tick(Jet{},b);
    for(double alpha:{0.,.125,.5,1.}) {
        foot.build(c,b,alpha,2,off,true);
        helicopter.build(c,a,alpha,2,off,true);
        VERIFY(twin(foot.smoke,helicopter.smoke) && twin(foot.additive,helicopter.additive));
        const auto old=helicopter;
        helicopter.build(c,a,alpha,2,off,true);
        VERIFY(twin(old.smoke,helicopter.smoke) && twin(old.additive,helicopter.additive));
    }
    Shot& s=b.shots[0];
    Quat before=foot.rounds[0].second.rot;
    for(int i=1;i<=360;++i) {
        s.dir={std::cos(i*rad),0,std::sin(i*rad)};
        s.prev=s.pos;
        s.pos+=s.dir*.56;
        s.travel+=.56;
        step(foot,b,Jet{});
        foot.build(c,b,1,0,off,true);
        geometry(foot);
        const auto body=foot.rounds.at(0).second;
        VERIFY(equal(body.rot.forward(),s.dir));
        VERIFY(std::abs(dot(before,body.rot))>.999);
        const auto end=body.point({-1,0,0});
        VERIFY(std::abs(axisExtent(foot.smoke,end,s.dir))<.0001);
        before=body.rot;
    }

    scenario("smoke persists in world space, then exits on visual time only");
    // trail-styles.js:105-109. Only the jet uses client212 bounds.
    // vapour.js:5,59 and flight-fx.js:17-19 specify the AA and rush lifetimes.
    for(auto [w,span]:std::array<std::pair<Weapon,double>,5>{{
         {Weapon::AARadar,.48},{Weapon::JetRadar,1.4},{Weapon::JetAir,1.2},
         {Weapon::Rocket70,.35},{Weapon::LaserAT4,.48*.46}}}) {
        Effects f;
        Ordnance o=base;
        straight(f,o,w,130,&settings);
        const auto ref=o.shots[0];
        o.shots.clear();
        CombatEvent end{EventKind::Expire,w,ref.pos+Vec3{1,0,0}};
        end.id=ref.id;
        end.distance=ref.travel+1;
        o.events={end};
        const Camera view=eye(ref.pos);
        int last=0;
        for(int k=0;k<220;k++) {
            step(f,o,Jet{});
            f.build(view,o,1.,0,off,true);
            VERIFY(f.rounds.empty() && f.additive.indices.empty());
            if(k==0) VERIFY(!f.smoke.indices.empty());
            if(!f.smoke.indices.empty()) last=k;
        }
        VERIFY(std::abs(last*dt-span)<.07);
        std::cout<<"    profile="<<int(w)<<" final smoke strip at "<<last*dt<<" s (window "<<span<<")\n";
    }
}

void mixed(const Ordnance& base) {
    scenario("off-screen stinger plus infantry wire and unacquired radar before and after X");
    Jet jet;
    jet.pos={0,0,150};
    CombatInput in;
    in.pos=jet.pos;
    in.threats={{7,{-253,-12,150},0,Unit::Infantry,.05},
                {1,{-280,15,150},0,Unit::Infantry,.8},
                {8,{-541,35,150},0,Unit::Jet,.05}};
    Ordnance o=base;
    std::vector<Target> targets;
    Effects f;
    Camera c;
    c.bodyPos=jet.pos;
    c.pos=jet.pos+Vec3{4.,0.,.87};
    for(int k=0;k<183;++k) {
        c.pilot=k%2==0;
        in.flare=k==137;
        o.step(in,targets);
        in.threats.clear();
        f.tick(jet,o);
        f.build(c,o,.51,k%3,off,true);
        const auto warned=[&](Weapon w){
            return std::any_of(o.alerts.begin(),o.alerts.end(),[&](const Alert& a){return a.weapon==w;});
        };
        VERIFY(warned(Weapon::Stinger)==(k<137));
        VERIFY(!warned(Weapon::FootWire));
        VERIFY(!warned(Weapon::JetRadar));
        for(const auto& m:o.shots)if(m.weapon==Weapon::JetRadar){
            VERIFY((m.prev-in.pos).length()>300.||o.flareLeft>0.);
            VERIFY(!m.captured);
        }
        if(k<99) continue;
        VERIFY(f.rounds.size()==3 && o.shots.size()==3);
        for(std::size_t i=0;i<o.shots.size();++i) {
            const Shot& shot=o.shots[i];
            VERIFY(shot.weapon==f.rounds[i].first);
            VERIFY(dot(shot.pos-c.pos,c.rot.forward())<0.);
            VERIFY(shot.diverted==(k>=137 && shot.weapon==Weapon::Stinger));
        }
        VERIFY(!f.additive.indices.empty() && !f.smoke.indices.empty());
        f.build(c,o,.51,0,off,false);
        VERIFY(f.rounds.size()==3 && f.additive.indices.empty() && f.smoke.indices.empty());
    }
}

void feedback(const Ordnance& base) {
    const Vec3 pos{60.,0.,150.};
    const Camera c=eye(pos);
    scenario("cockpit flash attenuation, AA 30 duration, warm muzzle smoke, timed airburst");
    for(auto [w,lifetime]:std::array<std::pair<Weapon,double>,5>{{
          {Weapon::Cannon20,.030},{Weapon::Cannon25,.034},{Weapon::Cannon30,.040},
          {Weapon::AA30,.045},{Weapon::Runner20,.030}}}) {
        Ordnance o=base;
        Effects f;
        CombatEvent e{EventKind::Launch,w,pos,{1,0,0}};
        o.events={e};
        step(f,o,Jet{});
        f.build(c,o,.2,1,off,true);
        const double energy=alphaSum(f.additive);
        VERIFY(energy>0.);
        Camera pilot=c;
        pilot.pilot=true;
        f.build(pilot,o,.2,1,off,true);
        VERIFY(alphaSum(f.additive)>0. && alphaSum(f.additive)<energy*.4);
        int count=0;
        for(int i=0;i<120;++i) {
            f.build(c,o,0.,1,off,true);
            geometry(f);
            if(!f.additive.indices.empty()) ++count;
            if(i==11) VERIFY(!f.smoke.indices.empty());
            step(f,o,Jet{});
        }
        VERIFY(std::abs(count*dt-lifetime)<=dt+1.e-7);
        VERIFY(vertices(f)==0);
        o.events={{EventKind::Hot,w,pos,{1,0,0}}};
        step(f,o,Jet{},28);
        f.build(c,o,.75,1,off,true);
        VERIFY(!f.additive.indices.empty() && !f.smoke.indices.empty());
        f.reset();
        f.build(c,o,1.,1,off,true);
        VERIFY(vertices(f)==0);
    }

    scenario("overlapping hit and kill deduplicated, debris, surface dust, airburst and expiration");
    for(EventKind kind:{EventKind::Hit,EventKind::Impact,EventKind::Kill,EventKind::Burst}) {
        Ordnance o=base;
        Effects f;
        const Weapon w=kind==EventKind::Burst ? Weapon::Runner20 : Weapon::Cannon30;
        CombatEvent e{kind,w,pos,{1,0,0}};
        e.id=29;
        e.distance=130;
        o.events={e};
        step(f,o,Jet{},8);
        f.build(c,o,.75,2,off,true);
        const auto high=vertices(f);
        geometry(f);
        VERIFY(!f.additive.indices.empty() && !f.smoke.indices.empty());
        if(kind==EventKind::Kill) {
            Ordnance second=base;
            Effects duplicate;
            second.events={e,e};
            second.events[0].kind=EventKind::Hit;
            step(duplicate,second,Jet{},8);
            duplicate.build(c,second,.75,2,off,true);
            VERIFY(!f.solid.indices.empty());
            VERIFY(twin(f.additive,duplicate.additive) && twin(f.smoke,duplicate.smoke) && twin(f.solid,duplicate.solid));
        }
        f.build(c,o,.75,0,off,true);
        VERIFY(vertices(f)<high);
        step(f,o,Jet{},185);
        f.build(c,o,.75,0,off,true);
        if(kind==EventKind::Burst) VERIFY(!f.smoke.indices.empty());
        VERIFY(f.additive.indices.empty());
        step(f,o,Jet{},122);
        f.build(c,o,1.,0,off,true);
        VERIFY(vertices(f)==0);
    }
}

void power(const Ordnance& base,const Jet& loaded,const FlightModels& models) {
    scenario("animated F-45A nozzle, dark cruise to afterburner, hover articulation, X flare fan");
    Jet jet=loaded;
    jet.reset({0,0,178});
    Effects f;
    Ordnance o=base;
    const Model* aircraft=models.airframe(Unit::Jet);
    VERIFY(aircraft);
    const Part* part=aircraft->find("vtol_nozzle");
    VERIFY(part);
    const Transform mount{{-6.234,0,.016},Quat::euler(pi,0,0)};
    auto socket=[&](double progress) {
        Motion motion; motion.blend=progress;
        return Transform{jet.pos,jet.rot}*aircraft->pose(*part,motion)*mount;
    };
    const Transform idle=socket(0.);
    Camera c=jet.camera();
    step(f,o,jet,60);
    f.build(c,o,.5,0,idle,true);
    const double cold=axisExtent(f.additive,idle.pos,idle.rot.forward());
    const double energy=alphaSum(f.additive);
    VERIFY(cold>.18 && cold<.20);
    jet.boost=true;
    jet.throttle=1.;
    jet.pitchRate=.8;
    for(int i=0;i<90;++i) {
        jet.pos.x+=.77;
        step(f,o,jet);
    }
    const auto lit=socket(0.);
    c.bodyPos=jet.pos;
    c.pos=jet.pos+Vec3{-25.,0.,3.};
    f.build(c,o,.5,0,lit,true);
    const double boost=axisExtent(f.additive,lit.pos,lit.rot.forward());
    VERIFY(boost>8.1 && boost<9.);
    VERIFY(alphaSum(f.additive)>energy*5.);
    VERIFY(!f.smoke.indices.empty());
    geometry(f);
    const auto hover=socket(1.);
    c.blend=1.;
    f.build(c,o,.5,0,hover,true);
    const double down=axisExtent(f.additive,hover.pos,hover.rot.forward());
    VERIFY(std::abs(down/boost-.28)<.001 && dot(hover.rot.forward(),lit.rot.forward())<.8);
    VERIFY(f.smoke.indices.empty());
    for(const auto& v:f.additive.vertices) if(v.u==.5f) {
        const Vec3 p=point(v)-hover.pos;
        VERIFY(dot(p,hover.rot.forward())>-.0001 && cross(p,hover.rot.forward()).length()<.55);
    }
    std::cout<<"    axial envelope idle="<<cold<<" m, boost="<<boost<<" m, nozzle down="<<down<<" m\n";
    f.build(c,o,.7,2,off,true);
    VERIFY(vertices(f)==0);
    o.events={{EventKind::Flare,Weapon::None,jet.pos}};
    jet.vel={89,0,0};
    step(f,o,jet,70);
    f.build(c,o,.5,0,off,true);
    VERIFY(f.additive.vertices.size()==10*20 && !f.smoke.indices.empty());
    VERIFY(std::any_of(f.additive.vertices.begin(),f.additive.vertices.end(),[](auto& v){return v.y<-3;}));
    VERIFY(std::any_of(f.additive.vertices.begin(),f.additive.vertices.end(),[](auto& v){return v.y>3;}));
    geometry(f);
    step(f,o,jet,280);
    f.build(c,o,1.,1,off,true);
    VERIFY(vertices(f)==0);
}

void terrain(const Terrain& map,const Ordnance& base) {
    scenario("coast.grid ridge blocks line of sight and is the first physical wire impact");
    TerrainQuery world;
    world.floor=[&](double x,double y){return map.floor(x,y);};
    world.trace=[&](Vec3 a,Vec3 b){return map.trace(a,b);};
    Vec3 a{},b{};
    double block=0;
    for(double y=-map.extentY+30;y<map.extentY-30 && block==0;y+=25.) {
        for(double x=-map.extentX+30;x<map.extentX-430;x+=20.) {
            double z=std::max(map.floor(x,y),map.floor(x+390.,y))+45.;
            if(map.floor(x+190.,y)<=z+5.) continue;
            a={x,y,z}; b={x+390.,y,z};
            const double hit=map.trace(a,b);
            if(hit>45 && hit<330) {block=hit; break;}
        }
    }
    VERIFY(block>0.);
    CombatInput in;
    // a and b describe the sight line over the ridge. ASUE starts its shot
    // 0.8 m above the aircraft. Put that muzzle on the measured chord.
    in.pos=a-Vec3{0,0,.8};
    in.customAim=true;in.muzzle=a;in.aimOrigin=a;in.aimDir=(b-a).unit();
    in.weapon=Weapon::JetAir;
    in.fire=true;
    in.threats={{1,b,0,Unit::Infantry,0.}};
    std::vector<Target> targets{{13,Unit::Jet,b}};
    Ordnance o=base;
    o.step(in,targets,world);
    VERIFY(o.lock==0. && o.shots.empty() && o.alerts.empty());
    in.threats.clear();
    in.craft=Unit::Heavy;
    in.weapon=Weapon::Wire;
    Effects shown,hidden;
    Jet jet;
    jet.pos=a;
    Ordnance offscreen=o;
    std::vector<Target> duplicate=targets;
    bool impact=false;
    for(int i=0;i<490 && !impact;++i) {
        o.step(in,targets,world);
        offscreen.step(in,duplicate,world);
        in.fire=false;
        shown.tick(jet,o);
        hidden.tick(jet,offscreen);
        const auto c=eye(a);
        shown.build(c,o,.5,1,off,true);
        hidden.build(c,offscreen,.5,1,off,false);
        VERIFY(o.hp==offscreen.hp && o.hits==offscreen.hits && o.alerts.empty());
        VERIFY(o.shots.size()==offscreen.shots.size() && o.events.size()==offscreen.events.size());
        VERIFY(shown.rounds.size()==hidden.rounds.size() && hidden.additive.indices.empty());
        if(!o.shots.empty()) VERIFY(equal(o.shots[0].pos,offscreen.shots[0].pos));
        for(auto& e:o.events) if(e.kind==EventKind::Impact) {
            VERIFY(e.weapon==Weapon::Wire && std::abs(e.distance-block)<.0001);
            VERIFY(equal(e.pos,a+Vec3{block,0,0},.001));
            VERIFY(!shown.additive.indices.empty() && shown.rounds.empty());
            impact=true;
        }
    }
    VERIFY(impact && targets[0].hp==100 && duplicate[0].hp==100 && o.hits==0);
    std::cout<<"    origin "<<a.x<<", "<<a.y<<", "<<a.z<<" m | first obstruction "<<block<<" m\n";
}

void sockets(const Ordnance& base,const FlightModels& models) {
    scenario("moving gun mounts use authored turret and barrel pivots, not chassis centres");
    double peak=0,largestAngle=0;
    const std::pair<Unit,Weapon> cases[]={{Unit::AA,Weapon::AA30},{Unit::Tank,Weapon::Tank},
                                          {Unit::Hauler,Weapon::Hauler},{Unit::LightTank,Weapon::LightTank}};
    for(const auto [kind,weapon]:cases) {
        const Model* model=models.airframe(kind);
        VERIFY(model);
        const Part* turret=model->find("turret");
        const Part* barrel=model->find("barrel");
        VERIFY(turret && barrel);
        Vec3 lo{100,100,100},hi=-lo;
        for(const Vertex& v:barrel->geo.vertices) hi.x=std::max(hi.x,double(v.x));
        for(const Vertex& v:barrel->geo.vertices) if(v.x>hi.x-.03) {
            lo.y=std::min(lo.y,double(v.y)); lo.z=std::min(lo.z,double(v.z));
            hi.y=std::max(hi.y,double(v.y)); hi.z=std::max(hi.z,double(v.z));
        }
        const Vec3 tip{hi.x,(lo.y+hi.y)*.5,(lo.z+hi.z)*.5};
        {
            Target vehicle{97,kind,{20,38,65},{11,-5,0}};
            vehicle.rot=Quat::euler(-.83,.08,-.14);
            std::vector<Target> live{vehicle};
            CombatInput in;
            in.pos={170,45,123};
            in.aaFire=in.roadFire=true;
            Ordnance launched=base;
            launched.step(in,live);
            VERIFY(!launched.events.empty() && !launched.shots.empty());
            const CombatEvent& trigger=launched.events.front();
            VERIFY(trigger.kind==EventKind::Launch && trigger.weapon==weapon);
            VERIFY(equal(trigger.sourceVel,vehicle.vel) && dot(trigger.sourceRot,vehicle.rot)>.999999);
            VERIFY(equal(trigger.pos,vehicle.pos) && equal(launched.shots[0].origin,vehicle.pos));
        }
        for(int q=0;q<=2;++q) for(double yaw:{-2.08,.53,2.77}) {
            const Vec3 origin{20,38,65},velocity{11,-5,0};
            Jet jet;
            jet.pos={170,45,129};
            Ordnance o=base;
            Effects f;
            CombatEvent event{EventKind::Launch,weapon,origin,{1,0,0}};
            event.enemy=true;
            event.sourceRot=Quat::euler(yaw,.08,-.14);
            event.sourceVel=velocity;
            o.events={event};
            step(f,o,jet);
            for(int k=0;k<3;++k) {
                Camera c=eye(origin);
                c.bodyPos=jet.pos+Vec3{0.,k*2.,0.};
                f.build(c,o,.5,q,off,true);
                geometry(f);
                const int sides=6+2*q;
                const auto& ring=f.additive.vertices;
                VERIFY(ring.size()>=std::size_t(2*sides));
                Vec3 a{},b{};
                for(int j=0;j<sides;++j) {
                    a+=point(ring[j]);
                    b+=point(ring[j+sides]);
                }
                a/=sides; b/=sides;
                const Vec3 axis=(b-a).unit();
                const Vec3 measured=a-axis*((point(ring.front())-a).length()*.5);
                const Transform frame{origin+velocity*((k-.5)*dt),event.sourceRot};
                const Vec3 v=frame.rot.conj().rotate(c.bodyPos-frame.pos)-turret->pivot;
                auto pivot=[](const Part& part,double angle) {
                    const Quat r=Quat::axis(part.axis,angle);
                    return Transform{part.pivot-r.rotate(part.pivot),r};
                };
                const auto head=pivot(*turret,std::atan2(v.y,v.x));
                const auto gun=pivot(*barrel,clamp(std::atan2(v.z,std::hypot(v.x,v.y)),-.14,1.42));
                const auto expected=frame*head*gun;
                const double gap=(expected.point(tip)-measured).length();
                const double angle=std::acos(clamp(dot(axis,expected.rot.forward()),-1,1))/rad;
                peak=std::max(peak,gap); largestAngle=std::max(largestAngle,angle);
                VERIFY(gap<.0001 && angle<.003);
                step(f,o,jet);
            }
        }
    }
    std::cout<<"    108 mesh poses, muzzle error <="<<peak*1.e3<<" mm, axis <="<<largestAngle<<" degrees\n";
}

void aa(const Ordnance& base) {
    scenario("AA 30 thermal stop and recovery with harmless visible practice rounds");
    CombatInput in;
    in.aaAccuracy=0.;
    in.aaFire=true;
    in.pos={0,0,120};
    Jet jet;
    jet.pos=in.pos;
    std::vector<Target> vehicles{{84,Unit::AA,{215.,0.,12.}}};
    Ordnance o=base;
    Effects f;
    double hot=0,cooled=0;
    int launches=0;
    for(int i=0;i<1240;++i) {
        o.step(in,vehicles);
        f.tick(jet,o);
        f.build(eye(in.pos),o,.65,0,off,true);
        if(i%4==0) geometry(f);
        for(auto& e:o.events) {
            if(e.kind==EventKind::Launch) {
                ++launches;
                VERIFY(!hot || cooled>0);
                VERIFY(e.weapon==Weapon::AA30 && !f.additive.indices.empty());
            } else if(e.kind==EventKind::Hot) {
                hot=e.time;
                VERIFY(launches==29);
            } else if(e.kind==EventKind::Cooled) cooled=e.time;
        }
    }
    VERIFY(hot>0. && std::abs(cooled-hot-4.)<1.e-6 && launches>29);
    VERIFY(o.hp==100 && o.alerts.empty() && o.losses.empty());
    std::cout<<"    hot="<<hot<<" s, recovered="<<cooled<<" s, launches="<<launches<<"\n";
}

void replay(const Jet& loaded,const Ordnance& base,const fs::path& dir) {
    scenario("camera shake, 30/60/120 display grouping and effect quality never alter combat");
    std::ofstream report;
    if(!dir.empty()) {
        report.open(dir/"replay.csv");
        report<<"fps,quality,ticks,draws,peak_vertices,geometry_us_median,geometry_us_p95,"
                "fired,hits,kills,hp,final_live_rounds\n";
    }
    using Clock=std::chrono::steady_clock;
    for(const int fps:{30,60,120}) {
        Jet a=loaded,b=loaded;
        a.cfg.shake=false;
        b.cfg.shake=true;
        a.reset({0,0,340});
        b.reset({0,0,340});
        Ordnance clean=base,test=base;
        std::vector<Target> targets{{1,Unit::Light,{166,0,340},{},14,10000}};
        std::vector<Target> duplicate=targets;
        Effects f;
        const int q=fps==30 ? 0 : fps==60 ? 1 : 2;
        std::size_t peak=0;
        std::vector<double> times;
        bool shaken=false;
        for(int k=0;k<960;++k) {
            JetInput u;
            u.throttle=k>200 ? 1. : 0.;
            u.boost=k>265 && k<562;
            u.pitch=(k>220 && k<280) ? .21 : 0.;
            u.roll=(k>330 && k<451) ? .36 : 0.;
            u.look=k>=477 && k<575;
            u.zoom=k>85 && k<167;
            u.dx=u.look ? 2. : 0.;
            u.view=k==304 || k==630;
            a.step(u); b.step(u);
            auto update=[&](Jet& jet,Ordnance& combat,std::vector<Target>& actors){
                const Camera cam=jet.camera(1.);
                CombatInput in;
                in.pos=jet.pos;
                in.vel=jet.vel;
                in.rot=jet.rot;
                in.weapon=k<209 ? Weapon::Cannon25 : k<444 ? Weapon::Cannon30 :
                          k<580 ? Weapon::JetRadar : Weapon::Rocket70;
                in.fire=k<162 || (k>=220 && k<385) || k==470 || (k>=640 && k<800);
                in.customAim=true;
                in.aimOrigin=cam.aimOrigin;
                in.aimDir=cam.aimDir;
                in.muzzle=cam.aimOrigin+jet.rot.right()*.61;
                in.flare=k==291;
                if(k==0) {
                    in.threats={{7,{-510,-57,290},0,Unit::Infantry,.42},
                                {1,{-281,20,315},0,Unit::Infantry,1.12}};
                }
                combat.step(in,actors);
            };
            update(a,clean,targets);
            update(b,test,duplicate);
            f.tick(b,test);
            if(k%(120/fps)==0) {
                const auto camera=b.camera(.5);
                const Transform socket{camera.bodyPos-camera.bodyRot.forward()*6.3,
                                       camera.bodyRot*Quat::euler(pi,0,0),1.};
                const auto start=Clock::now();
                f.build(camera,test,.5,q,socket,true);
                const auto end=Clock::now();
                times.push_back(std::chrono::duration<double,std::micro>(end-start).count());
                peak=std::max(peak,vertices(f));
                geometry(f);
                auto snapshot=f;
                f.build(camera,test,.5,q,socket,false);
                VERIFY(f.smoke.indices.empty() && f.additive.indices.empty());
                f.build(camera,test,.5,q,socket,true);
                VERIFY(twin(f.additive,snapshot.additive) && twin(f.smoke,snapshot.smoke));
                // The visual pulse can translate the projection by at most 2 px
                // at 1080p. Even the render camera must stay rigid relative to the hull.
                const auto stable=a.camera(.5);
                const double displacement=1080.*std::hypot(camera.offsetX-stable.offsetX,
                                                            camera.offsetY-stable.offsetY);
                VERIFY(equal(camera.pos,stable.pos,1.e-12) &&
                       std::abs(dot(camera.rot,stable.rot))>.999999999 &&
                       std::abs(camera.vfov-stable.vfov)<1.e-12);
                VERIFY(displacement<=2.000001);
                shaken=shaken || displacement>.001;
            }
            VERIFY(equal(a.pos,b.pos,1.e-12) && equal(a.camera().aimDir,b.camera().aimDir,1.e-12));
            VERIFY(test.shots.size()==clean.shots.size() && test.alerts.size()==clean.alerts.size());
            VERIFY(test.events.size()==clean.events.size() && test.hp==clean.hp);
            VERIFY(test.hits==clean.hits && test.kills==clean.kills && test.fired==clean.fired);
            VERIFY(targets[0].hp==duplicate[0].hp);
            bool identical=true;
            for(std::size_t i=0;i<test.shots.size();++i) {
                const Shot& x=test.shots[i];
                const Shot& y=clean.shots[i];
                identical=identical && x.id==y.id && x.weapon==y.weapon && x.travel==y.travel &&
                          equal(x.pos,y.pos,1.e-12) && equal(x.dir,y.dir,1.e-12);
            }
            VERIFY(identical);
        }
        VERIFY(test.hits>0 && test.fired>=20 && test.hp>0 && shaken && peak>50);
        std::sort(times.begin(),times.end());
        const double median=times[times.size()/2],p95=times[times.size()*95/100];
        if(report.is_open()) report<<fps<<','<<q<<",960,"<<times.size()<<','<<peak<<','<<median<<','
                                   <<p95<<','<<test.fired<<','<<test.hits<<','<<test.kills<<','
                                   <<test.hp<<','<<test.shots.size()<<'\n';
        std::cout<<"    "<<fps<<" Hz q="<<q<<" CPU build median / p95 "<<median<<" / "<<p95
                 <<" us, peak="<<peak<<" vertices, shots="<<test.fired<<" hits="<<test.hits<<'\n';
    }
}

} // namespace

int main(int argc,char** argv) {
    try {
        const fs::path dir=argc>1 ? argv[1] : "AirshiftUE/Content/Flight";
        const fs::path report=argc>2 ? argv[2] : "";
        if(!report.empty()) fs::create_directories(report);
        Jet jet;
        Ordnance ord;
        Terrain map;
        FlightModels all;
        std::string problem;
        VERIFY(jet.load(dir/"curves.dat"));
        VERIFY(ord.load(dir/"ordnance.dat"));
        VERIFY(map.load(dir));
        if(!all.load(dir,problem)) throw std::runtime_error(problem);
        std::cout<<"Airshift portable flight effects | CPU geometry, not a GPU benchmark\n";
        models(all,ord,report);
        WarningView settings;
        VERIFY(settings.load(dir/"profile.dat"));
        flight(ord,settings);
        mixed(ord);
        feedback(ord);
        power(ord,jet,all);
        terrain(map,ord);
        sockets(ord,all);
        aa(ord);
        replay(jet,ord,report);
        std::cout<<"PASS "<<groups<<" groups / "<<checks<<" checks\n";
    } catch(const std::exception& error) {
        std::cerr<<"FAIL "<<error.what()<<'\n';
        return 1;
    }
}
