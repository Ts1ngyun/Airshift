#pragma once
#include "FlightModels.h"

namespace air {
// The player aircraft has a dynamic depth map even at low detail.
// Translation is applied by the terrain shader each frame. This map contains
// only the current sun projection of the actual moving exterior mesh.
struct AirShadow {
    static constexpr int side=256;
    static Vec3 footprint(Vec3 p){return {p.x-p.z*.47/.67,p.y-p.z*.58/.67,p.z};}
    bool update(const Model& model,Quat orientation,const Motion& motion,double width);
    const std::vector<std::uint32_t>& data() const {return pixels;}
private:
    struct Sample {double x,y,z;};
    void fill(Sample a,Sample b,Sample c);
    std::vector<std::uint32_t> pixels;
    std::vector<Sample> points;
    std::vector<Vertex> displaced;
    const Model* previous=nullptr;
    Quat priorRot{};
    Motion prior{};
    double priorSpan=0;
};
} // namespace air
