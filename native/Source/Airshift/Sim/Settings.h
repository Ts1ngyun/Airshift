// Airshift | Platform-neutral menu model. The host owns navigation, drawing and saves.
#pragma once
#include "Controls.h"
#include "Sensitivity.h"
#include <string>
#include <vector>

namespace air {
struct OptionRow {
    std::string name, value, note;
    bool fixed=false;
    double proportion=-1.;
};

struct Settings {
    int tab=0, row=0, slot=0;
    bool capturing=false;
    static constexpr int sensitivityPage=7, plansPage=8;
    int planGroup=0,planSlot=0,confirm=0;
    bool naming=false,saveFailed=false;
    std::string notice;
    SensitivityMeter meter;
    int probeCounts=120;
    bool probeAlternate=false;
    PlanKind group() const {return PlanKind(std::clamp(planGroup,0,2));}
    std::vector<std::string> tabs(const Pilot&) const;
    std::vector<OptionRow> rows(const Pilot&) const;
    // -1/1 move the value, 0 activates the row. Key rows select the two slots
    // with left/right and begin capture only when activated.
    void setLevel(Pilot&,double proportion);
    void adjust(Pilot&,int delta);
    // Invalid inputs keep the capture pending. Esc cancels, Del clears a secondary.
    bool captureKey(Pilot&,int vk);
};
} // namespace air
