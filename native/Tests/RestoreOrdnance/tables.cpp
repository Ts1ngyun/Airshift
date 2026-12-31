// Read the active native tables through the simulation API. The oracle
// evaluates its answers separately using ASUE's own modules and functions.
#include "Ordnance.h"
#include <iostream>
#include <stdexcept>
#include <string>

void replayTables(const air::Ordnance& loaded,char opcode) {
    using namespace air;
    std::string label;
    if(!(std::cin>>label)) throw std::runtime_error("table label");
    auto ord=loaded;
    if(opcode=='M') {
        for(int i=1;i<=static_cast<int>(Weapon::Hauler);++i) {
            const auto& r=ord.spec(static_cast<Weapon>(i));
            std::cout<<label<<" "<<i-1;
            for(double field:{r.speed,r.top,r.range,r.gravity,r.flat,r.interval,r.spread,r.heat,r.cool,r.overheat,
                              double(r.capacity),r.reload,r.lock,r.lockTime,r.lockAngle,r.delay,r.acc,
                              r.turn,r.jetTurn,r.transportTurn,r.seekAfter,r.terminal,r.cone,r.wait,
                              r.loft,r.ascent,r.up,r.tilt})
                std::cout<<" "<<field;
            for(double v:r.damage) std::cout<<" "<<v;
            std::cout<<"\n";
        }
        return;
    }
    bool d210,d212,classic;
    int difficulty;
    if(!(std::cin>>d210>>d212>>classic>>difficulty)) throw std::runtime_error("table options");
    ord.configure(d210,d212,classic,difficulty);
    if(opcode=='N') {
        std::cout<<label<<" 0";
        for(int i:{1,2,3,4,5,6,7,8,9,10,11,19})
            for(double v:ord.spec(static_cast<Weapon>(i)).damage) std::cout<<" "<<v;
        for(int card:{1,2,3,4,5,6,7,8,9,19}) {
            const auto w=threatWeapon(card==19?9:card,card==19?Unit::Jet:Unit::Heavy);
            for(int frame=0;frame<4;++frame) std::cout<<" "<<ord.waveSpec(w).damage[frame];
        }
        for(int i=20;i<=24;++i)
            for(int frame=0;frame<4;++frame) std::cout<<" "<<ord.spec(static_cast<Weapon>(i)).damage[frame];
        std::cout<<"\n";
        return;
    }
    int count;
    if(!(std::cin>>count)) throw std::runtime_error("map count");
    for(int k=0;k<count;++k) {
        CombatInput in;
        if(!(std::cin>>in.mapRule)) throw std::runtime_error("map rule");
        ord.reset(173);
        ord.hp=60;
        in.flare=in.repair=true;
        std::vector<Target> empty;
        ord.step(in,empty);
        std::cout<<label<<" "<<k<<" "<<in.mapRule<<" "<<ord.flareLeft<<" "<<ord.flareCool
                 <<" "<<ord.repairLeft<<" "<<ord.repairCool<<" "<<ord.hp<<"\n";
    }
}
