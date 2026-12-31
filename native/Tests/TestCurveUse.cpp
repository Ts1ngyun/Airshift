// Table coverage for the local simulator. Never built into the UE module.
// Counts actual Curve::operator() calls, including constant-valued records.
// A lookup is evidence of sampling, not proof of nonzero output sensitivity.
#include "Jet.h"
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
using namespace air;

int main(int argc,char** argv) try {
    if(argc!=3&&argc!=4)return 2;
    const int only=argc==4?std::stoi(argv[3]):-1;
    if(only<-1||only>3)return 2;
    const fs::path dest(argv[2]);
    if(fs::exists(dest))throw std::runtime_error("Choose a new output directory");
    fs::create_directories(dest);
    std::ofstream out(dest/"samples.csv"),trajectory(dest/"path.csv");
    out<<"phase,frame,name,calls,min_x,max_x,below_range,above_range\n"<<std::setprecision(16);
    trajectory<<"aircraft,segment,tick,mode,blend,h_m,airspeed,pitch_rate,roll_rate,yaw_rate,vfov\n"<<std::setprecision(12);
    // Optional, test-only numeric comparison of body and camera states.
    // One airframe at a time, in a throwaway directory, not in any game save.
    std::ofstream body,view;
    if(only>=0){
        body.open(dest/"body.bin",std::ios::binary);
        view.open(dest/"view.bin",std::ios::binary);
    }
    Jet jet;
    if(!jet.load(fs::path(argv[1])/"curves.dat"))throw std::runtime_error("flight data");
    jet.drainLookups(out,"preparation");
    int total=0;
    for(int kind=0;kind<4;++kind){
        if(only>=0&&kind!=only)continue;
        jet.cfg=JetConfig{};
        jet.cfg.aircraft=kind;
        jet.cfg.fov=55;
        jet.cfg.scoutKeyRoll=100;
        jet.cfg.shake=true;
        jet.reset({-600,60,322},Quat::euler(.26,.07,-.18));
        if(!(jet.ceiling()>0))return 3;
        jet.drainLookups(out,"spawn");
        const auto sample=[&](const Camera& eye){
            if(only<0)return;
            const double airframe[]={jet.pos.x,jet.pos.y,jet.pos.z,jet.vel.x,jet.vel.y,jet.vel.z,
                jet.rot.w,jet.rot.x,jet.rot.y,jet.rot.z,jet.pitchRate,jet.rollRate,jet.yawRate,jet.blend};
            const double camera[]={eye.pos.x,eye.pos.y,eye.pos.z,eye.rot.w,eye.rot.x,eye.rot.y,eye.rot.z,
                eye.aimDir.x,eye.aimDir.y,eye.aimDir.z,eye.aimOrigin.x,eye.aimOrigin.y,eye.aimOrigin.z,
                eye.offsetX,eye.offsetY,eye.vfov,eye.cabinRotation.w,eye.cabinRotation.x,eye.cabinRotation.y,
                eye.cabinRotation.z,eye.cabinShift.x,eye.cabinShift.y,eye.cabinShift.z,eye.sightX,eye.sightY};
            body.write(reinterpret_cast<const char*>(airframe),sizeof(airframe));
            view.write(reinterpret_cast<const char*>(camera),sizeof(camera));
        };
        const auto fly=[&](const char* label,int count,auto script,double agl=324.){
            for(int k=0;k<count;++k){
                JetInput u{};
                script(u,k);
                jet.step(u,agl);
                auto eye=jet.camera(.5);
                if(!jet.pos.valid()||!jet.vel.valid()||!eye.pos.valid()||
                   !(std::abs(jet.rot.length2()-1.)<1.e-7)||!(eye.vfov>0&&eye.vfov<135)) {
                    throw std::runtime_error("nonfinite or invalid state");
                }
                sample(eye);
                ++total;
                if(k%20==0||k+1==count)
                    trajectory<<kind<<','<<label<<','<<jet.ticks<<','<<int(jet.mode)<<','<<jet.blend<<','<<agl<<','
                              <<jet.vel.length()<<','<<jet.pitchRate<<','<<jet.rollRate<<','<<jet.yawRate<<','<<eye.vfov<<'\n';
            }
            jet.drainLookups(out,label);
        };
        fly("trim",120,[](JetInput&,int){});
        fly("external",420,[](JetInput& u,int i){
            u.throttle=i<130?1.:(i<300?.4:0.);
            u.boost=i<200;
            u.pitch=i<74?.78:i<163?-.92:i<194?.42:0.;
            u.roll=i<113?.61:i<245?-.58:0.;
            u.yaw=i<156?.65:i<270?-.67:0.;
            u.dx=1.2*std::sin(.05*i);u.dy=-.74*std::cos(.032*i);
            u.balance=i>310;
        });
        fly("shoulder",180,[](JetInput& u,int i){
            u.zoom=i<150;
            u.dy=.7*std::cos(.06*i);u.dx=-1.05*std::sin(.03*i);
        });
        fly("cockpit",300,[](JetInput& u,int i){
            u.view=i==0||i==287;
            u.look=i>=70&&i<166;
            u.zoom=i>=215&&i<258;
            u.dx=u.look?4.7:.51;
            u.dy=u.look?2.9:-.65;
            u.throttle=i<135?-.7:.64;
        });
        const auto exercise=[](JetInput& u,int i) {
            u.pitch=i<110?.39:i<285?-.41:0.;
            u.roll=i<81?-.46:i<203?.50:0.;
            u.yaw=i<65?.54:i<257?-.45:0.;
            u.balance=i>=307;
            u.throttle=i<290?1.:i<510?-1.:0.;
            u.brake=i>=480&&i<570;
            u.boost=i>=180&&i<261;
            u.dx=.69*std::sin(.05*i);u.dy=-.67*std::cos(.08*i);
        };
        const auto mode=[](JetInput& u,int i){u.mode=i==0;u.balance=true;};
        if(kind==0||kind==3)fly("first_transition",360,mode);
        fly(kind==3?"second_cruise":"vertical",640,exercise,390.);
        if(kind==0||kind==3)fly("second_transition",360,mode);
        fly(kind==0?"second_cruise":"vertical_high",640,exercise,jet.ceiling()-.8);
        if(kind==0){
            fly("third_transition",360,mode);
            fly("vertical_high",640,exercise,jet.ceiling()-.8);
        }
        fly("level",300,[](JetInput& u,int){u.balance=true;});
        // Exercise the actual pointer, seat and projection branches. Never
        // address a table row directly to improve a coverage number.
        const auto settings=jet.cfg;
        for(int axis=0;axis<3;++axis)for(int lens=2;lens<=5;++lens)for(int slot=1;slot<=4;++slot) {
            jet.cfg=settings;
            jet.cfg.mouseRoll=axis==1;
            jet.cfg.mixedAxis=axis==2;
            jet.cfg.aspect04=jet.cfg.seat04=true;
            jet.cfg.opticalZoom=lens;
            jet.cfg.zoomTable=slot;
            jet.reset({0.,0.,400.});
            jet.drainLookups(out,"spawn");
            fly(axis==0?"yaw_optics":axis==1?"roll_optics":"mixed_optics",120,[](JetInput& u,int i){
                u.view=i==6||i==103;
                u.zoom=i==3||i==16||i==81||i==109;
                u.throttle=i<67?1.:-1.;
                u.dx=i%25<14?5.25:-3.;
                u.dy=i%33<7?1.5:-.75;
                u.roll=i%34<17?1.:-1.;
                u.yaw=i%40<20?1.:-1.;
                u.pitch=i%23<13?1.:-1.;
            });
        }
        for(int branch=0;branch<4;++branch){
            jet.cfg=settings;
            jet.cfg.data210=branch!=0;
            jet.cfg.data212=branch>1;
            jet.cfg.recorded=branch>0;
            jet.cfg.rotor64=branch!=1;
            jet.cfg.bodyAim=branch==0;
            jet.cfg.keyMouse=branch!=2;
            jet.cfg.cruise16=branch==3?2:branch==1?0:1;
            jet.reset({0.,0.,400.});
            jet.drainLookups(out,"spawn");
            fly(branch==0?"classic":branch==1?"legacy":branch==2?"pointer":"v214",640,exercise);
        }
        jet.cfg=settings;
        // Supply known valid contacts separately from the unbounded flight script.
        jet.reset({216.,196.,20.6},Quat::euler(.14,.12,.08),0.);
        jet.drainLookups(out,"spawn");
        for(int k=0;k<120;++k){
            if(k==0||k==60)jet.vel={k==0?7.:.04,0.,-.15};
            jet.settleOnLand();
            if(!jet.vel.valid()||jet.vel.z<0.)throw std::runtime_error("contact state");
            jet.step({},2.6);
            if(only>=0)sample(jet.camera(.5));
            jet.pos.z=20.6;
        }
        if(kind==0){
            // Isolate the rolling branch with a supplied contact flag.
            // TestJetEnergy independently obtains the same support from
            // a real touchdown, wheel animation and runway collision.
            jet.reset({225.,222.,20.6},Quat::euler(.14,0.,0.),32.);
            for(int k=0;k<240;++k){
                jet.onWheels=jet.grounded=true;
                jet.vel.z=0.;jet.pos.z=20.6;
                JetInput throttle;throttle.throttle=1.;
                jet.step(throttle,2.6);
                if(only>=0)sample(jet.camera(.5));
            }
        }
        jet.drainLookups(out,"ground_contact");
    }
    out.flush();trajectory.flush();
    if(only>=0){body.flush();view.flush();if(!body||!view)return 5;}
    if(!out||!trajectory)return 4;
    std::cout<<"PASS CurveUse: "<<total<<" flight ticks and 720 forced contact ticks, 4 aircraft; load and spawn counted separately\n";
    return 0;
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n';return 1; }
