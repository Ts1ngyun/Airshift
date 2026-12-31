#pragma once
#include "Traffic.h"
#include <stdexcept>
namespace air::test {
// Independent, ordinary player aircraft. Copy only the starting spawn and
// the recorded virtual axes, never the running controller or its targets.
struct PilotReplay {
    Jet jet;
    AirframeContact contact;
    int ticks=0;
    PilotReplay(const Jet& model,const Target& at):jet(model){
        jet.cfg=JetConfig{};
        jet.cfg.aircraft=int(at.kind);
        jet.reset(at.pos,at.rot,at.vel.length());
        jet.vel=at.vel;
    }
    void step(const Terrain& ground,const JetInput& axes,const Target& actual){
        for(const double axis:{axes.roll,axes.yaw,axes.pitch,axes.throttle})
            if(!std::isfinite(axis)||std::abs(axis)>1.+1.e-10)
                throw std::runtime_error("virtual axis outside player range");
        const Vec3 before=jet.pos;
        const auto pose=jet.rot;const auto blend=jet.blend;
        const auto floor=[&](double x,double y){return ground.below(x,y,before.z+.01);};
        FlightSurface world{ground.extentX,ground.extentY,floor,
            [&](Vec3 point){return ground.insideBuilding(point,1.65);},++ticks*dt<1.25};
        world.contact=[&](double speed){contact.resolve(jet,ground,before,pose,blend,0.,speed,world.protectedSpawn);};
        jet.step(axes,before.z-floor(before.x,before.y),world);
        if(!(jet.pos.valid()&&jet.vel.valid()&&(jet.pos-actual.pos).length()<1.e-7&&
            (jet.vel-actual.vel).length()<1.e-7&&std::abs(dot(jet.rot,actual.rot))>.999999999))
            throw std::runtime_error("input replay mismatch at "+std::to_string(ticks)+" actor "+std::to_string(actual.id));
    }
};
}
