// Airshift · 2.1.3 training rules, ported from the supplied project.
// Numeric rows are private local data. Distances are in simulated metres.
#include "Ordnance.h"
#include "LaunchData.h"
#include "WeaponRanges.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include "FlightTables.h"
#include <limits>
#include <locale>
#include <string>
#include <utility>

namespace air {
static_assert(launch::wireRange==reach::get(Weapon::Wire).distance);
namespace ord {
struct TrackingRow {bool ignoreLow=false;double base=0,jet=0,transport=0,cone=0;bool autoUnlock=false;};
#include "TrackingFields.inl"
#include "TrainingFields.inl"
constexpr double eps = 1.e-8;
constexpr double inf = std::numeric_limits<double>::infinity();
constexpr int idx(Weapon w) {
    const int k = static_cast<int>(w);
    return k > 0 && k < static_cast<int>(Weapon::Count) ? k : 0;
}
constexpr int unitIndex(Unit u) {
    const int k = static_cast<int>(u);
    return k > 0 && k < static_cast<int>(Unit::Count) ? k : 0;
}
constexpr bool radar(Weapon w) { return w==Weapon::JetRadar || w==Weapon::AARadar; }
constexpr bool laser(Weapon w) { return w==Weapon::LaserAT4 || w==Weapon::Javelin; }
constexpr bool chase(Weapon w) { return w==Weapon::AirMissile || w==Weapon::JetAir; }
// This allowlist deliberately has no "silent" motor flag. A visual trail, a gun
// report, a projectile and a live lock each have their own admission condition.
constexpr bool usesLock(Weapon w) {
    return w==Weapon::Stinger || w==Weapon::AAPair || laser(w) || chase(w);
}
constexpr bool alarmable(const Shot& s) {
    if(!s.enemy || s.type<=0 || s.diverted || s.dismissed) return false;
    // Only an attached lock or a terminal seeker can address the RWR.
    // In particular, neither a wire motor nor an AT4 launch is a lock.
    return usesLock(s.weapon) || (radar(s.weapon) && (s.captured || s.wasSignalled));
}
constexpr bool playerWeapon(Weapon w) {
    return (w>=Weapon::MG762 && w<=Weapon::Vehicle) || w==Weapon::JetAir;
}

const Target* find(const std::vector<Target>& targets, int id) {
    if(id<=0) return nullptr;
    for(const auto& t:targets) if(t.id==id && t.hp>0) return &t;
    return nullptr;
}

double floorAt(const TerrainQuery& world, Vec3 p) {
    if(world.under)return world.under(p);
    return world.floor ? world.floor(p.x, p.y) : 0.;
}
bool low(const TerrainQuery& world, Vec3 p, Unit kind) {
    return isAirUnit(kind) && kind!=Unit::Transport && p.z-floorAt(world,p)<=30.+eps;
}

bool clearLine(const TerrainQuery& world, Vec3 a, Vec3 b, double margin=0.) {
    // exercise.js visible uses margin 0. targetAt/arcTarget and nextEffect
    // use the map's default two metres at the far end (valley.js).
    // Floor-only harnesses have no blockers, just like the original JS.
    if(!world.trace) return true;
    const double length=(b-a).length();
    return length<1.e-6 || world.trace(a,b)>=length-margin;
}

// course-length.js: a tangent is not an entry. Ordinary non-wire rounds
// instead use the nearest projection on the current segment (flight.js).
double segmentEntry(Vec3 offset, Vec3 path, double radius, double length) {
    const double along=dot(offset,path);
    if(along<-radius || along>length+radius) return inf;
    const double inside=radius*radius-std::max(0.,offset.length2()-along*along);
    if(inside<=0) return inf;
    const double reach=std::sqrt(inside);
    if(along+reach<0 || along-reach>length) return inf;
    return std::max(0.,along-reach);
}

double obstruction(const TerrainQuery& world, Vec3 from, Vec3 path, double distance) {
    const auto stops=[&](double d) {
        const auto point=from+path*d;
        return point.z<floorAt(world,point) || !clearLine(world,from,point);
    };
    if(!stops(distance)) return inf;
    double a=0,b=distance;
    for(int k=0;k<18 && b-a>.0001;++k) {
        const double d=(a+b)*.5;
        if(stops(d)) b=d; else a=d;
    }
    return b;
}

struct Hull {
    Vec3 centre, radii;
};
// Body silhouettes from Project/src/arcade.js, transformed from (x,y,z)
// to (-z,x,y). The Jet row uses the data210 viewer body. Rotor discs are
// cosmetic. This is unrelated to render LOD and camera scale.
constexpr Hull jetHull[]={
    {{ .83,0,-.04},{7.05,1.13,1.02}}, {{4.76,0,.68},{1.15,.63,.55}},
    {{-.47,1.03,-.14},{4.15,.96,.8}}, {{-.47,-1.03,-.14},{4.15,.96,.8}},
    {{-2.78,0,.01},{1.26,5.45,.21}},
    {{-1.6,2.54,-.09},{1.68,1.53,.23}}, {{-1.6,-2.54,-.09},{1.68,1.53,.23}},
    {{-2.83,5.12,-.12},{1.05,.26,.2}}, {{-2.83,-5.12,-.12},{1.05,.26,.2}},
    {{-6.37,2.03,-.04},{1.52,1.36,.24}}, {{-6.37,-2.03,-.04},{1.52,1.36,.24}},
    {{-5.73,1.53,.77},{1.16,.49,1.03}}, {{-5.73,-1.53,.77},{1.16,.49,1.03}},
};
constexpr Hull legacyJetHull[]={
    {{1.47,0,.08},{7.15,1.44,1.11}},
    {{-.55,1,.04},{4.29,.98,.97}}, {{-.55,-1,.04},{4.29,.98,.97}},
    {{-1.82,0,-.08},{1.75,6.86,.37}},
    {{-.08,3.22,0},{1.51,1.86,.38}}, {{-.08,-3.22,0},{1.51,1.86,.38}},
    {{-4.25,2.45,.03},{1.13,1.59,.36}}, {{-4.25,-2.45,.03},{1.13,1.59,.36}},
    {{-3.55,2.25,1.1},{1.3,.54,1.31}}, {{-3.55,-2.25,1.1},{1.3,.54,1.31}},
};
constexpr Hull scoutHull[]={
    {{.65,0,.07},{3.45,1.48,1.55}}, {{-4.65,0,.63},{3.82,.54,.56}},
    {{-8.25,0,1.4},{.57,.38,1.32}},
};
constexpr Hull heavyHull[]={
    {{1.02,0,.05},{5.22,1.73,1.62}}, {{-5.14,0,.55},{3.6,.75,.71}},
    {{-.55,0,-.16},{1.32,5.03,.39}},
    {{-.7,4.78,-.34},{1.21,.47,.48}}, {{-.7,-4.78,-.34},{1.21,.47,.48}},
    {{-7.5,0,.83},{1.04,2.6,.29}},
};
constexpr Hull transportHull[]={
    {{.32,0,.03},{6.98,2.18,2.09}}, {{.22,0,1.33},{1.59,6.98,.48}},
    {{.21,6.57,1.37},{1.59,1.03,1.21}}, {{.21,-6.57,1.37},{1.59,1.03,1.21}},
    {{-5.55,0,.9},{3.16,1.55,1.37}}, {{-7.91,0,3.18},{1.07,3.3,.26}},
    {{-7.1,0,2.35},{1.3,.36,1.15}},
};
template<std::size_t N>
bool touches(Vec3 a, Vec3 b, const Hull (&parts)[N], double scale=1.) {
    a/=scale;
    b/=scale;
    for(const auto& part:parts) {
        const auto local=[&](Vec3 p){
            const Vec3 d=p-part.centre;
            return Vec3{d.x/part.radii.x,d.y/part.radii.y,d.z/part.radii.z};
        };
        const auto start=local(a),delta=local(b)-start;
        const double denom=delta.length2();
        const double t=denom ? sat(-dot(start,delta)/denom) : 0.;
        if((start+delta*t).length2()<=1.) return true;
    }
    return false;
}
bool hull(Unit craft, Vec3 a, Vec3 b,bool viewer) {
    switch(craft) {
        case Unit::Scout: return touches(a,b,scoutHull,.8);
        case Unit::Heavy: return touches(a,b,heavyHull);
        case Unit::Transport: return touches(a,b,transportHull,1.5);
        default: return viewer ? touches(a,b,jetHull) : touches(a,b,legacyJetHull);
    }
}

// Earliest entry into the same silhouette used by the dogfight solver.
// The cursor uses the unexpanded shape. Contact includes the projectile
// radius. Inflate each semiaxis for the radius (ellipsoid approximation).
template<std::size_t N>
double bodyEntry(Vec3 a,Vec3 b,const Hull (&parts)[N],double scale,double radius){
    double hit=inf;
    for(const auto& p:parts){
        const auto local=[&](Vec3 v){
            const auto q=v-p.centre*scale;
            return Vec3{q.x/(p.radii.x*scale+radius),q.y/(p.radii.y*scale+radius),
                        q.z/(p.radii.z*scale+radius)};
        };
        const auto start=local(a),delta=local(b)-start;
        if(start.length2()<=1.)return 0.;
        const double len=delta.length();
        if(len>eps)hit=std::min(hit,segmentEntry(-start,delta/len,1.,len)/len);
    }
    return hit;
}
double wireBodyEntry(const Target& target,Vec3 start,Vec3 end,double radius,bool movingShot=false){
    const bool sweep=target.hasPrior&&(radius>0.||movingShot);
    const auto a=(sweep?target.priorRot:target.rot).conj().rotate(start-(sweep?target.priorPos:target.pos));
    const auto b=target.rot.conj().rotate(end-target.pos);
    switch(target.kind){
        case Unit::Scout:return bodyEntry(a,b,scoutHull,.8,radius);
        case Unit::Heavy:return bodyEntry(a,b,heavyHull,1.,radius);
        case Unit::Transport:return bodyEntry(a,b,transportHull,1.5,radius);
        case Unit::Jet:return bodyEntry(a,b,jetHull,1.,radius);
        default:return inf;
    }
}

// Swept in vehicle space. Coarse boxes fit the measured chassis and turret
// sections of the six display models, excluding antennas, chutes and exhaust.
double chassisEntry(const Target& t,Vec3 start,Vec3 end,double round,bool prior=true){
    const bool sweep=prior&&t.hasPrior;
    const auto a=(sweep?t.priorRot:t.rot).conj().rotate(start-(sweep?t.priorPos:t.pos));
    const auto d=t.rot.conj().rotate(end-t.pos)-a;
    const auto box=[&](Vec3 centre,Vec3 ext){
        Vec3 off=centre-a;
        double enter=0.,exit=1.;
        const auto test=[&](double p,double v,double r){
            r+=round;
            if(std::abs(v)<1.e-10)return std::abs(p)<=r;
            double x=(p-r)/v,y=(p+r)/v;
            enter=std::max(enter,std::min(x,y));exit=std::min(exit,std::max(x,y));
            return enter<=exit;
        };
        return test(off.x,d.x,ext.x)&&test(off.y,d.y,ext.y)&&test(off.z,d.z,ext.z)?enter:inf;
    };
    switch(t.kind){
        case Unit::AA:return std::min(box({0,0,-2.27},{4.52,2.10,1.73}),box({-1.4,0,.28},{1.82,1.64,1.12}));
        case Unit::Tank:case Unit::Armor:return std::min(box({-1.58,0,-1.18},{4.57,2.4,1.17}),box({-2.,0,.32},{2.77,1.78,.67}));
        case Unit::LightTank:return std::min(box({-1.42,0,-1.37},{3.53,1.88,.98}),box({-1.61,0,0},{2.17,1.32,.95}));
        case Unit::Hauler:return std::min(box({0,0,-.29},{5.67,2.53,2.06}),box({-1.9,0,2.26},{2.25,1.66,1.01}));
        case Unit::Runner:return std::min(box({0,0,-.47},{4.11,1.96,1.88}),box({0,0,1.54},{1.16,1.,.73}));
        case Unit::Light:return std::min(box({0,0,-.93},{5.49,2.32,1.42}),box({0,0,1.06},{3.93,2.14,.75}));
        default:return inf;
    }
}
double angle(Vec3 a, Vec3 b) {
    const double scale=std::sqrt(a.length2()*b.length2());
    return scale ? std::acos(clamp(dot(a,b)/scale,-1.,1.)) : pi*.5;
}
// Three.js setFromUnitVectors in the reflected (-z,x,y) frame. In the
// antiparallel case the chosen axis matters for the easing path.
Quat alignDirection(Vec3 from, Vec3 to) {
    const double w=dot(from,to)+1.;
    if(w<1.e-8) {
        const Vec3 axis=std::abs(from.y)>std::abs(from.x)
            ? Vec3{0.,from.z,-from.y} : Vec3{from.z,0.,-from.x};
        return Quat{0.,axis.x,axis.y,axis.z}.unit();
    }
    const auto axis=cross(from,to);
    return Quat{w,axis.x,axis.y,axis.z}.unit();
}
Vec3 spreadAxis(Vec3 dir,double azimuth) {
    const Vec3 off=alignDirection({-1,0,0},dir).rotate({0,1,0});
    return Quat::axis(dir,-azimuth).rotate(off);
}
Vec3 steer(Vec3 from, Vec3 to, double limit) {
    const double arc=angle(from,to);
    if(arc<1.e-8 || limit>=arc) return to;
    Vec3 axis=cross(from,to);
    if(axis.length2()<1.e-12)
        axis=cross(std::abs(from.y)<.8 ? Vec3{0,1,0}:Vec3{0,0,1},from);
    return Quat::axis(axis,limit).rotate(from).unit();
}
// One independent stream per shooter, mount and fired round. Sampling the
// launch cone must never advance the RNG used by traffic or countermeasures.
Vec3 disperse(Vec3 axis,double halfAngle,std::uint32_t seed,Weapon weapon,int source,
              std::uint32_t round) {
    if(!(halfAngle>0.))return axis;
    const auto sample=[](std::uint32_t n){
        n^=n>>16;n*=0x7feb352dU;n^=n>>15;n*=0x846ca68bU;n^=n>>16;
        return (double(n)+.5)/4294967296.;
    };
    const auto key=seed^(0x9e3779b9U*std::uint32_t(weapon))^(0x85ebca6bU*round)^
                   (std::uint32_t(source)*0x27d4eb2dU);
    const double radius=std::tan(halfAngle)*std::sqrt(sample(key));
    return (axis+spreadAxis(axis,2.*pi*sample(key^0xd1b54a35U))*radius).unit();
}
double cone(Weapon w,const WeaponSpec& row,Magazine& m,double now) {
    const auto& src=launch::get(w);
    // Time between opportunities to fire is not trigger release. In
    // particular, a .17 s interval occupies 21 whole 120 Hz player ticks.
    const double next=std::ceil(row.interval/dt-1.e-8)*dt;
    const double rest=m.lastTap ? std::max(0.,now-*m.lastTap-next) : 0.;
    m.bloom=std::max(0.,m.bloom-src.recovery*rest);
    m.lastTap=now;
    const double current=std::min({src.limit,src.finalCap,src.base+m.bloom});
    // The available data specifies the per-shot increment. ExtraSpread is
    // retained for inspection; no source identifies its activation condition.
    m.bloom=std::min(std::max(0.,src.limit-src.base),m.bloom+src.increment);
    return current*rad*row.spreadScale;
}
double rate(const WeaponSpec& row, Unit target) {
    return rad*(target==Unit::Jet ? row.jetTurn : target==Unit::Transport ? row.transportTurn : row.turn);
}
double drop(const WeaponSpec& row, double d) {
    const double t=std::max(0.,d-row.flat)/row.speed;
    return .5*row.gravity*t*t;
}

bool radarPatch(const WeaponSpec& row, Vec3 offset, Vec3 dir) {
    return dot(offset,dir)>=offset.length()*std::cos((row.tracking?row.cone:std::min(15.,row.cone*.5))*rad);
}

bool sector(Unit kind, Vec3 offset) {
    const double degrees=kind==Unit::AA ? 80. : 30.;
    return std::atan2(offset.z,std::hypot(offset.x,offset.y)) <= degrees*rad + eps;
}
Weapon groundWeapon(Unit u) {
    switch(u) {
        case Unit::AA: return Weapon::AA30;
        case Unit::Runner: return Weapon::Runner20;
        case Unit::Tank: return Weapon::Tank;
        case Unit::LightTank: return Weapon::LightTank;
        case Unit::Hauler: return Weapon::Hauler;
        default: return Weapon::None;
    }
}
double decrease(double x) { return x<=dt+1.e-9 ? 0. : x-dt; }

Magazine full(const WeaponSpec& row) {
    Magazine m;
    m.rounds=m.capacity=row.capacity;
    return m;
}
bool canFire(const Magazine& m) {
    return !m.hot && m.ready<=eps && (!m.capacity || m.rounds>0);
}
void spend(Magazine& m, const WeaponSpec& row) {
    // Player slot recharge starts a fresh interval. Only stage.js actor
    // phases, which have their own clock, carry a fractional beat remainder.
    m.ready=row.interval;
    if(m.capacity>0) {
        --m.rounds;
        if(m.reload<=eps) m.reload=row.reload;
    } else if(row.heat>0) {
        m.heat+=row.heat;
        m.hot=m.heat>=1.-1.e-9;
        if(m.hot) m.heat=1.;
        m.coolDelay=m.hot ? 0. : .4;
    }
}
bool tick(Magazine& m, const WeaponSpec& row) {
    m.ready=decrease(m.ready);
    if(m.capacity>0 && m.rounds<m.capacity) {
        m.reload-=dt;
        while(m.reload<=1.e-9 && m.rounds<m.capacity) {
            ++m.rounds;
            m.reload=m.rounds==m.capacity ? 0. : m.reload+row.reload;
        }
    }
    if(m.heat<=0) return false;
    const double cooling=std::max(0.,dt-m.coolDelay);
    m.coolDelay=decrease(m.coolDelay);
    m.heat-=cooling*(m.hot ? 1./row.overheat : row.cool);
    if(m.heat>1.e-9) return false;
    const bool wasHot=m.hot;
    m.heat=0;
    m.hot=false;
    return wasHot;
}

// scoring.js concise / Number(n.toFixed(3)). A half-way rounded product
// can straddle the binary input (e.g. 1.2345). Resolve it before rounding.
double concise(double v) {
    const double x=std::abs(v),scaled=x*1000.;
    const double integral=std::floor(scaled),fraction=scaled-integral;
    const bool up=fraction>.5 || (fraction==.5 && std::fma(x,1000.,-scaled)>=0.);
    return std::copysign((integral+double(up))/1000.,v);
}
CombatEvent event(EventKind kind, const Shot& shot, double time) {
    CombatEvent e;
    e.kind=kind;
    e.weapon=shot.weapon;
    e.pos=shot.pos;
    e.dir=shot.dir;
    e.segmentStart=shot.prev;
    e.hasSegment=(shot.pos-shot.prev).length2()>1.e-12;
    e.source=shot.source;
    e.target=shot.target;
    e.id=shot.id;
    e.enemy=shot.enemy;
    e.distance=shot.travel;
    e.owner=shot.owner;
    e.time=time;
    e.wave=shot.wave;
    e.member=shot.member;e.zeroed=shot.zeroed;
    e.locked=shot.enemy && (usesLock(shot.weapon) || shot.captured || shot.wasSignalled);
    return e;
}
Vec3 sightDir(const CombatInput& in) {
    return in.customAim && in.aimDir.length2()>.000001 ? in.aimDir.unit() : in.rot.forward();
}
Vec3 sightOrigin(const CombatInput& in) { return in.customAim ? in.aimOrigin : in.pos; }
Vec3 cursor(const CombatInput& in, Vec3 pos, double remaining) {
    const Vec3 axis=sightDir(in);
    const Vec3 delta=sightOrigin(in)-pos;
    const Vec3 side=delta-axis*dot(delta,axis);
    const double r2=remaining*remaining;
    // Contract is a ray, never a homing target. Resolve parallax over remaining travel.
    return (axis*std::sqrt(std::max({r2-side.length2(),r2*.25,1.e-12}))+side).unit();
}
} // namespace ord

Trail trailFor(Weapon w) {
    switch(w) {
        case Weapon::Wire: case Weapon::FootWire: return Trail::Fire;
        case Weapon::AARadar: case Weapon::JetRadar: return Trail::Smoke;
        case Weapon::Cannon20: case Weapon::Cannon25: case Weapon::Cannon30: case Weapon::MG762:
        case Weapon::AA20: case Weapon::AA30: case Weapon::Runner20: case Weapon::Tank: case Weapon::LightTank:
        case Weapon::Hauler: return Trail::Tracer;
        case Weapon::Ground: case Weapon::Stinger: case Weapon::LaserAT4: case Weapon::AAPair:
        case Weapon::Javelin: case Weapon::AT4: case Weapon::AirMissile: case Weapon::JetAir:
            return Trail::Point;
        default: return Trail::Plain;
    }
}
Weapon threatWeapon(int type, Unit source) {
    constexpr Weapon list[]={Weapon::None, Weapon::Stinger, Weapon::LaserAT4, Weapon::AAPair,
        Weapon::Javelin, Weapon::AARadar, Weapon::AT4, Weapon::FootWire, Weapon::JetRadar,
        Weapon::AirMissile, Weapon::Laser};
    if(type==9 && source==Unit::Jet) return Weapon::JetAir;
    return type>0 && type<=10 ? list[type] : Weapon::None;
}
const char* weaponName(Weapon w) {
    static constexpr const char* names[]={
        "无", "7.62 mm 机枪", "20 mm 机炮", "25 mm 机炮", "30 mm 机炮", "70 mm 火箭弹",
        "机载线控", "空空导弹", "F-45A 雷达导弹", "反步兵火箭弹", "空对地导弹", "反载具火箭弹",
        "毒刺", "镭射 AT4", "防空导弹", "标枪", "AA 雷达导弹", "AT4", "步兵线控", "空空导弹",
        "AA 30 mm 机炮", "20 mm 近炸", "钢针弹", "多用途弹", "尾翼穿甲弹", "镭射锁定", "撞击", "AA 20 mm 机炮"
    };
    static_assert(sizeof(names)/sizeof(names[0])==static_cast<int>(Weapon::Count));
    return names[ord::idx(w)];
}
const char* unitName(Unit u) {
    static constexpr const char* names[]={"F-45A","MH-33D","AH-1035D","CSV-35","LAV-AA 防空车",
        "轻型战术车","突击车","装甲车","M1A4 主战坦克","GTQ-35 轻型坦克","LAV-G1 步战车","步兵靶","步兵","镭射步兵"};
    static_assert(sizeof(names)/sizeof(names[0])==static_cast<int>(Unit::Count));
    return names[ord::unitIndex(u)];
}
bool isAirUnit(Unit u) { return u>=Unit::Jet && u<=Unit::Transport; }

bool Ordnance::load(const std::filesystem::path& file) {
    // Parse into a temporary object. Reject ill-formed, truncated or shifted
    // columns before a single value can affect a running session.
    auto f=tables::open(file);
    f.imbue(std::locale::classic());
    std::string magic;
    int n=0,columns=0;
    if(!(f>>magic>>n>>columns) || magic!="AIRSHIFT_ORDNANCE_2" ||
       n!=ord::idx(Weapon::Hauler) || columns!=static_cast<int>(Unit::Count)) return false;
    Ordnance next;
    const auto number=[&](double& value) {
        return (f>>value) && std::isfinite(value) && value>=0. && value<=1.e5;
    };
    for(int k=1; k<=n; ++k) {
        WeaponSpec& r=next.rows_[k];
        int index=0;
        if(!(f>>index) || index!=k) return false;
        for(double* v:{&r.speed,&r.top,&r.range,&r.gravity,&r.flat,&r.interval,&r.spread,
                      &r.heat,&r.cool,&r.overheat}) if(!number(*v)) return false;
        if(!(f>>r.capacity) || r.capacity<0 || r.capacity>10000) return false;
        for(double* v:{&r.reload,&r.lock,&r.lockTime,&r.lockAngle,&r.delay,&r.acc,&r.turn,&r.jetTurn,
                      &r.transportTurn,&r.seekAfter,&r.terminal,&r.cone,&r.wait,&r.loft,
                      &r.ascent,&r.up,&r.tilt}) if(!number(*v)) return false;
        for(double& v:r.damage) if(!number(v)) return false;
        if(r.speed<=0 || r.top<r.speed || r.range<=0 || r.interval<=0 ||
           (r.top>r.speed && r.acc<=0) || (r.capacity && r.reload<dt) ||
           (r.heat>0 && (r.overheat<=0 || r.cool<=0)) || r.lock>r.range ||
           (ord::playerWeapon(static_cast<Weapon>(k)) && r.lock>0 && r.lockTime<=0)) return false;
    }
    int maps=0;
    if(!(f>>maps>>next.supplyDelay_>>next.supplyCooldown_) || maps<1 || maps>2048 ||
       next.supplyDelay_<=0 || next.supplyCooldown_<=0) return false;
    for(int k=0; k<maps; ++k) {
        int id=0;
        Skills s;
        if(!(f>>id>>s.flareSeconds>>s.flareCooldown>>s.repairSeconds>>s.repairCooldown) ||
           id<0 || s.flareSeconds<=0 || s.flareCooldown<=0 || s.repairSeconds<=0 ||
           s.repairCooldown<=0 || !next.skills_.emplace(id,s).second) return false;
    }
    auto& rules=next.rules_;
    for(double* v:{&rules.stationHalf,&rules.stationHint,&rules.markInterval,&rules.markDeath,
                  &rules.markThreshold,&rules.markRatio,&rules.markMultiplier,&rules.wavePace,
                  &rules.waveScale}) if(!number(*v) || !*v) return false;
    if(!number(rules.lockStrength) || !number(rules.groundPace)) return false;
    for(int k=1;k<=9;++k) {
        int type=0;
        if(!(f>>type) || type!=k || !number(rules.span[k]) || !rules.span[k] ||
           !number(rules.waveSpeeds[k]) || !rules.waveSpeeds[k]) return false;
    }
    int predictors=0;
    if(!(f>>predictors) || predictors<0 || predictors>n) return false;
    for(int k=0;k<predictors;++k) {
        int index=0;
        if(!(f>>index) || index<1 || index>n || !ord::playerWeapon(static_cast<Weapon>(index)))
            return false;
        auto& row=next.rows_[index];
        if(row.predictionHz || row.terminal || row.lock || index==ord::idx(Weapon::Wire) ||
           !number(row.predictionHz) || !row.predictionHz ||
           !number(row.predictionSeconds) || !row.predictionSeconds) return false;
    }
    // 2.1.3 also ships its complete pre-table exercise. Never synthesize
    // those values from the table profile, which has different units,
    // target categories, magazines and incoming animations.
    auto catalog=std::make_shared<Catalog>();
    catalog->client=next.rows_;
    next.waveRows_=next.rows_;
    int players=0,waves=0,ground=0;
    if(!(f>>magic>>players>>waves>>ground) || magic!="LEGACY_213" ||
       players!=12 || waves!=10 || ground!=5) return false;
    auto& skills=catalog->skills;
    for(double* x:{&skills.flareSeconds,&skills.flareCooldown,&skills.repairSeconds,
                  &skills.repairCooldown}) if(!number(*x) || !*x) return false;
    for(auto& x:catalog->difficulty) if(!number(x) || !x) return false;
    for(int k=1;k<=players;++k) {
        int index=0;
        if(!(f>>index) || index!=(k==players ? ord::idx(Weapon::JetAir) : k)) return false;
        auto& r=catalog->legacy[index];
        for(double* x:{&r.speed,&r.range,&r.gravity,&r.interval,&r.spread,&r.heat,&r.cool,
                       &r.overheat}) if(!number(*x)) return false;
        if(!(f>>r.capacity) || r.capacity<0 || r.capacity>10000) return false;
        for(double* x:{&r.reload,&r.lock,&r.lockTime,&r.lockAngle,&r.terminal,&r.classicDamage})
            if(!number(*x)) return false;
        for(auto& x:r.damage) if(!number(x)) return false;
        for(auto& x:catalog->classic[index]) if(!number(x)) return false;
        if(!r.speed || !r.interval || !r.range || (r.lock && (!r.lockTime || !r.lockAngle)) ||
           (r.capacity ? r.reload<dt : !r.heat || !r.overheat || !r.cool)) return false;
        r.client=false;
        r.top=r.speed;
        r.cone=r.terminal ? 30. : 0.; // tuning.js inRadarPatch default
    }
    for(int k=0;k<waves;++k) {
        int index=0,type=0;
        if(!(f>>index>>type) || type<1 || type>9 ||
           index!=ord::idx(threatWeapon(type,index==ord::idx(Weapon::JetAir) ? Unit::Jet : Unit::Heavy)))
            return false;
        auto& r=catalog->incoming[index];
        if(!r.client) return false;
        for(double* x:{&r.duration,&r.range,&r.lock,&r.wait,&r.terminal,&r.interval})
            if(!number(*x)) return false;
        if(!r.duration || !r.range || !r.wait || (type==3 && !r.interval)) return false;
        for(int frame=0;frame<4;++frame) if(!number(r.damage[frame])) return false;
        r.client=false;
        r.top=r.speed=rules.span[type]/r.duration;
        r.cone=r.terminal ? 30. : 0.;
        if(!ord::playerWeapon(static_cast<Weapon>(index))) catalog->legacy[index]=r;
    }
    for(int k=0;k<ground;++k) {
        int index=0,burst=0;
        if(!(f>>index) || index!=ord::idx(Weapon::AA30)+k) return false;
        auto& r=catalog->legacy[index];
        for(double* x:{&r.interval,&r.speed,&r.range,&r.duration,&r.curve}) if(!number(*x)) return false;
        if(!(f>>burst) || !number(r.overheat) || !(f>>r.count) || burst<0 || r.count<0 ||
           !r.interval || !r.range || !(r.speed || r.duration) || (burst && !r.overheat)) return false;
        if(burst) {r.heat=1./burst;r.cool=1./r.overheat;}
        for(int frame=0;frame<4;++frame) if(!number(r.damage[frame])) return false;
        r.client=false;
        r.top=r.speed;
        catalog->client[index].count=next.rows_[index].count=r.count;
    }
    if(!next.skills_.contains(0) || (f>>magic)) return false;
    catalog->rules=next.rules_;
    next.catalog_=std::move(catalog);
    next.ready_=true;
    next.configure(data210_,data212_,classic_,difficulty_,rangeScale_,dropScale_,travelScale_,defense_,training_,fitted_,tableFire_,legacyDistances_,legacyScenario_,legacy211_);
    // configure may be a no-op when loading an untouched default profile.
    next.rebuildRows(false);
    next.configureFeel(feel_);
    next.reset();
    *this=std::move(next);
    return true;
}

void Ordnance::configureThreats(int groundPace,int wavePace,int waveScale,int lockStrength,
                                const std::array<int,10>& waveSpeeds) {
    if(!catalog_) return;
    // settings.js:33-42,67-68,91,98. A missing per-card override retains
    // the imported Practice profile. Existing waves own their launch settings.
    const auto& saved=catalog_->rules;
    rules_.groundPace=std::clamp(groundPace,0,180);
    rules_.wavePace=std::clamp(wavePace,50,180);
    rules_.waveScale=std::clamp(waveScale,50,150);
    rules_.lockStrength=std::clamp(lockStrength,50,150);
    for(std::size_t i=1;i<waveSpeeds.size();++i)
        rules_.waveSpeeds[i]=waveSpeeds[i] ? std::clamp(waveSpeeds[i],50,200) : saved.waveSpeeds[i];
}

void Ordnance::configure(bool data210,bool data212,bool classic,int difficulty,
                         int rangeScale,int dropScale,int travelScale,bool defense,bool training,bool fitted,bool tableFire,bool legacyDistances,bool legacyScenario,bool legacy211) {
    legacyScenario|=legacyDistances;
    difficulty=std::clamp(difficulty,0,2);
    rangeScale=std::clamp(rangeScale,50,150);
    dropScale=std::clamp(dropScale,0,200);
    travelScale=std::clamp(travelScale,50,150);
    if(data210_==data210 && data212_==data212 && classic_==classic && difficulty_==difficulty &&
       rangeScale_==rangeScale && dropScale_==dropScale && travelScale_==travelScale && defense_==defense && training_==training && fitted_==fitted && tableFire_==tableFire && legacyDistances_==legacyDistances && legacyScenario_==legacyScenario && legacy211_==legacy211)
        return;
    const bool changeTables=data210_!=data210||training_!=training||legacyDistances_!=legacyDistances;
    legacyScenario_=legacyScenario;
    legacy211_=legacy211;
    legacyDistances_=legacyDistances;
    training_=training;
    fitted_=fitted;
    tableFire_=tableFire;
    data210_=data210;
    data212_=data212;
    classic_=classic;
    difficulty_=difficulty;
    rangeScale_=rangeScale;
    dropScale_=dropScale;
    travelScale_=travelScale;
    defense_=defense;
    if(!defense_) flareLeft=0;
    rebuildRows(changeTables);
}

void Ordnance::configureFeel(const WeaponFeelSet& settings) {
    if(feel_==settings) return;
    feel_=settings;
    rebuildRows(false);
}

// Practice retains its reload, throttle and rhythm independently of range.
static void applyPracticeRules(Weapon w,WeaponSpec& r){
    switch(w){
        case Weapon::Vehicle:r.speed=r.top=500.;r.capacity=10;r.reload=1.;break;
        case Weapon::Infantry:r.reload=1.;break;
        case Weapon::Rocket70:r.capacity=16;r.reload=1.5;break;
        case Weapon::Wire:r.capacity=2;r.reload=30.;r.interval=2.5;break;
        case Weapon::Ground:case Weapon::JetAir:case Weapon::AirMissile:case Weapon::JetRadar:
            r.capacity=2;r.reload=30.;r.interval=1.;break;
        case Weapon::AA30:r.speed=r.top=800.;r.count=0;break;
        case Weapon::Tank:case Weapon::LightTank:r.interval=3.;break;
        case Weapon::Hauler:r.interval=.5;break;
        default:break;
    }
}
// Retain the old overrides only for reproducible pre-0.2.6 recordings.
static void replayPracticeDistances(Weapon w,WeaponSpec& r){
    switch(w){
        case Weapon::Cannon20:r.range=600.;break;
        case Weapon::Vehicle:r.range=725.;break;
        case Weapon::Wire:case Weapon::AA30:r.range=1000.;break;
        case Weapon::Ground:r.lock=250.;break;
        case Weapon::JetAir:case Weapon::AirMissile:r.lock=350.;r.range=800.;break;
        case Weapon::JetRadar:r.lock=0.;r.terminal=100.;break;
        case Weapon::Stinger:r.lock=450.;r.range=800.;break;
        case Weapon::LaserAT4:case Weapon::AAPair:r.lock=500.;r.range=1000.;break;
        case Weapon::Javelin:r.lock=350.;r.range=450.;break;
        case Weapon::AARadar:r.lock=0.;r.terminal=100.;r.range=1000.;break;
        default:break;
    }
}
void Ordnance::mount(Unit carrier) {
    if(carrier_!=carrier){carrier_=carrier;rebuildRows(false);}
}
void Ordnance::rebuildRows(bool changeTables) {
    if(!catalog_) return;
    const auto& c=*catalog_;
    const auto retime=[](Magazine& m,const WeaponSpec& from,const WeaponSpec& to) {
        if(m.capacity!=to.capacity) {
            const int spent=m.capacity-m.rounds;
            m.capacity=to.capacity;
            m.rounds=std::max(0,to.capacity-spent);
        }
        if(m.reload && from.reload) m.reload*=to.reload/from.reload;
        if(!to.heat) {m.hot=false;m.heat=m.coolDelay=0.;}
    };
    const auto profile=[this](Weapon w,WeaponSpec& r){
        if(training_)applyPracticeRules(w,r);
        if(!legacyDistances_)reach::apply(w,r);
        else if(training_)replayPracticeDistances(w,r);
        if(data210_&&!legacyScenario_){
            const auto profileRow=ord::trackingFor(w);
            if(profileRow.base>0.){
                r.ignoreLow=profileRow.ignoreLow;
                r.autoUnlock=profileRow.autoUnlock;
                r.tracking=true;
                r.turn=profileRow.base;r.jetTurn=profileRow.jet;r.transportTurn=profileRow.transport;
                if(profileRow.cone>0.)r.cone=profileRow.cone;
            }
        }
    };
    for(int k=1;k<count_;++k) {
        const auto w=static_cast<Weapon>(k);
        auto base=data210_ ? c.client[k] : c.legacy[k];
        profile(w,base);
        base.tableFire=tableFire_&&data210_;
        if(base.tableFire){
            const auto& source=launch::get(w);
            base.spread=source.base*rad;
            if(w==Weapon::Wire){
                // A gravity field survives in the export. Only pre-211 tapes
                // integrated that field on a released command-guided round.
                base.speed=source.initial;base.top=launch::wireCap;
                base.flat=launch::wireFlat;base.gravity=legacy211_?launch::wireGravity:0.;
                base.delay=launch::wireEngineDelay;base.acc=launch::wireAccel;
                base.turn=launch::wireAngle;
                if(legacyDistances_)base.range=launch::wireRange;
            }
        }
        if(!legacyScenario_&&(data210_||carrier_==Unit::AA))ord::trainingFields(base,w,carrier_);
        auto& row=rows_[k];
        const auto previous=row;
        row=base;
        if(!legacy211_&&(w==Weapon::Wire||w==Weapon::FootWire)){
            row.gravity=0.;
            if(w==Weapon::Wire)row.turn=launch::wireAngle;
        }
        if(ord::playerWeapon(w)) {
            // feel.js:7-45 rejects invalid per-item overrides. Lock ranges
            // use the original profile before the global distance scale.
            const auto& feel=feel_[k];
            const auto percent=[](int value,int lo,int hi){return value>=lo&&value<=hi ? value : 100;};
            const auto speed=percent(feel.speed,50,150)/100.;
            row.spreadScale=percent(feel.scatter,0,200)/100.;
            if(row.tableFire)row.spread*=row.spreadScale;
            const auto drop=percent(feel.drop,0,200)/100.;
            if(row.lock) {
                if(feel.lockAngle>=2&&feel.lockAngle<=30) row.lockAngle=feel.lockAngle;
                const double cap=base.detect>0.?base.detect:std::min(800.,base.range);
                if(feel.lockDistance>=50&&feel.lockDistance<=cap)
                    row.lock=feel.lockDistance;
            }
            row.interval=row.interval*100./percent(feel.rate,50,200);
            if(row.capacity) row.reload=row.reload*100./percent(feel.reload,25,300);
            else if(row.heat) {
                const double factor=100./percent(feel.cooling,25,300);
                row.overheat*=factor;
                row.cool/=factor;
            }
            // tuning.js:69-79 and client210.js:37-46 scale all three
            // components of the player ramp, leaving its duration intact.
            row.range=std::round(row.range*(rangeScale_*.01));
            row.lock=std::min(row.range,row.lock);
            row.gravity=row.gravity*dropScale_*.01*drop;
            row.speed=row.speed*travelScale_*.01*speed;
            row.top=row.top*travelScale_*.01*speed;
            row.acc=row.acc*travelScale_*.01*speed;
            retime(magazines_[k],previous,row);
        }
        auto& wave=waveRows_[k];
        // A fresh drill always uses a physical wire. Legacy wave scripts
        // used a sinusoidal offset and were only meant for the old tapes.
        wave=(data210_||(!legacy211_&&w==Weapon::FootWire))?c.client[k]:c.incoming[k];
        profile(w,wave);
        if(!legacy211_&&w==Weapon::FootWire)wave.gravity=0.;
        wave.fitted=wave.client&&fitted_;
        wave.tableFire=tableFire_&&data210_;
        if(wave.tableFire)wave.spread=launch::get(w).base*rad;
        if(!enhanced()&&carrier_!=Unit::AA) {
            row.predictionHz=row.predictionSeconds=0;
            row.damage=c.legacy[k].damage;
            wave.damage=c.incoming[k].damage;
        }
        if(classic_&&carrier_!=Unit::AA) {
            if(ord::playerWeapon(w)) {
                row.damage=c.classic[k];
                row.classicDamage=c.legacy[k].classicDamage;
            } else if(w>=Weapon::AA30 && w<=Weapon::Hauler) row.damage=c.legacy[k].damage;
            for(int frame=0;frame<4;++frame) wave.damage[frame]=c.difficulty[difficulty_];
        }
    }
    if(changeTables) {
        for(auto& [key,rack]:racks_) {
            const int i=ord::idx(key.second);
            const auto& prev=data210_ ? c.legacy[i] : c.client[i];
            retime(rack.mag,prev,rows_[i]);
        }
        lockId=0;lock=0;
    }
}

void Ordnance::reset(std::uint32_t seed) {
    shots.clear();
    courses.clear();
    alerts.clear();
    events.clear();
    losses.clear();
    pending_.clear();
    racks_.clear();
    for(int i=0;i<count_;++i) magazines_[i]=ord::full(rows_[i]);
    time=lock=flareLeft=flareCool=repairLeft=repairCool=supplyCool=0;
    flareSpan=flarePeriod=repairSpan=repairPeriod=0;
    invulnerable=1.25; // flight.js spawn; independent of the five-second lock protection.
    durability(100);
    fired=hits=kills=lockId=lastStation_=0;
    dodges=shields=arcId=detectedId=0;
    detectedDistance=0.;
    prediction.reset();
    nextId_=nextCourse_=1;
    randState_=seed ? seed : 1;
    launchSeed_=randState_;
    priorPose_=supplying_=false;
    trigger_=supplyTime_=supplyPause_=0;
    duelId_=beat_=0;
    nextBeat_=0;
    lastWeapon_=Weapon::None;
}

const WeaponSpec& Ordnance::spec(Weapon w) const { return rows_[ord::idx(w)]; }
const WeaponSpec& Ordnance::waveSpec(Weapon w) const { return waveRows_[ord::idx(w)]; }
const Magazine& Ordnance::mag(Weapon w) const { return magazines_[ord::idx(w)]; }
bool Ordnance::laserLinked(int id) const {
    return std::any_of(pending_.begin(),pending_.end(),[id](const Pending& p) {
        return p.request.type==10 && p.request.source==id;
    });
}
const Magazine* Ordnance::enemyMag(int source, Weapon w) const {
    const auto it=racks_.find({source,w});
    return it==racks_.end() ? nullptr : &it->second.mag;
}

double Ordnance::travelAt(const WeaponSpec& row, double seconds) {
    const double t=std::max(0.,seconds);
    if(row.acc<=0 || row.top<=row.speed) return t*row.speed;
    const double powered=std::max(0.,t-row.delay);
    const double after=std::max(0.,powered-(row.top-row.speed)/row.acc);
    return row.speed*t+.5*row.acc*(powered*powered-after*after);
}

double Ordnance::flightTime(const WeaponSpec& row, double distance) {
    if(row.speed<=0) return 0;
    if(row.acc<=0 || row.top<=row.speed || distance<=row.delay*row.speed)
        return distance/row.speed;
    const double end=row.delay+(row.top-row.speed)/row.acc;
    const double reach=travelAt(row,end);
    if(distance>=reach) return end+(distance-reach)/row.top;
    const double start=row.speed;
    return row.delay+(std::sqrt(start*start+2*row.acc*(distance-row.delay*start))-start)/row.acc;
}

double Ordnance::randomUnit() {
    // Dedicated, replayable gameplay generator. VFX must not consume it.
    std::uint32_t x=randState_;
    x ^= x<<13; x ^= x>>17; x ^= x<<5;
    randState_=x;
    return x/4294967296.;
}

void Ordnance::deflect(Shot& s){
    s.diverted=true;
    if(s.captured) { s.wasSignalled=true; s.captured=false; }
    s.bendFrom=s.dir;
    const double size=.15+.08*randomUnit();
    const double tilt=size*(randomUnit()<.5 ? -1. : 1.);
    const Vec3 axis=ord::spreadAxis(s.dir,2.*pi*randomUnit());
    s.bendTo=Quat::axis(axis,-tilt).rotate(s.dir).unit();
    s.bendAge=0;
}

void Ordnance::decoyTarget(int id){
    if(id<=0)return;
    // No global cancellation. unguided shots and a searching radar round
    // continue moving; a released missile retains a physical collision path.
    if(lockId==id){lockId=0;lock=0.;}
    if(detectedId==id){detectedId=0;detectedDistance=0.;}
    if(arcId==id)arcId=0;
    for(auto& s:shots){
        if(s.enemy||s.target!=id||s.passed||s.diverted||
           !(ord::chase(s.weapon)||(ord::radar(s.weapon)&&s.captured)))continue;
        deflect(s);s.target=0;s.passed=true;
    }
}
void Ordnance::breakLocks() {
    // Leave manually steered weapons and unacquired radar rounds untouched.
    for(auto it=shots.rbegin();it!=shots.rend();++it) {
        auto& s=*it;
        if(!s.enemy || !s.type) continue;
        if(!(ord::usesLock(s.weapon) || (ord::radar(s.weapon) && s.captured))) continue;
        s.dismissed=true;
        s.signalled=false;
        if(s.diverted || s.passed || s.outrun) continue;
        deflect(s);
    }
    std::erase_if(pending_,[](const Pending& p) {
        const Weapon w=threatWeapon(p.request.type,p.request.kind);
        return ord::usesLock(w) || w==Weapon::Laser;
    });
}

void Ordnance::receiveHit(){
    if(oldRecovery)return;
    lastHurt=time;
    regenerating=false;
    if(repairLeft>0.){repairLeft=0.;interruptedAt=time;}
}
void Ordnance::syncHull(double observed){
    // A ground or duel target is damaged by the *other* ordnance instance.
    // Read the external hull before that actor requests its next action.
    if(observed<hp-1.e-8)receiveHit();
    hp=observed;
}

void Ordnance::advanceSkills(const CombatInput& in) {
    const auto& limits=(!data210_||training_) ? catalog_->skills :
        skills_.find(enhanced() && skills_.contains(in.mapRule) ? in.mapRule : 0)->second;
    auto skillEvent=[&](EventKind kind){
        CombatEvent e;
        e.kind=kind;
        e.pos=in.pos;
        e.dir=in.rot.forward();
        e.time=time;
        e.owner=e.victim=in.craft;
        events.push_back(e);
    };
    // main.js handles discrete input before the following Flight.step.
    if(in.flare && defense_ && flareCool<=0) {
        flareSpan=limits.flareSeconds;flarePeriod=limits.flareCooldown;
        flareLeft=limits.flareSeconds;
        flareCool=limits.flareCooldown;
        lockId=0;
        lock=0;
        skillEvent(EventKind::Flare);
        breakLocks();
    }
    if(in.repair && repairCool<=0 && hp<maxHealth) {
        repairSpan=limits.repairSeconds;repairPeriod=limits.repairCooldown;
        repairLeft=limits.repairSeconds;
        repairCool=limits.repairCooldown;
        skillEvent(EventKind::Repair);
        events.back().amount=std::min(35.,maxHealth-hp);
    }
    if(repairLeft>0) {
        const double part=std::min(dt,repairLeft);
        hp=std::min(maxHealth,hp+35.*part/limits.repairSeconds);
        repairLeft-=part;
        if(hp>=maxHealth-1.e-9) {hp=maxHealth;repairLeft=0;}
        if(repairLeft<1.e-9) {repairLeft=0;hp=ord::concise(hp);}
    }
    flareCool=ord::decrease(flareCool);
    flareLeft=ord::decrease(flareLeft);
    repairCool=ord::decrease(repairCool);
    invulnerable=ord::decrease(invulnerable);
    trigger_=ord::decrease(trigger_);
}

void Ordnance::supply(const CombatInput& in) {
    // A station visit can continue healing after its magazine refill. Moving
    // to another centre does not reset the aircraft-wide cooldown.
    const double previousCool=supplyCool, previousPause=supplyPause_;
    supplyCool=ord::decrease(supplyCool);
    supplyPause_=ord::decrease(supplyPause_);
    if(!in.resupply || in.station!=lastStation_) {
        supplying_=false;
        supplyTime_=0;
        lastStation_=in.resupply ? in.station : 0;
    }
    if(!in.resupply) return;
    const double pending=supplying_ ? 0. : previousCool;
    const double delay=pending+supplyDelay_-supplyTime_;
    supplyTime_=std::min(supplyDelay_,supplyTime_+std::max(0.,dt-pending));
    if(supplyTime_+1.e-9<supplyDelay_) return;
    if(!supplying_ || (previousCool>0 && supplyCool<=0)) {
        const double elapsed=dt-(supplying_ ? previousCool : delay);
        supplyCool=supplyCooldown_-std::fmod(std::max(0.,elapsed),supplyCooldown_);
        supplying_=true;
        for(auto& m:magazines_) if(m.capacity>0) {
            m.rounds=m.capacity;
            m.reload=0;
        }
        CombatEvent e;
        e.kind=EventKind::Resupply;
        e.pos=in.pos;
        e.dir=in.rot.forward();
        e.time=time;
        e.owner=e.victim=in.craft;
        events.push_back(e);
    }
    const double healing=std::max(0.,dt-std::max(delay,previousPause));
    if(healing>1.e-9 && hp>0) hp=std::min(maxHealth,hp+healing*12.);
}

namespace ord {
// Pending locks remain eligible after a descent through 30 m. Check that
// band only when they begin, and on first terminal radar acquisition.
bool eligible(const ThreatRequest& r, const WeaponSpec& row, const CombatInput& in,
              const std::vector<Target>& targets, const TerrainQuery& world, bool newRequest) {
    if(r.type<1 || r.type>10 || !(in.allowedTypes & (1<<(r.type-1)))) return false;
    const Weapon w=threatWeapon(r.type,r.kind);
    const bool lockRequired=usesLock(w) || w==Weapon::Laser;
    if(lockRequired && ((newRequest && !row.ignoreLow && low(world,in.pos,in.craft)) ||
                        ((newRequest || w==Weapon::Laser) && in.protectedStart))) return false;
    const Target* source=find(targets,r.source);
    if(r.source>0 && (!source || source->kind!=r.kind)) return false;
    const Vec3 pos=source ? source->pos : r.pos;
    const Vec3 offset=in.pos-pos;
    if(!pos.valid() || offset.length2()<eps) return false;
    const double limit=w==Weapon::Laser ? 500. : row.sourceReach(laser(w)&&r.designator>0);
    if(row.detect>0.&&(usesLock(w)||radar(w))&&!row.withinDetection(offset.length2()))return false;
    if(lockRequired || radar(w) || row.sourceDistances) {
        if(offset.length2()>limit*limit+(w==Weapon::Laser ? 0. : 1.e-6)) return false;
    }
    if(r.kind==Unit::AA && ((source&&source->transit) || !sector(r.kind,offset) ||
       (source && source->secondary && source->secondary!=r.type))) return false;
    if(isAirUnit(r.kind) && source && dot(source->rot.forward(),offset)<=1.e-6) return false;
    if(laser(w)) {
        const Target* t=find(targets,r.designator);
        if(!t || t->kind!=Unit::Laser || (t->pos-in.pos).length2()>500.*500. ||
           !clearLine(world,t->pos,in.pos)) return false;
    }
    return clearLine(world,pos,in.pos);
}
} // namespace ord

void Ordnance::enqueue(const CombatInput& in, const std::vector<Target>& targets,
                       const TerrainQuery& world) {
    for(ThreatRequest r:in.threats) {
        if(r.type<1 || r.type>10 || r.source<0 || !std::isfinite(r.pace) ||
           r.pace<=0 || !std::isfinite(r.delay)) continue;
        if(r.source>0) {
            const Target* t=ord::find(targets,r.source);
            if(!t) continue;
            r.kind=t->kind;
            r.pos=t->pos;
        } else if(r.kind==Unit::Infantry) {
            if(r.type==3 || r.type==5) r.kind=Unit::AA;
            if(r.type==8) r.kind=Unit::Jet;
            if(r.type==9) r.kind=Unit::Heavy;
            if(r.type==10) r.kind=Unit::Laser;
        }
        if((r.type==3 || r.type==5) && r.kind!=Unit::AA) continue;
        if((r.type==8 && r.kind!=Unit::Jet) ||
           (r.type==9 && r.kind!=Unit::Jet && r.kind!=Unit::Heavy)) continue;
        const Weapon weapon=threatWeapon(r.type,r.kind);
        const WeaponSpec& row=waveSpec(weapon);
        if(flareLeft>0 && (ord::usesLock(weapon) || weapon==Weapon::Laser)) continue;
        if(!ord::eligible(r,row,in,targets,world,true)) continue;

        if(r.source>0 || r.type==10) {
            const bool duplicate=std::any_of(pending_.begin(),pending_.end(),[&](const Pending& p){
                return p.request.source==r.source && p.request.type==r.type &&
                       (r.source>0 || (p.request.pos-r.pos).length2()<ord::eps);
            });
            if(duplicate) continue;
        }
        const bool pair=weapon==Weapon::AAPair;
        if(r.source>0 && row.capacity) {
            auto [it,inserted]=racks_.try_emplace({r.source,weapon});
            if(inserted) it->second.mag=ord::full(row);
            const Magazine& m=it->second.mag;
            if(!ord::canFire(m) || (pair && m.rounds<2)) continue;
        }
        const double delay=r.delay<0 ? row.wait : r.delay;
        const double strength=rules_.lockStrength*.01;
        pending_.push_back({r,nextId_++,delay,row.wait,false,0,row,strength});
        // arcade.js queues both here. Only a 210 table card re-anchors the
        // gap to the actual release; the old animation retains delay+gap.
        if(pair) {
            if(row.client) pending_.back().follow=nextId_;
            pending_.push_back({r,nextId_++,delay+row.interval,row.wait+row.interval,true,0,row,strength});
        }
    }
}

void Ordnance::advancePending(const CombatInput& in, const std::vector<Target>& targets,
                              const TerrainQuery& world) {
    const auto before=shots.size();
    for(std::size_t k=pending_.size();k-->0;) {
        auto& p=pending_[k];
        const ThreatRequest& r=p.request;
        const Weapon weapon=threatWeapon(r.type,r.kind);
        const auto& row=p.profile;
        if(!ord::eligible(r,row,in,targets,world,false)) {p.id=0;continue;}
        const Target* source=ord::find(targets,r.source);
        const Vec3 pos=source ? source->pos : r.pos;
        const auto cue=[&](AlertStage stage, double progress=1.) {
            if(flareLeft<=0) alerts.push_back({stage,weapon,pos,progress,r.source,p.id,r.type,p.left,r.wave,p.member});
        };
        p.left=ord::decrease(p.left);
        if(weapon==Weapon::Laser) {
            // Linked designators each own one alert independent of the
            // missile countdown. A low pass can retain an existing link.
            if(r.delay>0 && p.left<=0) p.id=0;
            else cue(AlertStage::Laser);
            continue;
        }
        if(p.left>0) {
            if(!ord::usesLock(weapon) || in.protectedStart) continue;
            constexpr double locked=.45, intro=.65;
            const double lead=p.wait-(r.designator ? intro : 0.);
            if(p.left>lead+ord::eps) continue;
            if(p.left<=locked+ord::eps) cue(AlertStage::Locked);
            else cue(AlertStage::Pending,std::max(0.,(lead-p.left)/std::max(.001,lead-locked)));
            continue;
        }
        const int id=p.id;
        p.id=0;
        if(r.source>0 && row.capacity) {
            const auto rack=racks_.find({r.source,weapon});
            if(rack==racks_.end() || !ord::canFire(rack->second.mag)) continue;
            ord::spend(rack->second.mag,row);
        }
        if(p.follow) {
            for(auto& other:pending_) if(other.id==p.follow) {
                other.left=row.interval;
                for(auto& a:alerts) if(a.id==other.id) a.seconds=other.left;
                break;
            }
        }
        Shot s;
        s.id=id;
        s.wave=r.wave;
        s.type=r.type;
        s.owner=r.kind;
        s.weapon=weapon;
        s.profile=row;
        s.enemy=true;
        s.source=r.source;
        s.member=p.member;
        s.prev=s.pos=s.origin=pos;
        s.cursor=in.pos;
        const auto offset=in.pos-pos;
        s.dir=s.launch=row.tableFire?
            ord::disperse(offset.unit(),row.spread,launchSeed_,weapon,r.source,std::uint32_t(id)):offset.unit();
        s.across=std::hypot(offset.x,offset.y)>.01 ? Vec3{-offset.y,offset.x,0.}.unit() : Vec3{0,1,0};
        s.pace=r.pace;
        s.strength=p.strength;
        s.speed=row.speed*s.pace;
        if(!row.client) {
            s.duration=row.duration/s.pace;
            if(s.type>=1 && s.type<=3)
                s.duration*=clamp(offset.length()/rules_.span[s.type],.90,1.34);
        }
        shots.push_back(s);
        events.push_back(ord::event(EventKind::Launch,s,time));
    }
    std::erase_if(pending_,[](const Pending& p){return !p.id;});
    if(shots.size()>before) {
        // Preserve original enrollment order even if countdowns end out
        // of order. The arcade sweep and flare RNG both use newest first.
        std::stable_sort(shots.begin(),shots.end(),[](const Shot& a,const Shot& b){return a.id<b.id;});
    }
}

void Ordnance::advanceGround(const CombatInput& in, const std::vector<Target>& targets,
                             const TerrainQuery& world) {
    // stage.js:111-170. An actor has a magazine and an independent beat
    // clock. An unsuccessful turn resets the beat, not the magazine.
    const auto turn=[&](const Target& t) {
        const Weapon w=ord::groundWeapon(t.kind);
        const bool aa=w==Weapon::AA30;
        if(w==Weapon::None || t.hp<=0 || t.id<=0 || (aa&&t.transit)) return;
        const bool rangeCannon=aa&&t.vehicleHull;
        auto row=spec(w);
        if(rangeCannon)ord::trainingFields(row,w,Unit::AA);
        auto [it,inserted]=racks_.try_emplace({t.id,w});
        Rack& rack=it->second;
        if(inserted) {rack.mag=ord::full(row);rack.wait=dt;}
        if(ord::tick(rack.mag,row)) {
            Shot cooled;
            cooled.weapon=w; cooled.owner=t.kind; cooled.source=t.id; cooled.pos=t.pos; cooled.enemy=true;
            events.push_back(ord::event(EventKind::Cooled,cooled,time));
        }
        rack.wait-=dt;
        if(rack.mag.hot) {rack.wait=std::max(0.,rack.wait);return;}
        if(rack.wait>ord::eps) return;
        const Vec3 offset=in.pos-t.pos;
        const double gap=offset.length();
        if(gap>row.range+ord::eps || (!aa && gap>400.+ord::eps) ||
           !ord::sector(t.kind,offset) || !ord::clearLine(world,t.pos,in.pos,2.) ||
           (rack.mag.capacity && !rack.mag.rounds)) {
            rack.wait=.55;
            rack.burst=0;
            return;
        }
        ord::spend(rack.mag,row);
        const bool proximity=w==Weapon::Runner20;
        const double skill=aa ? in.aaAccuracy*.01 : proximity ? .30 : .16;
        const double chance=std::max(0.,1.-gap/1100.)*skill;
        Shot s;
        s.id=nextId_++;
        s.source=t.id;
        s.owner=t.kind;
        s.weapon=w;
        s.ground=s.enemy=true;
        s.pos=s.prev=s.origin=t.pos;
        s.rangeCannon=rangeCannon;
        s.onBeat=!rangeCannon?randomUnit()<chance:true;
        s.practiceOnly=rangeCannon?skill<=0.:!s.onBeat;
        s.cursor=in.pos;
        if(!s.onBeat) {
            const double side=2.*pi*randomUnit();
            // Three.js world X/Z/Y offsets become Y/-X/Z.
            s.cursor+=Vec3{-std::sin(side)*16.,std::cos(side)*16.,5.};
        }
        s.profile=row;
        s.duration=row.speed ? std::max(.001,gap/row.speed) : row.duration*(.5+gap/1000.);
        // Arcade gunners get a short, steadier sight picture during a burst.
        // Only their shot destination changes. No homing after the muzzle,
        // no bonus damage, and no assistance in ordinary combat or old tapes.
        if(aa&&in.airfieldTier>=0&&s.onBeat){
            const double heat=rack.mag.heat;
            const double track=in.airfieldTier==2?smooth(.48,.80,heat):
                               in.airfieldTier==1?smooth(.7,.93,heat):0.;
            const double rate=smooth(23.,86.,in.vel.length());
            const double fraction=in.airfieldTier==2?mix(.015+.055*track,.45+.34*track,rate):
                                  in.airfieldTier==1?mix(.01+.03*track,.2+.31*track,rate):0.;
            s.cursor+=in.vel*(fraction*s.duration);
        }
        if(rangeCannon){
            // The dedicated target uses the gunner's ballistics. Accuracy
            // changes tracking before each shot, never a hit roll afterwards.
            // Lead uses only the current velocity. Once fired the projectile
            // cannot follow a change of course.
            const double lead=1.-.33*(1.-skill);
            for(int q=0;q<3;++q){
                s.duration=(s.cursor-s.origin).length()/row.speed;
                s.cursor=in.pos+in.vel*(lead*s.duration);
            }
            const double cone=(1.-skill)*(.52+.86*sat(gap/row.range))*rad;
            const auto delta=s.cursor-s.origin;
            s.cursor=s.origin+ord::disperse(delta.unit(),cone,launchSeed_^0x41a5U,w,t.id,rack.mag.fired+1)*delta.length();
        }
        s.curve=row.client ? ord::drop(row,rangeCannon?(s.cursor-s.origin).length():gap)*.25 : row.curve;
        if(row.tableFire&&row.spread>0.){
            const auto cone=ord::cone(w,row,rack.mag,time);
            const auto line=s.cursor-s.origin;
            s.cursor=s.origin+ord::disperse(line.unit(),cone,launchSeed_,w,t.id,++rack.mag.fired)*line.length();
        }
        s.launch=s.dir=(s.cursor-s.origin+Vec3{0.,0.,4.*s.curve}).unit();
        s.speed=row.speed;
        s.burstAt=proximity ? gap : 0.;
        shots.push_back(s);
        auto trigger=ord::event(EventKind::Launch,s,time);
        trigger.sourceRot=t.rot;
        trigger.sourceVel=t.vel;
        events.push_back(trigger);
        if(rack.mag.hot) {
            trigger.kind=EventKind::Hot;
            events.push_back(trigger);
        }
        if(row.count && ++rack.burst==row.count) {
            rack.burst=0;
            rack.wait+=4.+5.*randomUnit();
        } else rack.wait+=row.interval;
    };
    if(in.aaFire) for(const auto& t:targets) if(t.kind==Unit::AA) turn(t);
    if(in.roadFire) for(const auto& t:targets) if(t.kind!=Unit::AA) turn(t);
}

void Ordnance::advanceDuel(const CombatInput& in,const std::vector<Target>& targets,
                            const TerrainQuery& world) {
    if(!in.duelFire || time<5.) return;
    const auto actor=std::find_if(targets.begin(),targets.end(),[&](const Target& t){
        return t.id>0 && t.hp>0 && isAirUnit(t.kind) && (!in.duelTarget || t.id==in.duelTarget);
    });
    const int id=actor!=targets.end() ? actor->id : 0;
    if(duelId_!=id) {
        duelId_=id;
        beat_=0;
        nextBeat_=0;
    }
    if(!id || time<nextBeat_) return;
    const Vec3 rel=in.pos-actor->pos;
    if(rel.length2()>=480.*480. || dot(actor->rot.forward(),rel)<=1.e-6 ||
       !ord::clearLine(world,actor->pos,in.pos)) return;
    // Original flight.js duelBeats uses a moving rival but freezes the target
    // point at each beat. Three.js world X maps to lateral Y here.
    Shot s;
    s.id=nextId_++;
    s.source=id;
    s.owner=actor->kind;
    s.weapon=s.owner==Unit::Scout ? Weapon::Cannon20 :
             s.owner==Unit::Heavy ? Weapon::Cannon30 : Weapon::Cannon25;
    s.duel=s.enemy=true;
    // The opponent does not inherit the player's custom range multiplier.
    if(!legacyDistances_)s.profile=waveSpec(s.weapon);
    s.origin=s.pos=s.prev=actor->pos;
    s.cursor=in.pos+Vec3{0.,(beat_-1)*11.,0.};
    s.launch=s.dir=(s.cursor-s.pos).unit();
    s.onBeat=true;
    s.duration=.22;
    s.speed=(s.cursor-s.pos).length()/s.duration;
    beat_=(beat_+1)%3;
    nextBeat_=time+(beat_ ? .13 : in.duelInterval);
    shots.push_back(s);
    events.push_back(ord::event(EventKind::Launch,s,time));
}

void Ordnance::advanceEffects(const CombatInput& in,const TerrainQuery& world) {
    // stage.js:171-184 and flight.js:639-657 use fixed endpoints. Neither
    // actor's moving silhouette may replace the final on-beat radius test.
    for(std::size_t k=shots.size();k-->0 && hp>0;) {
        Shot& s=shots[k];
        if(!s.duel && !s.ground) continue;
        s.prev=s.pos;
        s.age+=dt;
        const double u=sat(s.age/s.duration);
        if(s.rangeCannon){
            const double along=s.age*s.speed;
            auto delta=s.launch*(s.speed*dt);
            delta.z-=ord::drop(s.profile,along)-ord::drop(s.profile,along-s.speed*dt);
            const double left=std::max(0.,s.profile.range-s.travel);
            const double length=std::min(left,delta.length());
            s.dir=delta.unit();
            const double stop=ord::obstruction(world,s.prev,s.dir,length);
            Target pilot;pilot.kind=in.craft;pilot.pos=in.pos;pilot.rot=in.rot;
            pilot.hasPrior=priorPose_;pilot.priorPos=prevPos_;pilot.priorRot=prevRot_;
            const auto edge=ord::wireBodyEntry(pilot,s.prev,s.prev+s.dir*length,0.,true)*length;
            const bool hit=std::isfinite(edge)&&edge<stop;
            const double moved=std::min({length,edge,stop});
            s.pos=s.prev+s.dir*moved;s.travel+=moved;
            if(!hit&&!std::isfinite(stop)&&left>length+ord::eps)continue;
            events.push_back(ord::event(hit||std::isfinite(stop)?EventKind::Impact:EventKind::Expire,s,time));
            if(hit)damage(s,s.profile.damage[ord::unitIndex(in.craft)]*
                         ord::trainingFalloff(s.weapon,in.craft,s.travel),in.craft);
            shots.erase(shots.begin()+k);
            continue;
        }
        if(s.profile.sourceDistances){
            // The predicted intercept is the drill's hit test, not a lifetime.
            // Preserve the cadence and first pass. Misses follow the same arc
            // until the terrain or the projectile's own cumulative range.
            const double progress=s.passed?s.age/s.duration:u;
            auto next=mix(s.origin,s.cursor,progress);
            next.z+=s.curve*4.*progress*(1.-progress);
            const auto delta=next-s.prev;
            const double length=delta.length();
            if(length>ord::eps)s.dir=delta.unit();
            const double left=std::max(0.,s.profile.range-s.travel);
            const double step=std::min(length,left);
            const auto stop=ord::obstruction(world,s.prev,s.dir,step);
            const bool blocked=std::isfinite(stop);
            const double moved=blocked?stop:step;
            s.pos=s.prev+s.dir*moved;
            s.travel+=moved;
            const bool end=step>=left-ord::eps;
            const bool check=!s.passed && u>=1. && length<=left+ord::eps && !blocked;
            const bool proximity=s.weapon==Weapon::Runner20;
            const bool near=check && (in.pos-s.cursor).length2()<=(proximity ? 100. : 25.);
            const bool hit=near&&s.onBeat&&(!s.duel||ord::clearLine(world,s.origin,s.cursor));
            if(check)s.passed=true;
            if(!hit&&!blocked&&!end&&!(proximity&&near))continue;
            const auto kind=proximity&&near?EventKind::Burst:hit||blocked?EventKind::Impact:EventKind::Expire;
            events.push_back(ord::event(kind,s,time));
            if(hit)damage(s,s.duel?4.:s.profile.damage[ord::unitIndex(in.craft)],in.craft);
            shots.erase(shots.begin()+k);
            continue;
        }
        s.pos=mix(s.origin,s.cursor,u);
        s.pos.z+=s.curve*4.*u*(1.-u);
        s.dir=(s.cursor-s.origin+Vec3{0,0,s.curve*4.*(1.-2.*u)}).unit();
        s.travel=(s.pos-s.origin).length();
        if(s.age<s.duration) continue;
        const bool proximity=s.weapon==Weapon::Runner20;
        const bool hit=s.onBeat && (in.pos-s.cursor).length2()<=(proximity ? 100. : 25.) &&
                       (!s.duel || ord::clearLine(world,s.origin,s.cursor));
        events.push_back(ord::event(proximity ? EventKind::Burst :
                                    hit ? EventKind::Impact : EventKind::Expire,s,time));
        if(hit) damage(s,s.duel ? 4. : s.profile.damage[ord::unitIndex(in.craft)],in.craft);
        shots.erase(shots.begin()+k);
    }
}

namespace ord {
Vec3 startPoint(const CombatInput& in) {
    return in.customAim ? in.muzzle : in.pos+in.rot.up()*.8;
}
// Landmarks measured in the supplied display meshes in metres. They are
// not original private socket transforms. TestLaunch validates them against
// body_3, body_4, body_5 and the outer bay at build time.
Vec3 wireDirection(const CombatInput&,const WeaponSpec&,Vec3,
                   const std::vector<Target>&,const TerrainQuery&,double,Vec3* point=nullptr);
Vec3 rackPoint(const CombatInput& in,const WeaponSpec& row,std::uint32_t ordinal) {
    const auto w=in.weapon;
    if(!row.tableFire)return startPoint(in);
    const double sign=launch::get(w).loop&&(ordinal&1U)?-1.:1.;
    Vec3 offset;
    if(in.craft==Unit::Heavy){
        if(w==Weapon::Wire||w==Weapon::AirMissile||w==Weapon::Ground)offset={1.12457,2.27379,-.72634};
        else if(w==Weapon::Vehicle)offset={1.3059,1.5215,-.9678};
        else return startPoint(in);
    }else if(in.craft==Unit::Scout){
        if(w==Weapon::MG762||w==Weapon::Cannon20)offset={.923,1.3965,-1.0391};
        else if(w==Weapon::Infantry||w==Weapon::Ground)offset={1.1829,2.1175,-1.0689};
        else return startPoint(in);
    }else if(in.craft==Unit::Jet&&(w==Weapon::Rocket70||w==Weapon::JetRadar||w==Weapon::JetAir||w==Weapon::Ground)){
        offset={-.14115,1.84483,-.27306};
    }else return startPoint(in);
    offset.y*=sign;
    return in.pos+in.rot.rotate(offset);
}
Vec3 shotLine(const CombatInput& in, const WeaponSpec& row,Vec3 start) {
    const auto axis=sightDir(in),cam=sightOrigin(in);
    if(in.weapon==Weapon::Wire) return cursor(in,start,row.range);
    return (cam+axis*(300.+dot(start-cam,axis))-start).unit();
}
bool selectable(const WeaponSpec& row,const Target& t) {
    return !t.scenery && t.id>0 && t.hp>0 && row.damage[unitIndex(t.kind)]>0;
}
// flight.js:199-222. The ordinary lock uses a projected ring. Once the
// seeker is live, proximity and the cone replace that ring's outer bound,
// but the same projected weight still decides between two candidates.
const Target* targetAt(const CombatInput& in,const WeaponSpec& row,Vec3 cam,Vec3 dir,
                       const std::vector<Target>& targets,const TerrainQuery& world,
                       int current,double meter,std::optional<double> travel={}) {
    const double slope=row.lock ? std::tan(row.lockAngle*rad) : 0.;
    const Target* result=nullptr;
    double best=inf;
    for(const auto& t:targets) {
        if(!selectable(row,t)||t.flareTime>0.) continue;
        if(!travel && in.weapon==Weapon::Ground) {
            if(isAirUnit(t.kind) || t.kind==Unit::Dummy || t.kind==Unit::Infantry || t.kind==Unit::Laser)
                continue;
        } else if(!isAirUnit(t.kind)) continue;
        const auto relative=t.pos-in.pos;
        if((row.lock||(!travel&&row.terminal&&row.detect)) && ((current!=t.id && !row.ignoreLow && low(world,t.pos,t.kind)) ||
                        dot(relative,in.craft==Unit::AA?dir:in.rot.forward())<=1.e-6)) continue;
        const auto offset=t.pos-cam;
        const double depth=dot(offset,dir);
        if(depth<=0 || (!row.sourceDistances && depth>1800.)) continue;
        // Platform acquisition is relative to the aircraft. In-flight radar
        // checks the projectile position and never consults the launcher.
        if(!travel && row.detect>0. && !row.withinDetection(relative.length2()))continue;
        if(travel) {
            const double limit=row.sourceDistances?row.terminal:std::min(row.terminal,row.range-*travel);
            if(offset.length2()>limit*limit || !radarPatch(row,offset,dir) || low(world,t.pos,t.kind))
                continue;
        }
        const double radius=slope ? depth*slope : 4.6+depth*.095;
        const double weight=std::max(0.,offset.length2()-depth*depth)/(radius*radius);
        const double limit=row.lock ? row.lock : row.range;
        const bool inRange=travel || relative.length2()<=limit*limit;
        const bool keep=row.lock && meter==1. && current==t.id && inRange;
        const double priority=keep ? -1. : weight+(inRange ? 0. : 2.);
        if((!travel && weight>1.+1.e-9) || priority>=best) continue;
        if(!clearLine(world,cam,t.pos,2.)) continue;
        if((row.lock||row.detect) && !travel && !clearLine(world,in.pos,t.pos)) continue;
        best=priority;
        result=&t;
    }
    return result;
}
int arcTarget(const CombatInput& in,const WeaponSpec& row,const std::vector<Target>& targets,
              const TerrainQuery& world,Vec3 start,Vec3 dir) {
    double nearest=inf;
    int result=0;
    for(const auto& t:targets) {
        if(!selectable(row,t)) continue;
        auto offset=t.pos-start;
        double distance;
        if(t.vehicleHull&&in.weapon==Weapon::Wire){
            distance=chassisEntry(t,start,start+dir*row.range,0.,false)*row.range;
            if(distance>=nearest)continue;
        }else if(in.weapon==Weapon::Wire) {
            distance=segmentEntry(offset,dir,t.radius,row.range);
            if(distance>=nearest) continue;
        } else {
            const double h=dir.x*dir.x+dir.y*dir.y;
            distance=h>.015 ? (offset.x*dir.x+offset.y*dir.y)/h : dot(offset,dir);
            if(distance<0 || distance>row.range || distance>=nearest) continue;
            offset-=dir*distance;
            offset.z+=drop(row,distance);
            if(offset.length()>t.radius) continue;
        }
        if(!clearLine(world,sightOrigin(in),t.pos,2.)) continue;
        nearest=distance;
        result=t.id;
    }
    return result;
}
std::optional<Prediction> predict(const CombatInput& in,const WeaponSpec& row,
                                   const TerrainQuery& world,Vec3 start,Vec3 dir) {
    if(row.lock || row.terminal || in.weapon==Weapon::Wire) return {};
    Vec3 point;
    const auto sample=[&](double d) {
        point=start+dir*d;
        point.z-=drop(row,d);
        return point.z<=floorAt(world,point) || (world.collide && world.collide(point));
    };
    // client212.predict is in Hz and seconds. Keep flight.js' narrow
    // obstacle substeps and exactly six refinements of the first hit.
    const double max=row.predictionHz ? std::min(row.range,row.speed*row.predictionSeconds) : row.range;
    const double stride=row.predictionHz ? row.speed/row.predictionHz : 10.;
    const double step=stride/std::ceil(stride/10.);
    for(double d=step;d<=max+step;d+=step) {
        if(!sample(std::min(d,max))) continue;
        double lo=d-step,hi=std::min(d,max);
        for(int k=0;k<6;++k) {
            const double mid=(lo+hi)*.5;
            if(sample(mid)) hi=mid;
            else lo=mid;
        }
        sample(hi);
        return Prediction{point,hi,hi/row.speed};
    }
    return {};
}
} // namespace ord

double Ordnance::dropAt(const WeaponSpec& row,double metres){
    return ord::drop(row,metres);
}

#include "AircraftCue.inl"

void Ordnance::updatePlayer(const CombatInput& in, const std::vector<Target>& targets,
                            const TerrainQuery& world) {
    const Weapon w=in.weapon;
    auto row=spec(w);
    if(classic_ && in.craft==Unit::Heavy && !row.lock &&
       std::any_of(targets.begin(),targets.end(),[](const Target& t){return t.useHull;})) {
        // tuning.js shotProfile extends the classic heavy pair in a duel.
        for(int i=0;i<4;++i) row.damage[i]=row.classicDamage;
    }
    if(w!=lastWeapon_ || flareLeft>0 || in.rear || !row.lock) {
        lockId=0;
        lock=0;
    }
    lastWeapon_=w;
    prediction.reset();
    arcId=detectedId=0;
    detectedDistance=0.;
    const bool gunner=in.craft==Unit::AA;
    if(gunner){
        if(carrier_!=Unit::AA||(w!=Weapon::AA20&&w!=Weapon::AA30&&w!=Weapon::AAPair&&w!=Weapon::AARadar))return;
    }else if(!ord::playerWeapon(w)||in.craft==Unit::Transport)return;
    Magazine& m=magazines_[ord::idx(w)];
    const Vec3 start=ord::rackPoint(in,row,m.fired),dir=ord::shotLine(in,row,start);
    if(w==Weapon::Wire) wireRelease_=dir;
    if(in.rear) return;
    if((row.lock || (row.terminal&&row.detect)) && flareLeft<=0) {
        const auto* target=ord::targetAt(in,row,ord::sightOrigin(in),ord::sightDir(in),
                                        targets,world,lockId,lock);
        if(target&&row.detect>0.) {
            detectedId=target->id;
            detectedDistance=(target->pos-in.pos).length();
        }
        const int choice=row.lock && target && (target->pos-in.pos).length()<=row.lock ? target->id : 0;
        if(!choice || choice!=lockId) lock=0.;
        lockId=choice;
        if(lockId && lock<1.) {
            lock+=dt/row.lockTime;
            if(lock>=1.-1.e-9) {
                lock=1.;
                CombatEvent e;
                e.kind=EventKind::Acquired;
                e.weapon=w; e.pos=in.pos; e.target=lockId; e.time=time; e.owner=in.craft;
                events.push_back(e);
            }
        }
    }
    arcId=row.lock?lockId:row.terminal&&row.detect?detectedId:ord::arcTarget(in,row,targets,world,start,dir);
    prediction=ord::predict(in,row,world,start,dir);

    if(!in.fire || trigger_>0 || (row.lock && (!lockId || lock<1.)) || !ord::canFire(m)) return;
    ord::spend(m,row);
    trigger_=std::min(.09,row.interval);
    Shot s;
    s.id=nextId_++;
    s.weapon=w;
    s.profile=row;
    s.owner=in.craft;
    s.target=row.lock ? lockId : 0;
    if(w==Weapon::Wire) {
        s.courseId=nextCourse_++;
        courses.push_back({s.courseId,0.,row.range,{},ord::inf,row.speed});
    }
    s.pos=s.origin=s.prev=start;
    s.dir=dir;
    if(w==Weapon::Wire&&(!legacy211_||row.tableFire))s.dir=ord::wireDirection(in,row,start,targets,world,row.range,&s.cursor);
    if(row.tableFire) {
        const double halfAngle=ord::cone(w,row,m,time);
        // In the explicit Pro exercise only, an aligned solution compensates
        // dispersion at the muzzle. Heat, bloom state, collision and the actual
        // ballistic integrator are unchanged. No projectile is steered in flight.
        s.zeroed=in.proZero&&gunner&&(w==Weapon::AA20||w==Weapon::AA30);
        if(!s.zeroed)s.dir=ord::disperse(s.dir,halfAngle,launchSeed_,w,0,m.fired);
        ++m.fired;
    }else if(row.spread>0) {
        m.burst=m.lastTap && time-*m.lastTap<row.interval+.23 ? m.burst+1 : 0;
        m.lastTap=time;
        const double radius=row.spread*std::min(1.,.09+.33*m.burst)*std::sqrt(randomUnit());
        const Vec3 side=ord::spreadAxis(s.dir,2.*pi*randomUnit());
        s.dir=(s.dir+side*radius).unit();
    }
    if(w==Weapon::Wire)s.wireCommand=s.dir;
    s.launch=s.dir;
    s.speed=row.speed;
    ++fired;
    shots.push_back(s);
    events.push_back(ord::event(EventKind::Launch,s,time));
    if(m.hot) events.push_back(ord::event(EventKind::Hot,s,time));
    // Keep the target assigned to the missile. Holding the crosshair on
    // this vehicle starts automatic reacquisition on the very next tick.
    if(row.lock&&row.autoUnlock){lockId=0;lock=0.;arcId=0;}
}

void Ordnance::observeAttacker(const Ordnance& other,int id,Unit victim){
    constexpr int namespaceOffset=1<<25;
    for(const auto& airborne:other.shots){
        if(airborne.enemy)continue;
        Shot replica=airborne;
        replica.enemy=replica.replica=true;
        replica.source=id;replica.target=0;replica.id+=namespaceOffset;
        replica.courseId=0;
        shots.push_back(replica);
    }
    for(auto e:other.events){
        if(e.enemy)continue;
        e.id+=namespaceOffset;e.source=id;e.target=0;e.enemy=true;e.time=time;e.scoreDelta=0;
        if(e.kind==EventKind::Hit){
            Shot incoming;
            incoming.enemy=true;incoming.source=id;incoming.id=e.id;
            incoming.owner=e.owner;incoming.weapon=e.weapon;incoming.dir=e.dir;
            incoming.pos=e.pos;incoming.prev=e.segmentStart;incoming.travel=e.distance;
            damage(incoming,e.amount,victim);
        }else if(e.kind==EventKind::Launch||e.kind==EventKind::Impact||e.kind==EventKind::Expire)
            events.push_back(e);
    }
}
// Transfer a launched seeker exactly once. Ballistic shots remain on the
// opponent rack for the entire swept flight, just as in AA practice. The
// renderer gets their display-only copies, never additional hit tests.
void Ordnance::acceptRival(Ordnance& other,int source,Unit victim,Vec3 where,Weapon selected){
    bool launched=false;
    for(auto& s:other.shots){
        if(s.enemy||(!ord::chase(s.weapon)&&!ord::radar(s.weapon)))continue;
        Shot live=s;
        live.source=source;live.target=0;live.enemy=true;
        live.id=nextId_++;live.type=ord::chase(s.weapon)?9:8;
        live.strength=rules_.lockStrength*.01;
        shots.push_back(live);
        events.push_back(ord::event(EventKind::Launch,live,time));
        launched=true;
        s.enemy=true;
    }
    std::erase_if(other.shots,[](const Shot& s){return s.enemy;});
    std::erase_if(other.events,[](const CombatEvent& e){return ord::chase(e.weapon)||ord::radar(e.weapon);});
    if(other.lock>0.&&!launched&&flareLeft<=0.&&ord::chase(selected)){
        const auto remaining=(1.-other.lock)*other.spec(selected).lockTime;
        alerts.push_back({remaining<=.18?AlertStage::Locked:AlertStage::Pending,selected,where,other.lock,source,
                          (1<<24)+source,9,remaining});
    }
    observeAttacker(other,source,victim);
}

void Ordnance::damage(const Shot& s, double value, Unit craft) {
    if(hp<=0 || value<=0 || s.practiceOnly || (invulnerable>0 && s.weapon!=Weapon::Crash)) return;
    const double amount=unlimited?value:std::min(hp,value);
    if(!unlimited)hp=std::max(0.,hp-value);
    receiveHit();
    supplyPause_=3.;
    invulnerable=.15;
    CombatEvent e=ord::event(EventKind::Damage,s,time);
    if(ord::concise(amount)>0)
        losses.push_back({ord::concise(time),ord::concise(amount),ord::concise(hp),
                          s.weapon,s.owner,s.source,e.locked});
    e.victim=craft;
    e.amount=amount;
    e.remaining=hp;
    events.push_back(e);
    if(hp<=0) {
        e.kind=EventKind::Death;
        e.scoreDelta=-200;
        events.push_back(e);
    }
}

namespace ord {
// Game-only motion fit. The exported rows do not describe native steering.
// Use the same in-game flight clock for both player and AI. At the start
// of each frame the aircraft is already at the end-of-frame position.
// Re-estimate only from its current animation velocity. No future inputs,
// camera axes, snap turns, enlarged hulls or unconditional damage.
Vec3 followPoint(const Shot& s,const WeaponSpec& row,Vec3 offset,Vec3 velocity,
                 double ageAtEnd,double amount){
    if(velocity.length2()<eps||amount<=0.)return offset;
    const double pace=std::max(eps,s.pace);
    const double next=Ordnance::travelAt(row,ageAtEnd);
    const double available=std::max(0.,row.range-s.travel)/pace;
    const double elapsed=Ordnance::travelAt(row,std::max(0.,ageAtEnd-dt));
    const double left=std::max(0.,next-elapsed);
    const auto estimate=[&](double distance){
        const double span=std::max(0.,std::min(available,distance/pace)-left);
        return std::max(0.,Ordnance::flightTime(row,next+span)-ageAtEnd);
    };
    double time=estimate(offset.length());
    for(int n=0;n<4;++n){
        const double sample=estimate((offset+velocity*time).length());
        time=.5*(time+sample);
    }
    return offset+velocity*(amount*time);
}
double motionWeight(Unit craft,Quat pose){
    if(craft==Unit::Scout||craft==Unit::Heavy)return smooth(.42,.98,pose.up().z);
    return 1.;
}
void enemyGuidance(Shot& s,const WeaponSpec& row,const CombatInput& in,
                   const TerrainQuery& world,bool flaring,double strength,double step) {
    const Vec3 offset=in.pos-s.pos;
    const double gap=offset.length();
    const double turn=rate(row,in.craft)*dt*strength;
    const double up=in.rot.up().z;
    if(s.diverted || s.passed || s.outrun) {
        if(s.diverted && s.bendAge<.09) {
            s.bendAge+=dt;
            s.dir=mix(s.bendFrom,s.bendTo,smooth(0.,.09,s.bendAge)).unit();
        }
        return;
    }
    if(s.weapon==Weapon::AT4) {
        Vec3 delta=s.launch*step;
        delta.z-=(drop(row,s.travel+step)-drop(row,s.travel))/(s.pace*s.pace);
        s.dir=delta.unit();
        return;
    }
    if(radar(s.weapon)) {
        // Terminal capture is missile-relative. Flight still ends at MaxDistance.
        if(!s.captured && s.age>=row.seekAfter && gap<=row.terminal && !in.protectedStart && !flaring &&
           !low(world,in.pos,in.craft) && radarPatch(row,offset,s.dir) && clearLine(world,s.pos,in.pos))
            s.captured=true;
        if(s.captured){
            const auto aim=row.tracking&&row.fitted?
                followPoint(s,row,offset,in.vel,s.age,motionWeight(in.craft,in.rot)):offset;
            if(aim.length2()>eps)s.dir=steer(s.dir,aim.unit(),turn);
        }
        return;
    }
    if(s.weapon==Weapon::Javelin && s.age<row.loft) {
        const double climb=std::min(row.ascent,row.up*s.age);
        const double elevation=std::min(row.tilt*rad,
            std::atan2(climb,row.speed)+std::asin(clamp(s.launch.z,-1.,1.)));
        Vec3 horizontal=Vec3{s.launch.x,s.launch.y,0}.unit();
        if(!horizontal.length2()) horizontal={1,0,0};
        s.dir=horizontal*std::cos(elevation)+Vec3{0,0,std::sin(elevation)};
        return;
    }
    const bool canOutrun=s.weapon==Weapon::Javelin ||
        (s.weapon==Weapon::Stinger && in.craft==Unit::Jet && in.boost && !in.hover);
    if(row.fitted) {
        // An instantaneous speed comparison incorrectly ended tracking
        // during a sideways pass, even while the video-game gap was shrinking.
        // The 0.30 s hold and the interpretation of the angle field are
        // Airshift fits, not a claim to reproduce the game's native function.
        const bool opening=canOutrun && dot(in.vel,offset)>gap*row.top*s.pace;
        s.opening=opening?s.opening+dt:0.;
        if(s.opening+.000001>=.30&&(!row.tracking||s.weapon!=Weapon::Javelin))s.outrun=true;
    }else if(canOutrun && in.vel.length()>row.top*s.pace && dot(in.vel,offset)>0)s.outrun=true;
    const bool banking=chase(s.weapon)&&(in.craft==Unit::Scout || in.craft==Unit::Heavy)&&
                       up<=std::cos(pi*.25*strength);
    // Practice assists only. The recordings distinguish rolling out of the
    // line of fire from merely holding a bank in a stationary helicopter.
    // Keep an offset in the game reticle for steady crossing targets and
    // fade it during a rotor break. No overrides of the path, collision
    // test or per-frame rotation budget. Not supplied native game logic.
    Vec3 desired=offset;
    if(row.tracking&&row.fitted&&s.weapon!=Weapon::Javelin&&!s.outrun){
        desired=followPoint(s,row,offset,in.vel,s.age,motionWeight(in.craft,in.rot));
    }else if(row.fitted&&s.weapon!=Weapon::FootWire&&s.weapon!=Weapon::Javelin&&!s.outrun){
        const bool agile=in.craft==Unit::Scout||in.craft==Unit::Heavy;
        const double hold=agile ? smooth(.42,.98,up):1.;
        const double focus=(in.craft==Unit::Jet||chase(s.weapon)) ? .27 :
                           in.craft==Unit::Transport?.16:.085;
        const double lead=std::min(focus,gap*.93/(row.top*s.pace));
        desired+=in.vel*(lead*hold);
    }
    if(banking&&(!row.fitted||(gap<150.&&angle(s.dir,desired)>turn+eps&&
        cross(in.vel,offset).length()>gap*3.)))s.slipped=true;
    if(s.weapon==Weapon::FootWire) {
        s.cursor+= (in.pos-s.cursor)*(1.-std::exp(-dt*1.72));
        desired=s.cursor-s.pos;
    } else if(s.weapon==Weapon::AAPair && !row.fitted) {
        // Only the original exercise added an artificial left/right arc.
        const double side=s.member ? 1. : -1.;
        desired+=s.across*(side*std::min(6.,gap*.05)*std::min({1.,s.age*3.,gap/100.}));
    }
    if(s.slipped || s.outrun) return;
    const bool fixed=!row.fitted && (chase(s.weapon) ||
                     (in.craft==Unit::Jet && s.type>=1 && s.type<=3) ||
                     (s.weapon==Weapon::Stinger && in.craft==Unit::Transport && in.hover && up>=.34));
    if(desired.length2()>eps)s.dir=fixed ? desired.unit() : steer(s.dir,desired.unit(),turn);
}

// arcade.js:196-311. data210=false uses authored motions, including
// a distinct terminal animation, not the speed ramps from wave210.js.
void legacyWave(Shot& s,const WeaponSpec& row,const CombatInput& in,
                const TerrainQuery& world,bool flaring,double strength) {
    const double speed=row.speed*s.pace;
    const double up=in.rot.up().z;
    const auto follow=[&](double amount) {s.cursor+=(in.pos-s.cursor)*amount;};
    if(s.passed || s.diverted) {
        if(s.diverted && s.bendAge<.09) {
            s.bendAge+=dt;
            s.dir=mix(s.bendFrom,s.bendTo,smooth(0.,.09,s.bendAge)).unit();
        }
        s.pos+=s.dir*(speed*dt);
        return;
    }
    if(row.terminal) {
        const bool banked=s.weapon==Weapon::JetRadar;
        if(!s.captured) {
            s.pos+=s.dir*(speed*dt);
            const auto offset=in.pos-s.pos;
            if(flaring || in.protectedStart || offset.length2()>row.terminal*row.terminal ||
               low(world,in.pos,in.craft) || !clearLine(world,s.pos,in.pos) || !radarPatch(row,offset,s.dir))
                return;
            s.captured=true;
            s.radarEntry=s.pos;
            s.radarAt=s.age;
            s.radarBeat=std::min((banked ? .43 : .54)/s.pace,offset.length()/speed);
            return;
        }
        const double progress=std::min(1.,(s.age-s.radarAt)/std::max(.001,s.radarBeat));
        const double u=progress*(.45+.55*progress),arc=std::sin(pi*u);
        if(!s.markerSet) {
            s.cursor=in.pos;
            s.across=Vec3{-s.dir.y,s.dir.x,0}.unit();
            s.markerSet=true;
        }
        follow(1.-std::exp(-dt*17.*strength));
        s.pos=s.radarEntry+(s.cursor-s.radarEntry)*u;
        s.pos.z+=(banked ? 4. : 1.)*arc;
        if(banked) s.pos+=s.across*((s.wave>0 && s.wave%2 ? 1. : -1.)*6.*arc);
        if(u>=1.) s.passed=true;
        return;
    }
    if(chase(s.weapon)) {
        if(!s.slipped) {
            s.dir=(in.pos-s.pos).unit();
            if((in.craft==Unit::Scout || in.craft==Unit::Heavy) && up<=std::cos(pi*.25*strength))
                s.slipped=true;
        }
        s.pos+=s.dir*(speed*dt);
        return;
    }
    const double t=std::min(1.,s.age/s.duration);
    const bool loft=s.type==4,transportHover=s.type==1 && in.craft==Unit::Transport && in.hover;
    if(transportHover && up<.34) s.tilted=true;
    const bool fixed=loft || (in.craft==Unit::Jet && s.type<=3) || (transportHover && !s.tilted);
    const bool escape=loft || (s.type==1 && in.craft==Unit::Jet && in.boost && !in.hover);
    if(escape && in.vel.length()>(loft ? speed : std::min(speed,350./3.6*in.speedFactor+8.)))
        s.outrun=true;
    if(!s.outrun) {
        if(fixed) s.cursor=in.pos;
        else if(s.type>=1 && s.type<=3) {
            struct Pose {double ease,follow,begin,full;};
            static constexpr Pose poses[]={{8.8,.89,.23,.82},{5.5,.81,.20,.75},{12.,.928,.29,.96}};
            const auto& card=poses[s.type-1];
            const double lean=std::acos(clamp(up,-1.,1.));
            const double pose=smooth(0.,1.,(lean-card.begin*strength)/(card.full-card.begin));
            const double hold=card.follow+(strength-1.)*.106;
            const double trail=1.-smooth(0.,1.,(t-hold+.035)/.07);
            const double easing=mix(43.,card.ease,pose),weight=mix(1.,trail,pose);
            follow(1.-std::exp(-dt*easing*weight*strength));
            const double steady=(1.-pose)*(1.-smooth(0.,1.,(std::abs(in.vel.z)-10.)/6.));
            if(steady>0) follow(1.-std::exp(-dt*steady*125.));
        } else if(s.type==7 && t<.93) follow(1.-std::exp(-dt*1.72));
    }
    s.pos=s.origin+(s.cursor-s.origin)*t;
    const double arc=std::sin(t*pi);
    if(s.type==6) s.pos.z+=16.*t*(1.-t);
    if(loft) s.pos.z+=76.*arc;
    if(s.type==3) s.pos+=s.across*((s.member ? 1. : -1.)*arc*(5.+3.*t));
    if(s.type==7) s.pos+=s.across*(std::sin(t*pi*4.)*1.55*arc);
    if(s.type==1) s.pos.z+=arc*2.2;
    if(t>=1.) s.passed=true;
}

// Sample only the unshaken sight ray. The result contains no actor ID or
// velocity. A target that leaves the reticle cannot be followed automatically.
Vec3 wireDirection(const CombatInput& in,const WeaponSpec& row,Vec3 from,
                   const std::vector<Target>& targets,const TerrainQuery& world,double remaining,Vec3* point) {
    const Vec3 eye=sightOrigin(in),axis=sightDir(in);
    const double reach=row.range+std::max(0.,dot(in.pos-eye,axis));
    double d=inf;
    if(world.trace)d=world.trace(eye,eye+axis*reach);
    else if(world.floor)d=obstruction(world,eye,axis,reach);
    for(const auto& t:targets) {
        if(t.hp<=0||t.id<=0||t.scenery||t.radius<=0)continue;
        if(t.useHull&&isAirUnit(t.kind))
            d=std::min(d,wireBodyEntry(t,eye,eye+axis*reach,0.)*reach);
        else if(t.vehicleHull)d=std::min(d,chassisEntry(t,eye,eye+axis*reach,0.,false)*reach);
        else d=std::min(d,segmentEntry(t.pos-eye,axis,t.radius,std::min(reach,d)));
    }
    if(d>eps&&d<=reach){
        const Vec3 towards=eye+axis*d-from;
        // Beyond that surface, do not turn back to hit its back face.
        if(dot(towards,axis)>eps){
            if(point)*point=eye+axis*d;
            return towards.unit();
        }
        if(point)*point=from+axis*remaining;
        return axis;
    }
    const auto dir=cursor(in,from,remaining);
    if(point)*point=from+dir*remaining;
    return dir;
}
Vec3 advanceWire(Shot& s,const WeaponSpec& row,const CombatInput& in,
                 const std::vector<Target>& targets,const TerrainQuery& world,
                 double step,double distance,bool leaving,bool legacy) {
    const bool manual=in.weapon==Weapon::Wire&&!in.rear;
    if(manual){
        s.wireCommand=wireDirection(in,row,s.pos,targets,world,row.range-s.travel,&s.cursor);
        s.releaseTurn=false;
    }else if(legacy){
        if(leaving)s.releaseTurn=true;
    }else if(leaving||s.releaseTurn||in.rear){
        // Finish the last command at the normal turn limit. The command
        // is a point in world space, never a target ID, camera or vehicle.
        // Once through the point, coast on the exit tangent without a U-turn.
        const auto to=s.cursor-s.pos;
        s.releaseTurn=dot(to,s.wireCommand)>eps;
        if(s.releaseTurn)s.wireCommand=to.unit();
    }
    const auto old=s.dir;
    // Reproduce the gravity integration of legacy recordings only.
    const double falling=std::min(distance,std::max(0.,s.travel+distance-row.flat));
    Vec3 tangent=old;
    if(legacy&&falling>0.&&row.gravity>0.) {
        tangent.z-=row.gravity*(falling/row.speed)/row.speed;
        tangent=tangent.unit();
    }
    if((manual||s.releaseTurn)&&s.wireCommand.length2()>.5) {
        // The angular field is interpreted as the per-second turn budget.
        // No extra 23/s input filter. Consume a final captured command at
        // the same bounded rate; never snap multiple wire rounds to one axis.
        const double limit=rate(row,Unit::Light)*step;
        const auto goal=steer(tangent,s.wireCommand,limit);
        s.dir=steer(old,goal,limit);
        if(s.releaseTurn&&dot(s.dir,s.wireCommand)>1.-1.e-10&&
           (legacy||dot(old,s.dir)>1.-1.e-12))s.releaseTurn=false;
    }else s.dir=tangent;
    // Integrate the midpoint tangent. The path integral and the collision
    // segment now have the same length even while turning or coasting.
    return (old+s.dir).unit()*distance;
}
void playerGuidance(Shot& s,const WeaponSpec& row,const CombatInput& in,
                    const std::vector<Target>& targets,const TerrainQuery& world,double step) {
    if(s.diverted){
        if(s.bendAge<.09){
            s.bendAge=std::min(.09,s.bendAge+step);
            s.dir=mix(s.bendFrom,s.bendTo,smooth(0.,.09,s.bendAge)).unit();
        }
        return;
    }
    const Target* target=find(targets,s.target);
    if(s.target>0 && !target) {
        s.target=0;
        s.passed=true;
    }
    if(row.terminal && !target && !s.passed && s.age+eps>=row.seekAfter) {
        target=targetAt(in,row,s.pos,s.dir,targets,world,0,0,s.travel);
        if(target) {s.target=target->id;s.captured=true;}
    }
    if(s.weapon==Weapon::Wire && in.weapon==Weapon::Wire) {
        const Vec3 desired=cursor(in,s.pos,row.range-s.travel);
        const double delta=angle(s.dir,desired);
        if(delta>1.e-7) {
            const auto rotation=alignDirection(s.dir,desired);
            const double turnRate=row.client ? rate(row,Unit::Light) : 4.2;
            const double blend=std::min(1.-std::exp(-23.*step),turnRate*step/delta);
            s.dir=slerp(Quat{},rotation,blend).rotate(s.dir).unit();
        }
    } else if(target) {
        const auto towards=(target->pos-s.pos).unit();
        if(row.client) {
            const auto relative=target->pos-s.pos;
            const auto closing=dot(relative,target->vel-s.dir*s.speed);
            if(dot(towards,s.dir)<=0&&(!row.tracking||closing>=0.)) {s.target=0;s.passed=true;}
            else {
                const auto aim=row.tracking?
                    followPoint(s,row,target->pos-s.pos,target->vel,s.age+step,
                                motionWeight(target->kind,target->rot)):towards;
                if(aim.length2()>eps)s.dir=steer(s.dir,aim.unit(),rate(row,target->kind)*step);
            }
        } else if(chase(s.weapon)) {
            if(!s.slipped) {
                s.dir=towards;
                if((target->kind==Unit::Scout || target->kind==Unit::Heavy) &&
                    target->rot.up().z<=std::cos(pi*.25)) s.slipped=true;
            }
        } else s.dir=(s.dir+(towards-s.dir)*(1.-std::exp(-8.*step))).unit();
    }
}
} // namespace ord

void Ordnance::advancePlayer(const CombatInput& in,std::vector<Target>& targets,
                             const TerrainQuery& world) {
    std::erase_if(courses,[this](const Course& c){return c.until<=time;});
    for(std::size_t k=shots.size();k-->0;) {
        Shot& s=shots[k];
        if(s.enemy) continue;
        const auto& row=s.profile.speed ? s.profile : spec(s.weapon);
        const bool wire=s.weapon==Weapon::Wire;
        const auto priorAxis=s.dir;
        const bool modernWire=wire&&row.tableFire;
        // Rack/dispersion presets may select the old point collider, but
        // changing the preset must not restore dead-reckoned release aim.
        const bool guidedWire=wire&&(!legacy211_||row.tableFire);
        const bool leaving=wire&&lastWeapon_==Weapon::Wire&&in.weapon!=Weapon::Wire;
        if(leaving&&!guidedWire)s.dir=wireRelease_;
        const bool motor=row.top>row.speed && !wire;
        const double left=std::max(0.,row.range-s.travel);
        const bool physical=row.sourceDistances&&!wire;
        const double step=physical?dt:std::min(dt,motor ? std::max(0.,flightTime(row,row.range)-s.age) : left/row.speed);
        const double distance=motor ? std::min(physical?ord::inf:left,travelAt(row,s.age+step)-travelAt(row,s.age)) : row.speed*step;
        Vec3 delta;
        if(guidedWire)delta=ord::advanceWire(s,row,in,targets,world,step,distance,leaving,legacy211_);
        else{
            ord::playerGuidance(s,row,in,targets,world,step);
            delta=s.dir*distance;
            const double axial=physical?travelAt(row,s.age):s.travel;
            delta.z-=ord::drop(row,axial+distance)-ord::drop(row,axial);
        }
        // Clip the LAST segment before testing for hits, including steeply
        // falling rounds. Neither the camera nor the moving launcher is the origin.
        if(row.sourceDistances&&delta.length2()>left*left)delta=delta.unit()*left;
        const double length=delta.length();
        const auto path=delta.unit();
        double at=length;
        Target* target=nullptr;
        for(auto& t:targets) {
            if(t.scenery || t.id<=0 || t.hp<=0 || t.radius<=0) continue;
            if(t.vehicleHull){
                const double entry=ord::chassisEntry(t,s.pos,s.pos+delta,modernWire?launch::wireRadius:0.)*length;
                if(entry<=at){target=&t;at=entry;}
                continue;
            }
            if(t.useHull && isAirUnit(t.kind)) {
                if(modernWire||s.owner==Unit::AA){
                    const double contact=ord::wireBodyEntry(t,s.pos,s.pos+delta,modernWire?launch::wireRadius:.01)*length;
                    if(contact<=at){target=&t;at=contact;}
                    continue;
                }
                const auto a=(t.hasPrior ? t.priorRot : t.rot).conj().rotate(s.pos-(t.hasPrior ? t.priorPos : t.pos));
                const auto b=t.rot.conj().rotate(s.pos+path*length-t.pos);
                if(ord::hull(t.kind,a,b,data210_)) target=&t;
                continue;
            }
            const auto off=t.pos-s.pos;
            if(wire) {
                const double contact=ord::segmentEntry(off,path,t.radius+(modernWire?launch::wireRadius:0.),at);
                if(contact<=at) {target=&t;at=contact;}
            } else {
                const double along=clamp(dot(off,path),0.,length);
                if(along<=at && (off-path*along).length2()<t.radius*t.radius) {
                    target=&t;
                    at=along;
                }
            }
        }
        s.prev=s.pos;
        s.speed=step>0 ? distance/step : 0.;
        bool blocked=false,done=false;
        if(wire) {
            const double stop=ord::obstruction(world,s.pos,path,at);
            blocked=std::isfinite(stop);
            s.pos+=path*(blocked ? stop : at);
            const double actual=(s.pos-s.prev).length();
            done=actual>=left-1.e-8;
            const double used=std::min(actual,left);
            s.travel=done ? row.range : s.travel+used;
            s.age+=used/row.speed;
            for(auto& c:courses) if(c.id==s.courseId) {
                c.metres=s.travel;
                c.speed=step>ord::eps?length/step:0.;
                c.elapsed=s.age;
                c.turnRate=step>ord::eps?ord::angle(priorAxis,s.dir)/(step*rad):0.;
                c.settling=s.releaseTurn;
                if(blocked) {
                    const double agl=s.pos.z-ord::floorAt(world,s.pos);
                    c.reason=agl<.001 ? "地形" : "建筑";
                } else if(target) c.reason=ord::selectable(row,*target) ? "命中" : "碰撞";
                else if(done) c.reason="到达射程";
                if(!c.reason.empty()) c.until=time+2.;
                break;
            }
        } else if(physical) {
            const auto stop=ord::obstruction(world,s.prev,path,at);
            blocked=std::isfinite(stop);
            const double moved=blocked?stop:at;
            s.pos+=path*moved;
            s.age+=step;
            done=moved>=left-ord::eps;
            s.travel=done?row.range:s.travel+moved;
        } else {
            s.pos+=path*at;
            blocked=!ord::clearLine(world,s.prev,s.pos) || s.pos.z<ord::floorAt(world,s.pos);
            s.age+=step;
            s.travel+=distance; // scalar integral, independent of the drop offset
            done=s.travel>=row.range-.0001;
        }
        if(!blocked && !target && !done) continue;
        if(!blocked && target && ord::selectable(row,*target)) {
            s.target=target->id;
            const double before=target->hp;
            const double decay=s.owner==Unit::AA?ord::trainingFalloff(s.weapon,target->kind,s.travel):1.;
            const auto impact=row.damage[ord::unitIndex(target->kind)]*decay;
            if(!target->unlimited)target->hp=std::max(0.,ord::concise(before-impact));
            CombatEvent hit=ord::event(EventKind::Hit,s,time);
            hit.victim=target->kind;
            hit.amount=ord::concise(target->unlimited?impact:before-target->hp);
            hit.remaining=target->hp;
            events.push_back(hit);
            ++hits;
            if(!target->hp) {
                if(target->id==lockId) {lockId=0;lock=0;}
                if(target->id==detectedId) {detectedId=0;detectedDistance=0.;}
                if(target->useHull) pending_.clear();
                hit.kind=EventKind::Kill;
                hit.scoreDelta=clearScore();
                events.push_back(hit);
                ++kills;
            }
        } else {
            events.push_back(ord::event(blocked || target ? EventKind::Impact : EventKind::Expire,s,time));
        }
        shots.erase(shots.begin()+k);
    }
}

void Ordnance::advanceWaves(const CombatInput& in,const TerrainQuery& world,const std::vector<Target>& targets) {
    const auto priorPos=priorPose_ ? prevPos_ : in.pos;
    const auto priorRot=priorPose_ ? prevRot_ : in.rot;
    for(std::size_t k=shots.size();k-->0 && hp>0;) {
        Shot& s=shots[k];
        if(!s.enemy || !s.type) continue;
        const auto& row=s.profile.speed ? s.profile : waveSpec(s.weapon);
        s.prev=s.pos;
        s.age+=dt;
        if(row.client) {
            const double distance=(travelAt(row,s.age)-travelAt(row,s.age-dt))*s.pace;
            const bool wire=!legacy211_&&s.weapon==Weapon::FootWire;
            if(wire){
                // The operator has to keep sight of the target. On loss of
                // sight the missile retains the last aim, not live telemetry.
                const Target* op=s.source>0?ord::find(targets,s.source):nullptr;
                const bool present=s.source<=0||op;
                if(!s.passed&&present&&ord::clearLine(world,op?op->pos:s.origin,in.pos))
                    s.cursor+=(in.pos-s.cursor)*(1.-std::exp(-dt*1.72));
                const auto toward=s.cursor-s.pos;
                if(!s.passed&&dot(toward,s.dir)>ord::eps)
                    s.dir=ord::steer(s.dir,toward.unit(),ord::rate(row,in.craft)*dt*s.strength);
            }else ord::enemyGuidance(s,row,in,world,flareLeft>0,s.strength,distance);
            s.pos+=s.dir*distance;
            // Being beside the target for one tick is not a completed pass.
            // Check relative movement as well as the nose plane. Preserve old tapes.
            const bool separating=(in.pos-s.pos).length2()>=(priorPos-s.prev).length2();
            // A concealed pilot crossing behind a wire must not end an
            // outstanding turn. Only the visible command can end that leg.
            if(wire)s.passed|=dot(s.cursor-s.pos,s.dir)<=0.;
            else if((s.weapon!=Weapon::Javelin || s.outrun || s.diverted) &&
               dot(in.pos-s.pos,s.dir)<=0 && (!row.tracking||separating))
                s.passed=true;
        } else ord::legacyWave(s,row,in,world,flareLeft>0,s.strength);
        const auto offset=in.pos-s.pos;
        if((s.diverted || s.slipped) && s.age>dt && offset.length2()>=(priorPos-s.prev).length2())
            s.passed=true;
        if(s.passed || s.outrun) s.clearTime+=dt;
        const auto delta=s.pos-s.prev;
        const double length=delta.length(),step=std::min(length,std::max(0.,row.range-s.travel));
        if(length>1.e-6) s.dir=delta.unit();
        if(step<length) s.pos=s.prev+s.dir*step;
        s.travel+=step;
        s.speed=step/dt;
        const bool expired=s.travel>=row.range-1.e-7;
        const bool blocked=(step>1.e-6 && !ord::clearLine(world,s.prev,s.pos)) ||
                           s.pos.z<ord::floorAt(world,s.pos);
        const bool collision=!blocked && ord::hull(in.craft,priorRot.conj().rotate(s.prev-priorPos),
                                                  in.rot.conj().rotate(s.pos-in.pos),data210_);
        if(!collision && !blocked && !expired) {
            s.signalled=ord::alarmable(s) && s.clearTime<.35-ord::eps && flareLeft<=0;
            if(s.signalled) alerts.push_back({AlertStage::Incoming,s.weapon,s.pos,1.,s.source,s.id,s.type});
            continue;
        }
        auto e=ord::event(collision || blocked ? EventKind::Impact : EventKind::Expire,s,time);
        if(collision) {
            events.push_back(e);
            damage(s,row.damage[ord::unitIndex(in.craft)],in.craft);
        } else {
            if(s.diverted) ++shields;
            ++dodges;
            // An evasion scores even when no warning should play. The score
            // is attached to the terminal event exactly once (arcade.js:374).
            e.scoreDelta=250;
            events.push_back(e);
            if(ord::alarmable(s)) events.push_back(ord::event(EventKind::Evade,s,time));
        }
        shots.erase(shots.begin()+k);
    }
}

void Ordnance::step(CombatInput& in,std::vector<Target>& targets,const TerrainQuery& world) {
    events.clear();
    alerts.clear();
    // Replicas are only present between completed ticks for the two renderers.
    std::erase_if(shots,[](const Shot& s){return s.replica;});
    const auto beforeGround=std::exchange(in.beforeGround,{});
    const auto rivalTrigger=std::exchange(in.rivalTrigger,{});
    const auto beforeWaves=std::exchange(in.beforeWaves,{});
    const auto afterWaves=std::exchange(in.afterWaves,{});
    if(!ready_ || hp<=0) return;
    time+=dt;
    regenerating=false;
    const bool repairing=repairLeft>0.||(in.repair&&repairCool<=0.&&hp<maxHealth);
    advanceSkills(in);
    for(int k=1;k<count_;++k) {
        if(!ord::tick(magazines_[k],rows_[k])) continue;
        Shot s; s.owner=in.craft; s.weapon=static_cast<Weapon>(k); s.pos=in.pos;
        events.push_back(ord::event(EventKind::Cooled,s,time));
    }
    if(in.crash||in.contactLoss>0.) {
        Shot s;
        s.weapon=Weapon::Crash; s.owner=in.craft;
        s.pos=in.contactLoss>0.?in.contactPoint:in.pos;
        s.dir=in.contactLoss>0.?in.contactDirection:in.rot.forward();
        damage(s,in.crash?hp:in.contactLoss,in.craft);
    }
    for(const auto& touch:in.contacts){
        const auto lookup=[&](int id)->Target*{
            if(!id)return nullptr;
            for(auto& t:targets)if(t.id==id&&isAirUnit(t.kind))return &t;
            return nullptr;
        };
        auto* a=lookup(touch.first);auto* b=lookup(touch.second);
        if(!b||b->hp<=0.||(touch.first&&(!a||a->hp<=0.)))continue;
        const auto hit=[&](Target& victim,Unit source,int id,double value,bool local){
            if(value<=0.)return;
            const double amount=victim.unlimited?value:std::min(victim.hp,value);
            if(!victim.unlimited)victim.hp=std::max(0.,victim.hp-amount);
            CombatEvent e{local?EventKind::Hit:EventKind::Impact,Weapon::Crash,touch.point,touch.normal};
            e.enemy=!local;e.target=victim.id;e.source=id;e.owner=source;e.victim=victim.kind;
            e.time=time;e.amount=amount;e.remaining=victim.hp;
            events.push_back(e);
            if(victim.hp<=0.){
                e.kind=EventKind::Kill;
                if(local){e.scoreDelta=clearScore();++kills;}
                events.push_back(e);
                if(lockId==victim.id){lockId=0;lock=0.;}
                if(detectedId==victim.id){detectedId=0;detectedDistance=0.;}
            }
        };
        // Resolve both halves even when the collision destroys both planes.
        // No extra weapon hits or rounds are added to firing accuracy.
        if(a)hit(*a,b->kind,b->id,touch.lossA,false);
        else{
            Shot impact;impact.weapon=Weapon::Crash;impact.owner=b->kind;
            impact.source=b->id;impact.pos=touch.point;impact.dir=-touch.normal;
            impact.enemy=true;
            damage(impact,touch.lossA,in.craft);
        }
        hit(*b,a?a->kind:in.craft,touch.first,touch.lossB,!a);
    }
    if(hp>0) {
        // flight.js:1254-1259. Only existing player pulses move. A target
        // destroyed on this tick cannot fire a ground effect or release a
        // countdown. Supply is last so it cannot fund this frame's shot.
        advancePlayer(in,targets,world);
        updatePlayer(in,targets,world);
        for(auto it=racks_.begin();it!=racks_.end();) {
            const auto [source,w]=it->first;
            const Target* actor=ord::find(targets,source);
            if(!actor) {it=racks_.erase(it);continue;}
            // Ground magazines advance in stage.js turn() only. Persistent
            // missile racks charge even while another launcher is active.
            if(w!=ord::groundWeapon(actor->kind)) ord::tick(it->second.mag,waveSpec(w));
            ++it;
        }
        if(beforeGround) beforeGround();
        advanceGround(in,targets,world);
        if(rivalTrigger)rivalTrigger(*this,world);
        else advanceDuel(in,targets,world);
        advanceEffects(in,world);
        if(hp>0) {
            if(beforeWaves) beforeWaves(in,*this);
            enqueue(in,targets,world);
            if(flareLeft>0) breakLocks();
            advancePending(in,targets,world);
            advanceWaves(in,world,targets);
            if(afterWaves) afterWaves(*this);
        }
        if(hp>0) supply(in);
        // Damage is resolved first. A lethal hit can never be undone by passive repair.
        if(!oldRecovery&&!repairing&&!supplying_&&!unlimited&&hp>0.&&hp<maxHealth&&
           time-lastHurt>recoveryDelay+1.e-8){
            hp=std::min(maxHealth,hp+dt*recoveryRate);
            if(maxHealth-hp<1.e-8)hp=maxHealth;
            regenerating=hp<maxHealth;
        }
    }
    if(hp<=0) {
        alerts.clear();
        shots.clear();
        pending_.clear();
        lock=0;
        arcId=lockId=detectedId=0;detectedDistance=0.;
        prediction.reset();
    } else {
        std::stable_sort(alerts.begin(),alerts.end(),[&](const Alert& a,const Alert& b) {
            if(a.stage!=b.stage) return a.stage>b.stage;
            const bool incoming=a.stage==AlertStage::Incoming;
            const double x=incoming ? (a.pos-in.pos).length2() : a.seconds;
            const double y=incoming ? (b.pos-in.pos).length2() : b.seconds;
            return x==y ? a.id<b.id : x<y;
        });
    }
    priorPose_=std::any_of(shots.begin(),shots.end(),[](const Shot& s){return s.enemy && (s.type>0||s.rangeCannon);}) ||
               std::any_of(pending_.begin(),pending_.end(),[](const Pending& p){return p.request.type!=10;});
    prevPos_=in.pos;
    prevRot_=in.rot;
}
} // namespace air
