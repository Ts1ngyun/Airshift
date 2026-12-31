// Exercise full dogfights with ordinary pilot axes. Derive the merge time from
// measured positions and headings, independently of Dogfight::HoverWindow.
#include "DuelInputs.h"
#include "Hangar.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
using namespace air;
namespace fs=std::filesystem;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Case {int style,turn,entry;double reverseAt=0.;};
struct Record {
    int entries=0,late=0,unsafe=0,rounds=0;
    double slow=1.e5,lastMerge=-99.,lastNear=-99.,lastExit=-99.,hover=0.;
};
void verifyThreats(const Dogfight& r,const Jet& player){
    // Copies allow a repeatable change of circumstances while the original
    // engagement continues under the real flight model.
    auto pilot=std::make_unique<Dogfight>(r);
    auto& ai=*pilot;
    const auto retreat=[&](const Jet& other){
        return ai.abandonHover(other,Dogfight::HoverUse::Intercept);
    };
    require(!retreat(player),"invalid interception at entry");
    ai.plan.lastHit=ai.age;require(retreat(player),"kept stop after a hit");
    ai.plan.lastHit=r.plan.lastHit;
    ai.plan.lastThreat=ai.age;require(retreat(player),"ignored inbound shot");
    ai.plan.lastThreat=r.plan.lastThreat;
    ai.window.visible=false;require(retreat(player),"ignored cover");
    ai.window.visible=true;
    Jet turn=player;
    turn.rot=Quat::axis({0.,0.,1.},pi)*turn.rot;
    require(retreat(turn),"continued facing the other gun");
    ai.enabled=false;require(retreat(player),"continued after firing was disabled");
}
Record flight(RangeSession& g,Case a,int version,bool fire,bool hit=false){
    const bool legacy=version<=11;
    Options o;hangar::firstFlight(o);
    o.volume=0;o.duration=0;o.course=3;o.setAircraft(0);o.opponent=0;
    o.rivalStyle=a.style;o.encounter=a.entry;o.difficulty=1;o.enemyFire=fire;
    o.rivalStore=a.entry%3;o.legacy213=legacy;o.legacy214=version<=12;o.legacy215=version<=13;
    g.reset(o);g.ord.durability(0);
    auto& r=g.traffic.rivalPilot;
    const double height=g.jet.pos.z;
    const int id=g.traffic.targets.front().id;
    Record m;
    bool struck=false;
    double unlock=-1.;
    // The speed floor closes the old slow-turn opportunity. In a live
    // pass hold a boosted turn, then cross the circle and decelerate.
    // Allow the late interception to complete, still on actual pilot axes.
    for(int i=0;i<(a.reverseAt?90:80)*120;++i){
        const double now=i*dt;
        Command c;
        const bool reversed=a.reverseAt&&now>=a.reverseAt;
        const int hand=a.entry%2?1:-1;
        c.flight=duel_input::human(g,reversed?0:a.turn,reversed?-hand:hand,height,now);
        if(reversed)c.flight.throttle=-1.;
        auto previous=r.body.mode;
        if(hit&&!struck&&previous==JetMode::Entering){
            g.traffic.targets.front().hp-=6.;
            struck=true;
        }
        g.step(c);
        const auto& target=g.traffic.targets.front();
        require(target.hp>0&&target.id==id&&g.alive()&&!g.finished(),"lost either airframe");
        require(!r.body.switchBlocked&&!r.review.overheated,"mode rejection or overheated gun");
        require(r.duel.active==(version>=14),"wrong pursuit version");
        require(r.window.enabled!=legacy,"wrong pilot version");
        const auto d=g.jet.pos-target.pos,v=target.vel-g.jet.vel;
        const auto f=target.rot.forward(),u=g.jet.rot.forward();
        double range=d.length(),face=dot(f,d.unit()),aspect=dot(u,-d.unit());
        if((range<560.&&face>.61&&aspect>.61&&dot(v,d.unit())>55.)||
           (range<360.&&dot(f,u)<-.35&&v.length()>63.))m.lastMerge=now;
        if(range<275.)m.lastNear=now;
        const auto mode=r.body.mode;
        if(mode==JetMode::Entering&&previous==JetMode::Cruise){
            ++m.entries;
            if(now-m.lastMerge<12.||now-m.lastNear<8.)++m.unsafe;
            if(!legacy){
                require(fire&&now>=16.&&now-m.lastExit>=34.,"unearned or repeated stop");
                require(aspect<0.&&range>420.&&face>.65&&r.input.mode,"stopping in the other gun arc");
                verifyThreats(r,g.jet);
            }
        }
        if(mode==JetMode::Hover){
            if(previous==JetMode::Entering)unlock=now+r.body.cool;
            m.hover+=dt;
        }
        if(mode==JetMode::Leaving&&previous==JetMode::Hover){
            require(unlock>=0.&&now+dt>=unlock,"ignored transition recovery");
            if(struck)require(now-unlock<2.*dt,"did not leave on first legal edge");
            ++m.late;
        }
        if(mode==JetMode::Cruise&&previous==JetMode::Leaving)m.lastExit=now;
        if(now-m.lastMerge<6.)m.slow=std::min(m.slow,target.vel.length()*3.6);
        for(const auto& e:g.ord.events)if(e.enemy&&e.kind==EventKind::Launch){
            require(fire,"weapon fired in a dry run");
            if(mode!=JetMode::Cruise)++m.rounds;
        }
    }
    require(legacy||m.unsafe==0,"entered VTOL after merge");
    require(!hit||(struck&&m.late),"no withdrawal after hit");
    if(fire&&!legacy)require(r.review.primaryShots>0,"no cannon use");
    return m;
}
// A controlled, blind-side pass where the gun is off-axis and stopping
// is legal. Natural pursuits need not contain any hover at all.
void safeOpportunity(RangeSession& g){
    Options o;hangar::firstFlight(o);o.course=3;o.setAircraft(0);
    o.opponent=0;o.rivalStyle=2;o.enemyFire=true;o.volume=0;
    g.reset(o);g.ord.durability(0);
    for(int n=0;n<5;++n)g.step({});
    auto rival=std::make_unique<Dogfight>(g.traffic.rivalPilot);auto& r=*rival;
    auto hull=g.traffic.targets.front();auto pilot=g.jet;
    r.body.reset({0.,0.,600.},{},97.);
    pilot.reset({515.,135.,600.},{},69.);
    r.age=40.;r.leg=Dogfight::Leg::Pursuit;r.plan={};r.window={};
    r.window.enabled=r.window.visible=true;r.window.clearTime=2.;
    r.aim=pilot.pos-r.body.pos;r.input={};
    const auto ok=[&]{return r.canConvert(pilot,hull,Dogfight::HoverUse::Intercept);};
    require(r.duel.active&&ok(),"no legal intercept from a clear blind side");
    r.window.lastMerge=r.age-11.9;require(!ok(),"unsafe post-merge stop");
    r.window.lastMerge=-120.;r.window.lastClose=r.age-7.95;
    require(!ok(),"stopped after crossing");
    r.window.lastClose=-120.;r.plan.lastHit=r.age-.5;
    require(!ok(),"damage did not block new hover");
    r.plan.lastHit=-60.;r.body.cool=.5;require(!ok(),"mode cooldown ignored");
    r.body.cool=0.;r.plan.quiet=13.;r.plan.nextCheck=0.;
    r.decide(pilot,o,hull,120.,1035.,false,false,false);
    require(r.input.mode&&r.plan.intent==Dogfight::Intent::Brake,"intercept never requested a mode change");
    verifyThreats(r,pilot);
}
void formats(const fs::path& out){
    for(int version:{11,12,13,14}){
        const bool old=version==11,prior=version<=12;
        Tape t;hangar::firstFlight(t.start);
        t.start.course=3;t.start.legacy213=old;t.start.legacy214=prior;t.start.legacy215=version<=13;
        t.data.resize(4);t.edits.push_back({2,t.start});
        const auto path=out/("version-"+std::to_string(version)+".flight");
        require(t.save(path),"cannot save fixture");
        std::ifstream f(path);std::string tag;f>>tag;
        require(tag=="AIRSHIFT_TAPE_"+std::to_string(version),"incorrect version");
        Tape read;
        require(read.load(path)&&read.edits.size()==1&&read.start.legacy213==old&&
                read.edits.front().settings.legacy213==old&&!read.start.legacy212&&
                read.start.legacy215==(version<=13)&&read.edits.front().settings.legacy215==(version<=13)&&
                read.start.legacy214==prior&&read.edits.front().settings.legacy214==prior,
                "live edit lost flight policy");
    }
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    fs::create_directories(argv[2]);formats(argv[2]);
    auto session=std::make_unique<RangeSession>();auto& g=*session;
    std::string reason;if(!g.load(argv[1],reason))throw std::runtime_error(reason);
    safeOpportunity(g);
    std::ofstream log(fs::path(argv[2])/"crossings.csv");
    log<<"style,turn,entry,old_unsafe,new_unsafe,old_min_kph,new_min_kph\n";
    for(Case a: {Case{1,2,4},Case{2,2,1},Case{2,2,7},Case{2,1,4}}){
        auto before=flight(g,a,11,true);
        auto after=flight(g,a,14,true);
        log<<a.style<<','<<a.turn<<','<<a.entry<<','<<before.unsafe<<','<<after.unsafe<<','<<before.slow<<','<<after.slow<<std::endl;
        require(before.unsafe>0&&after.entries==0&&after.slow>200.&&after.slow<500.,
                "missed crossing or low speed after merge");
    }
    for(Case a:{Case{1,4,6},Case{2,4,7}}){
        const auto result=flight(g,a,12,true);
        require(result.entries==1&&result.late==1&&result.rounds>0&&result.hover<2.2,"tape 12 missed interception");
        const auto live=flight(g,a,14,true);
        require(live.unsafe==0,"live slow turn unsafe stop");
    }
    require(flight(g,{2,4,7},12,false).entries==0,"archived dry stop");
    flight(g,{2,4,7},12,true,true);
    for(Case a:{Case{1,2,3,8.},Case{2,2,5,9.},Case{2,2,7,11.}}){
        const auto result=flight(g,a,13,true);
        require(result.entries==1&&result.late==1&&result.rounds>0&&result.hover<2.2,"no useful short interception");
    }
    require(flight(g,{2,2,7,11.},13,false).entries==0,"stopped for disabled weapons");
    flight(g,{2,2,7,11.},13,true,true);
    require(flight(g,{2,2,7,11.},14,false).entries==0,"dry pilot stopped");
    std::cout<<"PASS live blind-side hover command and brake gates, 4 paired merges, 2 archived + 3 v13 short armed intercepts, exit after damage, dry flight, v11/v12/v13/v14\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
