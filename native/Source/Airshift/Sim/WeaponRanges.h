// Airshift | Source fields for the offline training game. All lengths in metres.
#pragma once
#include "Ordnance.h"
#include <iterator>
namespace air::reach {
struct Source {
    Weapon key=Weapon::None;
    int detect=0,lock=0,distance=0,laser=0,projectile=0;
    constexpr bool radar()const{return key==Weapon::JetRadar||key==Weapon::AARadar;}
    constexpr bool manual()const{return key==Weapon::AT4||key==Weapon::Wire||key==Weapon::FootWire;}
    constexpr int prelock()const{return radar()||manual()?0:lock;}
    // AA has no separate projectile override in the provided export.
    constexpr int terminal()const{return radar()?(projectile?projectile:lock):0;}
};
#include "RangeFields.inl"
constexpr const Source& get(Weapon w){
    const auto index=static_cast<std::size_t>(w);
    return fields[index<std::size(fields)?index:0];
}
static_assert(std::size(fields)==static_cast<std::size_t>(Weapon::Hauler)+1);
static_assert([]{
    for(std::size_t i=1;i<std::size(fields);++i){
        const auto& s=fields[i];
        if(s.key!=static_cast<Weapon>(i)||s.distance<=0||s.detect>s.distance||
           s.lock>s.detect||s.terminal()>s.detect||s.prelock()+s.laser>s.detect)return false;
    }
    return true;
}());
inline void apply(Weapon w,WeaponSpec& row){
    const auto& f=get(w);
    if(!f.distance)return;
    row.range=f.distance;
    row.detect=f.detect;
    row.lock=f.prelock();
    row.terminal=f.terminal();
    row.laserBonus=f.laser;
    row.sourceDistances=true;
}
} // namespace air::reach
