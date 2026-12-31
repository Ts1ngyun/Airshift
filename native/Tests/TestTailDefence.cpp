// Airshift opponent policy. PilotReplay is an ordinary airframe initialized
// from the spawn and the virtual pilot's controls, not from its later poses.
#include "DuelInputs.h"
#include "PilotReplay.h"
#include "Hangar.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
using namespace air;
void require(bool pass,const char* message){if(!pass)throw std::runtime_error(message);}
void isolated(const Dogfight& model,const Jet& other) {
    // A local fixture tests the decision, including the case where the
    // afterburner is already cooling. Actual combat axes are checked below.
    auto cp=std::make_unique<Dogfight>(model);
    auto& r=*cp;
    r.age=30.;r.window={};r.window.enabled=r.window.visible=true;
    r.plan={};r.defence={};r.input={};r.body.reset({0.,0.,600.},{},95.);
    Jet pursuer=other;
    pursuer.reset({-310.,0.,600.},{},95.);
    require(r.defendTail(pursuer,120.,1000.),"ignored steady pursuit");
    require(r.input.boost&&r.input.throttle>0.&&!r.defence.crossing&&std::abs(r.input.pitch)>.9,
            "held brake with no closing speed");
    auto safe=std::make_unique<Dogfight>(r);
    safe->body.heat=1.;safe->body.hot=true;safe->age+=dt;
    require(safe->defendTail(pursuer,120.,1000.)&&!safe->input.boost&&
            std::abs(safe->input.pitch)>.8,"no hot-engine manoeuvre");
    const auto pitch=r.input.pitch;
    r.age+=.4;r.plan.lastHit=r.age;
    require(r.defendTail(pursuer,120.,1000.)&&r.input.pitch*pitch<0.&&r.input.throttle>0.,
            "hit did not change plane");
    r.age+=dt;r.plan.lastHit=r.age;
    require(r.defendTail(pursuer,120.,1000.)&&r.input.pitch*pitch<0.,"chattered at gun rate");
    r.plan={};r.defence={};r.input={};r.body.reset({0,0,600.},{},70.);
    pursuer.reset({-100.,0.,600.},{},125.);
    require(r.defendTail(pursuer,120.,1000.)&&r.defence.crossing&&!r.input.boost&&r.input.throttle<0.,
            "no short crossover for a rapidly closing follower");
    r.age+=dt;r.plan.lastHit=r.age;
    require(r.defendTail(pursuer,120.,1000.)&&!r.defence.crossing&&r.input.boost&&r.input.throttle>0.,
            "damage did not interrupt short brake");
    r.plan={};r.defence={};r.input={};r.window.visible=false;
    require(!r.defendTail(pursuer,120.,1000.),"detected a target behind cover");
}
void run(RangeSession& g,const std::filesystem::path& base){
    std::filesystem::create_directories(base);
    std::ofstream log(base/"defence.csv");
    log<<"tail_start,style,entry,player_flight,seconds,breaks,boost_s,hottest,flat_no_boost_s,shot_count,replayed_ticks\n";
    int actions=0,engines=0,ticks=0;
    // Keep all six original offset joins, then deliberately start
    // with the player behind the AI. A more aggressive rival may never
    // expose its tail during a normal join.
    for(bool tailStart:{false,true})for(int style:{0,1,2})for(int motion:{5,6}){
        Options o;hangar::firstFlight(o);o.course=3;o.setAircraft(0);o.opponent=0;
        o.duration=0;o.volume=0;o.enemyFire=true;o.difficulty=1;o.rivalStyle=style;
        o.encounter=motion==5?4:6;o.rivalStore=o.encounter%3;
        g.reset(o);g.ord.durability(0);
        const auto& r=g.traffic.rivalPilot;auto& t=g.traffic.targets.front();
        if(tailStart){
            t.rot=g.jet.rot;t.vel=g.jet.vel;
            t.pos=g.jet.pos+g.jet.rot.forward()*310.;
        }
        const auto& b=r.body;
        const int source=t.id;const auto height=g.jet.pos.z;
        test::PilotReplay replay(g.jet,t);
        double active=-1.,powered=0.,peak=0.,idle=0.,longest=0.;
        int starts=0;
        for(int i=0;i<120*36;++i){
            Command cmd;cmd.flight=duel_input::human(g,motion,-1,height,i*dt);
            g.step(cmd);
            require(t.id==source&&t.hp>0.&&g.alive(),"interrupted test pass");
            require(!b.cfg.legacyEnergy&&r.plan.hold==0.,"old brake in new duel");
            replay.step(g.terrain,r.input,t);
            if(tailStart&&i==0)require(r.defence.last>=0.&&b.boost,"no immediate powered response to a tail");
            if(i==1)isolated(r,g.jet);
            if(r.defence.last>active){++starts;active=r.defence.last;}
            peak=std::max(peak,b.heat);
            if(r.age<r.defence.until&&b.boost)powered+=dt;
            const auto tail=(g.jet.pos-b.pos).unit();
            const bool tracked=dot(b.rot.forward(),tail)<-.64&&dot(g.jet.rot.forward(),tail)<-.71&&
                               (g.jet.pos-b.pos).length()<570.&&r.window.visible;
            idle=tracked&&!b.boost&&std::hypot(b.pitchRate,b.yawRate)<3.*rad&&std::abs(b.vel.z)<4.?idle+dt:0.;
            longest=std::max(longest,idle);
            require(!r.review.overheated&&!b.switchBlocked,"gun heat or mode spam");
        }
        ticks+=replay.ticks;
        require(longest<2.,"straight coast inside attacker cone");
        if(tailStart)require(starts&&powered>.10,"never broke the initial tail");
        if(starts)++actions;
        if(powered>0.)++engines;
        log<<tailStart<<','<<style<<','<<o.encounter<<','<<motion<<','<<r.age<<','<<starts<<','<<powered<<','<<peak<<','
           <<longest<<','<<r.review.primaryShots+r.review.secondaryShots<<','<<replay.ticks<<std::endl;
    }
    require(bool(log)&&actions>=6&&engines>=6,"insufficient tail-defence coverage");
    std::cout<<"PASS tail defence, "<<ticks<<" input-only flight reproductions, "<<actions
             <<" active, "<<engines<<" with defensive boost, heat and damage probes\n";
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    auto session=std::make_unique<air::RangeSession>();
    std::string error;if(!session->load(argv[1],error))throw std::runtime_error(error);
    run(*session,argv[2]);return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
