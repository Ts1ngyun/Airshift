// Game-scale bilateral contacts, including cases between two render frames.
#include "RangeSession.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
using namespace air;
namespace fs=std::filesystem;
int checks=0;
void test(bool v,const char* s){++checks;if(!v)throw std::runtime_error(s);}
bool near(double a,double b,double eps=1.e-6){return std::abs(a-b)<eps;}
AirSweep path(int k,Vec3 a,Vec3 b,double heading=0.){
    auto rot=Quat::euler(heading,0.,0.);
    return {k,a,b,rot,rot,k?1.:0.,k?1.:0.,0.};
}
AirImpact headOn(int a,int b,double closing,double offset=0.){
    // Locate first contact, then straddle it with the requested speed.
    const auto other=path(b,{0,offset,0},{0,offset,0},pi);
    const auto sweep=airImpact(path(a,{-42,0,0},{19,0,0}),other);
    if(!sweep)return {};
    const double x=-42+61*sweep.a.surface.fraction;
    return airImpact(path(a,{x-closing*dt*.45,0,0},{x+closing*dt*.55,0,0}),other);
}
void shapes(const fs::path& out){
    std::ofstream f(out/"contacts.csv");
    f<<"craftA,craftB,closing_mps,stationA,stationB,healthA,healthB,impactFraction\n";
    for(int a=0;a<4;++a)for(int b=0;b<4;++b){
        double last=-1.;
        for(double speed:{.7,4.,8.,18.,47.,165.,250.}){
            const auto x=headOn(a,b,speed);
            test(bool(x)&&x.a.surface.skin==ContactSkin::Aircraft&&x.b.surface.skin==ContactSkin::Aircraft,"shape did not meet");
            test(near(x.a.surface.fraction,.45)&&near(x.a.surface.fraction,x.b.surface.fraction),"sub-tick fraction");
            test((x.a.surface.normal+x.b.surface.normal).length()<1.e-8&&
                 (x.a.surface.point-x.b.surface.point).length()<1.e-8,"disagreeing contact");
            test(x.a.damage>=last-1.e-6&&x.a.damage<=200.&&x.b.damage<=200.,"damage not monotonic");
            if(speed<1.)test(x.a.damage==0.&&x.b.damage==0.,"taxi bump fatal");
            if(speed>100.)test(x.a.severe&&x.b.severe,"fast collision ignored");
            test(dot(x.shiftA,x.shiftB)<0&&dot(x.impulseA,x.impulseB)<0,"no reaction");
            last=x.a.damage;
            f<<a<<','<<b<<','<<speed<<','<<int(x.a.station)<<','<<int(x.b.station)<<','<<x.a.damage<<','<<x.b.damage<<','<<x.a.surface.fraction<<'\n';
        }
    }
    const auto wing=headOn(0,0,36.,9.3);
    test(wing&&wing.a.station==Station::Wing&&wing.b.station==Station::Wing,"wingtip crossing");
    const auto rotor=headOn(1,1,17.,9.4);
    test(rotor&&rotor.a.station==Station::Rotor&&rotor.b.station==Station::Rotor,"rotor envelope");
    test(bool(headOn(3,3,35.,30.)),"transport rotors too narrow");
    test(!headOn(0,0,100.,11.)&&!headOn(1,1,100.,10.6)&&!headOn(3,3,100.,34.),"bounding sphere false hit");
    test(!airImpact(path(0,{0,0,0},{1,1,0}),path(2,{.5,0,0},{1.5,1,0})),"formation lock-step");
    test(!airImpact(path(0,{-15.65,0,0},{-16.2,0,0}),path(0,{},{},pi)),"pulling apart");
    const auto light=headOn(1,3,15.),heavy=headOn(3,1,15.);
    test(near(light.a.damage,heavy.b.damage)&&near(light.b.damage,heavy.a.damage),"contact order");
}
void session(RangeSession& g){
    for(int k=0;k<5;++k){
        Options o;o.setAircraft(0);o.course=3;o.enemyFire=false;
        g.reset(o);g.ord.time=2.;
        auto& others=g.traffic.targets;
        const bool local=k<4;
        const double closing=k==0?8.:117.;
        const Vec3 p{0,0,600.},delta{closing*dt,0,0};
        const Vec3 before=p-Vec3{15.71,0,0}-delta*.45;
        g.jet.reset(local?before+delta:p+Vec3{0,100.,0},Quat{},0.);
        g.jet.vel=local?delta/dt:Vec3{};
        Target opp{70,Unit::Jet,p,{},5.,100.,Quat::euler(pi,0.,0.)};opp.useHull=true;
        others={opp};
        if(!local)others.push_back(Target{101,Unit::Jet,before+delta,delta/dt,5.,100.});
        g.previous=others;
        if(!local)g.previous.back().pos=before;
        if(k==2)g.previous.insert(g.previous.begin(),Target{50,Unit::Infantry});
        if(k==3)g.ord.durability(0);
        CombatInput in;in.craft=Unit::Jet;in.pos=g.jet.pos;in.vel=g.jet.vel;
        const auto old=local?before:g.jet.pos;
        g.aircraftContacts(in,old,Quat{},0.);
        test(in.contacts.size()==1,"pair omitted or counted twice");
        const auto losses=in.contacts.front();
        test(losses.lossA>0.&&losses.lossB>0.,"lost side of contact");
        g.ord.step(in,others,{});
        test(!g.ord.fired&&!g.ord.hits,"crash inflated shooting stats");
        if(k==0){
            test(g.ord.hp<100.&&g.ord.hp>0.&&others.front().hp<100.&&others.front().hp>0.,"light impact fatal");
            test(g.ord.hp==others.front().hp,"bilateral equal jet loss");
            others.front()=opp;g.jet.pos=before+delta;
            CombatInput repeat;g.aircraftContacts(repeat,before,Quat{},0.);
            test(repeat.contacts.empty(),"same overlap damaged twice");
        }else if(local){
            test(!others.front().hp&&g.ord.kills==1,"other plane survived fatal hit");
            test(k==3?g.ord.hp==100.:g.ord.hp==0.,"local damage and unlimited health");
            test(g.ord.losses.size()==1&&g.ord.losses.front().source==70&&
                g.ord.losses.front().weapon==Weapon::Crash,"missing attacker in death report");
        }else{
            test(!others[0].hp&&!others[1].hp&&g.ord.hp==100.&&g.ord.kills==0,"spectator awarded collision");
        }
    }
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    const fs::path root(argv[1]),out(argv[2]);fs::create_directories(out);
    shapes(out);
    auto g=std::make_unique<RangeSession>();std::string error;
    if(!g->load(root,error))throw std::runtime_error(error);
    session(*g);
    std::cout<<"PASS AirContact "<<checks<<" checks, 16 airframe pairs x 7 speeds, separate wings/rotors, bilateral damage and death log\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL AirContact "<<e.what()<<'\n';return 1;}
