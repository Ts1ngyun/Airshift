// Airshift | reproducible courses and live integration with Ordnance.
// Usage: TestTraffic [flight directory] [report directory]
#include "Traffic.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>

namespace {
using namespace air;
namespace fs=std::filesystem;
constexpr int bit(int type) {return 1<<(type-1);}
constexpr int pairMask=bit(3)|bit(5);
std::uint64_t checks=0;
void require(bool pass,const char* reason) {
    ++checks;
    if(!pass) throw std::runtime_error(reason);
}
double gap(Vec3 a,Vec3 b) {return std::hypot(a.x-b.x,a.y-b.y);}
struct Field {
    Terrain map;
    Jet jet;
    Traffic traffic;
    Ordnance ord;
    Options opt;
    CombatInput in;
    TerrainQuery query;
    explicit Field(const fs::path& source) {
        require(map.load(source)&&ord.load(source/"ordnance.dat")&&jet.load(source/"curves.dat"),"runtime data");
        query.floor=[&](double x,double y){return map.floor(x,y);};
        query.trace=[&](Vec3 a,Vec3 b){return map.trace(a,b);};
    }
    void begin(int course,int selection,int opponent=0,int difficulty=1,int lesson=0,int frame=2) {
        opt=Options{};
        opt.course=course;
        opt.aircraft=frame;
        opt.spawnHeight=180;
        opt.opponent=opponent;
        opt.threats=selection;
        opt.difficulty=difficulty;
        opt.lesson=lesson;
        const bool duel=course==3||(course==4&&lesson>=6);
        if(duel) opt.spawnHeight=600;
        const bool training=course==1||course==2||(course==4&&(lesson==4||lesson==5));
        const Vec3 p=duel?map.duel:training?map.range:opt.aircraft?map.rotor:map.jet;
        jet.cfg=opt.craft[opt.aircraft];
        jet.reset({p.x,p.y,map.floor(p.x,p.y)+opt.spawnHeight});
        ord.reset(opt.seed);
        // The stationary telemetry target must survive an entire multi-wave
        // exercise. Player lethality has separate tests in TestOrdnance.
        ord.hp=100000.;
        traffic.reset(map,opt);
        in={};
    }
    void tick(bool flare=false) {
        in.craft=static_cast<Unit>(opt.aircraft);
        in.pos=jet.pos;in.vel=jet.vel;in.rot=jet.rot;
        in.protectedStart=ord.time+dt<5.-1.e-9;
        in.flare=flare;
        traffic.step(map,opt,jet,ord,in);
        ord.step(in,traffic.targets,query);
    }
    Target& find(int id) {
        for(auto& t:traffic.targets) if(t.id==id) return t;
        throw std::runtime_error("source id missing");
    }
    std::vector<Target> units(Unit kind) const {
        std::vector<Target> result;
        for(const auto& t:traffic.targets) if(t.kind==kind) result.push_back(t);
        return result;
    }
    bool airborne(int type) const {
        return std::any_of(ord.shots.begin(),ord.shots.end(),[&](const Shot& shot){return shot.enemy&&shot.type==type;});
    }
    bool alerted(int type) const {
        return std::any_of(ord.alerts.begin(),ord.alerts.end(),[&](const Alert& a){return a.type==type;});
    }
};

void placements(Field& f,const fs::path& folder) {
    f.begin(2,pairMask);
    int pair=0,radar=0;
    double minimum=1.e9,furthest=0;
    for(int i=0;i<2048;++i) {
        f.opt.seed=std::uint32_t(i);
        f.traffic.reset(f.map,f.opt);
        const auto aa=f.units(Unit::AA);
        require(aa.size()==2,"AA count");
        const double separation=gap(aa[0].pos,aa[1].pos);
        const double near=gap(aa[0].pos,f.jet.pos);
        require(separation>500&&near<360,"AA spawn spacing");
        minimum=std::min(minimum,separation);furthest=std::max(furthest,near);
        for(const auto& a:aa) {
            require(a.secondary==3||a.secondary==5,"secondary card");
            require(!f.map.insideBuilding(a.pos)&&a.hp==100,"blocked AA");
            if(a.secondary==3) ++pair;else ++radar;
        }
    }
    const double ratio=double(pair)/(pair+radar);
    require(ratio>.72&&ratio<.78,"AA probability distribution");
    std::cout<<"2048 seeds: AA paired="<<pair<<" radar="<<radar<<" ("<<ratio*100
             <<"% paired), minimum gap "<<minimum<<" m, max first distance "<<furthest<<" m\n";
    for(const int type:{3,5}) {
        f.begin(2,bit(type));
        for(const auto& a:f.units(Unit::AA)) require(a.secondary==type,"single AA choice");
    }
    f.begin(2,1023);
    std::ofstream csv(folder/"initial.csv");
    csv<<"id,kind,name,x_m,y_m,z_m,agl_m,hp,secondary\n"<<std::fixed<<std::setprecision(6);
    require(f.traffic.targets.size()==33&&f.units(Unit::Laser).size()==6,"mixed population");
    for(const auto& t:f.traffic.targets) {
        require(t.id>0&&t.hp>0&&t.pos.valid()&&!f.map.insideBuilding(t.pos),"initial actor");
        const double h=t.pos.z-f.map.floor(t.pos.x,t.pos.y);
        if(t.kind==Unit::AA) require(std::abs(h-4.)<1.e-8,"AA elevation");
        else if(t.kind==Unit::Laser) require(std::abs(h-1.55)<1.e-8,"designator elevation");
        else if(!isAirUnit(t.kind)) require(std::abs(h-2.45)<1.e-8,"vehicle elevation");
        csv<<t.id<<','<<int(t.kind)<<','<<unitName(t.kind)<<','<<t.pos.x<<','<<t.pos.y<<','<<t.pos.z<<','
           <<h<<','<<t.hp<<','<<t.secondary<<'\n';
    }
    require(csv.good(),"write initial population");
}

void movement(Field& f,const fs::path& folder) {
    f.begin(0,1023);
    const auto lead=f.traffic.targets.front();
    require(f.traffic.targets.size()==23&&f.units(Unit::AA).empty(),"mode 0 must not initialize stage.js");
    require((lead.pos-f.map.calibration).length()<1.e-7,"lead ignores map calibration");
    const auto boards=f.units(Unit::Dummy);
    require(boards.size()==f.map.boards.size(),"static board count");
    for(std::size_t i=0;i<boards.size();++i)
        require((boards[i].pos-f.map.boards[i]).length()<1.e-7,"board placement disagrees with layout");
    constexpr unsigned slots[]{12,13,17,18,19};
    // flight.js routes (x,z,dx,dz) become (-z,x,-dz,dx).
    constexpr Vec3 centres[]{{-15,75,0},{400,-175,0},{475,846,0},{1105,-368,0},{159,0,0}};
    constexpr Vec3 wings[]{{0,75,0},{0,180,0},{-446,0,0},{0,290,0},{0,90,0}};
    constexpr double bands[]{200,410,600,450,200};
    require(f.map.flybys.size()==5&&f.map.swings.size()==5,"flyby paths");
    for(std::size_t i=0;i<5;++i) {
        const auto& target=f.traffic.targets.at(slots[i]);
        require(gap(f.map.flybys[i],centres[i])==0&&gap(f.map.swings[i],wings[i])==0,"ASUE route transform");
        for(int n=-1000;n<=1000;++n) {
            auto point=centres[i]+wings[i]*(n/1000.);
            point.z=f.map.floor(point.x,point.y)+bands[i];
            require(point.valid()&&std::abs(point.x)<f.map.extentX&&std::abs(point.y)<f.map.extentY&&
                    !f.map.insideBuilding(point),"flyby path out of bounds");
        }
        auto deviation=target.pos-f.map.flybys[i];
        deviation.z=0;
        const auto axis=f.map.swings[i];
        require(isAirUnit(target.kind)&&cross(deviation,axis).length()<1.e-6&&deviation.length()<=axis.length(),
                "air unit off assigned route");
    }
    f.find(2).hp=43.25;
    std::ofstream log(folder/"movement.csv");
    log<<"tick,id,kind,x_m,y_m,z_m,speed_mps,hp\n"<<std::fixed<<std::setprecision(6);
    std::set<int> moving,stopped;
    double peak=0;
    for(int k=1;k<=120*20;++k) {
        f.tick();
        require(f.in.threats.empty()&&f.ord.shots.empty()&&f.ord.alerts.empty(),"free range must be quiet");
        require(f.find(2).hp==43.25,"step replaced damage");
        require((lead.pos-f.find(lead.id).pos).length()==0,"calibration car moved too soon");
        require(f.units(Unit::AA).empty(),"mode 0 unexpectedly acquired an AA actor");
        for(const auto& t:f.traffic.targets) {
            require(t.vel.valid()&&t.pos.valid()&&std::abs(t.rot.length2()-1.)<1.e-8,"actor pose");
            require(!f.map.insideBuilding(t.pos),"actor clipping");
            if(!isAirUnit(t.kind)&&t.kind!=Unit::AA&&t.kind!=Unit::Dummy) {
                const auto v=std::hypot(t.vel.x,t.vel.y);
                peak=std::max(peak,v);
                if(v>1.) moving.insert(t.id);
                if(v<.01&&moving.contains(t.id)) stopped.insert(t.id);
                const double lift=t.pos.z-f.map.floor(t.pos.x,t.pos.y);
                require(std::abs(lift-2.45)<1.e-8,"moving car left road surface");
            }
            if(k%120==0) log<<k<<','<<t.id<<','<<int(t.kind)<<','<<t.pos.x<<','<<t.pos.y<<','<<t.pos.z<<','
                            <<t.vel.length()<<','<<t.hp<<'\n';
        }
    }
    require(peak<31.&&moving.size()==14&&stopped.size()==14,"patrol speed/stops");
    require(log.good(),"write movement");
    std::cout<<"23 authored range slots: 14 moving vehicles before first kill, all stopped; peak "<<peak<<" m/s\n";
    f.find(lead.id).hp=0;
    for(int k=1;k<=2400;++k) {
        f.tick();
        if(k<900) require(f.find(lead.id).hp==0,"range respawn early");
        if(k==900) {
            const auto& t=f.traffic.targets.front();
            require(t.id!=lead.id&&t.hp==100,"range replacement identity");
        }
    }
    require((f.traffic.targets.front().pos-lead.pos).length()>1,"replacement calibration car did not move");
    f.begin(2,0);
    const auto aa=f.units(Unit::AA);
    require(aa.size()==2,"custom stage AA population");
    for(int k=1;k<=2400;++k) {
        f.tick();
        require((f.find(aa[0].id).pos-aa[0].pos).length()==0&&(f.find(aa[1].id).pos-aa[1].pos).length()==0,"AA moved");
    }
    f.find(aa[0].id).hp=0;
    for(int k=1;k<=2400;++k) {
        f.tick();
        if(k<2400) require(f.find(aa[0].id).hp==0,"AA respawn early");
    }
    for(const auto& a:f.units(Unit::AA)) {
        if(a.id==aa[1].id) continue;
        require(a.id!=aa[0].id&&a.hp==100&&gap(a.pos,aa[1].pos)>500&&gap(a.pos,aa[0].pos)>100&&
                gap(a.pos,f.jet.pos)>=600,"AA replacement spacing");
    }
    f.begin(2,bit(10));
    const auto marker=f.units(Unit::Laser).front().id;
    f.find(marker).hp=0;
    const auto car=f.traffic.targets.front();
    for(int k=1;k<=3000;++k) {
        f.tick();
        if(k<=600) require((f.find(car.id).pos-car.pos).length()==0,"custom calibration interval");
    }
    require(f.find(marker).hp==0,"laser respawned");
    const auto survivor=f.units(Unit::Laser).back().id;
    f.find(survivor).hp=9;
    f.opt.threats=0;f.tick();
    require(f.find(survivor).hp==0,"inactive marker still targetable");
    f.opt.threats=bit(10);f.tick();
    require(f.find(marker).hp==0&&f.find(survivor).hp==9,"card edit restored lost health");
    require((f.find(car.id).pos-car.pos).length()>1,"custom calibration car stopped indefinitely");
    std::cout<<"Respawn intervals: road 7.5 s, AA 20 s, laser remains down; custom lead holds 5 s\n";
}


void originalOptions(Field& f) {
    f.begin(2,bit(9));
    f.opt.startRange=300;
    f.ord.configure(true,true,true,1);
    f.traffic.reset(f.map,f.opt,true,f.jet.pos,&f.jet);
    const auto first=f.traffic.targets;
    require(first[0].hp==40&&first[1].hp==30&&first[2].hp==100&&first[12].hp==50&&first[14].hp==40,
            "classic target classes");
    require(f.units(Unit::Heavy).back().hp==100,"live patrol should not get training health");
    f.ord.configureThreats(0,100,100,100,{});
    f.opt.enemyFire=false;
    for(int i=0;i<1200;++i) {
        f.tick();
        for(int slot=0;slot<23;++slot) {
            const auto& t=f.traffic.targets[slot];
            require((t.pos-first[slot].pos).length()<1.e-7,"groundPace zero moved a mark");
            require((t.rot.forward()-first[slot].rot.forward()).length()<1.e-7,"groundPace zero rotated a mark");
        }
    }
    require(gap(f.units(Unit::Heavy).back().pos,first[first.size()-2].pos)>1,"live patrol clock frozen");
    f.ord.configureThreats(180,100,100,100,{});
    for(int i=0;i<1200;++i) f.tick();
    require((f.traffic.targets[0].pos-first[0].pos).length()==0,"startRange released the calibration vehicle");
    require(gap(f.traffic.targets[12].pos,first[12].pos)>1,"groundPace did not resume");
    f.ord.configureThreats(100,100,100,100,{});
    f.ord.configure(true,true,false,1);

    f.begin(3,0,3,1,0,0);
    for(Unit next:{Unit::Heavy,Unit::Scout,Unit::Jet}) {
        const auto id=f.traffic.targets[0].id;
        f.traffic.targets[0].hp=0;
        for(int n=1;n<=360;++n) {
            f.tick();
            if(n<360) require(f.traffic.targets[0].id==id&&f.traffic.targets[0].hp==0,"early cycle");
        }
        require(f.traffic.targets[0].kind==next&&f.traffic.targets[0].id!=id,"duel fleet rotation");
    }
    std::cout<<"Five ASUE flyby spans, classic HP, groundPace, startRange and cycle verified\n";
}

void jetEntry(Field& f,const fs::path& folder) {
    // Fly the unmodified range spawn at trim speed. No synthetic shot injection
    // and no reduced-altitude override; only the damage limit is lifted.
    std::ofstream log(folder/"moving-jet.csv");
    log<<"tick,time_s,x_m,y_m,agl_m,wire,stinger,wire_cue,stinger_cue\n"<<std::fixed<<std::setprecision(6);
    f.begin(1,bit(1)|bit(7),0,1,0,0);
    f.opt.spawnHeight=0;
    f.jet.reset(f.map.range,Quat::euler(f.map.rangeYaw,0,0));
    f.traffic.reset(f.map,f.opt);
    int wire=0,stinger=0,overlap=0,wireCues=0;
    for(int k=1;k<=1920;++k) {
        f.jet.step({});
        f.tick();
        const bool a=f.airborne(7),b=f.airborne(1),c=f.alerted(1);
        const auto p=f.jet.pos;
        const double agl=p.z-f.map.floor(p.x,p.y);
        require(agl>30&&!f.map.insideBuilding(p),"invalid mixed jet pass");
        if(f.alerted(7)) {
            require(a,"wire warning before launch or after retirement");
            ++wireCues;
        }
        if(a) ++wire;
        if(b) ++stinger;
        if(a&&b&&c) ++overlap;
        if(k%6==0) log<<k<<','<<k*dt<<','<<p.x<<','<<p.y<<','<<agl<<','<<a<<','<<b
                      <<','<<f.alerted(7)<<','<<c<<'\n';
    }
    std::cout<<"Trim F-45A from range spawn: wire "<<wire<<" / incoming "<<wireCues
             <<", Stinger "<<stinger<<" / overlap "<<overlap<<" ticks\n";
    require(log.good() && wire>0 && wireCues==0 && stinger>0,"both cards must launch on the single exercise clock");
}

void exercise(Field& f,const fs::path& folder) {
    std::ofstream log(folder/"waves.csv");
    log<<"mask,card,requested,launches,alert_ticks,first_order_s,first_launch_s\n"<<std::fixed<<std::setprecision(6);
    for(int test=1;test<=12;++test) {
        const int bits=test<=10?bit(test):test==11?bit(1)|bit(7):1023;
        f.begin(2,bits);
        std::array<int,11> orders{},launches{},alerts{};
        std::array<double,11> orderAt{},launchAt{};
        std::vector<int> released;
        for(int tick=1;tick<=10800;++tick) {
            f.tick();
            int queued=0;
            for(auto& q:f.in.threats) {
                require(q.type>=1&&q.type<=10&&(f.in.allowedTypes&bit(q.type)),"unexpected request");
                const bool dynamic=q.type==1||q.type==2||q.type==4||q.type==6||q.type==7;
                require((q.source==0)==dynamic,"dynamic source became a target");
                const auto pos=q.source ? f.find(q.source).pos : q.pos;
                require(!f.map.insideBuilding(pos),"source inside building");
                require(f.map.trace(pos,f.jet.pos)>=(pos-f.jet.pos).length()-1.e-8,"occluded cue");
                if(q.type!=10) {
                    ++queued;
                    require(q.wave>=0,"wave attribution");
                }
                if(q.type==2||q.type==4) require(q.designator>0&&f.find(q.designator).kind==Unit::Laser,"missing laser");
                if(q.type==1||q.type==2||q.type==3||q.type==4||q.type==9||q.type==10)
                    require(tick>=600,"opened a lock during protection");
                if(!orders[q.type]++) orderAt[q.type]=tick*dt;
            }
            require(queued<=1,"second independent wave clock");
            for(const auto& t:f.traffic.targets) if(t.kind==Unit::Infantry)
                require(t.scenery,"opening crew must not absorb a round");
            for(const auto& e:f.ord.events) if(e.kind==EventKind::Launch&&e.enemy) {
                int card=0;
                for(int type=1;type<=9;++type) if(e.weapon==threatWeapon(type,e.owner)) card=type;
                require(card&&(bits&bit(card)),"fired unselected card");
                if(!e.member) released.push_back(card);
                if(!launches[card]++) launchAt[card]=tick*dt;
            }
            for(const auto& cue:f.ord.alerts) {
                require(cue.type!=6,"direct AT4 raised a cue");
                require(cue.type!=7,"foot wire must be silent");
                require(cue.type>0&&cue.type<=10&&(f.in.allowedTypes&bit(cue.type)),"wrong cue");
                ++alerts[cue.type];
            }
        }
        for(int type=1;type<=10;++type) {
            if(orders[type]||alerts[type]||(bits&bit(type))) log<<bits<<','<<type<<','<<orders[type]<<','
                <<launches[type]<<','<<alerts[type]<<','<<orderAt[type]<<','<<launchAt[type]<<'\n';
        }
        if(test<=9) {
            require(orders[test]>0&&launches[test]>0,"isolated card never launched");
            const double firstDelay=launchAt[test]-orderAt[test]+dt;
            require(std::abs(firstDelay-f.ord.spec(threatWeapon(test)).wait)<=dt+1.e-7,"card countdown changed");
            if(test==3) require(launches[test]%2==0,"unpaired AA launch");
            if(test==6) require(!alerts[6],"silent card visible");
            if(test==7) require(!alerts[7],"wire post-launch false warning");
        } else if(test==10) require(alerts[10]>0&&f.traffic.wave==0,"standalone laser emitted a shot");
        else if(test==11) {
            require(released.size()>10 && !alerts[7] && alerts[1]>0,"mixed rotation stalled");
            for(std::size_t k=0;k<released.size();++k)
                require(released[k]==(k%2 ? 7 : 1),"single-clock cyclic order");
            std::cout<<"Stinger + foot wire: "<<released.size()<<" alternating releases\n";
        } else require(f.traffic.wave>7&&orders[1]&&orders[2]&&orders[7]&&orders[10],"mixed rotation stalled");
    }
    require(log.good(),"write exercise log");
    for(int mode:{1,2}) {
        f.begin(mode,0);
        for(int k=0;k<1200;++k) {
            f.tick();
            require(f.in.threats.empty()&&f.ord.alerts.empty()&&f.ord.shots.empty(),"all-off not quiet");
        }
        f.opt.threats=bit(7);
        for(int k=0;k<620;++k) f.tick();
        require(f.airborne(7),"live card selection did not start");
        f.opt.threats=0;
        f.tick();
        require(f.airborne(7),"switch removed released shot");
        f.opt.threats=bit(1);
        for(int k=0;k<700&&!f.alerted(1);++k) f.tick();
        require(f.alerted(1),"changed card not picked up");
        f.opt.enemyFire=false;
        for(int k=0;k<240;++k) {
            f.tick();
            require(!f.airborne(1)&&!f.alerted(1)&&f.in.threats.empty(),"master off failed to drop pending cue");
        }
    }
    std::cout<<"Cards 1..10, mixed rotation, all-off, live cancellation and released projectiles verified\n";
}

void gunsAndLinks(Field& f) {
    f.begin(0,1023);
    f.opt.gunsAA=f.opt.gunsRoad=true;
    for(int tick=0;tick<900;++tick) {
        f.tick();
        require(!f.in.aaFire && !f.in.roadFire && f.ord.shots.empty(),"mode 0 fired stage weapons");
    }
    for(int bits=1;bits<=3;++bits) {
        f.begin(2,0);
        // The custom start is on a different road than mode 0. Exercise
        // both gun classes from inside the 30-degree road sector here.
        f.jet.pos.z=f.map.floor(f.jet.pos.x,f.jet.pos.y)+90.;
        f.opt.gunsAA=(bits&1)!=0;
        f.opt.gunsRoad=(bits&2)!=0;
        f.opt.accuracy=0;
        int aa=0,road=0;
        for(int tick=1;tick<=5400;++tick) {
            f.tick();
            require(f.in.threats.empty(),"custom range missile queued");
            // stage.js subtracts dt until <=0 (3.9 - 468*dt accumulated
            // as doubles is still +1.13e-14; the first road tick is 469).
            require(f.in.aaFire==(tick>=540&&f.opt.gunsAA)&&f.in.roadFire==(tick>=469&&f.opt.gunsRoad),"gun gate");
            require(f.in.aaAccuracy==0,"AA accuracy not forwarded");
            for(const auto& e:f.ord.events) if(e.kind==EventKind::Launch&&e.enemy) {
                const auto& t=f.find(e.source);
                const auto d=f.jet.pos-t.pos;
                const bool airDefense=t.kind==Unit::AA;
                const auto angle=std::atan2(d.z,std::hypot(d.x,d.y))/rad;
                require(angle<=(airDefense?80.:30.)+.0001,"gun elevation limit");
                require(airDefense||d.length()<=400.+1.e-6,"ordinary ground gun reach");
                if(airDefense) ++aa;else ++road;
            }
        }
        std::cout<<"Stage switches "<<bits<<" AA "<<aa<<" road "<<road<<"\n";
        require((aa>0)==f.opt.gunsAA&&(road>0)==f.opt.gunsRoad,"ground switch is not independent");
    }
    for(int frame:{0,1,2,3}) {
        f.begin(2,bit(10),0,1,0,frame);
        const auto marker=f.units(Unit::Laser).front();
        f.jet.pos=marker.pos+Vec3{0,0,28.45};
        for(int n=0;n<=610;++n) f.tick();
        require(f.alerted(10)==(frame==3),"30 m boundary");
        f.jet.pos.z+=100;
        f.tick();
        require(f.alerted(10),"laser link failed above 30 m");
        f.jet.pos.z-=102;
        f.tick();
        require(f.alerted(10),"existing link broke during descent");
        f.tick(true);
        require(!f.alerted(10)&&f.ord.flareLeft>0,"flare failed to clear laser");
        f.jet.pos.z+=128;
        for(int n=0;n<120;++n) {
            f.tick();
            require(!f.alerted(10)&&f.in.threats.empty(),"laser returned during protection");
        }
    }
    std::array<double,2> interval{};
    for(int fast=0;fast<=1;++fast) {
        f.begin(1,bit(7));
        f.traffic.marked=fast!=0;
        double order=0,first=0,delay=0;
        for(int i=0;i<1800;++i) {
            f.tick();
            if(!f.in.threats.empty()) {
                order=f.ord.time;
                delay=f.in.threats.front().delay;
                require(delay>=.9-1.e-9&&delay<=.9+dt+1.e-9,"quiet-time scaling compressed launch lead");
            }
            for(const auto& event:f.ord.events) if(event.kind==EventKind::Launch) {
                const double end=order+dt*(std::ceil((delay-1.e-9)/dt)-1.);
                require(std::abs(f.ord.time-end)<1.e-7,"mark changed pre-launch countdown");
                if(!first) first=f.ord.time;
                else interval[fast]=f.ord.time-first;
            }
            if(interval[fast]>0) break;
        }
        require(interval[fast]>0,"missing second wave");
    }
    require(interval[1]<interval[0]&&std::abs(interval[0]-6.1)<dt,"high threat cadence");
    std::cout<<"AA and road switches independent, gun sector checks, four-frame laser/flare protection\n"
             <<"Normal/marked foot-wire launch intervals "<<interval[0]<<"/"<<interval[1]<<" s; both countdowns 0.9 s\n";
}


void rivals(Field& f,const fs::path& folder) {
    std::ofstream csv(folder/"duels.csv");
    csv<<"opponent,level,min_gap_m,peak_speed_mps,peak_nose_z,gun_launches,missile_launches,"
           "clearance_clamps,peak_clearance_speed_mps\n"<<std::fixed<<std::setprecision(6);
    for(int run=0;run<4;++run) {
        const int opponent=run%3,level=run==3?2:1;
        f.begin(3,1023,opponent,level,0,0);
        // Exercise the historic five-kilometre duel tapes here. The active
        // pilot, merge distance and moving rack have a separate replay test.
        f.opt.legacyFlight=true;f.traffic.reset(f.map,f.opt);
        f.opt.rivalStyle=run==3?2:1;
        const auto first=f.traffic.targets.at(0);
        require(f.traffic.targets.size()==1&&first.kind==static_cast<Unit>(opponent)&&first.useHull,"opponent selection");
        require(first.pos.x==f.map.opponent.x&&first.pos.y==f.map.opponent.y&&first.rot.forward().x<-.999&&
            f.jet.rot.forward().x>.999,"opposed entry");
        double nearest=1.e8,peak=0,up=0,clearancePeak=0;
        int guns=0,missiles=0,clearanceClamps=0;
        for(int k=0;k<9600;++k) {
            f.jet.pos.x=std::min(650.,f.map.duel.x+k*dt*90.);
            f.jet.pos.z=f.map.floor(f.jet.pos.x,f.jet.pos.y)+600;
            f.tick();
            const auto& target=f.traffic.targets.front();
            require(target.id==first.id&&target.pos.valid()&&target.vel.valid(),"rival continuity");
            require(std::abs(target.pos.x)<=f.map.extentX&&std::abs(target.pos.y)<=f.map.extentY,"rival left region");
            require(target.pos.z>=f.map.floor(target.pos.x,target.pos.y)+115-1.e-7&&
                    !f.map.insideBuilding(target.pos),"rival ground clearance");
            nearest=std::min(nearest,gap(target.pos,f.jet.pos));
            // duel.js:103 explicitly allows the 115 m floor to override
            // the 36 m/s vertical cap. High ground in this map can force it.
            if(target.vel.z>36.+1.e-7&&f.opt.rivalStyle!=2) {
                require(std::abs(target.pos.z-f.map.floor(target.pos.x,target.pos.y)-115.)<1.e-7,
                        "vertical discontinuity outside duel.js floor branch");
                require(std::hypot(target.vel.x,target.vel.y)<(opponent==0?148:99),"rival horizontal snap");
                clearancePeak=std::max(clearancePeak,target.vel.length());
                ++clearanceClamps;
            } else peak=std::max(peak,target.vel.length());
            up=std::max(up,std::abs(target.rot.forward().z));
            for(const auto& e:f.ord.events) if(e.kind==EventKind::Launch&&e.enemy) {
                require(e.source==first.id,"rival fire attribution");
                if(e.weapon==Weapon::AirMissile||e.weapon==Weapon::JetRadar||e.weapon==Weapon::JetAir) ++missiles;
                else ++guns;
            }
        }
        require(nearest<360&&guns>0,"pass or gun beat missing");
        require(peak<(opponent==0?148:99),"rival snapped to terrain");
        require((missiles>0)==(opponent!=1),"rival armament");
        if(level==2) require(up>.96,"expert did not perform loop");
        csv<<unitName(first.kind)<<','<<level<<','<<nearest<<','<<peak<<','<<up<<','<<guns<<','<<missiles
           <<','<<clearanceClamps<<','<<clearancePeak<<'\n';
        f.traffic.targets.front().hp=0;
        for(int i=1;i<=360;++i) {
            f.tick();
            if(i<360) require(f.traffic.targets.front().hp==0,"rival respawned early");
        }
        const auto respawn=f.traffic.targets.front();
        require(respawn.id!=first.id&&respawn.hp==100&&respawn.pos.x<0,"rival did not re-enter from opposite side");
    }
    require(csv.good(),"write duel report");
    f.begin(3,1023);
    f.opt.enemyFire=false;
    for(int n=0;n<1800;++n) {
        f.tick();
        require(!f.in.duelFire&&f.in.threats.empty()&&f.ord.shots.empty(),"opponent fire disabled");
    }
    for(int lesson=4;lesson<=7;++lesson) {
        f.begin(4,0,0,1,lesson);
        int count=0;
        for(int i=0;i<1200;++i) {f.tick();count+=int(f.in.threats.size());}
        require((count>0)==(lesson==5),"lesson card");
        require((f.traffic.targets.size()==1)==(lesson>=6),"lesson opponent");
    }
    std::cout<<"Three opponent selections, opposed entry, 3 s replacement, expert loop and lessons 4..7 verified\n";
}

void repeatability(Field& f,const fs::path& folder) {
    std::ofstream csv(folder/"schedules.csv");
    csv<<"hz,ticks,waves,launches,traffic_signature\n";
    std::vector<std::uint64_t> samples;
    for(int hz:{30,60,120,144}) {
        f.begin(2,1023);
        f.opt.gunsAA=true;f.opt.gunsRoad=true;
        f.opt.quality=hz==30?0:2;
        f.opt.showTypes=hz!=60;
        f.opt.effects=hz!=120;
        int remainder=0,tick=0,fired=0;
        std::uint64_t signature=14695981039346656037ull;
        auto feed=[&](double value){signature=(signature^std::bit_cast<std::uint64_t>(value))*1099511628211ull;};
        auto vec=[&](Vec3 p){feed(p.x);feed(p.y);feed(p.z);};
        for(int frame=0;frame<hz*24;++frame) {
            remainder+=120;
            while(remainder>=hz) {
                remainder-=hz;
                f.jet.pos.x=-355.+190*std::sin(tick*dt*.32);
                f.jet.pos.y=132*std::sin(tick*dt*.15);
                f.jet.pos.z=f.map.floor(f.jet.pos.x,f.jet.pos.y)+160;
                f.traffic.marked=tick>1320&&tick<2220;
                f.tick(tick==1920);
                feed(f.traffic.wave);feed(f.traffic.next);feed(f.ord.hp);
                for(const auto& t:f.traffic.targets) {
                    feed(t.id);feed(int(t.kind));vec(t.pos);vec(t.vel);vec(t.rot.forward());feed(t.hp);
                }
                for(const auto& s:f.ord.shots) {feed(s.id);feed(int(s.weapon));vec(s.pos);vec(s.dir);}
                for(const auto& e:f.ord.events) if(e.kind==EventKind::Launch) ++fired;
                if(hz==30) samples.push_back(signature);
                else require(signature==samples.at(tick),"frame schedule changed simulation");
                ++tick;
            }
        }
        require(tick==2880&&fired>2,"schedule length");
        csv<<hz<<','<<tick<<','<<f.traffic.wave<<','<<fired<<','<<std::hex<<signature<<std::dec<<'\n';
    }
    require(csv.good(),"write schedules");
    std::cout<<"2880 identical ticks at 30, 60, 120 and 144 Hz with display toggles\n";
}
} // namespace

int main(int argc,char** argv) {
    try {
        const fs::path src=argc>1?argv[1]:"AirshiftUE/Content/Flight";
        const fs::path out=argc>2?argv[2]:"AirshiftUE/Reports/traffic";
        fs::create_directories(out);
        std::cout<<std::fixed<<std::setprecision(6);
        Field field(src);
        placements(field,out);
        movement(field,out);
        originalOptions(field);
        jetEntry(field,out);
        exercise(field,out);
        gunsAndLinks(field);
        rivals(field,out);
        repeatability(field,out);
        std::cout<<"PASS Traffic (C++20 simulation and live Ordnance): "<<checks<<" assertion evaluations\n";
    } catch(const std::exception& e) {
        std::cerr<<"FAIL Traffic: "<<e.what()<<'\n';
        return 1;
    }
    return 0;
}
