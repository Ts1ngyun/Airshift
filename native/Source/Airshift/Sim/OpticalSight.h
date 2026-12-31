#pragma once
#include "AirMath.h"
#include <array>
#include <vector>
#include <span>

namespace air {
// Pixels from the Airshift scene before its own HUD pass. The estimator only
// receives a colour-derived contrast channel and its local camera calibration.
// This interface deliberately does not include a Target, map, route or depth.
struct GlassView {
    Vec3 lens{};
    Quat rotation{};
    double time=0.,focal=0.,cx=0.,cy=0.;
    int width=0,height=0;
    // The bore can sit above the optical centre to frame the hull. In a
    // cropped exposure the principal point can be outside the image.
    double boreOffsetY=0.;
};
struct OpticalSight {
    struct Point {Vec3 direction{},lens{};double when=0.;};
    // The displayed estimate never selects a weapon, turns the turret or
    // updates collisions. It may be wrong or absent when the sky is cluttered.
    Vec3 bearing{},rate{},curve{},origin{};
    // Extrapolate only the short, observed turn. Weakening the curvature
    // towards the edge of a forecast avoids chasing pixel-scale jitter.
    Vec3 projected(double age)const{
        const double curved=age*age/(1.+.18*age*age);
        // At high apparent speed, don't let a momentary deformation of the
        // silhouette double its lead. Still allow braking and a change of axis.
        const auto axis=rate.unit();
        const auto along=axis*std::max(0.,dot(curve,axis));
        const double fast=smooth(.037,.067,rate.length());
        const auto bend=curve-along*fast;
        return (bearing+rate*age+bend*curved).unit();
    }
    double distance=0.,radial=0.,last=-1.,processed=-1.,confidence=0.,size=0.;
    int samples=0;
    bool active(double now)const{return samples>=3&&confidence>=.36&&last<=now+.02&&now-last<.125;}
    void ingest(const GlassView&,std::span<const uint8_t> contrast);
    void clear();
private:
    std::array<Point,32> trail{};
    int write=0;
    // Briefly keep only the angular scale of an interrupted observation.
    // It cannot produce a visible mark or an aim direction.
    Vec3 scaleAt{};
    double previousScale=0.,scaleTime=-1.,settleUntil=-1.;
    std::vector<uint8_t> seen;
    std::vector<int> flood;
};
} // namespace air
