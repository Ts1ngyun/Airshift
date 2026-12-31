// Portable draw data. XYZ metres, sRGB bytes RGBA in little endian order.
#pragma once
#include "AirMath.h"
#include <cstdint>
#include <string>
#include <vector>
namespace air {
struct Vertex {
    float x=0,y=0,z=0,nx=0,ny=0,nz=1,u=0,v=0;
    std::uint32_t color=0xffffffffu;
};
static_assert(sizeof(Vertex)==36);
struct Surface {
    std::string name,texture;
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};
} // namespace air
