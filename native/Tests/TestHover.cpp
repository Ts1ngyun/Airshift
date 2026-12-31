// Airshift practice controls. No engine or game process required.
#include "Jet.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
using namespace air;
namespace fs=std::filesystem;

namespace {
int checks=0;
void check(bool result,const char* what){
    ++checks;
    if(!result)throw std::runtime_error(what);
}
Jet vertical(Jet j,int id){
    j.cfg.aircraft=id;
    j.reset({0,0,225},{},0.);
    if(id==0){
        JetInput c;c.mode=true;
        j.step(c);
        for(int k=1;k<382;++k)j.step({});
    }
    check(j.mode==JetMode::Hover&&j.blend==1.,"hover entry");
    return j;
}
double liftIncrement(Jet j,double level){
    JetInput c;c.throttle=1;
    for(int k=0;k<180;++k)j.step(c,135);
    j.vel={};
    j.step(c,level);
    return j.vel.z/dt;
}
void thresholds(const Jet& root,const fs::path& dest){
    std::ofstream out(dest/"lift.csv");
    out<<std::setprecision(12)<<"airframe,low_agl_m,top_agl_m,positive_accel_below,mid,above,descending_above\n";
    for(int id=0;id!=4;++id){
        Jet j=vertical(root,id);
        const double bottom=id==0?900.:id==3?550.:450.;
        const double top=id==0?j.ceiling():id==3?650.:500.;
        double base=liftIncrement(j,bottom-10),mid=liftIncrement(j,(top+bottom)*.5),edge=liftIncrement(j,top+.25);
        check(base>.001&&std::abs(mid-base)<1.e-10&&std::abs(edge-base)<1.e-10,
              "no positive lift fade in ASUE flight.js");
        Jet falling=j;falling.vel={0,0,-4};
        Jet near=falling;near.step({},9.);falling.step({},14.);
        check(near.vel.z>falling.vel.z,"near-surface cushion");
        check(std::abs(base-liftIncrement(j,-1.))<1.e-8,"no terrain reference");
        JetInput c;c.throttle=-1.;
        j.vel={};
        for(int i=0;i<150;i++)j.step(c,top+.25);
        check(j.vel.z<-.1,"negative thrust remains available");
        out<<id<<','<<bottom<<','<<top<<','<<base<<','<<mid<<','<<edge<<','<<j.vel.z<<'\n';
    }
}
void movement(const Jet& root,const fs::path& dest){
    std::ofstream out(dest/"axes.csv");
    out<<"axis,sign,roll,pitch,yaw,vx,vy,vz,fan_rpm\n";
    for(int a=0;a<3;++a)for(double sign:{-1.,1.}){
        Jet j=vertical(root,0);JetInput c;
        if(a==0)c.pitch=sign;
        if(a==1)c.roll=sign;
        if(a==2)c.yaw=sign;
        for(int i=0;i<145;++i)j.step(c,180);
        const std::array<double,3> rates{j.pitchRate,j.rollRate,j.yawRate};
        check(rates[a]*sign>.13,"hover axis direction");
        for(int k=0;k<3;++k)if(k!=a)check(std::abs(rates[k])<.001,"independent hover axes");
        out<<a<<','<<sign<<','<<j.rollRate<<','<<j.pitchRate<<','<<j.yawRate<<','<<j.vel.x<<','<<j.vel.y<<','<<j.vel.z<<','<<j.rpm<<'\n';
        for(int i=0;i<385;++i)j.step({},180);
        check(std::max({std::abs(j.pitchRate),std::abs(j.rollRate),std::abs(j.yawRate)})<.002,"settling");
    }
    Jet j=vertical(root,0);
    check(j.rpm==0.,"jetEngine absent in vertical flight");
    std::ofstream rpm(dest/"rpm.csv");
    rpm<<std::setprecision(13)<<"tick,throttle,rpm,vertical_speed_mps,thrust\n";
    for(int i=0;i<1500;++i){
        JetInput c;c.throttle=i<440?1.:-1.;
        j.step(c,155);
        check(j.pos.valid()&&j.vel.valid(),"finite");
        check(j.rpm==0.,"no jet fan track in Project/src");
        if(i==439)check(j.vel.z>0,"lift with positive throttle");
        rpm<<i<<','<<j.throttle<<','<<j.rpm<<','<<j.vel.z<<','<<j.thrust<<'\n';
    }
    check(!j.rpm&&j.vel.z<0,"descent");
}
void view(const Jet& root){
    for(double sign:{-1.,1.}){
        Jet j=root;j.reset({0,0,600});
        JetInput c;c.view=true;j.step(c);
        Jet control=j;
        c={};c.look=true;c.dx=500*sign;c.dy=-500*sign;
        for(int i=0;i<38;++i){j.step(c);control.step({});}
        check(std::abs(j.lookPitch/rad-(sign>0?68:-43))<1.e-8&&std::abs(j.lookYaw/rad-125*sign)<1.e-8,"seat head limits");
        check((j.vel-control.vel).length2()==0&&(j.rot.forward()-control.rot.forward()).length2()==0,"head cannot steer");
        for(int i=0;i<35;++i)j.step({});
        check(std::abs(j.lookPitch)+std::abs(j.lookYaw)<1.e-8,"head recentres");
    }
}
}
int main(int argc,char** argv){
    try{
        if(argc!=3)throw std::runtime_error("TestHover Content/Flight evidence");
        const fs::path dir=argv[2];
        check(fs::create_directories(dir),"new output directory");
        Jet root;check(root.load(fs::path(argv[1])/"curves.dat"),"load");
        thresholds(root,dir);movement(root,dir);view(root);
        std::cout<<"PASS hover and first-person view: "<<checks<<" checks, 4 aircraft\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL ("<<checks<<"): "<<e.what()<<"\n";return 1;}
}
