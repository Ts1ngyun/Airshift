#pragma once
#include "Controls.h"
#include "Ordnance.h"
#include "WeaponRanges.h"

namespace air {
inline constexpr int primaryCount(int a){return a<2?2:1;}
inline constexpr int secondaryCount(int a){return a==0?4:a==2?3:a==1?2:1;}
inline reach::Source mountedSource(Weapon w,int a){
    if(w==Weapon::Ground&&a==0)return {w,600,500,1000,100,0};
    if(w==Weapon::Ground&&a==2)return {w,800,380,1000,100,0};
    if(w==Weapon::AA20)return {w,0,0,700,0,0};
    return reach::get(w);
}
inline int playerRange(Weapon w,int scale){
    return (mountedSource(w,1).distance*scale+50)/100;
}
inline Weapon loadout(const Options& o,bool alt){
    if(o.course==Training::defence)
        return alt?(o.training.missile?Weapon::AARadar:Weapon::AAPair):(o.training.gun?Weapon::AA30:Weapon::AA20);
    int a=o.aircraft;
    if(!alt){
        if(a==0)return o.primary[0]?Weapon::Cannon30:Weapon::Cannon25;
        if(a==1)return o.primary[1]?Weapon::Cannon20:Weapon::MG762;
        if(a==2)return Weapon::Vehicle;
    }else{
        if(a==0)return o.secondary[0]==0?Weapon::Rocket70:o.secondary[0]==1?Weapon::JetAir:o.secondary[0]==2?Weapon::JetRadar:Weapon::Ground;
        if(a==1)return o.secondary[1]?Weapon::Ground:Weapon::Infantry;
        if(a==2)return o.secondary[2]==0?Weapon::Wire:o.secondary[2]==1?Weapon::AirMissile:Weapon::Ground;
    }
    return Weapon::None;
}
}
