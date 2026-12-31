// Airshift | Ts1ngyun and contributors | MIT code, supplied data per NOTICE.md.
#pragma once

#include "FlightModels.h"
#include "Jet.h"
#include "WarningView.h"
#include "AirframeContact.h"
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace air {

// Presentation only. Tick once after each combat step, even without a renderer.
// Build uses the host's interpolated camera and the animated nozzle's world pose.
class Effects {
public:
    void reset();
    void tick(const Jet& jet,const Ordnance& ord,const WarningView* view=nullptr,
              const Terrain* terrain=nullptr,const Strike* strike=nullptr);
    struct Surroundings {
        const Terrain& terrain;
        const FlightModels& models;
        const std::vector<Target>& targets;
        const std::vector<Target>& previous;
    };
    void build(const Camera& c,const Ordnance& ord,double alpha,int quality,
               const Transform& nozzle,bool enabled,const Surroundings* scene=nullptr);
    void glints(const Camera& c,const Ordnance& ord,const WarningView& view,
                const std::vector<Target>& targets,Vec3 player,double alpha,int quality);

    // Two strongest impulses. Intensity is irradiance at one metre.
    // Never part of the targeting solution, damage or replay state.
    struct Lamp {Vec3 pos{};double energy=0;};
    std::array<Lamp,2> lights{};
    double aftermath=0;
    Surface additive, smoke, solid;
    std::vector<std::pair<Weapon,Transform>> rounds;

private:
    struct Knot {
        Vec3 pos{};
        double time=0, travel=0;
    };
    struct Track {
        int id=0;
        Weapon weapon=Weapon::None;
        Quat from{}, to{};
        WarningView::Vapour vapour;
        std::array<Knot,104> path{};
        int head=0, count=0;
        double seen=0;
        void record(Knot point);
        const Knot& at(int age) const;
    };
    struct Pulse {
        EventKind kind=EventKind::Impact;
        Weapon weapon=Weapon::None;
        Vec3 pos{}, dir{}, velocity{}, local{}, axis{};
        Quat mountRot{};
        double time=0, life=0, distance=0;
        std::uint32_t seed=0;
        bool mounted=false;
        Vec3 normal{0,0,1};
        ContactSkin skin=ContactSkin::Air;
        double force=0;
        bool scrape=false;
    };
    struct Engine {double burn=0, power=0, load=0;};
    struct Wing {Vec3 pos[2]{}; double time=0, load=0;};

    // Eight seconds of bounded, conformal impact detail. Never feeds the
    // visibility trace, physics solver or material selection of later shots.
    struct Mark {
        static constexpr int sides=12;
        Vec3 centre{},n{};
        std::array<Vec3,sides> rim{};
        double birth=0,life=0,depth=0,size=0;
        bool grit=false;
        std::uint32_t seed=0;
    };
    void imprint(const Pulse& p,const Terrain& terrain);
    std::vector<Mark> marks_;
    struct Painter;
    std::vector<Track> trails_;
    std::vector<Pulse> pulses_;
    std::array<Wing,31> wings_{};
    int wingTotal_=0, wingHead_=0;
    std::uint64_t ticks_=0, ejectAt_=0;
    int ejections_=0;
    double ordTime_=0;
    Engine current_{}, old_{};
    void emit(Pulse pulse);
};
} // namespace air
