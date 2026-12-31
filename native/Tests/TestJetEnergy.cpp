// Flight16 field fidelity is checked separately by jet_energy.py. Here we
// exercise the pilot's measured envelope and the actual contact path. These
// are simulator regression tests, not comparisons with the retail executable.
#include "RangeSession.h"
#include "Hangar.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
using namespace air;
namespace fs=std::filesystem;
void require(bool ok,const char* failure){if(!ok)throw std::runtime_error(failure);}
void run(RangeSession& range,const fs::path& data,const fs::path& folder){
    std::string reason;
    if(!range.load(data,reason))throw std::runtime_error(reason);
    fs::create_directories(folder);
    std::ofstream out(folder/"energy.csv");
    out<<"input,time_s,speed_kmh,alt_m,vertical_mps,gear,rolling,rpm,afterburner,mode,established\n"<<std::setprecision(12);
    Options o;hangar::firstFlight(o);o.setAircraft(0);o.course=0;o.enemyFire=false;
    auto& jet=range.jet;
    const auto sample=[&](const char* phase,int i){
        if(i%12)return;
        out<<phase<<','<<i*dt<<','<<jet.vel.length()*3.6<<','<<jet.pos.z<<','<<jet.vel.z<<','
           <<range.gear<<','<<jet.onWheels<<','<<jet.rpm<<','<<jet.boost<<','<<int(jet.mode)<<','<<jet.cruiseEstablished<<'\n';
    };
    for(int k=0;k<6;++k){
        const char* names[]={"full","idle","slow","loop","outside_loop","convert"};
        range.reset(o);
        double slow=1.e6,high=0.;
        for(int i=0;i<120*36;++i){
            JetInput u;
            const double t=i*dt;
            u.throttle=k==0?1.:k==1?0.:-1.;
            u.boost=k==0&&t>=2.&&t<6.;
            u.pitch=k==3?1.:k==4?-.85:0.;
            if(k==5){u.mode=i==1||i==1200;u.throttle=t<23.?0.:-1.;}
            const auto speed=jet.vel.length();
            jet.step(u);
            require(jet.pos.valid()&&jet.vel.valid()&&!jet.crashed,"invalid flight state");
            if(k==5)require(std::abs(jet.vel.length()-speed)<1.,"VTOL speed teleport");
            const double airspeed=jet.vel.length()*3.6;
            if(k!=5)require(airspeed>=230.-1.e-6&&airspeed<=450.+1.e-6,"cruise bounds");
            if(k==2)require(airspeed>=250.-1.e-6,"under-speed level flight");
            slow=std::min(slow,airspeed);high=std::max(high,airspeed);
            sample(names[k],i);
        }
        const double end=jet.vel.length()*3.6;
        if(k==0)require(std::abs(high-450.)<.01&&std::abs(end-350.)<.01,"boost or normal speed");
        if(k==2||k==5)require(std::abs(end-250.)<.01,"lowest throttle trim");
        if(k==3||k==4)require(slow<232.,"pitch envelope not exercised");
        if(k==5)require(slow<100.&&jet.cruiseEstablished,"hover clamped or cruise not restored");
        std::cout<<names[k]<<" km/h min "<<slow<<" peak "<<high<<" final "<<end<<'\n';
    }
    // A real hover touchdown at the near end of the practice runway. Switch
    // nozzles after touchdown. Do not write the gear or support flags.
    for(bool launch:{false,true}){
        range.reset(o);
        const auto heading=Quat::euler(8.*rad,0.,0.);
        jet.reset(Vec3{225.,222.,38.}-heading.forward()*520.,heading,0.);
        jet.vertical=true;jet.mode=JetMode::Hover;jet.blend=1.;jet.vel.z=-1.6;range.agl=20.;
        double fastest=0.;
        for(int i=0;i<120*(launch?25:38);++i){
            Command cmd;
            const double t=i*dt;
            auto& u=cmd.flight;
            u.throttle=t<10?(range.agl<4.?0.:-.065):t<12?0.:t<27?1.:-1.;
            u.mode=i==1200;u.boost=t>14.&&t<19.;
            if(launch&&t>=20.&&t<20.42)u.pitch=.45;
            range.step(cmd);
            require(range.alive()&&!jet.crashed&&!jet.wall,"unexpected ground impact");
            if(t>=8.&&(!launch||t<20.))require(jet.onWheels&&jet.grounded,"lost gear support");
            if(jet.onWheels){
                const double horizontal=std::hypot(jet.vel.x,jet.vel.y)*3.6;
                fastest=std::max(fastest,horizontal);
                require(horizontal<225.&&range.gear>.985&&!jet.boost&&!jet.cruiseEstablished,"runway bounds");
            }
            sample(launch?"takeoff":"ground_roll",i);
        }
        if(launch)require(!jet.onWheels&&range.agl>10.&&jet.cruiseEstablished&&range.gear<.01,"could not lift off");
        else require(fastest>224.4&&jet.vel.length()<.01&&range.rollMetres>850.,"taxi or S stop");
        std::cout<<(launch?"takeoff":"runway")<<" peak supported km/h "<<fastest<<" end AGL "<<range.agl<<'\n';
    }
    require(bool(out),"write energy.csv");
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    auto g=std::make_unique<air::RangeSession>();
    run(*g,argv[1],argv[2]);return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
