// Airshift | MIT. C++ port of flight.js, jet-*.js and rotor64.js.
// See Docs/FLIGHT.md for units, handoff attribution and calibration limits.
#include "Jet.h"

#include <initializer_list>
#include <bit>
#include <cstring>
#include <fstream>
#include "FlightTables.h"
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace air {
namespace flight_detail {

static_assert(std::endian::native==std::endian::little && sizeof(double)==8);
constexpr int jet=0, scout=1, heavy=2, transport=3;
constexpr int Pitch=0, Roll=1, Yaw=2;
constexpr double sign(double x) { return (x>0)-(x<0); }
constexpr double clip(double x,double bound) { return clamp(x,-bound,bound); }
constexpr double slew(double now,double to,double size) { return now+clip(to-now,size); }
inline double damp(double now,double to,double rate,double seconds=dt) {
    return mix(now,to,-std::expm1(-rate*seconds));
}
inline double degreesFromCos(double x) { return std::acos(clip(x,1))/rad; }
inline double wrap(double angle) { return std::atan2(std::sin(angle),std::cos(angle)); }
inline double bounded(double value,double lo,double hi,double fallback) {
    return std::isfinite(value)?clamp(value,lo,hi):fallback;
}

// In each row: x, y, interpolation flag, incoming derivative, outgoing derivative.
// At equal abscissae the left value wins at the knot. Immediately afterwards
// the last duplicate is the left endpoint. No extrapolation is assumed.
struct Knot { double x,y,mode,in,out; };
static_assert(sizeof(Knot)==5*sizeof(double));
struct Curve {
    std::vector<Knot> points;
#if defined(AIRSHIFT_LOOKUP_TEST)
    struct Counters {
        unsigned calls=0,below=0,above=0;
        double lo=0,hi=0;
        void sample(double x,double first,double last) {
            if(calls++==0)lo=hi=x;
            if(x<lo)lo=x;
            if(x>hi)hi=x;
            below+=x<first;
            above+=x>last;
        }
    };
    mutable Counters seen{};
#endif
    double operator()(double x=0) const {
        if(points.empty()) return 0;
#if defined(AIRSHIFT_LOOKUP_TEST)
        seen.sample(x,points.front().x,points.back().x);
#endif
        if(x<=points.front().x) return points.front().y;
        for(std::size_t i=1;i<points.size();++i) {
            const auto& b=points[i];
            if(x>b.x) continue;
            const auto& a=points[i-1];
            const double w=b.x-a.x, t=(x-a.x)/w, u=1-t;
            if(a.mode==0) return mix(a.y,b.y,t);
            return a.y*u*u*(1+2*t)+b.y*t*t*(1+2*u)+w*t*u*(a.out*u-b.in*t);
        }
        return points.back().y;
    }
};

// Bind compound names once at load. No string allocation in a simulation step.
struct Axis {
    double nominal=0, rise=0, fall=0, steady=0, power=0, limit=0;
    const Curve *accel=nullptr, *drag=nullptr, *ratio=nullptr, *damping=nullptr;
    const Curve *coast=nullptr, *reverse=nullptr, *weight=nullptr, *camDelta=nullptr;
    const Curve *tpp=nullptr, *fpp=nullptr, *shoulder=nullptr;
    const Curve *movement=nullptr, *movementDamp=nullptr;
    const Curve *suspAccel=nullptr, *suspScale=nullptr, *suspDamp=nullptr;
};
struct Profile {
    std::map<std::string,Curve,std::less<>> values;
    std::array<Axis,3> axes;
    double liftKnee=0.; // speed of first full-support sample, in m/s
    const Curve& curve(std::string_view name) const {
        static const Curve zero;
        auto it=values.find(name);
        return it==values.end()?zero:it->second;
    }
    double operator()(std::string_view name,double x=0) const { return curve(name)(x); }

    bool prepare(int kind) {
        const auto& f=*this;
        for(auto name:{"mass","handling","ceiling","lift","drag","AngularDampPC"})
            if(!(f(name)>0)) return false;
        const bool wing=kind==jet||kind==transport;
        if(curve("vtol").points.empty() || bool(f("vtol"))!=wing ||
           (wing && !(f("transition")>0)) || !(f("verticalRatio04")>0))return false;
        for(int lens=2;lens<=5;++lens) {
            const auto id=std::to_string(lens);
            if(!(f("mdv"+id)>0))return false;
            for(int n=1;n<=4;++n)
                if(!(f("gain"+id+"_"+std::to_string(n))>0))return false;
        }
        if(wing && !(f("MinRpmPC")<f("IdleRpmPC") && f("IdleRpmPC")<f("MaxRpmPC")
            && f("min")<f("cruise") && f("cruise")<f("top") && f("UpRpmChangeSpeedPC")>0
            && curve("RpmAccelerationCurvePC").points.size()>=2
            && f("LiftAccelerationCurvePC",f("cruise")*3.6)>0)) return false;
        if(kind==jet){
            const auto& lift=curve("LiftAccelerationCurvePC").points;
            if(lift.empty())return false;
            for(const auto& key:lift)if(key.y>=lift.back().y){liftKnee=key.x/3.6;break;}
            if(f("bEnableOnGroundExtraDamping")&&curve("OnGroundExtraDampingCurve").points.empty())return false;
        }
        if(kind==jet && (f("HighForwardSpeedSubStepCount")<1 || f("HighForwardSpeedSubStepCount")>12
            || f("OverShoulderCamFOVLerpSpeed")<=0)) return false;
        if(kind!=jet) {
            const auto& liftCurve=curve(wing?"SuspLiftAccelerationCurvePC":"LiftAccelerationCurvePC");
            if(liftCurve.points.size()<3 || liftCurve.points.back().y<=0)return false;
            const double lo=f(wing?"SuspMinLiftRpmPC":"MinLiftRpmPC");
            const double hi=f(wing?"SuspMaxLiftRpmPC":"MaxLiftRpmPC");
            if(!(lo<liftCurve.points[1].x&&hi>liftCurve.points[1].x))return false;
            if(wing&&(!(f("SuspUpLiftChangeSpeedPC")>0&&f("SuspDownLiftChangeSpeedPC")>0)
                ||!(f("JetDriveModeChangeTime")*f("JetDriveModeChangeTimeScalar")>0)
                ||curve("SuspForwardAccelerationRatioCurvePC").points.empty()
                ||curve("SuspRightAccelerationRatioCurvePC").points.empty()
                ||curve("SuspUpAccelerationRatioCurvePC").points.empty()))return false;
        }
        for(int i=0;i<3;++i) {
            Axis& a=axes[i];
            const std::string axis=i==Pitch?"Pitch":i==Roll?"Roll":"Yaw";
            a.accel=&curve(axis+"AccelerationCurvePC");
            a.tpp=&curve("TPPMouseInput"+axis+"RatioPC");
            a.fpp=&curve("FPPMouseInput"+axis+"RatioPC");
            if(a.accel->points.empty() || a.tpp->points.empty()||a.fpp->points.empty())
                return false;
            if(wing) {
                const auto reverse=axis+"DampingWithReverse"+axis+"AngularVel";
                a.nominal=i==Pitch?45.5:i==Roll?150:21.7;
                a.rise=f(axis+"Rise"); a.fall=f(axis+"Fall");
                a.drag=&curve(axis+"VelocityDampingWithInputCurvePC");
                a.ratio=&curve(axis+"AccRatioWithAngularVelocityCurvePC");
                a.damping=&curve(axis+"VelocityDampingWithForwardSpeedCurvePC");
                a.coast=&curve("Normal"+axis+"VelocityDampingCurvePC");
                a.reverse=&curve(reverse+"CurvePC");
                a.weight=&curve(reverse+"ScalarCurvePC");
                a.camDelta=&curve("ControlCam"+axis+"InputDeltaAngleCurve");
                a.shoulder=&curve("OverShoulderCamMouseInput"+axis+"RatioPC");
                if(a.drag->points.empty() || a.rise<=0 || a.fall<=0 || a.ratio->points.empty()) return false;
                a.steady=(*a.drag)(a.nominal)+f("AngularDampPC")*a.nominal;
                a.power=(*a.accel)(320);
                a.limit=a.drag->points.back().x;
                if(a.steady<=0 || a.power<=0 || a.limit<=0) return false;
                if(a.camDelta->points.empty()||a.damping->points.empty()||a.coast->points.empty()||
                   a.reverse->points.empty()||a.weight->points.empty())return false;
                if(kind==transport) {
                    a.suspAccel=&curve("Susp"+axis+"AccelerationCurvePC");
                    a.suspScale=&curve("Susp"+axis+"AccelerationScalarCurvePC");
                    a.suspDamp=&curve("SuspNormal"+axis+"VelocityDampingCurvePC");
                    if(a.suspAccel->points.empty()||a.suspScale->points.empty()||
                       a.suspDamp->points.empty())return false;
                } else if(a.shoulder->points.empty())return false;
            } else {
                a.drag=&curve(axis+"DampingCurvePC");
                a.movement=&curve("Movement"+axis+"Curve");
                a.movementDamp=&curve("MovementDamp"+axis+"Curve");
                a.power=i==Pitch?700:(*a.accel)(i==Roll?60:0);
                if(a.drag->points.empty() || a.power<=0) return false;
                a.limit=a.drag->points.back().x;
            }
        }
        return true;
    }
};

struct TableReader {
    std::vector<unsigned char> buffer;
    std::size_t cursor=0;
    template<class T> bool take(T& item) {
        if(sizeof(T)>buffer.size()-cursor) return false;
        std::memcpy(&item,buffer.data()+cursor,sizeof(T));
        cursor+=sizeof(T);
        return true;
    }
    bool open(const std::filesystem::path& path) {
        auto in=tables::open(path);
        char magic[8];
        std::uint32_t size=0,expected=0;
        if(!in.read(magic,sizeof(magic)) || std::memcmp(magic,"ASCF0005",8)!=0 ||
           !in.read(reinterpret_cast<char*>(&size),4) || size<16 || size>1024*1024 ||
           !in.read(reinterpret_cast<char*>(&expected),4)) return false;
        buffer.resize(size);
        if(!in.read(reinterpret_cast<char*>(buffer.data()),size) ||
           in.peek()!=std::char_traits<char>::eof()) return false;
        std::uint32_t a=1,b=0;
        for(unsigned char c:buffer) { a=(a+c)%65521; b=(b+a)%65521; }
        return (a|(b<<16))==expected;
    }
    bool read(Profile& f,int kind) {
        std::uint32_t count=0;
        if(!take(count) || count<20 || count>256) return false;
        for(std::uint32_t i=0;i<count;++i) {
            unsigned char len=0,knots=0;
            if(!take(len)||!take(knots)||!len||len>127||knots>32||len>buffer.size()-cursor)
                return false;
            std::string key(reinterpret_cast<const char*>(buffer.data()+cursor),len);
            cursor+=len;
            auto [it,added]=f.values.try_emplace(key);
            if(!added) return false;
            auto& pts=it->second.points;
            if(!knots) {
                double value=0;
                if(!take(value) || !std::isfinite(value) || std::abs(value)>1e6) return false;
                pts.push_back({0,value,0,0,0});
            }
            for(int j=0;j<knots;++j) {
                Knot p{};
                if(!take(p) || !std::isfinite(p.x) || !std::isfinite(p.y) ||
                   !std::isfinite(p.in) || !std::isfinite(p.out) || (p.mode!=0&&p.mode!=2) ||
                   (!pts.empty()&&p.x<pts.back().x)) return false;
                pts.push_back(p);
            }
        }
        return f.prepare(kind);
    }
};

} // namespace flight_detail

struct FlightData {
    std::array<flight_detail::Profile,4> frames;
    std::array<flight_detail::Profile,3> priorRotors;
    const flight_detail::Profile& profile(int kind,bool previous)const{
        if(previous&&kind>=flight_detail::scout&&kind<=flight_detail::transport)return priorRotors[kind-1];
        return frames[kind];
    }
    bool prepareOlderTapes(){
        // Older tapes recorded client210's shared dynamics and client212's
        // camera fields at six decimals. Do not round the MH6 local dampers.
        // Only entries identified by rotor_sources and camera_sources differ.
        for(int i=flight_detail::scout;i<=flight_detail::transport;++i){
            auto& prior=priorRotors[i-1];
            prior.values=frames[i].values;
            const auto roundOld=[&](std::initializer_list<const char*> keys){
                const auto round6=[](double x){return std::round(x*1.e6)/1.e6;};
                for(const char* key:keys){
                    const auto field=prior.values.find(key);
                    if(field==prior.values.end())return false;
                    for(auto& p:field->second.points){
                        p.x=round6(p.x);p.y=round6(p.y);p.in=round6(p.in);p.out=round6(p.out);
                    }
                }
                return true;
            };
            if(i==flight_detail::transport){
                if(!roundOld({"JetYawRotationOffsetFromUpRightCos","JetPitchRotationOffsetFromUpUpCos",
                           "JetPitchRotationOffsetFromPitch_RollScalar","JetSpringOriginYOffsetFromUpRightCos",
                           "JetSpringOriginZOffsetFromUpCos","JetFPPCamPitchRotOffsetFromPitchAngle"}))return false;
            }else{
                if(!roundOld({"MovementDampYawCurve","MovementYawCurve","RightAccelerationRatioCurvePC",
                             "RightTargetOffsetCurveWithAngularVelocities[0]","speed_FPPUpTargetOffset",
                             "speed_FPPPitchTargetOffsetWithAngularAcceleration"}))return false;
                if(i==flight_detail::heavy&&!roundOld({"PitchDampingCurvePC","RollDampingCurvePC","YawDampingCurvePC",
                                                    "UpTargetOffsetCurves[0]","FPPPitchTargetRotationOffset"}))return false;
            }
            // Rebind pointers in the old set, including the prepared axis caches.
            if(!prior.prepare(i))return false;
        }
        return true;
    }
};

#if defined(AIRSHIFT_LOOKUP_TEST)
void Jet::drainLookups(std::ostream& stream,const char* phase) const {
    const char* tags[]={"jet","scout","heavy","transport"};
    for(int i=0;i<4;++i) {
        for(const auto& [key,curve]:data->frames[i].values) {
            auto& c=curve.seen;
            if(c.calls)
                stream<<phase<<','<<tags[i]<<','<<key<<','<<c.calls<<','<<c.lo<<','<<c.hi
                      <<','<<c.below<<','<<c.above<<'\n';
            c={};
        }
    }
}
#endif

bool Jet::load(const std::filesystem::path& file) {
    auto next=std::make_shared<FlightData>();
    flight_detail::TableReader reader;
    if(!reader.open(file)) return false;
    for(int i=0;i<4;++i) if(!reader.read(next->frames[i],i)) return false;
    if(reader.cursor!=reader.buffer.size()||!next->prepareOlderTapes()) return false;
    data=std::move(next);
    return true;
}

Jet::Snapshot Jet::snapshot() const {
    return {pos,rot,blend,zoom,pitchRate,rollRate,yawRate,lookYaw,lookPitch,pilot,optics};
}

double Jet::ceiling() const {
    return data && cfg.aircraft>=0 && cfg.aircraft<4 ?
        data->frames[cfg.aircraft]("ceiling"):1100;
}

double Jet::transitionDuration() const {
    if(!data||cfg.aircraft<0||cfg.aircraft>3)return 0.;
    const auto& f=data->frames[cfg.aircraft];
    if(!f("vtol"))return 0.;
    if(useRotor64()&&cfg.aircraft==flight_detail::transport)
        return f("JetDriveModeChangeTime")*f("JetDriveModeChangeTimeScalar");
    return f("transition");
}

void Jet::reset(Vec3 p, Quat orientation, double speed) {
    using namespace flight_detail;
    Jet fresh;
    fresh.cfg=cfg;
    fresh.data=data;
    *this=std::move(fresh);
    if(cfg.aircraft<0 || cfg.aircraft>3) cfg.aircraft=0;
    pos=p;
    rot=orientation.unit();
    const Vec3 nose=rot.forward();
    heading=std::atan2(nose.y,nose.x);
    anglePitch=std::atan2(nose.z,std::hypot(nose.x,nose.y));
    bank=std::atan2(-rot.right().z,rot.up().z);
    const bool wing=cfg.aircraft==jet;
    mode=wing?JetMode::Cruise:JetMode::Hover;
    blend=wing?0:1;
    vertical=!wing;
    optics.viewBank=bank;
    if(data) {
        const auto& f=data->frames[cfg.aircraft];
        engineActive=useCruise16()&&cfg.cruise16==1;
        if(engineActive) {
            engineRpm=rpm=f("IdleRpmPC");
            thrust=.01*f("RpmAccelerationCurvePC",rpm);
        }
        vel=nose*(speed>=0?speed:(wing?f("cruise")*cfg.flightSpeed*.01:0));
    }
    previous=snapshot();
}

bool Jet::useCruise16() const {
    return cfg.aircraft==flight_detail::jet&&cfg.recorded&&(cfg.cruise16==1||cfg.cruise16==2)
        &&!vertical&&blend==0;
}
bool Jet::useRotor64() const {
    return cfg.aircraft!=flight_detail::jet&&cfg.recorded&&cfg.rotor64;
}

// A rejected edge is consumed, never queued. The captured F-45 transition
// duration remains data-driven. Transport tilt retains its independent timing.
void Jet::transition(bool down) {
    switchBlocked=false;
    if(cool>0.)cool=cool<=dt+1.e-9?0.:cool-dt;
    if(down&&!modeHeld&&data->frames[cfg.aircraft]("vtol")) {
        switchBlocked=cfg.aircraft==flight_detail::jet &&
            (mode==JetMode::Entering || mode==JetMode::Leaving || cool>0.);
        if(!switchBlocked) {
            vertical=!vertical;
            if(vertical)boost=false;
        }
    }
    modeHeld=down;
}

// flight.js:347-385, 701-726. Do not feed a returning head pose into steer().
void Jet::controls(const JetInput& u) {
    using namespace flight_detail;
    const bool plane=cfg.aircraft==jet, tilt=cfg.aircraft==transport;
    auto clearPointer=[this] {
        for(auto& d:drives)d.pending=d.swipe=d.pointer=d.stroke=d.idle=d.trimKey=0.;
    };
    auto center=[this]{headTime=lookYaw=lookPitch=0.;};
    auto setPilot=[&](bool enabled) {
        if(pilot==enabled)return;
        zoomLatch=false;
        if((!enabled&&cfg.zoomTap)||plane) {
            zoom=0.;
            optics.hasTwist=false;
        }
        if(!enabled)center();
        if(cfg.keyMouse)clearPointer();
        pilot=enabled;
    };
    transition(u.mode);
    if(u.view&&!viewHeld)setPilot(!pilot);
    viewHeld=u.view;
    if(u.zoom&&!zoomHeld&&!rear&&!looking&&(cfg.zoomTap||(!pilot&&!plane))) {
        if(!pilot&&!plane)setPilot(true);
        else {center();zoomLatch=!zoomLatch;}
    }
    zoomHeld=u.zoom;
    const bool free=u.look&&pilot&&(plane||tilt);
    if(free!=looking) {
        clearPointer();
        if(free)headTime=0.;
        else if(pilot&&cfg.cameraReturn&&(lookYaw||lookPitch)){
            headX=lookYaw;headY=lookPitch;headTime=.24;
        }else center();
    }
    if(!pilot&&headTime)center();
    looking=free;
    rear=u.look&&!free;
    if(headTime>0) {
        headTime-=dt;
        if(!cfg.cameraReturn||headTime<=1.e-9)center();
        else {
            const double weight=1.-smooth(0,.24,.24-headTime);
            lookYaw=headX*weight;lookPitch=headY*weight;
        }
    }
    if(free) {
        const double gain=.00275*clamp(cfg.sensitivity,.45,2.);
        lookYaw=clip(lookYaw+u.dx*gain,(tilt?66.:125.)*rad);
        lookPitch=clamp(lookPitch-u.dy*gain,(tilt?-27.:-43.)*rad,(tilt?36.:68.)*rad);
    }
}

namespace flight_detail {
// Flight 16 angular force/drag integration. Two 240 Hz substeps preserve
// the original stick slew and reversal timing at a fixed 120 Hz clock.
template<class D>
void cruiseInput(D& d,const Profile& f,int i,double raw,double full,double speed,bool level,double gain) {
    if(!full){d.keys=d.press=d.spool=0;return;}
    if(!raw&&!d.keys&&!d.press&&!d.spool) return;
    const Axis& a=f.axes[i];
    const double unit=full/a.nominal, target=clip(raw/full,1);
    const double power=(*a.accel)(speed), damping=(*a.damping)(speed);
    const double h=gain*.5*dt*(i==Roll?(target?1.15:1.1):i==Yaw&&!target?1.35:1.);
    double stick=clip(d.press/full,1), omega=d.spool/unit, rate=d.keys/unit;
    for(int j=0;j<2;++j) {
        const bool release=!target || target*stick<0 || std::abs(stick)>std::abs(target);
        stick=slew(stick,target,(release?a.fall:a.rise)*h);
        const double load=std::abs(stick), v=std::abs(omega), linear=f("AngularDampPC")*v;
        const double drive=power*stick*(*a.ratio)(v);
        const double drag=((std::max)(0.,(*a.drag)(v))+linear)*a.power/a.steady;
        const double coast=(*a.coast)(v)+linear+(i==Pitch?f("PitchDampingWhenStopPitchInputCurvePC",v):0);
        const double reverse=stick*omega<0?(*a.reverse)(v)*(*a.weight)(load):0;
        const double loss=(drag*load+coast*(1-load))*damping+reverse+(level?26*v:0);
        omega=clip(omega+drive*h-sign(omega)*(std::min)(v,loss*h),a.limit);
        const double response=level?30:i==Pitch?(target*rate<0?4.5:target?5.2:4.6):i==Roll?28:16;
        rate=damp(rate,omega,response,h);
    }
    if(!target && std::abs(omega)+std::abs(rate)<.002) stick=omega=rate=0;
    d.press=stick*full; d.spool=omega*unit; d.keys=rate*unit;
}

// rotor64.js:45-61. Only heavy uses the shared PC damping fallback.
template<class D>
double rotorLag(const D& d,const Profile& f,int kind,int i,double raw,bool extended) {
    const Axis& a=f.axes[i];
    const double omega=std::abs(d.keys)/rad;
    const bool braking=!raw||raw*d.keys<0;
    const double residual=braking&&(kind==scout||extended)?
        ((*a.drag)(omega)-5*std::min(omega,a.limit))/550:0;
    const double base=1+(i==Pitch?.24:i==Yaw?.07:.02)*
        ((*a.accel)(omega)/a.power-1+residual+(braking?f("AngularDampPC"):0));
    if(!extended)return base;
    const double movement=(*(braking?a.movementDamp:a.movement))(omega);
    return base*(1+clamp((movement-(braking?200:100))/12000,-.025,.035));
}

// flight.js:787-834; pitchDrive in jet-motion.js:11-21.
template<class D>
void measuredInput(D& d,const Profile& f,const JetConfig& cfg,int i,double raw,double full,
                   double gain,double blend,bool level,bool stickRoll,bool stickYaw) {
    const int kind=cfg.aircraft;
    if(kind==jet&&i==Pitch) {
        const double rate=(level?30:d.keys*raw<0?6.15:raw?5.45:5.85)*gain;
        const double prior=d.press;
        d.press=damp(prior,raw,22*gain);
        const double mean=(d.press+prior)*.5, v=d.spool-mean, k=std::exp(-rate*dt);
        d.spool=mean+v*k;
        d.keys=mean+(d.keys-mean+v*rate*dt)*k;
        return;
    }
    const bool light=kind==scout, attack=kind==heavy;
    const bool quick=light&&i==Roll&&!stickRoll, reversal=attack&&i==Roll&&!stickRoll;
    const bool fineYaw=(light||attack)&&i==Yaw&&!stickYaw;
    const bool fast=fineYaw&&attack&&cfg.keyMouse;
    const double jetYaw=kind==jet&&!stickYaw?7.7-1.85*smooth(0,1,blend):7.7;
    const double rate=i==Yaw?(fineYaw?(light?4.6:fast?6:5.2):jetYaw):
                      i==Roll?(quick?6.35:reversal?10.8:kind==jet?4+4.8*(1-blend):6.1):
                      light?6.1:attack?4.65:7;
    const double lag=level?30:rate*gain*(kind!=jet&&cfg.rotor64?rotorLag(d,f,kind,i,raw,cfg.data210):1.);
    double shaped=raw;
    if(reversal) {
        const double demand=full?raw/full:0., opposing=full?-d.keys*demand/full:0.;
        d.press=damp(d.press,demand*(1-.9*smooth(.60,.82,opposing)),lag);
        d.stick=damp(d.stick,d.press,lag);
        shaped=full*d.stick*(1+.74*(1-std::abs(d.stick)));
    } else if(quick||fineYaw) {
        d.press=damp(d.press,full?raw/full:0.,(quick?29:fast?22:20)*gain);
        shaped=full*std::pow(d.press,quick||attack?3:5);
    } else d.press=d.stick=0;
    d.spool=damp(d.spool,shaped,lag);
    d.keys=damp(d.keys,d.spool,lag);
}

// rotor64.js:72-97. Tilt uses the linear blend for torque and damping.
template<class D>
void tiltInput(D& d,const Profile& f,int i,double raw,double full,double speed,
               double tilted,double blend,bool level,double response) {
    const Axis& a=f.axes[i];
    const double omega=std::abs(d.keys)/rad;
    d.press=slew(d.press,raw,(std::abs(raw)>std::abs(d.press)?a.rise:a.fall)*dt*full);
    const double demand=full?std::abs(d.press/full):0.;
    const double liftTorque=(*a.suspAccel)(omega)*(*a.suspScale)(std::abs(tilted)/rad);
    const double torque=(*a.accel)(speed)*(*a.ratio)(omega);
    const double free=(*a.coast)(omega)+(i==Pitch?f("PitchDampingWhenStopPitchInputCurvePC",omega):0.);
    const double brake=d.keys*d.press<0?(*a.reverse)(omega)*(*a.weight)(demand):0;
    const double drag=mix(free,(*a.drag)(omega),demand)*(*a.damping)(speed)+brake;
    const double drive=mix(liftTorque,torque,1-blend);
    const double resistance=mix((*a.suspDamp)(omega),drag,1-blend)+f("AngularDampPC")*omega;
    const double ratio=(drive*demand+resistance)/std::max(1.,full/rad);
    const double gain=level?26:response*clamp(.64+.085*ratio,.64,1.75);
    d.keys=damp(d.keys,d.press,gain);
    d.spool=d.keys;
}

// jet-cruise.js:89-109 and rotor64.js:16-31 use different sweep units.
template<class D>
double pointerGain(D& d,const Profile& f,const JetConfig& cfg,int i,bool pilot,double zoom,
                   double delta,double perCount) {
    const Axis& a=f.axes[i];
    const auto& m=pilot?*a.fpp:*a.tpp;
    const double speed=std::abs(delta)/dt;
    if(cfg.aircraft==jet) {
        const double end=speed+(d.swipe-speed)*std::exp(-dt*38);
        const double x=clamp((end+d.swipe)/40000.,.0001,.1);
        d.swipe=end;
        if(!delta)return 1.;
        const double value=pilot||!zoom?m(x):mix(m(x),(*a.shoulder)(x),zoom);
        const double gain=clamp(.25+.75*value/(20*x),.32,1.55);
        if(cfg.cruise16!=1)return gain;
        const double amount=sat((*a.camDelta)(end*.1*perCount/rad));
        return gain*(.96+.10*f("MouseInputCorrectionCurvePC",amount));
    }
    if(!delta||!cfg.mouseResponse)return 1.;
    if(cfg.aircraft!=transport)return 1+.38*(m(sat(speed/1250.))-m(.35));
    const double x=clamp(speed/20000,.0001,.1);
    const double deltaAngle=(*a.camDelta)(speed*.000074/rad);
    const double correction=f("MouseInputCorrectionCurvePC",sat(deltaAngle));
    return clamp(.68+.32*m(x)/(20*x)+.055*correction,.68,1.25);
}

double pointerScale(const JetConfig& c,const Profile& f,bool pilot,bool rear,double zoom) {
    double lens=1.;
    if(c.data210&&c.data212&&!rear&&(pilot||c.aircraft!=jet)&&c.opticalZoom>=2&&c.opticalZoom<=5) {
        // client212.js:38-51. Preserve the user-selected slot. No aircraft mapping.
        const auto lensKey=std::to_string(c.opticalZoom);
        const double mdv=f("mdv"+lensKey);
        const double gain=f("gain"+lensKey+"_"+std::to_string(c.zoomTable>=1&&c.zoomTable<=4?c.zoomTable:1));
        const double projection=std::tan(c.fov*pi/360)*mdv;
        lens=1+zoom*(gain*std::atan(projection/c.opticalZoom)/std::atan(projection/2)-1);
    }
    const double seat=c.aircraft==jet&&c.seat04?f("seatRatio04"):c.firstSens*.01;
    return lens*c.sensitivity*.00074*(pilot?seat:1.)*(1+zoom*(c.zoomSens*.01-1));
}

// Coefficients of flight.js:51-101, in jet, scout, heavy, transport order.
struct Handling { double hover[3],wing[3],top; };
constexpr Handling handling[]={
    {{.86,.89,.9},{.84,.91,1.85},69},
    {{.93,1,.89},{},68},
    {{.94,1,.88},{},61},
    {{.78,.59,.61},{.74,.68,.72},46},
};
struct Limits {double base,limit;};
Limits limits(const JetConfig& c,int i,double hover,double wingBase,double wing,double keyRoll) {
    const int kind=c.aircraft;
    const auto& h=handling[kind];
    double base=(i==Pitch?1.17:i==Roll?2.14:1.42)*(hover*h.hover[i]*(1-wing)+wingBase*h.wing[i]*wing);
    double cap=i==Pitch?1.72:i==Roll?3.22:2.;
    if(c.recorded) {
        if(i==Pitch) {
            if(kind==scout)base=112*rad;
            if(kind==heavy)base=65.5*rad;
            if(kind==jet)base=(32+13.5*wing)*rad;
            cap=std::max(cap,base*1.2);
        }
        if(i==Yaw&&kind==scout)base=90*rad;
        if(i==Yaw&&kind==jet)base=base*(1-wing)+21.7*rad*wing;
        if(i==Roll&&kind==heavy)base=121*rad;
        if(i==Roll&&kind==jet)base=(50*(1-wing)+153*wing)*rad;
    }
    const bool lightRoll=kind==scout&&i==Roll;
    if(lightRoll&&keyRoll>1.8)cap=253*rad;
    return {base,std::min(cap,base*(lightRoll?std::max(1.55,keyRoll*1.16):1.55))};
}
} // namespace flight_detail

void Jet::attitude(const JetInput& u,const FlightSurface& world) {
    using namespace flight_detail;
    const int kind=cfg.aircraft;
    const auto& f=data->profile(kind,cfg.legacyEnergy);
    const bool plane=kind==jet, tilt=kind==transport, light=kind==scout;
    const bool brake=u.brake&&vertical;
    const bool precise=cfg.bodyAim, mixed=cfg.mixedAxis, yawAxis=!cfg.mouseRoll&&!mixed;
    const bool measured=cfg.recorded&&!tilt, cruise=useCruise16(), profile=useRotor64();
    const double wing=1.-blend, pace=cfg.flightSpeed*.01;
    const double wingWeight=wingControl();
    const double forwardSpeed=dot(vel,rot.forward())/pace, kmh=std::max(0.,3.6*forwardSpeed);
    const double responseBase=16.8-cfg.inertia*.109, gain=responseBase/11.132;
    const double response=responseBase*f("handling")*(tilt?.72:1.);
    const double direct=cfg.mouseResponse*.01;
    const double mouseRate=response*(1+direct*(light?1.5:.88))*(precise?1.36:1.);
    const double immediate=direct*(.24+.2*f("handling")+(precise?.2:0.));
    const double dx=looking?0:u.dx, dy=looking?0:u.dy;
    const double scale=pointerScale(cfg,f,pilot,rear,zoom);
    const double keyRoll=light&&(cfg.scoutKeyRoll==145||cfg.scoutKeyRoll==183)?cfg.scoutKeyRoll*.01:1.;
    // The hardware bridge tags full-deflection sticks too. Older numeric
    // replays encode a stick as a fractional deflection without an axis tag.
    const auto stick=[](double x,bool tagged){return x!=0&&(tagged||std::abs(x)!=1);};
    const bool analogRoll=stick(u.roll,u.analogRoll), analogYaw=stick(u.yaw,u.analogYaw);
    const bool analogPitch=stick(u.pitch,u.analogPitch);
    const double b=u.roll*(analogRoll?1.:keyRoll);
    auto drive=[&](int i,double input,bool pending,double travel,double axisGain,double cockpit,bool analog) {
        const bool roll=i==Roll, pitch=i==Pitch;
        const double hover=f(pitch?"pitch":roll?"roll":"yaw");
        const double airborne=plane||tilt?f(pitch?"wingPitch":roll?"wingRoll":"wingYaw"):0.;
        // A keyboard-only preset must not raise a stick's full-deflection
        // ceiling when a high roll-axis multiplier is selected.
        const auto [base,limit]=limits(cfg,i,hover,airborne,wing,analog?1.:keyRoll);
        const double sensitivity=axisGain*(pilot?cockpit*.01:1.);
        const double perCount=scale*sensitivity*(hover*blend+airborne*wing);
        const auto keySpeed=[&](double amount){return clip(base*sensitivity*amount,limit);};
        const double raw=keySpeed(input), full=keySpeed(1.);
        const bool continuous=precise&&i==Yaw&&yawAxis;
        const double rate=pitch?std::min(limit,cfg.mousePitchRate*rad):std::min(limit*.56,continuous?.54:.92);
        Drive& d=drives[i];
        if(d.trimKey&&input!=d.trimKey)d.pointer=d.trimKey=0;
        double mouse=0;
        if(pending) {
            const double curve=profile||wingWeight>0.?mix(1.,pointerGain(d,f,cfg,i,pilot,zoom,pitch?dy:dx,perCount),profile?1.:wingWeight):1.;
            if(travel) {
                d.idle=0;
                const double delta=travel*perCount*curve;
                if(cfg.keyMouse&&d.pointer*delta<0)d.pointer=0;
                if(pitch||continuous) {
                    if(d.pending*delta<0)d.pending=0;
                    d.pending=clip(d.pending+delta,rate*(dt+(precise?.036:.115)));
                } else {
                    const double next=clip(d.stroke+delta,10*rad);
                    d.pending+=next-d.stroke;
                    d.stroke=next;
                }
            } else if((d.idle+=dt)>.18&&std::abs(d.pending)<1.e-8)d.stroke=0;
            mouse=clip(d.pending/dt,rate);
            d.pending-=mouse*dt;
        }
        const bool hardBalance=u.balance&&cfg.legacyConversion;
        const bool level=!input&&(brake||hardBalance);
        if(wingWeight==1.)cruiseInput(d,f,i,raw,full,kmh,!input&&hardBalance,gain);
        else if(wingWeight>0.){
            // Integrate both laws from one stick/spool state. A held key,
            // including a remapped mouse button, survives either handoff.
            auto wingDrive=d;
            cruiseInput(wingDrive,f,i,raw,full,kmh,!input&&hardBalance,gain);
            measuredInput(d,f,cfg,i,raw,full,gain,blend,level,analogRoll,analogYaw);
            d.press=mix(d.press,wingDrive.press,wingWeight);
            d.spool=mix(d.spool,wingDrive.spool,wingWeight);
            d.keys=mix(d.keys,wingDrive.keys,wingWeight);
        }
        else if(profile&&tilt)tiltInput(d,f,i,raw,full,kmh,pitch?anglePitch:roll?bank:0.,blend,level,response);
        else if(measured) {
            const double authority=roll&&light&&!analogRoll?keySpeed(keyRoll):full;
            measuredInput(d,f,cfg,i,raw,authority,gain,blend,level,analogRoll,analogYaw);
        } else {
            d.spool=d.keys=damp(d.keys,raw,response);
            d.press=d.stick=0.;
        }
        const double before=d.pointer;
        d.pointer=damp(before,mouse,mouseRate);
        if(cfg.keyMouse) {
            const double mean=mouse+(before-d.pointer)/(mouseRate*dt);
            double trim=mean*(1-immediate)+mouse*immediate;
            if(!analog&&input*trim<0) {
                if(pending)d.pending=0;
                d.trimKey=input;
                trim=sign(trim)*std::min(std::abs(trim)*.25,std::max(0.,sign(input)*d.keys)*.35);
            } else d.trimKey=0;
            return clip(d.keys+trim,limit);
        }
        const double correction=d.pointer*(1-immediate)+mouse*immediate;
        const bool opposed=precise&&pitch&&input*correction<0;
        return clip(d.keys+correction*(opposed?.25:1.),limit);
    };
    turn=drive(Yaw,u.yaw,yawAxis||mixed,dx*(mixed?.82:1.),cfg.yawGain,cfg.yawCockpitSens,analogYaw);
    const double pitchTravel=dy*(cfg.invertY?-1.:1.)*(cfg.aspect04?f("verticalRatio04"):1.);
    rawPitch=drive(Pitch,u.pitch,true,pitchTravel,cfg.pitchGain,cfg.pitchCockpitSens,analogPitch);
    rawRoll=drive(Roll,b,!yawAxis,dx*(mixed?.48:1.),cfg.rollGain,cfg.rollCockpitSens,analogRoll);

    // flight.js:866-916. World and local yaw are distinct even at the poles.
    const double supportHover=wing?smooth(f("min")*.86,f("cruise")*.77,forwardSpeed):1.;
    const double tableSupport=wingWeight>0.?sat(f("LiftAccelerationCurvePC",kmh)/980):supportHover;
    const double supported=wingWeight==1.?tableSupport:mix(supportHover,tableSupport,wingWeight);
    const double authority=1-wing*(1-supported)*.53;
    lowSpeed=wing>.85&&supported<.5;
    const double arcGain=cruise||!plane?1.:1+(1.-wingWeight)*wing*(-.16+.16*smooth(36,81,forwardSpeed)+.095*smooth(83,121,forwardSpeed));
    yawRate=turn*authority*arcGain+wing*supported*std::sin(bank)*(plane?(measured?.09:.52):.25);
    pitchRate=rawPitch*authority;
    rollRate=rawRoll*(.35+.65*authority);
    const bool byBody=measured&&(light||kind==heavy), byMouse=precise&&pilot&&yawAxis;
    const double keyYaw=drives[Yaw].keys;
    const double local=(byBody?keyYaw:0)+(byMouse||(byBody&&precise)?turn-keyYaw:0);
    const double wingYaw=plane&&measured?(turn-local)*wing:0;
    const double hoverYaw=plane?keyYaw*blend:0;
    const double localYaw=(local+wingYaw+hoverYaw)*authority*arcGain;
    auto attitudeQ=Quat::axis({0,0,1},(yawRate-localYaw)*dt)*Quat::euler(heading,anglePitch,bank);
    if(localYaw)attitudeQ*=Quat::axis({0,0,1},localYaw*dt);
    attitudeQ*=Quat::euler(0,pitchRate*dt,rollRate*dt);
    const double lastBank=bank;
    const Vec3 nose=attitudeQ.forward(), side=attitudeQ.right();
    const double flat=std::hypot(nose.x,nose.y);
    if(flat>1.e-10)heading+=wrap(std::atan2(nose.y,nose.x)-heading);
    anglePitch=std::atan2(nose.z,flat);
    bank=flat>1.e-10?std::atan2(-side.z,cross(nose,side).z):
        sign(nose.z)*wrap(heading-std::atan2(-side.x,side.y));
    const double change=wrap(bank-lastBank);
    const bool balance=u.balance&&!brake&&cfg.legacyConversion;
    const double assist=cfg.autoLevel&&!u.pitch&&!dy&&!drives[Pitch].pending?cfg.level*.01:0.;
    const auto balanceScale=[&](bool pitch,double a) {
        if(!profile||tilt)return 1.;
        const double deg=std::abs(a)/rad;
        if(deg>f(pitch?"PitchBalanceThresholdPC":"RollBalanceThresholdPC"))return 1.;
        return 1+f(pitch?"PitchBalanceAccelerationPC":"RollBalanceAccelerationPC",deg)/720.;
    };
    if(brake||(!u.pitch&&!dy))
        anglePitch=damp(anglePitch,0,(brake||balance?5.:assist*.82*(1-zoom))*balanceScale(true,anglePitch));
    if(brake||(!b&&(yawAxis||!dx)))
        bank=damp(bank,0,(brake||balance?5.7:assist*2.48)*balanceScale(false,bank));
    // Manual trim never erases spool, adds a brake, or overrides a live
    // axis. The optional hands-off assist retains its independent setting.
    if(u.balance&&!cfg.legacyConversion&&!brake){
        const auto trim=[&](double value,bool pitchAxis){
            const double rate=(pitchAxis?.60:1.)*rad;
            const double amount=std::min(rate*dt,std::abs(value)*.08*dt*balanceScale(pitchAxis,value));
            return value-std::copysign(amount,value);
        };
        if(!u.pitch&&!dy&&!drives[Pitch].pending)anglePitch=trim(anglePitch,true);
        if(!b&&(yawAxis||!dx))bank=trim(bank,false);
    }
    if(wing<.55)returning=false;
    if(wing>.65&&!returning&&world.extentX>0&&world.extentY>0) {
        const auto near=[](double p,double v,double edge){return p*v>0&&std::abs(p)+std::abs(v)*1.65>edge;};
        if(near(pos.y,vel.y,world.extentY-18)||near(pos.x,vel.x,world.extentX-20)) {
            returnHeading=heading+wrap(std::atan2(-pos.y,-pos.x)-heading);
            returning=true;
        }
    }
    if(returning) {
        const double error=wrap(returnHeading-heading),control=clip(error*1.6,1.);
        heading+=control*dt*1.75;
        bank+=clip(wrap(control*.83-bank),dt*2.5);
        anglePitch=slew(anglePitch,pos.z<126?.22:0.,dt*1.5);
        if(std::abs(error)<.045&&std::abs(bank)<.13)returning=false;
    }
    rot=Quat::euler(heading,anglePitch,bank);
    opticsStep(change,flat,!b&&!u.yaw&&!u.pitch&&!dx&&!dy,brake||balance||assist);
}

namespace flight_detail {

double supportRatio(const Profile& f,double kmh,Vec3 nose,Vec3 up) {
    return sat(f("LiftAccelerationCurvePC",kmh)/980.)*
           f("LiftAccRatioWithVelocityCurvePC",kmh)*
           f("LiftAccRatioWithUpVectorCurvePC",degreesFromCos(up.z))*
           f("LiftAccRatioWithForwardVectorCurvePC",degreesFromCos(nose.z));
}

struct Force {
    Vec3 velocity;
    double thrust=0, support=0, accel=0;
};


// jet-energy.js:29-75. The recorded engine is also integrated during nozzle
// travel, weighted only after the two independent forces have been evaluated. Normalise speed and slip by the player's flight-speed scale.
Force wingStep(const Jet& j,const Profile& f,double& rpm,double turn,double inertia,double pace) {
    const auto rpmForce=[&](double x){ return .01*f("RpmAccelerationCurvePC",x); };
    const auto drag=[&](double speed){
        return f("LinearDampPC")*speed+.01*f("NormalLinearVelocityDampingCurveXPC",3.6*speed);
    };
    const Vec3 nose=j.rot.forward(), up=j.rot.up(), right=cross(up,nose);
    const double idle=f("IdleRpmPC"), low=f("MinRpmPC"), high=f("MaxRpmPC");
    const double control=j.returning?0:j.boost?1:j.throttle;
    // On the wheels a held S may cut thrust to the zero-RPM knot.
    // Mapping S to wheel braking is a practice control, not a data field.
    const bool rolling=!j.cfg.legacyEnergy&&j.onWheels&&!j.vertical;
    const double target=idle+control*(control<0?idle-(rolling?0.:low):high-idle);
    const double peak=f("top")+f("extra"), trim=rpmForce(idle)-drag(f("cruise"));
    const bool old=j.cfg.legacyEnergy;
    const bool taxi=rolling&&f("bEnableOnGroundExtraDamping")!=0.;
    // Through tape 12 the low stop was made to balance at Practice.min
    // (27 m/s). Keep that extra brake exclusively for those recordings.
    const double brake=old?rpmForce(low)-trim-drag(f("min")):0.;
    const double reserve=j.boost?drag(peak)-rpmForce(high)+trim+.01*f("SpeedupEngineExtraForce"):0.;
    const double zRatio=f("EngineAccRatioWithZAngleCurvePC",degreesFromCos(nose.z));
    const double dive=sat((-nose.z-.01)/.098);
    const double limit=f("top")+4.2*dive*dive*(3-2*dive);
    const double load=std::min(1.,std::hypot(j.pitchRate*.82,turn*.55));
    const double loss=load*6.4*(j.boost?.6:1.);
    const int count=std::max(1,static_cast<int>(std::ceil(dt*60*f("HighForwardSpeedSubStepCount")-1e-8)));
    const double h=dt/count, step=f("UpRpmChangeSpeedPC")*120*h;
    Force result{j.vel};
    Vec3& v=result.velocity;
    for(int k=0;k<count;++k) {
        rpm=slew(rpm,target,step);
        const double speed=v.length()/pace, axial=dot(v,nose)/pace, kmh=std::max(0.,axial*3.6);
        const double support=supportRatio(f,kmh,nose,up);
        const double thrust=rpmForce(rpm)*f("EngineAccRatioWithVelocityCurvePC",kmh)*zRatio;
        const double slow=std::max(0.,(idle-rpm)/(idle-low));
        // Fade out the practice cruise trim below idle. At MinRpmPC the
        // exported engine and X damping now balance on their own. Never
        // apply the airborne trim or an afterburner reserve to a wheel roll.
        const double braking=brake*slow; // Retain tape 12 rounding before subtraction.
        const double net=taxi?
            thrust-drag(speed)-.01*f("OnGroundExtraDampingCurve",speed*3.6)-loss:
            thrust-(old?trim:trim*(1.-slow))+reserve-braking-drag(speed)-loss;
        const double accel=net*inertia-9.8*nose.z;
        const double cap=j.boost?peak:std::min(peak,std::max(limit,speed-15*h));
        const double next=clamp(speed+accel*h,0,cap);
        const double stability=1.45+2.35*sat(f("LiftAccelerationCurvePC",kmh)/980.)+f("LinearDampPC");
        auto oppose=[&](double value,bool z) {
            const double resistance=.01*std::abs(z?f("NormalLinearVelocityDampingCurveZPC",value*3.6):
                                                  f("NormalLinearVelocityDampingCurveYPC",std::abs(value)*3.6));
            return sign(value)*std::max(0.,std::abs(value)*std::exp(-stability*h*inertia)-resistance*h*inertia);
        };
        const double g=(1-support*std::max(0.,up.z))*9.8*h;
        const double side=oppose(dot(v,right)/pace,false)-g*right.z;
        const double normal=oppose(dot(v,up)/pace,true)-g*up.z;
        const double x=axial<0?mix(axial,next,1-std::exp(-stability*h*inertia)):
                           std::sqrt(std::max(0.,next*next-side*side-normal*normal));
        v=nose*x+right*side+up*normal;
        const double len=v.length();
        if(len>0)v=(v/len)*std::min(len,next);
        v*=pace;
        result.thrust=thrust;
        result.support=support;
        result.accel=accel;
    }
    return result;
}

// rotor64.js:161-196 uses only the wing fraction of the tick, after hover.
Force tiltWingStep(const Jet& j,const Profile& f,double rpm,double inertia,
                   double pace,double seconds,double rawPitch) {
    const Vec3 nose=j.rot.forward(), up=j.rot.up(), right=cross(up,nose);
    const double speed=j.vel.length()/pace, kmh=std::max(0.,dot(j.vel,nose)/pace*3.6);
    const double tilt=f("EngineAccRatioWithZAngleCurvePC",degreesFromCos(nose.z));
    const double force=f("RpmAccelerationCurvePC",rpm)*tilt*f("EngineAccRatioWithVelocityCurvePC",kmh);
    const double drag=f("NormalLinearVelocityDampingCurveXPC",speed*3.6);
    const double lift=f("LiftAccelerationCurvePC",kmh)/980*f("LiftAccRatioWithVelocityCurvePC",kmh)*
        f("LiftAccRatioWithUpVectorCurvePC",degreesFromCos(up.z))*
        f("LiftAccRatioWithForwardVectorCurvePC",degreesFromCos(nose.z));
    const double trim=f("cruise")*3.6;
    const double neutral=f("RpmAccelerationCurvePC",f("IdleRpmPC"))-f("NormalLinearVelocityDampingCurveXPC",trim);
    const double drive=clamp((force-drag-neutral)*.01,-20,35);
    const double power=j.returning?0:j.throttle;
    const double desired=f("cruise")+power*(power>0?f("top")-f("cruise"):f("cruise")-f("min"));
    const double change=(desired-speed)*.83+drive*.37-8*nose.z-std::abs(rawPitch)*4;
    const auto slip=[&](Vec3 axis,bool z) {
        const double v=dot(j.vel,axis);
        const double resistance=.01*std::abs(z?f("NormalLinearVelocityDampingCurveZPC",v*3.6/pace):
                                              f("NormalLinearVelocityDampingCurveYPC",std::abs(v)*3.6/pace));
        return sign(v)*std::min(std::abs(v),resistance*seconds*pace);
    };
    Vec3 v=j.vel-right*slip(right,false)-up*slip(up,true);
    const double bend=1-std::exp(-(1.9+2.6*lift)*inertia*seconds);
    v=v*(1-bend)+nose*(v.length()*bend+change*inertia*seconds*pace);
    const double support=sat(lift/(f("LiftAccelerationCurvePC",trim)/980));
    const double sink=(1-support*std::max(0.,up.z))*9.8*seconds;
    v.z-=sink;
    v+=nose*(nose.z*sink);
    if(v.length()>f("top")*pace)v=v.unit()*(f("top")*pace);
    return {v,force*.01,support};
}

// rotor64.js:127-157. All vertical acceleration is from this routine when
// motion64 is active. Only horizontal responses have a separate blend weight.
Vec3 rotorForces(const Jet& j,const Profile& f,double command,double cushion,double liftRpm,double load,double thrust,
                 double accelZ,double descent,double travel,double drift,double pitch,
                 Vec3 forward,Vec3 right,Vec3 up,double pace) {
    const bool tilt=j.cfg.aircraft==transport;
    const double sx=dot(up,forward), sy=dot(up,right);
    const double vz=j.vel.z, active=std::max(0.,j.throttle), down=std::max(0.,-j.throttle);
    const double positive=f(tilt?"SuspLinearVelocityWithInputCurvePCW":"LinearVelocityWithInputCurvePCW",vz*100)
        *f(tilt?"SuspLinearVelocityRatioWithInputCurvePCW":"LinearVelocityRatioWithInputCurvePCW",std::max(0.,up.z))*.01;
    const double negative=f(tilt?"SuspLinearVelocityWithInputCurvePCS":"LinearVelocityWithInputCurvePCS",vz*100)*.01;
    const double upGain=tilt?f("SuspUpAccelerationRatioCurvePC",degreesFromCos(up.z)):f("UpAccelerationRatioCurvePC",up.z);
    const double lift=tilt?f("SuspLiftAccelerationCurvePC",liftRpm)/f("SuspLiftAccelerationCurvePC",f("SuspMaxLiftRpmPC")):
        j.cfg.data210?sat((f("LiftAccelerationCurvePC",liftRpm)-980)/(f("LiftAccelerationCurvePC",f("MaxLiftRpmPC"))-980)):
        std::max(0.,load);
    const double climbMix=active*sat(upGain)*sat(1-std::max(0.,pitch/rad-15)/3);
    if(accelZ>0)accelZ=mix(accelZ,positive*j.cfg.liftPower*.01*(.6+.4*lift),.34*climbMix);
    else if(down>0&&up.z>0)accelZ=mix(accelZ,negative*descent,.38*down*up.z);
    // AH PC collective. RPM and velocity feedback are separate. In particular
    // PCW passing through zero at +1500 cm/s only exhausts the input correction,
    // not the engine's remaining lift. PC S can arrest a climb before the
    // rotor has fully spun down. See Reports/武直升降-0213.md for assumptions.
    if(j.cfg.aircraft==heavy&&j.cfg.recorded&&j.cfg.data210&&!j.cfg.legacyCollective){
        const auto& curve=f.curve("LiftAccelerationCurvePC");
        const double net=(curve(liftRpm)-curve.points[1].y)*.01;
        const double plus=std::max(0.,command),minus=std::max(0.,-command);
        const double upScale=j.cfg.liftPower*.01,downScale=j.cfg.descentPower*.01;
        // The practice airframe and the rotor drive share the same blend
        // used on the horizontal axes. Never attenuate the input curves by it.
        const double drive=net>0.?mix(f("lift")*lift,net,.48):net;
        const double spool=drive*(net>0.?upScale:downScale)*upGain;
        const double push=positive*plus*upScale+negative*minus*downScale;
        // Retain the training profile's collective-off sink, ground cushion,
        // climb band and high-bank/steep-dive behaviour on the same axes.
        const double coast=1.-std::max(std::abs(command),std::abs(load));
        const double response=spool+push-coast*f("sink")*j.cfg.sink*.01
                             +cushion+(j.boost?6.5*up.z:0.);
        const double band=1.-smooth(15.*rad,18.*rad,pitch);
        const double authority=sat(f("LinearVelocityRatioWithInputCurvePCW",up.z))*band*(1.-coast);
        accelZ=mix(accelZ,response,authority);
    }
    // The historical no-sink floor was applied to every nose-down attitude,
    // even where the AH64/MH6 PCW input curve supplies no vertical help.
    // Preserve the requested +/-15 degree lift band. Fade that floor using
    // the actual input curve, never a hand-entered climb/sink target.
    if(!tilt&&j.cfg.steepLift&&j.cfg.data210&&pitch< -15*rad&&active>0.) {
        const auto& ratio=f.curve("LinearVelocityRatioWithInputCurvePCW");
        const double reference=ratio(std::cos(15*rad));
        const double help=reference>0.?sat(ratio(std::cos(pitch))/reference):1.;
        const auto& liftCurve=f.curve("LiftAccelerationCurvePC");
        const double levelForce=liftCurve.points[1].y;
        const double force=liftCurve(liftRpm)*upGain;
        const double support=(force*j.cfg.liftPower*.01-levelForce)*.01;
        accelZ=mix(accelZ,std::min(accelZ,support),(1.-help)*active);
    }
    const double fr=tilt?f("SuspForwardAccelerationRatioCurvePC",degreesFromCos(sx)):f("ForwardAccelerationRatioCurvePC",sx);
    const double sr=tilt?f("SuspRightAccelerationRatioCurvePC",degreesFromCos(sy)):
                       j.cfg.data210?f("RightAccelerationRatioCurvePC",sy):sy;
    const double debuff=f(tilt?"SuspLinearVelocityAccelerationDebuffCurvePC":"LinearVelocityAccelerationDebuffCurvePC",
                          std::hypot(travel,drift)*100/pace);
    const auto resist=[&](const char* key,double v) {
        return sign(v)*f(key,std::abs(v)*100)*.01+f("LinearDampPC")*v;
    };
    const double force=thrust*(.52+.48*debuff)*(.88+.12*lift);
    const double ax=fr*force*(tilt?.72:.60)-resist(tilt?"SuspNormalLinearVelocityDampingCurveXPC":
        "NormalLinearVelocityDampingCurveXPC",travel/pace)*100/j.cfg.drift;
    const double ay=sr*force*(tilt?.42:.78)-resist(tilt?"SuspNormalLinearVelocityDampingCurveYPC":
        "NormalLinearVelocityDampingCurveYPC",drift/pace)*100/j.cfg.drift;
    const double zDrag=mix((.51+.011*std::abs(vz))*vz,
        resist(tilt?"SuspNormalLinearVelocityDampingCurveZPC":"NormalLinearVelocityDampingCurveZPC",vz),.45);
    return forward*(ax*pace)+right*(ay*pace)+Vec3{0,0,accelZ-zDrag};
}

// flight.js:1013-1097. The jet hover has no rotor64 profile. In the old
// coordinate system the 1.14 factor is east and the 1.24 factor is north.
Force verticalStep(const Jet& j,const Profile& f,const JetInput& u,double inertia,double rotor,
                   double liftRpm,double rpmLoad,double heading,double pitch,double bank,double agl,
                   double rawPitch,double rawRoll,double pace,bool profile) {
    const auto& o=j.cfg;
    const bool plane=o.aircraft==jet, light=o.recorded&&o.aircraft==scout, attack=o.recorded&&o.aircraft==heavy;
    const Vec3 up=j.rot.up(), forward{std::cos(heading),std::sin(heading),0};
    const Vec3 right{-forward.y,forward.x,0};
    const double drift=dot(j.vel,right), travel=dot(j.vel,forward);
    const double speed=std::hypot(j.vel.x,j.vel.y);
    const double gravity=26, trim=gravity-f("sink")*o.sink*.01;
    const double maxLift=f("lift")*o.liftPower*.01;
    const double power=j.throttle>0?gravity+maxLift:1.4;
    const double pickup=u.throttle>0?u.throttle*clamp((gravity-trim)/(maxLift+gravity-trim),0,.82):0.;
    const double active=std::max(0.,j.throttle), load=j.throttle<0?j.throttle:std::max(pickup,j.throttle);
    const bool liftBoost=j.boost&&!(plane&&o.recorded&&o.cruise16==1&&!o.legacyConversion);
    const double thrust=trim+(power-trim)*std::abs(load)+(liftBoost?6.5:0);
    const double coast=plane?smooth(2,7,speed/pace):0.;
    const double drag=(light?.061+.023*active+(.00021+.00054*active)*speed/pace+.17*smooth(45,67,speed/pace):
        attack?.297-.024*active+(.00467-.00007*active)*speed/pace:
        f("drag")-.133*coast+(.0054-.0006*coast)*speed/pace)*100/o.drift;
    const double support=up.z*(.62+.38*std::abs(up.z)), noseUp=std::sin(pitch);
    const double pull=clamp(noseUp*15,0,7)*sat(rawPitch*1.4)*std::max(0.,up.z);
    const double exchange=clip(std::max(0.,travel)*noseUp*.31,10)+pull;
    const double cushion=agl<0?0:(1-smooth(3,14,agl))*std::max(0.,-j.vel.z)*.91*
                          std::max(0.,up.z)*(1+std::min(0.,j.throttle));
    const double downScale=o.descentPower*.01*(plane?.75:1.);
    const double descent=1+std::max(0.,-j.throttle)*(downScale-1);
    double az=(thrust*support-gravity)*descent+exchange+cushion-.46*coast*(1-std::abs(load));
    if(u.throttle>0&&j.throttle>0) {
        const bool raised=noseUp>0&&up.z>0;
        const double fade=raised?(plane?1.:smooth(15*rad,15*rad+3*rad,pitch)):0;
        const double free=az;
        if(noseUp<0||(raised&&fade<1)) {
            const double upright=std::cos(bank);
            const double needed=j.throttle*o.liftPower*.01*f("lift")*(.34+.66*std::cos(pitch));
            az+=std::max(0.,needed-az)*smooth(.12,.83,upright)*smooth(.01,.19,std::abs(noseUp));
            if(up.z>0&&upright>.55)az=std::max(az,j.throttle*.35*maxLift);
        }
        if(fade>0) {
            const double sink=std::min(free,-j.throttle*(1.4+12*noseUp)*downScale);
            az=fade==1?sink:mix(az,sink,fade);
        }
    }
    if(light||attack) {
        const double rolling=smooth(.55,1.9,std::abs(rawRoll)+std::abs(rawPitch));
        if(u.throttle>=0&&j.throttle>-.05)
            az+=std::max(0.,-gravity*.52*o.sink*.01+active*maxLift*.21-az)*rolling*(1-.49*active);
    }
    if(u.brake&&j.vertical)return {j.vel*std::exp(-4.75*rotor*dt),thrust,support};
    const double r=rotor*inertia*dt;
    Vec3 a{};
    if(light||attack) {
        const double forceX=thrust*pace*dot(up,forward)*(light?.825+.235*active:.858+.172*active);
        const double forceY=thrust*pace*dot(up,right)*(light?.35+.43*active:.778+.132*active);
        const double sideDrag=(light?.4:.04+.05*active)*drift*100/o.drift;
        a=forward*forceX+right*(forceY-sideDrag)-j.vel*drag;
    } else {
        const double lateral=o.aircraft==transport?.72:1.;
        a=Vec3{thrust*up.x*1.24,thrust*up.y*1.14,0}*(pace*lateral)-j.vel*drag-right*(.23*drift);
    }
    a.z=az-(.51+.011*std::abs(j.vel.z))*j.vel.z;
    Vec3 out=j.vel+a*r;
    if(profile) {
        const Vec3 table=rotorForces(j,f,u.throttle,cushion,liftRpm,rpmLoad,thrust,az,descent,travel,drift,pitch,forward,right,up,pace);
        const auto v=j.vel+table*r;
        out=mix(out,v,o.aircraft==transport?.68:.48*active);
        out.z=v.z;
    }
    return {out,thrust,support};
}

// flight.js:1107-1143. Also runs for the wing portion of a transition.
Force glideStep(const Jet& j,const Profile& f,double wing,double inertia,double pace,
                double rawPitch,double turn,bool calibrated) {
    const Vec3 nose=j.rot.forward(), up=j.rot.up();
    const bool plane=j.cfg.aircraft==jet;
    const double cruise=f("cruise"), drive=plane&&j.boost?1.:j.throttle;
    const double desired=j.returning?cruise:cruise+drive*(drive>0?f("top")-cruise:cruise-f("min"))+(j.boost?f("extra"):0.);
    const double magnitude=j.vel.length(), axial=dot(j.vel,nose)/pace;
    const double supported=calibrated?sat(f("LiftAccelerationCurvePC",axial*3.6)/980.):smooth(f("min")*.87,cruise*.77,axial);
    const double load=std::min(1.,std::hypot(rawPitch*.82,turn*.55));
    const double dive=plane?4.2*smooth(.01,.108,-nose.z):0.;
    const double cost=plane&&nose.z<0?-dive:(calibrated?8:12)*nose.z;
    const double drag=load*(calibrated?15:plane?19:10)*(j.boost?.6:1.);
    const double steady=std::max(f("min")*.87,desired-cost-drag)*pace;
    const double glide=damp(magnitude,steady,(j.boost?1.58:1.08)*inertia,dt*wing);
    Vec3 v=nose*glide;
    if(magnitude>.05) {
        const double response=(1.8+2.9*supported)*inertia;
        v=mix(j.vel/magnitude,nose,1-std::exp(-response*wing*dt)).unit()*glide;
    }
    if(calibrated) {
        const double sink=(1-supported*std::max(0.,up.z))*9.8*dt;
        v.z-=sink;v+=nose*(nose.z*sink);
    } else v.z-=wing*(1-supported*std::max(0.,up.z))*32*dt;
    const double peak=(f("top")+f("extra"))*pace;
    const double cap=j.boost?peak:std::min(peak,std::max((f("top")+dive)*pace,magnitude-15*dt*pace));
    const double len=v.length();
    if(len>0)v=(v/len)*std::min(len,cap);
    return {v,0,supported};
}

} // namespace flight_detail

void Jet::propulsion(const JetInput& u,double agl) {
    using namespace flight_detail;
    const int kind=cfg.aircraft;
    const auto& f=data->profile(kind,cfg.legacyEnergy);
    const bool plane=kind==jet, profile=useRotor64(), tilt=profile&&kind==transport;
    const bool cruising=mode==JetMode::Cruise;
    if(f("vtol")) {
        const double duration=transitionDuration();
        blend=sat(blend+(vertical?1.:-1.)*dt/duration);
        if((tilt||plane)&&blend<1.e-9)blend=0;
        if((tilt||plane)&&blend>1.-1.e-9)blend=1;
        if(plane && ((mode==JetMode::Entering&&blend==1) || (mode==JetMode::Leaving&&blend==0)))
            cool=clamp(cfg.cooldown,.1,6.);
    }
    mode=vertical?(blend==1?JetMode::Hover:JetMode::Entering):(blend==0?JetMode::Cruise:JetMode::Leaving);
    const double rotor=smooth(0,1,blend), wing=1.-rotor, pace=cfg.flightSpeed*.01;
    const double inertia=(1.4-cfg.inertia*.0077)*f("mass");
    if(plane) {
        boost=(u.boost||u.brake)&&!vertical&&!hot&&u.throttle>=0&&!returning&&!onWheels;
        if(boost) {
            heat+=dt/5.;
            if(heat>=1-1.e-9){heat=1;hot=true;boost=false;}
        } else {
            heat-=dt/4.;
            if(heat<=1.e-9){heat=0;hot=false;}
        }
    } else boost=(tilt?bool(f("bAllowJetSpeedUp")):kind!=transport)&&u.boost;
    throttle=damp(throttle,u.brake&&vertical?0:u.throttle,(9-.056*cfg.inertia)*f("handling"));
    const double prior=vel.length();
    double rpmLoad=0.;
    // advanceRotor64 (rotor64.js:99-123) maintains both RPMs during tilt.
    if(profile) {
        const double lo=f(tilt?"SuspMinLiftRpmPC":"MinLiftRpmPC");
        const double hi=f(tilt?"SuspMaxLiftRpmPC":"MaxLiftRpmPC");
        const double trim=tilt||cfg.data210?
            f.curve(tilt?"SuspLiftAccelerationCurvePC":"LiftAccelerationCurvePC").points[1].x:(lo+hi)*.5;
        if(!rotorActive) {
            liftRpm=trim;
            engineRpm=tilt?f("IdleRpmPC"):0.;
            rotorPhase=double(ticks)*dt*31;
        }
        const double target=trim+throttle*(throttle<0?trim-lo:hi-trim);
        const bool up=target>liftRpm;
        const double rate=tilt?f(up?"SuspUpLiftChangeSpeedPC":"SuspDownLiftChangeSpeedPC"):
                               120*f(up?"LiftChangeSpeed":"DownLiftChangeSpeedPC");
        liftRpm=slew(liftRpm,target,rate*dt);
        rpm=liftRpm;
        if(tilt) {
            const double control=returning?0.:throttle, idle=f("IdleRpmPC");
            const double drive=idle+control*(control<0?idle-f("MinRpmPC"):f("MaxRpmPC")-idle);
            engineRpm=slew(engineRpm,drive,120*f("UpRpmChangeSpeedPC")*dt);
            rpm=mix(engineRpm,liftRpm,blend);
            rotorPhase=std::fmod(rotorPhase+f("PropellerRotMaxSpeedWithRPMCurve",rpm)*dt*rad,2*pi);
        }
        rpmLoad=(liftRpm-trim)/(liftRpm<trim?trim-lo:hi-trim);
    } else rpm=0;
    if(!plane&&(!tilt||!profile))rotorPhase=std::fmod(double(ticks)*dt*31,2*pi);
    rotorActive=profile;
    Force output{vel};
    const bool coupling=coupledJet()&&wing>0.&&rotor>0.;
    if(rotor>0) {
        output=verticalStep(*this,f,u,inertia,rotor,liftRpm,rpmLoad,heading,anglePitch,bank,agl,rawPitch,rawRoll,pace,profile);
        if(!coupling)vel=output.velocity;
    }
    const bool cruise=useCruise16(), full=cruise&&cfg.cruise16==1;
    if(coupling){
        // The vertical integrator already weights its acceleration by rotor.
        // The engine and the nozzles see the same starting velocity, so no
        // frame can add an unweighted glide correction or discard inertia.
        if(!engineActive)engineRpm=f("IdleRpmPC");
        const auto fan=wingStep(*this,f,engineRpm,turn,inertia,pace);
        output.velocity+=(fan.velocity-vel)*wing;
        output.thrust=mix(output.thrust,fan.thrust,wing);
        output.support=mix(output.support,fan.support,wing);
        rpm=engineRpm*wing;
    }else if(full) {
        if(!engineActive)engineRpm=f("IdleRpmPC");
        output=wingStep(*this,f,engineRpm,turn,inertia,pace);
        rpm=engineRpm;
    } else if(tilt&&wing>0)output=tiltWingStep(*this,f,engineRpm,inertia,pace,dt*wing,rawPitch);
    else if(wing>0)output=glideStep(*this,f,wing,inertia,pace,rawPitch,turn,cruise);
    engineActive=full||coupling;
    vel=output.velocity;
    const double horizontal=std::hypot(vel.x,vel.y);
    const double top=handling[kind].top*rotor+(wing?f("top")*wing+f("extra")*wing:0.);
    if(horizontal>top*pace) {
        const double fraction=top*pace/horizontal;
        vel.x*=fraction;vel.y*=fraction;
    }
    // A cruise envelope is distinct from raw engine data. The pilot's
    // observed lower bound in a pull is 230 km/h. Interpolate toward the
    // full-lift knot with the supplied longitudinal attitude response.
    // Neither value is asserted to be an exported hard speed limit.
    // Never snap a takeoff, nozzle handoff or post-impact recovery to speed.
    bool protectedSpeed=false;
    if(!plane||cfg.legacyEnergy||onWheels||!cruising||mode!=JetMode::Cruise||f.liftKnee<=0.){
        cruiseEstablished=false;
    }else if(cruiseEstablished||prior>=f.liftKnee*pace){
        cruiseEstablished=true;
        const double pitchFloor=230./3.6;
        const double factor=sat(f("LiftAccRatioWithForwardVectorCurvePC",degreesFromCos(rot.forward().z)));
        const double floor=mix(pitchFloor,f.liftKnee,factor)*pace;
        const double actual=vel.length();
        if(actual>0.&&actual<floor&&prior>=pitchFloor*pace-1.e-8){
            const double recover=f("RpmAccelerationCurvePC",f("MinRpmPC"))*.01*inertia*dt*pace;
            const double limited=std::min(floor,prior+recover);
            if(limited>actual){vel*=limited/actual;protectedSpeed=true;}
        }
    }
    thrust=output.thrust;
    lift=output.support;
    acceleration=full&&!protectedSpeed?output.accel:(vel.length()-prior)/dt;
    pos+=vel*dt;
}

void Jet::settleOnLand() {
    vel*=std::exp(-8*dt);
    vel.z=std::max(0.,vel.z);
}

void Jet::deflect(Quat pose) {
    using namespace flight_detail;
    rot=pose.unit();
    const Vec3 nose=rot.forward(),side=rot.right();
    const double flat=std::hypot(nose.x,nose.y);
    if(flat>1.e-10)heading+=wrap(std::atan2(nose.y,nose.x)-heading);
    anglePitch=std::atan2(nose.z,flat);
    bank=flat>1.e-10?std::atan2(-side.z,rot.up().z):sign(nose.z)*wrap(heading-std::atan2(-side.x,side.y));
}

void Jet::step(const JetInput& input,double agl,const FlightSurface& world) {
    using namespace flight_detail;
    if(!data||cfg.aircraft<0||cfg.aircraft>3||crashed)return;
    previous=snapshot();
    ++ticks;
    JetInput u=input;
    u.pitch=bounded(u.pitch,-1,1,0);u.yaw=bounded(u.yaw,-1,1,0);
    u.roll=bounded(u.roll,-1,1,0);u.throttle=bounded(u.throttle,-1,1,0);
    if(!std::isfinite(u.dx))u.dx=0;
    if(!std::isfinite(u.dy))u.dy=0;
    controls(u);
    attitude(u,world);
    const double horizontal=std::hypot(vel.x,vel.y);
    propulsion(u,world.floor?pos.z-world.floor(pos.x,pos.y):agl);
    // flight.js:1151-1172. Use pre-integration horizontal speed at contact.
    auto rim=[](double& x,double& speed,double size) {
        if(size<=0)return;
        const double remaining=size-std::abs(x);
        if(remaining<55&&speed*x>0)speed*=std::exp(-9.*(1.-smooth(0,55,remaining))*dt);
        if(remaining<0)x=clip(x,size);
    };
    rim(pos.y,vel.y,world.extentY);
    rim(pos.x,vel.x,world.extentX);
    grounded=wall=onWheels=false;
    if(world.floor) {
        const double floor=world.floor(pos.x,pos.y);
        if(pos.z>=floor+ceiling()){pos.z=floor+ceiling();vel.z=std::min(0.,vel.z);}
        if(world.contact) {
            world.contact(horizontal);
            if(crashed)return;
        } else {
            // Old recordings integrate against their original centre test.
            wall=world.collide&&world.collide(pos);
            grounded=pos.z<=floor+2.6;
            if(wall||grounded) {
                crashed=!world.protectedSpawn&&(vel.z< -12.8||horizontal>20||std::abs(bank)>1.2||wall);
                if(crashed)return;
                settleOnLand();
                pos.z=std::max(floor+2.6,pos.z);
            }
        }
    }
    const double prevZoom=zoom;
    if(!cfg.zoomTap)zoomLatch=false;
    const bool zooming=(cfg.aircraft==jet||pilot)&&(cfg.zoomTap?zoomLatch:u.zoom);
    if(!pilot&&cfg.aircraft==jet) {
        const double weight=wingControl();
        const double instant=weight>0.?4.35/data->frames[jet]("OverShoulderCamFOVLerpSpeed"):.145;
        const double duration=weight==1.?instant:mix(.145,instant,weight);
        zoom=sat(zoom+(zooming?dt:-dt)/duration);
    } else zoom=damp(zoom,zooming?1.:0.,13);
    opticsEnd(zooming,prevZoom);
}

#include "JetCamera.inl"

} // namespace air
