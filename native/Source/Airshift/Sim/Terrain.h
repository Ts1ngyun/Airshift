// Airshift | procedural range & collision in metres. See Docs/FROST.md.
#pragma once

#include "Surface.h"
#include "MapLayout.h"
#include <filesystem>
#include <memory>

namespace air {

// Shared by airframe sweeps and the presentation-only impact sampler.
// Fraction is time along [start,end]. A negative separation means an
// initial overlap. Normals always point back into flyable space.
enum class ContactSkin { Air, Earth, Stone, Pavement, Water, Concrete, Metal, Aircraft };
struct SurfaceContact {
    ContactSkin skin=ContactSkin::Air;
    Vec3 point{},normal{0,0,1};
    double fraction=1.,depth=0.;
    bool structure() const {return skin==ContactSkin::Concrete||skin==ContactSkin::Metal;}
    explicit operator bool() const {return skin!=ContactSkin::Air;}
};
struct TerrainData;
struct PracticeWorld;
struct Terrain {
    // Load coast.grid and range.txt atomically. A failed load keeps the prior range.
    bool load(const std::filesystem::path& flightDir);
    bool loaded() const { return static_cast<bool>(data); }
    // Local height-field variants. Rendering, radar, line of sight, wheels,
    // and aircraft sweeps always use the same immutable snapshot.
    void setExercise(int landscape,MapLayoutPtr custom={});
    MapLayoutPtr personal()const;
    bool imported()const{return exercise>=4;}
    std::uint64_t identity()const;
    std::vector<uint32_t> practiceAtlas(int side)const;
    double below(double x,double y,double ceiling)const;
    double below(Vec3 at)const{return below(at.x,at.y,at.z+1.e-4);}
    int variant()const{return exercise;}
    double ground(double x,double y) const; // interpolated ground, including seabed
    double floor(double x,double y) const;  // max(ground, sea level)
    // Smoothed terrain envelope for airborne NPCs, never for collisions.
    double approachHeight(double x,double y) const;
    double wheelSurface(double x,double y) const; // includes the raised runway and apron
    // Presentation only. Height of paint and road dressing above the ground.
    double overlay(double x,double y) const;
    double trace(Vec3 a,Vec3 b) const;      // first solid distance, +inf if clear
    bool insideBuilding(Vec3 p,double radius=0) const;
    SurfaceContact sweep(Vec3 start,Vec3 end,double radius,bool buildings=true,bool landscape=true) const;
    // One coarse cull per aircraft before individual probes.
    bool nearSolid(Vec3 centre,double radius,bool landscape) const;
    std::vector<Surface> build(int quality=0) const; // 0/1/2, unchanged collisions

    double extentX=3000,extentY=2400;
    double room(Vec3 p) const {return std::min(extentX-std::abs(p.x),extentY-std::abs(p.y));}
    // The original anchors remain intact for lessons and archived tapes.
    static constexpr double mergeDistance=1500.;
    Vec3 entry(bool other,bool lesson,bool close=false) const {
        Vec3 p=other?opponent:duel;
        if(close&&!lesson){
            const auto otherEnd=other?duel:opponent;
            Vec3 axis=p-otherEnd;axis.z=0.;
            const auto mid=(p+otherEnd)*.5;
            const double agl=p.z-floor(p.x,p.y);
            p=mid+axis.unit()*(mergeDistance*.5);
            p.z=floor(p.x,p.y)+agl;
        }
        if(lesson){const double agl=p.z-floor(p.x,p.y);
            p.x=clamp(p.x,-1380.,1380.);p.z=floor(p.x,p.y)+agl;}
        return p;
    }
    Vec3 jet{},rotor{},duel{},opponent{},range{};
    double jetYaw=0,rotorYaw=0,duelYaw=0,opponentYaw=0,rangeYaw=0;
    std::vector<Vec3> supply,aa,lasers;
    std::vector<std::vector<Vec3>> roads;
    std::vector<double> roadWidths;
    Vec3 calibration{};
    std::vector<Vec3> boards,flybys,swings; // ground stations and horizontal flight paths

private:
    int exercise=0;
    std::shared_ptr<const PracticeWorld> local;
    std::shared_ptr<const Terrain> original;
    std::shared_ptr<const TerrainData> data,base;
};

} // namespace air
