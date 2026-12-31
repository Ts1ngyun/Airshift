// Airshift | presentation-only spectator controls. No simulation clock or input.
#pragma once
#include "Jet.h"

namespace air {
struct RangeSession;

struct ReplayDirector {
    enum class Mode { Pair, Player, Rival, Free };
    Mode mode=Mode::Pair;

    void reset();
    void select(Mode,const RangeSession&,const Camera& current,double fraction,double aspect);
    // Real elapsed seconds, pixel deltas (+right, +down), positive wheel zooms in.
    void move(const RangeSession&,double fraction,double aspect,double seconds,
              double dx,double dy,double wheel,double forward,double right,double up,bool fast);
    Camera camera(const RangeSession&,double fraction,double aspect) const;

private:
    // World-space orbit axes stay independent of both aircraft's attitude.
    double yaw=pi*.5,pitch=-18.*rad,scale=1.;
    Vec3 freePos{};
    Quat freeRot{};
    double freeFov=55.;
};
} // namespace air
