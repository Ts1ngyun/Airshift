#pragma once
#include "Jet.h"

namespace air {
// camera212.js:48-69. Evaluate in camera-local coordinates and carry the
// original signal into the existing screen-space stabilizer, never the aim ray.
class ImpactView {
    struct Axis { double amplitude=0,frequency=0; };
    struct Row { double seconds=0; std::array<Axis,5> channels{}; };
    Row pilot,chase;
public:
    struct Signal { Vec3 translation{}; Quat rotation{}; };
    bool load(const std::filesystem::path& profile);
    Signal sample(bool seated,double time,double hitAt) const;
    void apply(Camera& eye,const Jet& jet,double time,double hitAt) const;
};
}
