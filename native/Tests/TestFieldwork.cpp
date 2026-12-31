// Supplementary AS027 checks. Supply the project Content/Flight directory and
// an empty output directory. All state changes use Options, Pilot or Command.
#include "StrikePilot.h"
#include "Hangar.h"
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
#include <vector>

namespace {
using namespace air;
namespace fs=std::filesystem;
using E=EventKind;
using W=Weapon;
bool near(double a,double b,double eps=1e-6){return std::abs(a-b)<eps;}
double degrees(Vec3 v){return std::atan2(v.z,std::hypot(v.x,v.y))/rad;}
struct Check {
    RangeSession g;
    Options base;
    Pilot pilot;
    RawInput in;
    int checks=0;
    std::ofstream drive,angle,accuracy,ledger,drop,log;
    std::string phase;
    void require(bool ok,const std::string& name){
        ++checks;
        if(!ok)throw std::runtime_error(phase+" tick "+std::to_string(g.ticks)+" "+name);
    }
    void pass(const std::string& line){log<<"PASS "<<line<<std::endl;std::cout<<"PASS "<<line<<std::endl;}
    Check(const fs::path& data,const fs::path& out){
        fs::create_directories(out);require(fs::is_empty(out),"use an empty output directory");
        auto output=[&](auto& f,std::string file){
            f.open(out/file);
            require(bool(f),"output "+file);
            f<<std::fixed<<std::setprecision(8);
        };
        output(log,"checks.log");output(drive,"drive.csv");output(angle,"turret.csv");
        output(accuracy,"accuracy.csv");output(ledger,"shots.csv");output(drop,"landing.csv");
        drive<<"case,tick,time_s,key,gear,kph,rpm,signed_travel_m,hull_pitch_deg\n";
        angle<<"slot,yaw_deg,measured_yaw_deg,expected_lower_deg,gun_deg,camera_deg,model_deg,upper_deg\n";
        accuracy<<"AA_kph,accuracy_pct,seeds,shots,impacts,expired,damaging_hits,total_damage,damage_rate_pct,mean_min_centre_distance_m\n";
        ledger<<"scenario,location,manual,AA_kph,accuracy_pct,seed,shot_id,weapon,launch_s,resolution_s,resolution,travel_m,damage,hp_after,kill,min_centre_distance_m\n";
        drop<<"location,manual,release_s,landing_s,first_launch_s,first_hit_s,kill_s,shots,hits,damage,player_hp\n";
        std::string err;
        if(!g.load(data,err))throw std::runtime_error(err);
        require(pilot.load(data,{}),"keys.dat");hangar::firstFlight(pilot.opt);
        base=pilot.opt;base.duration=0;base.volume=0;
    }
    void resetAA(){
        auto o=base;o.course=Training::defence;o.training.aaHealth=o.training.heavyHealth=0;
        o.training.leadMode=0;
        g.reset(o);pilot.opt=g.opt;in={};
    }
    void step(){
        require(!g.finished(),"unexpected end");
        auto c=pilot.sampleTick(in,1,0,(g.ticks+1)*dt,0.,g.jet.pilot);
        in.consumed();g.step(c);
    }
    void gears(bool brake){
        phase=brake?"braking":"coasting";resetAA();
        const auto& d=g.drill;
        std::vector<int> changes;
        constexpr double up[]={0.,18.,28.,38.,50.},down[]={0.,0.,14.,22.,35.,42.};
        const int reverse=brake?1080:1660;
        double brakeMetres=0.,forwardStop=0.,reverseStart=0.,reverseBrake=0.,reverseStop=0.;
        double speedLimit=0.,reverseLimit=0.;
        for(int i=0;i<reverse+1110;++i){
            const bool w=i<780,s=i>=reverse&&i<reverse+840,space=(!w&&i<reverse&&brake)||i>=reverse+840;
            in.key('W',w);in.key('S',s);in.key(32,space);
            auto old=d.gear;
            const double last=d.driveSpeed*3.6,roll=d.rollDistance;
            if(i==780)brakeMetres=roll;
            if(i==reverse)reverseStart=roll;
            if(i==reverse+840)reverseBrake=roll;
            step();
            const double kph=d.driveSpeed*3.6;
            speedLimit=std::max(speedLimit,kph);reverseLimit=std::min(reverseLimit,kph);
            require(g.last.flight.throttle==int(w)-int(s)&&g.last.flight.brake==space,"key mapping");
            require(kph<=70.00001&&kph>=-28.08001&&g.jet.rpm<=4000.00001&&g.jet.rpm>=809.999,"speed or RPM");
            require(near(d.rollDistance-roll,d.driveSpeed*dt),"wheel distance");
            if(space)require(std::abs(kph)<=std::abs(last)+1.e-7&&last*kph>=0.,"brake overshoot");
            if(old!=d.gear){
                changes.push_back(d.gear);
                if(d.gear>=2&&old<d.gear)require(last<up[old]&&kph>=up[old],"upshift");
                if(old>=2&&old>d.gear)require(last>=down[old]&&kph<down[old],"downshift");
            }
            if(i>780&&i<reverse&&kph==0.&&!forwardStop)forwardStop=d.rollDistance;
            if(i>=reverse+840&&kph==0.&&!reverseStop)reverseStop=d.rollDistance;
            if(i==reverse-1)require(near(kph,0.)&&d.gear==0&&near(d.rollDistance,forwardStop),"neutral hold");
            drive<<phase<<','<<g.ticks<<','<<g.ord.time<<','<<(w?"W":s?"S":space?"Space":"coast")<<','
                 <<d.gear<<','<<kph<<','<<g.jet.rpm<<','<<d.rollDistance<<','<<d.hullPitch/rad<<'\n';
        }
        require(changes==std::vector<int>{1,2,3,4,5,4,3,2,1,0,-1,0},"gear order");
        require(near(speedLimit,70.)&&near(reverseLimit,-28.08),"forward / reverse speed envelope");
        require(near(d.rollDistance,reverseStop)&&near(d.driveSpeed,0.)&&d.gear==0&&reverseStart>reverseBrake&&reverseBrake>reverseStop,"reverse braking");
        require(brake?forwardStop-brakeMetres<18.:forwardStop-brakeMetres>55.,"coast and brake distinction");
        pass(phase+" 1-2-3-4-5-4-3-2-1-N-R-N, 70.00 / -28.08 km/h, stop from 70 "+
             std::to_string(forwardStop-brakeMetres)+" m, reverse brake "+std::to_string(reverseBrake-reverseStop)+" m");
    }
    void turret(){
        phase="turret";
        const double samples[]={-180,-160,-135,-112.5,-90,-55,-20,-10,0,10,20,55,90,112.5,135,160,180};
        for(int slot:{1,2}){
            resetAA();in.key('0'+slot,true);step();in.key('0'+slot,false);
            require(g.selected()==(slot==1?W::AA30:W::AAPair),"slot");
            const auto& d=g.drill;
            for(double yaw:samples){
                const double a=std::abs(yaw);
                const double floor=a>=135||a<=20?-10.:a<=90?-10.-15.*(a-20.)/70.:-25.+15.*(a-90.)/45.;
                const double gain=.108*g.opt.training.sensitivity*.01;
                const double sign=g.jet.cfg.invertY?1.:-1.;
                for(int i=0;i<680;++i){
                    double error=std::remainder(yaw-d.demandYaw/rad,360.);
                    in.move(clamp(error/gain,-16.,16.),-sign*14.);
                    step();
                    if(i>40&&near(std::remainder(yaw-d.gunYaw/rad,360.),0.,1e-7)&&near(d.gunPitch/rad,floor,1e-7))break;
                }
                const double pitch=d.gunPitch/rad,measured=d.gunYaw/rad;
                const auto c=g.camera();
                const double sight=degrees(c.aimDir),model=g.animation(c,1.).pitch/rad;
                require(near(std::remainder(yaw-measured,360.),0.)&&near(d.hullPitch,0.)&&near(d.hullBank,0.),"azimuth and level hull");
                require(near(pitch,floor)&&near(model,floor)&&near(sight,floor),"mechanical depression / model / bore");
                for(int i=0;i<380;++i){
                    in.move(0.,sign*14.);step();
                    if(near(d.gunPitch/rad,80.,1e-7))break;
                }
                require(near(d.gunPitch/rad,80.)&&near(degrees(g.camera().aimDir),80.),"upper stop");
                angle<<slot<<','<<yaw<<','<<measured<<','<<floor<<','<<pitch<<','<<sight<<','<<model<<','<<d.gunPitch/rad<<'\n';
            }
        }
        pass("34 gun and missile orientations, -10 / -17.5 / -25 degrees and +80 degrees with model and sight");
    }
    struct Round {
        CombatEvent start{},end{};
        Vec3 previous{};
        double amount=0.,remaining=0.,closest=1e12;
        bool resolved=false,killed=false;
        explicit Round(const CombatEvent& e):start(e),previous(e.pos){}
        void segment(Vec3 pos,Vec3 oldCentre,Vec3 newCentre){
            const auto a=previous-oldCentre,b=pos-newCentre,d=b-a;
            const double closestT=clamp(-dot(a,d)/std::max(1.e-12,d.length2()),0.,1.);
            closest=std::min(closest,(a+d*closestT).length());
            previous=pos;
        }
    };
    using Rounds=std::map<int,Round>;
    void shotRow(const Round& r,int site,int manual,int speed,int pct,int seed){
        const auto& a=r.start;const auto& b=r.end;
        ledger<<(a.enemy?"return":"landed")<<','<<site<<','<<manual<<','<<speed<<','<<pct<<','<<seed<<','<<a.id<<','
              <<weaponName(a.weapon)<<','<<a.time<<','<<b.time<<','
              <<(b.kind==E::Impact?"impact":b.kind==E::Hit?"hit":"expire")<<','<<b.distance<<','<<r.amount<<','
              <<r.remaining<<','<<r.killed<<','<<r.closest<<'\n';
    }
    void returns(){
        phase="return fire";
        int allShots=0,allImpacts=0,allExpired=0,allDamaging=0;
        for(int speed:{0,35,85}){
            int low=0,normal=0,high=0;
            for(int pct:{-1,0,10,25,50,55,75,90,100}){
                int launched=0,impacts=0,expired=0,damaging=0;
                double damage=0.,mean=0.;
                for(int seed=213;seed<225;++seed){
                    auto o=base;o.course=Training::strike;o.setAircraft(2);o.seed=seed;
                    auto& t=o.training;t.target=0;t.moving=speed>0;t.speed=std::max(5,speed);
                    t.returnFire=pct>=0;t.accuracy=std::max(0,pct);
                    g.reset(o);
                    Rounds shots;double received=0.;
                    for(int i=0;i<900&&!g.finished();++i){
                        const auto previous=g.jet.pos;
                        const auto before=g.ord.hp;
                        double lost=0.;
                        g.step({});
                        require(g.ord.alerts.empty()&&!g.ord.fired,"extra threat or player launch");
                        for(const auto& e:g.ord.events){
                            if(e.kind!=E::Launch&&e.kind!=E::Expire&&e.kind!=E::Impact&&e.kind!=E::Damage)continue;
                            require(e.enemy&&e.weapon==W::AA30&&e.owner==Unit::AA&&e.source==Drills::vehicleId,"source or weapon");
                            if(e.kind==E::Launch){
                                require(e.time>=3.-1e-6&&e.time==g.ord.time&&g.opt.training.returnFire,"early or disabled launch");
                                require(shots.try_emplace(e.id,e).second,"duplicate ID");++launched;continue;
                            }
                            require(shots.contains(e.id),"missing launch");
                            auto& r=shots.at(e.id);
                            require(e.time>r.start.time&&e.distance>0.&&e.distance<=g.ord.spec(W::AA30).range+.0001,"trajectory range");
                            if(e.kind==E::Damage){
                                require(pct>0&&e.victim==Unit::Heavy&&r.resolved&&r.end.kind==E::Impact&&
                                        near(r.end.time,e.time)&&near(r.end.distance,e.distance)&&
                                        (r.end.pos-e.pos).length()<1.e-7&&e.amount>0.&&r.amount==0.,"damage / impact mismatch");
                                r.amount=e.amount;r.remaining=e.remaining;
                                lost+=e.amount;++damaging;
                            }else{
                                require(!r.resolved,"duplicate terminal event");
                                r.resolved=true;r.end=e;r.remaining=g.ord.hp;
                                r.segment(e.pos,previous,g.jet.pos);
                                if(e.kind==E::Impact)++impacts;else ++expired;
                            }
                        }
                        for(const auto& s:g.ord.shots){
                            require(s.enemy&&s.rangeCannon&&s.practiceOnly==(pct==0)&&shots.contains(s.id)&&!shots.at(s.id).resolved,"live projectile");
                            shots.at(s.id).segment(s.pos,previous,g.jet.pos);
                        }
                        require(near(before-lost,g.ord.hp),"health mismatch");
                        received+=lost;
                        if(shots.size()==8&&t.returnFire){
                            t.returnFire=false;
                            const auto tick=g.ticks;g.configure(o);
                            require(g.ticks==tick&&!g.opt.training.returnFire,"live toggle reset");
                        }
                        if(shots.size()==8&&g.ord.shots.empty())break;
                    }
                    require(shots.size()==(pct<0?0:8)&&g.alive()&&g.ord.shots.empty(),"volley length");
                    require(near(g.drill.received,received)&&near(g.ord.hp,100.-received),"round reconciliation");
                    for(auto& [id,r]:shots){
                        require(r.resolved&&r.closest<1000.&&r.end.id==id,"unresolved projectile");
                        mean+=r.closest;shotRow(r,-1,-1,speed,pct,seed);
                    }
                    damage+=received;
                }
                require(launched==impacts+expired&&damaging<=impacts&&(pct>0||damage==0.),"return-fire accounting");
                if(pct==0)low=damaging;
                if(pct==55)normal=damaging;
                if(pct==100)high=damaging;
                accuracy<<speed<<','<<pct<<",12,"<<launched<<','<<impacts<<','<<expired<<','<<damaging<<','<<damage<<','
                        <<(launched?100.*damaging/launched:0.)<<','<<(launched?mean/launched:0.)<<'\n';
                allShots+=launched;allImpacts+=impacts;allExpired+=expired;allDamaging+=damaging;
            }
            require(low==0&&normal>0&&high>normal&&high<96,"accuracy response");
            pass(std::to_string(speed)+" km/h, damaging rounds per 96 at 0 / 55 / 100 percent "+
                 std::to_string(low)+" / "+std::to_string(normal)+" / "+std::to_string(high));
        }
        pass(std::to_string(allShots)+" AA30 rounds, "+std::to_string(allImpacts)+" impacts, "+
             std::to_string(allExpired)+" expirations, "+std::to_string(allDamaging)+" damaging shots, no unresolved IDs");
    }
    void landing(int site,bool manual){
        phase="landing "+std::to_string(site)+(manual?" manual":" auto");
        auto o=base;o.course=Training::delivery;o.setAircraft(2);
        // Preserve the six original, unopposed touchdown firing ledgers
        // for old replays. TestDropCounter runs the same sites with live AA.
        // These flags are nested when Tape::load reads a v9 recording.
        o.legacy211=o.legacy212=o.legacy213=true;
        o.training.airdrop=0;o.training.location=site;o.training.manual=manual;
        o.secondary[2]=site==0?0:secondaryCount(2)-1;
        g.reset(o);
        exercise::StrikePilot guide{true,true};
        double release=0.,land=0.,fire=0.,hit=0.,kill=0.,damage=0.;
        Rounds shots;
        int hits=0;
        const auto& d=g.drill;
        while(!g.finished()&&g.ticks<120*48){
            if(site==0&&shots.size()>=2)guide.missile=false;
            auto c=guide.sample(g);
            c.mark=manual&&g.ticks==10;
            if((site==0||site==2)&&g.ord.time<14.){
                c.flight.brake=true;c.flight.pitch=0.;c.flight.yaw=0.;
            }
            if(site==0){
                // Hold at the cave until delivery, then dive and switch weapons
                // after two launches. Only normal stick and trigger values.
                c.flight.throttle=clamp(.17+.027*(d.start.z-308.-g.jet.pos.z)-.06*g.jet.vel.z,-.72,1.);
                if(d.landed&&g.ord.time>14.){
                    const auto local=g.jet.rot.conj().rotate(d.focus-g.camera().aimOrigin);
                    const double error=std::atan2(local.z,std::hypot(local.x,local.y))+.029;
                    if(std::abs(error)<.035)c.fire=true;
                    c.flight.pitch=clamp(c.flight.pitch+.0125,-1.,1.);
                }
            }
            if(!d.landed||g.ord.time+1.e-7<14.5||(site==0&&shots.size()>=15))c.fire=false;
            const auto prev=d.focus;
            const double hp=g.traffic.targets.empty()?100.:g.traffic.targets.front().hp;
            g.step(c);
            if(!d.released){require(g.traffic.targets.empty()&&!g.ord.fired,"early ordnance or delivery");continue;}
            if(!release)release=g.ord.time;
            require(g.traffic.targets.size()==1&&g.traffic.targets.front().kind==Unit::AA,"wrong delivery");
            const auto& t=g.traffic.targets.front();
            if(d.landed&&!land){
                land=g.ord.time;
                require(!g.finished()&&t.hp==100.&&!g.ord.fired&&near(land-release,11.5),"touchdown rule");
            }
            if(d.landed)require(!t.vel.length2()&&!d.canopy&&!d.braking&&
                   (t.pos-(d.pad+Vec3{0,0,4})).length()<1.e-6,"unstable landed AA");
            double tickDamage=0.;
            for(const auto& e:g.ord.events){
                require(!e.enemy&&e.kind!=E::Damage&&e.kind!=E::Death,"unexpected incoming fire or crash");
                if(e.kind!=E::Launch&&e.kind!=E::Hit&&e.kind!=E::Kill&&e.kind!=E::Expire&&e.kind!=E::Impact)continue;
                require(land&&e.time>land&&e.owner==Unit::Heavy,"early shot or shooter");
                if(e.kind==E::Launch){
                    require(g.last.fire&&g.selected()==e.weapon&&shots.try_emplace(e.id,e).second,"uncommanded or duplicated launch");
                    if(!fire)fire=e.time;
                    continue;
                }
                require(shots.contains(e.id),"missing launch");
                auto& r=shots.at(e.id);
                require(e.time>r.start.time&&e.distance>0&&e.weapon==r.start.weapon,"distance or weapon mismatch");
                if(e.kind==E::Kill){
                    require(r.resolved&&r.end.kind==E::Hit&&near(r.end.time,e.time)&&near(e.amount,r.amount)&&
                            !r.killed&&e.remaining==0.&&e.target==t.id&&e.victim==Unit::AA,"unpaired kill");
                    r.killed=true;kill=e.time;
                    continue;
                }
                require(!r.resolved,"duplicate hit or termination");
                r.resolved=true;r.end=e;r.remaining=t.hp;r.segment(e.pos,prev,t.pos);
                if(e.kind==E::Hit){
                    require(e.target==t.id&&e.victim==Unit::AA&&e.amount>0.,"victim or damage");
                    r.amount=e.amount;r.remaining=e.remaining;tickDamage+=e.amount;
                    if(!hit)hit=e.time;
                    ++hits;
                }
            }
            for(const auto& s:g.ord.shots){
                require(!s.enemy&&shots.contains(s.id)&&!shots.at(s.id).resolved,"untracked projectile");
                shots.at(s.id).segment(s.pos,prev,t.pos);
            }
            require(near(hp-tickDamage,t.hp),"target health mismatch");
            damage+=tickDamage;
        }
        require(near(release,manual?11.*dt:3.)&&fire>land&&hit>fire&&kill>=hit&&d.targets==1&&
                g.finished()&&g.alive()&&g.passed&&d.result==Drills::Result::Intercept,"landing / intercept times");
        require(near(damage,100.)&&near(d.dealt,damage)&&hits==g.ord.hits&&int(shots.size())==g.ord.fired,"outgoing damage");
        for(const auto& [id,r]:shots){
            require(r.resolved&&r.end.id==id,"unresolved outgoing projectile "+std::to_string(id));
            shotRow(r,site,manual,-1,-1,o.seed);
        }
        drop<<site<<','<<manual<<','<<release<<','<<land<<','<<fire<<','<<hit<<','<<kill<<','<<shots.size()<<','<<hits<<','<<damage<<','<<g.ord.hp<<'\n';
        pass(phase+" landed "+std::to_string(land)+" fired "+std::to_string(fire)+" killed "+std::to_string(kill)+
             " hits "+std::to_string(hits)+"/"+std::to_string(shots.size()));
    }
    void run(){
        gears(true);gears(false);turret();returns();
        for(int site:{0,1,2})for(bool manual:{false,true})landing(site,manual);
        require(log&&drive&&angle&&accuracy&&ledger&&drop,"report streams");
        pass(std::to_string(checks)+" checks");
    }
};
}
int main(int argc,char** argv){
    if(argc!=3){std::cerr<<"usage: Fieldwork Content/Flight new-output-directory\n";return 2;}
    try{
        std::make_unique<Check>(argv[1],argv[2])->run();
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
