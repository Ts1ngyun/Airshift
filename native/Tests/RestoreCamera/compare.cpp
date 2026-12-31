// ASUE 2.1.3 camera parity probe. No direct state injection after spawn.
#include "Jet.h"
#include "Ordnance.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

// Non-public free functions defined by the production Ordnance.cpp.
namespace air::ord {
    Vec3 startPoint(const CombatInput&);
    Vec3 shotLine(const CombatInput&,const WeaponSpec&);
}
using namespace air;

int main(int argc,char** argv) {
    try {
        if(argc!=4)throw std::runtime_error("probe curves.dat inputs.csv native.csv");
        Jet j;
        if(!j.load(argv[1]))throw std::runtime_error("cannot load runtime curves");
        std::ifstream in(argv[2]);std::ofstream out(argv[3]);
        std::string line;
        std::getline(in,line);
        out<<std::setprecision(17)<<"id,tick,pilot,rear,zoom,free,boost,vertical,blend,headYaw,headPitch";
        for(auto name:{"pos","vel","nose","up","aim","dir","axis"})
            for(auto axis:{"X","Y","Z"})out<<','<<name<<axis;
        out<<",sightX,sightY";
        for(auto name:{"muzzle","fire","wire","headNose","headUp","cabin","cabinNose","cabinUp"})
            for(auto axis:{"X","Y","Z"})out<<','<<name<<axis;
        out<<",vfov,radius,visible,px,py,offsetX,offsetY,localX,localY,localZ\n";
        std::size_t count=0;
        while(std::getline(in,line)) {
            const auto comma=line.find(',');
            const auto name=line.substr(0,comma);
            std::replace(line.begin(),line.end(),',',' ');
            std::istringstream s(line.substr(comma+1));
            JetConfig cfg;
            JetInput u;
            Vec3 velocity;
            int tick=0;
            double alt=0,yaw=0,pitch=0,bank=0,floor=0,wireRange=0;
            if(!(s>>tick>>cfg.aircraft>>alt>>yaw>>pitch>>bank>>velocity.x>>velocity.y>>velocity.z>>
                cfg.recorded>>cfg.cruise16>>cfg.data210>>cfg.data212>>cfg.rotor64>>cfg.keyMouse>>cfg.bodyAim>>cfg.zoomTap>>
                cfg.cameraReturn>>cfg.scoutKeyRoll>>cfg.opticalZoom>>cfg.follow>>cfg.fov>>
                u.pitch>>u.roll>>u.yaw>>u.throttle>>u.analogRoll>>u.dx>>u.dy>>u.mode>>u.view>>u.zoom>>u.look>>u.brake>>u.balance>>u.boost>>floor>>wireRange))
                throw std::runtime_error("input syntax");
            if(tick==1) {
                j.cfg=cfg;
                j.reset({0,0,alt},Quat::euler(yaw*rad,pitch*rad,bank*rad));
                j.vel=velocity;
            }
            // The JS replay flies over floor=0. Surface camera variants set
            // their higher test surface only for the subsequent aim() call.
            j.step(u,j.pos.z);
            const auto ground=[floor](double,double){return floor;};
            const Camera c=j.camera(1,ground);
            CombatInput input;
            input.customAim=true;input.muzzle=c.bodyPos+c.aimUp*.8;
            input.aimOrigin=c.aimOrigin;input.aimDir=c.aimDir;
            const Vec3 start=ord::startPoint(input),shoot=ord::shotLine(input,WeaponSpec{});
            input.weapon=Weapon::Wire;
            WeaponSpec wireRow;wireRow.range=wireRange;
            const Vec3 wire=ord::shotLine(input,wireRow);
            const auto hd=c.bodyRot.conj()*c.rot;
            const auto local=c.bodyRot.conj().rotate(c.pos-c.bodyPos);
            const auto datum=c.aimOrigin+c.aimDir*300;
            double x=0,y=0;
            const bool visible=c.project(datum,1920,1080,x,y);
            const auto b=j.camera(.37,ground);
            const auto d=j.camera(1,ground);
            if(!b.pos.valid()||!b.aimOrigin.valid()||!b.aimDir.valid()||
               (c.pos-d.pos).length2()!=0||(c.aimOrigin-d.aimOrigin).length2()!=0||
               (c.aimDir-d.aimDir).length2()!=0||c.offsetX!=d.offsetX||c.offsetY!=d.offsetY||
               c.vfov!=d.vfov||c.pilot!=(j.pilot&&!j.rear))throw std::runtime_error("sample side effect");
            auto xyz=[&](Vec3 v){if(!v.valid())throw std::runtime_error("NaN");out<<','<<v.x<<','<<v.y<<','<<v.z;};
            out<<name<<','<<tick<<','<<j.pilot<<','<<c.rear<<','<<c.zoom<<','<<(u.look&&!c.rear)<<','<<j.boost<<','
               <<j.vertical<<','<<c.blend<<','<<j.lookYaw<<','<<j.lookPitch;
            for(auto v:{c.bodyPos,j.vel,c.bodyRot.forward(),c.bodyRot.up(),c.aimOrigin,c.aimDir,c.aimUp})xyz(v);
            out<<','<<c.sightX<<','<<c.sightY;
            for(auto v:{start,shoot,wire,hd.forward(),hd.up(),c.cabinShift,c.cabinRotation.forward(),c.cabinRotation.up()})xyz(v);
            out<<','<<c.vfov<<','<<local.length()<<','<<visible<<','<<x<<','<<y<<','<<c.offsetX<<','<<c.offsetY;
            xyz(local);
            out<<'\n';
            ++count;
        }
        std::cout<<"compared "<<count<<" fixed ticks\n";
        if(!count||!out)throw std::runtime_error("output");
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
