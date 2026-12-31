// Verify emergency crossing inputs, long-pursuit trigger discipline, and
// real flight outcomes. Never move a craft or modify a live magazine.
#include "DuelInputs.h"
#include "Hangar.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
using namespace air;
void expect(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void triggerChecks(const Dogfight& source){
    // Use the live camera and the stock gun on a disposable copy. The
    // aperture is greater than the ordinary 8.6 degree burst threshold.
    auto p=std::make_unique<Dogfight>(source);
    auto& a=*p;
    a.age=28.;a.plan={};a.plan.quiet=13.;a.snapshotUntil=0.;a.selected=a.primary;
    a.window.visible=true;
    const auto& row=a.rack.at(0).spec(a.primary);
    const auto eye=a.body.camera();
    const auto forward=a.body.rot.forward();
    const auto rotated=[&](double degrees){
        return Quat::axis(eye.aimUp,degrees*rad).rotate(eye.aimDir);
    };
    const auto pick=[&](){return a.takeShot(false,rotated(12.),forward*110.,row);};
    expect(a.window.enabled&&row.heat>0.&&a.body.mode==JetMode::Cruise,"wrong fixture");
    a.plan.quiet=5.;expect(!pick(),"opened too early");a.plan.quiet=13.;
    a.window.visible=false;expect(!pick(),"unseen shot");a.window.visible=true;
    a.window.enabled=false;expect(!pick(),"changed archived behaviour");a.window.enabled=true;
    a.enabled=false;expect(!pick(),"fire disabled");a.enabled=true;
    a.plan.cooling=true;expect(!pick(),"fired while conserving heat");a.plan.cooling=false;
    a.plan.lastThreat=a.age;expect(!pick(),"ignored inbound");a.plan.lastThreat=-5.;
    expect(!a.takeShot(true,rotated(12.),forward*110.,row),"terrain warning");
    expect(!a.takeShot(false,rotated(12.),-forward*110.,row),"rear shot");
    expect(!a.takeShot(false,rotated(12.),forward*310.,row),"unbounded lateral error");
    expect(!a.takeShot(false,rotated(20.),forward*85.,row),"unbounded angular error");
    expect(!a.takeShot(false,rotated(12.),forward*row.range,row),"beyond range");
    expect(pick(),"missed crossing");a.plan.quiet=.06;a.age+=.06;
    expect(pick(),"no short burst");a.age+=.08;
    expect(!pick(),"snapshot persisted");
    expect(a.rack.front().mag(a.primary).heat==source.rack.front().mag(source.primary).heat,
           "selection modified heat");
    expect((a.body.camera().aimDir-eye.aimDir).length()<1.e-12,"pilot rotated muzzle");
}
struct Run {int style,turn,entry;};
void trials(RangeSession& g,const std::filesystem::path& output){
    std::filesystem::create_directories(output);
    std::ofstream f(output/"long-turns.csv");
    f<<"style,turn,entry,shots,longest_gap_s,closest_m,peak_heat,avoidances\n";
    for(Run r: {Run{1,6,0},Run{1,7,1},Run{1,5,5},Run{1,6,6},Run{2,6,2},Run{2,7,7}}){
        Options o;hangar::firstFlight(o);o.course=3;o.duration=0;o.volume=0;
        o.setAircraft(0);o.opponent=0;o.enemyFire=true;o.rivalStyle=r.style;
        o.encounter=r.entry;o.rivalStore=r.entry%3;o.difficulty=2;
        g.reset(o);g.ord.durability(0);
        const auto& rival=g.traffic.rivalPilot;
        const int id=g.traffic.targets.at(0).id;
        const double z=g.jet.pos.z;
        double last=5.,gap=0.,distance=1.e6;
        int shots=0,avoids=0;
        for(int frame=0;frame<120*145;++frame){
            const double t=frame*dt;
            const double expiry=rival.plan.avoidUntil;
            Command cmd;
            cmd.flight=duel_input::human(g,r.turn,r.entry%2?1:-1,z,t);
            g.step(cmd);
            const auto& hull=g.traffic.targets.at(0);
            if(frame==0)triggerChecks(rival);
            expect(g.alive()&&!g.finished()&&hull.id==id&&hull.hp>0.,"lost a pilot");
            expect(!rival.review.overheated&&!rival.body.switchBlocked,"gun hot or invalid transition");
            if(expiry<rival.plan.avoidUntil)++avoids;
            const auto d=g.jet.pos-hull.pos;
            distance=std::min(distance,d.length());
            for(const auto& e:g.ord.events)if(e.kind==EventKind::Launch&&e.enemy){
                expect(e.source==id&&dot(d,hull.rot.forward())>0.,"invalid launch");
                ++shots;last=t;
            }
            gap=std::max(gap,t-last);
        }
        f<<r.style<<','<<r.turn<<','<<r.entry<<','<<shots<<','<<gap<<','<<distance<<','<<rival.review.heat<<','<<avoids<<std::endl;
        expect(avoids>0&&shots>0&&gap<60.,"stalled in moving pursuit");
    }
    expect(bool(f),"could not store measurements");
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    auto s=std::make_unique<RangeSession>();std::string error;
    if(!s->load(argv[1],error))throw std::runtime_error(error);
    trials(*s,argv[2]);
    std::cout<<"PASS 6 x 145 s crossing pursuits, range, visibility, forward arc, time, heat and mode restrictions\n";
    return 0;
}catch(const std::exception& error){std::cerr<<"FAIL "<<error.what()<<'\n';return 1;}
