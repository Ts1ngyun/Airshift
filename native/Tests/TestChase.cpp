// Airshift · active 120 Hz chase, seat cuts, focus and repeated-roll checks.
// LensSweep checks a frozen rig. This drives the same live eye used for play.
#include "RangeSession.h"
#include "Hangar.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {
using namespace air;
namespace fs=std::filesystem;
void demand(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
double angle(Quat q){return 2.*std::atan2(std::hypot(q.x,q.y,q.z),std::abs(q.w))/rad;}
double diff(Quat a,Quat b){return angle(a.conj()*b);}
void run(const fs::path& root,const fs::path& report) {
    fs::create_directories(report);
    RangeSession g;Pilot pilot;std::string issue;
    demand(g.load(root,issue)&&pilot.load(root,{}),"load flight inputs");
    hangar::firstFlight(pilot.opt);
    std::ofstream series(report/"live.csv"),summary(report/"chase.csv");
    summary<<std::setprecision(9)<<"craft,follow_pct,frames,largest_relative_angle_deg,largest_body_step_deg,largest_eye_step_deg,largest_screen_step_px,largest_aim_error_px,first_seat_error_deg\n";
    series<<"craft,time_s,body_roll_deg,eye_roll_deg,relative_deg,eye_delta_deg,screen_x,screen_y,sight_x,sight_y\n";
    unsigned frames=0;
    double greatest=0,peak=0;
    for(int type=0;type<4;++type){
        pilot.opt.setAircraft(type);
        auto& j=g.jet;
        for(int gain:{0,1,25,50,99,100,150}) {
            pilot.opt.craft[type].follow=gain;
            g.reset(pilot.opt);
            j.reset({0.,0.,490.});
            double off=0,maxBody=0,maxView=0,maxSight=0,maxScreen=0,maxIn=0;
            auto prev=g.displayCamera(1.,1080,1920);
            double px=0,py=0;
            constexpr int count=2160;
            for(int i=0;i<count;++i){
                JetInput in;
                if(i<180)in.roll=1.;
                if(i>=215&&i<433)in.roll=-1.;
                if(i>=475&&i<720){in.yaw=.65;in.roll=.49;}
                if(i>=785&&i<1250)in.pitch=1.;
                if(i>=1250&&i<1610){in.pitch=-1.;in.roll=.7;in.yaw=-.62;}
                if(i>=1610&&i<1765)in.roll=-.87;
                if(i>=1880)in.balance=true;
                j.step(in);
                const Camera c=g.displayCamera(1.,1080,1920);
                const auto reference=g.camera(1.);
                demand(c.pos.valid()&&c.bodyPos.valid()&&std::abs(c.rot.length2()-1.)<1.e-9,"unstable chase");
                demand(std::abs(c.hfov(16./9.)-pilot.opt.training.airFov)<1.e-9,"uncommanded FOV change");
                demand((c.aimDir-reference.aimDir).length()<1.e-9&&
                       (c.aimOrigin-reference.aimOrigin).length()<1.e-8,"observer steer fed back to fire");
                const double separation=diff(c.rot,c.bodyRot);
                off=std::max(off,separation);
                const double bstep=diff(prev.bodyRot,c.bodyRot),estep=diff(prev.rot,c.rot);
                maxBody=std::max(maxBody,bstep);maxView=std::max(maxView,estep);
                const Camera seat=g.displayCamera(1.,1080,1920,1);
                demand(seat.pilot&&!j.pilot&&std::abs(seat.vfov-55.)<1.e-9,"coach seat leak");
                maxIn=std::max(maxIn,diff(seat.rot,c.bodyRot));
                double sx=0,sy=0,bodyX=0,bodyY=0;
                demand(c.project(c.aimOrigin+c.aimDir*300.,1920,1080,sx,sy),"sight left front hemisphere");
                demand(c.project(c.bodyPos,1920,1080,bodyX,bodyY),"chase lost aircraft");
                maxSight=std::max(maxSight,std::hypot(sx-960.-1080*(c.sightX+c.pulseX),sy-540.+1080*(c.sightY+c.pulseY)));
                if(i>0)maxScreen=std::max(maxScreen,std::hypot(bodyX-px,bodyY-py));
                if(gain==100&&i%4==0){
                    const double bank=std::atan2(-c.bodyRot.right().z,c.bodyRot.up().z)/rad;
                    series<<type<<','<<i*dt<<','<<bank<<','<<c.viewAngles().z<<','<<separation<<','<<estep
                          <<','<<bodyX<<','<<bodyY<<','<<sx<<','<<sy<<'\n';
                }
                prev=c;px=bodyX;py=bodyY;
                ++frames;
            }
            summary<<type<<','<<gain<<','<<count<<','<<off<<','<<maxBody<<','<<maxView<<','<<maxScreen
                   <<','<<maxSight<<','<<maxIn<<"\n"<<std::flush;
            greatest=std::max(greatest,maxView);peak=std::max(peak,maxScreen);
            demand(maxView<6.5&&maxScreen<16.,"abrupt camera change or single-tick recenter");
            demand(gain>0||off<1.e-6,"0% lost rigid fallback");
            demand(gain!=100||off>(type==0?1.:20.),"camera locked to body");
            demand(maxIn<1.e-7,"seat cut had a horizon-level frame");
            demand(maxSight<(gain==0?.708:1.e-6),"sight and shot disagree");
        }
        g.reset(pilot.opt);
        j.cfg.follow=100.;
        for(bool tap:{false,true}){
            j.cfg.zoomTap=tap;
            j.reset({0,0,360.});
            JetInput q;q.zoom=true;
            for(int k=0;k<100;++k){j.step(q);if(tap)q.zoom=false;}
            auto c=g.displayCamera(1.,1080,1920);
            if(!type) demand(!c.pilot&&c.zoom>.99,"F-45 shoulder missing");
            else demand(c.pilot,"rotor used shoulder instead of cabin");
            if(type&&tap)demand(c.zoom<.01,"rotor seat skipped first magnification level");
            if(!type){
                q.zoom=false;j.step(q);q.view=true;j.step(q);
                const auto seated=g.displayCamera(1.,1080,1920);
                demand(seated.pilot&&seated.zoom==0.,"shoulder carried into seat");
                const auto panel=seated.cabinFit;
                q.view=false;q.zoom=true;
                for(int k=0;k<105;++k){
                    j.step(q);if(tap)q.zoom=false;
                    c=g.displayCamera(1.,1080,1920);
                    demand((c.cabinFit-panel).length()<1.e-10,"optical zoom moved the physical cockpit");
                }
                demand(c.zoom>.99,"no cockpit zoom");
            }
        }
        j.reset({0,0,400.});j.cfg.zoomTap=true;j.cfg.cameraReturn=true;
        JetInput q;q.roll=.95;
        for(int k=0;k<70;++k)j.step(q);
        q.view=true;j.step(q);
        auto cut=g.displayCamera(.37,1080,1920);
        demand(cut.pilot&&diff(cut.rot,cut.bodyRot)<1.e-6,"C cut lost bank");
        q={};q.look=true;q.dx=3.;q.dy=-2.;
        for(int k=0;k<33;++k)j.step(q);
        if(type==0||type==3)demand(j.observing()&&!j.rear,"no headlook");
        else demand(j.rear&&!j.observing(),"rear check unavailable");
        for(int k=0;k<36;++k)j.step({});
        demand(!j.rear&&!j.observing()&&std::hypot(j.lookYaw,j.lookPitch)<1.e-7,"return failed");
        if(type==1){
            j.reset({0,0,365.});j.cfg.shake=true;
            double idle=0;
            for(int k=0;k<720;++k) {
                j.step({});
                const auto c=g.displayCamera(1.,1080,1920);
                idle=std::max(idle,std::hypot(c.pulseX,c.pulseY));
            }
            demand(idle<1.e-12,"scout is vibrating without a hit");
        }
    }
    std::cout<<"PASS Chase "<<frames<<" samples; largest camera change "<<greatest<<" deg/tick; largest body-centre step "<<peak<<" px/1080p\n";
}
}
int main(int argc,char** argv){
    try{demand(argc==3,"TestChase <Flight> <destination>");run(argv[1],argv[2]);return 0;}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
