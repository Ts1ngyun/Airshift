// Deterministic input fixture for the practice levels. The fixture sees the
// scene but can only steer, fire or select a weapon. It cannot move actors,
// touch aim or damage state, suppress terrain, or change flight or spread.
#pragma once
#include "RangeSession.h"
#include <cmath>
namespace air::exercise {
struct StrikePilot {
    bool missile=false,useRockets=false;
    double verticalTrim=0.,lateralTrim=0.;
    Command sample(const RangeSession& g){
        const auto& j=g.jet;
        const auto& d=g.drill;
        const auto& o=g.ord;
        const bool wing=g.opt.aircraft==0;
        const bool alt=missile||(wing&&useRockets);
        Command c;
        c.select=alt==g.second?0:alt?2:1;
        auto& f=c.flight;
        f.analogPitch=f.analogRoll=f.analogYaw=true;
        const auto& spec=o.spec(loadout(g.opt,alt));
        const auto cam=g.camera();
        Vec3 point=d.focus,vel{};
        if(!g.traffic.targets.empty()){
            const auto& t=g.traffic.targets.front();
            point=t.pos;vel=t.vel;
        }else if(d.delivery())point.z+=Drills::fall(0.);
        const double dist=(point-j.pos).length();
        if(!missile){
            const double travel=dist/spec.speed;
            point+=vel*travel;
            if(d.suspended())point.z=d.pad.z+d.clearance(d.target)+Drills::fall(d.cargoTime+travel);
            const double fall=std::max(0.,dist-spec.flat)/spec.speed;
            point.z+=.5*spec.gravity*fall*fall;
            point.z-=d.target==Unit::AA?1.45:.5;
        }
        const auto rel=j.rot.conj().rotate(point-cam.aimOrigin);
        const auto az=std::atan2(rel.y,rel.x);
        const auto elev=std::atan2(rel.z,std::hypot(rel.x,rel.y))+.029;
        verticalTrim=std::abs(elev)<.06?clamp(verticalTrim+elev*dt,-.015,.015):0.;
        lateralTrim=std::abs(az)<.06?clamp(lateralTrim+az*dt,-.02,.02):0.;
        f.yaw=clamp(6.*az-.36*j.yawRate+3.8*lateralTrim,-1.,1.);
        f.pitch=clamp(5.*elev-.28*j.pitchRate+5.6*verticalTrim,-1.,1.);
        const double roll=std::atan2(-j.rot.right().z,j.rot.up().z);
        f.roll=clamp(-2.*roll-.32*j.rollRate,-1.,1.);
        f.throttle=wing?-.2:clamp(.17+.027*(d.start.z-j.pos.z)-.06*j.vel.z,-.72,1.);
        c.fire=!g.traffic.targets.empty()&&dist<spec.range&&
               ((std::abs(dist*az)<3.&&std::abs(dist*elev)<3.)||missile);
        return c;
    }
};
} // namespace air::exercise
