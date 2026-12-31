// Instrument Jet only. No world, renderer, input events, game or external service.
#include "Jet.h"
#include <iostream>
#include <iomanip>
#include <fstream>
using namespace air;
int main() {
    Jet j;
    if(!j.load("../../../../../Content/Flight/curves.dat"))return 2;
    std::ifstream presets("options.txt");
    std::ifstream in("commands.txt");
    std::ofstream out("native.csv");
    if(!in||!out)return 3;
    out<<"id,t,x,y,z,vx,vy,vz,nx,ny,nz,ux,uy,uz,blend,throttle,heat,boost,rpm,pitchrate,rollrate,yawrate,cool\n"<<std::setprecision(17);
    int model,t;
    double z,yaw,pitch,roll,vx,vy,vz;
    std::string id;
    JetInput u;
    int rows=0;
    while(in>>id>>model>>t>>z>>yaw>>pitch>>roll>>vx>>vy>>vz>>u.pitch>>u.yaw>>u.roll>>u.throttle>>u.mode>>u.boost>>u.brake>>u.balance){
        if(!t){
            // Same preset selection as legacy.cjs. The original input format
            // carried only axes/buttons. One token per reset adds opt without
            // changing the original command stream, clock or starting pose.
            std::string preset;
            if(!(presets>>preset))return 6;
            j.cfg=JetConfig{};
            j.cfg.aircraft=model;
            if(preset=="classic") {
                j.cfg.recorded=false;j.cfg.bodyAim=false;j.cfg.keyMouse=false;
                j.cfg.scoutKeyRoll=100;j.cfg.zoomTap=false;
            } else if(preset=="v214")j.cfg.cruise16=2;
            else if(preset!="kiana")return 7;
            j.reset({0,0,z},Quat::euler(yaw*rad,pitch*rad,roll*rad));
            j.vel={vx,vy,vz};
        }
        j.step(u,j.pos.z);
        const auto n=j.rot.forward(),a=j.rot.up();
        out<<id<<','<<t+1<<','<<j.pos.x<<','<<j.pos.y<<','<<j.pos.z<<','<<j.vel.x<<','<<j.vel.y<<','<<j.vel.z
           <<','<<n.x<<','<<n.y<<','<<n.z<<','<<a.x<<','<<a.y<<','<<a.z<<','<<j.blend<<','<<j.throttle<<','<<j.heat<<','
           <<j.boost<<','<<j.rpm<<','<<j.pitchRate<<','<<j.rollRate<<','<<j.yawRate<<','<<j.cool<<'\n';
        ++rows;
    }
    std::cout<<"native steps "<<rows<<'\n';
    std::ofstream land("land.csv");
    land<<"model,roll,speed,tick,vx,vy,vz,upz\n"<<std::setprecision(17);
    for(int plane=0;plane<4;++plane)for(double bank:{0.,10.,45.})for(double speed:{.05,6.,18.}){
        j.cfg.aircraft=plane;
        j.reset({0.,0.,2.6},Quat::euler(0,0,bank*rad),speed);
        for(int step=1;step<=120;++step){
            j.settleOnLand();
            if(step==1||step==12||step==60||step==120)land<<plane<<','<<bank<<','<<speed<<','<<step<<','<<j.vel.x<<','<<j.vel.y<<','<<j.vel.z<<','<<j.rot.up().z<<'\n';
        }
    }
    return rows>0&&in.eof()&&out&&land?0:5;
}
