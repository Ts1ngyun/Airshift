// Sustained turning target and moving join-up. No position edits or damage
// bypass in the opponent. The user's representative aircraft is flown on axes.
#include "RangeSession.h"
#include "Hangar.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace air;
namespace fs=std::filesystem;
namespace {
void verify(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void fight(RangeSession& g,const fs::path& out,int style,int run){
    Options o;hangar::firstFlight(o);o.course=3;o.volume=0;o.duration=0;
    o.setAircraft(0);o.opponent=0;o.rivalStore=run%3;o.rivalStyle=style;o.encounter=run;
    g.reset(o);g.ord.durability(0);
    const auto initial=g.traffic.targets.front();
    std::ofstream log(out/("flight-"+std::to_string(style)+"-"+std::to_string(run)+".csv"));
    log<<"time,leg,altitude,reference,range,kmh,aspect,alignment,shots,hit,weapon,bearing_error,elevation_error,pitch,yaw,roll,shoot\n";
    RoutePilot user;
    int shots=0,hits=0,h=0,l=0,joins=0,fronts=0,side=0,ends=0;
    double up=0.,down=0.,closest=1.e8;
    std::vector<double> speeds;
    bool wasAiming=false;
    int conflicts=0;
    for(int tick=0;tick<120*90;++tick){
        const double t=tick*dt;
        const double a=(run%2?1.:-1.)*(.118*t+.91);
        const double height=run%2?560.+92.*std::sin(.215*t):620.;
        auto centre=Vec3{0.,-35.,height};
        double bearing=std::atan2(g.jet.pos.y-centre.y,g.jet.pos.x-centre.x);
        bearing+=(run%2?1.:-1.)*.53;
        auto waypoint=centre+Vec3{std::cos(bearing),std::sin(bearing),0.}*(680.+120.*std::cos(a));
        user.body=g.jet;user.navigate(waypoint,96.,330.,880.,false,true);
        Command c;c.flight=user.input;g.step(c);
        const auto& r=g.traffic.rivalPilot;
        const auto& v=g.traffic.targets.front();
        if(v.id!=initial.id||v.hp<=0.||g.finished()){
            ++ends;break;
        }
        const auto to=g.jet.pos-v.pos;
        const auto alignment=dot(to.unit(),v.rot.forward());
        const auto aspect=dot(g.jet.rot.forward(),-to.unit());
        if(r.leg==Dogfight::Leg::HighYo)up=std::max(up,v.pos.z-r.reference);
        if(r.leg==Dogfight::Leg::LowYo)down=std::max(down,r.reference-v.pos.z);
        h=r.highTurns;l=r.lowTurns;
        const bool aimed=alignment>std::cos(9.*rad)&&to.length()<920.;
        if(aimed&&!wasAiming)++joins;
        wasAiming=aimed;
        if(aimed){if(aspect>.8)++fronts;else ++side;}
        const double speed=v.vel.length()*3.6;
        speeds.push_back(speed);closest=std::min(closest,to.length());
        for(const auto& e:g.ord.events)if(e.enemy){
            if(e.weapon==Weapon::Crash)++conflicts;
            else if(e.kind==EventKind::Launch){
                ++shots;verify(dot(v.rot.forward(),e.dir)>.99&&dot(v.rot.forward(),to)>0.,"off-nose shot");
            }else if(e.kind==EventKind::Damage)++hits;
        }
        if(tick%30==0)log<<t<<','<<int(r.leg)<<','<<v.pos.z<<','<<r.reference<<','<<to.length()<<','<<speed<<','
             <<aspect<<','<<alignment<<','<<shots<<','<<hits<<','<<int(r.selected)<<','
             <<std::remainder(std::atan2(r.aim.y,r.aim.x)-r.body.viewHeading(),2.*pi)/rad<<','
             <<(std::asin(r.aim.unit().z)-std::asin(r.body.camera().aimDir.z))/rad<<','
             <<r.input.pitch<<','<<r.input.yaw<<','<<r.input.roll<<','<<r.shoot<<'\n';
    }
    std::sort(speeds.begin(),speeds.end());verify(!speeds.empty(),"no frames");
    const auto speed=[&](double p){return speeds[std::size_t((speeds.size()-1)*p)];};
    std::cout<<"tier "<<style<<" pass "<<run<<" p10/50/90 "<<speed(.1)<<"/"<<speed(.5)<<"/"<<speed(.9)
        <<" distance "<<closest<<" high "<<h<<" +"<<up<<" low "<<l<<" -"<<down
        <<" entries "<<joins<<" side "<<side<<" nose "<<fronts<<" shots "<<shots<<" hits "<<hits<<" lost "<<ends<<" collisions "<<conflicts<<std::endl;
    verify(speed(.5)>310.&&speed(1.)<451.,"slow or overboosted");
    verify(!ends&&joins>=2&&side>0&&shots>0,"failed to regain firing aspect on moving aircraft");
    if(style==2)verify(up>15.||down>15.,"no vertical separation");
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;fs::create_directories(argv[2]);
    auto g=std::make_unique<RangeSession>();std::string error;
    if(!g->load(argv[1],error))throw std::runtime_error(error);
    for(int style:{1,2})for(int k=0;k<4;++k)fight(*g,argv[2],style,k);
    std::cout<<"PASS Crossings\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL Crossings "<<e.what()<<'\n';return 1;}
