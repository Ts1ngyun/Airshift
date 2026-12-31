// Real airborne session from deployment through AA takeover, including
// occlusion and actual two-way damage. No external camera or player files.
#include "IcelandFixture.h"
#include "StrikePilot.h"
#include "Hangar.h"
#include <array>
#include <iostream>
#include <fstream>
#include <memory>
#include <stdexcept>
using namespace air;
namespace {
void require(bool ok,const std::string& text){if(!ok)throw std::runtime_error(text);}
using Kind=EventKind;
struct Trial {
    RangeSession g;
    MapLayoutPtr iceland;
    Options defaults;
    int visits=0,bursts=0,hot=0,hidden=0,hits=0,duels=0,losses=0;
    std::ofstream log;
    Trial(std::filesystem::path data,std::filesystem::path out){
        std::string why;
        if(!g.load(data,why))throw std::runtime_error(why);
        iceland=ice::fixture(data/"Maps/Iceland.airmap");
        hangar::firstFlight(defaults);defaults.course=Training::delivery;
        defaults.duration=0;defaults.volume=0;
        std::filesystem::create_directories(out);
        log.open(out/"counter.csv");
        log<<"map,terrain,manual,airframe,touch,activation,first_launch,blocked_steps,shots,hits,damage,player_shots,player_hits,airborne_hp,aa_hp,result\n";
    }
    void fly(bool ice,int site,bool manual,int craft){
        auto o=defaults;o.setAircraft(craft);o.training.location=site;o.training.manual=manual;
        o.training.airdrop=0;o.training.iceland=ice;o.secondary[craft]=secondaryCount(craft)-1;
        g.reset(o,ice?iceland:nullptr);
        const auto& d=g.drill;
        double touch=-1.,armed=-1.,launch=-1.,last=-1.,damage=0.;
        std::map<int,double> emitted;
        int occluded=0,impacts=0;
        exercise::StrikePilot guide{true,true};
        for(int k=0;k<120*44&&!g.finished();k++){
            Command c;
            if(craft==2){
                if(manual)c=guide.sample(g);
                if(!manual||(!d.landed&&site!=1)){
                    c.flight.brake=true;c.flight.pitch=0.;c.flight.yaw=0.;
                }
                const double support=site==0?d.pad.z+295.:d.start.z;
                c.flight.throttle=clamp(.18+.027*(support-g.jet.pos.z)-.06*g.jet.vel.z,-.72,1.);
                if(!manual||!d.landed||d.landingAge<.55)c.fire=false;
            }
            c.mark=manual&&k==10;
            g.step(c);
            if(d.landed&&touch<0.)touch=g.ord.time;
            if(d.dropArmed()&&armed<0.)armed=g.ord.time;
            const auto& list=g.traffic.targets;
            if(d.dropArmed()){
                require(d.leadMode==2&&d.weaponRack()&&list.size()==1,"crew or target missing");
                const auto dist=(d.dropMuzzle-g.jet.pos).length();
                const bool blocked=g.terrain.trace(d.dropMuzzle,g.jet.pos)+.01<dist;
                if(blocked){require(!d.dropClear,"fire through obstruction");++occluded;}
                require(d.gunPitch<=80.*rad+1.e-7,"gun elevation");
                require(d.weaponRack()->mag(Weapon::AA30).fired==d.counterShots,"rack count");
                if(d.weaponRack()->mag(Weapon::AA30).hot)++hot;
            }else require(d.counterShots==0&&d.landingAge<.5,"crew early");
            for(const auto& event:g.ord.events){
                if(!event.enemy)continue;
                require(d.dropArmed()&&event.owner==Unit::AA&&event.weapon==Weapon::AA30&&
                    event.source==list.front().id,"ghost source");
                if(event.kind==Kind::Launch){
                    require(d.dropClear&&event.zeroed&&event.time>=touch+.5-1.e-7,"invalid firing gate");
                    require((event.pos-d.dropMuzzle).length()<1.e-6&&emitted.emplace(event.id,event.time).second,
                        "duplicate or unmounted shot");
                    if(last>=0.)require(event.time-last>=d.weaponRack()->spec(Weapon::AA30).interval-dt-1.e-7,"rate");
                    if(launch<0.)launch=event.time;
                    last=event.time;
                }
                if(event.kind==Kind::Damage){
                    require(emitted.count(event.id)&&emitted.at(event.id)<event.time&&event.distance>0.&&event.amount>0.,"unfired or instant damage");
                    damage+=event.amount;++impacts;
                }
            }
            for(const auto& s:g.ord.shots)if(s.enemy)
                require(s.replica&&emitted.count(s.id)&&s.weapon==Weapon::AA30,"secondary collision or foreign shot");
            require(g.ord.alerts.empty(),"non-locking AA warning");
        }
        require(touch>0.&&std::abs(armed-touch-.5)<1.e-7,"not 60 ticks after landing");
        require(std::abs(touch-Drills::flight-(manual?11.*dt:3.))<1.e-7,"touchdown timing");
        require(int(emitted.size())==d.counterShots&&std::abs(damage-d.received)<1.e-6,"counter ledger");
        if(g.ord.hp<=0.&&g.damage.weapon==Weapon::AA30){
            require(d.result==Drills::Result::Lost&&impacts&&g.damage.source==Drills::vehicleId,"loss source");
            ++losses;
        }
        if(!ice&&site==1&&craft==2&&!manual)require(std::abs(launch-armed)<1.e-7&&impacts,"stationary approach");
        if(occluded)++hidden;
        if(d.counterShots)++bursts;
        if(impacts)++hits;
        if(g.ord.fired&&d.counterShots)++duels;
        ++visits;
        log<<(ice?"Iceland":"Airshift")<<','<<site<<','<<manual<<','<<craft<<','<<touch<<','<<armed<<','<<launch
           <<','<<occluded<<','<<d.counterShots<<','<<impacts<<','<<damage<<','<<g.ord.fired<<','<<g.ord.hits
           <<','<<g.ord.hp<<','<<g.traffic.targets.front().hp<<','<<int(d.result)<<std::endl;
    }
    void run(){
        for(bool ice:{false,true})for(int site:{0,1,2})for(bool manual:{false,true})for(int craft:{2,0})fly(ice,site,manual,craft);
        std::cout<<visits<<" drops, "<<bursts<<" engaged, "<<hits<<" damaging, "<<losses<<" AA kills, "
                 <<hidden<<" occluded flights, "<<duels<<" two-way fights, "<<hot<<" overheat ticks\n";
        require(log.good()&&visits==24&&hits>=3&&bursts>=6&&duels>=3&&losses&&hidden,"coverage");
    }
};
}
int main(int argc,char** argv){
    try{if(argc!=3)return 2;std::make_unique<Trial>(argv[1],argv[2])->run();}
    catch(const std::exception& e){std::cerr<<"FAIL DropCounter "<<e.what()<<'\n';return 1;}
}
