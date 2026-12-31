#pragma once
// Deterministic inputs for the packaged UE smoke tests and matching C++ tests.
// No simulation-state edits or synthetic weapon requests.
#include "RangeSession.h"
namespace air::audit {
inline void challenge(Options& o,int mode){
    o.setAircraft(0);
    o.course=mode;
    o.challengeTier=mode==Arcade::swarm?2:1;
    o.stingerFree=mode==Arcade::swarm;
    o.wavePace=100;
    o.normalize();
}
inline Command trialInput(const RangeSession& g){
    Command c;
    if(g.arcade.mode==Arcade::swarm){
        c.flight.view=g.ticks==623;
        c.flare=g.ticks==864;

    }
    return c;
}
}
