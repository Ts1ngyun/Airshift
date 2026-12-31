// Optional desktop integration test. Uses the actual imported .airmap.
// The default portable suite intentionally has no dependency on external maps.
#include "MapReader.h"
#include "RangeSession.h"
#include "Hangar.h"
#include <map>
#include <set>
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace air;
static void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(int argc,char** argv){
  try{
    auto data=std::filesystem::path(argc>1?argv[1]:"Content/Flight");
    auto map=air_packs::doc::read(argc>2?std::filesystem::path(argv[2]):data/"Maps/SpaceCenter.airmap");
    auto game=std::make_unique<RangeSession>();auto& g=*game;
    std::string why;if(!g.load(data,why))throw std::runtime_error(why);
    Options o;hangar::firstFlight(o);o.course=Arcade::swarm;o.spaceSwarm=true;o.stingerFree=true;
    o.volume=0;o.setAircraft(1);
    int last=0;
    for(int k=0;k<4;k++){
        o.challengeTier=std::min(k,2);o.wavePace=k==3?180:100;g.reset(o,map);
        auto& land=g.terrain;auto& a=g.arcade;auto& people=g.traffic.targets;auto& ord=g.ord;
        check(a.scattered&&g.terrain.imported()&&a.unlimited,"map preset");
        check(int(people.size())==(k==3?66:12*(k+1)),"garrison");
        const auto p=g.jet.pos;
        check(std::abs(p.z-land.floor(p.x,p.y)-300.)<.00001,"start altitude");
        double space=1.e6,interval=50.,prev=0.;
        for(auto& t:people){
            check(t.kind==Unit::Infantry&&!land.insideBuilding(t.pos,.8)&&t.hp>0.,"infantry placement");
            check(std::abs(t.pos.z-land.floor(t.pos.x,t.pos.y)-1.49)<1.e-5,"surface");
            for(auto& b:people)if(t.id!=b.id)space=std::min(space,std::hypot(t.pos.x-b.pos.x,t.pos.y-b.pos.y));
        }
        check(space>=43.,"spacing");
        TerrainQuery world;
        world.floor=[&](double x,double y){return land.floor(x,y);};
        world.trace=[&](Vec3 a,Vec3 b){return land.trace(a,b);};
        ord.invulnerable=600.;
        std::map<int,double> fired;
        std::set<int> departed;
        int renew=0;
        for(int tick=0;tick<120*45;++tick){
            CombatInput cmd;cmd.craft=Unit::Scout;cmd.pos=p;cmd.mapRule=-1;cmd.protectedStart=tick<599;
            a.arm(land,o,ord,people,cmd);ord.step(cmd,people,world);a.advance(p,p,ord,people);
            if(tick<599)check(ord.shots.empty()&&ord.alerts.empty(),"spawn lock");
            int now=0;
            for(const auto& e:ord.events)if(e.kind==EventKind::Launch){
                check(!now++&&e.enemy&&e.weapon==Weapon::Stinger&&e.owner==Unit::Infantry,"staggered launch");
                const auto t=std::find_if(people.begin(),people.end(),[&](auto& b){return b.id==e.source;});
                check(t!=people.end()&&t->hp>0.&&fired.emplace(t->id,ord.time).second,"source");
                check(land.trace(t->pos,p)>=(p-t->pos).length()-.01,"blocked LOS");
                check(ord.waveSpec(e.weapon).withinDetection((t->pos-p).length2()),"detection distance");
                if(prev>0.)interval=std::min(interval,ord.time-prev);
                prev=ord.time;
            }
            for(const auto& b:people){
                const auto shot=fired.find(b.id);
                if(shot==fired.end())continue;
                const double since=ord.time-shot->second;
                if(since<5.-dt)check(b.hp>0.,"early despawn");
                if(since>5.+dt){check(b.hp<=0.,"late despawn");departed.insert(b.id);}
            }
        }
        for(auto [id,when]:fired)if(when<ord.time-7.){
            check(departed.contains(id)&&!g.actor(id),"slot recycling");++renew;
        }
        std::cout<<"tier "<<k<<" positions "<<people.size()<<" min metres "<<space<<" launches "<<fired.size()
                 <<" min gap "<<interval<<" s recycled "<<renew<<" incoming "<<a.peakIncoming<<std::endl;
        check(interval>=.87*a.rules.spacing*100./o.wavePace-dt&&renew>=6&&a.peakIncoming>0,"stream");
        check(a.launched==int(fired.size())&&a.launched>last,"escalation");last=a.launched;
    }
    o.spaceSwarm=false;g.reset(o,map);
    check(!g.arcade.scattered&&!g.terrain.imported(),"leave scattered preset");
    std::cout<<"PASS SpaceCenter\n";
  }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
