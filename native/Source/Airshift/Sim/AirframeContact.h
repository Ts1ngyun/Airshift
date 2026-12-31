// Airshift | deterministic close-ground and structure response at 120 Hz.
// Stations below fit the supplied meshes in metres. Contact thresholds other
// than flight.js's landing limits are exercise parameters, not asset fields.
#pragma once
#include "Jet.h"
#include "Terrain.h"

namespace air {
enum class Station { None, Gear, Nose, Cabin, Wing, Tail, Rotor, Nacelle };
struct Strike {
    Station station=Station::None;
    SurfaceContact surface;
    Vec3 incoming{},arm{};
    double closing=0,sliding=0,damage=0;
    bool severe=false;
    explicit operator bool() const {return station!=Station::None;}
};
// The two snapshots describe one 120 Hz interval in world space. Use the
// actual model stations, including the swept rotor planes and nacelles.
struct AirSweep {
    int kind=0;
    Vec3 from{},to{};
    Quat prior{},rot{};
    double lastBlend=0.,blend=0.,gear=0.;
};
struct AirImpact {
    Strike a{},b{};
    Vec3 impulseA{},impulseB{},shiftA{},shiftB{};
    explicit operator bool()const{return bool(a);}
};
AirImpact airImpact(const AirSweep& a,const AirSweep& b);
struct AirframeContact {
    Vec3 spin{};                   // residual world-space angular response, radians/sec
    Strike event{};                // at most one physical cue in a tick
    double cooldown=0,lastSpeed=0;
    bool supported=false;
    static double clearance(int craft){return craft==3?4.04:2.6;}
    void resolve(Jet& jet,const Terrain& terrain,Vec3 before,Quat attitude,double blend,
                 double gear,double previousHorizontal,bool immune);
};
}
