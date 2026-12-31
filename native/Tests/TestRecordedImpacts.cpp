// Regression for the optional ASI1 confirmation bank. The checks use only
// raw inputs, the public mixer and PCM output. No windows, profiles or devices.
#include "Hangar.h"
#include "TurretGuide.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace air;
namespace fs=std::filesystem;
using Samples=std::vector<std::int16_t>;
using Block=std::array<std::int16_t,FlightAudio::framesPerTick*FlightAudio::channels>;
constexpr int words=FlightAudio::framesPerTick*FlightAudio::channels;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}

void wave(const fs::path& path,const Samples& data){
    std::ofstream f(path,std::ios::binary);
    const auto append=[&](auto x){f.write(reinterpret_cast<const char*>(&x),sizeof(x));};
    const auto bytes=std::uint32_t(data.size()*2);
    f.write("RIFF",4);append(bytes+36U);f.write("WAVEfmt ",8);append(16U);
    append(std::uint16_t(1));append(std::uint16_t(2));append(48000U);append(192000U);
    append(std::uint16_t(4));append(std::uint16_t(16));f.write("data",4);append(bytes);
    f.write(reinterpret_cast<const char*>(data.data()),bytes);f.close();
    check(bool(f),"WAV output");
}

struct Slot { Samples pcm; };
using Slots=std::array<Slot,29>;
Slots readSlots(const fs::path& file){
    std::ifstream f(file,std::ios::binary);
    auto number=[&](){std::uint32_t x{};f.read(reinterpret_cast<char*>(&x),4);return x;};
    check(number()==0x31495341U&&number()==48000&&number()==29,"ASI1 header");
    Slots list;
    unsigned index=0;
    for(auto& item:list){
        check(number()==index++,"slot sequence");
        auto n=number();
        check(n>0&&n<=26000,"length");
        number();
        item.pcm.resize(n*2);
        f.read(reinterpret_cast<char*>(item.pcm.data()),n*4);
        check(f.good(),"short clip");
    }
    return list;
}

struct Event {
    Unit kind;
    Weapon weapon;
    int first, count;
    bool kill=false;
};
constexpr Event list[]={
    {Unit::Infantry,Weapon::Cannon20,0,1},
    {Unit::Laser,Weapon::Cannon30,0,1},
    {Unit::Infantry,Weapon::Cannon25,25,1,true},
    {Unit::Light,Weapon::MG762,1,15},
    {Unit::Scout,Weapon::AA20,16,3},
    {Unit::Heavy,Weapon::AA30,16,3},
    {Unit::AA,Weapon::Vehicle,19,3},
    {Unit::Transport,Weapon::Wire,19,3},
    {Unit::Tank,Weapon::Cannon30,22,3},
    {Unit::Tank,Weapon::Vehicle,26,3,true},
    {Unit::Heavy,Weapon::AA20,26,3,true},
    {Unit::Light,Weapon::Ground,26,3,true},
};

struct Audit {
    FlightAudio live,base;
    Ordnance rack;
    Slots slots;
    double worst=1.;
    int checks=0;
    Samples output;
    double gain=.8;
    explicit Audit(const fs::path& data):slots(readSlots(data/"impacts.dat")){
        check(live.load(data/"audio.dat")&&rack.load(data/"ordnance.dat"),"load");
        rack.reset();
        base=live;
    }
    void step(const Event* event,Samples& residual){
        Block a{},b{};
        rack.time+=dt;
        rack.events.clear();
        auto tick=[&](FlightAudio& mixer,Block& pcm){
            mixer.tick(rack,{},Quat{},Unit::Jet,86.,.35,false,0.,0,gain,pcm.data());
        };
        tick(base,b);
        if(event){
            CombatEvent c{EventKind::Hit,event->weapon,{300.,0.,0.}};
            c.victim=event->kind;c.amount=4.;c.target=17;
            rack.events.push_back(c);
            if(event->kill){c.kind=EventKind::Kill;rack.events.push_back(c);}
        }
        tick(live,a);
        for(int i=0;i<words;++i){
            check(std::abs(int(a[i]))<=30000,"mix overflow");
            residual.push_back(std::int16_t(int(a[i])-int(b[i])));
        }
        if(keep)output.insert(output.end(),a.begin(),a.end());
    }
    bool keep=true;
    int sample(Event e){
        Samples diff;
        for(int i=0;i<84;++i)step(i==0?&e:nullptr,diff);
        double peak=-2.;int slot=-1;
        for(int n=e.first;n<e.first+e.count;++n){
            const auto& clip=slots[n].pcm;
            double ab=0.,a2=0.,b2=0.;
            for(std::size_t i=0;i<clip.size();++i){
                const double a=clip[i], b=diff[i];
                ab+=a*b;a2+=a*a;b2+=b*b;
            }
            const double corr=ab/std::sqrt(a2*b2);
            if(corr>peak){peak=corr;slot=n;}
        }
        check(peak>.992,"recording mismatch or synthetic fallback");
        check(std::all_of(diff.end()-words*10,diff.end(),[](auto x){return x==0;}),"confirmation tail leak");
        ++checks;worst=std::min(worst,peak);
        return slot;
    }
    void verify(const fs::path& out){
        Samples unused;
        for(int i=0;i<36;++i)step(nullptr,unused);
        for(auto scene:list)sample(scene);
        wave(out/"feedback.wav",output);
        keep=false;
        // Confirm all variations by matching the isolated, post-mix waveform.
        for(int k:{3,4,6,8,9}){
            const auto e=list[k];
            int prior=-1;
            unsigned seen=0;
            for(int i=0;i<58;++i){
                const int index=sample(e)-e.first;
                check(index>=0&&index<e.count&&index!=prior,"repeated variation");
                if(e.count==15&&prior>=0)check(index%3!=prior%3&&index%5!=prior%5,"repeated bullet layer");
                prior=index;
                seen|=1U<<index;
                if(seen==(1U<<e.count)-1)break;
            }
            check(seen==(1U<<e.count)-1,"unreachable variation");
        }
        std::cout<<"Matched all 29 variations in "<<checks<<" emitted cues, min correlation "<<worst<<"\n";
    }
};

void backup(const fs::path& data,const fs::path& out){
    const auto original=out/"audio.dat", extra=out/"impacts.dat";
    fs::copy_file(data/"audio.dat",original);
    auto render=[&](){
        FlightAudio mix;Ordnance ord;
        check(mix.load(original)&&ord.load(data/"ordnance.dat"),"missing fallback");
        Samples result;
        for(int t=0;t<200;++t){
            ord.events.clear();
            if(t==35||t==91){
                CombatEvent e{t==35?EventKind::Hit:EventKind::Kill,Weapon::Cannon30,{200.,0.,0.}};
                e.victim=Unit::Tank;ord.events.push_back(e);
            }
            Block b{};
            mix.tick(ord,{},Quat{},Unit::Jet,75.,.3,false,0.,0,.8,b.data());
            result.insert(result.end(),b.begin(),b.end());
        }
        return result;
    };
    const auto missing=render();
    fs::copy_file(data/"impacts.dat",extra);
    check(missing!=render(),"sidecar wasn't used");
    {std::fstream file(extra,std::ios::in|std::ios::out|std::ios::binary);file.seekp(-1,std::ios::end);file.put(93);}
    check(missing==render(),"corrupt payload did not fall back");
    fs::resize_file(extra,137);
    check(missing==render(),"truncated payload did not fall back");
    fs::remove(original);fs::remove(extra);
}

void actual(const fs::path& data,const fs::path& out,bool custom){
    Pilot p;RangeSession g;
    std::string why;
    check(p.load(data,{})&&g.load(data,why),"range data");
    hangar::firstFlight(p.opt);
    p.opt.course=Training::defence;p.opt.volume=80;p.opt.duration=0;
    auto& mode=p.opt.training;
    mode.gun=0;mode.aaHealth=mode.heavyHealth=100;mode.evasive=true;mode.leadMode=1;
    if(custom)check(p.rebind(Act::Shoot,0,66),"custom fire binding");
    g.reset(p.opt);
    RawInput input;
    const auto key=[&](Act a){return p.mapping()[std::size_t(a)][0];};
    check(key(Act::Shoot)==(custom?66:1),"unexpected key");
    std::ofstream trace(out/(custom?"remap.csv":"inputs.csv"));
    trace<<"tick,dx,dy,mode,zoom,shoot,launched,hits,kills,health\n";
    Samples sound;
    int modeChanges=0,shots=0,kills=0;
    while(!g.finished()&&g.ticks<120*35){
        const auto trigger=exercise::track(g,true);
        const double factor=mix(1.,mode.scopeSensitivity*.01,g.drill.zoom);
        bool shoot=trigger.fire;
        if(g.ord.hits){
            int flying=0;
            for(const auto& item:g.ord.shots)if(item.zeroed&&!item.enemy)++flying;
            if(flying*(g.drill.dealt/g.ord.hits)>=g.traffic.targets.front().hp-1.e-5)shoot=false;
        }
        input.key(key(Act::Mode),g.ticks==42);
        input.key(key(Act::Seat),g.ticks==985);
        input.key(key(Act::Zoom),g.ticks>=960);
        if(g.ticks==985)check(!g.drill.zoom&&!g.jet.pilot,"external RMB changed the lens");
        input.key(key(Act::Shoot),shoot);
        input.move(clamp(trigger.flight.dx/factor,-11.,11.),clamp(trigger.flight.dy/factor,-11.,11.));
        auto c=p.sampleTick(input,1,0,(g.ticks+1)*dt,0.,g.jet.pilot);
        check(c.fire==shoot,"physical fire did not reach the simulation");
        modeChanges+=c.flight.mode;
        input.consumed();
        g.step(c);
        sound.insert(sound.end(),g.pcm.begin(),g.pcm.end());
        for(auto& e:g.ord.events)if(!e.enemy){
            if(e.kind==EventKind::Launch){++shots;check(c.fire,"trigger mismatch");}
            if(e.kind==EventKind::Kill)++kills;
        }
        trace<<g.ticks<<','<<c.flight.dx<<','<<c.flight.dy<<','<<c.flight.mode<<','<<c.flight.zoom
            <<','<<c.fire<<','<<shots<<','<<g.ord.hits<<','<<kills<<','<<g.traffic.targets.front().hp<<'\n';
    }
    check(modeChanges==1&&g.drill.leadMode==2&&g.drill.zoom>.98,"optic command");
    check(g.finished()&&g.releasing()&&g.passed&&g.ord.kills==1&&kills==1,"natural victory missing");
    check(g.drill.proShots==g.drill.proHits&&g.drill.proHits==120,"calibrated AA burst");
    auto ticks=g.ticks;
    while(g.releasing()){g.advanceCrash();sound.insert(sound.end(),g.pcm.begin(),g.pcm.end());}
    check(ticks==g.ticks&&g.releaseFrame==66,"native release");
    wave(out/(custom?"custom.wav":"AA.wav"),sound);
    std::cout<<p.label(Act::Mode)<<" / "<<p.label(Act::Zoom)<<" / "<<p.label(Act::Shoot)
             <<"  hits="<<g.ord.hits<<"/"<<shots<<"  kill tick="<<ticks<<"  release="<<g.releaseFrame<<'\n';
}
} // namespace
int main(int argc,char** argv){
    try{
        check(argc==3,"TestRecordedImpacts <Content/Flight> <new-directory>");
        fs::path data=argv[1],out=argv[2];
        check(fs::create_directories(out),"use a new scratch folder");
        Audit audit(data);audit.verify(out);backup(data,out);
        actual(data,out,false);actual(data,out,true);
        std::cout<<"PASS recorded impact routes, no repeats, fallback, raw keys and terminal PCM tail\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';return 1;
    }
}
