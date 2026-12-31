// Airshift | distance regression for the game's production 120 Hz simulation.
// Aggregate actual position segments independently of Shot::travel. Emit a
// trace summary which range_fields.py checks against the original JSON export.
#include "RangeSession.h"
#include "Settings.h"
#include "WeaponRanges.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
using namespace air;
namespace fs=std::filesystem;
using W=Weapon;
using U=Unit;
using E=EventKind;
std::string scope;
int checks=0,flights=0,segments=0;
void check(bool pass,const std::string& message){
    ++checks;
    if(!pass)throw std::runtime_error(scope+" / "+message);
}
bool near(double a,double b){return std::abs(a-b)<1.e-5;}
struct Case{W w; const char* name; U owner; int type=0;};
constexpr Case player[]={
    {W::MG762,"MG762",U::Scout},{W::Cannon20,"Cannon20",U::Scout},
    {W::Cannon25,"Cannon25",U::Jet},{W::Cannon30,"Cannon30",U::Jet},
    {W::Rocket70,"Rocket70",U::Jet},{W::Wire,"Wire",U::Heavy},
    {W::AirMissile,"AirMissile",U::Heavy},{W::JetRadar,"JetRadar",U::Jet},
    {W::Infantry,"Infantry",U::Scout},{W::Ground,"Ground",U::Scout},
    {W::Vehicle,"Vehicle",U::Heavy},{W::JetAir,"JetAir",U::Jet}};
constexpr Case incoming[]={
    {W::Stinger,"Stinger",U::Infantry,1},{W::LaserAT4,"LaserAT4",U::Infantry,2},
    {W::AAPair,"AAPair",U::AA,3},{W::Javelin,"Javelin",U::Infantry,4},
    {W::AARadar,"AARadar",U::AA,5},{W::AT4,"AT4",U::Infantry,6},
    {W::FootWire,"FootWire",U::Infantry,7},{W::JetRadar,"JetRadar",U::Jet,8},
    {W::AirMissile,"AirMissile",U::Heavy,9},{W::JetAir,"JetAir",U::Jet,9}};
constexpr Case ground[]={
    {W::AA30,"AA30",U::AA},{W::Runner20,"Runner20",U::Runner},{W::Tank,"Tank",U::Tank},
    {W::LightTank,"LightTank",U::LightTank},{W::Hauler,"Hauler",U::Hauler}};
constexpr Case duel[]={
    {W::Cannon20,"Cannon20",U::Scout},{W::Cannon25,"Cannon25",U::Jet},{W::Cannon30,"Cannon30",U::Heavy}};
constexpr Vec3 start{0.,0.,2200.};
struct Rig{
    Ordnance o;
    CombatInput in;
    std::vector<Target> targets;
    TerrainQuery terrain;
    explicit Rig(const Ordnance& base):o(base){
        o.configure(true,true,false,1,100,100,100,true,true,true,true);
        o.reset(72);
        in.pos=start;in.craft=U::Scout;in.weapon=W::None;in.mapRule=-1;
        in.customAim=true;in.muzzle=in.aimOrigin=start;
    }
    void step(){
        o.step(in,targets,terrain);
        in.threats.clear();in.flare=false;
    }
    void request(const Case& c,double gap,double delay=0.,bool mark=true){
        targets={{1,c.owner,start-Vec3{gap,0.,0.}}};
        const bool needsLaser=c.w==W::LaserAT4||c.w==W::Javelin;
        const int laser=needsLaser&&mark?2:0;
        if(laser)targets.push_back({2,U::Laser,start-Vec3{110,50,0}});
        in.threats.push_back({c.type,{},1,c.owner,delay,laser});
    }
    void track(W w,double distance){
        in.weapon=w;in.craft=w==W::Ground?U::Scout:w==W::AirMissile?U::Heavy:U::Jet;
        targets={{5,w==W::Ground?U::AA:U::Jet,start+Vec3{distance,0.,0.}}};
    }
};
void logs(const Ordnance& base,const Case& c,const std::string& side,std::ostream& out){
    scope=side+" "+c.name;Rig r(base);
    auto& i=r.in;auto& o=r.o;
    const bool drill=side=="gunner"||std::string(c.name)=="HeavyGround"||std::string(c.name)=="JetGround";
    if(side=="player"||side=="gunner"){
        if(drill){o.mount(c.owner);o.reset(72);}
        i.weapon=c.w;i.fire=true;
        if(o.spec(c.w).lock)r.track(c.w,180.);
        i.craft=c.owner;
    }else if(side=="incoming")r.request(c,240.);
    else{
        r.targets={{1,c.owner,start-Vec3{250,0,0}}};
        if(side=="ground"){i.roadFire=true;i.aaFire=true;i.aaAccuracy=0.;}
        else {i.duelFire=true;o.time=6.;}
    }
    int id=0;
    double sum=0.;
    Vec3 last{},origin{};
    WeaponSpec live{};
    for(int frame=0;frame<5000;++frame){
        if(id&&c.w==W::Wire){
            i.aimDir=Vec3{1.,std::sin(frame*.008),.06*std::sin(frame*.016)}.unit();
            i.rot=Quat::euler(std::atan2(i.aimDir.y,i.aimDir.x),0,0);
        }
        r.step();
        for(const auto& e:o.events){
            if(e.kind==E::Launch){
                check(id==0&&e.weapon==c.w,"unintended launch");
                id=e.id;origin=last=e.pos;
                i.fire=i.aaFire=i.roadFire=i.duelFire=false;
                i.allowedTypes=0;
                // Remove all targets and shooters. Keep the simulation alive.
                r.targets.clear();
                if(side!="player"&&side!="gunner")i.pos=start+Vec3{12000,3100,500};
            }
            if(!id||e.id!=id)continue;
            check(e.kind!=E::Hit&&e.kind!=E::Impact&&e.kind!=E::Burst,"unexpected contact");
            if(e.kind!=E::Expire)continue;
            const auto table=mountedSource(c.w,int(c.owner));
            sum+=(e.pos-last).length();
            check(near(sum,live.range)&&near(sum,e.distance),"measured "+std::to_string(sum)+" expected "+std::to_string(live.range));
            check(near(sum,table.distance)&&near(live.detect,table.detect),"runtime source mismatch");
            check((e.pos-origin).length()<=sum+1.e-5,"displacement exceeds travel");
            if(c.w==W::Wire)check((e.pos-origin).length()<sum-10.,"failed to bend the wire trajectory");
            check(o.shots.empty(),"projectile remained after expiration");
            ++flights;
            out<<c.name<<','<<side<<','<<live.detect<<','<<table.lock<<','<<live.lock<<','<<live.laserBonus
               <<','<<live.terminal<<','<<live.range<<','<<sum<<','<<(e.pos-origin).length()<<','<<frame<<'\n';
            return;
        }
        if(!id)continue;
        check(o.shots.size()==1&&o.shots[0].id==id,"shot disappeared without expiry");
        const auto& shot=o.shots[0];
        live=shot.profile;sum+=(shot.pos-last).length();last=shot.pos;++segments;
        check(live.sourceDistances&&near(sum,shot.travel)&&sum<live.range+1.e-6,"segment drift");
        check(shot.pos.valid()&&shot.dir.valid(),"non-finite coordinates");
    }
    check(false,"no launch or expiry");
}
void profiles(const Ordnance& base){
    scope="configuration matrix";
    for(bool client:{false,true})for(bool practice:{false,true})for(bool classics:{false,true})
    for(bool fitted:{false,true})for(bool table:{false,true}){
        Ordnance o=base;
        o.configure(client,client,classics,1,100,100,100,true,practice,fitted,table);
        for(const auto& src:reach::fields){
            if(src.key==W::None)continue;
            for(auto row:{o.spec(src.key),o.waveSpec(src.key)}){
                check(row.sourceDistances&&row.range==src.distance,"stale range");
                check(row.detect==src.detect&&row.lock==src.prelock(),"pre-lock differs");
                check(row.terminal==src.terminal(),"terminal differs");
            }
        }
    }
    check(base.spec(W::Ground).detect==500.&&base.spec(W::Wire).lock==0.,"bare load not rebuilt");
    check(base.waveSpec(W::Stinger).detect==800.&&base.waveSpec(W::Stinger).range==1000.,"bare Stinger");
}
void acquire(const Ordnance& base){
    for(auto w:{W::JetAir,W::AirMissile,W::Ground,W::JetRadar}){
        scope="player boundary "+std::to_string(int(w));
        const double detect=w==W::JetRadar?700.:w==W::Ground?500.:800.;
        const double lock=w==W::JetRadar?0.:w==W::JetAir?450.:w==W::AirMissile?350.:315.;
        Rig r(base);
        r.track(w,detect+.01);r.step();
        check(!r.o.detectedId&&!r.o.lockId,"outside detection");
        r.track(w,detect);r.step();
        check(r.o.detectedId==5&&near(r.o.detectedDistance,detect)&&!r.o.lockId&&r.o.lock==0.,"exact detection");
        r.terrain.trace=[](Vec3,Vec3){return 1.;};r.step();
        check(!r.o.detectedId&&!r.o.lockId,"occlusion");
        r.terrain={};
        if(w==W::JetRadar){
            r.targets.clear();r.in.fire=true;r.step();
            check(r.o.fired==1&&r.o.shots.front().target==0&&!r.o.lock,"radar manual launch");
            continue;
        }
        r.in.fire=true;r.track(w,lock+.01);
        for(int n=0;n<240;++n)r.step();
        check(r.o.detectedId==5&&!r.o.lockId&&!r.o.lock&&!r.o.fired,"launch in detection-only band");
        r.track(w,lock);
        for(int n=0;n<360&&!r.o.fired;++n)r.step();
        check(r.o.fired==1&&!r.o.shots.empty()&&r.o.shots.front().target==5,"lock boundary");
        const bool release=w==W::AirMissile;
        check(r.o.spec(w).autoUnlock==release&&r.o.lockId==(release?0:5)&&
              r.o.lock==(release?0.:1.),"per-mount sight release");
        r.in.fire=false;r.track(w,lock+.01);r.step();
        check(!r.o.lockId&&r.o.detectedId==5&&r.o.shots.front().target==5,"independent seeker");
        r.track(w,detect+.01);r.step();
        check(!r.o.detectedId&&r.o.shots.front().target==5,"source range cancelled missile");
    }
    for(const auto& c:incoming){
        scope=std::string("AI boundary ")+c.name;
        const auto& row=base.waveSpec(c.w);
        const bool link=c.type==2||c.type==4;
        const auto limit=row.sourceReach(link);
        if(c.type==4)check(row.lock==250.&&limit==400.&&row.detect==800.,"Javelin laser addition");
        if(c.type==2)check(limit==400.&&row.detect==700.,"AT4 laser range");
        if(c.type==1)check(limit==450.&&row.detect==800.,"Stinger range");
        for(double shift:{-.01,0.,.01}){
            Rig r(base);r.request(c,limit+shift);r.step();
            check((!r.o.shots.empty())==(shift<=0.),"source release "+std::to_string(shift));
            if(shift>0.)check(r.o.alerts.empty(),"alert before eligibility");
        }
        if(link){
            Rig r(base);r.request(c,200.,0.,false);r.step();
            check(r.o.shots.empty(),"no laser");
        }
        if(!row.terminal)continue;
        for(double shift:{-.01,0.,.01}){
            Rig r(base);r.request(c,550.);r.step();
            auto& m=r.o.shots.front();m.age=.41;
            const double terminal=c.w==W::AARadar?400.:300.;
            m.pos=r.in.pos-Vec3{terminal+shift,0,0};m.dir={1,0,0};
            r.step();
            check(r.o.shots.front().captured==(shift<=0.),"terminal boundary");
            check((!r.o.alerts.empty())==(shift<=0.),"radar alert boundary");
        }
    }
}
void swarm(const Ordnance& base){
    scope="Stinger actual outpost";Rig r(base);
    // Flat synthetic range. Only one active observer in a fixed position.
    Options o;o.course=Arcade::swarm;o.stingerFree=true;
    Arcade a;Terrain terrain;
    a.reset(o,terrain,r.targets);
    for(auto& t:r.targets)t.hp=0;
    auto& t=r.targets[0];t.hp=30.;t.pos=start;
    r.o.time=6.;
    const auto at=[&](double gap){
        r.in.pos=start+Vec3{gap,0,0};
        a.arm(terrain,o,r.o,r.targets,r.in);r.step();
    };
    at(800.01);check(a.observing==0&&!a.inLockBand,"observer outside");
    at(800.);check(a.observing==1&&a.inLockBand==0,"observer at detect distance");
    for(int k=0;k<250;++k)at(450.01);
    check(r.o.alerts.empty()&&r.o.shots.empty(),"detection created an alert");
    for(int k=0;k<200&&r.o.shots.empty();++k)at(450.);
    check(a.inLockBand==1&&r.o.shots.size()==1,"450 m release");
    const int id=r.o.shots.front().id;
    r.in.flare=true;at(452.);
    check(r.o.alerts.empty()&&r.o.shots.front().diverted,"flare");
    bool passed800=false;
    for(int k=0;k<2000&&!r.o.shots.empty();++k){
        at(1600.);
        check(r.o.alerts.empty(),"reacquired after flare");
        if(!r.o.shots.empty())passed800|=r.o.shots[0].travel>800.;
        for(const auto& e:r.o.events)if(e.id==id&&e.kind==E::Expire){
            check(passed800&&near(e.distance,1000.),"duration shortened by detector");
            return;
        }
    }
    check(false,"no clean 1000 m end");
}
void contact(const Ordnance& base){
    scope="terrain limit";
    Rig r(base);r.in.fire=true;r.in.craft=U::Heavy;r.in.weapon=W::Vehicle;
    r.terrain.trace=[](Vec3 a,Vec3 b){
        return b.x>152.&&a.x<=152.?((152.-a.x)/(b.x-a.x))*(b-a).length():1.e9;
    };
    r.step();r.in.fire=false;
    for(int k=0;k<300&&!r.o.shots.empty();++k)r.step();
    check(!r.o.events.empty()&&r.o.events[0].kind==E::Impact,"obstacle");
    check(std::abs(r.o.events[0].pos.x-152.)<.001&&r.o.events[0].distance<200.,"terrain should truncate");
    for(bool hit:{true,false}){
        Rig q(base);q.in.weapon=W::MG762;q.in.fire=true;
        q.o.configure(true,true,false,1,100,0,100,true,true,true,false);
        q.step();
        const auto s=q.o.shots.front();
        q.in.fire=false;
        q.targets={{15,U::Infantry,s.origin+s.dir*(hit?999.98:1000.02),{},.005,100}};
        for(int k=0;k<220&&!q.o.shots.empty();++k)q.step();
        check(q.o.shots.empty()&&q.o.hits==int(hit),"last segment clipping");
        check(!q.o.events.empty()&&q.o.events.front().distance<=1000.00001,"overshoot");
    }
}
void settings(const Ordnance& base,const fs::path& flight,const fs::path& out){
    scope="profile and tape migration";
    const auto file=out/"pilot.cfg";
    Pilot p;check(p.load(flight,file),"load pilot");
    p.opt.skillMap=-1;p.opt.rangeScale=122;p.opt.feel[19].lockDistance=601;
    p.opt.feel[19].speed=119;p.opt.craft[0].sensitivity=1.49;
    const auto sens=p.opt.craft[0].sensitivity;
    check(p.save(file),"write");
    Pilot again;check(again.load(flight,file)&&again.opt.rangeScale==122&&again.opt.feel[19].lockDistance==601,"custom override");
    std::ifstream f(file);std::string data((std::istreambuf_iterator<char>(f)),{});f.close();
    const auto pos=data.find("DISPLAY2");check(pos!=std::string::npos,"header");
    data.replace(pos,8,"DISPLAY1");
    {std::ofstream old(file);old<<data;}
    Pilot old;check(old.load(flight,file)&&old.opt.rangeScale==100&&old.opt.feel[19].lockDistance==0,"old profile defaults");
    check(old.opt.feel[19].speed==119&&near(old.opt.craft[0].sensitivity,sens)&&old.mapping()==p.mapping(),"unrelated preferences");
    for(bool previous:{false,true}){
        Tape tape;tape.start=old.opt;tape.start.legacyDistances=previous;
        tape.data.resize(8);tape.edits.push_back({3,tape.start});
        auto path=out/(previous?"old.flight":"new.flight");
        check(tape.save(path),"write tape");
        Tape read;check(read.load(path)&&read.start.legacyDistances==previous&&read.edits.front().settings.legacyDistances==previous,"read tape");
        check(!read.start.legacyContact,"unexpected collision legacy");
        auto o=base;
        o.configure(true,true,false,1,100,100,100,true,true,true,true,read.start.legacyDistances);
        check(o.waveSpec(W::Stinger).range==(previous?800.:1000.),"preserve Stinger");
        check(o.spec(W::Ground).lock==(previous?250.:315.),"preserve ground");
        check(o.waveSpec(W::AARadar).terminal==(previous?100.:400.),"preserve radar");
        check(o.spec(W::Vehicle).range==(previous?725.:700.),"preserve rockets");
    }
}
}
int main(int argc,char** argv){
    try{
        if(argc!=3)return 2;
        fs::path flight=argv[1],out=argv[2];fs::create_directories(out);
        Ordnance base;check(base.load(flight/"ordnance.dat"),"load catalog");
        std::ofstream log(out/"actual-paths.csv");
        log<<"weapon,side,detect_m,source_lock_m,prelock_m,laser_bonus_m,terminal_m,limit_m,measured_m,displacement_m,tick\n";
        log<<std::setprecision(15);
        profiles(base);acquire(base);
        for(const auto& c:player)logs(base,c,"player",log);
        for(const auto& c:incoming)logs(base,c,"incoming",log);
        for(const auto& c:ground)logs(base,c,"ground",log);
        for(const auto& c:duel)logs(base,c,"duel",log);
        check(flights==30,"baseline sweep count");
        logs(base,{W::Ground,"JetGround",U::Jet},"player",log);
        logs(base,{W::Ground,"HeavyGround",U::Heavy},"player",log);
        logs(base,{W::AA20,"AA20",U::AA},"gunner",log);
        logs(base,{W::AA30,"AA30",U::AA},"gunner",log);
        logs(base,{W::AAPair,"AAPair",U::AA},"gunner",log);
        logs(base,{W::AARadar,"AARadar",U::AA},"gunner",log);
        log.close();check(bool(log)&&flights==36,"full sweep count");
        contact(base);swarm(base);settings(base,flight,out);
        std::cout<<"PASS Ranges: "<<flights<<" actual flights, "<<segments<<" movement segments, "
                 <<checks<<" checks including 32 configurations, acquisition, terrain, UI migration and playback\n";
    }catch(const std::exception& e){std::cerr<<"FAIL Ranges: "<<e.what()<<'\n';return 1;}
}
