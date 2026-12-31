// Timed events pass through the regular host input splitter. Same sample
// stream, many render cadences. No physical DPI, latency or OS data assumed.
#include "Sensitivity.h"
#include "RangeSession.h"
#include "Hangar.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace air;
namespace fs=std::filesystem;
int comparisons=0,passes=0;
std::string label;
void expect(bool ok,const char* field){
    ++comparisons;
    if(!ok)throw std::runtime_error(label+" "+field);
}
struct Result {
    Vec3 axes{};
    Quat body{};
    double peak=0.,count=0.,after=0.;
    int pitchTicks=0,rollTicks=0;
};
constexpr double epoch=15.,duration=.7;
Result play(Pilot p,Jet jet,int lens,int pattern,double delta,int hz,int fps){
    Result result;
    FixedClock clock;
    jet.cfg=p.opt.craft[p.opt.aircraft];jet.cfg.zoomTap=false;
    jet.reset({0,0,400.});jet.pilot=lens==1||lens==2;jet.zoom=lens>=2?1.:0.;
    const auto& binds=p.mapping();
    const int up=p.opt.preset==1?binds[size_t(Act::Up)][1]:binds[size_t(Act::Up)][0];
    const int roll=binds[size_t(Act::RollR)][0];
    RawInput raw;
    if(lens>=2)raw.key(binds[size_t(Act::Zoom)][0],true,epoch+.1*dt);
    const int packets=int(std::round(.4*hz));
    double elapsed=0.;int next=0,tick=0;
    bool lifted=false,released=false;
    for(int frame=0;elapsed<duration-1.e-10&&frame<400;++frame){
        const double pace=(fps<0?(frame%2?1.63:.37):1.);
        const double nextTime=std::min(duration,elapsed+pace/std::abs(fps));
        const int steps=clock.advance(nextTime-elapsed);
        elapsed=nextTime;
        if(pattern&& !lifted){
            raw.key(pattern==1?roll:up,true,epoch+.2*dt);
            lifted=true;
        }
        if(pattern&&!released&&elapsed>=.4+.2*dt){
            raw.key(pattern==1?roll:up,false,epoch+.4+.2*dt);
            released=true;
        }
        while(next<packets&&(next+.39)/hz<=elapsed){
            const double amount=delta/packets;
            raw.move(pattern==1?-.55*amount:0.,pattern==2?0.:amount,epoch+(next+.39)/hz);
            ++next;
        }
        if(!steps){raw.deferFlight();continue;}
        for(int n=0;n<steps;++n){
            auto c=p.sampleTick(raw,steps,n,epoch+elapsed,clock.fraction,jet.pilot);
            result.count+=c.flight.dy;
            result.pitchTicks+=c.flight.pitch!=0;result.rollTicks+=c.flight.roll!=0;
            jet.step(c.flight);
            result.axes+=Vec3{jet.pitchRate,jet.yawRate,jet.rollRate}*(dt/rad);
            result.peak=std::max(result.peak,std::abs(jet.pitchRate/rad));
            if(tick>=48)result.after+=jet.pitchRate*dt/rad;
            ++tick;
        }
        raw.consumed();
    }
    result.body=jet.rot;
    expect(tick==84&&next==packets,"all ticks and samples");
    expect(std::abs(result.count-(pattern==2?0.:delta))<1.e-7,"dropped or repeated pointer");
    expect(result.pitchTicks==(pattern==2?48:0)&&result.rollTicks==(pattern==1?48:0),"timed hold");
    ++passes;
    return result;
}
}
int main(int count,char** args){
    try{
        expect(count==3,"TestPointerReplay <Flight> <out>");
        const fs::path data=args[1],out=args[2];
        fs::create_directories(out);
        Jet jet;Pilot p;
        expect(jet.load(data/"curves.dat")&&p.load(data,{}),"data");hangar::firstFlight(p.opt);
        std::ofstream totals(out/"pointer-events.csv");
        totals<<std::setprecision(10)<<"craft,scheme,lens,action,pointer_hz,counts,pitch_deg,yaw_deg,roll_deg,peak_pitch_deg_s,after_pitch_deg,max_fps_delta_deg\n";
        double worst=0.;
        for(int a=0;a<4;++a)for(int scheme:{0,1}){
            p.opt.setAircraft(a);
            expect(p.usePlan(PlanKind::Sensitivity,scheme)&&p.usePlan(PlanKind::Bindings,scheme),"use matching plans");
            for(int view=0;view<(a?3:4);++view)for(int action:{0,1,2}){
                for(int hz:{60,120,125,500,1000})for(double counts:{60.,120.,360.}){
                    if(action==2&&(hz!=120||counts!=120.))continue;
                    label=std::to_string(a)+"/"+std::to_string(view)+"/"+std::to_string(action)+"/"+std::to_string(hz);
                    const auto reference=play(p,jet,view,action,counts,hz,120);
                    if(!action&&hz==120){
                        const auto meter=measureAxis(jet,p.opt.craft[a],view,SampleInput::MouseY,counts);
                        expect(std::abs(meter.pitch-reference.axes.x)<1.e-7&&std::abs(meter.tail-reference.after)<1.e-7,
                               "displayed estimate does not match event path");
                    }
                    double high=0.;
                    for(int rate:{30,60,75,144,165,240,-60,-144}){
                        const auto other=play(p,jet,view,action,counts,hz,rate);
                        const double difference=(other.axes-reference.axes).length();
                        high=std::max(high,difference);
                        expect(difference<1.e-7&&std::abs(reference.peak-other.peak)<1.e-7,"render cadence altered integration");
                        expect((reference.body.up()-other.body.up()).length()<1.e-8&&
                               (reference.body.forward()-other.body.forward()).length()<1.e-8,"render cadence altered attitude");
                    }
                    worst=std::max(worst,high);
                    totals<<a<<','<<scheme<<','<<view<<','<<action<<','<<hz<<','<<reference.count<<','<<reference.axes.x
                       <<','<<reference.axes.y<<','<<reference.axes.z<<','<<reference.peak<<','<<reference.after<<','<<high<<'\n';
                }
            }
        }
        totals.close();expect(bool(totals),"write");
        std::cout<<"Render 30/60/75/120/144/165/240 and jitter at 60/144. Maximum difference for identical time stamps "<<worst<<" deg\n";
        std::cout<<"PASS PointerReplay "<<passes<<" event replays and "<<comparisons<<" assertions\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL PointerReplay "<<e.what()<<'\n';return 1;}
}
