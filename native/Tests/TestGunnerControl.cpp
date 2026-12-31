// Full gunner exercise. No forced velocities, gun vectors or injected damage.
#include "RangeSession.h"
#include "Hangar.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <memory>
namespace {
using namespace air;
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
void checkGunner(RangeSession& g,const std::filesystem::path& data,const std::filesystem::path& out){
    std::string err;
    check(g.load(data,err),err.c_str());
    std::filesystem::create_directories(out);
    std::ofstream trace(out/"control.csv");
    trace<<"pattern,missile,t,x,y,position,site_gap,travel,gap,level,wire,rocket,dealt,received,fired,proShots,proHits,heat\n";
    Options base;hangar::firstFlight(base);base.volume=0;base.course=Training::defence;
    check(base.training.gun==1&&loadout(base,false)==Weapon::AA30,"30 mm default");
    base.training.aaHealth=base.training.heavyHealth=0;
    for(int pattern:{2,1,0})for(int missile:{0,1}){
        auto opt=base;auto& a=opt.training;a.choosePattern(pattern);a.missile=missile;a.chooseSight(3);
        std::stringstream buf;opt.write(buf);Options again;
        check(again.read(buf)&&again.training==a,"auto choices round trip");
        g.reset(again);const auto& d=g.drill;
        check(d.autopilot&&d.leadMode==2&&d.standoff==(pattern==2),"control setup");
        int holds=0,hot=0,pairs=0,radars=0,coasting=0,breaks=0;
        double minLevel=1e6,maxLevel=0,minGap=1e6,maxGap=0,peakSpeed=0,slide=0;
        for(int tick=0;tick<120*76;++tick){
            const int before=d.damageTicks;
            g.step({});
            if(pattern==2){
                if(before!=d.damageTicks)check(d.pressure>.95,"no break on hit with unlimited health");
                if(d.manoeuvre==AttackRoute::Move::Counter)++breaks;
            }
            const auto& enemy=g.traffic.targets.front();
            auto ray=enemy.pos-g.jet.pos;
            double gap=ray.length();
            minGap=std::min(minGap,gap);maxGap=std::max(maxGap,gap);
            minLevel=std::min(minLevel,d.level);maxLevel=std::max(maxLevel,d.level);
            slide=std::max(slide,std::abs(cross(ray.unit(),enemy.vel).z));
            peakSpeed=std::max(peakSpeed,std::abs(d.driveSpeed));
            holds+=d.crew==Drills::Crew::Hold;coasting+=d.holdFire;
            for(const auto& e:g.ord.events)if(!e.enemy){
                hot+=e.kind==EventKind::Hot;
                pairs+=e.kind==EventKind::Launch&&e.weapon==Weapon::AAPair;
                radars+=e.kind==EventKind::Launch&&e.weapon==Weapon::AARadar;
            }
            if(tick%30==0)trace<<pattern<<','<<missile<<','<<g.ord.time<<','<<g.jet.pos.x<<','<<g.jet.pos.y<<','<<d.positionChoice<<','
                <<(d.crewGoal-g.jet.pos).length()<<','<<d.crewTravel<<','<<gap<<','<<d.level<<','<<d.wireShots<<','<<d.rocketShots<<','
                <<d.dealt<<','<<d.received<<','<<g.ord.fired<<','<<d.proShots<<','<<d.proHits<<','<<g.ord.mag(Weapon::AA30).heat<<'\n';
        }
        std::cout<<pattern<<" / "<<missile<<" range "<<minGap<<".."<<maxGap<<" level "<<minLevel<<".."<<maxLevel
          <<" travel "<<d.crewTravel<<" speed "<<peakSpeed<<" sites "<<d.positions<<" hold "<<holds/120.
          <<" Pro "<<d.proHits<<"/"<<d.proShots<<" dealt "<<d.dealt<<" received "<<d.received
          <<" hot "<<hot<<" cool "<<coasting/120.<<" wire "<<d.wireShots<<" rocket "<<d.rocketShots
          <<" pair "<<pairs<<" radar "<<radars<<" reactions "<<d.hitReactions<<" moving "<<breaks*dt<<std::endl;
        check(g.alive()&&!g.finished()&&d.dealt>0.&&d.proHits>0,"autonomous gunner did not engage");
        check(peakSpeed>2.&&d.crewTravel>15.&&d.positions>=2,"not selecting and driving to sites");
        check(!hot,"overheating when under automatic control");
        if(pattern==2){
            check(minGap>=800.&&maxGap<=900.&&minLevel>=400.&&maxLevel<=600.,"standoff bounds");
            check(slide>16.&&maxLevel-minLevel>100.&&maxGap-minGap>26.,"standoff is static");
            check(d.wireShots>=2&&!d.rocketShots&&!pairs,"standoff armament");
            check(d.hitReactions>3&&d.hitReactions<d.damageTicks&&breaks>120*5,"no sustained evasive decisions");
        }
        Command key;key.flight.mode=true;g.step(key);check(!d.autopilot&&d.leadMode==2,"take manual control");
        g.step(key);check(!d.autopilot,"repeat mode edge");
        g.step({});g.step(key);check(d.autopilot&&d.leadMode==2,"resume automatic");
    }
    check(bool(trace),"write control track");
}
}
int main(int argc,char** argv){
    try{
        if(argc!=3)return 2;
        checkGunner(*std::make_unique<air::RangeSession>(),argv[1],argv[2]);
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
