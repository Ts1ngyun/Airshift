#pragma once
#include "Jet.h"
#include "MapLayout.h"
#include <vector>
#include <cstdint>
namespace air {
// One isotropic transform for the terrain sampler, contact icons and course
// trail. Local +X points to screen right, +Y down; world +X is north.
struct Chart {
    static constexpr int atlasSide=1536,side=320;
    Vec3 origin{};
    double half=0,rotation=0,cosine=1,sine=0,stamp=-1.;
    std::vector<std::uint32_t> atlas;
    std::vector<std::uint32_t> disc=std::vector<std::uint32_t>(side*side);
    Vec3 point(Vec3 p) const {
        const auto d=p-origin;
        return {cosine*d.y+sine*d.x,sine*d.y-cosine*d.x,0};
    }
    Vec3 location(double x,double y) const {
        return origin+Vec3{sine*x-cosine*y,cosine*x+sine*y,0};
    }
    bool update(const Camera& eye,double time,double radius,bool north,double extent,const MapLayout* local=nullptr);
};
} // namespace air
