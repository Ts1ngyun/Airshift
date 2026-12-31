// Airshift | Ts1ngyun and contributors | original code MIT, data per NOTICE.md.
#pragma once

#include "AirMath.h"

namespace air {

// Copied into the same fixed-tick snapshot as position and attitude.
// Values are in source units. Only the corresponding JS record exists
// conceptually: rig for jet and transport, seat rates for scout and heavy.
struct JetCameraState {
    struct Rig {
        double weight=0;
        double yaw=0, roll=0, pitch=0, springY=0, springZ=0, chasePitch=0;
        double rightVelocity=0, pitchTarget=0, rollTarget=0, rollScalar=0, pitchVelocity=0;
        double fppPitch=0, fppYaw=0, fppRoll=0;
        double shoulderPitch=0, shoulderRoll=0, shoulderYaw=0;
    } rig;
    struct Seat {
        // camera212.updateSeat keeps a separate damped value for each curve.
        double p=0, y=0;
        double rightVelocity=0, rightAcceleration=0, upVelocity=0, pitchAcceleration=0;
        double pitchTarget=0, pitchRotation=0, sideBank=0, sideYaw=0, sideTilt=0;
        double upSpeed=0, upAngle=0, lift=0, forwardPitch=0;
        double side=0, up=0, arm=0;
        Vec3 eye{};
        double angle=0, yaw=0, roll=0;
    } seat;
    double pitch=0, turn=0, roll=0, shock=0;
    double rush=0, boostAge=0, burn=0, extraFov=0;
    bool wasBoosting=false;
    Vec3 shake{};
    double viewBank=0, wingLag=0, armLag=0, riseLag=0, chaseIdle=0, cameraLift=0;
    double twist=0, lastTwist=0;
    bool hasTwist=false;
    // Visual-only chase spring in body space. Filter rate and bank at
    // 120 Hz so that presentation cadence never feeds flight or weapons.
    double trailPitch=0,trailYaw=0,trailRoll=0,rollSpeed=0;
    Vec3 softEye{};
};

} // namespace air
