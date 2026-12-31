// Public 48 kHz output tests. The last two cases fly a real interception
// and shoot down a real drill helicopter without injecting combat events.
#include "Hangar.h"
#include "StrikePilot.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace air;
using Samples=std::vector<std::int16_t>;
using Block=std::array<std::int16_t,FlightAudio::framesPerTick*FlightAudio::channels>;
constexpr auto words=Block{}.size();
void require(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}

// Compare identical engine / alarm timelines with only the specified
// events changed. Measuring the difference removes the ambient floor.
Samples cue(const RangeSession& g,std::vector<CombatEvent> events,bool alarm=false,
            double volume=.8,int count=1,int gap=1) {
    auto audio=g.audio;
    auto o=g.ord;
    if(alarm)o.alerts={{AlertStage::Incoming,Weapon::Stinger,{0.,100.,0.}}};
    Samples samples;
    Block pcm;
    for(int i=-24;i<84;++i) {
        o.time+=dt;
        o.events.clear();
        if(i>=0&&i%gap==0&&i/gap<count)o.events=events;
        audio.tick(o,{},Quat{},Unit::Jet,80.,.3,false,0.,0,volume,pcm.data());
        if(i>=0)samples.insert(samples.end(),pcm.begin(),pcm.end());
    }
    return samples;
}
double rms(const Samples& x,const Samples& base,int first,int end) {
    double energy=0.;
    for(std::size_t i=first*words;i<end*words;++i) {
        const double value=(x[i]-base[i])/32768.;
        energy+=value*value;
    }
    return std::sqrt(energy/((end-first)*words));
}
void responses(const RangeSession& g) {
    CombatEvent hit{EventKind::Hit,Weapon::Cannon30,{200.,0.,0.}};
    hit.victim=Unit::Tank;hit.amount=1.5;hit.target=17;
    auto kill=hit;kill.kind=EventKind::Kill;
    const auto silent=cue(g,{}),plate=cue(g,{hit}),destroyed=cue(g,{kill});
    require(destroyed==cue(g,{hit,kill})&&destroyed==cue(g,{kill,hit}),"lethal hit doubled");
    auto enemy=kill;enemy.enemy=true;
    require(silent==cue(g,{enemy}),"enemy kill played a player confirmation");
    auto aircraft=hit;aircraft.victim=Unit::Heavy;
    auto foot=hit;foot.victim=Unit::Infantry;
    const auto person=cue(g,{foot}),skin=cue(g,{aircraft});
    foot.kind=EventKind::Kill;
    const auto down=cue(g,{foot});
    require(rms(plate,silent,0,1)>.035&&rms(skin,silent,0,1)>.035,"missing initial impact");
    require(rms(plate,person,0,6)>.035&&rms(plate,skin,0,6)>.035,"materials indistinguishable");
    require(rms(down,silent,0,6)>1.25*rms(person,silent,0,6),"infantry finish lost in hits");
    require(rms(destroyed,silent,0,6)>1.25*rms(plate,silent,0,6),"vehicle finish lost in hits");
    require(!rms(down,silent,36,84)&&rms(destroyed,silent,36,43)>.002,"short versus long release");
    require(!rms(destroyed,silent,65,84),"leaked into the ambient stream");
    const auto warning=cue(g,{},true),under=cue(g,{hit},true);
    const auto ratio=rms(under,warning,0,6)/rms(plate,silent,0,6);
    require(ratio>.28&&ratio<.78&&!rms(under,warning,22,84),"alarm gain or phase affected");
    const auto burst=cue(g,{hit},false,.8,20,3);
    for(int i=0;i<20;++i)
        require(rms(burst,silent,3*i,3*i+1)>.025,"dropped a 40 Hz impact");
    require(burst==cue(g,{hit},false,.8,20,3),"non-deterministic attack sequence");
    const auto muted=cue(g,{kill},true,0.,20,3);
    require(std::all_of(muted.begin(),muted.end(),[](auto x){return x==0;}),"mute leaked a cue");
    std::vector<CombatEvent> stress(32,{EventKind::Launch,Weapon::Cannon30});
    stress.push_back(hit);stress.push_back(kill);
    const auto overload=cue(g,stress,true,1.,60);
    require(std::all_of(overload.begin(),overload.end(),[](auto x){return std::abs(int(x))<=30000;}),
            "overload exceeded PCM headroom");
}

void victory(RangeSession& g,Options o,bool aa) {
    if(aa){
        o.course=Training::defence;o.training.gun=1;o.training.evasive=false;
    }else{
        o.course=Training::delivery;o.setAircraft(2);o.secondary[2]=secondaryCount(2)-1;
        o.training.airdrop=5;o.training.manual=false;o.training.location=1;
    }
    o.volume=80;
    g.reset(o);
    exercise::StrikePilot pilot{true,true};
    while(!g.finished()&&g.ticks<120*40) {
        if(!aa){g.step(pilot.sample(g));continue;}
        // Track the straight-in attacker with mouse deltas, compensating
        // travel time and gravity using the selected cannon's own table.
        const auto& t=g.traffic.targets.front();
        const auto& gun=g.ord.spec(g.selected());
        auto offset=t.pos-g.camera().aimOrigin;
        const double travel=offset.length()/gun.speed;
        offset+=t.vel*(travel+.026);
        offset.z+=.5*gun.gravity*travel*travel;
        const auto p=g.jet.rot.conj().rotate(offset);
        const double scale=.108*rad*g.opt.training.sensitivity*.01;
        // Don't exhaust the cannon's heat budget before the attacker
        // reaches the range, now that its ingress starts 1,200 m out.
        Command c;c.fire=offset.length()<gun.range&&p.x>0.;
        c.flight.dx=clamp(std::remainder(std::atan2(p.y,p.x)-g.drill.demandYaw,2*pi)/scale,-12.,12.);
        c.flight.dy=clamp((std::atan2(p.z,std::hypot(p.x,p.y))-g.drill.demandPitch)/scale,-12.,12.)
                    *(g.opt.training.invertTurret?1.:-1.);
        g.step(c);
    }
    if(!g.finished()||!g.passed||!g.alive()||g.ord.kills!=1||!g.releasing())
        std::cerr<<"terminal audio fixture AA "<<aa<<" time "<<g.ord.time<<" finished "<<g.finished()
                 <<" passed "<<g.passed<<" hp "<<g.ord.hp<<" hits "<<g.ord.hits<<" kills "<<g.ord.kills
                 <<" releasing "<<g.releasing()<<" phase "<<int(g.drill.phase)<<" repairs "<<g.drill.repairs
                 <<" damage "<<g.drill.dealt<<" opponent "<<(g.traffic.targets.empty()?0.:g.traffic.targets.front().hp)<<'\n';
    require(g.finished()&&g.passed&&g.alive()&&g.ord.kills==1&&g.releasing(),"missing last-hit release");
    require(!g.showingCrash()&&g.hit.victim==(aa?Unit::Heavy:g.drill.target),"wrong terminal state");
    const auto ticks=g.ticks;
    const auto seconds=g.ord.time;
    const auto score=g.score;
    const auto position=g.jet.pos;
    const auto history=g.history.size();
    Samples tail;
    for(int i=0;i<RangeSession::confirmTicks;++i) {
        require(g.releasing(),"prematurely stopped the release");
        g.advanceCrash();
        tail.insert(tail.end(),g.pcm.begin(),g.pcm.end());
    }
    const Samples zero(tail.size());
    require(rms(tail,zero,3,24)>.02&&rms(tail,zero,RangeSession::confirmTicks-6,RangeSession::confirmTicks)<.003,"truncated or noisy tail");
    require(!g.releasing()&&g.ticks==ticks&&g.ord.time==seconds&&g.score==score&&
            (g.jet.pos-position).length2()==0.&&g.history.size()==history,"tail advanced combat");
    std::cout<<(aa?"AA":"interception")<<" hits="<<g.ord.hits<<" time="<<seconds
             <<" release="<<g.releaseFrame<<" ticks\n";
    g.reset(o);
    require(!g.releasing()&&g.releaseFrame==0&&g.pcm==Block{},"tail survived reset");
}
} // namespace

int main(int argc,char** argv){
    try {
        const std::filesystem::path data=argc>1?argv[1]:"AirshiftUE/Content/Flight";
        RangeSession g;
        Pilot pilot;
        std::string why;
        if(!g.load(data,why))throw std::runtime_error(why);
        require(pilot.load(data,{}),"could not load pilot");
        hangar::firstFlight(pilot.opt);
        responses(g);
        victory(g,pilot.opt,true);
        victory(g,pilot.opt,false);
        std::cout<<"PASS impact materials, kill priority, warning mix, burst, mute and frozen tails\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<"FAIL ImpactAudio "<<e.what()<<'\n';return 1;
    }
}
