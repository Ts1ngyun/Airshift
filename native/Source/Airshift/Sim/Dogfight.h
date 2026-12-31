#pragma once
#include "AirframeContact.h"
#include "Controls.h"
#include "Ordnance.h"
namespace air {
// Dogfight is a second pilot of the offline simulator. All steering below
// generates legal JetInput. No path samples are assigned to the airframe.
struct Dogfight {
    Jet body;
    JetInput input;
    AirframeContact contact;
    std::vector<Ordnance> rack;
    std::vector<Target> victim;
    Weapon primary=Weapon::None,secondary=Weapon::None,selected=Weapon::None;
    double age=0.,extend=0.,direction=1.,cool=0.,cycle=0.,snapshotUntil=0.;
    Vec3 exit{},aim{};
    int source=0,skill=1,style=1,passes=0;
    bool shoot=false;
    // New tapes only. A practice pilot can commit the stick to a lead
    // turn instead of re-starting a break at every change of bearing.
    struct DuelTurn {
        bool active=false;
        double side=0.,since=0.,commit=0.,nextPlan=0.,escapeUntil=0.;
        double rise=0.,align=0.,exitHeading=0.;
        Vec3 escapeStick{};
        int cuts=0;
    } duel;
    bool pressJet(const Jet&,double lower,double upper);
    bool emergencyPass(const Jet&,double lower,double upper);
    enum class Leg { Offset, Pursuit, HighYo, LowYo, Slice, Break, Recover };
    Leg leg=Leg::Offset;
    double legAge=0.,lastBreak=-10.,reference=0.,side=1.,fuelHold=0.,lastBurst=0.;
    int highTurns=0,lowTurns=0,cuts=0;
    bool burning=false;
    // Intent chooses a flight plan. Trigger and countermeasures are separate
    // decisions, so crossing the gunsight never depends on the leg name.
    enum class Intent { Join, Chase, Cut, Reverse, Separate, Brake, Hover, Escape, Terrain, Standoff, Climb, Dive, Rush, Sidestep };
    struct Judgement {
        Intent intent=Intent::Join;
        double since=0.,nextCheck=0.,lastHit=-60.,lastChange=-60.,lastHover=-60.;
        double lastDanger=-60.,lastThreat=-60.,seenAt=-60.,watch=0.,safeSince=0.;
        double tracking=0.,turnRate=0.,oldTrack=0.,quiet=0.,tail=0.,passStart=0.;
        double hold=0.,hand=1.,rise=0.,startHeight=0.,burstUntil=0.,burstRest=0.;
        double flareDelay=0.,lastLaunch=-20.,lastCannon=-20.,lastAttack=-20.,ignoreUntil=0.;
        double heading=0.,goalHeight=0.,throttleTime=0.,separateUntil=0.,avoidUntil=0.;
        int wave=0,salvo=0,rocketBurst=0,pairs=0,longShots=0,topShots=0;
        int flares=0,repairs=0,brakes=0,bursts=0,escapes=0,breaks=0;
        bool sighted=false,spotted=false,withdraw=false,guard=false,match=false;
        bool resist=false,cooling=false,high=false,watching=false,jetPass=false;
    } plan;
    // Decisions of the practice opponent only. All thrust and rotation
    // still go through the pilot controls and the common Jet integrator.
    struct TailBreak {
        double until=-1.,last=-60.,reaction=-60.,side=1.,up=1.,nextReview=0.;
        bool crossing=false;
    } defence;
    bool defendTail(const Jet&,double lower,double upper);
    void chooseClearance(const Jet&,double lower,double upper,double timeToPass);
    // The merge belongs to this airframe. A weapon change, a stopped burst
    // or a new pursuit leg must never make a recent crossing disappear.
    struct HoverWindow {
        double lastMerge=-120.,lastClose=-120.,lastAim=-120.,lastExit=-120.;
        double clearTime=0.,lastView=-120.,lastTop=-120.;
        bool separated=true,visible=false,enabled=false;
    } window;
    enum class HoverUse { Intercept, Standoff, Top };
    void watchMerge(const Jet&,const Terrain&);
    bool canConvert(const Jet&,const Target&,HoverUse)const;
    bool abandonHover(const Jet&,HoverUse)const;
    // Read-only UI history. Reset on each new hull, sampled from actual
    // simulation events after input, ammunition and heat have resolved.
    struct Review {
        double boost=0.,hover=0.,heat=0.,pause=0.,first=-1.;
        int primaryShots=0,secondaryShots=0,swaps=0;
        Weapon last=Weapon::None;
        bool overheated=false;
    } review;
    bool thinking=false,enabled=false;
    const char* intention()const;
    void decide(const Jet&,const Options&,const Target&,double lower,double upper,bool boundary,bool rising,bool descending);
    void skills(Ordnance&,Target&,CombatInput&);
    void selectStore(const Jet&,const Terrain&,const Target&,const Options&);
    void rotorMatch(const Jet&,const Options&,const Target&,double lower,double upper,bool boundary,bool rising,bool descending);
    void pilotAim(double yawError,double elevation,double lean,double response);
    void burstFired(const JetInput&,const WeaponSpec&);
    bool breakAway(const Jet&,double lower,double upper);
    void coolGun();
    void record(Ordnance&,Target&);
    bool takeShot(bool egress,Vec3 normal,Vec3 to,const WeaponSpec& row);
    void observe(const Jet&);
    bool manoeuvre(const Jet&,const Options&,Vec3 aim,double lower,double upper,bool boundary,
                   bool rising,bool descending,double sightPitch);
    void arm(const Options&,const Ordnance&,const Target&);
    void fly(const Terrain&,const Options&,const Jet& player,Target& hull);
    void fire(Ordnance&,const TerrainQuery&,Target&,const CombatInput&,bool);
};
} // namespace air
