// Project/src/flight.js:1158-1171. Gentle and destructive contact at the
// local floor, including the first 1.25 s of a newly reset airframe.
#include "RangeSession.h"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
using namespace air;
namespace fs=std::filesystem;
namespace {
int checks=0;
void verify(bool ok,const char* note){
    if(!ok)throw std::runtime_error(note);
    ++checks;
}
double flat(const Vec3& v){return std::hypot(v.x,v.y);}
}
int main(int argc,char** argv) try {
    if(argc!=3)return 2;
    const fs::path out(argv[2]);
    if(!fs::create_directories(out))return 3;
    RangeSession s;std::string error;
    if(!s.load(fs::path(argv[1]),error))throw std::runtime_error(error);
    std::ofstream csv(out/"settle.csv");
    csv<<"craft,lateral,trial,tick,speed_m_s,tilt_deg,agl,hp,ground\n"<<std::setprecision(12);
    for(int craft=0;craft<4;++craft) {
        Options o{};o.aircraft=craft;o.course=0;o.enemyFire=false;
        s.reset(o);
        auto& j=s.jet;
        const Vec3 pad{225.,222.,s.terrain.floor(225,222)};
        verify(std::abs(pad.z-18.)<.01,"runway datum");
        // The same exponential acts on all three components, then vertical
        // speed is clamped to nonnegative. The free attitude is retained.
        for(double speed:{.0,.039,10./3.6,6.,12.,18.}) {
            j.reset(pad+Vec3{0,0,2.6},{},speed);
            j.vel.z=.27;
            j.settleOnLand();
            verify(std::abs(j.vel.z-.27*std::exp(-8.*dt))<1.e-12,"vertical contact response");
            verify(std::abs(j.vel.x-speed*std::exp(-8.*dt))<1.e-12,"horizontal contact response");
            j.vel.z=-.2;
            for(int i=0;i<1800;++i) {
                const double before=flat(j.vel);
                j.settleOnLand();
                const double expected=speed*std::exp(-8.*(i+2)*dt);
                verify(std::abs(flat(j.vel)-expected)<1.e-10,"contact vs analytic exponential");
                verify(flat(j.vel)<=before+1.e-12&&j.vel.x>=0&&j.vel.z==0.,"contact accelerated or reversed");
            }
            verify(flat(j.vel)<.0001,"nonzero terminal speed");
        }
        for(int side:{-1,1}) {
            s.reset(o);
            const Quat initial=Quat::euler(8.*rad,side*4.*rad,-side*8.*rad);
            j.reset(pad+Vec3{0,0,2.601},initial,0.);
            if(craft==0){j.vertical=true;j.mode=JetMode::Hover;j.blend=1.;}
            j.vel={1.25,side*1.1,-.52};
            s.agl=2.601;
            int contact=0;
            for(int i=0;i<480;++i) {
                Command u;u.flight.throttle=-.65;
                s.step(u);
                contact+=int(s.grounded);
                const double tilt=std::acos(clamp(j.rot.up().z,-1.,1.))/rad;
                if(i%12==0||i==479)csv<<craft<<','<<side<<",gentle,"<<i<<','<<flat(j.vel)<<','<<tilt<<','
                                     <<s.agl<<','<<s.ord.hp<<','<<s.grounded<<'\n';
                verify(s.alive()&&s.agl>=s.groundClearance()-1e-7&&j.vel.valid()&&j.pos.valid(),"gentle runway contact");
                if(i==479)verify(std::abs(dot(j.rot,initial))>1.-1.e-10,"uncommanded landing balance");
            }
            std::cout<<"craft="<<craft<<" side="<<side<<" contacts="<<contact<<" velocity="<<flat(j.vel)<<'\n';
            verify(contact>400,"unstable contact");
            verify(!s.returning,"unexpected edge assist");
        }
        s.reset(o);
        auto impact=[&](double vx,double vz,double bank,double protectedTime) {
            s.reset(o);
            j.reset(pad+Vec3{0,0,2.6},Quat::euler(0.,0.,bank),0.);
            j.vertical=true;j.blend=1.;j.mode=JetMode::Hover;
            j.vel={vx,0.,vz};s.agl=2.6;
            s.ord.invulnerable=protectedTime;
            s.step({});
        };
        impact(0.,-19.,0.,1.25);
        verify(s.alive()&&s.grounded,"spawn immunity");
        impact(0.,-19.,0.,dt);
        verify(!s.alive()&&!s.ord.losses.empty()&&s.ord.losses.back().weapon==Weapon::Crash,"immunity expiry");
        impact(20.,-1.,0.,0.);
        verify(s.alive()&&s.grounded,"20 m/s is allowed with a nonzero vertical component");
        impact(20.001,-1.,0.,0.);
        verify(!s.alive(),"pre-step horizontal speed cutoff");
        impact(0.,-1.,1.201,0.);
        verify(!s.alive(),"bank cutoff");
        impact(0.,-1.,-1.199,0.);
        verify(s.alive()&&s.grounded,"bank inside cutoff");
        s.reset(o);
        verify(!s.grounded&&s.alive()&&s.agl>2.6,"lingering contact after restart");
    }
    csv.flush();
    verify(csv.good(),"CSV");
    std::cout<<"PASS Contact: "<<checks<<" checks; exponential contact, unchanged bank, runway, protected and hard impacts, reset\n";
    return 0;
} catch(const std::exception& e){
    std::cerr<<checks<<" checks, "<<e.what()<<'\n';return 1;
}
