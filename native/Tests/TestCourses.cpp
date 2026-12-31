// Launch all 36 default challenges with the normal input and collision path.
#include "ArcadeChecks.h"
#include "Courses.h"
#include "Hangar.h"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <filesystem>

namespace {
using namespace air;
namespace fs=std::filesystem;
void verify(bool ok,int line){if(!ok)throw std::runtime_error("check at "+std::to_string(line));}
#define CHECK(x) verify(bool(x),__LINE__)
void run(const fs::path& data,const fs::path& out){
    fs::create_directories(out);
    RangeSession game;Pilot p;std::string error;
    CHECK(game.load(data,error)&&p.load(data,{}));
    hangar::firstFlight(p.opt);
    std::ofstream csv(out/"courses.csv");
    csv<<"mode,tier,craft,title,cleared,total,centres,max_chain,seconds,limit,penalty,gun_shots,gun_hits,missiles,evaded,lowest_agl,starting_agl,hp,points,stars,passed\n";
    std::ofstream gates(out/"gates.csv");
    gates<<"mode,tier,craft,gate,x,y,altitude,crossed_at,side,up,radius,result\n";
    int runs=0;
    for(int mode=5;mode<=7;++mode)for(int k=0;k<3;++k)for(int plane=0;plane<4;++plane){
        auto opt=p.opt;opt.setAircraft(plane);opt.effects=false;opt.course=mode;opt.challengeTier=k;
        opt.stingerFree=false;game.reset(opt);
        const auto& a=game.arcade;
        const auto& j=game.jet;
        double low=game.agl,entry=low;
        std::cout<<"course "<<mode<<'/'<<k<<'/'<<plane<<' '<<Arcade::routeName(mode,k)<<": "<<std::flush;
        if(mode==5)CHECK(std::abs(entry-300.)<.001);
        else {
            const auto plan=courses::get(mode,k);
            CHECK(int(plan.path.size())==a.rules.rings&&a.rules.rings<=Arcade::maxGates);
            double upper=-1.e9,lower=1.e9;
            int turns=0;
            for(int i=0;i<a.rules.rings;++i){
                const auto& gate=a.gates[i];
                upper=std::max(upper,gate.centre.z);lower=std::min(lower,gate.centre.z);
                if(gate.normal.x<-.56)++turns;
                CHECK(std::abs(gate.normal.length()-1.)<1.e-6);
                CHECK(std::abs(dot(gate.normal,gate.up))<1.e-6&&std::abs(dot(gate.up,gate.side))<1.e-6);
                CHECK(!game.terrain.insideBuilding(gate.centre,4.));
                CHECK(gate.centre.z>game.terrain.floor(gate.centre.x,gate.centre.y)+8.);
            }
            CHECK(upper-lower>(k==0?125.:k==1?150.:200.));
            if(mode==7||k>0)CHECK(turns>1);
        }
        exercise::CheckFlight pilot;
        int shots=0,projectiles=0;
        while(!game.finished()&&game.ticks<120u*unsigned(a.rules.seconds+1)){
            const auto before=a.cursor;
            const auto input=pilot.sample(game);
            game.step(input);
            low=std::min(low,game.agl);
            CHECK(j.pos.valid()&&j.vel.valid()&&a.cursor>=before&&a.cursor<=before+1);
            if(mode!=5)CHECK(game.ord.alerts.empty()&&!a.protectedLow);
            for(const auto& e:game.ord.events)if(e.kind==EventKind::Launch&&e.enemy){
                CHECK(e.time>=5.-dt&&e.source>0);
                if(mode==5){
                    CHECK(e.weapon==Weapon::Stinger&&e.owner==Unit::Infantry);
                    ++projectiles;
                }else{
                    CHECK(mode==7&&e.weapon==Weapon::AA30&&e.owner==Unit::AA);++shots;
                }
            }
            if(a.cursor!=before){
                const auto& gate=a.gates[before];
                const auto r=std::hypot(gate.offsetSide,gate.offsetUp)/gate.radius;
                CHECK(gate.result==(r<=.38?3:r<=1.+1.e-9?2:1));
                gates<<mode<<','<<k<<','<<plane<<','<<a.cursor<<','<<gate.centre.x<<','<<gate.centre.y<<','
                     <<gate.centre.z<<','<<a.elapsed<<','<<gate.offsetSide<<','<<gate.offsetUp<<','<<gate.radius<<','<<gate.result<<'\n';
            }
        }
        csv<<mode<<','<<k<<','<<plane<<','<<Arcade::routeName(mode,k)<<','<<a.cleared<<','<<a.rules.rings<<','<<a.centres<<','<<a.peak<<','
           <<a.elapsed<<','<<a.rules.seconds<<','<<a.penalty<<','<<a.gunShots<<','<<a.gunHits<<','<<a.launched<<','<<a.dodges<<','
           <<low<<','<<entry<<','<<game.ord.hp<<','<<a.points<<','<<a.rating()<<','<<a.won()<<'\n';
        std::cout<<a.cleared<<'/'<<a.rules.rings<<" gates, "<<a.gunShots<<" AA, "<<a.launched<<" releases, "<<a.dodges<<" dodges, "<<game.ord.hp<<" hp\n";
        CHECK(a.gunShots==shots&&a.launched==projectiles);
        CHECK(mode!=7||(shots>100&&!a.launched));
        CHECK(mode!=5||a.dodges>=a.rules.quota);
        CHECK(game.finished()&&a.won()&&a.rating()>0&&a.cursor==a.rules.rings&&low>0.);
        ++runs;
    }
    CHECK(bool(csv)&&bool(gates)&&runs==36);
    std::cout<<"PASS Courses 36 simulated flights via live pilot inputs\n";
}
}
int main(int argc,char** argv){
    try{CHECK(argc==3);run(argv[1],argv[2]);return 0;}
    catch(const std::exception& ex){std::cerr<<"FAIL Courses "<<ex.what()<<'\n';return 1;}
}
