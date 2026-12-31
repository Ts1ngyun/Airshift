#include "Controls.h"
#include "Settings.h"
#include "RangeSession.h"
#include <iostream>
#include <filesystem>
#include <stdexcept>
#include <memory>
namespace {
using namespace air;
using A=Act;
using K=PlanKind;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void trials(const std::filesystem::path& dir,const std::filesystem::path& out){
    std::filesystem::create_directories(out);
    auto file=out/"controls.cfg";
    Pilot p;check(p.load(dir,file),"pilot");
    p.setPreset(1);p.opt.craft[0].invertY=true;
    const auto air=p.mapping();
    const auto a0=p.exportPlan(K::Bindings),s0=p.exportPlan(K::Sensitivity);
    p.opt.course=Training::defence;
    check(p.bindingRows()==18,"AA bindable actions");
    check(p.mapping()[size_t(A::More)][0]=='W'&&p.mapping()[size_t(A::Power)][0]==32,"default drive");
    for(int key:{'Q'+0,'E'+0,38,40,160,161,162,164,165,5,6,88,86}){
        RawInput r;r.key(key,true);auto cmd=p.sample(r);
        check(cmd==Command{},"aircraft action leaked into AA command");
    }
    RawInput r;r.key('W',true);r.key('D',true);r.dx=24;r.dy=-14;r.key(2,true);
    auto cmd=p.sample(r);
    check(cmd.flight.throttle==1.&&cmd.flight.yaw==1.&&cmd.flight.zoom&&cmd.flight.dx==24&&cmd.flight.dy==-14,"drive and aim");
    check(!cmd.flight.pitch&&!cmd.flight.roll&&!cmd.flight.balance&&!cmd.flight.boost,"no aircraft axes");
    check(!p.rebind(A::RollL,0,'O'),"cannot assign aircraft function to vehicle");
    check(p.rebind(A::More,0,'Y')&&p.rebind(A::Power,1,'I')&&p.rebind(A::Shoot,1,'B'),"custom keys");
    p.opt.training.sensitivity=87;p.opt.training.scopeSensitivity=56;p.opt.training.invertTurret=true;
    for(int layout:{1,2,3}){
        RawInput pad;pad.connected=true;
        p.opt.training.padLayout=layout;p.opt.training.deadzone=21;
        pad.rx=.75;check(p.sample(pad)==Command{},"must arm from neutral");
        pad.rx=0;p.sample(pad);
        if(layout==2){pad.ry=.8;pad.rx=-.7;pad.lx=.4;pad.ly=.4;}
        else{if(layout==3)pad.rt=.8;else pad.ly=.8;pad.lx=-.7;pad.rx=.4;pad.ry=.4;}
        auto g=p.sample(pad);
        check(g.flight.throttle>0&&g.flight.yaw<0&&g.flight.dx>0&&g.flight.dy<0&&!g.fire,"separate drive and turret sticks");
        check(!g.flight.roll&&!g.flight.pitch&&!g.flight.boost&&!g.flare,"no pad flight channels");
        pad.key('Y',true);pad.key('D',true);g=p.sample(pad);
        check(g.flight.throttle==1.&&g.flight.yaw==1.,"keyboard override");
    }
    check(p.storePlan(K::Bindings,2,"驾驶与火控")&&p.storePlan(K::Sensitivity,3,"瞄具微调"),"save both");
    check(p.usePlan(K::Bindings,0)&&p.usePlan(K::Sensitivity,0)&&p.label(A::More)=="W"&&!p.opt.training.invertTurret&&!p.opt.training.padLayout&&p.opt.training.deadzone==12,"AA default");
    check(p.usePlan(K::Bindings,2)&&p.usePlan(K::Sensitivity,3)&&p.label(A::More)=="Y"&&p.opt.training.invertTurret,"AA restore");
    check(p.save(file),"write AA");
    Pilot q;check(q.load(dir,file)&&q.gunner()&&q.mapping()==p.mapping()&&q.opt.training.padLayout==3&&q.opt.training.deadzone==21&&q.activePlan(K::Bindings)==2&&q.activePlan(K::Sensitivity)==3,"disk AA");
    q.opt.course=2;
    check(q.mapping()==air&&q.exportPlan(K::Bindings)==a0&&q.exportPlan(K::Sensitivity)==s0,"air settings must remain identical");
    q.opt.course=Training::defence;
#ifndef AIRSHIFT_DRIVER_ONLY
    Settings panel;panel.tab=4;
    auto rows=panel.rows(q);
    check(rows.size()==19,"filtered binding list");
    for(const auto& row:rows)check(row.name.find("横滚")==std::string::npos&&row.name.find("俯仰")==std::string::npos,"flight action in AA list");
    panel.row=5;panel.adjust(q,0);check(panel.capturing&&panel.captureKey(q,'U')&&q.label(A::Power)=="U","AA row maps to brake");
    auto sim=std::make_unique<RangeSession>();std::string message;
    check(sim->load(dir,message),"session");
    q.opt.training.invertTurret=false;sim->reset(q.opt);
    auto yaw=sim->drill.gunYaw,pitch=sim->drill.gunPitch;
    for(int k=0;k<240;++k){
        Command foreign;foreign.flight.pitch=foreign.flight.roll=1.;foreign.flight.boost=foreign.flare=true;
        sim->step(foreign);
    }
    check(std::abs(sim->drill.gunYaw-yaw)<1.e-6&&std::abs(sim->drill.gunPitch-pitch)<1.e-6&&sim->ord.flareLeft==0.,"forced flight input ignored");
    const auto pos=sim->jet.pos;const auto heading=sim->drill.heading;
    for(int i=0;i<90;++i){Command move;move.flight.dx=2;move.flight.dy=-2;sim->step(move);}
    check((sim->jet.pos-pos).length()<1.e-7&&heading==sim->drill.heading&&sim->drill.gunYaw>yaw&&sim->drill.gunPitch>pitch,"turret only");
    // Retain the old uncapped exterior and servo response on tape 13.
    q.opt.legacy215=true;
    // Delta integration commutes across different render schedules and
    // large wraps. A tiny final twitch must not reveal a queued turn.
    const double f=.108*rad*q.opt.training.sensitivity*.01;
    for(int steps:{1,2,7,43,128}){
        sim->reset(q.opt);
        const auto& d=sim->drill;
        const double initial=d.gunYaw,tilt=d.gunPitch;
        for(int i=0;i<steps;++i){
            Command pan;pan.flight.dx=7.1/(f*steps);pan.flight.dy=-.15/(f*steps);
            sim->step(pan);
        }
        check(std::abs(std::remainder(d.gunYaw-initial-7.1,2.*pi))<1e-8&&std::abs(d.gunPitch-tilt-.15)<1e-8,"lost external motion");
        const auto frame=sim->displayCamera(.02,1080,1920);
        const auto saved=frame.rot;
        double sx,sy;
        check(frame.project(frame.aimOrigin+frame.aimDir*430.,1920,1080,sx,sy)&&std::hypot(sx-960.,sy-1080.*(.5-frame.sightY))<1e-5&&frame.sightY>.09&&frame.sightY<.266,"chase sight drift");
        for(int i=0;i<45;++i){
            sim->step({});
            const auto eye=sim->displayCamera(.82,1080,1920);
            check(std::abs(dot(eye.rot,saved))>1.-1e-10&&std::abs(d.yawRate)+std::abs(d.pitchRate)<1e-8,"camera continued after mouse stopped");
        }
        Command fine;fine.flight.dx=-1.;sim->step(fine);
        check(std::abs(std::remainder(d.gunYaw-initial-7.1+f,2*pi))<1.e-8,"fine reverse");
    }
    sim->reset(q.opt);
    double peak=0.;
    for(int i=0;i<720;++i){
        Command slew;slew.flight.view=!i;slew.flight.zoom=(i/90)%2;
        slew.flight.dx=i%160<80?32.:-32.;slew.flight.dy=i%180<90?18.:-18.;
        if(i==350)slew.select=2;
        sim->step(slew);
        for(int w:{1280,1920,2560}){
            const auto eye=sim->displayCamera(.65,1080,w);
            double x=0.,y=0.;
            check(eye.pilot&&eye.project(eye.aimOrigin+eye.aimDir*430.,w,1080,x,y),"turret sight projection");
            const double r=std::hypot(x-w*.5,y-540.);
            check(r<=1080*Drills::opticTravel+1.e-7,"first-person bore escaped centre");
            peak=std::max(peak,r);
        }
    }
    check(peak>12.,"nominal telescope travel never reached");
    std::cout<<"PASS 2160 turret sweep projections max "<<peak<<" px at 1080p\n";
    // Hold RMB across both seat changes. Leave a large pending request in
    // the internal servo before switching out and reversing by one count.
    for(int gain:{10,87,250})for(bool inverted:{false,true}){
        auto& cfg=q.opt.training;
        cfg.sensitivity=gain;cfg.invertTurret=inverted;
        cfg.scopeSensitivity=inverted?160:10;
        cfg.aaFov=inverted?120:80;
        sim->reset(q.opt);
        const auto& d=sim->drill;
        RawInput raw;
        auto tick=[&](){
            sim->step(q.sampleTick(raw,1,0,(sim->ticks+1)*dt,0.,sim->jet.pilot));
            raw.consumed();
        };
        const double count=.108*rad*gain*.01;
        const double vertical=inverted?count:-count;
        auto outside=[&](double expectedYaw,double expectedPitch){
            check(d.directView&&!d.optics&&!d.aiming&&!d.steering.zoom&&!d.oldZoom&&!d.zoom&&
                  !sim->jet.pilot&&!sim->jet.zoom,"outside RMB or zoom residue");
            check(std::abs(d.gunYaw-expectedYaw)<1.e-9&&std::abs(d.gunPitch-expectedPitch)<1.e-9,
                  "external count or inversion lost");
            for(double alpha:{0.,.01,.5,1.}){
                const auto frame=sim->displayCamera(alpha,1080,1920);
                check(!frame.pilot&&!frame.zoom&&std::abs(frame.hfov(16./9.)-cfg.aaFov)<1.e-9&&
                      (frame.aimDir-d.aimDir(sim->jet)).length()<1.e-9,"interpolated scope residue");
            }
        };
        const double start=d.gunPitch;
        raw.key(2,true);raw.move(15.,-8.);tick();
        outside(15.*count,start-8.*vertical);
        raw.key('C',true);tick();raw.key('C',false);
        for(int i=0;i<24;++i)tick();
        check(d.optics&&d.aiming&&d.zoom==1.&&sim->camera().pilot,"RMB held into cabin");
        const auto chase=sim->displayCamera(.5,1080,1920,-1);
        check(!chase.pilot&&!chase.zoom&&std::abs(chase.hfov(16./9.)-cfg.aaFov)<1.e-9,"observer zoom leak");
        raw.move(3000.,0.);tick();
        check(std::abs(d.demandYaw-d.gunYaw)>.01,"missing servo backlog");
        const double endYaw=d.gunYaw-count,endPitch=d.gunPitch+vertical;
        raw.key('C',true);raw.move(-1.,1.);tick();
        outside(endYaw,endPitch);
        raw.key('C',false);
        for(int i=0;i<20;++i){tick();outside(endYaw,endPitch);}
        raw.key(2,false);tick();outside(endYaw,endPitch);
    }
    q.opt.legacy215=false;
    int sweeps=0;
    for(int slot:{1,2})for(int seat:{0,1,2})for(int direction:{-1,1})for(int gain:{10,100,250}){
        auto& opt=q.opt;auto& cfg=opt.training;
        cfg.sensitivity=gain;cfg.scopeSensitivity=50;cfg.invertTurret=false;
        cfg.aaHealth=cfg.heavyHealth=0;
        sim->reset(opt);const auto& d=sim->drill;
        auto tick=[&](double x,double y,bool toggle=false){
            Command c;c.select=slot;c.flight.dx=x;c.flight.dy=y;
            c.flight.view=toggle;c.flight.zoom=seat==2;sim->step(c);
        };
        tick(0.,0.,seat!=0);
        for(int i=0;i<24;++i)tick(0.,0.);
        const double y0=d.gunYaw,p0=d.gunPitch;
        const double capX=(slot==1?120.:45.)*dt*rad,capY=(slot==1?90.:45.)*dt*rad;
        tick(direction*1.e5,-direction*1.e5);
        check(std::abs(d.gunYaw-y0-direction*capX)<1.e-10&&std::abs(d.gunPitch-p0-direction*capY)<1.e-10,
              "per-tick limit or pre-wrap sign");
        const auto aim=sim->camera().aimDir;
        const auto ray=sim->camera().rot;
        for(int idle=0;idle<=60;++idle){
            if(idle)tick(0.,0.);
            check(d.directView&&d.gunYaw==d.demandYaw&&d.gunPitch==d.demandPitch,"stored servo travel");
            if(idle)check(!d.yawRate&&!d.pitchRate,"residual velocity after stop");
            for(double alpha:{0.,.35,1.}){
                const auto eye=sim->displayCamera(alpha,1080,1920);
                double x=0.,y=0.;
                check(eye.project(eye.aimOrigin+eye.aimDir*430.,1920.,1080.,x,y)&&
                      std::hypot(x-960.,y-540.)<1.e-6,"bore projection drift on stop");
                check((eye.aimDir-aim).length()<1.e-9&&std::abs(dot(ray,eye.rot))>1.-1.e-10,
                      "rendered motion after the last delta");
                ++sweeps;
            }
        }
        const double fine=.108*rad*gain*.01*(seat==2?.5:1.);
        tick(-direction,direction);
        check(std::abs(d.gunYaw-y0-direction*(capX-fine))<1.e-9&&
              std::abs(d.gunPitch-p0-direction*(capY-fine))<1.e-9,"instant reversal");
    }
    q.opt.training.sensitivity=100;q.opt.training.scopeSensitivity=65;
    for(int count:{1,2,4,8})for(bool inside:{false,true}){
        sim->reset(q.opt);Command c;c.flight.view=inside;sim->step(c);
        RawInput raw;
        const double end=12.;
        raw.move(count*7.,0.,end-.0001);
        for(int n=0;n<count;++n)sim->step(q.sampleTick(raw,count,n,end,.73,inside));
        raw.consumed();
        const auto at=sim->drill.gunYaw;
        check(std::abs(at-count*7.*.108*rad)<1.e-9,"coalesced reports lost to fractional clock");
        sim->step(q.sampleTick(raw,1,0,end+dt,.73,inside));
        raw.consumed();
        check(!sim->drill.yawRate&&sim->drill.gunYaw==at,"coalesced report replayed after stop");
    }
    std::cout<<"PASS centred AA both seats and magnification, "<<sweeps
             <<" projections, clipped stroke, zero idle travel and reverse, 15-120 Hz\n";
    std::cout<<"PASS held RMB, first-frame seat exit, turret sensitivity 10/87/250, both vertical directions\n";
#endif
    std::cout<<"PASS independent 18-action ground profile, inactive flight keys, 4+4 slots and restore\n";
}
}
int main(int argc,char** argv){
    try{if(argc!=3)return 2;trials(argv[1],argv[2]);}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
