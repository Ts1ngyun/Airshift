// Airshift | Synthetic flight fixtures for the game only.
// Motor timing is checked against the supplied static rows, separately
// from steering. A good fit here is NOT a frame-perfect video comparison.
#include "Ordnance.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
using namespace air;
namespace fs=std::filesystem;
using W=Weapon;
using U=Unit;
struct Reference {
    const char* tag;
    int type;
    U emitter;
    W shot;
    double initial,limit,ramp,delay,turn,jet,osprey,range,lock;
};
// Independent reference from the supplied bullet and missile tables. All
// lengths in game metres. Direct AT4 intentionally has a separate unpowered
// mode. The last columns give maximum travel and unassisted pre-lock.
constexpr Reference sample[]={
    {"Stinger",1,U::Infantry,W::Stinger,70,120,100,.1,50,70,120,1000,450},
    {"LaserAT4",2,U::Infantry,W::LaserAT4,130,180,100,.1,45,45,45,1000,400},
    {"AA_pair",3,U::AA,W::AAPair,50,200,200,.1,60,60,120,1000,500},
    {"Javelin",4,U::Infantry,W::Javelin,50,50,40,.1,180,180,180,1000,250},
    {"AA_radar",5,U::AA,W::AARadar,100,150,60,.1,45,45,45,1000,0},
    {"AT4",6,U::Infantry,W::AT4,130,130,0,.1,45,45,45,1000,0},
    {"FootWire",7,U::Infantry,W::FootWire,40,40,20,.1,60,60,60,1000,0},
    {"Jet_radar",8,U::Jet,W::JetRadar,100,180,60,.1,50,50,120,1000,0},
    {"Heavy_air",9,U::Heavy,W::AirMissile,50,200,200,.1,60,60,60,1000,350},
    {"Jet_air",9,U::Jet,W::JetAir,100,250,200,.1,90,120,120,1000,450}
};
constexpr const char* craft[]={"F45A","MH33D","AH","Transport"};
std::string where;
int cases=0,frames=0,checks=0;
double largestError=0;
void test(bool pass,const char* message){
    ++checks;
    if(!pass)throw std::runtime_error(where+": "+message);
}
bool near(double a,double b,double epsilon=1.e-6){return std::abs(a-b)<epsilon;}
double degrees(Vec3 a,Vec3 b){return std::atan2(cross(a,b).length(),dot(a,b))/rad;}
// Piecewise trapezoidal distance of an independent reference profile.
double distance(const Reference& r,double age){
    const double first=std::min(age,r.delay);
    const double powered=r.ramp>0.?std::min(age-first,(r.limit-r.initial)/r.ramp):0.;
    const double peak=r.initial+r.ramp*powered;
    return first*r.initial+powered*(r.initial+peak)*.5+(age-first-powered)*peak;
}
Ordnance select(const Ordnance& base,bool practice,bool fitted,int strength){
    Ordnance o=base;
    o.configure(true,true,false,1,100,100,100,true,practice,fitted,fitted);
    o.reset(7919);
    o.configureThreats(100,100,100,strength,{});
    return o;
}
struct Rig {
    Ordnance o;
    CombatInput in;
    std::vector<Target> scene;
    Rig(const Ordnance& base,const Reference& r,U pilot,bool practice,bool fitted,int strength=100,
        double pace=1.,double gap=300.,double rise=0.):o(select(base,practice,fitted,strength)){
        in.craft=pilot;in.pos={gap,0,320};
        Target source;source.id=31;source.kind=r.emitter;source.pos={0,0,320-rise};
        Target designator;designator.id=42;designator.kind=U::Laser;designator.pos={10,-18,320-rise};
        scene={source,designator};
        in.threats.push_back({r.type,source.pos,source.id,r.emitter,0.,r.type==2||r.type==4?42:0,pace});
    }
    void step(){
        o.step(in,scene);in.threats.clear();++frames;
    }
};
void motor(const Ordnance& base,std::ostream& out){
    out<<"profile,weapon,initial_mps,cap_mps,delay_s,accel_mps2,limit_m,request_m,turn,jet,transport,d_0.1s,d_0.5s,d_1s,d_2s,d_3s,end_s\n";
    for(const auto& ref:sample)for(int mode=0;mode<2;++mode){
        where=std::string("motor ")+ref.tag;
        auto o=select(base,mode!=0,true,100);
        const auto& w=o.waveSpec(ref.shot);
        test(w.client&&w.fitted&&threatWeapon(ref.type,ref.emitter)==ref.shot,"incorrect row or source");
        test(near(w.speed,ref.initial)&&near(w.top,ref.limit)&&near(w.delay,ref.delay)&&near(w.acc,ref.ramp),"static motor mismatch");
        test(near(w.range,ref.range),"path limit");
        test(near(w.lock,ref.lock),"source lock range");
        test(near(w.turn,ref.turn)&&near(w.jetTurn,ref.jet)&&near(w.transportTurn,ref.osprey),"turn scalar");
        const double end=Ordnance::flightTime(w,w.range);
        test(near(distance(ref,end),w.range),"independent time-to-range");
        for(int n=0;n<=int(std::ceil(end/dt));++n){
            const double t=dt*n;
            test(near(Ordnance::travelAt(w,t),distance(ref,t),1.e-7),"reference acceleration integral");
        }
        out<<(mode?"training":"table")<<','<<ref.tag<<','<<w.speed<<','<<w.top<<','<<w.delay<<','<<w.acc<<','<<w.range<<','
           <<w.lock<<','<<w.turn<<','<<w.jetTurn<<','<<w.transportTurn;
        for(double t:{.1,.5,1.,2.,3.})out<<','<<distance(ref,t);
        out<<','<<end<<'\n';
    }
}
struct Result {
    int launches=0,impacts=0,expires=0;
    bool diverted=false,slipped=false,outrun=false,passed=false;
    double capture=-1.,captureGap=-1.,closest=1.e6,peak=0.,first=-1.,last=-1.,bend=-1.,
           end=0.,path=0.,separation=0.,firstPass=-1.,maxHeight=-1.e6,minHeight=1.e6,launchGap=0.,loft=0.;
};
enum class Path { Still, Side, Break, Accelerate, Flare, Behind, Bank, Rising };
constexpr const char* casesName[]={"still","cross","break","escape","flare","tail","bank","climb"};
const char* profile(int mode){return mode==0?"0.2.2":mode==1?"practice-old":"practice-fit";}
Result run(const Ordnance& base,const Reference& ref,U pilot,int mode,Path path,double pace,int strength,
           std::ostream& sum,std::ostream* trace=nullptr){
    ++cases;
    const int frame=int(pilot);
    const bool guided=ref.type!=6&&ref.type!=7,radar=ref.type==5||ref.type==8;
    const bool fitted=mode==2;
    const double rise=ref.emitter==U::Jet||ref.emitter==U::Heavy?0.:80.;
    Rig sim(base,ref,pilot,mode!=0,fitted,strength,pace,300.,rise);
    auto& o=sim.o;auto& in=sim.in;
    const auto& w=o.waveSpec(ref.shot);
    const double maxTurn=(pilot==U::Jet?ref.jet:pilot==U::Transport?ref.osprey:ref.turn)*strength*.01;
    const double speed=pilot==U::Jet?350./3.6:pilot==U::Transport?38.:pilot==U::Heavy?44.:50.;
    Result r;
    const auto initial=in.pos;
    Vec3 lastDir=(in.pos-sim.scene[0].pos).unit();
    where=std::string(profile(mode))+" "+ref.tag+" "+craft[frame]+" "+casesName[int(path)]+" "+std::to_string(strength);
    for(int n=0;n<7200;++n){
        const double t=n*dt;
        in.vel={};
        if(path==Path::Side)in.vel={0,speed,0};
        if(path==Path::Break&&t>=.85){
            const double tilt=smooth(.85,1.27,t);
            in.rot=Quat::euler(0.,0.,tilt*68.*rad);
            in.vel={0,speed*tilt,-3.*tilt};
        }
        if(path==Path::Rising)in.vel={0,0,14.};
        if(path==Path::Accelerate){
            in.boost=pilot==U::Jet;
            in.vel={pilot==U::Jet?125.:58.,0,0};
        }
        if(path==Path::Behind)in.vel={-speed*.55,0.,0.};
        if(path==Path::Bank)in.rot=Quat::euler(0,0,70*rad);
        if(path==Path::Flare)in.flare=n==84;
        if(n)in.pos+=in.vel*dt;
        sim.step();
        if(!n)test(o.shots.size()==1&&o.shots[0].source==31,"launch with live source");
        if(!guided)test(o.alerts.empty(),"unguided audio/HUD leak");
        if(o.flareLeft>0.)test(o.alerts.empty(),"flare warning leak");
        for(const auto& event:o.events){
            if(!event.enemy)continue;
            if(event.kind==EventKind::Launch){
                ++r.launches;
                if(event.member)r.launchGap=event.time-dt;
                // Launch scatter is a sampled starting direction, not a
                // flight turn. Audit both, including the very first tick.
                if(!event.member){
                    const bool spread=ref.shot==W::Stinger||ref.shot==W::AT4||ref.shot==W::LaserAT4||
                                      ref.shot==W::Javelin||ref.shot==W::JetAir||ref.shot==W::AirMissile;
                    const double offset=degrees(lastDir,event.dir);
                    test(fitted&&spread ? offset>0.&&offset<=3.000001 : offset<.000001,"launch cone");
                    lastDir=event.dir;
                }
            }
            if(event.kind==EventKind::Impact)++r.impacts;
            if(event.kind==EventKind::Expire){
                ++r.expires;
                test(near(event.distance,w.range),"expire too early");
            }
            if(!event.member&&(event.kind==EventKind::Expire||event.kind==EventKind::Impact)){
                r.end=event.time;r.path=event.distance;r.separation=(event.pos-sim.scene[0].pos).length();
                test(r.separation<=r.path+.0001,"path shorter than displacement");
            }
        }
        for(const auto& s:o.shots){
            if(s.member)continue;
            test(s.dir.valid()&&s.pos.valid()&&near(s.dir.length(),1.)&&s.profile.fitted==fitted,"non-finite or different profile");
            const double error=std::abs(s.travel-distance(ref,s.age)*pace);
            largestError=std::max(largestError,error);
            test(error<1.e-6,"wrong run-time motor profile");
            const double stepTurn=degrees(lastDir,s.dir)/dt;
            const double gap=(in.pos-s.prev).length();
            if(!s.diverted&&!(ref.type==4&&s.age<=w.loft)&&ref.type!=6){
                r.peak=std::max(r.peak,stepTurn);
                if(fitted)test(stepTurn<=maxTurn+.0001,"unbounded turn step");
            }
            r.closest=std::min(r.closest,(in.pos-s.pos).length());
            r.maxHeight=std::max(r.maxHeight,s.pos.z-initial.z);
            r.loft=std::max(r.loft,s.pos.z-s.origin.z-(s.pos.x-s.origin.x)*rise/300.);
            if(fitted&&ref.type==4&&path==Path::Side&&s.age<1.51)test(!s.outrun,"immediate sideways escape");
            r.minHeight=std::min(r.minHeight,s.pos.z-initial.z);
            if(s.diverted&&!r.diverted)r.bend=s.age;
            if(s.diverted&&s.bendAge>=.09+dt)test(stepTurn<1.e-5,"second flare turn");
            if(s.slipped)r.slipped=true;
            if(s.outrun)r.outrun=true;
            if(s.diverted)r.diverted=true;
            if(s.passed&&!r.passed){r.firstPass=s.age;r.passed=true;}
            if(s.captured&&r.capture<0.){
                r.capture=s.age;r.captureGap=gap;
                test(s.age+1.e-8>=.30&&gap<=(ref.type==8?300.:400.)+1.e-6&&s.signalled,"radar acquisition");
            }
            if(s.signalled){
                if(r.first<0)r.first=s.age;
                r.last=s.age;
                test(guided&&(!radar||s.captured)&&!s.diverted,"spurious warning");
            }
            if(radar&&!s.captured&&!s.diverted)test(degrees(s.launch,s.dir)<1.e-5,"bent before terminal acquisition");
            if(trace&&n%6==0)
                *trace<<profile(mode)<<','<<ref.tag<<','<<craft[frame]<<','<<casesName[int(path)]<<','
                      <<s.age<<','<<s.travel<<','<<s.speed<<','<<s.pos.x<<','<<s.pos.y<<','<<s.pos.z<<','
                      <<in.pos.x<<','<<in.pos.y<<','<<in.pos.z<<','<<gap<<','<<stepTurn<<','<<s.signalled<<','
                      <<s.captured<<','<<s.slipped<<','<<s.passed<<','<<s.outrun<<','<<s.diverted<<'\n';
            lastDir=s.dir;
        }
        if(r.end>0.&&o.shots.empty()&&n>125)break;
        if(o.hp<=0.)break;
    }
    test(r.end>0.&&r.launches>=1&&r.path<=w.range+1.e-5,"projectile termination");
    if(ref.type==3&&path==Path::Still)test(r.launches==2&&near(r.launchGap,1.),"AA launch spacing");
    if(path==Path::Still&&radar)test(r.capture>0.&&near(r.first,r.capture),"radar alert timing");
    if(path==Path::Still&&ref.type==4)test(r.loft>30.&&!r.outrun,"Javelin loft");
    if(path==Path::Flare&&guided&&!radar)test(r.diverted&&r.last<=.7+1.e-7,"flare did not cancel");
    if(r.firstPass>0.&&r.last>0.)test(r.last-r.firstPass<=.35001,"late alert");
    if(fitted&&ref.type==9&&path==Path::Bank)test(!r.slipped,"bank alone without lateral motion");
    if(fitted&&ref.type==9&&(pilot==U::Jet||pilot==U::Transport))test(!r.slipped,"invalid banking exemption");

    if(fitted&&ref.type==1&&path==Path::Accelerate&&pilot==U::Jet&&pace==1.)test(r.outrun,"boost should separate");
    if(fitted&&ref.type==9&&path==Path::Break&&pilot==U::Scout&&pace==1.&&strength==100)test(r.slipped,"bank during a moving break");
    if(fitted&&strength==100&&pace==1.){
        if(pilot==U::Jet&&path==Path::Break&&(ref.type==9||ref.type==3))
            test(r.impacts==r.launches,"jet: a single bank is not a countermeasure");
        if(pilot==U::Scout&&path==Path::Side&&(ref.type==9||ref.type==3))
            test(r.impacts==r.launches,"scout: constant level translation is not a banking break");
        if(pilot==U::Scout&&path==Path::Break&&(ref.type==9||ref.type==3))
            test(!r.impacts,"scout: moving break must remain possible");
        if(pilot==U::Transport&&path==Path::Break&&(ref.type==9||ref.type==3||ref.type==1))
            test(r.impacts==r.launches,"transport should not share the scout exception");
        if(ref.type==4&&path==Path::Behind)test(r.impacts==1,"javelin does not lose tracking at head-on closure");
    }
    sum<<profile(mode)<<','<<ref.tag<<','<<craft[frame]<<','<<casesName[int(path)]<<','<<pace<<','<<strength<<','
       <<r.launches<<','<<r.impacts<<','<<r.expires<<','<<r.end<<','<<r.path<<','<<r.separation<<','<<r.closest<<','
       <<r.peak<<','<<r.capture<<','<<r.captureGap<<','<<r.first<<','<<r.last<<','<<r.firstPass<<','<<r.diverted<<','
       <<r.slipped<<','<<r.outrun<<','<<r.maxHeight<<','<<r.minHeight<<','<<r.launchGap<<','<<r.loft<<'\n';
    return r;
}
void special(const Ordnance& base){
    where="linked source";
    for(int index:{1,3}){
        Rig r(base,sample[index],U::Scout,true,true);
        const auto request=r.in.threats;
        r.scene[1].hp=0;r.step();
        test(r.o.shots.empty()&&r.o.alerts.empty(),"launched without a designator");
        r.scene[1].hp=100;r.in.threats=request;r.step();test(!r.o.shots.empty(),"linked launch");
        r.scene[0].hp=r.scene[1].hp=0;r.step();test(!r.o.shots.empty()&&r.o.shots[0].signalled,"lost launched shot");
    }
    where="radar";
    for(int index:{4,7}){
        Rig r(base,sample[index],U::Jet,true,true,100,1.,80.);
        for(int n=0;n<35;++n){r.step();test(!r.o.shots.front().captured&&r.o.alerts.empty(),"early capture");}
        r.step();test(r.o.shots.front().captured&&r.o.alerts.size()==1,"short-range seeker");
        r.in.flare=true;r.step();
        test(r.o.alerts.empty()&&r.o.shots.front().diverted&&!r.o.shots.front().captured,"radar flare");
        Rig outside(base,sample[index],U::Scout,true,true,100,1.,190.);
        for(int n=0;n<360;++n){if(n==25)outside.in.pos={40.,120.,320.};outside.step();test(outside.o.alerts.empty(),"off-axis radar");}
    }
    where="range & flare";
    Rig r(base,sample[0],U::Scout,true,true);
    r.step();r.in.flare=true;r.step();
    test(r.o.shots[0].diverted,"divert");
    const auto launch=r.o.shots[0].launch;
    r.in.flare=false;
    for(int n=0;n<12;++n)r.step();
    const auto angle=degrees(launch,r.o.shots[0].dir);
    test(angle>8&&angle<14,"flare impulse range");
    const auto shot=r.o.shots.front();
    r.o.configure(true,true,false,1,100,100,100,true,false,false);
    r.o.configureThreats(100,100,100,150,{});
    for(int n=0;n<610;++n){
        r.step();
        test(r.o.alerts.empty()&&!r.o.shots.empty(),"lost flight after decoy");
        const auto& s=r.o.shots.front();
        test(near(s.strength,1.)&&s.profile.fitted&&near(s.profile.range,1000.)&&degrees(s.dir,shot.dir)<1.e-6,"frozen launch profile");
    }
    where="wire cumulative path";
    auto o=select(base,true,true,100);
    CombatInput in;in.craft=Unit::Heavy;in.pos={0,0,450};in.weapon=W::Wire;in.fire=true;
    std::vector<Target> targets;
    o.step(in,targets);
    test(o.shots.size()==1&&trailFor(W::Wire)==Trail::Fire&&trailFor(W::FootWire)==Trail::Fire,"wire trail");
    const auto origin=o.shots[0].origin;
    Vec3 previous=o.shots[0].pos;
    double measured=0,elapsed=0;
    bool done=false;
    in.fire=false;
    for(int n=0;n<1240&&!done;++n){
        in.rot=Quat::euler(1.05*std::sin(n*dt*1.3),0.,0.);
        in.weapon=(n>=180&&n<310)||(n>=650&&n<800)?W::Vehicle:W::Wire;
        o.step(in,targets);elapsed+=dt;
        test(o.alerts.empty(),"wire alert");
        if(!o.shots.empty()){
            const auto& s=o.shots.front();measured+=(s.pos-previous).length();previous=s.pos;
            test(near(measured,s.travel),"wire path counter");
        }
        for(const auto& e:o.events)if(e.kind==EventKind::Expire&&e.weapon==W::Wire){
            done=true;measured+=(e.pos-previous).length();
            test(near(e.distance,1000.)&&near(measured,1000.)&&near(elapsed,10.),"wire range");
            test((e.pos-origin).length()<990.,"wire must curve");
            std::cout<<"Wire actual "<<measured<<" m, displacement "<<(e.pos-origin).length()<<" m, elapsed "<<elapsed<<" s\n";
        }
    }
    test(done,"no wire expiry");
}
}
int main(int argc,char** argv){
    try{
        test(argc==3,"TestFlightCurves <Flight> <output>");
        const fs::path dir=argv[2];
        fs::create_directories(dir);
        Ordnance base;test(base.load(fs::path(argv[1])/"ordnance.dat"),"load");
        std::ofstream table(dir/"motor.csv"),sum(dir/"summary.csv"),trace(dir/"curves.csv");
        table<<std::setprecision(10);trace<<std::fixed<<std::setprecision(5);sum<<std::fixed<<std::setprecision(6);
        motor(base,table);special(base);
        sum<<"profile,weapon,aircraft,path,pace,strength,launches,impacts,expired,first_end_s,travel_m,displacement_m,min_gap_m,peak_turn_deg_s,radar_s,radar_m,alert_start_s,alert_end_s,passed_s,flared,slipped,outrun,highest_rel_m,lowest_rel_m,aa_gap_s,above_launch_axis_m\n";
        trace<<"profile,weapon,aircraft,path,age_s,travel_m,speed_m_s,x_m,y_m,z_m,target_x,target_y,target_z,prior_range_m,turn_deg_s,alert,capture,slip,pass,escape,decoy\n";
        for(const auto& ref:sample)for(U pilot:{U::Jet,U::Scout,U::Heavy,U::Transport}){
            for(int m=0;m<3;++m)for(Path p:{Path::Still,Path::Side,Path::Break,Path::Accelerate,Path::Flare,Path::Behind,Path::Bank,Path::Rising}){
                const bool save=(pilot==U::Scout||pilot==U::Jet)&&(p==Path::Still||p==Path::Break||p==Path::Side||p==Path::Flare)&&m!=1;
                run(base,ref,pilot,m,p,1.,100,sum,save?&trace:nullptr);
            }
            for(double gain:{.75,1.,1.25})for(int strength:{50,100,150}){
                if(gain==1.&&strength==100)continue;
                run(base,ref,pilot,2,Path::Break,gain,strength,sum);
            }
        }
        table.close();sum.close();trace.close();test(table&&sum&&trace,"CSV write failure");
        std::cout<<"Maximum distance error versus piecewise motor = "<<largestError<<" game metres\n";
        std::cout<<"PASS FlightCurves "<<cases<<" comparisons, "<<frames<<" simulation steps, "<<checks<<" assertions\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL FlightCurves "<<e.what()<<'\n';return 1;}
}
