// Airshift | retained settings from Project/src/feel.js and magazine.js.
#pragma once
#include <array>

namespace air {
struct WeaponFeel {
    int speed=100,drop=100,rate=100,reload=100,cooling=100;
    int lockAngle=0,lockDistance=0; // 0 keeps the native weapon profile.
    int scatter=100; // multiplier for nonzero source cones only
    bool operator==(const WeaponFeel&) const=default;
};
// Player-only entries. The heavy and jet airMissile slots have separate keys.
using WeaponFeelSet=std::array<WeaponFeel,20>;
} // namespace air
