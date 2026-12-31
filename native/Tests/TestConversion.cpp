// Edge-focused comparison of old and new F-45 mode handoffs.
#include "RangeSession.h"
#include <iostream>
#include <fstream>
#include <stdexcept>
namespace {
using namespace air;
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void run(const std::filesystem::path& root,const std::filesystem::path& dest){
    std::filesystem::create_directories(dest);
    Jet j;check(j.load(root/"curves.dat"),"flight data");
    std::ofstream f(dest/"seams.csv");
    f<<"aircraft,input,old,edge,dv_ms,delta_accel_ms2,omega_delta_deg,rpm,mode,altitude_m\n";
    for(int scenario=0;scenario<9;++scenario){
        Jet previous=j;previous.cfg.legacyConversion=true;
        Jet now=j;
        for(auto* a:{&previous,&now})a->reset({0,0,600});
        Vec3 ap{},an{};
        for(int k=-240;k<780;++k){
            JetInput u;
            u.mode=k==0||k==360;
            u.throttle=scenario==1||scenario==4?1.:scenario==2?-1.:0.;
            u.boost=scenario==3||scenario==4;
            const bool held=(k>=-60&&k<60)||(k>300&&k<640);
            if(scenario==5)u.yaw=held;
            if(scenario==6)u.pitch=held;
            if(scenario==7)u.roll=held;
            if(scenario==8)u.brake=k>=80&&k<340;
            double oldDelta=0.;
            for(auto* a:{&previous,&now}){
                const auto v=a->vel,cc=a->camera().rot.forward();
                const bool old=a==&previous;
                const auto prior=old?ap:an;
                const auto angular=Vec3{a->pitchRate,a->yawRate,a->rollRate};
                a->step(u);
                const auto accel=(a->vel-v)/dt;
                const double step=(accel-prior).length();
                const double dw=(Vec3{a->pitchRate,a->yawRate,a->rollRate}-angular).length()/rad;
                if(k==0||k==185||k==360||k==545){
                    f<<"F45,"<<scenario<<','<<old<<','<<k<<','<<(a->vel-v).length()<<','<<step<<','<<dw<<','<<a->rpm<<','<<int(a->mode)<<','<<a->pos.z<<'\n';
                    if(old)oldDelta=step;
                    else if(k==545||k==360||(k==0&&!u.boost)){
                        if(k==545)std::cout<<"return "<<scenario<<": "<<oldDelta<<" -> "<<step<<" m/s^2\n";
                        check(step<2.2,"engine discontinuity");
                        check(dw<2.,"stick reset");
                        check((cc-a->camera().rot.forward()).length()<.05,"camera discontinuity");
                    }
                }
                (old?ap:an)=accel;
            }
            check(now.blend==previous.blend&&now.cool==previous.cool&&now.mode==previous.mode,"timing modified");
            if(k<0)check((now.pos-previous.pos).length()<1.e-7,"cruise modified");
        }
    }
    for(int frame=0;frame<4;++frame){
        j.cfg.aircraft=frame;j.reset({0,0,600},Quat::euler(0.,20.*rad,45.*rad));
        auto handsOff=j;JetInput u;u.balance=true;
        for(int k=0;k<120;++k){j.step(u);handsOff.step({});}
        const double delta=2.*std::acos(clamp(std::abs(dot(j.rot,handsOff.rot)),0.,1.))/rad;
        std::cout<<"frame "<<frame<<" 1 s manual trim: "<<delta<<" deg\n";
        check(delta>.01&&delta<1.25,"manual trim too strong or missing");
    }
    check(bool(f),"write seams");
}
}
int main(int argc,char** argv){
    try{if(argc!=3)return 2;run(argv[1],argv[2]);}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
