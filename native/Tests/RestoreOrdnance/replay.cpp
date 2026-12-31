// Read only scenario controls produced by oracle.mjs. No reference result
// columns enter the native program. Run compare.py to build in a new folder.
#include "Ordnance.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace air;
Vec3 vectorIn() {
    Vec3 v;
    if(!(std::cin>>v.x>>v.y>>v.z)) throw std::runtime_error("bad vector");
    return v;
}
void emit(Vec3 v) { std::cout<<" "<<v.x<<" "<<v.y<<" "<<v.z; }
struct Trial {
    std::string name;
    int frame=0,source=0,card=0,score=0;
    Ordnance ord;
    CombatInput in;
    std::vector<Target> targets;
    WeaponFeelSet feel{};

    void begin(const Ordnance& loaded) {
        bool d210,d212,classic,defense;
        int level,range,drop,travel;
        double delay,pace;
        if(!(std::cin>>name>>d210>>d212>>classic>>level>>range>>drop>>travel>>defense>>
             frame>>source>>card>>delay>>pace)) throw std::runtime_error("bad case");
        const auto origin=vectorIn();
        ord=loaded;
        feel={};
        ord.configure(d210,d212,classic,level,range,drop,travel,defense);
        ord.reset(173);
        if(!(std::cin>>ord.hp)) throw std::runtime_error("bad initial health");
        in={};
        targets.clear();
        score=0;
        in.craft=static_cast<Unit>(frame);
        in.weapon=Weapon::None;
        in.hover=in.craft!=Unit::Jet;
        const Unit kind=static_cast<Unit>(source);
        if(kind!=Unit::Infantry) targets.push_back({1,kind,origin});
        if(name[0]=='W') {
            const int id=kind==Unit::Infantry?0:1;
            const bool linked=card==2 || card==4;
            if(linked) {
                targets.push_back({2,Unit::Laser,{150,80,105}});
                in.threats.push_back({10,{},2,Unit::Laser});
            }
            in.threats.push_back({card,origin,id,kind,delay,linked ? 2 : 0,pace,0});
        }
        if(name[0]=='G') {
            in.aaFire=kind==Unit::AA;
            in.roadFire=!in.aaFire;
            in.aaAccuracy=55;
        }
        if(name[0]=='D') {
            in.duelFire=true;
            in.duelTarget=1;
            in.duelInterval=level==0 ? 4.8 : level==1 ? 3.8 : 3.;
        }
    }
    void configureFeel() {
        int id;
        if(!(std::cin>>id)) throw std::runtime_error("bad weapon id");
        auto& d=feel.at(id);
        if(!(std::cin>>d.speed>>d.drop>>d.rate>>d.reload>>d.cooling>>d.lockAngle>>d.lockDistance))
            throw std::runtime_error("bad weapon settings");
        ord.configureFeel(feel);
    }
    void advance() {
        int tick,w;
        if(!(std::cin>>tick>>w>>in.fire>>in.rear>>in.flare>>in.repair>>in.boost))
            throw std::runtime_error("bad input");
        in.weapon=static_cast<Weapon>(w);
        in.pos=vectorIn();
        if(name.starts_with("P-supply-")) {
            in.station=0;
            for(int i=0;i<2;++i) {
                auto d=in.pos-Vec3{400.*i,0.,45.};
                if(ord.enhanced() ? std::max({std::abs(d.x),std::abs(d.y),std::abs(d.z)})<=ord.rules().stationHalf
                                  : d.length2()<=105.*105.) in.station=i+1;
            }
            in.resupply=in.station>0;
        }
        in.vel=vectorIn();
        const auto angles=vectorIn();
        in.rot=Quat::euler(angles.x,angles.y,angles.z);
        in.customAim=true;
        in.muzzle=vectorIn();
        in.aimOrigin=vectorIn();
        in.aimDir=vectorIn();
        const auto target=vectorIn();
        if(!targets.empty() && source!=static_cast<int>(Unit::Infantry)) targets.front().pos=target;
        // Traffic normally re-presents each live designator independently.
        // This isolated harness injects the same stationary one after a flare.
        if(tick && name[0]=='W' && (card==2 || card==4) && !ord.laserLinked(2))
            in.threats.push_back({10,{},2,Unit::Laser});
        ord.step(in,targets,{[](double,double){return 1.;},{},{}});
        in.threats.clear();
        for(const auto& e:ord.events) score=std::max(0,score+e.scoreDelta);
        const auto& mag=ord.mag(in.weapon);
        const auto cue=ord.alerts.empty()?Alert{}:ord.alerts.front();
        std::cout<<name<<" "<<tick<<" "<<ord.hp<<" "<<score<<" "<<ord.fired<<" "<<ord.hits<<" "<<ord.kills
                 <<" "<<ord.dodges<<" "<<ord.shields<<" "<<ord.losses.size()<<" "<<ord.invulnerable
                 <<" "<<ord.flareLeft<<" "<<ord.flareCool<<" "<<ord.repairLeft<<" "<<ord.repairCool
                 <<" "<<ord.supplyCool<<" "<<ord.lock<<" "<<(name[0]=='P'?targets.front().hp:0.)
                 <<" "<<mag.rounds<<" "<<mag.heat<<" "<<mag.hot<<" "<<mag.reload<<" "<<mag.ready
                 <<" "<<ord.arcId<<" "<<(ord.prediction?ord.prediction->distance:-1.)
                 <<" "<<ord.alerts.size()<<" "<<int(cue.stage)<<" "<<cue.type<<" "<<cue.progress
                 <<" "<<ord.shots.size();
        for(bool last:{false,true}) {
            if(ord.shots.empty()) {
                for(int j=0;j<16;++j) std::cout<<" 0";
                continue;
            }
            const auto& s=last ? ord.shots.back() : ord.shots.front();
            const bool effect=s.ground || s.duel;
            emit(effect ? s.origin : s.pos);
            emit(effect ? s.cursor : s.dir);
            std::cout<<" "<<(effect ? 0. : s.travel)<<" "<<s.age<<" "<<(s.enemy && s.captured)
                     <<" "<<(s.enemy && s.passed)<<" "<<s.slipped<<" "<<s.outrun<<" "<<s.diverted
                     <<" "<<s.onBeat<<" "<<(effect ? s.duration : 0.)<<" "<<s.curve;
        }
        std::cout<<"\n";
    }
};

void replayHull(const Ordnance& loaded) {
    std::string label;
    int frames,kind;
    bool d210;
    if(!(std::cin>>label>>frames>>kind>>d210)) throw std::runtime_error("bad hull header");
    auto ord=loaded;
    ord.configure(d210,true,false,1);
    CombatInput in;
    in.craft=Unit::Jet;
    in.weapon=Weapon::None;
    std::vector<Target> targets(1);
    auto& target=targets.front();
    target.id=1;
    target.kind=static_cast<Unit>(kind);
    target.useHull=target.hasPrior=true;
    for(int i=0;i<frames;++i) {
        char op;
        if(!(std::cin>>op)||op!='Z') throw std::runtime_error("bad hull controls");
        const auto start=vectorIn(),end=vectorIn();
        target.hp=100;
        target.priorPos=vectorIn();
        const auto previous=vectorIn();
        target.priorRot=Quat::euler(previous.x,previous.y,previous.z);
        target.pos=vectorIn();
        const auto angles=vectorIn();
        target.rot=Quat::euler(angles.x,angles.y,angles.z);
        ord.reset(173);
        // Inject one exact segment into the production advancePlayer path.
        auto& shot=ord.shots.emplace_back();
        shot.id=1;
        shot.weapon=Weapon::Cannon30;
        shot.profile=ord.spec(shot.weapon);
        shot.profile.speed=shot.profile.top=(end-start).length()/dt;
        shot.profile.gravity=0;
        shot.prev=shot.pos=start;
        shot.dir=(end-start).unit();
        ord.step(in,targets);
        std::cout<<label<<" "<<i<<" "<<ord.hits<<"\n";
    }
}
} // namespace

void replaySchedule(const air::Ordnance&);
void replayDuel(const air::Ordnance&,const std::filesystem::path&);
void replayActors(const air::Ordnance&,const std::filesystem::path&,bool);
void replayTables(const air::Ordnance&,char opcode);

int main(int argc,char** argv) {
    try {
        Ordnance loaded;
        if(argc!=2 || !loaded.load(argv[1])) throw std::runtime_error("ordnance.dat");
        std::ios::sync_with_stdio(false);
        std::cin.tie(nullptr);
        std::cout<<std::setprecision(17);
        Trial test;
        char op;
        while(std::cin>>op) {
            if(op=='C') test.begin(loaded);
            else if(op=='L') test.configureFeel();
            else if(op=='I') test.advance();
            else if(op=='S') replaySchedule(loaded);
            else if(op=='U') replayDuel(loaded,std::filesystem::path(argv[1]).parent_path());
            else if(op=='A'||op=='F') replayActors(loaded,std::filesystem::path(argv[1]).parent_path(),op=='F');
            else if(op=='M'||op=='N'||op=='H') replayTables(loaded,op);
            else if(op=='K') replayHull(loaded);
            else throw std::runtime_error("unrecognized case row");
        }
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<"\n";
        return 1;
    }
}
