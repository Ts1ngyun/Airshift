// Vehicle-only PCM and live ordnance tests. Optional WAVs use the public
// stereo output, with no access to the internals of FlightAudio.
#include "FlightAudio.h"
#include "Jet.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace air;
namespace fs=std::filesystem;
using Samples=std::vector<std::int16_t>;
using Block=std::array<std::int16_t,FlightAudio::framesPerTick*FlightAudio::channels>;
constexpr int hz=FlightAudio::sampleRate;
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}

void writeWave(const fs::path& file,const Samples& samples){
    const auto bytes=static_cast<std::uint32_t>(samples.size()*2);
    std::ofstream f(file,std::ios::binary);
    const auto word=[&](auto v){f.write(reinterpret_cast<const char*>(&v),sizeof(v));};
    f.write("RIFF",4);word(bytes+36u);f.write("WAVEfmt ",8);word(16u);
    word(std::uint16_t{1});word(std::uint16_t{2});word(48000u);word(192000u);
    word(std::uint16_t{4});word(std::uint16_t{16});f.write("data",4);word(bytes);
    f.write(reinterpret_cast<const char*>(samples.data()),bytes);
    f.close();check(bool(f),"write wave");
}
double rms(const Samples& s,int channel=0,const Samples* reference=nullptr){
    double energy=0.;
    for(std::size_t i=channel;i<s.size();i+=2){
        const double value=s[i]-(reference?(*reference)[i]:0.);
        energy+=value*value;
    }
    return std::sqrt(2.*energy/double(s.size()))/32768.;
}
double component(const Samples& s,double frequency){
    double x=0.,y=0.;
    // Skip the first half-second of master and crank spin-up.
    for(int n=hz/2;n<hz;++n){
        const double angle=2.*pi*n*frequency/hz;
        x+=s[2*n]*std::cos(angle);y+=s[2*n]*std::sin(angle);
    }
    return std::hypot(x,y)*4./(hz*32768.);
}
struct Scene{
    FlightAudio mixer;
    Ordnance ord;
    Jet listener;
    double speed=0.,volume=.66;
    Quat rot{};
    Weapon selected=Weapon::AA20;
    Samples result;
    explicit Scene(const FlightAudio& audio,const Ordnance& state):mixer(audio),ord(state){
        listener.rpm=810.;listener.pos={0,0,600};
        ord.mount(Unit::AA);ord.reset();
    }
    void render(int ticks=1,Unit craft=Unit::AA){
        Block pcm;
        for(int k=0;k<ticks;++k){
            pcm.fill(32767);
            mixer.tick(ord,listener.pos,rot,craft,speed,listener.throttle,false,0.,0,volume,
                       pcm.data(),nullptr,&listener,selected);
            for(auto v:pcm)check(std::abs(int(v))<=30000,"unwritten sample or limiter overflow");
            result.insert(result.end(),pcm.begin(),pcm.end());
        }
    }
    void projectile(Weapon weapon,double side,double x){
        Shot shot;
        shot.weapon=weapon;shot.enemy=shot.replica=true;
        shot.pos=listener.pos+Vec3{x,side,2.};
        shot.dir={-1.,0.,0.};shot.speed=116.;
        ord.shots.assign(1,shot);
    }
};
void motor(const Scene& base){
    auto idle=base,fast=base,wheels=base,power=base,cabin=base,zoom=base;
    fast.listener.rpm=2400.;
    power.listener.throttle=1.;
    wheels.speed=18.;
    cabin.listener.pilot=zoom.listener.pilot=true;zoom.listener.zoom=1.;
    for(Scene* s:{&idle,&fast,&wheels,&power,&cabin,&zoom})s->render(120);
    check(rms(idle.result)>.002,"missing idle");
    check(component(idle.result,54.)>component(idle.result,160.)*3.,"idle firing order");
    check(component(fast.result,160.)>component(fast.result,54.)*3.,"rpm tracking");
    check(rms(power.result)>1.2*rms(idle.result),"torque response");
    check(rms(wheels.result,0,&idle.result)>.002&&rms(wheels.result,1,&idle.result)>.002,"wheel contact");
    double separation=0.;
    for(std::size_t i=0;i<wheels.result.size();i+=2){
        const int difference=wheels.result[i]-wheels.result[i+1];
        separation+=double(difference)*difference;
    }
    check(std::sqrt(2.*separation/double(wheels.result.size()))>96.,"stereo contact patches");
    check(rms(zoom.result)<rms(cabin.result)&&rms(cabin.result)<rms(idle.result),"hull and optics");
    auto left=base,right=base,tilt=base;
    left.listener.yawRate=-2.;right.listener.yawRate=2.;tilt.listener.pitchRate=1.4;
    for(Scene* s:{&left,&right,&tilt})s->render(120);
    check(rms(left.result,0,&idle.result)>1.7*rms(left.result,1,&idle.result),"left slew");
    check(rms(right.result,1,&idle.result)>1.7*rms(right.result,0,&idle.result),"right slew");
    check(rms(tilt.result,0,&idle.result)>.002,"elevation drive");
    auto shifted=base,free=base;
    for(Scene* s:{&shifted,&free}){s->speed=8.;s->listener.rpm=3540.;s->render(36);s->result.clear();}
    shifted.listener.rpm=3475.;free.listener.rpm=3515.;
    shifted.render(4);free.render(4);
    check(rms(shifted.result,0,&free.result)>.002,"clutch transfer");
}
void direction(const Scene& base){
    auto front=base,rear=base,control=base,rocket=base;
    for(Scene* s:{&front,&rear,&rocket})s->projectile(Weapon::Wire,12.,0.);
    rear.rot=Quat::euler(pi,0.,0.);
    rocket.ord.shots.front().weapon=Weapon::Vehicle;
    for(Scene* s:{&front,&rear,&rocket,&control})s->render(120);
    check(rms(front.result,1,&control.result)>3.*rms(front.result,0,&control.result),"right approach");
    check(rms(rear.result,0,&control.result)>3.*rms(rear.result,1,&control.result),"rotated approach");
    check(rms(rocket.result,1,&front.result)>.008,"rocket and wire pitch");
    auto silent=base;
    silent.projectile(Weapon::Wire,12.,275.);
    silent.render(60);
    silent.projectile(Weapon::Vehicle,12.,7.);
    silent.ord.shots.front().enemy=false;
    silent.render(60);
    check(silent.result==control.result,"inaudible friendly or distant rounds");
    front.ord.shots.clear();
    front.render(75);control.render(75);
    check(std::equal(front.result.end()-800,front.result.end(),control.result.end()-800),"stale approach or lock cue");
    auto warning=base;
    warning.ord.alerts={{AlertStage::Incoming,Weapon::Stinger,{0.,-18.,600.}}};
    warning.projectile(Weapon::Wire,16.,0.);
    warning.render(120);
    auto near=base;
    near.projectile(Weapon::Wire,16.,0.);near.render(120);
    check(rms(warning.result,0,&near.result)>.003,"approach suppressed alarm");
    auto a=base,b=base;
    a.projectile(Weapon::Wire,10.,0.);
    a.listener.rpm=3600.;a.listener.pitchRate=1.;
    a.render(45,Unit::Heavy);b.render(45,Unit::Heavy);
    check(a.result==b.result,"vehicle effects reached flight mixer");
}
void guns(Scene s,Weapon weapon,const fs::path& folder,const char* name){
    s.selected=weapon;
    CombatInput in;
    in.craft=Unit::AA;in.pos=s.listener.pos;in.weapon=weapon;
    std::vector<Target> actors={{2,Unit::Jet,{360.,0.,600.},{},5.25,100000.}};
    std::vector<int> launches;
    auto reference=s;
    double weakest=1.;
    for(int tick=0;tick<420;++tick){
        in.fire=tick>=36&&tick<324;
        s.ord.step(in,actors);
        s.render();
        const bool fired=std::any_of(s.ord.events.begin(),s.ord.events.end(),
            [](const CombatEvent& e){return e.kind==EventKind::Launch;});
        if(fired)launches.push_back(tick);
        // Same alerts, impacts and rack state. Suppress only muzzle events.
        reference.ord=s.ord;
        std::erase_if(reference.ord.events,[](const CombatEvent& e){return e.kind==EventKind::Launch;});
        reference.render();
        if(fired){
            double energy=0.;
            for(auto i=s.result.size()-800;i<s.result.size();++i){
                const int value=s.result[i]-reference.result[i];
                energy+=double(value)*value;
            }
            weakest=std::min(weakest,std::sqrt(energy/800.)/32768.);
        }
    }
    check(!launches.empty()&&weakest>.001,"silent trigger");
    check(std::equal(s.result.begin(),s.result.begin()+800*launches.front(),reference.result.begin()),"premature trigger");
    const int count=weapon==Weapon::AA20?96:weapon==Weapon::AA30?14:2;
    check(int(launches.size())==count,"unexpected firing cadence");
    if(weapon==Weapon::AA30){
        // Rate in the supplied 30 mm firing table. Check the actual PCM
        // against the dry mix, not just the number of trigger events.
        for(std::size_t n=1;n<launches.size();++n){
            const int a=launches[n-1],b=launches[n];
            check(b-a>=20&&b-a<=21,"AA30 cadence");
            double tail=0.;
            for(int k=(a+15)*800;k<b*800;++k){
                double d=(s.result[k]-reference.result[k])/32768.;
                tail+=d*d;
            }
            check(std::sqrt(tail/((b-a-15)*800.))<.003,"AA30 tail masked next shot");
        }
    }
    if(weapon==Weapon::AA20||weapon==Weapon::AA30)
        check(std::equal(s.result.end()-800,s.result.end(),reference.result.end()-800),"gun loop persisted");
    if(!folder.empty())writeWave(folder/(std::string(name)+".wav"),s.result);
    std::cout<<name<<" launches="<<launches.size()<<" rms="<<rms(s.result)<<" min trigger="<<weakest<<'\n';
}
void driving(Scene s,const fs::path& folder){
    for(int k=0;k<1020;++k){
        s.listener.throttle=mix(s.listener.throttle,k>=90&&k<694?1.:0.,.092);
        s.speed=clamp(k<694?(k-90)*dt*4.2:19.44-(k-694)*dt*10.6,0.,19.44);
        const double v=s.speed*3.6;
        const double fraction=v<16.?v/16.:v<32.?(v-16.)/16.:v<50.?(v-32.)/18.:(v-50.)/20.;
        const double rpm=810.+(v<.54?0.:850.)+1410.*fraction+795.*s.listener.throttle;
        s.listener.rpm=mix(s.listener.rpm,rpm,.072);
        s.listener.yawRate=1.72*std::sin(k*.039)*smooth(135.,195.,k)*(1.-smooth(430.,460.,k));
        s.listener.pitchRate=k>471&&k<504?.97:0.;
        s.listener.pilot=k>480;
        s.listener.zoom=smooth(499.,555.,k)*(1.-smooth(750.,780.,k));
        if(k>=600&&k<801)s.projectile(k<700?Weapon::Wire:Weapon::Vehicle,k<700?11.:-15.,121.-1.65*(k%100));
        else s.ord.shots.clear();
        s.render();
    }
    if(!folder.empty())writeWave(folder/"drive.wav",s.result);
}
} // namespace

int main(int argc,char** argv){
    try{
        const fs::path content=argc>1?argv[1]:"AirshiftUE/Content/Flight";
        const fs::path report=argc>2?argv[2]:"";
        if(!report.empty())fs::create_directories(report);
        FlightAudio audio;
        Ordnance rack;
        check(audio.load(content/"audio.dat")&&rack.load(content/"ordnance.dat"),"source files");
        Scene base(audio,rack);
        motor(base);direction(base);
        guns(base,Weapon::AA20,report,"aa20");
        guns(base,Weapon::AA30,report,"aa30");
        guns(base,Weapon::AAPair,report,"pair");
        guns(base,Weapon::AARadar,report,"radar");
        driving(base,report);
        auto test=base;
        test.projectile(Weapon::Vehicle,1.,0.);
        test.ord.events.assign(64,{EventKind::Launch,Weapon::AA30});
        test.render(10);
        test.volume=0.;test.result.clear();test.render(10);
        check(std::all_of(test.result.begin(),test.result.end(),[](auto v){return v==0;}),"muted output");
        test.mixer.reset();base.render(8);test.ord=base.ord;test.result.clear();test.volume=base.volume;test.render(8);
        check(test.result==base.result,"non-deterministic reset");
        std::cout<<"PASS AA drive, turret, optics, four live racks, approach direction, limiter and reset\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<"FAIL "<<e.what()<<'\n';
        return 1;
    }
}
