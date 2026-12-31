#include "ImpactView.h"
#include <fstream>
#include "FlightTables.h"
#include <sstream>
#include <map>

namespace air {
bool ImpactView::load(const std::filesystem::path& profile) {
    auto file=tables::open(profile);
    std::string line;
    if(!std::getline(file,line)||line!="PROFILE1")return false;
    std::map<std::string,double> entries;
    while(std::getline(file,line))if(line.starts_with("impact.")){
        std::istringstream tokens(line);
        tokens.imbue(std::locale::classic());
        std::string key,trailing;
        double value=0;
        if(!(tokens>>key>>value)||(tokens>>trailing)||!std::isfinite(value)||value<0||
           !entries.emplace(key,value).second)return false;
    }
    const auto decode=[&](const std::string& prefix,Row& r,bool first){
        r={};
        const auto it=entries.find(prefix+"seconds");
        if(it==entries.end()||it->second<=0)return false;
        r.seconds=it->second;
        size_t i=0;
        for(const std::string key:{"Yaw","Roll","Pitch","X","Y"}){
            const auto a=entries.find(prefix+key+".amplitude"),f=entries.find(prefix+key+".frequency");
            const bool absent=first&&(key=="Pitch"||key=="X");
            if(a!=entries.end()&&f!=entries.end())r.channels[i]={a->second,f->second};
            else if(!absent||a!=entries.end()||f!=entries.end())return false;
            ++i;
        }
        return true;
    };
    Row seat,external;
    if(!decode("impact.pilot.",seat,true)||!decode("impact.chase.",external,false))return false;
    pilot=seat;chase=external;
    return true;
}
ImpactView::Signal ImpactView::sample(bool seated,double time,double hitAt) const {
    const auto& row=seated?pilot:chase;
    const double age=time-hitAt;
    if(!(age>=0&&age<row.seconds))return {};
    const double fade=std::pow(1.-age/row.seconds,1.5);
    auto channel=[&](int index){
        const auto& a=row.channels[index-1];
        const double x=1.27+age*a.frequency+hitAt*.07;
        const double i=std::floor(x),u=x-i,t=u*u*u*(10.+u*(6.*u-15.));
        auto grad=[index](double k){return std::sin(k*127.1+index*49.7);};
        return a.amplitude*fade*2.*(grad(i)*u*(1.-t)+grad(i+1)*(u-1.)*t);
    };
    // Three local X,Y,Z -> right, up, back. With reflection the rotation
    // axes carry the opposite sign. Keep rotateY, rotateZ, rotateX in order.
    const auto rot=Quat::axis({0,0,-1},channel(1)*rad)*Quat::axis({1,0,0},channel(2)*rad)*
                   Quat::axis({0,-1,0},channel(3)*rad);
    return {rot.rotate({0,channel(4)*.01,channel(5)*.01}),rot};
}
void ImpactView::apply(Camera& c,const Jet& jet,double time,double hitAt) const {
    if(!jet.cfg.shake||jet.observing()||c.rear)return;
    const bool enhanced=jet.cfg.data210&&jet.cfg.data212;
    const bool recordedJet=jet.cfg.aircraft==0&&jet.cfg.recorded;
    Signal signal=enhanced?sample(jet.pilot,time,hitAt):Signal{};
    // world.js:290-295. flash is set on damage (flight.js:411), then
    // counts down. No forward displacement or independent hull movement.
    if(!recordedJet||jet.pilot) {
        const double flash=time>=hitAt?std::max(0.,.6-(time-hitAt)):0.;
        // An always-on sine in world space made the scout quiver at
        // rest and pulsed the entire HUD while panning. Keep damage only.
        const double amp=enhanced?0.:.32*flash;
        const Vec3 local=c.rot.conj().rotate({0,std::sin(time*35)*amp,std::cos(time*42)*amp});
        signal.translation+=Vec3{0,local.y,local.z};
    }
    // Measure the reference displacement in the old camera. Apply only that
    // translation to the final image. The rig, zoom and aim stay unchanged.
    const Vec3 target=c.pilot?c.aimOrigin+c.aimDir*300.:c.bodyPos;
    const Vec3 before=c.rot.conj().rotate(target-c.pos);
    const Vec3 after=signal.rotation.conj().rotate(before-signal.translation);
    if(before.x<=0||after.x<=0)return;
    const double focal=.5/std::tan(.5*c.vfov*rad);
    const double x=c.pulseX+focal*(after.y/after.x-before.y/before.x);
    const double y=c.pulseY+focal*(after.z/after.x-before.z/before.x);
    const double scale=1./std::max(1.,540.*std::hypot(x,y)); // same total 2 px at 1080p
    c.offsetX+=scale*x-c.pulseX;
    c.offsetY+=scale*y-c.pulseY;
}
}
