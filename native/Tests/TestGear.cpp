// Independent deployment, touchdown and near-field shadow checks.
#include "AirShadow.h"
#include "RangeSession.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
using namespace air;
namespace {
int checks=0;
void check(bool value,const char* message){
    if(!value)throw std::runtime_error(message);
    ++checks;
}
double wheelBottom(const Model& model,const Part& p,const Motion& m) {
    const Transform t=model.pose(p,m);
    double low=100.;
    for(const auto& v:p.geo.vertices)low=std::min(low,t.point({v.x,v.y,v.z}).z);
    return low;
}
}
int main(int argc,char** argv) try{
    if(argc!=3)return 2;
    const fs::path dest(argv[2]);
    if(!fs::create_directories(dest))return 3;
    FlightModels fleet;
    RangeSession range;
    std::string error;
    if(!fleet.load(fs::path(argv[1]),error)||!range.load(fs::path(argv[1]),error))
        throw std::runtime_error(error);
    const auto& model=*fleet.airframe(Unit::Jet);
    const auto* door=model.find("bay_doors"),*gear=model.find("folded_gear"),*duct=model.find("vtol_flex_0");
    check(gear&&door&&duct&&gear->suspension()&&door->suspension()&&!duct->suspension(),"gear parts");
    const auto* a=model.find("wheel_nose"),*b=model.find("wheel_left"),*c=model.find("wheel_right");
    check(a&&b&&c,"wheel parts");
    int k=0;
    double maximum=0.,minPlane=100.,maxPlane=-100.;
    for(const auto* wheel:{a,b,c}){
        const auto verifyPath=[&](double blend) {
            Vec3 previous;
            for(int t=0;t<=120;++t) {
                Motion m;m.gear=t/120.;m.blend=blend;
                const auto tr=model.pose(*wheel,m);
                const auto centre=tr.point(wheel->pivot);
                check(centre.valid()&&std::abs(tr.rot.length2()-1.)<1.e-8,"invalid wheel transform");
                check((centre-wheel->local({0.,1.-blend,0.,0.,0.,m.gear,2.7}).point(wheel->pivot)).length()<1.e-6,
                      "wheel pivot moved with rolling or fan animation");
                if(t>0)maximum=std::max(maximum,(centre-previous).length());
                previous=centre;
                if(t==0)check(wheelBottom(model,*wheel,m)>-.49,"exposed folded tyre");
                if(t==120) {
                    const double h=wheelBottom(model,*wheel,m);
                    minPlane=std::min(minPlane,h);maxPlane=std::max(maxPlane,h);
                    check(h> -2.006&&h< -1.995,"tyre ground plane");
                }
            }
        };
        verifyPath(0.);verifyPath(1.);++k;
    }
    check(k==3&&maxPlane-minPlane<.003&&maximum<.085,"wheel discontinuity");
    std::cout<<"tyre z "<<minPlane<<" .. "<<maxPlane<<" m, max movement per half-frame "<<maximum<<" m\n";
    for(const auto* part:{gear,door,duct}) {
        std::vector<Vertex> frame;
        for(int i=0;i<=120;++i){
            Motion m;m.gear=i/120.;m.blend=1-m.gear;
            part->deform(frame,part->track(m));
            check(frame.size()==part->geo.vertices.size(),"topology changed");
            for(size_t v=0;v<frame.size();v+=31){
                const auto& p=frame[v];
                const Vec3 N{p.nx,p.ny,p.nz},P{p.x,p.y,p.z};
                check(P.valid()&&std::abs(N.length()-1)<.0001,"invalid flex");
                if((part==duct?m.blend:m.gear)==0.){
                    const auto& ref=part->geo.vertices[v];
                    check((P-Vec3{ref.x,ref.y,ref.z}).length()<.00001,"stowed stop changed");
                }
            }
        }
    }

    std::ofstream frames(dest/"touchdown.csv");
    frames<<"tick,agl,velocity_z,speed,gear,contact,roll_m,clearance,throttle,hp\n"<<std::setprecision(13);
    Options options;options.aircraft=0;options.course=0;options.enemyFire=false;
    range.reset(options);
    auto& j=range.jet;
    j.reset({225.,217.,38.},Quat::euler(8.*rad,0,0),0.);
    j.vertical=true;j.mode=JetMode::Hover;j.blend=1.;j.vel={.82,.12,-1.6};range.agl=20.;
    int first=0,last=0,contacts=0;
    double minimum=1e6;
    for(int n=0;n<2520;++n) {
        Command u;
        u.flight.throttle=n<1140?(range.agl<4.?0.:-.065):1.;
        u.flight.balance=true;
        const double before=range.gear;
        range.step(u);
        minimum=std::min(minimum,range.agl);
        const auto mid=range.animation(j.camera(.5),.5);
        check(std::abs(range.gear-before)<=.5*dt+1.e-10&&std::abs(mid.gear-.5*(before+range.gear))<1.e-10,
              "gear track skipped");
        if(range.grounded) {
            if(!first)first=n+1;
            last=n+1;++contacts;
        }
        frames<<n+1<<','<<range.agl<<','<<j.vel.z<<','<<j.vel.length()<<','<<range.gear<<','
              <<range.grounded<<','<<range.rollMetres<<','<<range.groundClearance()<<','<<u.flight.throttle
              <<','<<range.ord.hp<<'\n';
        check(range.alive(),"touchdown damage");
    }
    std::cout<<"contact ticks "<<first<<" .. "<<last<<", "<<contacts<<" total, min AGL "<<minimum
             <<" m, end AGL "<<range.agl<<" m, rolled "<<range.rollMetres<<" m\n";
    check(first>240&&contacts>100&&last-first+1==contacts,"expected one stable contact");
    check(std::abs(minimum-2.6)<1.e-8&&range.rollMetres>.005,"flight.js contact height on tarmac");
    check(range.gear<1.e-9&&range.agl>52&&!range.grounded,"failed takeoff and stow");
    range.reset(options);
    check(range.gear==0&&range.rollMetres==0&&range.animation(j.camera(.5),.5).gear==0,"stale reset");

    AirShadow projection;
    std::ofstream counts(dest/"coverage.csv");
    counts<<"kind,time,mask_area_px,update_ms\n";
    for(int kind=0;kind<4;++kind) {
        const auto& airframe=*fleet.airframe(Unit(kind));
        const double span=kind==2?35.:kind==3?55.:27.;
        for(int index=0;index<25;++index){
            Motion m;m.seconds=index*.05;m.gear=m.blend=index/24.;
            const auto q=Quat::euler(-2.7+index*.21,.63*std::sin(.38*index),index*.28);
            const auto start=std::chrono::steady_clock::now();
            check(projection.update(airframe,q,m,span),"missing mask update");
            const double cost=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            check(!projection.update(airframe,q,m,span),"unnecessary mask update");
            int area=0;constexpr int size=AirShadow::side;
            for(int i=0;i<size*size;++i)if(projection.data()[i]){
                check(i%size>0&&i%size<size-1&&i/size>0&&i/size<size-1,"shadow mask clipped");
                ++area;
            }
            check(area>100&&area<50000,"shadow coverage");
            counts<<kind<<','<<m.seconds<<','<<area<<','<<cost<<'\n';
        }
    }
    std::cout<<"PASS Gear: "<<checks<<" checks, motion including wheel roll and gear, takeoff, 100 aircraft masks\n";
    return 0;
} catch(const std::exception& e){
    std::cerr<<checks<<" checks, "<<e.what()<<'\n';
    return 1;
}
