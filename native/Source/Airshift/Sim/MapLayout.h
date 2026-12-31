// Airshift | common, immutable flight copy of the map editor's working set.
// Pure data. No path resolution, platform objects or active scripts.
#pragma once
#include "Surface.h"
#include "Ordnance.h"
#include <vector>
#include <string>
#include <string_view>
#include <memory>
#include <cstdint>
namespace air {
// Reserved geometry names in version 1. They survive a workshop
// export, including when the player changes the name of a preset.
// Surface names outside this list keep the regular imported-mesh behavior.
enum class MapSurface { Default, Sea, Landscape, Rock };
inline MapSurface mapSurface(const Surface& surface) {
    if(surface.name=="Airshift.Water.v1")return MapSurface::Sea;
    if(surface.name=="Airshift.Landscape.v1")return MapSurface::Landscape;
    if(surface.name=="Airshift.Rock.v1")return MapSurface::Rock;
    return MapSurface::Default;
}
struct MapRoute {
    Unit kind=Unit::Infantry;
    // First point is the spawn. Local world metres, +X north, +Y east, +Z up.
    // Z references a walkable ground point, not the model centre.
    std::vector<Vec3> points;
    double kph=0.,respawn=8.,yaw=0.; // 0 kph stationary, 0 s no respawn, radians clockwise
    bool loop=false; // true = closed circuit, false = ping-pong
};
struct MapLayout {
    std::string name;
    // Filled only after the native workshop has verified the model fingerprint.
    // Used to match optional built-in appearance data independently of routes.
    std::string geometryKey;
    // Model supplied by user. Positions are final game coordinates, with the
    // bottom of the model at Z >= 0. SRGB colours on vertices, optional UVs.
    std::vector<Surface> meshes;
    struct Image {
        std::string name; // matched by Surface.texture
        unsigned width=0,height=0;
        std::vector<std::uint8_t> rgba; // RGBA8 sRGB, top left row first
    };
    std::vector<Image> textures;
    Vec3 start{-580.,0.,0.}; // surface directly underneath player
    double playerAGL=400.,yaw=0.; // heading in radians from +X toward +Y
    std::vector<MapRoute> routes;
    static constexpr std::size_t maxRoutes=64,maxWaypoints=128,maxTriangles=1500000;
    static constexpr double radius=10000.;
    static constexpr bool allowed(Unit k){
        return k==Unit::Infantry||k==Unit::Laser||k==Unit::AA||k==Unit::Tank||k==Unit::LightTank||
               k==Unit::Light||k==Unit::Runner||k==Unit::Hauler;
    }
};
using MapLayoutPtr=std::shared_ptr<const MapLayout>;
inline std::string_view detailSet(const MapLayout& map) {
    if(map.geometryKey=="199affb4aea7fbdd18e8145a1d68b644465a7e0f4575a97ec0b86248bbd4b397")return "Iceland";
    if(map.geometryKey=="b56c589be75f70c202ed4d221079ab5ce5192f7f6b2ea71799aeed0c78a85a88")return "SpaceCenter";
    return {};
}
inline bool supportsDetail(const MapLayout& map){return !detailSet(map).empty();}
// Optional embedded north-up raster. Its metre extent remains fixed when
// renaming a preset, changing flight limits, or editing unit routes.
inline double tacticalHalf(std::string_view key){
    return key=="MapLab_Chart_SpaceCenter_v1"?654.4287109375:key=="MapLab_Chart_Iceland_v1"?1000.:0.;
}
struct TacticalLayer {
    const MapLayout::Image* tile=nullptr;
    double half=0.;
    explicit TacticalLayer(const MapLayout* layout){
        if(layout)for(const auto& image:layout->textures){
            const auto bound=tacticalHalf(image.name);
            if(bound>0.&&image.width>=2&&image.width<=4096&&image.width==image.height&&
               image.rgba.size()==size_t(image.width)*image.height*4){
                tile=&image;half=bound;break;
            }
        }
    }
    // Only the area covered by the image is replaced. Outside it the flight
    // field, coastline and other user-supplied geometry are still readable.
    std::uint32_t composite(double north,double east,std::uint32_t base)const;
};
// Non-secret content tag for replay compatibility. Cosmetic edits and a
// renamed practice field leave the flight and the record interchangeable.
std::uint64_t mapIdentity(const MapLayout&);
std::string mapCaption(const MapLayout&,size_t width=18);
} // namespace air
