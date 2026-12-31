// Inspection fixture: follows the previous visible reticle by mouse input.
// No write access to simulated turret, target, ammunition or commands in use.
#pragma once
#include "RangeSession.h"
namespace air::exercise {
inline Command track(const RangeSession& g,bool shooting){
    const auto& d=g.drill;
    const auto& actor=g.traffic.targets.front();
    const auto c=g.camera();
    Vec3 look=(actor.pos-c.aimOrigin).unit();
    bool engaging=(actor.pos-c.aimOrigin).length()<g.ord.spec(g.selected()).range;
    if(d.lead.visible){
        look=d.lead.bore;
        engaging=d.lead.aligned;
    }else if(d.leadMode)engaging=false;
    const auto local=g.jet.rot.conj().rotate(look);
    const double factor=.108*rad*g.opt.training.sensitivity*.01;
    const double a=std::remainder(std::atan2(local.y,local.x)-d.demandYaw,pi*2.);
    const double b=std::atan2(local.z,std::hypot(local.x,local.y))-d.demandPitch;
    Command u;
    u.flight.dx=clamp(a/factor,-11.,11.);
    u.flight.dy=clamp(b*(g.jet.cfg.invertY?1.:-1.)/factor,-11.,11.);
    u.fire=shooting&&engaging;
    return u;
}
} // namespace air::exercise
