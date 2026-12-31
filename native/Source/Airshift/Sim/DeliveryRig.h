#pragma once
#include "Surface.h"
namespace air {
enum class Unit;
// Appends an airborne load's fittings to the existing opaque and additive
// batches. Centre and rotation are the interpolated vehicle model transform.
// deploy and thrust are normalised. Call only while the load is in the air.
void drawDelivery(Surface& solid,Surface& glow,Vec3 vehicleCentre,Quat vehicleRot,
                  Unit vehicle,double seconds,double deploy,double thrust);
// Camera-facing SmokeOut cutout sprites. Elapsed is the time since wheel contact.
void drawLandingDust(Surface& vapor,Vec3 pad,Vec3 eye,Quat view,double elapsed);
} // namespace air
