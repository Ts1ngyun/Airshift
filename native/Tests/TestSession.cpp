// End-to-end headless Airshift session. No UE, Windows or rendering dependency.
// Build with the simulation modules documented in Docs/SESSION_TEST.md.
#include "RangeSession.h"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

namespace {
using namespace air;
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
using U64=std::uint64_t;
using std::string;

struct Run {
    fs::path out;
    RangeSession session;
    FlightModels models;
    Pilot pilot;
    std::ofstream report;
    int checks=0, failures=0;

    Run(const fs::path& flight,const fs::path& dest) : out(dest) {
        fs::create_directories(out);
        if(!fs::is_empty(out)) throw std::runtime_error("use a fresh output directory");
        report.open(out/"checks.log");
        if(!report) throw std::runtime_error("cannot create log");
        string error;
        if(!session.load(flight,error) || !models.load(flight,error)) throw std::runtime_error(error);
        if(!pilot.load(flight,fs::path{})) throw std::runtime_error("cannot load keys.dat");
    }
    void log(const string& text) {
        report<<text<<std::endl;
        std::cout<<text<<std::endl;
    }
    void test(bool ok,const string& label) {
        ++checks;
        if(!ok) ++failures;
        log((ok?"PASS  ":"FAIL  ")+label);
    }
};

bool close(double a,double b,double tol=1.e-8) {return std::abs(a-b)<=tol;}
string number(double v,int precision=4) {
    std::ostringstream s;
    s<<std::fixed<<std::setprecision(precision)<<v;
    return s.str();
}
string key(int craft,int lesson) {
    return "craft="+std::to_string(craft)+" lesson="+std::to_string(lesson);
}

// A demonstration has to satisfy its own completion rule before the time
// limit. Record incomplete attempts rather than treating a hint as a pass.
void lessons(Run& run) {
    auto& s=run.session;
    std::ofstream sheet(run.out/"lessons.csv");
    std::ofstream moves(run.out/"demonstration.csv");
    moves<<"aircraft,lesson,seconds,health,agl,position_x,position_y,speed_kph,pitch_rate,yaw_rate,up_z,forward_z,pitch_integral,shots,hits,ping,nearest_m,nearest_cosine\n";
    sheet<<"aircraft,lesson,result,seconds,bits,hp,shots,hits,first_ping_s,max_zoom,first_alert_s,min_up_z,heading_delta_rad\n";
    bool hints=true;
    for(int craft=0;craft<4;++craft) for(int lesson=0;lesson<9;++lesson) {
        Options o;
        o.course=4; o.lesson=lesson; o.aircraft=craft;
        s.reset(o);
        run.pilot.opt=o;
        hints=hints&&!s.task(run.pilot).empty()&&!s.passed;
        Command cmd;
        cmd.demo=1;
        double ping=-1, alert=-1, zoom=0, minUp=1, maxYaw=0, pitchIntegral=0;
        for(int i=0;i<120*75 && s.alive() && !s.passed;++i) {
            s.step(cmd);
            pitchIntegral+=std::abs(s.jet.pitchRate)*dt;
            if(i%60==59 || s.passed || !s.alive()) {
                double nearest=1.e10, cosine=0;
                for(const auto& t:s.traffic.targets) if(t.hp>0 && (lesson!=6||isAirUnit(t.kind))) {
                    const auto d=t.pos-s.jet.pos;
                    if(d.length()<nearest) {
                        nearest=d.length();
                        cosine=dot(d.unit(),s.jet.rot.forward());
                    }
                }
                moves<<craft<<','<<lesson<<','<<s.ord.time<<','<<s.ord.hp<<','<<s.agl<<','
                     <<s.jet.pos.x<<','<<s.jet.pos.y<<','<<s.jet.vel.length()*3.6<<','
                     <<s.jet.pitchRate<<','<<s.jet.yawRate<<','<<s.jet.rot.up().z<<','
                     <<s.jet.rot.forward().z<<','<<pitchIntegral<<','<<s.ord.fired<<','
                     <<s.ord.hits<<','<<s.ping<<','<<nearest<<','<<cosine<<'\n';
            }
            if(s.ping && ping<0) ping=s.ord.time;
            if(!s.ord.alerts.empty() && alert<0) alert=s.ord.time;
            zoom=std::max(zoom,s.jet.zoom);
            minUp=std::min(minUp,s.jet.rot.up().z);
            const Vec3 axis=s.jet.rot.forward();
            maxYaw=std::max(maxYaw,std::abs(std::atan2(axis.y,axis.x)));
        }
        const bool ok=s.alive() && s.passed && s.lessonBits==3 && s.demo;
        sheet<<craft<<','<<lesson<<','<<(ok?"PASS":"FAIL")<<','<<s.ord.time<<','<<s.lessonBits<<','
             <<s.ord.hp<<','<<s.ord.fired<<','<<s.ord.hits<<','<<ping<<','<<zoom<<','<<alert<<','<<minUp<<','<<maxYaw<<'\n';
        run.test(ok,"demo "+key(craft,lesson)+" bits="+std::to_string(s.lessonBits)+" t="+number(s.ord.time,3));
    }
    run.test(hints,"lesson reset has a nonempty task for each aircraft");
    Options o;
    o.course=4; o.lesson=2;
    s.reset(o);
    run.pilot.opt=o;
    const bool custom=run.pilot.rebind(Act::Seat,0,'J') && run.pilot.rebind(Act::Look,0,'K');
    const auto text=s.task(run.pilot);
    run.test(custom && text.find("J")!=string::npos && text.find("K")!=string::npos,"lesson follows current key bindings");
    Command input;
    input.flight.view=true;
    s.step(input);
    input.flight.view=false;input.flight.look=true;input.flight.dx=3.;
    s.step(input);
    const bool held=!s.passed && s.jet.pilot;
    s.step({});
    run.test(held&&!s.passed,"one frame of free look cannot finish an observation lesson");
    for(int i=0;i<360;++i)s.step(input);
    s.step({});input={};input.flight.view=true;s.step(input);
    for(int i=0;i<160;++i)s.step({});
    run.test(s.passed&&!s.demo,"manual seat scan, release and return to chase camera");
    run.pilot.setPreset(0);
}

void variants(Run& run) {
    auto& s=run.session;
    std::ofstream output(run.out/"variants.csv");
    output<<"craft,lesson,primary,difficulty,opponent,inverted,seconds,passed,alive,bits,shots,hits\n";
    auto demo=[&](int craft,int lesson,int primary,int difficulty,int opponent,bool invert){
        Options o;
        o.course=4;o.lesson=lesson;o.aircraft=craft;o.primary[craft]=primary;
        o.difficulty=difficulty;o.opponent=opponent;o.craft[craft].invertY=invert;
        s.reset(o);
        Command command;command.demo=1;
        for(int n=0;n<120*75 && s.alive() && !s.passed;++n) s.step(command);
        output<<craft<<','<<lesson<<','<<primary<<','<<difficulty<<','<<opponent<<','<<invert<<','
              <<s.ord.time<<','<<s.passed<<','<<s.alive()<<','<<s.lessonBits<<','<<s.ord.fired<<','<<s.ord.hits<<'\n';
        const bool success=s.passed && s.alive() && (lesson!=4||craft==3||s.ord.hits>0);
        run.test(success,"variant "+key(craft,lesson)+" primary="+std::to_string(primary)
                         +" difficulty="+std::to_string(difficulty)+" opponent="+std::to_string(opponent)
                         +" invert="+std::to_string(invert));
    };
    for(int craft=0;craft<4;++craft) {
        for(int d:{0,2}) for(int p=0;p<=(craft<2?1:0);++p) demo(craft,4,p,d,0,true);
        for(int d:{0,1,2}) for(int opponent=0;opponent<3;++opponent) demo(craft,6,0,d,opponent,true);
    }
}

void resetAndFlight(Run& run) {
    auto& s=run.session;
    FixedClock clock;
    bool exact=true;
    for(int i=0;i<90;++i) {
        exact=exact&&clock.advance(1./30)==4&&clock.advance(1./60)==2&&clock.advance(1./120)==1;
    }
    run.test(exact && clock.fraction==0 && clock.skipped==0,"whole 120 Hz ticks at 30/60/120 Hz");
    run.test(clock.advance(.004)==0 && close(clock.fraction,.48) && clock.advance(0)==0
             && clock.advance(-.1)==0 && clock.advance(.33)==30 && close(clock.fraction,.48)
             && close(clock.skipped,.08),"fraction, pause, negative and 250 ms discontinuity guard");
    run.test(run.models.all().size()==25 && run.models.get("Operator") && run.models.airframe(Unit::Jet) && run.models.airframe(Unit::Jet,true)
             && run.models.munition(Weapon::Wire) && run.models.munition(Weapon::Wire)==run.models.munition(Weapon::FootWire),
             "21 supplied meshes, 3 range props, shoulder launcher operator and common wire body");
    for(const auto kind:{Unit::Dummy,Unit::Laser,Unit::Infantry}){
        const auto* obj=run.models.airframe(kind);
        const auto* part=obj?obj->find("RangeProp"):nullptr;
        run.test(part && part->geo.texture=="Scenery" && part->geo.indices.size()>=6 &&
                 part->geo.indices.size()%3==0 && !part->geo.vertices.empty(),"range prop has complete geometry");
    }

    Options o;
    o.enemyFire=false;
    s.reset(o);
    const auto* shell=run.models.airframe(Unit::Jet);
    const auto* door=shell->find("vtol_dorsal");
    const auto* flex=shell->find("vtol_flex_0");
    const auto* cover=shell->find("canopy");
    if(!door||!flex||!cover) throw std::runtime_error("missing jet animation");
    auto closed=[&](){
        const auto view=s.jet.camera();
        const auto pose=door->local(s.animation(view,1.));
        const auto nozzle=s.nozzle(view,run.models);
        return s.jet.mode==JetMode::Cruise && s.jet.blend==0 && s.jet.cool==0
            && pose.pos.length()<1.e-6 && std::abs(pose.rot.w)>.999999
            && dot(nozzle.rot.forward(),view.bodyRot.forward())<-.99999;
    };
    run.test(closed() && !s.grounded && close(s.agl,600.) && s.ticks==0 && s.ord.time==0,
             "initial spawn in cruise, closed door and aft nozzle");
    bool transitions=true,motion=true;
    std::ofstream trajectory(run.out/"transition.csv");
    trajectory<<"variant,tick,mode,blend,cool,heat,rpm,speed_mps,gate_angle_deg,nozzle_vertical,target\n";
    for(int variant=0;variant<3;++variant) {
        s.reset(o);
        bool held=false,target=false;
        double expected=0;
        for(int i=1;i<=720;++i) {
            Command c;
            c.flight.mode=i==1||i==341||(variant==1&&i%6==0&&i<330)||
                           (variant==2&&(i<338||i>341));
            const bool press=c.flight.mode&&!held;
            const bool blocked=press&&i>1&&i<330;
            if(press&&!blocked)target=!target;
            held=c.flight.mode;
            expected=sat(expected+(target?1.:-1.)*dt/1.55);
            if(expected<1.e-9)expected=0;
            if(expected>1.-1.e-9)expected=1;
            const int left=i<186?0:i<341?std::max(0,330-i):i<526?0:std::max(0,670-i);
            c.flight.boost=i>671;
            s.step(c);
            const auto& now=s.jet;
            transitions=transitions&&target==now.vertical&&expected==now.blend&&
                         now.switchBlocked==blocked&&(!blocked||s.modeRejected>0)&&close(now.cool,left*dt)&&s.alive();
            const auto view=s.camera();
            const auto m=s.animation(view,1.);
            const auto gate=door->local(m);
            const auto nozzle=s.nozzle(view,run.models);
            const double vertical=dot(nozzle.rot.forward(),view.bodyRot.up());
            const double degrees=2.*std::acos(sat(std::abs(gate.rot.w)))/rad;
            trajectory<<variant<<','<<i<<','<<int(now.mode)<<','<<now.blend<<','<<now.cool<<','<<now.heat<<','
                      <<now.rpm<<','<<now.vel.length()<<','<<degrees<<','<<vertical<<','<<now.vertical<<'\n';
            if(!variant&&i==187) {
                std::vector<Vertex> v;
                flex->deform(v,m.blend);
                motion=motion&&now.mode==JetMode::Hover&&close(degrees,75.9758,.002)
                     &&vertical<-.999&&cover->local(m).pos.length()<1.e-7&&v.size()==297;
            }
        }
        if(!variant)motion=motion&&closed();
    }
    run.test(transitions,"Z rising edge, interlock, cooldown, held keys, and exact linear blend over 3 x 720 ticks");
    run.test(motion,"actual ASP1 gate, nozzle and FLX1 sleeve at both endpoints");
    for(int n:{30,186,325,480}) {
        s.reset(o);
        for(int i=0;i<n;++i) {
            Command c;c.flight.mode=i==0||i==360;c.map=i==0;c.select=2;c.flight.view=i==0;
            c.fire=i%81==0;c.flare=i==6;
            s.step(c);
        }
        const auto was=s.jet.mode;
        const double pauseTime=s.ord.time;
        for(int k=0;k<20;++k) {
            const auto view=s.jet.camera(k/20.);
            s.fx.build(view,s.ord,k/20.,0,s.nozzle(view,run.models),true);
        }
        const bool pause=was==s.jet.mode && pauseTime==s.ord.time && s.ticks==U64(n);
        s.reset(o);
        run.test(pause && closed() && !s.jet.pilot && !s.second && !s.mapOpen && !s.high &&
                 s.modeRejected==0. && s.ord.shots.empty() && s.ord.alerts.empty() && s.ord.hp==100. &&
                 s.ord.flareCool==0. && s.history.empty() && s.traffic.ticks==0 &&
                 std::all_of(s.pcm.begin(),s.pcm.end(),[](auto sample){return sample==0;}),
                 "pause and warm reset from tick "+std::to_string(n));
    }
    o.aircraft=3;o.craft[3].transition=4.8;o.craft[3].cooldown=5.9;
    s.reset(o);
    for(int i=0;i<120;++i) {Command c;c.flight.mode=i==0;s.step(c);}
    run.test(s.jet.mode==JetMode::Cruise && s.jet.cool==0. && !s.jet.blend,
             "transport uses own 120-tick transition without fighter cooldown");
    o=Options{};o.enemyFire=false;s.reset(o);
    double sum=0,low=1;
    for(int i=0;i<15*120;++i) {
        Command c;c.flight.dy=38.;
        s.step(c);
        sum+=s.jet.pitchRate*dt;
        low=std::min(low,s.jet.rot.up().z);
    }
    run.test(s.alive() && low<-.98 && sum>2*pi,"continuous mouse climb through inversion, accumulated deg="+number(sum/rad));
}

void world(Run& run) {
    auto& s=run.session;
    auto& map=s.terrain;
    Options o;o.enemyFire=false;
    s.reset(o);
    const auto small=s.mapImage(1), full=s.mapImage(512);
    run.test(small.size()==64*64 && full.size()==512*512 &&
             std::all_of(full.begin(),full.end(),[](auto x){return x>>24==255;}) &&
             std::adjacent_find(full.begin(),full.end(),std::not_equal_to<>())!=full.end(),
             "clamped map size, opaque shaded map with roads");
    bool boundaries=true;
    std::ofstream paths(run.out/"boundary.csv");
    paths<<"side,tick,x,y,agl,speed_mps,returning\n";
    for(int side=0;side<4;++side) {
        s.reset(o);
        const double yaw=side*.5*pi;
        const Vec3 direction{std::cos(yaw),std::sin(yaw),0};
        const Vec3 point=direction*((side%2?map.extentY:map.extentX)-170.);
        s.jet.reset({point.x,point.y,map.floor(point.x,point.y)+600},Quat::euler(yaw,0,0),105.);
        bool entered=false,left=false;
        for(int i=0;i<120*8;++i) {
            s.step({});
            const auto p=s.jet.pos;
            entered=entered||s.returning;
            left=left||(entered&&!s.returning&&dot(s.jet.vel,direction)<-5.);
            boundaries=boundaries && s.alive() && std::abs(p.x)<=map.extentX && std::abs(p.y)<=map.extentY &&
                       close(s.agl,p.z-map.floor(p.x,p.y)) && close(s.jet.rot.length2(),1.);
            if(i%12==0) paths<<side<<','<<i+1<<','<<p.x<<','<<p.y<<','<<s.agl<<','<<s.jet.vel.length()<<','<<s.returning<<'\n';
        }
        run.test(entered && left,"exit correction on side "+std::to_string(side));
    }
    run.test(boundaries,"all four turns stay inside terrain with valid altitude and attitude");
    const double x=map.jet.x,y=map.jet.y,floor=map.floor(x,y);
    const Vec3 spot{x,y,floor};
    run.test(std::isfinite(map.trace(spot+Vec3{0,0,80},spot-Vec3{0,0,40})) &&
             std::isinf(map.trace(spot+Vec3{0,0,1000},spot+Vec3{50,0,1000})),
             "ground intercept and high-altitude clear line");
    s.reset(o);
    s.ord.invulnerable=0.;
    s.jet.reset(spot+Vec3{0,0,2.68});
    s.jet.vel={45.,0.,-22.};
    s.step({});
    const auto stopAt=s.ticks;
    s.step({});
    run.test(!s.alive() && s.ticks==stopAt && !s.history.empty() && !s.ord.losses.empty() &&
             s.ord.losses.back().weapon==Weapon::Crash && s.damage.kind==EventKind::Death,
             "hard landing records death and freezes until confirmed reset");
    o.aircraft=2;
    s.reset(o);
    s.jet.reset(spot+Vec3{0,0,2.601},{},0.);
    s.jet.vel={0,0,-.55};
    s.step({});
    run.test(s.grounded && s.alive() && close(s.agl,2.6) && s.jet.vel.z>=0.,"gentle vertical landing");
    s.jet.reset(spot+Vec3{0,0,s.jet.ceiling()+4.},{},0.);
    s.jet.vel={0,0,5.};
    s.step({});
    run.test(close(s.agl,s.jet.ceiling()) && s.jet.vel.z<=0.,"airframe ceiling in AGL");
}

void combat(Run& run){
    auto& s=run.session;
    Options o;
    o.enemyFire=false;
    const Weapon primary[4][2]={{Weapon::Cannon25,Weapon::Cannon30},{Weapon::MG762,Weapon::Cannon20},
        {Weapon::Vehicle,Weapon::None},{Weapon::None,Weapon::None}};
    const Weapon secondary[4][3]={{Weapon::Rocket70,Weapon::JetAir,Weapon::JetRadar},{Weapon::Infantry,Weapon::Ground,Weapon::None},
        {Weapon::Wire,Weapon::AirMissile,Weapon::None},{Weapon::None,Weapon::None,Weapon::None}};
    bool rack=true;
    for(int i=0;i<4;++i) {
        for(int a=0;a<(i<2?2:1);++a) for(int b=0;b<(i==0?3:i==3?1:2);++b) {
            o.aircraft=i;o.primary[i]=a;o.secondary[i]=b;
            s.reset(o);
            rack=rack && s.selected()==primary[i][a] && s.craft()==Unit(i);
            Command c;c.select=3;
            for(int n=0;n<6;++n)s.step(c);
            rack=rack && s.selected()==secondary[i][b] && s.second==(i!=3);
            s.step({});s.step(c);
            rack=rack && s.selected()==primary[i][a] && !s.second;
            if(i==3) {
                c.fire=true;s.step(c);
                rack=rack && s.ord.fired==0;
            }
        }
    }
    run.test(rack,"all 13 primary/secondary combinations, held toggle and unarmed transport");
    o=Options{};o.aircraft=2;o.enemyFire=false;
    for(int rule:{0,601,956}) {
        o.skillMap=rule;
        s.reset(o);
        s.ord.hp=50.;
        Command c;
        c.flight.brake=true;
        c.repair=c.flare=true;
        s.step(c);
        const double duration=rule==956?12.:5.;
        const bool settings=close(s.ord.repairLeft,duration-dt) && close(s.ord.repairCool,20.-dt)
            && close(s.ord.flareLeft,(rule==601?10.:7.)-dt) && close(s.ord.flareCool,(rule==601?40.:25.)-dt);
        for(int i=0;i<120*int(duration);++i) s.step(c);
        run.test(settings && close(s.ord.hp,85.) && !s.ord.repairLeft && s.history.size()==2,
                 "live skills, cooldown and edge handling for map "+std::to_string(rule));
    }
    s.reset(o);
    const auto station=s.terrain.supply.front();
    s.jet.reset(station,{},0.);
    s.ord.hp=65.;
    Command in;in.flight.brake=true;in.fire=true;
    s.step(in);
    in.fire=false;
    const auto& mag=s.ord.mag(s.selected());
    const bool used=mag.rounds<mag.capacity;
    for(int i=0;i<85;++i)s.step(in);
    run.test(used && s.station==1 && s.ord.supplyCool>0 && s.ord.hp>65.
          && mag.rounds==mag.capacity && s.service.kind==EventKind::Resupply,"station refill, service history and healing");

    // Synthetic spawns exercise independent alert admission through RangeSession.
    // The extra hook deliberately bypasses the five-second start protection.
    o.skillMap=0;
    auto firePair=[&](int bits,bool flares){
        s.reset(o);
        std::vector<ThreatRequest> start,none;
        for(int type:{1,7}) if(bits&(1<<(type-1))) {
            ThreatRequest req;
            req.type=type;req.pos=s.jet.pos+Vec3{215.,type==1?15.:-15.,0.};req.delay=.35;
            start.push_back(req);
        }
        Command c; c.flight.brake=true;
        bool wire=false, incoming=false, wireAlarm=false, bad=false, during=false, survived=false, released=false;
        for(int i=0;i<120*3&&s.alive();++i) {
            c.flare=flares&&incoming&&!released;
            released=released||c.flare;
            s.step(c,i?&none:&start);
            bool seeker=false,loose=false;
            for(auto& shot:s.ord.shots) {
                seeker=seeker||shot.weapon==Weapon::Stinger;
                loose=loose||shot.weapon==Weapon::FootWire;
            }
            wire=wire||loose;
            for(const auto& alert:s.ord.alerts) {
                if(alert.weapon==Weapon::FootWire&&alert.stage==AlertStage::Incoming)wireAlarm=true;
                if(alert.weapon==Weapon::Stinger&&alert.stage==AlertStage::Incoming)incoming=true;
            }
            during=during||(seeker&&loose&&incoming);
            survived=survived||(released&&seeker&&loose&&s.ord.alerts.empty());
            if(bits==64&&incoming)bad=true;
        }
        return wire&&!wireAlarm&&!bad&&(!flares||(incoming&&during&&survived));
    };
    run.test(firePair(64,false),"standalone foot wire flies with no launch warning");
    run.test(firePair(65,true),"wire + stinger, flare clears alert while both entities continue");

    o.course=2;o.threats=512;o.enemyFire=true;o.markDelay=-1;
    s.reset(o);
    s.score=8000;
    Command hold;hold.flight.brake=true;
    for(int i=1;i<5400;++i)s.step(hold);
    const bool notYet=!s.high;
    s.step(hold);
    const bool marked=s.high && s.traffic.marked && close(s.markedLeft,30.);
    o.markDelay=0;
    s.configure(o);
    s.step(hold);
    run.test(notYet && marked && !s.high && !s.traffic.marked && s.ticks==1,
             "8000 points at 45 seconds, change of lobby-only rules starts a new round");
    o.markDelay=1;
    s.configure(o);
    for(int i=0;i<120;++i)s.step(hold);
    run.test(s.high && s.markedLeft>29.99,"timed mark after a lobby edit");
    o.enemyFire=false;
    s.configure(o);s.step(hold);
    run.test(!s.high && s.ord.alerts.empty(),"master off cancels active admissions");
}

void clockEdits(Run& run) {
    auto& s=run.session;
    Options o;
    s.reset(o);
    for(int i=0;i<20;++i)s.step({});
    const auto p=s.jet.pos;
    auto b=o;
    b.craft[0].fov=87;b.craft[0].sensitivity=1.75;
    b.volume=0;b.quality=2;b.showTypes=false;b.audioBank=2;
    b.effects=false;b.primary[0]=1;
    s.configure(b);
    run.test(!requiresRestart(o,b) && (s.jet.pos-p).length()==0 && s.ticks==20 && s.jet.cfg.fov==87
             && s.selected()==Weapon::Cannon30,"hot settings preserve aircraft state");
    bool restart=true;
    for(int i=0;i<13;++i) {
        auto a=b;
        if(i==0)a.aircraft=1;
        if(i==1)a.course=4;
        if(i==2)a.lesson=6;
        if(i==3)a.opponent=2;
        if(i==4)a.spawnHeight=120;
        if(i==5)a.seed=814;
        if(i==6)a.skillMap=601;
        if(i==7)a.markDelay=-1;
        if(i==8)a.classicScore=!a.classicScore;
        if(i==9)a.craft[0].data210=!a.craft[0].data210;
        if(i==10)a.craft[0].data212=!a.craft[0].data212;
        if(i==11)a.duration=300;
        if(i==12)a.startRange=350;
        s.reset(b);
        s.step({});
        restart=restart&&requiresRestart(b,a);
        s.configure(a);
        restart=restart&&s.ticks==0&&s.jet.ticks==0&&s.ord.time==0&&s.history.empty()&&s.ord.hp==100;
    }
    run.test(restart,"aircraft, course, lesson, rival, spawn and seed each request a fresh session");
    // flight.js:324-329. Check relative height, a real first target and
    // the mode/airframe exclusions, not only the value in the settings file.
    for(int craft=0;craft<4;++craft)for(int mode=0;mode<4;++mode) {
        auto a=o;a.setAircraft(craft);a.course=mode;a.startRange=350;
        s.reset(a);
        const bool atRange=craft!=3&&(mode==0||mode==2);
        const auto origin=mode==3?s.terrain.entry(false,false,true):craft?s.terrain.rotor:s.terrain.jet;
        const auto expected=atRange?s.terrain.calibration-Vec3{350.,0,0}:origin;
        run.test(close(s.jet.pos.x,expected.x)&&close(s.jet.pos.y,expected.y)&&
                 close(s.agl,craft?400.:600.)&&close(s.jet.pos.z,s.terrain.floor(expected.x,expected.y)+s.agl)&&
                 (!atRange||(!s.traffic.targets.empty()&&close(s.traffic.targets.front().pos.x-s.jet.pos.x,350.)&&
                 close(s.traffic.targets.front().pos.y,s.jet.pos.y))),"relative spawn and target distance");
    }
    s.reset(o);
    const auto ref=s.ord.spec(Weapon::Cannon30);
    auto custom=o;custom.rangeScale=50;custom.dropScale=0;custom.travelScale=150;custom.defense=false;
    s.configure(custom);
    const auto& changed=s.ord.spec(Weapon::Cannon30);
    run.test(close(changed.range,std::round(.5*ref.range))&&changed.gravity==0&&
             close(changed.speed,1.5*ref.speed)&&close(changed.top,1.5*ref.top)&&
             close(changed.acc,1.5*ref.acc),"range, drop and travel settings reach actual weapon rows");
    Command flare;flare.flare=true;s.step(flare);
    run.test(s.ord.flareLeft==0&&s.ord.flareCool==0,"defense disabled blocks flare");
    s.step({});s.configure(o);s.step(flare);
    run.test(s.ord.flareLeft>0&&s.ord.flareCool>0&&close(s.ord.spec(Weapon::Cannon30).gravity,ref.gravity),
             "defense and unscaled rows restore without resetting the round");
    s.configure(custom);run.test(s.ord.flareLeft==0,"defense off clears an existing shield");
    s.reset(o);s.ord.time=double(o.duration)-dt;s.step({});
    const auto stop=s.jet.pos;
    s.step({});
    run.test(s.ticks==1&&s.ended()&&s.finished()&&s.alive()&&(s.jet.pos-stop).length()==0,
             "ending stops at the same Flight.ended check as main.js");
    custom.duration=0;s.configure(custom);s.ord.time=300.;s.step({});
    run.test(!s.finished()&&s.ord.time>300.,"no timer continues past five minutes");
    custom.groundPace=0;custom.wavePace=125;custom.waveScale=90;custom.lockStrength=83;
    custom.feel[int(Weapon::Cannon30)].speed=82;
    custom.feel[int(Weapon::Cannon30)].rate=175;
    custom.waveSpeeds[3]=150;
    s.configure(custom);
    const auto& rules=s.ord.rules();
    run.test(close(s.ord.spec(Weapon::Cannon30).speed,ref.speed*1.5*.82)&&
             close(s.ord.spec(Weapon::Cannon30).interval,ref.interval/1.75),
             "per-mount settings and global travel scaling combine in the live row");
    run.test(s.ticks==1&&rules.groundPace==0&&rules.wavePace==125&&rules.waveScale==90&&
             rules.lockStrength==83&&rules.waveSpeeds[3]==150&&rules.waveSpeeds[8]==100,
             "ground pace, wave timing, global and per-card speed and lock strength reach scheduler");
    // Both sides must use the same recorded blade phase with their authored,
    // opposed axes. Posing a model cannot write an angle back to the solver.
    const auto* model=run.models.airframe(Unit::Transport);
    const auto* left=model?model->find("blade_L"):nullptr;
    const auto* right=model?model->find("blade_R"):nullptr;
    bool correct=left&&right,different=false,seam=false;
    custom.setAircraft(3);
    s.reset(custom);
    for(int i=0;i<1080&&correct;++i){
        Command command;
        command.flight.throttle=i<450?1.:-1.;
        command.flight.mode=i==200||i==680;
        const double last=s.jet.rotorPhase;
        s.step(command);
        const auto rot=s.jet.rot;
        const auto snapshot=s.jet.pos;
        const double next=s.jet.rotorPhase,travel=std::remainder(next-last,2*pi);
        seam|=next<last;
        for(double ratio:{0.,.5,1.}){
            const auto motion=s.animation(s.camera(ratio),ratio);
            correct&=close(std::remainder(motion.bladePhase-last-travel*ratio,2*pi),0.);
            for(const auto* part:{left,right}){
                const Quat expected=Quat::axis(part->axis,motion.bladePhase);
                const auto pose=part->local(motion);
                correct&=close(std::abs(dot(pose.rot,expected)),1.);
                different|=std::abs(std::remainder(motion.bladePhase-part->end*motion.seconds,2*pi))>.01;
            }
        }
        correct&=(snapshot-s.jet.pos).length()==0&&close(dot(rot,s.jet.rot),1.);
    }
    run.test(correct&&different&&seam&&s.ticks==1080,"tiltrotor phase, interpolation at wrap and both physical hubs");
    run.test(s.mapTrail.size()==76&&s.altitudeTrail.size()==76&&s.peak>=s.agl,
             "flight.js 80 ms history is capped at 76 samples");
    s.reset(custom);
    run.test(s.mapTrail.empty()&&s.altitudeTrail.empty()&&s.sampleIn==0&&s.previousPhase==0,
             "history and phase reset on new session");
    for(int i=0;i<120;++i)s.step({});
    run.test(s.altitudeTrail.size()==13&&s.mapTrail.size()==13,"80 ms phase is carried across 120 Hz steps");
}

struct Fingerprint {
    U64 value=14695981039346656037ULL;
    void mix(U64 x) {value=(value^x)*1099511628211ULL;}
    void add(double d){mix(std::bit_cast<U64>(d));}
    void add(Vec3 p){add(p.x);add(p.y);add(p.z);}
    void add(Quat q){add(q.w);add(q.x);add(q.y);add(q.z);}
    template<class T> requires (std::is_integral_v<T>||std::is_enum_v<T>)
    void add(T item){mix(static_cast<U64>(item));}
    template<class... T> void feed(T... args){(add(args),...);}
};

// Hash individual numerical fields only. Ignore object padding, addresses,
// render history and interpolation alpha, which are not simulation state.
struct Snapshot {
    Vec3 pos,vel,eye,aim;
    Quat rot;
    U64 physics=0,audio=0;
};

Snapshot sample(const RangeSession& s,const FlightModels& models) {
    const auto& j=s.jet;
    const auto& o=s.ord;
    const auto c=j.camera(1.);
    const auto n=s.nozzle(c,models);
    Fingerprint h;
    h.feed(s.ticks,j.ticks,s.traffic.ticks,j.pos,j.vel,j.rot,j.pitchRate,j.rollRate,j.yawRate,
           j.blend,j.cool,j.mode,j.throttle,j.heat,j.hot,j.boost,j.pilot,j.rpm,j.thrust,j.zoom,
           j.lookYaw,j.lookPitch,s.agl,s.returning,s.grounded,s.second,s.selected(),s.mapOpen,s.ping,
           s.pingLeft,s.waypoint,s.modeRejected,s.hoverTime,s.score,s.lessonBits,s.high,s.markedLeft);
    h.feed(c.pos,c.rot,c.bodyPos,c.bodyRot,c.aimOrigin,c.aimDir,c.offsetX,c.offsetY,c.vfov,n.pos,n.rot);
    h.feed(o.time,o.hp,o.flareCool,o.flareLeft,o.repairCool,o.repairLeft,o.supplyCool,o.lock,o.lockId,
           o.shots.size(),o.alerts.size(),o.losses.size(),o.fired,o.hits,o.kills,o.events.size());
    for(const auto& a:o.shots) h.feed(a.id,a.weapon,a.source,a.target,a.pos,a.dir,a.age,a.travel,a.speed,a.captured);
    for(const auto& a:o.alerts) h.feed(a.id,a.stage,a.weapon,a.progress,a.source,a.pos);
    for(const auto& e:o.events) h.feed(e.id,e.kind,e.weapon,e.pos,e.target,e.amount,e.enemy,e.source,e.remaining);
    for(int k=0;k<int(Weapon::Count);++k) {
        const auto& m=o.mag(Weapon(k));
        h.feed(m.rounds,m.hot,m.heat,m.reload,m.coolDelay,m.burst,m.ready);
    }
    h.feed(s.traffic.wave,s.traffic.activeType,s.traffic.targets.size(),s.traffic.next,s.history.size());
    for(const auto& a:s.traffic.targets) h.feed(a.id,a.kind,a.pos,a.vel,a.rot,a.hp,a.radius,a.secondary);
    Fingerprint audio;
    for(auto v:s.pcm) audio.add(v);
    return {j.pos,j.vel,c.pos,c.aimDir,j.rot,h.value,audio.value};
}

struct Gap {
    double position=0.,speed=0.,rotation=0.,eye=0.,aim=0.;
    int stateMismatch=0,pcmMismatch=0;
    void compare(const Snapshot& a,const Snapshot& b) {
        position=std::max(position,(a.pos-b.pos).length());
        speed=std::max(speed,(a.vel-b.vel).length());
        eye=std::max(eye,(a.eye-b.eye).length());
        aim=std::max(aim,(a.aim-b.aim).length());
        const Quat q=dot(a.rot,b.rot)<0.?-a.rot:a.rot;
        const Quat diff{q.w-b.rot.w,q.x-b.rot.x,q.y-b.rot.y,q.z-b.rot.z};
        rotation=std::max(rotation,4*std::asin(sat(.5*std::sqrt(diff.length2())))/rad);
        stateMismatch+=a.physics!=b.physics;
        pcmMismatch+=a.audio!=b.audio;
    }
    bool exact() const {
        return !stateMismatch && !pcmMismatch && position==0. && speed==0. && eye==0. && rotation==0. && aim==0.;
    }
};

constexpr int seconds=10, length=seconds*120;
Command recordedInput(Pilot& pilot,int tick,int span) {
    RawInput raw;
    auto range=[tick](int first,int last){return tick>=first&&tick<last;};
    raw.key('W',range(0,192)||range(860,1032));
    raw.key(32,range(0,108)||range(468,536));
    raw.key('D',range(20,48)||range(468,504));
    raw.key('A',range(52,84));
    raw.key('E',range(44,72));
    raw.key('Q',range(72,100));
    raw.key(160,range(84,112));
    raw.key(162,range(152,180));
    raw.key('C',range(72,76)||range(216,220)||range(840,844)||range(1056,1060));
    raw.key('V',range(116,172));
    raw.key(2,range(180,208)||range(888,964));
    raw.key('Z',range(240,244)||range(272,276)||range(560,564)||range(580,584));
    raw.key(1,range(0,72)||range(136,220)||range(868,1056));
    raw.key('2',range(132,136));
    raw.key('1',range(832,836));
    raw.key('M',range(112,136)||range(752,756));
    raw.key('X',range(692,696));
    raw.key('G',range(740,744));
    raw.key(4,range(32,36)||range(836,840));
    raw.key(164,range(184,220)||range(504,560)||range(996,1160));
    // Frame-integrated raw counts. Every edge lies on a 30 Hz boundary.
    raw.dx=span*(range(116,172)?2.25:range(372,456)?.375:range(920,968)?-.25:0.);
    raw.dy=span*(range(116,172)?-.75:range(352,452)?.25:range(880,920)?-.5:0.);
    return pilot.sample(raw,span);
}

string optionsText(const Options& o) {
    std::ostringstream stream;
    o.write(stream);
    return stream.str();
}

Tape script(){
    Tape t;
    t.start.enemyFire=false;
    t.start.markDelay=0;
    auto edit=t.start;
    edit.craft[0].fov=73.;edit.craft[0].shake=true;edit.volume=41;
    t.edits.push_back({96,edit});
    edit.craft[0].sensitivity=.92;edit.effects=false;edit.quality=1;
    t.edits.push_back({300,edit});
    edit.effects=true;edit.quality=2;edit.audioBank=1;edit.primary[0]=1;
    t.edits.push_back({480,edit});
    edit.craft[0].rollGain=1.15;edit.craft[0].pitchGain=.85;edit.quality=0;edit.volume=25;
    t.edits.push_back({860,edit});
    return t;
}

double percentile(std::vector<double> series,double fraction){
    if(series.empty())return 0;
    std::sort(series.begin(),series.end());
    const auto index=size_t(std::ceil(fraction*double(series.size())))-1;
    return series[std::min(series.size()-1,index)];
}

struct Metrics {
    int ticks=0,edits=0,renders=0,stalls=0,largestBatch=0,fxFrames=0;
    bool valid=true;
    double actual=0,skipped=0;
    Fingerprint state,audio;
    Gap gap;
    std::vector<double> intervals,work;
};

bool validSurface(const Surface& s){
    if(s.indices.size()%3) return false;
    for(const auto i:s.indices) if(i>=s.vertices.size())return false;
    for(const auto& v:s.vertices) if(!std::isfinite(v.x+v.y+v.z+v.u+v.v))return false;
    return true;
}

Metrics simulate(Run& run,int fps,bool paced,Tape& tape,std::vector<Snapshot>& gold,
                 bool record,bool replay,std::ofstream* snapshots,std::ofstream* frames,bool coarse=false) {
    auto& s=run.session;
    s.reset(tape.start);
    run.pilot.opt=tape.start;
    FixedClock clock;
    Metrics m;
    const auto start=Clock::now();
    double prev=0.,previousWall=0.;
    const int expected=seconds*fps;
    for(int frame=1;frame<=expected;++frame) {
        const double schedule=double(frame)/fps;
        if(paced) {
            const auto due=start+std::chrono::duration<double>(schedule);
            if(coarse) std::this_thread::sleep_until(due);
            else {
                // No system timer changes. Yield for the tail of the wait to
                // keep 120 Hz frame deadlines on hosts with coarse sleep.
                std::this_thread::sleep_until(due-std::chrono::milliseconds(17));
                while(Clock::now()<due) std::this_thread::yield();
            }
        }
        const auto wake=Clock::now();
        const double wall=std::chrono::duration<double>(wake-start).count();
        const double now=paced?std::min(double(seconds),wall):schedule;
        const int count=clock.advance(now-prev);
        const double ms=1000.*(paced?wall-previousWall:now-prev);
        previousWall=wall;
        prev=now;
        m.intervals.push_back(ms);
        if(count==0) ++m.stalls;
        m.largestBatch=std::max(m.largestBatch,count);
        if(!replay && count!=120/fps) throw std::runtime_error("unaligned input frame");
        for(int sub=0;sub<count;++sub) {
            const auto i=size_t(m.ticks);
            if(i>=size_t(length)) throw std::runtime_error("tick count overshoot");
            if(size_t(m.edits)<tape.edits.size() && tape.edits[size_t(m.edits)].tick==i) {
                const auto& edit=tape.edits[size_t(m.edits)];
                if(requiresRestart(s.opt,edit.settings)) throw std::runtime_error("unexpected hard edit");
                s.configure(edit.settings);
                run.pilot.opt=edit.settings;
                ++m.edits;
            }
            const Command c=replay?tape.data.at(i):recordedInput(run.pilot,m.ticks-sub,count);
            if(record) tape.data.push_back(c);
            else if(!replay && !(c==tape.data.at(i))) throw std::runtime_error("raw command disagreement");
            const Vec3 before=s.jet.pos;
            s.step(c);
            const auto midpoint=s.jet.camera(.5);
            m.valid=m.valid && (midpoint.bodyPos-(before+s.jet.pos)*.5).length()<1.e-9
                     && (midpoint.aimDir-midpoint.bodyRot.rotate(Quat::euler(0,s.jet.pilot?-.021:-.029,0).forward())).length()<1.e-9;
            ++m.ticks;
            const auto pose=sample(s,run.models);
            if(record) gold.push_back(pose);
            else m.gap.compare(pose,gold.at(i));
            m.state.add(pose.physics);
            m.audio.add(pose.audio);
            m.valid=m.valid && s.alive() && s.ticks==U64(m.ticks) && s.jet.ticks==s.ticks
                && s.traffic.ticks==s.ticks && close(s.ord.time,s.ticks*dt) && pose.pos.valid() &&
                pose.eye.valid() && pose.aim.valid() && close(pose.rot.length2(),1.);
            if(snapshots) {
                *snapshots<<m.ticks<<','<<pose.pos.x<<','<<pose.pos.y<<','<<pose.pos.z<<','<<s.agl<<','
                          <<pose.vel.length()<<','<<pose.rot.w<<','<<pose.rot.x<<','<<pose.rot.y<<','<<pose.rot.z
                          <<','<<int(s.jet.mode)<<','<<s.jet.blend<<','<<s.jet.cool<<','<<s.jet.pilot<<','
                          <<s.ord.fired<<','<<s.ord.hits<<','<<m.edits<<','<<pose.physics<<','<<pose.audio<<'\n';
            }
        }
        const auto camera=s.jet.camera(clock.fraction);
        const auto nozzle=s.nozzle(camera,run.models);
        const auto animation=s.animation(camera,clock.fraction);
        s.fx.build(camera,s.ord,clock.fraction,s.opt.quality,nozzle,s.opt.effects);
        if(!s.fx.additive.indices.empty()||!s.fx.smoke.indices.empty()) ++m.fxFrames;
        const auto* airframe=run.models.airframe(s.craft());
        const auto door=airframe->find("vtol_dorsal")->local(animation);
        const bool valid=close(door.rot.length2(),1.) && nozzle.pos.valid() && camera.pos.valid()
                         && close(camera.rot.length2(),1.) && validSurface(s.fx.additive)
                         && validSurface(s.fx.smoke) && validSurface(s.fx.solid);
        ++m.renders;
        m.valid=m.valid && valid;
        const double cpu=std::chrono::duration<double,std::milli>(Clock::now()-wake).count();
        m.work.push_back(cpu);
        if(frames)*frames<<(coarse?"sleep":"paced")<<','<<fps<<','<<frame<<','<<ms<<','<<cpu<<','<<count<<','<<clock.fraction<<','<<m.ticks<<'\n';
    }
    m.actual=std::chrono::duration<double>(Clock::now()-start).count();
    m.skipped=clock.skipped;
    return m;
}

void replay(Run& run) {
    std::ofstream frames(run.out/"frames.csv"), snapshots(run.out/"reference.csv"), summary(run.out/"equivalence.csv");
    snapshots<<std::setprecision(17)<<"tick,x,y,z,agl,speed,qw,qx,qy,qz,mode,blend,cool,pilot,fired,hits,edits,state_digest,pcm_digest\n";
    frames<<"pacing,target_hz,frame,wall_interval_ms,work_ms,ticks_this_frame,alpha,tick\n";
    summary<<"source,hz,frames,ticks,edits,wall_seconds,skipped_seconds,no_tick_frames,largest_batch,fx_frames,"
             "state_digest,pcm_digest,state_mismatches,audio_mismatches,max_position_m,max_velocity_mps,max_rotation_deg,"
             "max_eye_m,max_aim_delta,interval_p50_ms,interval_p95_ms,work_p50_ms,work_p95_ms\n";
    std::vector<Snapshot> reference;
    reference.reserve(length);
    auto record=script();
    auto result=[&](const char* source,int hz,const Metrics& m) {
        const auto& g=m.gap;
        summary<<source<<','<<hz<<','<<m.renders<<','<<m.ticks<<','<<m.edits<<','<<m.actual<<','
               <<m.skipped<<','<<m.stalls<<','<<m.largestBatch<<','<<m.fxFrames<<','
               <<m.state.value<<','<<m.audio.value<<','<<g.stateMismatch<<','<<g.pcmMismatch<<','
               <<g.position<<','<<g.speed<<','<<g.rotation<<','<<g.eye<<','<<g.aim<<','
               <<percentile(m.intervals,.5)<<','<<percentile(m.intervals,.95)<<','
               <<percentile(m.work,.5)<<','<<percentile(m.work,.95)<<std::endl;
        run.test(m.valid && m.skipped==0 && m.renders==hz*seconds && m.ticks==length &&
                 m.edits==int(record.edits.size()) && g.exact() && m.fxFrames>0,
                 string(source)+" "+std::to_string(hz)+" Hz, ticks="+std::to_string(m.ticks)+
                 " mismatched state/PCM ticks="+std::to_string(g.stateMismatch)+"/"+std::to_string(g.pcmMismatch));
    };
    result("record",120,simulate(run,120,false,record,reference,true,false,&snapshots,nullptr));
    if(record.data.size()!=size_t(length)||!record.save(run.out/"reference.tape"))
        throw std::runtime_error("record/save failed");
    Tape tape;
    if(!tape.load(run.out/"reference.tape")) throw std::runtime_error("loading saved tape failed");
    bool edits=tape.edits.size()==record.edits.size();
    for(size_t i=0;edits&&i<tape.edits.size();++i) {
        edits=tape.edits[i].tick==record.edits[i].tick &&
              optionsText(tape.edits[i].settings)==optionsText(record.edits[i].settings);
    }
    run.test(edits && optionsText(tape.start)==optionsText(record.start) && tape.data==record.data,
             "saved Tape restores 1200 exact Commands and 4 setting snapshots");
    const auto& s=run.session;
    run.test(s.ord.fired>5 && s.jet.mode==JetMode::Cruise && !s.mapOpen && s.ord.flareCool>0 && !s.jet.pilot,
             "recorded actions cover live shots, mode, map, seat and flare");
    for(int hz:{30,60}) result("raw",hz,simulate(run,hz,false,tape,reference,false,false,nullptr,nullptr));
    for(int hz:{30,60,120}) result("fixed",hz,simulate(run,hz,false,tape,reference,false,true,nullptr,nullptr));
    auto noFx=tape;
    noFx.start.effects=false;
    for(auto& e:noFx.edits)e.settings.effects=false;
    const auto off=simulate(run,60,false,noFx,reference,false,true,nullptr,nullptr);
    run.test(off.valid&&off.ticks==length&&off.gap.exact(),"effects disabled leaves simulation and PCM unchanged");
    for(int hz:{30,60,120}) result("paced",hz,simulate(run,hz,true,tape,reference,false,true,nullptr,&frames));
    result("sleep",120,simulate(run,120,true,tape,reference,false,true,nullptr,&frames,true));
}

// Compare the projected host view with the unsnapped one. The original
// fractional tracking signal and every simulated coordinate must survive.
void rasterGrid(Run& run){
    auto& s=run.session;
    std::ofstream grid(run.out/"grid.csv");
    grid<<"craft,shake,height,samples,max_delta_px,feedback_residual_px,pose_delta,excluded_delta_px\n"<<std::setprecision(15);
    for(int craft=0;craft<4;++craft)for(bool shake:{false,true})for(int height:{720,800,1080,1440,2160}){
        Options o=run.pilot.opt;
        o.setAircraft(craft);o.enemyFire=false;o.craft[craft].shake=shake;
        o.craft[craft].follow=0.; // rigid option only. Inertia is evaluated in TestChase.
        s.reset(o);
        double shift=0.,feedback=0.,pose=0.,excluded=0.;
        int aligned=0,other=0;
        for(int n=0;n<600;++n){
            Command cmd;
            cmd.flight.pitch=n<80?1.:0.;
            cmd.flight.roll=n>=80&&n<160?-1.:0.;
            cmd.flight.boost=n<240;
            cmd.flight.view=n==320||n==400;
            cmd.flight.zoom=n==440;
            cmd.flight.look=n>=270&&n<310;
            s.step(cmd);
            if(n==176)s.lastDamage=s.ord.time;
            const auto raw=s.camera(.5),base=s.displayCamera(.5),view=s.displayCamera(.5,height);
            const auto distance=[&](double a,double b){return height*std::abs(a-b);};
            const double move=std::max(distance(view.offsetX,base.offsetX),distance(view.offsetY,base.offsetY));
            pose=std::max({pose,(view.pos-base.pos).length(),(view.bodyPos-base.bodyPos).length(),
                (view.aimOrigin-base.aimOrigin).length(),(view.aimDir-base.aimDir).length(),
                (view.rot.forward()-base.rot.forward()).length(),(view.rot.up()-base.rot.up()).length(),
                std::abs(view.vfov-base.vfov)});
            if(view.pilot||view.rear||s.jet.observing()||view.zoom!=0.){
                ++other;excluded=std::max(excluded,move);continue;
            }
            ++aligned;shift=std::max(shift,move);
            const double fx=height*(base.offsetX-raw.offsetX+raw.pulseX);
            const double fy=height*(base.offsetY-raw.offsetY+raw.pulseY);
            feedback=std::max({feedback,std::abs(std::remainder(height*view.offsetX-fx,1.)),
                               std::abs(std::remainder(height*view.offsetY-fy,1.))});
        }
        grid<<craft<<','<<shake<<','<<height<<','<<aligned<<','<<shift<<','<<feedback<<','<<pose<<','<<excluded<<'\n';
        run.test(aligned&&other&&shift<=.5+1.e-8&&feedback<1.e-8&&pose==0.&&excluded==0.,
                 "chase raster, feedback and aim craft="+std::to_string(craft)+" height="+std::to_string(height)+
                 " shake="+std::to_string(shake));
    }
}
} // namespace
int main(int argc,char** argv) {
    if(argc!=3) {
        std::cerr<<"TestSession <Content/Flight> <fresh output directory>\n";
        return 2;
    }
    try {
        Run run(argv[1],argv[2]);
        lessons(run);
        variants(run);
        resetAndFlight(run);
        world(run);
        combat(run);
        clockEdits(run);
        replay(run);
        rasterGrid(run);
        run.log(std::to_string(run.checks)+" checks, "+std::to_string(run.failures)+" failures");
        return run.failures==0?0:1;
    } catch(const std::exception& e) {
        std::cerr<<"FATAL  "<<e.what()<<"\n";
        return 2;
    }
}
