// The keyboard, replay version and PC collective are tested together. No
// recording, controller contents or pilot name are needed by this fixture.
#include "Controls.h"
#include "Hangar.h"
#include "RangeSession.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <iomanip>
#include <memory>
namespace {
using namespace air;
namespace fs=std::filesystem;
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
constexpr double z0=250.;
void run(const fs::path& data,const fs::path& output){
    fs::create_directories(output);
    Jet base;Pilot p;
    check(p.load(data,{})&&base.load(data/"curves.dat"),"bundled pilot or PC table missing");
    hangar::firstFlight(p.opt);p.opt.setAircraft(2);
    RawInput w,s,ws;w.key('W',true);s.key('S',true);ws=w;ws.key('S',true);
    for(int slot:{0,1}){
        p.setPreset(slot);
        check(p.sample(w).flight.throttle==1.&&p.sample(s).flight.throttle==-1.&&p.sample(ws).flight.throttle==0.,"W/S mapping");
    }
    std::ofstream o(output/"collective.csv"),v(output/"p11-relative.csv");
    o<<"version,craft,command,pitch,bank,elapsed_s,rise_m,vz_mps,rpm,control\n";
    v<<"version,time,observed_hud_m,observed_change,estimated_change\n";
    std::ofstream history(output/"collective-switch.csv");
    history<<"version,initial_key,pitch,bank,elapsed_s,applied_key,rise_m,vz_mps,rpm\n"<<std::setprecision(9);
    o<<std::setprecision(9);
    for(int frame:{1,2,3})for(int pitch:{-60,-35,-15,0,15,24})for(int bank:{0,35})for(int key:{1,-1}){
        auto old=base,n=base;
        old.cfg=n.cfg=p.opt.craft[frame];old.cfg.legacyCollective=true;
        const auto rot=Quat::euler(0.,pitch*rad,bank*rad);
        for(auto j:{&old,&n})j->reset({0.,0.,z0},rot,0.);
        auto u=p.sample(key>0?w:s).flight;
        const auto reverse=p.sample(key>0?s:w).flight;
        int crossed=0;
        for(int tick=1;tick<=960;++tick){
            const auto cmd=tick<=480?u:tick<=780?reverse:JetInput{};
            for(auto j:{&old,&n}){
                const auto before=j->vel;
                j->step(cmd);
                check(j->pos.valid()&&j->vel.valid()&&(j->vel-before).length()<1.,"velocity jump");
                if(frame==2)check(j->rpm>=200.-1.e-6&&j->rpm<=5000.+1.e-6,"rotor rpm out of range");
                if(frame==2&&(tick%6==0||(tick>480&&tick<=690&&key*j->vel.z<0.&&key*before.z>=0.))){
                    history<<(j==&old?"0212":"0213")<<','<<key<<','<<pitch<<','<<bank<<','<<tick*dt<<','
                           <<cmd.throttle<<','<<j->pos.z-z0<<','<<j->vel.z<<','<<j->rpm<<'\n';
                }
                if(tick==30||tick==60||tick%120==0)o<<(j==&old?"0212":"0213")<<','<<frame<<','<<key<<','<<pitch<<','<<bank<<','<<tick*dt<<','<<j->pos.z-z0<<','<<j->vel.z<<','<<j->rpm<<','<<j->throttle<<'\n';
            }
            if(frame!=2)check((old.pos-n.pos).length2()==0.&&(old.vel-n.vel).length2()==0.,"other aircraft altered");
            if(frame!=2||bank)continue;
            if(tick==120&&std::abs(pitch)<=15){
                check(key*n.vel.z>0.,"upright lift band");
                if(pitch==0)check(key*(n.pos.z-old.pos.z)>1.,"collective response not restored");
            }
            if(tick==480&&pitch<=-60&&key>0)check(n.vel.z<0.,"vertical dive still generates lift");
            if(tick>480&&key*n.vel.z<0.&&!crossed)crossed=tick;
        }
        if(frame==2&&bank==0&&std::abs(pitch)<=15)check(crossed>480&&crossed<690,"reversal too slow");
    }
    check(bool(history),"collective switch history");
    // Recreate the sourceOptics manoeuvre with today's collective. Keep the
    // physical fire ray invariant under all third-person projection changes.
    // The changed height also changes seat feedback from the vertical-speed
    // channel, so compare by projecting the current ray, not by reusing a
    // recorded world position from the earlier flight model.
    {
        auto j=base;
        j.cfg=p.opt.craft[2];j.cfg.shake=true;
        j.reset({0,0,430},{},0.);
        auto archive=j;archive.cfg.legacyCollective=true;
        for(int t=0;t<140;++t){
            JetInput u;
            u.roll=t>=8&&t<116?1.:t>=126?-1.:0.;
            u.yaw=t>=22;u.pitch=t>=1&&t<132;
            u.throttle=t<92?1.:-1.;
            u.boost=true;u.view=t==125;
            j.step(u,j.pos.z);
            archive.step(u,archive.pos.z);
            check(std::abs(dot(j.rot,archive.rot))>1.-1.e-10,"W/S changed angular inputs");
            const auto ray=j.camera();
            check(ray.pilot==(t>=125),"seat transition delayed");
            if(t==105)check(std::abs(archive.pos.z-j.pos.z)>.10,"current collective was bypassed");
            for(double aspect:{4./3.,16./9.,21./9.})for(double hfov:{80.,120.}){
                const auto image=j.camera(1.,{},aspect,hfov);
                check((ray.aimDir-image.aimDir).length()<1.e-10&&
                      (ray.aimOrigin-image.aimOrigin).length()<1.e-9,"lens affected firing solution");
                if(image.pilot)
                    check(std::abs(dot(image.rot,image.bodyRot))>1.-1.e-10,"level horizon leaked into rolled cockpit");
                else check(std::abs(image.hfov(aspect)-hfov)<1.e-8,"incorrect chase lens");
                double x=0.,y=0.;
                check(image.project(ray.aimOrigin+ray.aimDir*300.,1080.*aspect,1080.,x,y),"fire ray facing behind pilot");
                check(std::hypot(x-1080.*(.5*aspect+image.sightX+image.pulseX),
                                 y-1080.*(.5-image.sightY-image.pulseY))<1.e-6,"sight drift during collective change");
            }
        }
    }
    // Short taps, neutral, held brake and tuned rise/descent must remain
    // distinct after the PC input and rotor terms were separated.
    std::ofstream tap(output/"pulses.csv");
    tap<<"axis,duration_s,scale_percent,end_vz,coast_vz,brake_vz,coast_rise,brake_rise\n";
    for(int sign:{1,-1})for(int held:{12,30,60,120,240}){
        double previous=-1.e9;
        for(int power:{55,100,145}){
            auto j=base;j.cfg=p.opt.craft[2];j.reset({0,0,z0},{},0.);
            if(sign>0)j.cfg.liftPower=power;else j.cfg.descentPower=power;
            auto u=p.sample(sign>0?w:s).flight;
            for(int i=0;i<held;++i)j.step(u);
            const double atRelease=j.vel.z;
            check(sign*atRelease>previous&&sign*atRelease>0.,"non-monotonic tuned collective");
            previous=sign*atRelease;
            auto stopped=j;
            JetInput brake;brake.brake=true;
            for(int i=0;i<120;++i){j.step({});stopped.step(brake);}
            tap<<sign<<','<<held*dt<<','<<power<<','<<atRelease<<','<<j.vel.z<<','<<stopped.vel.z<<','<<j.pos.z-z0<<','<<stopped.pos.z-z0<<'\n';
            check(std::abs(stopped.vel.z)<.35&&std::abs(stopped.vel.z)<std::abs(atRelease)*.02,"brake did not arrest vertical motion");
            check(std::abs(j.rpm-3000.)<100.,"RPM did not converge to trim");
            check(std::abs(j.vel.z)<32.&&j.pos.valid(),"runaway after release");
        }
    }
    check(bool(tap),"tap log write");
    // P11: W begins at 30.10. Use the same neutral entry and shallow pitch
    // for both versions. The actual pre-window vertical rate is unknown.
    // Only relative changes of the 33.9–34.7 HUD scale are compared.
    constexpr int heights[]={250,255,259,264,268};
    double errors[2]{};
    for(int version=0;version<=1;++version){
        auto j=base;j.cfg=p.opt.craft[2];j.cfg.legacyCollective=!version;
        j.reset({0,0,z0},Quat::euler(0,-12.*rad,0),0.);
        auto u=p.sample(w).flight;
        for(int i=0;i<456;++i)j.step(u);
        const double mark=j.pos.z;
        for(int i=0;i<=96;++i){
            if(i%24==0){
                const auto predicted=j.pos.z-mark;
                const int h=heights[i/24];
                errors[version]+=std::abs(predicted-(h-heights[0]));
                v<<(version?"0213":"0212")<<','<<33.9+i*dt<<','<<h<<','<<h-heights[0]<<','<<predicted<<'\n';
            }
            u.roll=(i>=10&&i<34)?1.:i>=56?-1.:0.;
            j.step(u);
        }
        errors[version]/=4;
    }
    check(errors[1]<errors[0]&&errors[1]<1.5,"worse fit to the cockpit HUD change");
    auto session=std::make_unique<RangeSession>();std::string error;
    check(session->load(data,error),"session tables");
    for(bool archive:{false,true}){
        auto options=p.opt;options.course=Training::defence;options.legacy213=archive;
        session->reset(options);
        check(session->drill.pilot.body.cfg.legacyCollective==archive,"AA pilot used a different law");
        options.course=3;options.opponent=2;options.setAircraft(2);
        session->reset(options);
        check(session->jet.cfg.legacyCollective==archive,"replay rotor flag");
    }
    check(o&&v,"write");
    std::cout<<"PASS collective, relative height MAE (4 samples): "<<errors[0]<<" -> "<<errors[1]<<" m\n";
}
}
int main(int argc,char** argv){
    try{if(argc!=3)return 2;run(argv[1],argv[2]);}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
