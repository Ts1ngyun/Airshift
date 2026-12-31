// Actual flight controls cover the Pro knee at 60% HP and moving gunnery.
// A shot still in flight at the end is not scored as a hit or a miss.
#include "TurretGuide.h"
#include "Hangar.h"
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <set>
#include <stdexcept>
namespace {
using namespace air;
using E=EventKind;
void expect(bool b,const char* why){if(!b)throw std::runtime_error(why);}
}
int main(int argc,char** argv){
    try{
        namespace fs=std::filesystem;
        expect(argc==3,"arguments");fs::create_directories(argv[2]);
        std::ofstream shots(fs::path(argv[2])/"transitions.csv");
        std::ofstream summary(fs::path(argv[2])/"summary.csv");
        shots<<"driving,gun,aa_hp,heavy_hp,evasive,seconds,event,shot,hp,phase,travel_m,pre_withdraw\n";
        summary<<"driving,gun,aa_hp,heavy_hp,evasive,seconds,aligned,hit,miss,open,transition_hits,withdrawals,result\n";
        RangeSession g;std::string error;expect(g.load(argv[1],error),"load");
        int failed=0,crossed=0,scored=0,deaths=0,defended=0,cases=0;
        for(int move=0;move<4;++move)for(int gun:{0,1})for(int enemy:{25,50,75,100,125,150,200,0}){
            Options o;hangar::firstFlight(o);o.course=Training::defence;o.volume=0;
            auto& p=o.training;p.leadMode=2;p.gun=gun;p.evasive=move!=3;
            p.aaHealth=move==0?100:move==3?150:0;p.heavyHealth=enemy;
            g.reset(o);
            ++cases;
            auto& d=g.drill;auto& t=g.traffic.targets.front();
            int hits=0,misses=0,atChange=0;
            std::set<int> before,pending;
            const auto prefix=[&](std::ostream& out){
                out<<move<<','<<(gun?30:20)<<','<<p.aaHealth<<','<<enemy<<','<<p.evasive<<','<<g.ord.time<<',';
            };
            for(int i=0;i<120*29&&!g.finished();++i){
                auto input=exercise::track(g,i<120*27);
                if(move==1){input.flight.throttle=i<120*9?.38:0.;input.flight.yaw=i<120*6?.48:0.;}
                if(move==2){input.flight.throttle=.48;input.flight.yaw=.83;}
                g.step(input);
                for(const auto& e:g.ord.events){
                    if(e.enemy||!e.zeroed)continue;
                    if(e.kind==E::Launch){
                        pending.insert(e.id);if(!d.withdrawals)before.insert(e.id);
                    }else if(e.kind==E::Hit||e.kind==E::Impact||e.kind==E::Expire){
                        expect(pending.erase(e.id)==1,"non-unique resolved shell");
                        if(e.kind==E::Hit){
                            ++hits;if(before.contains(e.id)&&d.withdrawals>0)++atChange;
                        }else ++misses;
                    }else continue;
                    prefix(shots);shots<<(e.kind==E::Launch?"launch":e.kind==E::Hit?"hit":e.kind==E::Impact?"impact":"expired")
                    <<','<<e.id<<','<<t.hp<<','<<int(d.phase)<<','<<e.distance<<','<<before.contains(e.id)<<'\n';
                }
            }
            expect(d.proHits==hits&&d.proShots==int(pending.size())+misses+hits,"assist ledger");
            expect(hits>0,"no hits in scenario");
            defended+=d.won();deaths+=!g.alive();
            scored+=hits;failed+=misses;crossed+=atChange;
            prefix(summary);summary<<d.proShots<<','<<hits<<','<<misses<<','<<pending.size()<<','<<atChange<<','<<
                d.withdrawals<<','<<int(d.result)<<'\n';
            if(misses){prefix(std::cerr);std::cerr<<" misses="<<misses<<", hits="<<hits<<'\n';}
        }
        std::cout<<"Pro tests "<<cases<<" resolved hits="<<scored<<" misses="<<failed
                 <<" through withdrawal="<<crossed<<" defended="<<defended<<" lost="<<deaths<<std::endl;
        expect(shots&&summary,"csv");
        expect(crossed>0&&defended>0&&scored>100,"insufficient branch coverage");
        expect(!failed,"predicted shell missed");
    }catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
}
