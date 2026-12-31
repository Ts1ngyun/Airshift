#pragma once
#include "Controls.h"
namespace air {
// Neutral 120 Hz replay. The horizontal input may feed one or both axes.
// Values are integrated local angular travel, not screen pixels or cm/360.
enum class SampleInput { MouseY, MouseX, PitchKey, YawKey, RollKey };
struct AxisTrace {
    static constexpr int press=48, coast=36;
    std::array<double,press+coast> speed{};
    double pitch=0,yaw=0,roll=0,peak=0,held=0,tail=0,halfMS=0;
};
AxisTrace measureAxis(const Jet& source,const JetConfig& config,int view,SampleInput input,double counts=120.,bool alternate=false);
struct SensitivityMeter {
    std::array<AxisTrace,4> vertical{},horizontal{},key{};
    std::string tag;
    void sample(const Jet& jet,const Options& o,SampleInput keyAxis,int counts=120,bool alternate=false);
};
}
