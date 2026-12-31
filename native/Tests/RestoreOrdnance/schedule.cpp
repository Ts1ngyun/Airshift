// Controlled flat and stepped field doubles for the scheduler cross-check.
// Main TestTraffic exercises the actual loaded UE terrain separately.
#include "Traffic.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

namespace air {
static bool stepped=false;
double Terrain::ground(double x,double) const {return stepped&&(x>=230||x<-120) ? 301. : 1.;}
double Terrain::floor(double x,double y) const {return ground(x,y);}
double Terrain::trace(Vec3,Vec3) const {return std::numeric_limits<double>::infinity();}
bool Terrain::insideBuilding(Vec3,double) const {return false;}
}

void replaySchedule(const air::Ordnance& loaded) {
    using namespace air;
    Options opt;
    opt.course=2;
    opt.seed=4;
    bool client;
    std::string label;
    int frames;
    if(!(std::cin>>label>>frames>>client>>opt.difficulty>>opt.aircraft>>opt.threats))
        throw std::runtime_error("bad schedule header");
    auto ord=loaded;
    ord.configure(client,true,false,opt.difficulty);
    ord.reset(173);
    ord.hp=100000; // let all scheduled waves run without a restart
    Terrain map;
    map.range={0.,0.,151.};
    map.aa={{230.,0.,5.},{-340.,0.,5.}};
    map.lasers.assign(3,Vec3{150,80,105});
    Jet player;
    player.cfg=opt.craft[opt.aircraft];
    player.pos=map.range;
    Traffic traffic;
    traffic.reset(map,opt,false,player.pos);
    const TerrainQuery world{[](double,double){return 1.;},{},{}};
    int score=0;
    for(int k=0;k<frames;++k) {
        char op;
        double yaw;
        CombatInput in;
        if(!(std::cin>>op>>in.pos.x>>in.pos.y>>in.pos.z>>yaw>>in.flare>>traffic.marked
             >>opt.wavePace>>opt.waveScale>>opt.lockStrength) || op!='T')
            throw std::runtime_error("bad schedule controls");
        for(int i=1;i<=9;++i)
            if(!(std::cin>>opt.waveSpeeds[i])) throw std::runtime_error("bad wave speeds");
        ord.configureThreats(0,opt.wavePace,opt.waveScale,opt.lockStrength,opt.waveSpeeds);
        in.craft=static_cast<Unit>(opt.aircraft);
        in.weapon=Weapon::None;
        in.hover=in.craft!=Unit::Jet;
        in.protectedStart=ord.time+dt<5.-1.e-9;
        player.vel=in.vel=(in.pos-player.pos)/dt;
        player.pos=in.pos;
        player.rot=in.rot=Quat::euler(yaw,0,0);
        traffic.step(map,opt,player,ord,in);
        ord.step(in,traffic.targets,world);
        for(const auto& e:ord.events) score=std::max(0,score+e.scoreDelta);
        const auto a=ord.alerts.empty()?Alert{}:ord.alerts.front();
        const auto crew=std::count_if(traffic.targets.begin(),traffic.targets.end(),
                                     [](const Target& t){return t.scenery;});
        const auto s=ord.shots.empty() ? Shot{} : ord.shots.back();
        std::cout<<label<<" "<<k<<" "<<ord.hp<<" "<<score<<" "<<ord.dodges<<" "<<ord.shields
                 <<" "<<traffic.wave<<" "<<traffic.activeType<<" "<<traffic.next<<" "<<ord.flareLeft
                 <<" "<<crew<<" "<<ord.alerts.size()<<" "<<int(a.stage)<<" "<<a.type<<" "<<a.progress
                 <<" "<<ord.shots.size()<<" "<<s.type<<" "<<s.pos.x<<" "<<s.pos.y<<" "<<s.pos.z
                 <<" "<<s.travel<<" "<<s.age<<"\n";
    }
}

void replayDuel(const air::Ordnance& loaded,const std::filesystem::path& data) {
    using namespace air;
    Options opt;
    opt.course=3;
    opt.seed=4;
    opt.aircraft=0;
    std::string label;
    int frames;
    if(!(std::cin>>label>>frames>>opt.opponent>>opt.rivalStyle>>opt.difficulty))
        throw std::runtime_error("bad duel header");
    auto ord=loaded;
    ord.configure(true,true,false,opt.difficulty);
    ord.reset(173);
    ord.hp=100000;
    Terrain map;
    map.duel={-1380.,0.,601.};
    map.opponent={1380.,0.,601.};
    Jet player;
    if(!player.load(data/"curves.dat")) throw std::runtime_error("curves.dat");
    player.cfg=opt.craft[opt.aircraft];
    player.reset(map.duel,{},90.);
    Traffic traffic;
    traffic.reset(map,opt,false,player.pos,&player);
    const TerrainQuery world{[](double,double){return 1.;},{},{}};
    int score=0;
    for(int k=0;k<frames;++k) {
        char op;
        bool kill;
        CombatInput in;
        if(!(std::cin>>op>>in.pos.x>>in.pos.y>>in.pos.z>>kill) || op!='V')
            throw std::runtime_error("bad duel controls");
        if(kill) traffic.targets.front().hp=0;
        in.craft=Unit::Jet;
        in.weapon=Weapon::None;
        in.protectedStart=ord.time+dt<5.-1.e-9;
        player.vel=in.vel=(in.pos-player.pos)/dt;
        player.pos=in.pos;
        traffic.step(map,opt,player,ord,in);
        ord.step(in,traffic.targets,world);
        for(const auto& e:ord.events) score=std::max(0,score+e.scoreDelta);
        const auto cue=ord.alerts.empty()?Alert{}:ord.alerts.front();
        const auto& t=traffic.targets.front();
        const auto effects=std::count_if(ord.shots.begin(),ord.shots.end(),[](const Shot& s){return s.duel;});
        std::cout<<label<<" "<<k<<" "<<ord.hp<<" "<<score<<" "<<ord.dodges<<" "<<ord.shields
                 <<" "<<traffic.wave<<" "<<traffic.activeType<<" "<<traffic.next<<" "<<traffic.duelShot
                 <<" "<<int(t.kind)<<" "<<t.hp;
        for(auto v:{t.pos,t.rot.forward(),t.rot.up()}) std::cout<<" "<<v.x<<" "<<v.y<<" "<<v.z;
        std::cout<<" "<<effects<<" "<<ord.shots.size()-effects
                 <<" "<<ord.alerts.size()<<" "<<int(cue.stage)<<" "<<cue.type<<" "<<cue.progress<<"\n";
    }
}

// Real generated flyby coordinates, fixture roads (only their count matters
// for reproducing the old distribute() random stream) and a 300 m step.
void replayActors(const air::Ordnance& loaded,const std::filesystem::path& data,bool flyby) {
    using namespace air;
    Options opt;
    opt.seed=4;
    opt.aircraft=0;
    opt.enemyFire=false;
    std::string label;
    int frames;
    if(!(std::cin>>label>>frames>>opt.course>>opt.difficulty>>opt.threats))
        throw std::runtime_error("bad patrol header");
    auto ord=loaded;
    ord.configure(true,true,false,opt.difficulty);
    ord.reset(173);
    Terrain map;
    stepped=true;
    if(flyby) {
        map.roads.assign(13,{{0,0,1},{100,0,1}});
        map.boards.resize(3);
        std::ifstream layout(data/"range.txt");
        std::string line;
        while(std::getline(layout,line)) {
            std::istringstream row(line);
            std::string kind;
            Vec3 p,d;
            if((row>>kind)&&kind=="flyby") {
                if(!(row>>p.x>>p.y>>d.x>>d.y)) throw std::runtime_error("range.txt flyby");
                map.flybys.push_back(p);
                map.swings.push_back(d);
            }
        }
        if(map.flybys.size()!=5) throw std::runtime_error("flyby count");
    }
    Jet player;
    player.pos=map.range={0.,0.,61.};
    Traffic traffic;
    traffic.reset(map,opt,false,player.pos,&player);
    const TerrainQuery world{[&](double x,double y){return map.floor(x,y);},{},{}};
    for(int k=0;k<frames;++k) {
        char op;
        int kill;
        CombatInput in;
        if(!(std::cin>>op>>in.pos.x>>in.pos.y>>in.pos.z>>kill>>opt.groundPace) || op!='X')
            throw std::runtime_error("bad patrol controls");
        ord.configureThreats(opt.groundPace,100,100,100,{});
        if(kill>=0) traffic.targets.at(kill).hp=0;
        in.craft=Unit::Jet;
        in.weapon=Weapon::None;
        player.pos=in.pos;
        traffic.step(map,opt,player,ord,in);
        ord.step(in,traffic.targets,world);
        std::cout<<label<<" "<<k;
        if(flyby) {
            for(int slot:{12,13,17,18,19}) {
                const auto& t=traffic.targets.at(slot);
                const auto v=t.rot.forward();
                std::cout<<" "<<t.hp<<" "<<t.pos.x<<" "<<t.pos.y<<" "<<t.pos.z<<" "<<v.x<<" "<<v.y;
            }
        } else {
            for(Unit kind:{Unit::Heavy,Unit::Jet}) {
                auto it=std::find_if(traffic.targets.begin(),traffic.targets.end(),
                                     [kind](const Target& t){return t.kind==kind;});
                if(it==traffic.targets.end()) {
                    std::cout<<" 0 0 0 0 0 0 0 0 0 0";
                } else {
                    std::cout<<" "<<it->hp;
                    for(auto v:{it->pos,it->rot.forward(),it->rot.up()}) std::cout<<" "<<v.x<<" "<<v.y<<" "<<v.z;
                }
            }
        }
        std::cout<<"\n";
    }
    stepped=false;
}
