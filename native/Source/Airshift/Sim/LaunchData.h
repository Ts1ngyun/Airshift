// Airshift | user-provided table subset. See Tools/Calibration/launch_fields.py.
#pragma once
#include "Ordnance.h"
#include <iterator>
namespace air::launch {
struct LaunchFields {
    int index=0,spreadId=0;
    double base=0,limit=0,increment=0,extra=0,recovery=0,finalCap=0,initial=0;
    bool loop=false;
};
#include "LaunchFields.inl"
// WeaponSpreadTable row 125, spread 18030. The old 24-row manifest is
// unchanged so old flight tapes and its byte-for-byte validator still work.
constexpr LaunchFields aaTwenty{int(Weapon::AA20),18030,.275000006,.324999988,.1000000015,.200000003,5,180,900,false};
constexpr const LaunchFields& get(Weapon w) {
    if(w==Weapon::AA20)return aaTwenty;
    const auto index=static_cast<std::size_t>(w);
    return launches[index<std::size(launches)?index:0];
}
static_assert(get(Weapon::Wire).initial==wireCap && !get(Weapon::Wire).loop);
static_assert(get(Weapon::Vehicle).loop && get(Weapon::JetAir).spreadId==18010);
} // namespace air::launch
