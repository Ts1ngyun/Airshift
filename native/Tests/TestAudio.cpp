// Airshift native mixer integration. Writes test WAVs for an independent
// sample-by-sample readback using Tools/audio.py --measure.
#include "FlightAudio.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace air;
namespace fs=std::filesystem;
using PCM=std::vector<std::int16_t>;
using Block=std::array<std::int16_t,FlightAudio::framesPerTick*FlightAudio::channels>;

int checks=0;
void verify(bool value,const char* test,int line) {
    ++checks;
    if(!value) throw std::runtime_error("line "+std::to_string(line)+" failed: "+test);
}
#define VERIFY(x) verify(bool(x),#x,__LINE__)

template<typename T>
void number(std::ostream& s,T word) {
    s.write(reinterpret_cast<const char*>(&word),sizeof(T));
}
void wav(const fs::path& file,const PCM& pcm) {
    std::ofstream f(file,std::ios::binary);
    VERIFY(f);
    const auto size=static_cast<std::uint32_t>(pcm.size()*2);
    f.write("RIFF",4);
    number(f,size+36U);
    f.write("WAVEfmt ",8);
    number(f,16U);
    number(f,std::uint16_t{1});
    number(f,std::uint16_t{2});
    number(f,48000U);
    number(f,192000U);
    number(f,std::uint16_t{4});
    number(f,std::uint16_t{16});
    f.write("data",4);
    number(f,size);
    f.write(reinterpret_cast<const char*>(pcm.data()),size);
    f.close();
    VERIFY(f);
}

PCM render(std::string test,FlightAudio mixer,Ordnance o) {
    PCM result;
    result.reserve(6*48000*2);
    CombatInput in;
    in.pos={0,0,150};
    std::vector<Target> actors;
    if(test=="cannons") actors={{3,Unit::Light,{115,0,150},{},4,10000}};
    int alerts=0, impacts=0, launches=0, trueAlerts=0;
    const bool stinger=test=="stinger" || test=="mixed" || test=="alternate" || test=="legacy";
    for(int k=0;k<720;++k) {
        in.threats.clear();
        in.repair=in.flare=in.fire=false;
        double speed=89., throttle=0., gain=.38;
        int bank=0;
        bool boost=false;
        if(k==60) {
            if(test=="wire" || test=="mixed") in.threats.push_back({7,{-600,0,150},0,Unit::Infantry,0.});
            if(test=="direct") in.threats.push_back({6,{-920,0,150},0,Unit::Infantry,0.});
        }
        if(k==150&&test=="wire-contact")in.threats.push_back({7,{-40,0,150},0,Unit::Infantry,0.});
        if(stinger) {
            if(k==30) in.threats.push_back({1,{-360,60,150}});
            if(k==300) in.flare=true;
            if(test=="alternate") bank=1;
            if(test=="legacy") bank=2;
        }
        if(test=="radar") {
            // Begin 140 m outside the AA terminal band so the same fixed
            // pre-capture and post-capture PCM sampling windows remain valid.
            if(k==48) in.threats.push_back({5,{-540,0,150},0,Unit::AA,0.});
            if(k==235) in.flare=true;
        }
        if(test=="laser") {
            if(k==30) in.threats.push_back({10,{-120,90,150}});
            if(k==300) in.flare=true;
        }
        if(test=="skills") {
            if(k==12) {o.hp=45; in.repair=true;}
            if(k==60) in.flare=true;
            if(k==104) mixer.marked();
            in.resupply=k>=430;
        }
        if(test=="cannons") {
            in.fire=(k>=48 && k<157) || (k>=240 && k<354) || (k>=480 && k<600);
            in.weapon=k<200 ? Weapon::Cannon20 : k<430 ? Weapon::Cannon25 : Weapon::Cannon30;
        }
        if(test=="sweep") {
            speed=clamp(30.+k*.235,0,125);
            throttle=clamp((k-120.)*.008,-1.,1.);
            boost=k>=290 && k<580;
        }
        o.step(in,actors);
        if(test=="radar"&&k>=48&&k<235){
            VERIFY(o.shots.size()==1);
            const auto& m=o.shots[0];
            const bool captured=(m.prev-in.pos).length()<=400.&&m.age>=.30;
            VERIFY(m.captured==captured&&(!o.alerts.empty())==captured);
        }
        if(test=="muted" || test=="stress") {
            gain=test=="muted" ? 0. : 1.;
            boost=true;
            if(k==0 || k==390) mixer.marked();
            o.alerts={{AlertStage::Incoming,Weapon::Stinger,in.pos+Vec3{20,80,0}}};
            if(k%8==0) {
                for(int i=0;i<32;++i) o.events.push_back({EventKind::Launch,Weapon::Cannon30,in.pos});
                o.events.push_back({EventKind::Death,Weapon::Stinger,in.pos});
            }
        }
        for(auto& e:o.events) {
            if(e.kind==EventKind::Launch) ++launches;
            if(e.kind==EventKind::Damage || e.kind==EventKind::Hit) ++impacts;
            if(test=="direct") VERIFY(e.kind!=EventKind::Evade);
        }
        if(!o.alerts.empty()) {
            ++alerts;
            if(std::any_of(o.alerts.begin(),o.alerts.end(),[](const auto& a){return a.weapon==Weapon::Stinger;}))
                ++trueAlerts;
            for(auto& alert:o.alerts)VERIFY(alert.weapon!=Weapon::AT4 && alert.weapon!=Weapon::FootWire);
        }
        if(stinger && k>=300) VERIFY(o.alerts.empty());
        Block pcm;
        pcm.fill(32767); // The mixer must replace every value, even when muted.
        mixer.tick(o,in.pos,in.rot,in.craft,speed,throttle,boost,0.,bank,gain,pcm.data());
        VERIFY(std::all_of(pcm.begin(),pcm.end(),[](std::int16_t s){return s>=-30000 && s<=30000;}));
        result.insert(result.end(),pcm.begin(),pcm.end());
    }
    if(test=="direct")VERIFY(alerts==0&&launches==1);
    if(test=="wire"||test=="wire-contact")VERIFY(alerts==0&&launches==1);
    if(test=="wire-contact") VERIFY(impacts==1 && o.hp==0.);
    if(stinger) VERIFY(alerts==270 && alerts==trueAlerts);
    if(test=="mixed") VERIFY(launches==2);
    if(test=="radar") VERIFY(alerts>12 && alerts<100);
    if(test=="cannons") VERIFY(launches>20 && impacts>=20);
    if(test=="muted") VERIFY(std::all_of(result.begin(),result.end(),[](std::int16_t s){return !s;}));
    std::cout<<"  "<<test<<" frames="<<result.size()/2<<" alerts="<<alerts
             <<" launches="<<launches<<" contacts="<<impacts<<'\n';
    return result;
}

Block block(FlightAudio& mixer,const Ordnance& o,int bank=0,double gain=.38) {
    Block buf;
    buf.fill(32767);
    mixer.tick(o,{},Quat{},Unit::Jet,89.,0.,false,0.,bank,gain,buf.data());
    return buf;
}

void continuity(const FlightAudio& initial,const Ordnance& base) {
    FlightAudio a=initial,b=initial;
    Ordnance state=base;
    state.alerts={{AlertStage::Incoming,Weapon::Stinger,{0,50,0},1.,5,99,1}};
    double left=0.,right=0.;
    for(int k=0;k<360;++k) {
        state.alerts.front().id=99;
        auto constant=block(a,state);
        state.alerts.front().id=k;
        auto switching=block(b,state);
        VERIFY(constant==switching);
        for(std::size_t i=0;i<constant.size();i+=2) {
            left+=double(constant[i])*constant[i];
            right+=double(constant[i+1])*constant[i+1];
        }
    }
    VERIFY(right>left*2.);
    a.reset(); b.reset();
    for(int k=0;k<120;++k) {
        state.alerts.front().stage=AlertStage::Locked;
        (void)block(a,state,0);
        (void)block(b,base,2);
    }
    auto ended=block(a,base);
    auto reference=block(b,base);
    // 48 sample frames of DC-safe de-click are allowed in this tick only.
    VERIFY(std::equal(ended.begin()+96,ended.end(),reference.begin()+96));
    VERIFY(block(a,base)==block(b,base));
    a.marked();
    auto muted=block(a,state,0,0);
    VERIFY(std::all_of(muted.begin(),muted.end(),[](std::int16_t v){return v==0;}));
    a.reset(); b.reset();
    VERIFY(block(a,base)==block(b,base));
    a.marked(); b.marked();
    for(int k=0;k<110;++k) {
        if(k==34) a.marked();
        VERIFY(block(a,base)==block(b,base));
    }
    FlightAudio unloaded;
    auto uninitialized=block(unloaded,state);
    VERIFY(std::all_of(uninitialized.begin(),uninitialized.end(),[](std::int16_t v){return v==0;}));
}
} // namespace

int main(int argc,char** argv) {
    try {
        const fs::path package=argc>1 ? argv[1] : "AirshiftUE/Content/Flight";
        const fs::path report=argc>2 ? argv[2] : "";
        FlightAudio mixer;
        Ordnance ord;
        VERIFY(ord.load(package/"ordnance.dat"));
        VERIFY(mixer.load(package/"audio.dat"));
        VERIFY(!mixer.load(package/"ordnance.dat") && mixer.loaded());
        if(!report.empty()) fs::create_directories(report);
        continuity(mixer,ord);
        const auto start=std::chrono::steady_clock::now();
        for(const auto* name:{"coast","wire","direct","stinger","mixed","alternate","legacy","cannons",
                               "skills","radar","laser","sweep","wire-contact","muted","stress"}) {
            auto data=render(name,mixer,ord);
            if(!report.empty()) wav(report/(std::string(name)+".wav"),data);
        }
        auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        std::cout<<"PASS 15 scenarios, "<<checks<<" checks. Simulated 90 s in "<<seconds
                 <<" s including combat ticks and optional WAV writes.\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"FAIL "<<e.what()<<'\n';
        return 1;
    }
}
