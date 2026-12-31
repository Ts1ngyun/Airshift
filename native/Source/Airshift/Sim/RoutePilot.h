// A waypoint is a request, never a pose. The resulting pilot axes can
// be recorded and flown by an independent player airframe at 120 Hz.
#pragma once
#include "AirframeContact.h"
#include "Ordnance.h"
namespace air {
struct RoutePilot {
    Jet body;
    JetInput input;
    AirframeContact contact;
    Vec3 target{},departure{};
    double age=0.,side=1.,extend=0.;
    int source=0;
    void reset(const Jet&,const Target&);
    void navigate(Vec3 goal,double speed,double floor,double ceiling,bool hazard,bool cruise=false);
    void fly(const Terrain&,Target&);
    void bump(const Target&,Vec3 impulse,const Strike&);
};
}
