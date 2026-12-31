#pragma once
#include "Surface.h"
#include "Ordnance.h"
#include <filesystem>
#include <map>
#include <string_view>
namespace air {
struct Transform {
    Vec3 pos{};
    Quat rot{};
    double scale=1;
    Vec3 point(Vec3 p) const {return pos+rot.rotate(p*scale);}
    Transform operator*(const Transform& next) const {
        return {point(next.pos), (rot*next.rot).unit(), scale*next.scale};
    }
};
struct Motion {
    double seconds=0, blend=0, pitch=0, roll=0, yaw=0;
    double gear=0,rollMetres=0;
    double bladePhase=-1; // Player tiltrotor. Preview models use their authored speed.
};
struct Part {
    Surface geo;
    Vec3 pivot{},axis{};
    double start=0,end=0;
    std::vector<Transform> keys;
    struct Flex {float x,y,z,nx,ny,nz;};
    std::vector<Flex> flex;
    bool suspension() const {return geo.name=="folded_gear"||geo.name=="bay_doors";}
    double track(const Motion& h) const {return suspension()?h.gear:h.blend;}
    void deform(std::vector<Vertex>& out,double blend) const;
    Transform local(const Motion& h) const;
};
struct Model {
    std::vector<Part> parts;
    // Hull landmarks retained only for mobile ground vehicles.
    std::vector<Vec3> silhouette;
    const Part* find(std::string_view name) const;
    Transform pose(const Part& part,const Motion& h) const;
    bool load(const std::filesystem::path& file,bool animated=false);
};
class FlightModels {
    std::map<std::string,Model,std::less<>> models;
    // Render-only variants keep the source mesh catalogue intact.
    std::map<Weapon,Model> dressed;
    Model aaDriver;
public:
    bool load(const std::filesystem::path& dir,std::string& error);
    const Model* get(std::string_view id) const;
    const Model* airframe(Unit type,bool inside=false) const;
    const Model* munition(Weapon type) const;
    const Model* actor(const Target& t) const{
        if(t.kind==Unit::AA)return get("Viewer_aa"); // retain the original static target
        return t.kind==Unit::Infantry&&!t.scenery?get("Operator"):airframe(t.kind);
    }
    const auto& all() const {return models;}
};
} // namespace air
