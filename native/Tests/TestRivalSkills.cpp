// Stationary two-rack exercise. The shooter has to acquire and launch a
// real round. Neither the defender's sensor nor its recovery is stubbed.
#include "RangeSession.h"
#include "Hangar.h"
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace air;
namespace {
void check(bool value,const char* note){if(!value)throw std::runtime_error(note);}
void duel(RangeSession& g,int kind,Weapon weapon,bool allow,int rules=-1,bool toggle=false){
    Options o;hangar::firstFlight(o);
    o.course=3;o.setAircraft(0);o.opponent=kind;o.enemyFire=false;o.defense=allow;o.duration=0;
    o.volume=0;o.rivalStyle=2;o.skillMap=rules;
    if(toggle)o.defense=!allow;
    g.reset(o);g.step({});
    if(toggle){
        const auto id=g.traffic.rivalPilot.source;
        o.defense=allow;o.difficulty=0;g.configure(o);g.step({});
        check(id==g.traffic.rivalPilot.source&&g.traffic.rivalPilot.age>dt&&g.traffic.rivalPilot.skill==0,"live rival settings");
    }
    auto& pilot=g.traffic.rivalPilot;
    const auto& target=g.traffic.targets.front();
    check(pilot.thinking&&pilot.body.loaded()&&pilot.rack.size()==1,"pilot not armed");
    auto& victim=g.traffic.targets.front();
    auto& rack=pilot.rack.front();
    auto& host=g.ord;
    CombatInput in;
    in.pos=target.pos-Vec3{380.,0.,0.};
    in.craft=Unit::Jet;in.weapon=weapon;in.mapRule=rules;
    bool fired=false,captured=false,flared=false,drift=false,reacquire=false;
    double launchTime=-1.,flareTime=-1.;
    auto tick=[&](){
        pilot.age+=dt;
        in.rivalTrigger=[&](Ordnance& player,const TerrainQuery& world){
            pilot.fire(player,world,victim,in,false);
        };
        host.step(in,g.traffic.targets);
        check(!host.flareLeft&&!host.repairCool,"enemy skill consumed player's charge");
        for(const auto& e:host.events){
            if(!e.enemy&&e.kind==EventKind::Launch){launchTime=host.time;fired=true;}
            if(e.enemy&&e.kind==EventKind::Flare){
                check(e.source==victim.id&&fired&&allow,"wrong emitter");
                check(!flared&&host.time-launchTime>.09,"instant or repeated decoy");
                if(weapon==Weapon::JetRadar)check(captured,"decoy during quiet radar search");
                flared=true;flareTime=host.time;
            }
        }
        for(const auto& shot:host.shots)if(!shot.enemy){
            if(shot.captured)captured=true;
            if(shot.diverted){
                check(!shot.target&&shot.passed,"lost-lock round reattached");
                if(shot.bendAge>=.089){
                    check(dot(shot.dir,shot.bendTo)>.99999,"deflection still turning");
                    drift=true;
                }
            }
        }
        if(flared&&victim.flareTime>dt)check(!host.lock&&!host.lockId,"reacquire during X");
        if(flared&&host.lock>0.&&host.time-flareTime>rack.flareSpan-.1)reacquire=true;
    };
    for(int i=0;i<150;++i)tick();
    check(!pilot.plan.flares,"mere lock consumed decoy");
    if(weapon==Weapon::JetAir)check(host.lock==1.,"no initial lock");
    in.fire=true;tick();in.fire=false;
    check(fired,"test shot not released");
    for(int i=0;i<(rules==601?1680:960);++i){
        if(flared)in.weapon=Weapon::JetAir;
        tick();
    }
    if(!allow||weapon==Weapon::Rocket70){
        check(!flared&&!drift&&!pilot.plan.flares,"unexpected countermeasure");return;
    }
    check(flared&&reacquire&&drift&&pilot.plan.flares==1&&rack.flareCool>0.,"countermeasure cycle");
    if(rules==601)check(rack.flareSpan==10.&&rack.flarePeriod==40.,"custom flare table ignored");
    check(victim.hp>60.,"unexpected damage from deflected round");
    victim.hp=58.;
    tick();check(rack.repairLeft==0.,"panic repair on hit");
    for(int i=0;i<97;++i)tick();
    check(pilot.plan.repairs==1&&rack.repairLeft>0.&&victim.hp>58.,"no repair when safe");
    if(rules==957)check(rack.repairSpan==12.&&rack.repairPeriod==20.,"custom repair table ignored");
    victim.hp-=11.;
    const double partial=victim.hp;
    tick();
    check(!rack.repairLeft&&rack.repairCool>0.&&std::abs(victim.hp-partial)<1.e-6,"enemy G not interrupted");
    for(int i=0;i<480;++i)tick();
    check(std::abs(victim.hp-partial)<1.e-6,"recovery during cooldown before 30 seconds");
    std::cout<<kind<<" / "<<int(weapon)<<" launch "<<launchTime<<" flare "<<flareTime
             <<" partial "<<victim.hp<<" active "<<rack.repairLeft<<" cooldown "<<rack.repairCool<<'\n';
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    auto g=std::make_unique<RangeSession>();
    std::string error;if(!g->load(argv[1],error))throw std::runtime_error(error);
    for(int kind=0;kind<3;++kind){
        duel(*g,kind,Weapon::JetAir,true);
        duel(*g,kind,Weapon::JetRadar,true);
        duel(*g,kind,Weapon::Rocket70,true);
        duel(*g,kind,Weapon::JetAir,false);
    }
    duel(*g,0,Weapon::JetAir,true,601,true);
    duel(*g,1,Weapon::JetAir,true,957);
    duel(*g,2,Weapon::JetAir,false,-1,true);
    std::cout<<"PASS RivalSkills\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
