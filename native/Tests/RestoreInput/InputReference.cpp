// One-shot stand-alone comparison driver. Compiles against the production Controls + Settings.
#include "Settings.h"
#include <array>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <cmath>
#include <algorithm>
using namespace air;
using std::ios;
using std::string;
using std::filesystem::path;
namespace {
template<typename... T>
void row(std::ostream& out,T... values){((out<<' '<<values),...);}
void mapping(std::ostream& out,const Pilot& p){
    for(auto pair:p.mapping())row(out,pair[0],pair[1]);
}
void profile(std::ostream& out,const Pilot& p,int index){
    const auto& o=p.opt;
    const auto& f=o.craft[index];
    row(out,o.aircraft,o.primary[0],o.secondary[0],o.primary[1],o.secondary[1],o.primary[2],o.secondary[2],
        o.padLayout,o.deadzone,o.padInvert,o.skillMap,o.telemetry,o.showTypes,o.mapNorth,o.volume,
        o.quality,o.accuracy,o.markDelay,o.spawnHeight,o.classicScore,o.showArc,
        o.defense,o.startRange,o.rangeScale,o.dropScale,o.travelScale,o.duration,o.mapSpan);
    row(out,f.aircraft,f.recorded,f.zoomTap,f.bodyAim,f.scoutKeyRoll,f.mixedAxis?2:f.mouseRoll?1:0,
        !f.invertY,f.inertia,f.autoLevel,f.level,f.sink,f.data210,f.data212,f.opticalZoom,f.zoomTable,f.cruise16,
        f.rotor64,f.aspect04,f.seat04,f.keyMouse,f.cameraReturn,f.mousePitchRate,f.mouseResponse,f.drift,
        f.sensitivity*100,f.pitchGain*100,f.rollGain*100,f.yawGain*100,f.firstSens,f.zoomSens,f.pitchCockpitSens,
        f.rollCockpitSens,f.yawCockpitSens,f.descentPower,f.flightSpeed,f.liftPower,f.follow,f.fov,f.shake);
}
}
int main(int argc,char** argv){
    if(argc!=3)return 1;
    path source(argv[1]),folder(argv[2]);
    std::ifstream in(folder/"cases.txt");
    std::ofstream out(folder/"native.txt");
    out<<std::setprecision(17);
    Pilot base;
    if(!in||!out||!base.load(source,{}))return 2;
    Pilot controller=base;
    string type;
    int id=0,n=0;
    while(in>>type>>id){
        ++n;
        out<<type<<' '<<id;
        if(type=="O"||type=="A"||type=="V"){
            int frame,variant;in>>frame>>variant;
            Pilot p=base;
            if(type=="A"){
                p.opt.setAircraft(frame);
                Settings menu;menu.tab=2;menu.row=1;
                if(menu.rows(p).at(menu.row).name!="飞行手感")return 3;
                for(int i=0;i<variant;++i)menu.adjust(p,1);
            }
            if(type=="V"&&!p.load(folder/("v"+std::to_string(variant)),{}))return 4;
            profile(out,p,frame);
        }else if(type=="M"||type=="K"||type=="R"){
            int preset,frame;in>>preset>>frame;
            Pilot p=base;
            p.opt.setAircraft(frame);
            p.setPreset(preset);
            if(type=="M")mapping(out,p);
            else if(type=="K"){
                RawInput r;
                int key;in>>key;r.key(key,true);
                unsigned mask=0;
                for(size_t a=0;a<actionCount;++a){
                    if(p.held(r,Act(a)))mask|=1u<<a;
                    if(p.edge(r,Act(a))!=p.held(r,Act(a)))return 5;
                }
                row(out,mask);
            }else{
                int index,slot,key;in>>index>>slot>>key;
                row(out,p.rebind(Act(index),slot,key));mapping(out,p);
            }
        }else if(type=="P"){
            int layout,frame,deadzone,device,buttons,mask;bool invert,connected;
            RawInput r;
            in>>layout>>frame>>deadzone>>invert>>device>>connected;
            controller.opt.padLayout=layout;controller.opt.aircraft=frame;
            controller.opt.deadzone=deadzone;controller.opt.padInvert=invert;
            if(connected)r.padDevice(device);
            in>>r.lx>>r.ly>>r.rx>>r.ry>>r.lt>>r.rt>>buttons>>mask;
            r.pad=buttons;
            for(int i=0;i<=11;++i)if(mask&(1<<i))r.key(controller.mapping()[i][0],true);
            const auto f=controller.sample(r).flight;
            row(out,f.pitch,f.roll,f.yaw,f.throttle,f.boost,f.balance,f.mode,f.view,
                f.analogPitch,f.analogRoll,f.analogYaw,f.brake);
        }else if(type=="T"){
            int frame,steps,count;double end;bool keyMouse,seat;
            in>>frame>>keyMouse>>seat>>steps>>end>>count;
            Pilot p=base;p.opt.setAircraft(frame);p.opt.craft[frame].keyMouse=keyMouse;
            RawInput raw;
            for(int i=0;i<count;++i){
                int key;double x,y,time;
                in>>key>>x>>y>>time;
                if(key==0)raw.move(x,y,time);
                else raw.key(key,x!=0,time);
            }
            for(int i=0;i<steps;++i){
                const auto command=p.sampleTick(raw,steps,i,end,0.,seat);
                const auto& f=command.flight;
                row(out,f.pitch,f.roll,f.yaw,f.throttle,f.boost,f.balance,f.brake,f.dx,f.dy,
                    f.look,command.map,f.view,f.zoom,f.mode);
            }
            raw.consumed();
        }else return 6;
        if(!in)return 7;
        out<<"\n";
    }
    out.close();
    std::cout<<"Compared "<<n<<" input streams\n";
    return out&&in.eof()?0:8;
}
