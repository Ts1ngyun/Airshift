// End-to-end AA practice. The only controls sent to RangeSession::step are
// samples of the default keyboard and mouse bindings, one per 120 Hz tick.
#include "RangeSession.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
using namespace air;
using W=Weapon;
using E=EventKind;
namespace fs=std::filesystem;

double elevation(Vec3 v){return std::atan2(v.z,std::hypot(v.x,v.y))/rad;}
double azimuth(Vec3 v){return std::atan2(v.y,v.x)/rad;}
double horizontal(Vec3 v){return std::hypot(v.x,v.y);}
bool near(double a,double b,double eps=1.e-6){return std::abs(a-b)<eps;}
const char* name(W weapon){
    switch(weapon){
        case W::AA20:return "AA20";
        case W::AA30:return "AA30";
        case W::AAPair:return "AAPair";
        case W::AARadar:return "AARadar";
        case W::Wire:return "Wire";
        case W::Vehicle:return "Vehicle";
        default:return "";
    }
}
const char* label(E kind){
    switch(kind){
        case E::Launch:return "launch";
        case E::Hit:return "hit";
        case E::Kill:return "kill";
        case E::Damage:return "damage";
        case E::Death:return "death";
        case E::Acquired:return "lock";
        case E::Repair:return "repair";
        default:return nullptr;
    }
}
struct Flight {
    CombatEvent launch;
    double bore,relative,lateral,tilt,rail;
};
struct Run {
    RangeSession s;
    Pilot pilot;
    RawInput input;
    std::ofstream csv,log;
    std::string scenario;
    int checks=0,failures=0;
    std::map<int,Flight> rounds;
    int overhead=0,impacts=0,incoming=0,missiles=0,acquired=0;
    bool killed=false,died=false,switchedHit=false,zenith=false;
    double damage=0,lastRail=0;

    Run(const fs::path& data,const fs::path& out){
        fs::create_directories(out);
        if(!fs::is_empty(out))throw std::runtime_error("use a fresh output directory");
        csv.open(out/"gunner.csv");log.open(out/"checks.log");
        if(!csv||!log)throw std::runtime_error("cannot write gunner results");
        csv<<"scenario,tick,seconds,event,selected,vehicle_hp,heavy_hp,forward_m,speed_mps,"
              "heading_deg,hull_pitch_deg,turret_yaw_deg,turret_pitch_deg,bore_deg,world_max_deg,"
              "target_elev_deg,target_xy_m,target_dz_m,pilot_view,zoom,vfov_deg,lock,detected,fire,"
              "drive,steer,brake,mouse_dx,mouse_dy,select,yaw_deg_s,pitch_deg_s,result,"
              "weapon,shot,enemy,source,target,amount,travel_m,launch_s,launch_vehicle_bore_deg,"
              "launch_ray_deg,launch_target_elev_deg,launch_target_xy_m,rail_m,overhead_hit\n"
           <<std::fixed<<std::setprecision(7);
        std::string error;
        if(!s.load(data,error))throw std::runtime_error(error);
        if(!pilot.load(data,{}))throw std::runtime_error("cannot load keys.dat");
    }
    void check(bool ok,const std::string& what){
        ++checks;if(!ok)++failures;
        const auto line=std::string(ok?"PASS ":"FAIL ")+scenario+" "+what;
        log<<line<<'\n';std::cout<<line<<'\n';
    }
    const Target& heavy()const{
        const auto& list=s.traffic.targets;
        if(list.size()!=1||list.front().id!=Drills::attackerId||list.front().kind!=Unit::Heavy||!list.front().useHull)
            throw std::runtime_error("expected the drill's single attack helicopter with its hull enabled");
        return list.front();
    }
    void row(const char* event,const CombatEvent* e=nullptr,const Flight* flight=nullptr,bool top=false){
        const auto& d=s.drill;
        const auto c=s.camera();
        const auto offset=heavy().pos-s.jet.pos;
        const auto& f=s.last.flight;
        const char* state=d.result==Drills::Result::Defended?"Defended":d.result==Drills::Result::Lost?"Lost":"Active";
        csv<<scenario<<','<<s.ticks<<','<<s.ord.time<<','<<event<<','<<name(s.selected())<<','
           <<s.ord.hp<<','<<heavy().hp<<','<<d.groundPoint.x-d.pad.x<<','<<d.driveSpeed<<','
           <<d.heading/rad<<','<<d.hullPitch/rad<<','<<d.gunYaw/rad<<','<<d.gunPitch/rad<<','
           <<elevation(c.aimDir)<<','<<d.maxElevation(s.jet)/rad<<','<<elevation(offset)<<','
           <<horizontal(offset)<<','<<offset.z<<','<<c.pilot<<','<<c.zoom<<','<<c.vfov<<','
           <<s.ord.lock<<','<<s.ord.detectedId<<','<<s.last.fire<<','
           <<f.throttle<<','<<f.yaw<<','<<f.brake<<','<<f.dx<<','<<f.dy<<','<<s.last.select<<','
           <<d.yawRate/rad<<','<<d.pitchRate/rad<<','<<state<<',';
        if(e)csv<<name(e->weapon)<<','<<e->id<<','<<e->enemy<<','<<e->source<<','<<e->target<<','
                <<e->amount<<','<<e->distance;
        else csv<<",,,,,,";
        csv<<',';
        if(flight)csv<<flight->launch.time<<','<<flight->bore<<','<<elevation(flight->launch.dir)
                     <<','<<flight->relative<<','<<flight->lateral<<','<<flight->rail;
        else csv<<",,,,,";
        csv<<','<<top<<'\n';
    }
    void reset(const char* tag,int gun,int missile,bool archive=false){
        scenario=tag;
        Options opt;opt.course=Training::defence;opt.legacyFlight=archive;opt.training.evasive=false;opt.training.gun=gun;opt.training.missile=missile;
        s.reset(opt);pilot.opt=s.opt;input={};rounds.clear();
        overhead=impacts=incoming=missiles=acquired=0;killed=died=switchedHit=zenith=false;
        damage=lastRail=0;
        if(!s.drill.aa()||s.craft()!=Unit::AA||s.finished()||!s.drill.weaponRack()||
           s.ord.hp!=100||heavy().hp!=100||s.selected()!=(gun?W::AA30:W::AA20))
            throw std::runtime_error("unexpected AA reset or primary weapon");
        row("reset");
    }
    void record(const CombatEvent& e){
        const auto event=label(e.kind);if(!event)return;
        const auto offset=heavy().pos-s.jet.pos;
        const auto c=s.camera();
        bool top=false;
        double rail=0;
        if(e.kind==E::Acquired&&e.target==Drills::attackerId)++acquired;
        if(e.kind==E::Launch){
            if(!e.enemy){
                if(!s.last.fire||e.weapon!=s.selected()||e.owner!=Unit::AA)
                    throw std::runtime_error("launch without matching AA trigger and weapon");
                if(e.weapon==W::AAPair||e.weapon==W::AARadar){
                    rail=dot(e.pos-c.aimOrigin,cross(c.aimUp,c.aimDir));
                    if(std::abs(rail)<1.||rail*lastRail>0)throw std::runtime_error("missile rails did not alternate");
                    lastRail=rail;++missiles;
                    if(e.weapon==W::AAPair&&(!acquired||e.target!=Drills::attackerId||s.ord.lock<1.))
                        throw std::runtime_error("pair launched before a full lock");
                }else if((e.pos-c.aimOrigin).length()>1.e-5)
                    throw std::runtime_error("AA launch position differs from muzzle");
            }
            if(!rounds.emplace(e.id,Flight{e,elevation(c.aimDir),elevation(offset),horizontal(offset),
                                         s.drill.hullPitch/rad,rail}).second)
                throw std::runtime_error("reused projectile id");
        }
        const auto it=rounds.find(e.id);
        const auto* shot=it==rounds.end()?nullptr:&it->second;
        if(e.kind==E::Hit||e.kind==E::Kill||e.kind==E::Damage||e.kind==E::Death){
            const bool enemy=e.kind==E::Damage||e.kind==E::Death;
            if(!shot||shot->launch.weapon!=e.weapon||shot->launch.enemy!=enemy||shot->launch.time>=e.time||
               e.enemy!=enemy||e.distance<=0||e.amount<=0||
               (enemy?(e.owner!=Unit::Heavy||e.source!=Drills::attackerId||e.victim!=Unit::AA):
                      (e.owner!=Unit::AA||e.target!=Drills::attackerId||e.victim!=Unit::Heavy)))
                throw std::runtime_error("damage without a matching airborne projectile and victim");
            if(e.kind==E::Damage){++incoming;damage+=e.amount;}
            if(e.kind==E::Death)died=true;
            if(e.kind==E::Kill)killed=true;
            if(e.kind==E::Hit){
                ++impacts;
                switchedHit|=s.selected()!=e.weapon;
                // Both instants must be overhead. A near-vertical fly-by or a
                // steep hit obtained solely through missile guidance cannot pass.
                top=e.weapon==W::AA30&&shot->tilt>10.&&shot->bore>89.95&&
                    elevation(shot->launch.dir)>89.5&&shot->relative>89.95&&shot->lateral<.2&&
                    elevation(offset)>89.95&&horizontal(offset)<.2;
                if(top)++overhead;
            }
        }
        row(event,&e,shot,top);
    }
    void step(int count=1){
        for(int i=0;i<count;++i){
            if(s.finished())throw std::runtime_error(scenario+" stepped after round end");
            auto cmd=pilot.sampleTick(input,1,0,(s.ticks+1)*dt,0.,s.jet.pilot);
            input.consumed();s.step(cmd);
            for(const auto& e:s.ord.events)record(e);
        }
    }
    void controls(){
        reset("flat",0,0);
        const auto base=s.camera();
        input.key(2,true);step(24);
        const auto ignored=s.camera();row("outside_right_held");
        check(!ignored.pilot&&!s.drill.aiming&&ignored.zoom==0.&&near(ignored.vfov,base.vfov)&&
              (ignored.pos-base.pos).length()<1.e-5,"outside right click cannot zoom or enter optics");
        input.key(2,false);input.key('C',true);step(2);input.key('C',false);step();
        const auto cabin=s.camera();
        check(cabin.pilot&&cabin.vfov>base.vfov,"unmagnified cabin is wider");
        input.key(2,true);step(24);
        const auto scope=s.camera();row("zoom_in");
        check(!base.pilot&&scope.pilot&&near(scope.zoom,1.)&&
              near(std::tan(cabin.vfov*rad/2)/std::tan(scope.vfov*rad/2),2.8)&&
              (scope.pos-scope.aimOrigin).length()<1.e-5&&(scope.rot.forward()-scope.aimDir).length()<1.e-5,
              "right mouse enters 2.8x optics at the muzzle");
        input.key(2,false);step(24);row("zoom_out");
        check(s.camera().pilot&&near(s.camera().zoom,0.)&&near(s.camera().vfov,cabin.vfov)&&
              (s.camera().aimDir-base.aimDir).length()<1.e-5,"release restores cabin and aim");
        row("seat");
        const bool inside=s.camera().pilot&&s.drill.optics&&near(s.camera().zoom,0.);
        input.key(2,true);step(22);input.key('C',true);step();
        check(!s.camera(.01).pilot&&s.camera(.01).zoom==0.,"switch outside clears zoom on the first frame");
        input.key('C',false);step();input.key(2,false);step();
        check(inside&&!s.camera().pilot&&near(s.camera().vfov,base.vfov),"C changes view once per press");
        const auto& d=s.drill;
        for(int i=0;i<150;++i){input.move(0.,s.jet.cfg.invertY?12.:-12.);step();}
        row("upper_stop");
        check(near(d.hullPitch,0.)&&near(d.gunPitch/rad,80.)&&near(d.totalElevation/rad,80.)&&
              near(d.maxElevation(s.jet)/rad,80.)&&near(elevation(s.camera().aimDir),80.)&&near(d.slopeBonus,0.),
              "level ground stops at 80 degrees in both the sight and turret");
        reset("sensitivity",1,0);
        // Use the same 18 counts below the mechanical cap in both seats.
        for(int tick=0;tick<3;++tick){input.move(6.,0.);step();}step(57);row("normal_slew");
        const double normal=azimuth(s.camera().aimDir);
        input.key('C',true);step();input.key('C',false);step();
        input.key(2,true);step(24);
        // Use the same 18 counts below the mechanical cap in both seats.
        for(int tick=0;tick<3;++tick){input.move(6.,0.);step();}step(57);row("scoped_slew");
        const double scoped=azimuth(s.camera().aimDir)-normal;
        check(normal>1.&&scoped>0.&&scoped<normal&&near(scoped/normal,s.opt.training.scopeSensitivity*.01,.0001),
              "equal mouse movement respects scope sensitivity");
        reset("drive",1,1);
        const Vec3 start=s.jet.pos;
        const auto initial=azimuth(s.camera().aimDir);
        input.key('W',true);input.key('D',true);step(120);row("drive_turn");
        const bool turning=d.driveSpeed>2.&&d.heading/rad>8.&&d.gunYaw/rad< -8.;
        input.key('W',false);input.key('D',false);input.key(32,true);step(90);row("brake");
        const Vec3 parked=s.jet.pos;
        const double heading=d.heading;
        check(turning&&horizontal(parked-start)>2.&&near(d.driveSpeed,0.)&&
              near(azimuth(s.camera().aimDir),initial,.1),"W+D turns the chassis while the gun holds world bearing");
        for(int i=0;i<48;++i){input.move(8.,0.);step();}
        step(36);row("turret_turn");
        check((s.jet.pos-parked).length()<1.e-5&&near(d.heading,heading)&&
              azimuth(s.camera().aimDir)-initial>35.,"mouse slews the turret without steering the braked vehicle");
        for(int gun:{0,1})for(int missile:{0,1}){
            reset(gun?(missile?"30_radar":"30_pair"):(missile?"20_radar":"20_pair"),gun,missile);
            const W cannon=gun?W::AA30:W::AA20,launcher=missile?W::AARadar:W::AAPair;
            input.key('3',true);step(10);row("toggle");
            bool mapped=s.selected()==launcher;
            input.key('3',false);step();input.key('3',true);step();
            mapped&=s.selected()==cannon;
            input.key('3',false);step();input.key('2',true);step();
            mapped&=s.selected()==launcher;
            input.key('2',false);step();input.key('1',true);step();
            check(mapped&&s.selected()==cannon&&!s.ord.fired,"1/2 selects slots and held 3 toggles only once");
            input.key('1',false);step();
            input.key('C',true);step();input.key('C',false);step();
            for(int k:{0,1}){
                input.key('2',k!=0);
                double yaw=0,pitch=0;
                for(int i=0;i<24;++i){
                    input.move(20.,s.jet.cfg.invertY?12.:-12.);step();
                    yaw=std::max(yaw,std::abs(d.yawRate/rad));
                    pitch=std::max(pitch,std::abs(d.pitchRate/rad));
                }
                row(k?"launcher_slew":"cannon_slew");
                check(near(yaw,k?45.:120.)&&near(pitch,k?45.:90.),
                      k?"launcher yaw/pitch reaches 45/45 deg/s":"cannon yaw/pitch reaches 120/90 deg/s");
            }
        }
    }
    // Track the current target with bounded mouse deltas. Estimate flight time
    // from observed velocity and compensate gravity and the turret response.
    void track(bool cannon,bool vertical=false){
        const auto& d=s.drill;
        const auto& t=heavy();
        const Vec3 muzzle=s.camera().aimOrigin;
        Vec3 point=t.pos;
        if(cannon){
            const auto& spec=s.ord.spec(s.selected());
            double travel=(point-muzzle).length()/spec.speed;
            for(int i=0;i<4;++i)travel=(point+t.vel*travel-muzzle).length()/spec.speed;
            point+=t.vel*(travel+(d.directView?0.:.026));
            point.z+=.5*spec.gravity*travel*travel;
        }
        const auto local=s.jet.rot.conj().rotate(vertical?Vec3{0,0,1}:point-muzzle);
        const auto& cfg=s.opt.training;
        const double gain=.108*rad*cfg.sensitivity*.01*mix(1.,cfg.scopeSensitivity*.01,d.zoom);
        const double dx=std::remainder(std::atan2(local.y,local.x)-d.demandYaw,2*pi)/gain;
        const double dy=(elevation(local)*rad-d.demandPitch)/gain*(s.jet.cfg.invertY?1.:-1.);
        input.move(clamp(dx,-12.,12.),clamp(dy,-12.,12.));
    }
    bool defended()const{
        return s.finished()&&s.alive()&&s.passed&&s.drill.result==Drills::Result::Defended&&
               killed&&!died&&s.ord.kills==1&&heavy().hp==0.&&impacts>0;
    }
    void outcome(){
        row("end");
        const auto summary=scenario+" time_s="+std::to_string(s.ord.time)+" AA_hp="+std::to_string(s.ord.hp)+
            " Heavy_hp="+std::to_string(heavy().hp)+" shots="+std::to_string(s.ord.fired)+
            " hits="+std::to_string(impacts)+" overhead_hits="+std::to_string(overhead)+
            " incoming_hits="+std::to_string(incoming);
        log<<summary<<'\n';std::cout<<summary<<'\n';
    }
    void cannon(bool slope){
        // Archived runs still support the old static zenith hover. Modern
        // recovery deliberately relocates off the zenith when AA climbs.
        reset(slope?"legacy_hill_30":"level_30",1,1,slope);
        bool braking=false,cease=false,resume=false;
        for(int i=0;i<120*120&&!s.finished();++i){
            const auto offset=heavy().pos-s.jet.pos;
            if(slope){
                // Brake on the uphill face. Leave the wounded aircraft alive
                // until it flies over the vehicle, then resume tracking.
                braking|=s.drill.groundPoint.x-s.drill.pad.x>=17.;
                input.key('W',!braking);input.key(32,braking);
                cease|=heavy().hp<60.;
                resume|=elevation(offset)>89.85;
            }
            track(true,slope&&elevation(offset)>89.95&&horizontal(heavy().vel)<1.);
            input.key(1,!cease||resume);step();
            const auto& d=s.drill;
            if(!zenith&&braking&&near(d.driveSpeed,0.)&&d.hullPitch>10.*rad&&d.gunPitch<=80.*rad&&
               d.maxElevation(s.jet)/rad>89.95&&elevation(s.camera().aimDir)>89.95){
                zenith=true;row("zenith");
            }
        }
        outcome();
        check(defended()&&s.hit.weapon==W::AA30,"real 30 mm hits kill the helicopter and finish the drill");
        if(slope){
            check(zenith,"braked uphill hull reaches zenith inside the mechanical stop");
            check(overhead>0,"30 mm hit with near-vertical barrel and target within 0.2 m of overhead at launch and hit");
        }
    }
    void light(){
        reset("level_20",0,1);input.key('C',true);step();input.key('C',false);input.key(2,true);
        for(int i=0;i<120*120&&!s.finished()&&!impacts;++i){
            track(true);input.key(1,(heavy().pos-s.jet.pos).length()<s.ord.spec(W::AA20).range);step();
        }
        outcome();
        check(impacts&&s.camera().pilot&&near(s.camera().zoom,1.)&&s.hit.weapon==W::AA20&&s.hit.distance<=700.&&near(s.hit.amount,.84)&&heavy().hp<100.,
              "scoped 20 mm cannon inflicts a physical hit inside its 700 m range");
    }
    void missile(bool radar,bool archive=false,bool earlier=false){
        reset(radar?(earlier?"radar_early":"radar"):archive?"legacy_pair":"pair",radar?1:0,radar?1:0,archive);
        const W launcher=radar?W::AARadar:W::AAPair;
        const int capacity=radar?4:2;
        bool waiting=false,returned=false;
        for(int i=0;i<120*120&&!s.finished();++i){
            const double range=(heavy().pos-s.jet.pos).length();
            const bool done=missiles>=capacity;
            input.key('2',i==0);input.key('1',done);
            input.key('G',s.ord.hp<62.);
            input.key(1,!done&&range<(radar?(earlier?560.:530.):680.));
            track(false);step();
            if(!waiting&&s.selected()==launcher&&s.last.fire&&!missiles&&s.ord.lock<1.){
                waiting=true;row("waiting_for_lock");
            }
            if(done&&!returned){
                returned=s.selected()==(radar?W::AA30:W::AA20);
                row("back_to_gun");
            }
        }
        outcome();
        check(radar?acquired==0:(waiting&&acquired>0),radar?"radar fires without a prelaunch lock":
              "pair holds the trigger request until the helicopter is locked");
        if(earlier){
            // The live attack helicopter can escape one of the four rounds.
            // Keep the original 560 m test as well as the closer full volley.
            check(missiles==capacity&&impacts==3&&returned&&switchedHit&&heavy().hp>0.,
                  "early radar volley should leave one physical miss");
            return;
        }
        if(!archive&&!radar){
            check(missiles==capacity&&returned&&!impacts&&s.drill.evades>0&&heavy().hp==100.,"tracked pair dodged by active helicopter");
            return;
        }
        check(missiles==capacity&&impacts==capacity&&returned&&switchedHit&&s.hit.weapon==launcher,
              "full volley alternates rails and hits after switching back to cannon");
        check(defended(),"missile volley defeats the helicopter");
    }
    void loss(){
        reset("idle",0,0);
        for(int i=0;i<120*120&&!s.finished();++i)step();
        outcome();
        check(died&&!killed&&s.finished()&&!s.alive()&&!s.passed&&s.drill.result==Drills::Result::Lost&&
              s.ord.fired==0&&heavy().hp==100.&&incoming>0&&near(damage,100.)&&
              s.damage.source==Drills::attackerId&&(s.damage.weapon==W::Wire||s.damage.weapon==W::Vehicle),
              "idle AA loses all 100 HP to helicopter projectiles and finishes Lost");
    }
    int run(){
        controls();light();cannon(false);cannon(true);missile(false,true);missile(false);missile(true,false,true);missile(true);loss();
        const auto summary=std::to_string(checks)+" checks, "+std::to_string(failures)+" failures";
        log<<summary<<std::endl;std::cout<<summary<<std::endl;csv.flush();
        if(!csv||!log)throw std::runtime_error("error writing gunner report");
        return failures?1:0;
    }
};
} // namespace

int main(int argc,char** argv){
    try{
        if(argc!=3)throw std::runtime_error("usage: TestGunner Content/Flight output_directory");
        return std::make_unique<Run>(argv[1],argv[2])->run();
    }catch(const std::exception& e){
        std::cerr<<"FAIL Gunner "<<e.what()<<'\n';return 1;
    }
}
