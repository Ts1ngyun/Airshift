// Read physical input streams and drive the production Pilot, Jet and replay.
#include "Settings.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <vector>

namespace {
using namespace air;
using State=std::array<double,25>;
State state(const Jet& j){
    const auto fw=j.rot.forward(),up=j.rot.up();
    return {j.pos.x,j.pos.y,j.pos.z,j.vel.x,j.vel.y,j.vel.z,fw.x,fw.y,fw.z,up.x,up.y,up.z,
            j.pitchRate,j.rollRate,j.yawRate,double(j.vertical),j.blend,j.throttle,double(j.boost),
            j.heat,double(j.pilot),j.zoom,j.lookYaw,j.lookPitch,double(j.rear)};
}
}

int main(int argc,char** argv){
    if(argc!=3)return 1;
    const std::filesystem::path dir(argv[1]),out(argv[2]);
    Pilot base;
    Jet jet;
    if(!base.load(dir,{})||!jet.load(dir/"curves.dat"))return 2;
    std::ifstream file(out/"events-fixed.txt");
    std::ofstream report(out/"path-native.txt");
    report<<std::setprecision(17);
    int id,frame,preset,layout,feel,draws;
    int streams=0,steps=0;
    while(file>>id>>frame>>preset>>layout>>feel>>draws){
        Pilot pilot=base;
        pilot.opt.setAircraft(frame);
        pilot.setPreset(preset);
        pilot.opt.padLayout=layout;
        Settings menu;menu.tab=2;menu.row=1;
        for(int i=0;i<feel;++i)menu.adjust(pilot,1);
        jet.cfg=pilot.opt.craft[frame];
        jet.reset({0.,0.,180.});
        Tape tape;
        tape.start=pilot.opt;
        std::vector<State> live;
        RawInput r;
        if(layout)r.padDevice(1);
        for(int draw=0;draw<draws;++draw){
            int count;double end;unsigned pad;
            if(!(file>>end>>r.lx>>r.ly>>r.rx>>r.ry>>r.lt>>r.rt>>pad>>count))return 3;
            r.padButton(r.pad&~pad,false);
            r.padButton(pad,true);
            for(int n=0;n<count;++n){
                int vk;double x,y,time;
                if(!(file>>vk>>x>>y>>time))return 4;
                if(vk)r.key(vk,x!=0,time);
                else r.move(x,y,time);
            }
            for(int i=0;i<4;++i){
                auto command=pilot.sampleTick(r,4,i,end,0,jet.pilot);
                jet.step(command.flight,jet.pos.z);
                tape.data.push_back(command);
                live.push_back(state(jet));
                report<<id<<' '<<jet.ticks;
                for(double value:live.back())report<<' '<<value;
                report<<'\n';
            }
            r.consumed();
        }
        Tape playback;
        const auto path=out/("path-"+std::to_string(id)+".flight");
        if(!tape.save(path)||!playback.load(path)||tape.data!=playback.data)return 6;
        jet.cfg=playback.start.craft[playback.start.aircraft];
        jet.reset({0.,0.,180.});
        for(size_t i=0;i<live.size();++i){
            jet.step(playback.data[i].flight,jet.pos.z);
            if(live[i]!=state(jet))return 7;
            ++steps;
        }
        ++streams;
    }
    report.close();
    std::cout<<"Native replay matched "<<streams<<" streams and "<<steps<<" steps exactly\n";
    return file.eof()&&report?0:5;
}
