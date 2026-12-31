// Motion and flight-envelope regression for live airborne actors. No snapshots
// of an earlier path are used as targets. Track actual displacements and
// shortest orientation changes (a +/-180 degree heading seam is not a turn).
#include "Traffic.h"
#include "PilotReplay.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <filesystem>
#include <map>
#include <string>
#include <stdexcept>
namespace {
using namespace air;
namespace fs=std::filesystem;
struct Log {
    int n=0,turns=0;
    double vertical=0,accel=0,nose=0,angular=0,ground=1e8,room=1e8,fast=0,slow=1e8,total=0;
    Vec3 prev{},velocity{};
    Quat heading{};
    void record(const Terrain& terrain,const Target& t){
        if(!t.pos.valid()||!t.vel.valid()||std::abs(t.rot.length2()-1.)>1.e-6)throw std::runtime_error("non-finite actor");
        auto p=t.pos;
        ground=std::min(ground,p.z-terrain.floor(p.x,p.y));
        room=std::min(room,terrain.room(p));
        const auto v=(p-prev)/dt;
        if(n>0){
            fast=std::max(fast,v.length());slow=std::min(slow,v.length());
            vertical=std::max(vertical,std::abs(v.z));
            if(n>1)accel=std::max(accel,std::abs(v.z-velocity.z)/dt);
            const double spin=std::acos(clamp(dot(heading.forward(),t.rot.forward()),-1.,1.))/rad/dt;
            nose=std::max(nose,spin);
            angular=std::max(angular,2.*std::acos(sat(std::abs(dot(heading,t.rot))))/rad/dt);
            if(spin>145.)++turns;
            total+=v.length()*dt;
        }
        ++n;prev=p;velocity=v;heading=t.rot;
    }
};
void run(const fs::path& root,const fs::path& folder,bool observational) {
    fs::create_directories(folder);
    Terrain field; Jet jet; Ordnance ord;
    if(!field.load(root)||!jet.load(root/"curves.dat")||!ord.load(root/"ordnance.dat"))throw std::runtime_error("inputs");
    std::ofstream csv(folder/"routes.csv"),sample(folder/"traffic.csv");
    csv<<"run,source,id,craft,samples,max_vertical_mps,max_z_accel_mps2,max_turn_dps,max_body_dps,min_agl_m,min_margin_m,min_speed,max_speed,turn_ticks_over_145,path_m\n";
    sample<<"run,source,id,craft,time,x,y,z,heading,pitch,bank,velocity_z\n";
    int failures=0,count=0;long long total=0,replayed=0;Log worst;
    for(int k=0;k<21;++k) {
        Traffic traffic; Options opt;
        opt.seed=501+11731*k;opt.course=k<9?2:3;opt.opponent=k%3;
        opt.rivalStyle=((k-9)/3)%3;
        if(k>=18)opt.opponent=-1;
        opt.difficulty=k%3;opt.threats=(k%3==0?128:k%3==1?256:384);opt.enemyFire=false;
        if(k<9)opt.rivalStyle=1;
        ord.reset(opt.seed);
        const Vec3 start=k<9?field.range:field.duel;
        jet.reset(start);
        traffic.reset(field,opt,false,jet.pos,&jet);
        std::map<int,Log> lines;
        std::map<int,test::PilotReplay> copies;
        if(k<9)for(const auto& a:traffic.targets)if(isAirUnit(a.kind)&&a.hp>0)
            copies.try_emplace(a.id,jet,a);
        for(int frame=0;frame<=120*100;++frame){
            const double t=frame*dt;
            if(k<9){
                if(k>=3)jet.pos={1680*std::sin(.072*t),1320*std::sin(.087*t+.6),530.};
                if(k>=6)jet.pos={2540*std::sin(.041*t),2040*std::sin(.043*t+.6),610.};
            }else{
                jet.pos={std::min(620.,field.duel.x+t*93.),255.*std::sin(.13*t),615.};
            }
            if(frame) {
                CombatInput input{};input.pos=jet.pos;input.vel=jet.vel;
                traffic.step(field,opt,jet,ord,input);
                if(input.beforeWaves)input.beforeWaves(input,ord);
                if(k<9)for(const auto& a:traffic.targets)if(isAirUnit(a.kind)&&a.hp>0){
                    const auto it=traffic.pilots.find(a.id);
                    if(it==traffic.pilots.end())throw std::runtime_error("unpiloted live actor");
                    copies.at(a.id).step(field,it->second.input,a);++replayed;
                }
            }
            for(const auto& a:traffic.targets)if(isAirUnit(a.kind)&&a.hp>0){
                auto& m=lines[a.id];m.record(field,a);
                if(frame%60==0&&(k==4||k==15)){
                    auto v=a.rot.forward();
                    sample<<k<<','<<(k>=9?"rival":a.id<=23?"flyby":"patrol")<<','<<a.id<<','<<unitName(a.kind)<<','<<t<<','<<a.pos.x<<','<<a.pos.y<<','<<a.pos.z<<','
                          <<std::atan2(v.y,v.x)/rad<<','<<std::asin(clamp(v.z,-1.,1.))/rad<<','<<std::atan2(-a.rot.right().z,a.rot.up().z)/rad<<','<<a.vel.z<<'\n';
                }
            }
        }
        for(const auto& a:traffic.targets)if(isAirUnit(a.kind)&&a.hp>0) {
            const auto& m=lines[a.id];++count;total+=m.n;
            const char* tag=k>=9?"rival":a.id<=23?"flyby":"patrol";
            csv<<k<<','<<tag<<','<<a.id<<','<<unitName(a.kind)<<','<<m.n<<','<<m.vertical<<','<<m.accel<<','<<m.nose<<','<<m.angular<<','<<m.ground<<','<<m.room<<','<<m.slow<<','<<m.fast<<','<<m.turns<<','<<m.total<<'\n';
            worst.vertical=std::max(worst.vertical,m.vertical);worst.accel=std::max(worst.accel,m.accel);
            worst.nose=std::max(worst.nose,m.nose);worst.turns+=m.turns;
            worst.ground=std::min(worst.ground,m.ground);worst.room=std::min(worst.room,m.room);
            const bool expert=opt.rivalStyle==2 && k>=9 && a.kind==Unit::Jet;
            if(m.ground<28.||m.room<0.||m.turns||m.nose>112.||m.angular>255.||m.total<400.||
                m.fast>150.||(!expert&&(m.vertical>36.01||m.accel>25.1))){
                if(failures++<12)std::cerr<<k<<" "<<tag<<" "<<unitName(a.kind)<<" dz "<<m.vertical<<" az "<<m.accel<<" nose "<<m.nose<<" spin "<<m.angular<<" agl "<<m.ground<<" margin "<<m.room<<" speed "<<m.fast<<"\n";
            }
        }
    }
    std::cout<<count<<" tracks, "<<total<<" samples. Peak nose rate "<<worst.nose<<" deg/s, above 145 deg/s for "<<worst.turns<<" ticks. Min AGL "<<worst.ground<<" m. Min edge margin "<<worst.room<<" m.\n";
    if(replayed<600000)throw std::runtime_error("insufficient replica coverage");
    std::cout<<"Pilot axis replay "<<replayed<<" ticks\n";
    if(failures&&!observational)throw std::runtime_error(std::to_string(failures)+" flight paths failed continuity");
    std::cout<<(observational?"Baseline":"PASS")<<" AirPaths"<<std::endl;
}
}
int main(int argc,char** argv){
    try{if(argc<3)throw std::runtime_error("TestAirPaths <Flight> <output>");run(argv[1],argv[2],argc==4&&std::string(argv[3])=="--observe");return 0;}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
