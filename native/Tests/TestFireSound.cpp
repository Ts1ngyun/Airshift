// Native ASG1 acceptance. Exercise public event and PCM interfaces only.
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
using PCM=std::vector<std::int16_t>;
constexpr int block=FlightAudio::framesPerTick*2;
using Tick=std::array<std::int16_t,block>;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void wave(const fs::path& file,const PCM& pcm){
    std::ofstream f(file,std::ios::binary);
    const auto word=[&](auto v){f.write(reinterpret_cast<const char*>(&v),sizeof(v));};
    const auto bytes=std::uint32_t(pcm.size()*2);
    f.write("RIFF",4);word(bytes+36u);f.write("WAVEfmt ",8);word(16u);
    word(std::uint16_t{1});word(std::uint16_t{2});word(48000u);word(192000u);
    word(std::uint16_t{4});word(std::uint16_t{16});f.write("data",4);word(bytes);
    f.write(reinterpret_cast<const char*>(pcm.data()),bytes);
    f.close();require(bool(f),"WAV");
}
double rms(const PCM& a,const PCM& b,int start,int stop,int ch=0){
    require(start>=0&&stop>start&&std::size_t(stop*block)<=a.size()&&a.size()==b.size(),"PCM bounds");
    double energy=0.;
    for(int n=start*block+ch;n<stop*block;n+=2){
        const double d=(a[n]-b[n])/32768.;
        energy+=d*d;
    }
    return std::sqrt(energy/((stop-start)*block/2));
}
struct Fixture{
    FlightAudio mixer;
    Ordnance rack;
    Jet pilot;
    bool pressed=false;
    Unit kind=Unit::AA;
    double level=.72;
    Weapon selected=Weapon::AA30;
    explicit Fixture(const fs::path& data){
        require(mixer.load(data/"audio.dat")&&rack.load(data/"ordnance.dat"),"load");
        rack.mount(Unit::AA);rack.reset();
        pilot.pos={0.,0.,300.};pilot.rpm=810.;pilot.pilot=false;
    }
    void event(EventKind type,int source=0,double side=0.,Unit victim=Unit::Heavy,int id=7){
        CombatEvent e{type,Weapon::AA30,pilot.pos+Vec3{0.,side,0.}};
        e.owner=Unit::AA;e.enemy=source!=0;e.source=source;
        e.victim=victim;e.target=72;e.amount=9.;e.id=id;
        rack.events.push_back(e);
    }
    template<typename Action>
    PCM render(int ticks,Action action)const{
        auto s=*this;
        PCM result;
        result.reserve(std::size_t(ticks)*block);
        for(int i=0;i<ticks;++i){
            s.rack.events.clear();
            action(i,s);
            Tick pcm;pcm.fill(32767);
            s.mixer.tick(s.rack,s.pilot.pos,s.pilot.rot,s.kind,0.,0.,false,0.,0,s.level,pcm.data(),
                         nullptr,&s.pilot,s.selected,false,s.pressed);
            for(auto v:pcm)require(std::abs(int(v))<=30000,"limiter");
            result.insert(result.end(),pcm.begin(),pcm.end());
        }
        return result;
    }
};
auto none=[](int,Fixture&){};
auto firing=[](int n,Fixture& s){
    s.pressed=n>=30&&n<180;
    if(s.pressed&&(n-30)%21==0)s.event(EventKind::Launch);
};
void burst(const Fixture& src,const fs::path& out){
    const auto idle=src.render(720,none);
    const auto hold=src.render(720,[](int,Fixture& s){s.pressed=true;});
    require(idle==hold,"input without a launch became audible");
    const auto gun=src.render(720,firing);
    const auto optic=src.render(720,[](int n,Fixture& s){s.pilot.pilot=true;firing(n,s);});
    const auto change=src.render(720,[](int n,Fixture& s){s.pilot.pilot=n>=115;firing(n,s);});
    const auto swapped=src.render(720,[](int n,Fixture& s){
        firing(n,s);if(n>=180){s.selected=Weapon::AAPair;s.pressed=true;}
    });
    const auto hot=src.render(720,[](int n,Fixture& s){
        firing(n,s);if(n>=180)s.pressed=true;
        if(n==180)s.event(EventKind::Hot);
    });
    const auto interrupted=src.render(720,[](int n,Fixture& s){
        firing(n,s);if(n>=180&&n<225)s.pressed=true;
    });
    require(gun==swapped,"switch didn't stop immediately");
    require(!rms(gun,idle,0,30)&&rms(gun,idle,30,42)>.03,"attack latency");
    // New fire events are the only timing source. Sample tails end before
    // the next 170 ms trigger even if the button stays down past overheat.
    require(interrupted==gun,"held trigger synthesised a report");
    for(int i=30;i<180;i+=21){
        require(rms(gun,idle,i,i+8)>.015,"silent shot");
        require(rms(gun,idle,i+15,i+20)<.003,"spurious between-shot fire");
    }
    require(!rms(gun,hot,268,719),"overheat left a running bed");
    require(rms(gun,optic,40,170)>.009,"missing cabin response");
    require(!rms(gun,change,0,115)&&rms(change,optic,161,179)<.0001,"sight restart or stale phase");
    require(!rms(gun,idle,243,720),"lingering automatic fire");
    // Feed a deliberately irregular sequence. No dependency on a metronome,
    // interval guesses, loop length, or event history across a view switch.
    const int ticks[]={30,66,89,132,154,191,281,302,329,349,480,503};
    const auto uneven=src.render(720,[&](int i,Fixture& s){
        s.pressed=true;
        if(std::find(std::begin(ticks),std::end(ticks),i)!=std::end(ticks))s.event(EventKind::Launch);
    });
    for(int i=0;i<720;++i){
        int since=1000;for(int tick:ticks)if(i>=tick)since=i-tick;
        if(!since)require(rms(uneven,idle,i,i+5)>.012,"late shot");
        if(since>15)require(rms(uneven,idle,i,i+1)<.003,"phantom shot");
    }
    auto demo=src.render(1512,[](int n,Fixture& s){
        const int at=n%504;
        s.pilot.pilot=n<504||(n>=1008&&at>=144);
        s.pressed=at>=30&&at<294;
        if(s.pressed&&(at-30)%21==0)s.event(EventKind::Launch);
    });
    wave(out/"optics.wav",demo);
    std::cout<<"attack="<<rms(gun,idle,30,42)<<" bed="<<rms(gun,idle,120,175)
             <<" release="<<rms(gun,idle,180,208)<<" late="<<rms(gun,idle,363,400)<<'\n';
}
void remote(Fixture src,const fs::path& out){
    src.kind=Unit::Heavy;src.selected=Weapon::Wire;
    const auto idle=src.render(820,none);
    auto scene=[&](double side,bool both,bool rear=false){
        return src.render(820,[&](int n,Fixture& s){
            s.pilot.rear=rear;
            if(n>=30&&n<210&&(n-30)%20==0){
                s.event(EventKind::Launch,11,side);
                if(both)s.event(EventKind::Launch,12,-side);
            }
        });
    };
    const auto near=scene(35.,false),medium=scene(235.,false),far=scene(570.,false);
    const auto over=scene(1030.,false),pair=scene(35.,true),behind=scene(35.,false,true);
    require(idle==over,"remote gun outside audible range");
    const auto n=rms(near,idle,116,203,1),m=rms(medium,idle,116,203,1),f=rms(far,idle,116,203,1);
    require(n>m&&m>f&&f>.005,"remote distance");
    require(n>2.3*rms(near,idle,116,203,0),"right gun pan");
    require(rms(behind,idle,116,203,0)>2.3*rms(behind,idle,116,203,1),"rear pan");
    require(rms(pair,near,116,203,0)>.03,"second gun stole first");
    require(!rms(near,idle,219,820),"remote loop after final bullet");
    const auto demo=src.render(1800,[](int i,Fixture& s){
        const int n=i%450;
        if(n<30||n>=189||(n-30)%21!=0)return;
        const int part=i/450;
        s.event(EventKind::Launch,11,part==0?-35.:part==1?120.:part==2?-410.:105.);
        if(part==3)s.event(EventKind::Launch,12,-90.);
    });
    wave(out/"remote.wav",demo);
    std::cout<<"3P RMS at 35 / 235 / 570 m="<<n<<" / "<<m<<" / "<<f<<'\n';
}
void explosions(Fixture src,const fs::path& out){
    src.kind=Unit::Scout;src.selected=Weapon::MG762;
    auto scenario=[&](EventKind event,Unit victim,int id,Weapon w=Weapon::MG762){
        return src.render(660,[&](int n,Fixture& s){
            if(n==30){s.event(event,0,140.,victim,id);s.rack.events.back().weapon=w;}
        });
    };
    const auto idle=src.render(660,none);
    for(auto kind:{Unit::Infantry,Unit::Dummy,Unit::Laser}){
        require(scenario(EventKind::Kill,kind,0)==scenario(EventKind::Kill,kind,1),"non-vehicle explosion");
    }
    for(auto kind:{EventKind::Hit,EventKind::Burst,EventKind::Impact,EventKind::Expire,EventKind::Damage})
        require(scenario(kind,Unit::Tank,0)==scenario(kind,Unit::Tank,3),"nonlethal explosion");
    const auto live=scenario(EventKind::Kill,Unit::Tank,42),ui=scenario(EventKind::Kill,Unit::Tank,0);
    require(rms(live,ui,32,80,1)>2.*rms(live,ui,32,80,0)&&rms(live,ui,105,129,1)>.02,"world explosion missing");
    require(!rms(live,idle,614,660),"explosion tail leak");
    const auto crash=scenario(EventKind::Death,Unit::Jet,0,Weapon::Crash);
    require(rms(crash,idle,39,60)>.03,"physical crash silent");
    const auto demo=src.render(1368,[](int n,Fixture& s){
        if(n==24||n==480||n==936)s.event(EventKind::Kill,0,n==24?-70.:n==480?235.:400.,Unit::Tank,n);
    });
    wave(out/"vehicles.wav",demo);
    std::cout<<"world blast L="<<rms(live,ui,32,80,0)<<" R="<<rms(live,ui,32,80,1)<<'\n';
}
void fallbacks(const fs::path& data,const fs::path& out,const Fixture& src){
    const auto scratch=out/"compat";
    require(fs::create_directory(scratch),"scratch");
    for(auto name:{"audio.dat","impacts.dat","ordnance.dat"})
        fs::copy_file(data/name,scratch/name);
    const auto bank=scratch/"gunnery.dat";
    const Fixture old(scratch);
    require(old.render(350,firing)==src.render(350,firing),"rotary gun bed reintroduced");
    auto blast=[](int n,Fixture& s){if(n==30)s.event(EventKind::Kill,0,37.,Unit::Tank,2);};
    const auto before=old.render(350,blast);
    require(before!=src.render(350,blast),"no vehicle explosion bank");
    auto verify=[&](){require(Fixture(scratch).render(350,blast)==before,"partial or corrupt bank accepted");};
    fs::copy_file(data/"gunnery.dat",bank);
    const auto size=fs::file_size(bank);
    std::ofstream(bank,std::ios::app|std::ios::binary).put('x');verify();
    fs::resize_file(bank,size);
    {std::fstream f(bank,std::ios::in|std::ios::out|std::ios::binary);
        f.seekg(1042719);const auto byte=f.get();f.seekp(1042719);f.put(char(byte^17));}
    verify();
    fs::resize_file(bank,45);verify();
    fs::remove(bank);
    auto standard=[](int n,Fixture& s){
        const auto i=n/32+1;
        if(n%32==0&&i<int(Weapon::Count)&&i!=int(Weapon::AA30)){
            s.event(EventKind::Launch);
            s.rack.events.back().weapon=static_cast<Weapon>(i);
        }
        if(n==11)s.mixer.marked();
        if(n==78)s.rack.alerts={{AlertStage::Incoming,Weapon::Stinger,{0.,55.,280.}}};
        if(n==242)s.rack.alerts.clear();
        if(n==412)s.event(EventKind::Hit);
        if(n==539)s.event(EventKind::Kill,0,18.,Unit::Infantry);
        if(n==723)s.event(EventKind::Kill,0,18.,Unit::Tank,0);
    };
    require(old.render(1040,standard)==src.render(1040,standard),"changed non-AA30, UI or warning");
    auto silence=src.render(290,[](int n,Fixture& s){
        s.level=0.;firing(n,s);
        if(n%32==0)for(int i=0;i<27;++i)s.event(EventKind::Kill,0,12.+i,Unit::AA,i+1);
    });
    require(std::all_of(silence.begin(),silence.end(),[](auto v){return !v;}),"muted gun or blast leaked");
}
void actual(const fs::path& data,const fs::path& out){
    Pilot p;RangeSession g;
    std::string why;
    require(p.load(data,{})&&g.load(data,why),"range");
    hangar::firstFlight(p.opt);
    p.opt.course=Training::defence;p.opt.volume=75;p.opt.duration=0;
    auto& mode=p.opt.training;
    mode.gun=1;mode.aaHealth=mode.heavyHealth=100;mode.evasive=true;mode.leadMode=1;
    g.reset(p.opt);RawInput input;
    auto key=[&](Act a){return p.mapping()[std::size_t(a)][0];};
    PCM pcm;
    int launched=0,firedAt=0,zoomed=0,kills=0;
    while(!g.finished()&&g.ticks<120*35){
        auto cmd=exercise::track(g,true);
        const auto factor=mix(1.,mode.scopeSensitivity*.01,g.drill.zoom);
        input.key(key(Act::Mode),g.ticks==42);
        // RMB alone must not select the gunner seat. Explicitly enter
        // with the player's actual seat binding after five external shots.
        input.key(key(Act::Seat),launched>=5);
        input.key(key(Act::Zoom),launched>=4);
        if(launched==4)require(!g.jet.pilot&&!g.drill.zoom,"RMB switched seats");
        input.key(key(Act::Shoot),cmd.fire);
        input.move(clamp(cmd.flight.dx/factor,-11.,11.),clamp(cmd.flight.dy/factor,-11.,11.));
        const auto c=p.sampleTick(input,1,0,(g.ticks+1)*dt,0.,g.jet.pilot);
        input.consumed();
        g.step(c);
        pcm.insert(pcm.end(),g.pcm.begin(),g.pcm.end());
        for(auto& e:g.ord.events)if(!e.enemy){
            if(e.kind==EventKind::Launch){
                require(c.fire&&e.weapon==Weapon::AA30,"wrong firing route");
                if(!launched)firedAt=g.ticks;
                ++launched;zoomed+=g.jet.pilot;
            }
            if(e.kind==EventKind::Kill)++kills;
        }
    }
    require(launched>0&&zoomed>0&&zoomed<launched,"missing real seat transition");
    require(g.finished()&&g.releasing()&&g.passed&&kills==1&&g.ord.kills==1,"natural kill");
    const auto ticks=g.ticks;
    while(g.releasing()){g.advanceCrash();pcm.insert(pcm.end(),g.pcm.begin(),g.pcm.end());}
    require(g.ticks==ticks&&g.releaseFrame==66,"native release");
    wave(out/"live.wav",pcm);
    std::cout<<"live raw input first tick="<<firedAt<<" launched="<<launched<<" in sight="<<zoomed
             <<" hits="<<g.ord.hits<<" kill tick="<<ticks<<" release="<<g.releaseFrame<<'\n';
}
}
int main(int argc,char** argv){
    try{
        require(argc==3,"TestFireSound <Content/Flight> <new scratch dir>");
        const fs::path data=argv[1],out=argv[2];
        require(fs::create_directories(out),"new scratch dir required");
        Fixture base(data);
        burst(base,out);remote(base,out);explosions(base,out);
        fallbacks(data,out,base);actual(data,out);
        std::cout<<"PASS AA30 one-shot, trigger gaps, optics, distance, vehicle explosion, compatibility, live input\n";
    }catch(const std::exception& e){
        std::cerr<<"FAIL "<<e.what()<<'\n';return 1;
    }
}
