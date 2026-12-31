// Airshift | Ts1ngyun and contributors | original code MIT, data per NOTICE.md.
#pragma once

#include "AirMath.h"
#include "JetCameraState.h"
#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#if defined(AIRSHIFT_LOOKUP_TEST)
#include <iosfwd>
#endif

namespace air {

// Positive axes mean nose up, nose right, right wing down and more thrust.
// dx,dy are motion accumulated for this tick, in counts, right/down positive.
struct JetInput {
    double pitch=0, yaw=0, roll=0, throttle=0, dx=0, dy=0;
    bool boost=false, mode=false, view=false, zoom=false, look=false, balance=false;
    bool brake=false; // Space when in vertical flight, distinct from Shift
    bool analogPitch=false, analogYaw=false, analogRoll=false;
};

struct JetConfig {
    double fov=65, sensitivity=1, mousePitchRate=32;
    double pitchGain=1, yawGain=1, rollGain=1;
    // Preserve P3 field order. F-45A lockout now uses the cooldown slot.
    double transition=1.55, cooldown=1.2;
    bool autoLevel=false, shake=false, invertY=false;
    int aircraft=0; // 0 jet, 1 scout, 2 attack helicopter, 3 tiltrotor. Reset after changing.
    // Practice.profile values expressed in the original JS units (percent where applicable).
    bool recorded=true, rotor64=true, data210=true, data212=true;
    bool keyMouse=true, mouseRoll=false, mixedAxis=false, bodyAim=true;
    bool cameraReturn=true, zoomTap=true, aspect04=false, seat04=false;
    int cruise16=1, scoutKeyRoll=183, opticalZoom=2, zoomTable=1; // cruise16 0=off, 1=true, 2=v214
    double inertia=52, level=8, sink=100, descentPower=100, flightSpeed=100, liftPower=100;
    double mouseResponse=65, firstSens=100, zoomSens=52;
    double pitchCockpitSens=100, rollCockpitSens=100, yawCockpitSens=100;
    double follow=100, drift=100;
    // PC rotor lift model on steep dives. Dedicated bit for older replays.
    bool steepLift=true;
    bool legacyEnergy=false; // Through tape 12: old brake, shared-curve precision and opponent decisions.
    bool legacyCollective=false; // Through tape 11 the AH used a blended throttle.
    bool legacyConversion=false; // Old tape only, the two abrupt VTOL handoffs.
    bool legacyScoutAxis=false; // P3-P5 recordings used a centred weapon reference.
};

enum class JetMode { Cruise, Entering, Hover, Leaving };

// An immutable sample. Use the same one to draw the aircraft, seat, world & HUD.
// In the camera frame +X points into the display. Both offsets are in fractions
// of full picture HEIGHT, positive right / up, independent of the viewport aspect.
struct Camera {
    Vec3 pos{}, bodyPos{}, aimOrigin{}, aimDir{1,0,0};
    Vec3 aimUp{0,0,1}, cabinShift{};
    Quat cabinRotation{};
    // Fixed pilot-eye placement at every zoom and aspect. Separate
    // from the recorded pilot lean and never affects a combat ray.
    Vec3 cabinFit{};
    Vec3 cabinOrigin() const {return pos+bodyRot.rotate(cabinFit+cabinShift);}
    Vec3 viewAngles() const; // UE pitch, yaw, bank in degrees, including poles
    bool rear=false;
    double sightX=0, sightY=0;
    Quat rot{}, bodyRot{};
    double vfov=65, offsetX=0, offsetY=0, baseLens=0;
    double previewSeconds=-1.; // presentation clock, never a simulation input
    double pulseX=0,pulseY=0; // boost displacement relative to the stable projection
    double blend=0, zoom=0, pitchRate=0, rollRate=0, yawRate=0;
    bool pilot=false,spectator=false;
    double hfov(double aspect) const;
    // False for points behind the eye. Front-facing off-screen points are valid.
    bool project(Vec3 world, double width, double height, double& x, double& y) const;
};

struct FlightData;
// Optional world callbacks for flight.js:917-936, 1036 and 1151-1172.
// An isolated flight replay can provide AGL without enabling map contacts.
struct FlightSurface {
    double extentX=0,extentY=0;
    std::function<double(double,double)> floor;
    std::function<bool(Vec3)> collide;
    bool protectedSpawn=false;
    std::function<void(double)> contact{}; // after integration, before lens, optional for old tapes
};

class Jet {
public:
    // Shared, immutable runtime tables. Failure leaves any previous tables intact.
    bool load(const std::filesystem::path& file);
#if defined(AIRSHIFT_LOOKUP_TEST)
    // Isolated, single-threaded coverage test. Absent from all playable builds.
    void drainLookups(std::ostream& stream,const char* phase) const;
#endif
    bool loaded() const { return static_cast<bool>(data); }
    double viewHeading() const {return heading;} // alert-hud.js uses yaw even exactly at a pole.
    bool observing() const {return looking||headTime>0;} // hud.js:75
    void reset(Vec3 p, Quat orientation={}, double speed=-1);
    // Exactly one simulation tick. The host owns pause, world bounds and terrain.
    // A negative AGL denotes an isolated flight test with no world surface.
    void step(const JetInput& input,double agl=-1,const FlightSurface& world={});
    // The host calls this only after a gentle, solid-surface contact.
    // Water, wall strikes and destructive impacts use the collision path.
    void settleOnLand();
    void deflect(Quat pose); // keep yaw and bank integrators coherent at contact
    // No state changes. 0 = previous tick, 1 = current tick.
    Camera camera(double alpha=1,const std::function<double(double,double)>& floorAt={},
                  double viewAspect=16./9.,double externalHfov=0.) const;

    // Derive the presentation eye after the physical sight has been sampled.
    void frameView(Camera& c,double alpha) const;

    JetConfig cfg;
    Vec3 pos{}, vel{};
    Quat rot{};
    JetMode mode=JetMode::Cruise;
    double blend=0, cool=0, rpm=0, thrust=0, heat=0;
    double pitchRate=0, rollRate=0, yawRate=0, zoom=0;
    bool pilot=false, boost=false, hot=false;
    bool cruiseEstablished=false; // Only arm at full wing support speed after takeoff or VTOL.
    bool onWheels=false; // Strut support with the gear actually extended, never a height test.
    bool vertical=false, rear=false, switchBlocked=false;
    bool returning=false,grounded=false,crashed=false,wall=false,lowSpeed=false;
    double throttle=0, lift=1, acceleration=0, rotorPhase=0;
    double lookYaw=0, lookPitch=0;
    void observerSeat(bool cabin){
        // A replay cut is a visual operation on a copy. Clear both input
        // snapshots to avoid one interpolated frame of the recorded head pose.
        pilot=previous.pilot=cabin;
        rear=looking=false;
        lookYaw=lookPitch=previous.lookYaw=previous.lookPitch=0.;
        zoom=previous.zoom=0.;
    }
    double ceiling() const;
    double transitionDuration() const;
    std::uint64_t ticks=0;

private:
    // Tests/TestRotorReplay.cpp isolates steer() and fly() as flight-comparison.js does.
    friend struct FlightComparison;
    struct Drive {
        double keys=0, press=0, spool=0, stick=0, pointer=0, pending=0, swipe=0;
        double idle=0, stroke=0, trimKey=0;
    };
    using Optics=JetCameraState;
    struct Snapshot {
        Vec3 pos{};
        Quat rot{};
        double blend=0, zoom=0, pitchRate=0, rollRate=0, yawRate=0;
        double lookYaw=0, lookPitch=0;
        bool pilot=false;
        Optics lens;
    };

    std::shared_ptr<const FlightData> data;
    Snapshot previous;
    Optics optics;
    std::array<Drive,3> drives{};
    bool modeHeld=false, viewHeld=false, looking=false,zoomHeld=false,zoomLatch=false;
    bool rotorActive=false,engineActive=false;
    double returnHeading=0;
    double headX=0, headY=0, headTime=0;
    double engineRpm=0, liftRpm=0;
    double heading=0, anglePitch=0, bank=0, turn=0;
    double rawPitch=0,rawRoll=0;
    bool useCruise16() const;
    bool coupledJet() const {return cfg.aircraft==0&&cfg.recorded&&cfg.cruise16==1&&!cfg.legacyConversion;}
    double wingControl() const {
        return coupledJet()?1.-smooth(0.,1.,blend):double(useCruise16());
    }
    bool useRotor64() const;

    Snapshot snapshot() const;
    void controls(const JetInput& u);
    void transition(bool down);
    void attitude(const JetInput& u,const FlightSurface& world);
    void propulsion(const JetInput& u,double agl);
    void opticsStep(double bankChange,double flat,bool idleInput,bool levelling);
    void opticsEnd(bool zooming,double prevZoom);
};

} // namespace air
