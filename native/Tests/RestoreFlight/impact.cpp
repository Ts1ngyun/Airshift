// Hit signals are compared to camera212.js before the anti-stretch step.
#include "ImpactView.h"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
using namespace air;
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    const std::filesystem::path dir(argv[1]),out(argv[2]);
    ImpactView v; Jet j;
    if(!v.load(dir/"profile.dat")||!j.load(dir/"curves.dat"))throw std::runtime_error("tables");
    std::ofstream csv(out/"native.csv");
    csv<<std::setprecision(17);
    for(bool seat:{false,true})for(double at:{0.,.1,6.235,44.,139.991,270.})
        for(int tick=-1;tick<=65;++tick){
            auto x=v.sample(seat,at+tick*dt,at);
            csv<<seat<<','<<at<<','<<tick;
            for(Vec3 p:{x.translation,x.rotation.forward(),x.rotation.right(),x.rotation.up()})
                csv<<','<<p.x<<','<<p.y<<','<<p.z;
            csv<<'\n';
        }
    std::ofstream report(out/"stabilized.csv");
    report<<"frame,seat,client210,client212,shake,samples,active_hits,peak_pixels,rig_error,aim_error,vfov_error\n"<<std::setprecision(17);
    for(int f=0;f<4;f++)for(int flags=0;flags<16;++flags){
        j.cfg.aircraft=f;j.cfg.data210=(flags&2)!=0;j.cfg.data212=(flags&4)!=0;j.cfg.shake=(flags&8)!=0;
        j.reset({0,0,480});
        double peak=0,rig=0,aim=0,fov=0,last=-10.;
        int active=0;
        for(int i=0;i<375;++i){
            JetInput u;
            u.view=i==1&&(flags&1);u.boost=i<215;
            u.throttle=1.;u.roll=i<73?.41:-.22;u.pitch=i<120?.3:0.;u.yaw=.32;
            u.zoom=i==116||i==216;
            j.step(u,j.pos.z);
            const double time=j.ticks*dt;
            if(i==20||i==35||i==100||i==219||i==306)last=time;
            for(double a:{0.,.25,.5,1.}){
                auto c=j.camera(a);
                const auto before=c;
                v.apply(c,j,time,last);
                auto clean=before;
                v.apply(clean,j,time,-10.);
                const double pixels=1080*std::hypot(c.offsetX-before.offsetX+before.pulseX,c.offsetY-before.offsetY+before.pulseY);
                peak=std::max(pixels,peak);
                if(std::hypot(c.offsetX-clean.offsetX,c.offsetY-clean.offsetY)>1e-10)++active;
                rig=std::max(rig,(c.pos-before.pos).length()+(c.rot.forward()-before.rot.forward()).length()+
                     (c.rot.up()-before.rot.up()).length()+(c.bodyPos-before.bodyPos).length());
                aim=std::max(aim,(c.aimOrigin-before.aimOrigin).length()+(c.aimDir-before.aimDir).length());
                fov=std::max(fov,std::abs(c.vfov-before.vfov));
                if(!std::isfinite(pixels))throw std::runtime_error("nonfinite projection");
            }
        }
        report<<f<<','<<(flags&1)<<','<<j.cfg.data210<<','<<j.cfg.data212<<','<<j.cfg.shake<<",1500,"
              <<active<<','<<peak<<','<<rig<<','<<aim<<','<<fov<<'\n';
        if(peak>2.0000001||rig||aim||fov||(!j.cfg.shake&&peak>1.e-9)||
           (j.cfg.shake&&j.cfg.data210&&j.cfg.data212&&!active))throw std::runtime_error("stabilizer");
    }
    return !report||!csv;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
