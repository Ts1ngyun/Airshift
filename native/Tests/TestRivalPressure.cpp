// Long turns caused two pilots to circle without a single shot. Exercise
// actual input axes and count accepted launches, not AI trigger requests.
// The player has unlimited health so that each run lasts 80 simulated seconds.
#include "DuelInputs.h"
#include "Hangar.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <memory>
namespace {
using namespace air;
using duel_input::human;
struct Match { int type,style,kind,entry; };
void run(RangeSession& g,const std::filesystem::path& data,const std::filesystem::path& out){
    std::string why;
    if(!g.load(data,why))throw std::runtime_error(why);
    std::filesystem::create_directories(out);
    std::ofstream table(out/"pressure.csv");
    table<<"opponent,style,motion,entry,primary,secondary,changes,longest_s,peak,close_s,damage_events\n";
    const Match trials[]={
        {0,1,6,4},{0,0,5,7},{0,0,6,6},{0,1,5,4},{0,0,2,4},{0,2,5,6},
        {0,1,6,3},{0,2,6,5},{0,2,7,1},
        {0,0,5,5},{0,0,2,7},{0,2,5,7},{0,1,5,6},
        {1,0,5,1},{1,1,5,1},{1,2,5,1},{1,2,2,1},
        {2,0,5,1},{2,1,5,1},{2,2,5,1},{2,2,2,1}
    };
    for(const auto& a:trials){
        Options o;hangar::firstFlight(o);o.course=3;o.volume=0;o.duration=0;
        o.setAircraft(0);o.opponent=a.type;o.enemyFire=true;o.rivalStyle=a.style;
        o.encounter=a.entry;o.rivalStore=a.entry%3;o.difficulty=1;
        g.reset(o);g.ord.durability(0);
        const int id=g.traffic.targets.at(0).id;
        const double height=g.jet.pos.z;
        double last=5.,longest=0.,near=0.,peak=0.;
        int mainShots=0,alt=0,swaps=0,damage=0;
        Weapon previous=Weapon::None;
        const auto check=[&](bool ok,const char* desc){
            if(!ok)throw std::runtime_error(std::string(desc)+" type/style/motion/entry "+
                std::to_string(a.type)+"/"+std::to_string(a.style)+"/"+std::to_string(a.kind)+"/"+std::to_string(a.entry));
        };
        for(int i=0;i<120*80;++i){
            const double sec=i*dt;
            Command c;c.flight=human(g,a.kind,a.entry%2?1:-1,height,sec);
            g.step(c);
            const auto& r=g.traffic.rivalPilot;
            const auto& t=g.traffic.targets.at(0);
            check(!g.finished()&&t.id==id&&t.hp>0.,"interrupted pass");
            const auto& mag=r.rack.at(0).mag(r.primary);
            peak=std::max(peak,mag.heat);
            check(!mag.hot&&peak<=.89-.05*a.style+1.e-6,"gun ran hot");
            const auto target=g.jet.pos-t.pos;
            const double d=target.length();
            if(d<400.)near+=dt;
            for(const auto& e:g.ord.events)if(e.enemy&&e.kind==EventKind::Damage&&e.amount>0.)++damage;
            for(const auto& e:g.ord.events)if(e.enemy&&e.kind==EventKind::Launch){
                check(e.source==id&&dot(t.rot.forward(),target)>0.,"wrong launch source or direction");
                check(e.weapon==r.primary||e.weapon==r.secondary,"extra weapon");
                if(e.weapon==Weapon::Infantry||e.weapon==Weapon::Vehicle)
                    check(d<=r.rack[0].spec(e.weapon).range+2.,"rocket out of range");
                if(previous!=Weapon::None&&previous!=e.weapon)++swaps;
                previous=e.weapon;
                if(e.weapon==r.primary)++mainShots;else ++alt;
                last=sec;
            }
            longest=std::max(longest,sec-last);
        }
        table<<a.type<<','<<a.style<<','<<a.kind<<','<<a.entry<<','<<mainShots<<','<<alt<<','<<swaps
             <<','<<longest<<','<<peak<<','<<near<<','<<damage<<std::endl;
        const auto& r=g.traffic.rivalPilot.review;
        check(mainShots==r.primaryShots&&alt==r.secondaryShots&&swaps==r.swaps&&
              !r.overheated&&std::abs(r.heat-peak)<1.e-6,"review disagrees with flight");
        check(mainShots>0&&longest<60.,"unproductive pursuit");
        if(a.type==0)check(longest<40.&&damage>0,"jet pursuit has no effective fire");
        if(a.type==1&&a.kind==5)check(near>1.&&alt>=2&&swaps>=3,"scout did not alternate");
        if(a.type==1&&near==0.)check(!alt,"distant scout wasted rockets");
        if(a.type==2)check(mainShots>=5&&mainShots>alt,"heavy ignored vehicle rockets");
    }
    if(!table)throw std::runtime_error("pressure.csv");
    std::cout<<"PASS 21 full 80 s pursuits with player axes, rack switching, gun cooling and verified review\n";
}
}
int main(int argc,char**argv){
    try{if(argc!=3)return 2;run(*std::make_unique<air::RangeSession>(),argv[1],argv[2]);}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
