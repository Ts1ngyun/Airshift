// Airshift 0.2.3. Exercise the selectable profile, actual lessons and both map
// transforms in platform-independent C++ before testing the Unreal GUI.
#include "Hangar.h"
#include "Chart.h"
#include "RangeSession.h"
#include "Settings.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <cmath>

namespace {
using namespace air;
namespace fs=std::filesystem;
int checks=0;
void test(bool ok,const std::string& what){
    if(!ok)throw std::runtime_error(what);
    ++checks;
}
bool near(double a,double b){return std::abs(a-b)<1.e-7;}
void chartTest(RangeSession& s){
    Chart map;
    map.atlas=s.mapImage(Chart::atlasSide);
    Camera eye=s.displayCamera(1.,1080,1920);
    const double extent=std::max(s.terrain.extentX,s.terrain.extentY);
    test(map.atlas.size()==size_t(Chart::atlasSide*Chart::atlasSide),"map atlas");
    double t=0.;
    for(bool north:{true,false})for(int deg=-180;deg<180;deg+=15){
        t+=.1;
        eye.bodyRot=Quat::euler(deg*rad,.19,.71);
        eye.bodyPos={deg*.81,deg*1.7,417.};
        const auto f=eye.bodyRot.forward();
        test(map.update(eye,t,450,north,extent),"heading update");
        test(!map.update(eye,t+.002,450,north,extent),"unnecessary map pass");
        const Vec3 target=eye.bodyPos+(north?Vec3{1,0,0}:Vec3{f.x,f.y,0}.unit())*125.;
        test((map.point(target)-Vec3{0,-125.,0}).length()<1.e-8,"north-up or nose-up heading");
        for(int i=-6;i<=6;++i)for(int j=-6;j<=6;++j){
            const auto wish=Vec3{17.*i,39.*j,0.};
            const auto world=map.location(wish.x,wish.y);
            test((map.point(world)-wish).length()<1.e-8,"contact/terrain misalignment");
            test(near((world-eye.bodyPos).length(),wish.length()),"unequal map axes");
        }
        constexpr int n=Chart::side;
        test(!(map.disc.front()||map.disc.back()||map.disc[n-1]||map.disc[n*(n-1)]),"opaque map corners");
        test((map.disc[n*(n/2)+n/2]>>24)==255,"transparent map centre");
    }
    eye.bodyPos={extent-1.,-extent+1.,0.};
    test(map.update(eye,t+.2,1000,false,extent),"map edge resampling");
    test(!map.update(eye,t+.2,0,false,extent),"disabled map");
}
void rules(RangeSession& s,Pilot& p,const fs::path& out){
    using W=Weapon;
    auto& o=p.opt;
    hangar::firstFlight(o);
    test(o.aircraft==0&&o.skillMap==-1&&o.enemyFire&&o.course==2&&hangar::preset(o)==1&&!o.showTypes,"first flight");
    test(p.save(out/"new.cfg"),"save default");
    std::stringstream opts;o.write(opts);Options read;
    test(read.read(opts)&&read.skillMap==-1&&read.fittedGuidance,"practice rules survive tape serialization");
    for(int i=0;i<hangar::presetTotal;++i) {
        hangar::change(o,hangar::Pick::Preset,i);
        test(hangar::preset(o)==i,"preset round trip");
    }
    hangar::apply(o,1);test(o.threats==567&&o.gunsAA&&!o.gunsRoad,"field preset");
    hangar::apply(o,2);test(o.threats==547&&!o.gunsAA&&!o.gunsRoad,"field without AA");
    hangar::apply(o,3);test(o.threats==1023&&o.gunsAA&&o.gunsRoad,"full practice");
    hangar::apply(o,0);test(!o.threats&&!o.gunsAA&&!o.gunsRoad,"quiet preset");
    for(int k=0;k<4;++k){
        hangar::change(o,hangar::Pick::Aircraft,k);
        hangar::change(o,hangar::Pick::Course,2);
        s.reset(o);
        test(near(s.agl,k?400.:600.),"initial height");
        Command fire;fire.fire=true;
        for(int i=0;i<840;++i)s.step(i<60?fire:Command{});
        test(s.alive()&&s.ord.alerts.empty()&&s.ord.losses.empty(),"no threats enabled");
        test((s.ord.fired>0)==(k!=3),"weapons available with incoming fire off");
        test(near(s.ord.hp,100.),"fresh hull");
    }
    o.setAircraft(0);s.reset(o);
    const auto row=[&](W w){return s.ord.spec(w);};
    const auto wave=[&](W w){return s.ord.waveSpec(w);};
    for(const auto w:{W::Wire,W::Ground,W::JetAir,W::AirMissile,W::JetRadar}){
        test(row(w).reload==(w==W::Ground?16.:30.)&&row(w).capacity==2,"missile refill/capacity");
        test(row(w).interval==(w==W::Wire?2.5:1.),"missile firing interval");
    }
    test(row(W::JetAir).range==1000.&&row(W::AirMissile).range==1000.&&row(W::Ground).lock==500.&&row(W::Ground).detect==600.,"air/ground reach");
    test(row(W::JetRadar).lock==0.&&row(W::JetRadar).terminal==300.&&wave(W::AARadar).terminal==400.,"terminal radar");
    test(row(W::Vehicle).capacity==10&&row(W::Vehicle).range==700.&&row(W::Vehicle).speed==500.,"heavy rockets");
    test(row(W::Infantry).reload==1.&&row(W::Vehicle).reload==1.&&row(W::Rocket70).reload==1.5&&
         row(W::Rocket70).capacity==16,"rocket magazines");
    test(wave(W::Stinger).lock==450.&&wave(W::Stinger).detect==800.&&wave(W::Stinger).range==1000.&&wave(W::LaserAT4).lock==400.&&
        wave(W::Javelin).lock==250.&&wave(W::Javelin).sourceReach(true)==400.&&wave(W::Javelin).range==1000.,"ground team profiles");
    test(row(W::AA30).speed==800.&&row(W::AA30).range==1000.&&row(W::AA30).count==0&&row(W::AA30).heat>0.,
        "AA cannon continuous until hot");
    test(row(W::Tank).interval==3.&&row(W::LightTank).interval==3.&&row(W::Hauler).interval==.5,"ground cadence");
    s.ord.hp=40.;
    Command cmd;cmd.flare=cmd.repair=true;s.step(cmd);
    for(int i=1;i<120;++i)s.step({});
    test(near(s.ord.hp,57.5)&&near(s.ord.repairLeft,1.)&&near(s.ord.flareLeft,4.),"one second partial repair");
    for(int i=120;i<240;++i)s.step({});
    test(near(s.ord.hp,75.)&&s.ord.repairLeft==0.&&near(s.ord.flareCool,28.)&&near(s.ord.repairCool,18.),"two second repair");
    for(int i=240;i<600;++i)s.step({});
    test(s.ord.flareLeft==0.&&near(s.ord.flareCool,25.),"flare expiry");
    o.setAircraft(2);s.reset(o);
    test(row(W::Ground).lock==380.&&row(W::Ground).reload==15.,"independent AH rack");
    o.setAircraft(1);s.reset(o);
    test(row(W::Ground).lock==315.&&row(W::Ground).reload==30.,"original MH rack");
    o.feel[size_t(W::Wire)].reload=150;
    o.feel[size_t(W::Ground)].lockDistance=306;
    s.configure(o);
    test(near(row(W::Wire).reload,20.)&&row(W::Ground).lock==306.,"user overrides after profile");
    o.skillMap=0;o.feel={};s.reset(o);
    test(near(row(W::Wire).reload,20.)&&near(row(W::Ground).lock,315.)&&near(wave(W::Stinger).range,1000.),"original tables selectable");
    o.course=0;hangar::open(o);test(o.course==2&&hangar::preset(o)==0&&o.skillMap==0,"legacy free flight");
    o.course=1;hangar::apply(o,7);hangar::open(o);test(o.course==2&&hangar::preset(o)==7,"legacy incoming drill");
}
void coach(RangeSession& s,Pilot& p,const fs::path& out){
    auto& o=p.opt;hangar::firstFlight(o);
    o.course=4;
    std::ofstream report(out/"coach.csv");
    report<<"aircraft,lesson,seconds,passed,observer_samples\n";
    for(int k=0;k<4;++k)for(int n=0;n<hangar::classCount(k);++n){
        o.setAircraft(k);o.lesson=n;
        o.enemyFire=o.defense=n!=5;
        s.reset(o);
        if(n==5)test(!o.defense&&!o.enemyFire&&s.opt.defense&&s.opt.enemyFire,"evasion lesson independent of free-flight options");
        Command demo;demo.demo=1;
        if(n<9){
            for(int j=0;j<120*12&&!s.finished();++j)s.step({});
            test(!s.passed,"idle flight passed a lesson");
            s.reset(o);
        }
        int samples=0;
        std::vector<Command> actions;
        for(int j=0;j<120*195&&s.alive()&&!s.passed;++j){
            s.step(demo);
            auto c=s.last;c.demo=0;actions.push_back(c);
            if(j%23)continue;
            const Camera before=s.displayCamera(.33,1080,1920);
            for(int observer:{1,-1}){
                const Camera eye=s.displayCamera(.33,1080,1920,observer);
                test(eye.pilot==(observer==1)&&!eye.rear,"observer view does not change seat");
                test((before.aimDir-eye.aimDir).length()<1.e-11&&(before.aimOrigin-eye.aimOrigin).length()<1.e-11,"observer changed aim");
                test((before.bodyRot.up()-eye.bodyRot.up()).length()<1.e-11,"observer changed orientation");
                test(eye.zoom==0.,"observer retained zoom");
                ++samples;
            }
            const auto after=s.displayCamera(.33,1080,1920);
            test((before.pos-after.pos).length()<1.e-12&&before.pilot==after.pilot&&near(before.zoom,after.zoom),"observer changes recording");
            test(!s.task(p).empty()&&!s.lessonReadout().empty(),"missing instruction or live readout");
        }
        report<<k<<','<<n<<','<<s.ord.time<<','<<s.passed<<','<<samples<<'\n';
        const auto label=std::to_string(k)+"/"+std::to_string(n);
        test(s.alive()&&s.passed&&!s.high,"practice coach "+label);
        if(n<9){
            const auto end=s.jet.pos;const auto hits=s.ord.hits;
            s.reset(o);for(auto& input:actions)s.step(input);
            test(!s.demo&&s.alive()&&s.passed&&s.courseStep.phase==3&&(s.jet.pos-end).length()<.001&&s.ord.hits==hits,
                 "manual input playback "+label);
        }
    }
}
}
int main(int argc,char** argv){
    try{
        test(argc==3,"TestHangar <Flight> <destination>");
        const fs::path content=argv[1],out=argv[2];
        fs::create_directories(out);
        Pilot p;RangeSession game;std::string error;
        test(p.load(content,{}),"profile");
        if(!game.load(content,error))throw std::runtime_error(error);
        rules(game,p,out);chartTest(game);coach(game,p,out);
        std::cout<<"PASS "<<checks<<" checks, 9 loadouts, 44 lessons, 48 map poses\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
