#include "Sensitivity.h"
#include <cmath>
#include <sstream>
namespace air {
namespace {
Jet neutral(const Jet& source,const JetConfig& config,bool alternate){
    auto j=source;
    j.cfg=config;
    // Hold the requested viewing mode throughout. Entry into the seat and
    // the transition of the zoom lens are separate commands in gameplay.
    j.cfg.zoomTap=false;
    j.reset({0,0,400.});
    if(alternate&&(config.aircraft==0||config.aircraft==3)){
        // Let the actual switch logic settle first. Never advance the live
        // aircraft, change its cooldown or feed the result back into input.
        JetInput u;u.mode=true;j.step(u);
        for(int n=0;n<720&&(j.mode==JetMode::Entering||j.mode==JetMode::Leaving);++n)j.step({});
        if(j.vertical)j.vel={};
    }
    return j;
}
AxisTrace simulate(Jet j,int view,SampleInput input,double counts,bool linkedRoll=false){
    const bool plotRoll=j.cfg.mouseRoll||(j.cfg.mixedAxis&&linkedRoll);
    AxisTrace t;
    j.pilot=view==1||view==2;j.zoom=view>=2?1.:0.;
    const double signInput=counts<0?-1.:1.;
    for(int i=0;i<AxisTrace::press+AxisTrace::coast;++i){
        JetInput u;u.zoom=view>=2;
        if(i<AxisTrace::press){
            switch(input){
                case SampleInput::MouseY:u.dy=counts/AxisTrace::press;break;
                case SampleInput::MouseX:u.dx=counts/AxisTrace::press;break;
                case SampleInput::PitchKey:u.pitch=signInput;break;
                case SampleInput::YawKey:u.yaw=signInput;break;
                case SampleInput::RollKey:u.roll=signInput;break;
            }
        }
        j.step(u);
        t.pitch+=j.pitchRate*dt/rad;t.yaw+=j.yawRate*dt/rad;t.roll+=j.rollRate*dt/rad;
        const double axis=input==SampleInput::RollKey?j.rollRate:input==SampleInput::YawKey?j.yawRate:
            input==SampleInput::MouseX?(plotRoll?j.rollRate:j.yawRate):j.pitchRate;
        t.speed[i]=axis/rad;
        t.peak=std::max(t.peak,std::abs(t.speed[i]));
        if(i<AxisTrace::press)t.held+=t.speed[i]*dt;
        else t.tail+=t.speed[i]*dt;
    }
    for(size_t n=0;t.peak>0&&n<t.speed.size();++n)if(std::abs(t.speed[n])>=t.peak*.5){
        t.halfMS=1000.*double(n+1)*dt;break;
    }
    return t;
}
}
AxisTrace measureAxis(const Jet& source,const JetConfig& config,int view,SampleInput input,double counts,bool alternate){
    if(!source.loaded()||config.aircraft<0||config.aircraft>3||!std::isfinite(counts)||
       view<0||view>(config.aircraft==0?3:2))return {};
    return simulate(neutral(source,config,alternate),view,input,counts);
}
void SensitivityMeter::sample(const Jet& jet,const Options& o,SampleInput keyAxis,int counts,bool alternate){
    if(!jet.loaded())return;
    std::ostringstream stamp;stamp<<int(keyAxis)<<' '<<counts<<' '<<alternate<<' ';o.write(stamp);
    if(tag==stamp.str())return;
    tag=stamp.str();
    const auto& config=o.craft[std::clamp(o.aircraft,0,3)];
    const auto base=neutral(jet,config,alternate);
    for(int i=0;i<(config.aircraft==0?4:3);++i){
        vertical[i]=simulate(base,i,SampleInput::MouseY,counts);
        horizontal[i]=simulate(base,i,SampleInput::MouseX,counts,keyAxis==SampleInput::RollKey);
        key[i]=simulate(base,i,keyAxis,counts);
    }
    if(config.aircraft)vertical[3]=horizontal[3]=key[3]={};
}
}
