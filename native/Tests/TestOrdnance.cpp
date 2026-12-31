// Native deterministic acceptance checks. No UE, windows or third-party dependency.
#include "Ordnance.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace air;
namespace fs=std::filesystem;

int checks=0, scenarios=0;
const char* group="setup";
void scenario(const char* name) {
    std::cout<<"  "<<name<<'\n';
    group=name;
    ++scenarios;
}
void require(bool pass,const char* expr,int line) {
    ++checks;
    if(!pass) throw std::runtime_error(std::string(group)+" line "+std::to_string(line)+" failed: "+expr);
}
#define VERIFY(a) require(bool(a),#a,__LINE__)
bool near(double a,double b,double tol=1.e-7) { return std::abs(a-b)<tol; }
bool different(Vec3 a,Vec3 b,double tol=1.e-7) { return (a-b).length()>tol; }
void pos(CombatInput& in, Vec3 value) {
    in.vel=(value-in.pos)/dt;
    in.pos=value;
}
const double inf=std::numeric_limits<double>::infinity();
struct Run {
    Ordnance o;
    CombatInput in;
    std::vector<Target> targets;
    TerrainQuery world;
    std::vector<CombatEvent> log;
    explicit Run(const Ordnance& source):o(source) { in.pos={0,0,150}; }
    void tick(int count=1) {
        for(int i=0; i<count; ++i) {
            o.step(in,targets,world);
            log.insert(log.end(),o.events.begin(),o.events.end());
            in.threats.clear();
            in.flare=in.repair=false;
        }
    }
    int count(EventKind kind, Weapon weapon=Weapon::None) const {
        return static_cast<int>(std::count_if(log.begin(),log.end(),[=](const CombatEvent& e) {
            return e.kind==kind && (weapon==Weapon::None || e.weapon==weapon);
        }));
    }
    const CombatEvent& event(EventKind kind, Weapon weapon=Weapon::None) const {
        for(auto& e:log) if(e.kind==kind && (weapon==Weapon::None || e.weapon==weapon)) return e;
        throw std::runtime_error(std::string(group)+": missing event "+std::to_string(static_cast<int>(kind)));
    }
    void threat(int type, Vec3 at, double delay=0, int source=0) {
        in.threats.push_back({type,at,source,Unit::Infantry,delay});
        if(type==2 || type==4) {
            const auto marker=std::find_if(targets.begin(),targets.end(),[](const Target& t){
                return t.kind==Unit::Laser;
            });
            const Target t=marker==targets.end() ? Target{99,Unit::Laser,at} : *marker;
            if(marker==targets.end()) targets.push_back(t);
            in.threats.back().designator=t.id;
            in.threats.push_back({10,t.pos,t.id,Unit::Laser});
        }
    }
    AlertStage stage() const {return o.alerts.empty() ? AlertStage::None : o.alerts.front().stage;}
    void shoot(Weapon w) {
        in.weapon=w;
        in.fire=true;
        tick();
        in.fire=false;
    }
    void waitForEnd(int limit=3300) {
        while(!o.shots.empty() && limit-->0) tick();
        VERIFY(o.shots.empty());
    }
};

void dataCheck(const Ordnance& base, const fs::path& report) {
    scenario("24 runtime rows, flight-time integration, data validation");
    VERIFY(base.loaded());
    for(int i=1;i<=static_cast<int>(Weapon::Hauler);++i) {
        const auto& w=base.spec(static_cast<Weapon>(i));
        VERIFY(w.speed>0 && w.top>=w.speed && w.range>0);
        VERIFY(near(Ordnance::travelAt(w,0),0));
        VERIFY(Ordnance::travelAt(w,1)>Ordnance::travelAt(w,.9));
        for(double d:{0.,w.range*.01,w.range*.5,w.range})
            VERIFY(near(Ordnance::travelAt(w,Ordnance::flightTime(w,d)),d));
    }
    VERIFY(near(Ordnance::travelAt(base.spec(Weapon::JetRadar),1.),124.3));
    VERIFY(near(Ordnance::travelAt(base.spec(Weapon::FootWire),1.),40.));
    VERIFY(near(Ordnance::travelAt(base.spec(Weapon::AT4),1.),130.));
    VERIFY(near(Ordnance::travelAt(base.spec(Weapon::LaserAT4),1.),162.5));
    VERIFY(near(base.spec(Weapon::Wire).interval,2));
    VERIFY(near(base.spec(Weapon::FootWire).lock,0));
    VERIFY(near(base.spec(Weapon::JetAir).lock,450));
    VERIFY(near(base.spec(Weapon::AirMissile).lock,350));
    VERIFY(threatWeapon(9,Unit::Jet)==Weapon::JetAir);
    VERIFY(threatWeapon(9,Unit::Heavy)==Weapon::AirMissile);
    VERIFY(trailFor(Weapon::Wire)==Trail::Fire && trailFor(Weapon::FootWire)==Trail::Fire);
    VERIFY(trailFor(Weapon::AARadar)==Trail::Smoke && trailFor(Weapon::JetRadar)==Trail::Smoke);
    VERIFY(trailFor(Weapon::Stinger)==Trail::Point && trailFor(Weapon::AA30)==Trail::Tracer);
    Ordnance working=base;
    VERIFY(!working.load(report/"does-not-exist.dat"));
    VERIFY(working.loaded() && near(working.spec(Weapon::Wire).range,1000.));
    if(!report.empty()) {
        const auto truncated=report/"invalid-fixture.txt";
        std::ofstream(truncated)<<"AIRSHIFT_ORDNANCE_2 24 14\n1 1000 1000 1000\n";
        VERIFY(!working.load(truncated));
        VERIFY(working.loaded() && near(working.spec(Weapon::Wire).range,1000.));
    }
}

void directAndWire(const Ordnance& base) {
    scenario("spawn immunity ends on tick 150 independently of lock protection");
    for(int tick:{149,150}) {
        Run r(base);
        r.tick(tick-1);
        r.threat(1,{5,0,150});
        r.tick();
        VERIFY((r.o.hp==35)==(tick==150));
        VERIFY(r.count(EventKind::Impact)==1 && r.count(EventKind::Damage)==(tick==150?1:0));
        if(tick==150) VERIFY(r.o.losses.size()==1 && r.o.losses.front().locked);
    }
    for(int id:{6,7}) {
        scenario(id==7 ? "infantry wire remains silent before, during and after flight"
                       : "direct AT4, no UI/audio/evade at any lifecycle phase");
        const Weapon w=threatWeapon(id);
        Run hit(base);
        hit.tick(150);
        hit.threat(id,{40,0,150},.4);
        hit.tick(47);
        VERIFY(hit.o.shots.empty() && hit.o.alerts.empty());
        hit.tick();
        VERIFY(hit.o.shots.size()==1 && hit.o.alerts.empty());
        VERIFY(hit.o.shots.front().weapon==w && hit.o.shots.front().enemy);
        VERIFY(hit.count(EventKind::Launch,w)==1);
        for(int i=0; i<180 && hit.o.hp>0; ++i) {
            hit.tick();
            VERIFY(hit.o.alerts.empty());
        }
        VERIFY(hit.o.hp==0 && hit.count(EventKind::Damage,w)==1 && hit.count(EventKind::Death,w)==1);
        VERIFY(hit.o.losses.size()==1 && hit.o.losses.back().weapon==w && hit.o.losses.back().owner==Unit::Infantry);
        VERIFY(hit.o.losses.back().amount==100 && hit.o.losses.back().remaining==0);
        VERIFY(!hit.o.losses.back().locked && hit.event(EventKind::Death).scoreDelta==-200);
        VERIFY(hit.count(EventKind::Evade)==0 && hit.count(EventKind::Acquired)==0);
        Run miss(base);
        miss.in.pos={0,0,400};
        miss.threat(id,{-120,0,400},.1);
        miss.tick(12);
        VERIFY(miss.o.shots.size()==1 && miss.o.alerts.empty());
        for(int i=1; i<3100 && !miss.o.shots.empty(); ++i) {
            pos(miss.in,{0,1.2*i,400});
            if(i==3) miss.in.flare=true;
            miss.tick();
            VERIFY(miss.o.alerts.empty());
            for(auto& shot:miss.o.shots) {
                VERIFY(!shot.diverted && !shot.captured && !shot.signalled);
                if(i>=3) VERIFY(!shot.dismissed);
            }
        }
        VERIFY(miss.o.shots.empty() && miss.o.hp==100);
        VERIFY(miss.count(EventKind::Evade)==0 && miss.count(EventKind::Expire,w)==1);
        VERIFY(near(miss.event(EventKind::Expire,w).distance,1000));
        VERIFY(miss.event(EventKind::Expire,w).scoreDelta==250 && miss.o.dodges==1);
    }
    scenario("mixed stinger + wire, contact order cannot steal or prolong a cue");
    for(bool wireFirst:{false,true}) {
        Run r(base);
        r.threat(7,{200,0,150});
        r.threat(1,{-300,0,150},1.);
        r.tick();
        VERIFY(r.stage()==AlertStage::Pending && r.o.alerts.size()==1);
        VERIFY(r.o.alerts.front().type==1 && r.o.shots.front().weapon==Weapon::FootWire);
        const int id=r.o.alerts.front().id;
        r.tick(76);
        VERIFY(r.o.alerts.size()==1 && r.o.alerts.front().stage==AlertStage::Locked);
        r.tick(43);
        VERIFY(r.stage()==AlertStage::Incoming && r.o.shots.size()==2);
        VERIFY(r.o.alerts.size()==1 && r.o.alerts.front().id==id);
        r.world.trace=[=](Vec3 a, Vec3) { return ((a.x>0)==wireFirst) ? .01 : inf; };
        r.tick();
        VERIFY(r.o.shots.size()==1);
        VERIFY(r.o.shots.front().weapon==(wireFirst ? Weapon::Stinger : Weapon::FootWire));
        if(wireFirst) {
            VERIFY(r.o.alerts.size()==1 && r.o.alerts.front().id==id);
            VERIFY(r.stage()==AlertStage::Incoming);
        } else {
            VERIFY(r.o.alerts.empty());
        }
        r.world.trace=[](Vec3,Vec3){ return .01; };
        r.tick();
        VERIFY(r.o.shots.empty() && r.o.alerts.empty());
        VERIFY(r.count(EventKind::Evade,Weapon::FootWire)==0);
        VERIFY(r.count(EventKind::Evade,Weapon::Stinger)==1 && r.o.dodges==2);
    }
}

void locks(const Ordnance& base) {
    scenario("prelock timing, laser intro, X during every stage, flare immunity");
    for(int type:{1,2,3,4,9,10}) {
        Run r(base);
        r.threat(type,{-200,0,150},-1.);
        r.tick();
        const bool laser=type==2 || type==4 || type==10;
        VERIFY(r.stage()==(laser ? AlertStage::Laser : AlertStage::Pending));
        if(type==10) {
            r.tick(400);
            VERIFY(r.stage()==AlertStage::Laser && r.o.shots.empty());
        } else {
            if(laser) {
                r.tick(78);
                VERIFY(r.stage()==AlertStage::Pending);
            }
            bool seenLocked=false;
            for(int i=0;i<300 && r.o.shots.empty();++i) {
                r.tick();
                seenLocked|=r.stage()==AlertStage::Locked;
            }
            VERIFY(seenLocked && r.stage()==AlertStage::Incoming);
            VERIFY(r.o.shots.size()==1 && r.o.shots.front().signalled);
        }
        r.in.flare=true; r.tick();
        VERIFY(r.o.alerts.empty() && r.count(EventKind::Flare)==1);
        if(type!=10) VERIFY(!r.o.shots.empty() && r.o.shots.front().diverted);
        r.threat(type,{-200,0,150},-1.);
        r.tick(300);
        VERIFY(r.o.alerts.empty() && r.o.flareLeft>0 && r.count(EventKind::Evade)==0);
        Run pending(base);
        pending.threat(type,{-200,0,150},-1.);
        pending.tick(6);
        pending.in.flare=true;
        pending.tick(450);
        VERIFY(pending.count(EventKind::Launch)==0 && pending.o.alerts.empty());
    }
    scenario("X changes guidance once; still collidable during protection");
    Run close(base);
    close.tick(150);
    close.threat(1,{11,0,150});
    close.tick();
    VERIFY(close.stage()==AlertStage::Incoming);
    close.in.flare=true;
    close.tick(12);
    VERIFY(close.o.flareLeft>0 && close.o.hp==35 && close.o.alerts.empty());
    VERIFY(close.count(EventKind::Damage,Weapon::Stinger)==1);
    Run blocked(base);
    blocked.world.floor=[](double x,double){ return std::abs(x+95.)<8. ? 200. : 0.; };
    blocked.world.trace=[](Vec3 a,Vec3 b){ return a.x<-103 && b.x>-103 ? -103.-a.x : inf; };
    blocked.threat(1,{-200,0,150});
    blocked.tick();
    VERIFY(blocked.o.shots.empty() && blocked.o.alerts.empty());
    blocked.world={};
    blocked.in.protectedStart=true;
    blocked.threat(1,{-200,0,150});
    blocked.threat(7,{200,0,150});
    blocked.tick();
    VERIFY(blocked.o.shots.size()==1 && blocked.o.shots[0].weapon==Weapon::FootWire);
    VERIFY(blocked.o.alerts.empty());
    scenario("AGL boundary, transport exception, entered lock continuity");
    for(auto kind:{Unit::Jet,Unit::Scout,Unit::Heavy,Unit::Transport}) {
        Run r(base);
        r.in.craft=kind;
        r.world.floor=[](double,double){return 95.;};
        r.in.pos={0,0,125};
        r.threat(1,{-250,0,125},-1);
        r.tick();
        VERIFY((r.stage()==AlertStage::Pending)==(kind==Unit::Transport));
        r.in.pos.z=125.001;
        r.threat(1,{-250,0,125},-1);
        r.tick();
        VERIFY(r.stage()==AlertStage::Pending);
        r.in.pos.z=120;
        r.tick(156);
        VERIFY(r.stage()==AlertStage::Incoming);
    }
    scenario("linked designator destroyed before release cancels its own card");
    Run designator(base);
    designator.targets.push_back({3,Unit::Laser,{-250,0,120}});
    designator.threat(2,{-200,0,130},-1.);
    designator.in.threats[0].designator=3;
    designator.tick();
    VERIFY(designator.stage()==AlertStage::Laser);
    designator.targets.front().hp=0;
    designator.tick(280);
    VERIFY(designator.o.shots.empty() && designator.o.alerts.empty());
    scenario("locked sources prioritized by nearest launch; an incoming outranks both");
    Run priority(base);
    priority.threat(1,{200,0,150},.42);
    priority.threat(9,{-240,0,150},.24);
    priority.threat(7,{310,0,150},.15);
    priority.tick(25);
    VERIFY(priority.o.alerts.size()==2 && priority.o.shots.front().weapon==Weapon::FootWire);
    VERIFY(priority.o.alerts[0].type==9 && priority.o.alerts[1].type==1);
    priority.tick(5);
    VERIFY(priority.stage()==AlertStage::Incoming && priority.o.alerts.front().type==9);
}

void radar(const Ordnance& base) {
    for(int id:{5,8}) {
        scenario(id==5 ? "AA radar: terminal capture and off-axis pass"
                       : "jet radar: terminal capture and off-axis pass");
        Run r(base);
        const double terminal=id==5?400.:300.;
        r.threat(id,{terminal+160.,0,150});
        r.tick();
        VERIFY(r.o.shots.size()==1 && r.o.alerts.empty());
        for(int i=0; i<300 && r.o.alerts.empty(); ++i) {
            VERIFY(!r.o.shots.empty());
            const auto& s=r.o.shots.front();
            VERIFY(!s.captured && near(s.dir.x,-1.) && near(s.pos.z,150.));
            r.tick();
        }
        VERIFY(r.stage()==AlertStage::Incoming);
        const Shot initial=r.o.shots.front();
        VERIFY(initial.captured && (initial.prev-r.in.pos).length()<=terminal+1.e-6);
        VERIFY((initial.prev-r.in.pos).length()>terminal-2.);
        r.in.flare=true; r.tick(13);
        VERIFY(r.o.alerts.empty() && !r.o.shots.empty());
        const Shot bent=r.o.shots.front();
        VERIFY(bent.diverted && !bent.captured && !bent.signalled);
        const double turn=std::acos(dot(bent.dir,initial.dir));
        VERIFY(turn>.149 && turn<.231);
        r.tick(14);
        VERIFY(!r.o.shots.empty() && !different(bent.dir,r.o.shots.front().dir));
        r.waitForEnd();
        VERIFY(r.o.hp==100 && r.count(EventKind::Evade)==0 && r.count(EventKind::Expire)==1);
        for(int mode=0; mode<4; ++mode) {
            Run miss(base);
            miss.threat(id,{280,0,150});
            miss.tick();
            // At arming, an offset over 75 degrees lies outside both data rows.
            if(mode==0) miss.in.pos={240.,75.,150.};
            if(mode==1) { miss.in.pos.z=30; miss.o.shots[0].pos.z=30; }
            if(mode==2) miss.in.flare=true;
            if(mode==3) miss.in.protectedStart=true;
            bool close=false, passed=false;
            for(int k=0;k<1000 && !miss.o.shots.empty();++k) {
                const auto& s=miss.o.shots[0];
                close|=(s.pos-miss.in.pos).length()<100.;
                passed|=s.passed && s.travel>300;
                VERIFY(!s.captured && near(s.dir.x,-1.));
                miss.tick();
                VERIFY(miss.o.alerts.empty());
            }
            VERIFY(close && miss.o.shots.empty() && miss.count(EventKind::Evade)==0);
            if(mode==0) VERIFY(passed && miss.o.hp==100 && miss.count(EventKind::Expire)==1);
            else VERIFY(miss.o.hp<100);
        }
        Run transport(base);
        transport.in.craft=Unit::Transport;
        transport.in.pos.z=30;
        transport.threat(id,{280,0,30});
        transport.tick();
        for(int k=0;k<300 && transport.o.alerts.empty();++k) transport.tick();
        VERIFY(transport.stage()==AlertStage::Incoming);
    }
    scenario("radar entering a blocked search patch cannot alert");
    Run blocked(base);
    blocked.threat(8,{200,0,150});
    blocked.tick();
    blocked.world.trace=[](Vec3 a,Vec3 b) {return b.x<50 && a.x>50 ? a.x-50. : inf;};
    for(int k=0;k<500 && !blocked.o.shots.empty();++k) {
        blocked.tick();
        VERIFY(blocked.o.alerts.empty());
    }
    VERIFY(blocked.count(EventKind::Impact)==1 && blocked.o.hp==100);
}

void wireOperator(const Ordnance& base){
    scenario("silent foot wire, loss of observer or visibility and final world-space pin");
    for(bool classic:{false,true})for(bool dead:{false,true}){
        Run r(base);
        r.o.configure(!classic,true,false,1,100,200,100,true,true,true,!classic);
        r.in.craft=Unit::Heavy;r.in.pos={335.,0.,210.};
        const Vec3 post{0.,0.,210.};
        r.targets={{164,Unit::Infantry,post,{},1.,30.}};
        r.threat(7,post,0.,164);
        r.tick();
        VERIFY(r.o.shots.size()==1&&r.o.alerts.empty());
        r.tick(12);
        r.in.pos={335.,160.,263.};
        r.tick(16);
        const auto aiming=r.o.shots.at(0);
        const auto pin=aiming.cursor;
        VERIFY(aiming.weapon==Weapon::FootWire&&aiming.profile.gravity==0.&&pin.y>20.);
        if(dead)r.targets.front().hp=0.;
        else r.world.trace=[=](Vec3 a,Vec3 b){
            // The infantry sight is blocked. The projectile itself is clear.
            return (a-post).length()<.001&&(b-a).length()>12.?1.:inf;
        };
        r.in.pos={-220.,330.,370.};
        bool passed=false;
        double close=1.e8;
        Vec3 coast{};
        for(int i=0;i<3200&&!r.o.shots.empty();i++){
            r.in.pos.y+=.025;r.tick();
            VERIFY(r.o.alerts.empty());
            if(r.o.shots.empty())break;
            const auto& shot=r.o.shots.at(0);
            VERIFY(!different(pin,shot.cursor,1.e-9));
            close=std::min(close,(shot.pos-pin).length());
            if(passed)VERIFY(!different(shot.dir,coast,1.e-7));
            if(shot.passed&&!passed){passed=true;coast=shot.dir;}
        }
        VERIFY(passed&&close<.35&&r.o.shots.empty()&&r.count(EventKind::Expire,Weapon::FootWire)==1);
        VERIFY(r.count(EventKind::Damage)==0&&r.count(EventKind::Evade)==0);
    }
}

void wire(const Ordnance& base) {
    scenario("pre-211 playback: 1000 m wire path, switching and reconnection");
    Run r(base);
    r.o.configure(true,true,false,1,100,100,100,true,false,false,false,false,false,true);
    r.in.craft=Unit::Heavy;
    r.shoot(Weapon::Wire);
    VERIFY(r.o.shots.size()==1 && r.o.mag(Weapon::Wire).rounds==1);
    VERIFY(r.o.courses.size()==1 && r.o.courses[0].id==1 && r.o.courses[0].metres==0);
    Vec3 previous=r.o.shots.front().pos, frozen;
    double integral=0;
    for(int k=1;k<=1200;++k) {
        r.in.rot=Quat::euler(k*.006,0,0);
        if(k==251) {
            const auto sight=Quat::euler(250*.006,0,0);
            frozen=sight.forward()*std::sqrt(1.-.0008*.0008)-sight.up()*.0008;
            VERIFY(different(frozen,r.o.shots.front().dir));
            r.in.weapon=Weapon::Vehicle;
        }
        if(k==481) r.in.weapon=Weapon::Wire;
        r.tick();
        VERIFY(r.o.alerts.empty());
        if(k<1200) {
            VERIFY(r.o.shots.size()==1);
            const auto& s=r.o.shots.front();
            integral+=(s.pos-previous).length();
            previous=s.pos;
            VERIFY(near(integral,s.travel,1.e-6));
            VERIFY(near(r.o.courses[0].metres,s.travel) && r.o.courses[0].reason.empty());
            if(k>=251 && k<=480) VERIFY(!different(s.dir,frozen,1.e-12));
            if(k==510) VERIFY(different(s.dir,frozen,.1));
        }
    }
    VERIFY(r.o.shots.empty());
    const auto& done=r.event(EventKind::Expire,Weapon::Wire);
    integral+=(done.pos-previous).length();
    VERIFY(near(integral,1000.,.00001) && near(done.distance,1000.));
    VERIFY(near(done.time-r.event(EventKind::Launch).time,10.));
    VERIFY((done.pos-r.in.pos).length()<950.);
    VERIFY(r.o.courses[0].metres==1000 && r.o.courses[0].reason=="到达射程");
    VERIFY(near(r.o.courses[0].until,r.o.time+2.));
    r.tick(239);
    VERIFY(r.o.courses.size()==1);
    r.tick(2);
    VERIFY(r.o.courses.empty());
    std::cout<<"    elapsed="<<done.time-r.event(EventKind::Launch).time<<" path="<<integral
             <<" displacement="<<(done.pos-r.in.pos).length()<<'\n';
    scenario("physical order: first vehicle, wall, unsupported target and last segment");
    for(int mode=0;mode<4;++mode) {
        Run t(base);
        t.in.craft=Unit::Heavy;
        // Synthetic collinear ray isolates segmentEntry/obstruction from
        // the separate .8 m airframe muzzle-offset check.
        t.in.customAim=true;
        t.in.muzzle=t.in.aimOrigin=t.in.pos;
        t.targets={{1,Unit::Tank,{620,0,150},{},3,100},
                   {2,Unit::Light,{400,0,150},{},2,100}};
        if(mode==0 || mode==1) {
            const double x=mode==0 ? 397.99 : 398.01;
            t.world.trace=[=](Vec3 a,Vec3 b){return a.x<=x && x<=b.x ? x-a.x : inf;};
        } else if(mode==2) {
            t.targets={{1,Unit::Tank,{1001.97,0,150},{},2,100}};
        } else {
            t.shoot(Weapon::Cannon25);
            t.waitForEnd();
            VERIFY(t.count(EventKind::Hit)==1 && t.targets[1].hp==90);
            t.targets.resize(1);
            t.shoot(Weapon::Cannon25); t.waitForEnd();
            VERIFY(t.targets[0].hp==100 && t.count(EventKind::Impact)==1);
            continue;
        }
        t.shoot(Weapon::Wire);
        t.waitForEnd();
        if(mode==0) {
            VERIFY(t.o.hits==0 && t.targets[1].hp==100);
            VERIFY(t.o.courses.size()==1 && t.o.courses[0].reason=="建筑");
            VERIFY(near(t.event(EventKind::Impact).distance,397.99,.0001)); // course-length.js bisection
        } else if(mode==1) {
            VERIFY(t.o.hits==1 && t.targets[1].hp==0 && t.o.kills==1);
            VERIFY(t.o.courses.size()==1 && t.o.courses[0].reason=="命中");
            const auto& hit=t.event(EventKind::Hit);
            VERIFY(hit.target==2 && near(hit.distance,398.) && hit.amount==100 && hit.remaining==0);
        } else {
            VERIFY(t.o.hits==1 && t.targets[0].hp==80 && !t.count(EventKind::Expire));
            VERIFY(near(t.event(EventKind::Hit).distance,999.97));
        }
    }
    scenario("in-flight guidance independent of loadout switch and target respawn");
    Run guided(base);
    guided.targets={{5,Unit::Scout,{350,0,150}}};
    guided.in.weapon=Weapon::JetAir;
    guided.tick(120);
    VERIFY(guided.o.lock==1. && guided.o.lockId==5);
    guided.shoot(Weapon::JetAir);
    VERIFY(guided.o.shots.front().target==5 && guided.o.mag(Weapon::JetAir).rounds==1);
    guided.in.weapon=Weapon::Cannon30;
    guided.tick(2);
    VERIFY(guided.o.shots.front().target==5 && guided.o.lock==0);
    guided.targets[0].hp=0;
    guided.tick();
    guided.targets[0].pos.y=150;
    guided.targets[0].hp=100;
    guided.tick();
    VERIFY(guided.o.shots.front().target==0 && guided.o.shots.front().passed);
    guided.waitForEnd();
    VERIFY(guided.o.hits==0 && guided.count(EventKind::Expire)==1);
    scenario("new air-to-air lock boundary and forward half angle");
    for(int k=0;k<4;++k) {
        Run selector(base);
        selector.in.weapon=Weapon::JetAir;
        selector.in.pos.z=30;
        const double azimuth=(k==1 ? 12.01 : 12.)*rad;
        const double d=k==2 ? 450.01 : 450.;
        selector.targets={{6,k==3 ? Unit::Transport : Unit::Jet,
            {d*std::cos(azimuth),d*std::sin(azimuth),30.}}};
        if(k!=3) selector.targets[0].pos.z=selector.in.pos.z=(k==0 ? 30. : 150.);
        selector.tick(140);
        VERIFY((selector.o.lock==1.)==(k==0||k==3));
    }
    Run seeker(base);
    seeker.targets={{4,Unit::Jet,{380,0,150}}};
    seeker.shoot(Weapon::JetRadar);
    VERIFY(seeker.o.lock==0);
    bool captured=false;
    while(!seeker.o.shots.empty() && seeker.o.time<8.) {
        const auto& s=seeker.o.shots[0];
        if(s.captured) {
            captured=true;
            VERIFY((s.prev-seeker.targets.front().pos).length()<=300.+1.e-5);
        }
        seeker.tick();
        VERIFY(seeker.o.alerts.empty());
    }
    VERIFY(captured && seeker.o.hits==1 && seeker.targets.front().hp==55.);
}

void fire(const Ordnance& base) {
    scenario("weapon-specific burst length, exact cadence, lockout and active cooling");
    for(auto w:{Weapon::Cannon20,Weapon::Cannon25,Weapon::Cannon30,Weapon::AA30}) {
        const bool enemy=w==Weapon::AA30;
        const int expected=w==Weapon::Cannon20 ? 25 : w==Weapon::Cannon25 ? 65 : enemy ? 29 : 32;
        const double cool=enemy ? 4. : 3.;
        Run r(base);
        r.in.weapon=w;
        r.in.fire=!enemy;
        r.in.aaFire=enemy;
        r.in.aaAccuracy=0;
        r.targets={{1,Unit::AA,{-200,0,150}}};
        auto magazine=[&]{return enemy ? r.o.enemyMag(1,w) : &r.o.mag(w);};
        int tick=0;
        do {
            r.tick(); ++tick;
            VERIFY(r.o.alerts.empty());
        } while(tick<1200 && !magazine()->hot);
        VERIFY(magazine()->hot && near(magazine()->heat,1));
        VERIFY(r.count(EventKind::Hot)==1 && r.count(EventKind::Launch,w)==expected);
        const auto& row=r.o.spec(w);
        const double delta=r.event(EventKind::Hot).time-r.event(EventKind::Launch).time;
        const double frames=enemy ? std::ceil((expected-1)*row.interval/dt-1.e-8) :
                                    (expected-1)*std::ceil(row.interval/dt-1.e-8);
        VERIFY(near(delta,frames*dt));
        r.tick(static_cast<int>(cool*120)-1);
        VERIFY(magazine()->hot && r.count(EventKind::Launch,w)==expected);
        r.tick();
        VERIFY(!magazine()->hot && r.count(EventKind::Cooled)==1 && r.count(EventKind::Launch,w)==expected+1);
        VERIFY(r.o.hp==100);
        std::cout<<"    weapon="<<static_cast<int>(w)<<" speed="<<row.speed<<" interval="<<row.interval
                 <<" burst="<<expected<<" cool="<<cool<<" s\n";
    }
    scenario("AA distance falloff, threshold and independent vehicle racks");
    auto aaHits=[&](double distance) {
        int contacts=0;
        for(int seed=1;seed<=80;++seed) {
            Run r(base);
            r.o.reset(100000U*static_cast<unsigned>(seed));
            r.tick(150);
            r.in.aaFire=true;
            r.in.aaAccuracy=80.;
            r.targets={{1,Unit::AA,{distance,0,150}}};
            r.tick();
            r.in.aaFire=false;
            r.waitForEnd();
            contacts+=r.count(EventKind::Damage);
        }
        return contacts;
    };
    const int close=aaHits(150), far=aaHits(900);
    std::cout<<"    AA contacts/80 near="<<close<<" far="<<far<<'\n';
    VERIFY(close>far && close>35 && far<25);
    Run harmless(base);
    harmless.tick(150);
    harmless.targets={{1,Unit::AA,{-160,0,150}}};
    harmless.in.aaFire=true;
    harmless.in.aaAccuracy=0;
    harmless.tick();
    VERIFY(harmless.o.shots.front().practiceOnly);
    // Move directly into the cosmetic round before restoring scoring.
    harmless.in.aaFire=false;
    harmless.in.aaAccuracy=100;
    harmless.in.pos=harmless.o.shots.front().cursor;
    harmless.tick();
    VERIFY(harmless.count(EventKind::Impact)==0 && harmless.o.shots.size()==1);
    harmless.waitForEnd();
    VERIFY(harmless.count(EventKind::Expire)==1 && harmless.o.hp==100);
    for(int k=0;k<4;++k) {
        Run r(base);
        r.in.aaFire=true;
        r.targets={{1,Unit::AA,{k<2 ? 1000.+.001*k : 1.,0,k<2 ? 150. : 60.}}};
        if(k==3) r.targets[0].hp=0;
        r.tick();
        VERIFY((r.count(EventKind::Launch)==1)==(k==0));
    }
    Run pair(base);
    pair.targets={{1,Unit::AA,{-300,0,150}}};
    pair.targets.front().secondary=3;
    pair.in.aaFire=true;
    pair.in.aaAccuracy=0;
    pair.threat(3,{},0.,1);
    pair.threat(5,{},0.,1);
    pair.tick(1);
    VERIFY(pair.count(EventKind::Launch,Weapon::AA30)==1);
    VERIFY(pair.count(EventKind::Launch,Weapon::AARadar)==0);
    VERIFY(pair.count(EventKind::Launch,Weapon::AAPair)==1);
    VERIFY(pair.o.enemyMag(1,Weapon::AAPair)->rounds==1);
    pair.tick(119);
    VERIFY(pair.count(EventKind::Launch,Weapon::AAPair)==1);
    pair.tick();
    VERIFY(pair.count(EventKind::Launch,Weapon::AAPair)==2);
    VERIFY(pair.o.enemyMag(1,Weapon::AAPair)->rounds==0);
    pair.threat(3,{},0.,1);
    pair.in.flare=true;
    pair.tick(2);
    VERIFY(pair.count(EventKind::Launch,Weapon::AAPair)==2);
    VERIFY(pair.count(EventKind::Launch,Weapon::AA30)>2);
    pair.tick(1078);
    VERIFY(pair.o.enemyMag(1,Weapon::AAPair)->rounds==1);
    scenario("runner proximity and AA direct are independent of tracer appearance");
    for(bool aa:{false,true}) {
        Run r(base);
        r.tick(150);
        r.in.aaAccuracy=100;
        r.in.aaFire=aa;
        r.in.roadFire=!aa;
        r.targets={{8,aa ? Unit::AA : Unit::Runner,{-160,0,150}}};
        r.tick();
        r.in.aaFire=r.in.roadFire=false;
        r.in.pos.y=8.;
        r.waitForEnd();
        VERIFY((r.count(EventKind::Burst)==1)==!aa);
        VERIFY((r.count(EventKind::Damage)==1)==!aa);
    }
    scenario("automatic single round replenishment while stowed");
    Run rockets(base);
    rockets.shoot(Weapon::Rocket70);
    rockets.tick(26);
    rockets.shoot(Weapon::Rocket70);
    VERIFY(rockets.o.mag(Weapon::Rocket70).rounds==14);
    rockets.in.weapon=Weapon::Cannon25;
    rockets.tick(188);
    VERIFY(rockets.o.mag(Weapon::Rocket70).rounds==14);
    rockets.tick();
    VERIFY(rockets.o.mag(Weapon::Rocket70).rounds==15);
    rockets.tick(216);
    VERIFY(rockets.o.mag(Weapon::Rocket70).rounds==16 && rockets.o.mag(Weapon::Rocket70).reload==0);
}

void sustain(const Ordnance& base) {
    scenario("supply, repair, per-map skill overrides and crash history");
    for(int map:{0,601,957}) {
        Run r(base);
        r.in.mapRule=map;
        r.o.hp=23;
        r.in.repair=r.in.flare=true;
        r.tick();
        VERIFY(near(r.o.flareLeft,(map==601 ? 10 : 7)-dt) && near(r.o.flareCool,(map==601 ? 40 : 25)-dt));
        VERIFY(near(r.o.repairLeft,(map==957 ? 12 : 5)-dt) && near(r.o.repairCool,20-dt));
        VERIFY(near(r.o.hp,23+35.*dt/(map==957 ? 12 : 5)));
        r.tick(static_cast<int>(std::lround(r.o.repairLeft/dt)));
        VERIFY(near(r.o.hp,58) && r.o.repairLeft==0);
        r.shoot(Weapon::Rocket70);
        r.in.resupply=true;
        r.tick(59);
        VERIFY(r.o.mag(Weapon::Rocket70).rounds==15);
        r.tick();
        VERIFY(r.o.mag(Weapon::Rocket70).rounds==16 && r.count(EventKind::Resupply)==1);
        r.tick(120);
        VERIFY(near(r.o.hp,70.) && near(r.o.supplyCool,29.));
        r.in.station=2;
        r.tick(120);
        VERIFY(near(r.o.hp,70.) && r.count(EventKind::Resupply)==1);
        r.in.crash=true;
        r.tick();
        VERIFY(r.count(EventKind::Death)==1 && r.o.losses.size()==1 && near(r.o.losses.front().amount,70));
        r.o.reset();
        VERIFY(r.o.hp==100 && r.o.losses.empty() && r.o.alerts.empty() && r.o.supplyCool==0);
    }
    scenario("airframe silhouette excludes empty space and includes swept motion");
    Run gap(base);
    gap.tick(150);
    gap.threat(7,{-25,0,150});
    gap.tick();
    gap.o.shots[0].pos={-4.7,3.5,150};
    gap.o.shots[0].dir={0,1,0};
    gap.o.shots[0].cursor={-4.7,10,150};
    gap.tick();
    VERIFY(gap.o.hp==100);
    Run swept(base);
    swept.tick(150);
    swept.threat(7,{-25,0,150});
    swept.tick();
    swept.o.shots.front().pos={0,9,150};
    swept.in.pos.y=18;
    swept.tick();
    VERIFY(swept.o.hp==0 && swept.count(EventKind::Death,Weapon::FootWire)==1);
}

void options(const Ordnance& base) {
    scenario("live card mask cancels pending only, including standalone laser and second AA release");
    Run mixed(base);
    mixed.threat(1,{-210,0,150},.57);
    mixed.threat(7,{-240,0,150},0);
    mixed.threat(10,{-205,0,150},-1);
    mixed.tick();
    VERIFY(mixed.o.alerts.size()==2 && mixed.o.shots.size()==1);
    const int saved=mixed.o.shots[0].id;
    mixed.in.allowedTypes=0;
    mixed.threat(6,{-160,0,150},0);
    mixed.tick(100);
    VERIFY(mixed.o.alerts.empty());
    VERIFY(mixed.o.shots.size()==1 && mixed.o.shots[0].id==saved);
    VERIFY(mixed.count(EventKind::Launch)==1 && mixed.count(EventKind::Evade)==0);
    mixed.in.allowedTypes=1;
    mixed.tick(30);
    VERIFY(mixed.o.alerts.empty() && mixed.count(EventKind::Launch)==1);
    mixed.threat(1,{-210,0,150},0);
    mixed.tick();
    VERIFY(mixed.o.alerts.size()==1 && mixed.o.alerts[0].weapon==Weapon::Stinger);
    mixed.in.allowedTypes=0;
    mixed.tick();
    VERIFY(mixed.o.alerts.size()==1 && mixed.count(EventKind::Launch)==2);
    Run pair(base);
    pair.threat(3,{-320,0,150},0);
    pair.tick();
    pair.in.allowedTypes&=~4;
    pair.tick(160);
    VERIFY(pair.count(EventKind::Launch,Weapon::AAPair)==1);

    scenario("duelBeats, fixed endpoints, visible scout fire and all three difficulty pauses");
    for(double pause:{4.8,3.8,3.}) {
        Run round(base);
        round.in.duelFire=true;
        round.in.duelInterval=pause;
        round.in.duelTarget=2;
        round.targets={{1,Unit::Jet,{-230,0,150}},{2,Unit::Scout,{-175,0,150}}};
        round.tick(599);
        VERIFY(round.o.shots.empty());
        round.tick();
        VERIFY(round.o.shots.size()==1 && round.o.shots[0].duel);
        VERIFY(round.o.shots[0].source==2 && round.o.shots[0].weapon==Weapon::Cannon20);
        VERIFY(near(round.o.shots[0].cursor.y,-11.));
        round.tick(15);
        VERIFY(round.count(EventKind::Launch)==1);
        round.tick();
        VERIFY(round.count(EventKind::Launch)==2 && near(round.o.shots.back().cursor.y,0.));
        round.tick(16);
        VERIFY(round.count(EventKind::Launch)==3 && near(round.o.shots.back().cursor.y,11.));
        round.tick(9);
        VERIFY(round.o.hp==100 && round.o.alerts.empty());
        round.tick();
        VERIFY(round.o.hp==96 && round.count(EventKind::Damage)==1);
        VERIFY(round.o.losses[0].owner==Unit::Scout && round.o.losses[0].source==2);
        round.tick(static_cast<int>(std::lround(pause/dt))-11);
        VERIFY(round.count(EventKind::Launch)==3 && round.count(EventKind::Expire)==2);
        round.tick();
        VERIFY(round.count(EventKind::Launch)==4 && round.o.alerts.empty());
    }
    Run moving(base);
    moving.in.duelFire=true;
    moving.targets={{5,Unit::Heavy,{-480,0,150}}};
    moving.tick(620);
    VERIFY(moving.count(EventKind::Launch)==0);
    moving.targets[0].pos.x=-300;
    moving.targets[0].rot=Quat::euler(pi,0,0);
    moving.tick(5);
    VERIFY(moving.count(EventKind::Launch)==0);
    moving.targets[0].rot={};
    moving.world.trace=[](Vec3,Vec3){return 4.;};
    moving.tick(5);
    VERIFY(moving.count(EventKind::Launch)==0);
    moving.world={};
    moving.tick(17);
    VERIFY(moving.count(EventKind::Launch,Weapon::Cannon30)==2);
    moving.in.duelFire=false;
    moving.in.pos.y=14;
    moving.tick(100);
    VERIFY(moving.o.shots.empty() && moving.count(EventKind::Expire)==2 && moving.o.hp==100);
}

void restored(const Ordnance& base) {
    scenario("rear-view inhibition, slot guard, held lock, line-of-sight limits");
    Run r(base);
    r.targets={{5,Unit::Scout,{180,0,150}}};
    r.in.weapon=Weapon::JetAir;
    r.tick(120);
    VERIFY(r.o.lockId==5 && r.o.lock==1.);
    r.in.rear=true;r.in.fire=true;
    r.tick(60);
    VERIFY(!r.o.lockId && !r.o.lock && !r.o.fired);
    r.in.rear=false;
    r.tick(116);
    VERIFY(r.o.fired==1 && r.o.lockId==5 && r.o.lock==1.);
    r.in.weapon=Weapon::Cannon30;
    r.tick(10);
    VERIFY(r.o.fired==1 && !r.o.lockId);
    r.tick();
    VERIFY(r.o.fired==2 && r.o.shots.back().weapon==Weapon::Cannon30);

    scenario("ballistic scalar distance, moving target projection and player-first turn");
    Run gun(base);
    gun.in.customAim=true;
    gun.in.muzzle=gun.in.aimOrigin=gun.in.pos;
    gun.targets={{3,Unit::AA,{9,0,150},{0,2000,0},5.25,.1}};
    gun.shoot(Weapon::Cannon30);
    VERIFY(gun.o.shots.size()==1 && gun.o.shots.front().age==0);
    gun.in.aaFire=true;
    gun.tick();
    VERIFY(gun.o.kills==1 && gun.count(EventKind::Launch,Weapon::AA30)==0);
    VERIFY(gun.event(EventKind::Kill).scoreDelta==clearScore());
    VERIFY(near(gun.event(EventKind::Hit).distance,750.*dt)); // not the first sphere entry

    Run tangent(base);
    tangent.in.customAim=true;
    tangent.in.muzzle=tangent.in.aimOrigin=tangent.in.pos;
    tangent.targets={{2,Unit::Light,{30,2,150},{},2,100}};
    tangent.shoot(Weapon::Wire);
    tangent.tick(100);
    VERIFY(tangent.o.hits==0 && tangent.o.shots.size()==1);
    tangent.world.floor=[](double x,double){return x>100. ? 200. : 0.;};
    tangent.waitForEnd();
    VERIFY(tangent.o.courses[0].reason=="地形" && near(tangent.o.courses[0].metres,100.,.0001));

    scenario("both seekers can capture near range end, neither gains extra travel");
    Run active(base);
    active.threat(8,{-200,0,150});
    active.tick();
    auto& seeker=active.o.shots.front();
    seeker.travel=960;
    seeker.pos={-75,0,150};
    seeker.age=.4;
    active.tick();
    VERIFY(active.o.shots.front().captured && active.stage()==AlertStage::Incoming);
    Run own(base);
    own.targets={{1,Unit::Jet,{75,0,150}}};
    own.shoot(Weapon::JetRadar);
    own.o.shots[0].travel=960;
    own.o.shots[0].age=.4;
    own.tick();
    VERIFY(own.o.shots.front().target==1 && own.o.shots.front().captured);
    own.waitForEnd();
    VERIFY(own.o.hits==0&&near(own.event(EventKind::Expire).distance,1000.));

    scenario("legacy time scales, table selection, retiming and frozen launch profile");
    Run edit(base);
    edit.shoot(Weapon::Rocket70);
    edit.tick(30);
    const auto reload=edit.o.mag(Weapon::Rocket70).reload;
    edit.o.configure(false,true,false,1,50,0,150,false);
    VERIFY(!edit.o.enhanced() && !edit.o.clientTables());
    VERIFY(near(edit.o.mag(Weapon::Rocket70).reload,reload*1.5/1.8));
    VERIFY(near(edit.o.spec(Weapon::Rocket70).speed,480.) && edit.o.spec(Weapon::Rocket70).range==350.);
    VERIFY(edit.o.spec(Weapon::Rocket70).gravity==0.);
    VERIFY(near(edit.o.waveSpec(Weapon::JetRadar).speed,405./3.55));
    VERIFY(edit.o.waveSpec(Weapon::JetRadar).range==1000.);
    edit.in.flare=true;edit.tick();
    VERIFY(edit.o.flareLeft==0. && edit.count(EventKind::Flare)==0);
    VERIFY(edit.o.shots.front().profile.client && near((edit.o.shots.front().pos-edit.o.shots.front().origin).x,edit.o.shots.front().launch.x*500.*dt*31.)&&edit.o.shots.front().travel>0.);
    for(int level=0;level<=2;++level) {
        edit.o.configure(true,true,true,level);
        VERIFY(edit.o.spec(Weapon::Cannon30).damage[0]==22.);
        VERIFY(edit.o.waveSpec(Weapon::JetAir).damage[0]==(level==0?18.:level==1?25.:34.));
    }
    Run old(base);
    old.o.configure(false,false,false,1);
    old.o.hp=60;old.in.mapRule=601;old.in.repair=old.in.flare=true;
    old.tick();
    VERIFY(near(old.o.flareLeft,5.-dt) && near(old.o.flareCool,30.-dt));
    VERIFY(near(old.o.repairLeft,2.-dt) && near(old.o.repairCool,20.-dt));

    scenario("30 undamaged seconds, restart on hit, hard stop on death");
    Run regen(base);
    regen.in.contactLoss=40.;regen.tick();regen.in.contactLoss=0.;
    VERIFY(near(regen.o.hp,60.)&&!regen.o.regenerating);
    regen.tick(3600);VERIFY(near(regen.o.hp,60.)&&!regen.o.regenerating);
    regen.tick(120);VERIFY(near(regen.o.hp,61.)&&regen.o.regenerating);
    regen.in.contactLoss=3.;regen.tick();regen.in.contactLoss=0.;
    VERIFY(near(regen.o.hp,58.)&&!regen.o.regenerating);
    regen.tick(3599);VERIFY(near(regen.o.hp,58.));
    regen.tick(121);VERIFY(near(regen.o.hp,59.));
    regen.tick(120*45);VERIFY(regen.o.hp==100.&&!regen.o.regenerating);
    regen.in.crash=true;regen.tick();regen.in.crash=false;
    regen.tick(120*38);VERIFY(regen.o.hp==0.&&!regen.o.regenerating);

    scenario("interrupted G keeps its elapsed progress and cooldown");
    Run interrupted(base);
    interrupted.o.configure(false,false,false,1);interrupted.o.reset(125);
    interrupted.o.hp=42.;interrupted.in.repair=true;interrupted.tick(59);
    const double partial=interrupted.o.hp;
    interrupted.in.contactLoss=9.;interrupted.tick();interrupted.in.contactLoss=0.;
    VERIFY(interrupted.o.repairLeft==0.&&near(interrupted.o.interruptedAt,interrupted.o.time));
    VERIFY(interrupted.o.repairCool>19.&&interrupted.o.hp>partial-9.01&&interrupted.o.hp<partial-8.8);
    const double after=interrupted.o.hp;
    interrupted.in.repair=true;interrupted.tick(360);VERIFY(near(interrupted.o.hp,after));
    VERIFY(interrupted.count(EventKind::Repair)==1);
    interrupted.o.reset(145);VERIFY(interrupted.o.interruptedAt<0.&&!interrupted.o.regenerating);
    interrupted.o.syncHull(39.);interrupted.in.repair=true;interrupted.tick(43);
    interrupted.o.syncHull(interrupted.o.hp-6.);
    VERIFY(!interrupted.o.repairLeft&&interrupted.o.repairCool>0.);
    interrupted.o.durability(0);interrupted.tick(3750);
    VERIFY(interrupted.o.unlimited&&!interrupted.o.regenerating&&interrupted.o.hp==100.);

    scenario("old tape and no passive stacking on the last tick of G");
    Run passive(base);passive.o.configure(false,false,false,1);
    passive.o.hp=21.;passive.tick(3720);VERIFY(near(passive.o.hp,22.));
    passive.in.repair=true;passive.tick(240);
    VERIFY(near(passive.o.hp,57.)&&!passive.o.regenerating);
    passive.tick(120);VERIFY(near(passive.o.hp,58.));
    passive.o.oldRecovery=true;passive.o.reset(77);passive.o.hp=50.;passive.tick(4110);
    VERIFY(near(passive.o.hp,50.));
    passive.in.repair=true;passive.tick(30);passive.in.contactLoss=5.;passive.tick();
    VERIFY(passive.o.repairLeft>0.);

    scenario("per-item feel, reload fraction, isolated air cards and frozen incoming strength");
    Run tuned(base);
    tuned.shoot(Weapon::Rocket70);
    tuned.tick(60);
    const auto& rack=tuned.o.mag(Weapon::Rocket70);
    const double remaining=rack.reload;
    const auto& shot=tuned.o.shots.front();
    WeaponFeelSet feel{};
    feel[5]={125,150,180,300,100,0,0};
    feel[19]={75,100,150,200,100,3,740};
    feel[4]={100,100,100,100,25,0,0};
    tuned.o.configureFeel(feel);
    VERIFY(near(remaining/3.,rack.reload) && near(shot.profile.speed,500.));
    const auto& item=tuned.o.spec(Weapon::Rocket70);
    VERIFY(near(item.speed,625.) && near(item.gravity,3.) && near(item.interval,.125));
    VERIFY(near(item.reload,.6) && near(tuned.o.spec(Weapon::Cannon30).overheat,12.));
    const auto& air=tuned.o.spec(Weapon::JetAir);
    VERIFY(near(air.lock,740.) && near(air.lockAngle,3.) && near(air.reload,6.));
    VERIFY(near(air.speed,75.) && near(air.top,187.5) && near(air.acc,150.));
    VERIFY(near(tuned.o.spec(Weapon::AirMissile).lock,350.));
    VERIFY(near(tuned.o.waveSpec(Weapon::JetAir).speed,100.));
    tuned.o.configure(true,true,false,1,50);
    VERIFY(near(air.lock,500.) && near(rack.reload,remaining/3.));
    feel[19]={10,300,220,301,24,31,801};
    feel[5]={};
    tuned.o.configureFeel(feel);
    VERIFY(near(air.lock,450.) && near(air.lockAngle,12.) && near(air.speed,100.));
    VERIFY(near(rack.reload,remaining) && near(item.reload,1.8));
    Run cue(base);
    std::array<int,10> speeds{};
    speeds[1]=175;
    cue.o.configureThreats(0,150,120,70,speeds);
    cue.threat(1,{-210,0,150},.25);
    cue.tick();
    VERIFY(cue.o.rules().waveSpeeds[1]==175 && cue.o.rules().groundPace==0);
    cue.o.configureThreats(180,50,150,140,{});
    cue.tick(30);
    VERIFY(cue.o.shots.size()==1 && near(cue.o.shots.front().strength,.7));
    VERIFY(cue.o.rules().waveSpeeds[1]==base.rules().waveSpeeds[1]);
    VERIFY(cue.o.rules().waveScale==150 && cue.o.rules().wavePace==50);
}

void trajectories(const Ordnance& base,const fs::path& report) {
    scenario("30/60/120 render grouping, 120 Hz trajectory log and isolated cue state");
    std::ofstream trace;
    if(!report.empty()) {
        trace.open(report/"native-track.csv");
        trace<<"type,tick,x,y,z,travel,alert\n"<<std::setprecision(16);
    }
    constexpr int lengths[]={0,180,180,120,480,240,180,480,228,180};
    for(int id=1;id<=9;++id) {
        const int ticks=lengths[id];
        std::vector<Shot> reference;
        for(int hz:{120,60,30}) {
            Run r(base);
            r.in.pos={0,0,135};
            r.threat(id,{-320,-47,90});
            for(int k=0;k<ticks;k+=120/hz) {
                for(int j=0;j<120/hz;++j) {
                    const int tick=k+j;
                    const double t=tick*dt;
                    pos(r.in,{8*t,4*t+5*std::sin(t*1.4),135.+6*std::sin(t*.5)});
                    r.tick();
                    VERIFY(r.o.shots.size()==1);
                    const Shot& s=r.o.shots[0];
                    if(hz==120) {
                        reference.push_back(s);
                        if(trace.is_open())
                            trace<<id<<","<<tick+1<<","<<s.pos.x<<","<<s.pos.y<<","<<s.pos.z<<","
                                 <<s.travel<<","<<!r.o.alerts.empty()<<"\n";
                    } else {
                        const auto& ref=reference[static_cast<std::size_t>(tick)];
                        VERIFY(!different(s.pos,ref.pos,1.e-12) && near(s.travel,ref.travel,1.e-12));
                    }
                }
            }
        }
    }
    if(!report.empty()) VERIFY(trace.good());
}
} // namespace

int main(int argc,char** argv) {
    try {
        const fs::path file=argc>1 ? argv[1] : "AirshiftUE/Content/Flight/ordnance.dat";
        const fs::path report=argc>2 ? argv[2] : "";
        if(!report.empty()) fs::create_directories(report);
        Ordnance base;
        VERIFY(base.load(file));
        std::cout<<"Airshift C++20 native ordnance regression | dt=1/120 s\n";
        dataCheck(base,report);
        directAndWire(base);
        locks(base);
        radar(base);
        wire(base);
        wireOperator(base);
        fire(base);
        sustain(base);
        options(base);
        restored(base);
        trajectories(base,report);
        std::cout<<"PASS "<<scenarios<<" scenario groups / "<<checks<<" checks\n";
        return 0;
    } catch(const std::exception& err) {
        std::cerr<<"FAIL "<<err.what()<<'\n';
        return 1;
    }
}
