// ASUE 2.1.3 warning-ring.js, alert-hud.js, audio.js and client212.js.
// All positions presented here use the simulator's metres, not screen axes.
#pragma once
#include "Jet.h"
#include "Ordnance.h"
#include <array>
#include <cstdint>
#include <vector>

namespace air {
struct AlertListener {
    double yaw=0,look=0;
    bool rear=false;
    static AlertListener from(const Jet& j){
        return {j.viewHeading(),j.observing()?j.lookYaw:0.,j.rear};
    }
    double bearing(Vec3 d)const{
        return std::atan2(d.y,d.x)-yaw-(rear?pi:look);
    }
    double pan(Vec3 d)const{
        const double head=yaw+look;
        return (rear?-.83:.83)*(d.y*std::cos(head)-d.x*std::sin(head))/std::max(1.,std::hypot(d.x,d.y));
    }
};
struct WarningView {
    struct Slot {
        size_t index=0;
        double angle=0,bearing=0,radius=0,size=0,half=0;
        std::uint32_t color=0;
        int count=1;
    };
    struct Layout {
        std::vector<Slot> slots;
        double height=0,width=0,left=0,top=0,iconX=0,iconSize=0;
        bool compact=false;
    };
    // Rendering only. A bundle never removes an actual source or changes its sound.
    static std::vector<Slot> bundles(const Layout&,const std::vector<Alert>&);
    struct Vapour {double life=.48,width=1.;}; // vapour.js:5,70
    bool load(const std::filesystem::path& profile);
    Layout layout(const std::vector<Alert>& cues,AlertListener listener,Vec3 pos,
                  double w,double h,bool enhanced,bool armed,bool showTypes,double elapsed)const;
    static Vapour trail(const Shot& shot,bool enhanced,const WarningView* view);
    bool glint(Vec3 marker,Vec3 aircraft,Vec3 eye,bool linked,bool alive,bool protectedStart,bool enhanced)const;
    AlertStage sound(AlertStage stage)const;
    bool wide=true;
private:
    std::array<std::uint32_t,3> inks{};
    std::array<AlertStage,3> audio{};
    std::array<double,3> lifetime{};
    double laserAngle=0,rootTop=0,plateTop=0,plateRight=0,plateBottom=0,bgBottom=0;
    double iconLeft=0,iconRight=0,iconBottom=0;
};
}
