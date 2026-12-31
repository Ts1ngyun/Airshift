#pragma once
// Shared pilot inputs for deterministic free-flight tests. No position,
// rotation, health or motion of the opponent is modified by this controller.
#include "RangeSession.h"
namespace duel_input {
using namespace air;
inline double axis(double x){return clamp(x,-1,1);}
inline JetInput human(const RangeSession& g,int kind,int sign,double height,double sec){
    const auto& j=g.jet;
    auto pos=j.pos;auto f=j.rot.forward();
    double bank=std::atan2(-j.rot.right().z,j.rot.up().z),pitch=std::asin(clamp(f.z,-1.,1.));
    JetInput u;u.analogYaw=u.analogPitch=u.analogRoll=true;
    const auto& t=g.traffic.targets.front();
    auto to=t.pos-pos;double h=j.viewHeading(),side=std::remainder(std::atan2(to.y,to.x)-h,2.*pi);
    const double level=clamp((height-pos.z)*.006-j.vel.z*.006,-.48,.42);
    double tilt=(kind==0?.90:kind==1?1.3:kind==2?1.44:kind==3?.6:kind==4?1.12:1.4)*sign;
    double turn=sign*(kind==0?.45:kind==1?.78:kind==2?.96:kind==3?.62:.88);
    if(kind==5||kind==6||kind==7){
        double lead=kind==6?-.27:kind==7?1.7:.52;
        to+=t.vel*lead;
        side=std::remainder(std::atan2(to.y,to.x)-h,2.*pi);
        tilt=clamp(side*2.1,-1.36,1.36);
        turn=clamp(side*2.1,-1.,1.);
    }
    if(sec<2.5){tilt=0;turn=0;}
    const double target=kind>=5&&std::abs(side)<.75?clamp(std::asin(to.unit().z),-.34,.36):level;
    const double v=clamp((target-pitch)*2.6,-.94,.94);
    u.roll=axis(1.85*std::remainder(tilt-bank,pi*2)-j.rollRate*.4);
    u.pitch=axis(1.69*(v*std::cos(bank)+turn*std::sin(bank))-.5*j.pitchRate);
    u.yaw=axis(2.7*(turn*std::cos(bank)-v*std::sin(bank))-.58*j.yawRate);
    u.throttle=kind==4?-.5:1.;
    u.boost=(kind==2||kind==7)&&!j.hot;
    return u;
}

} // namespace duel_input
