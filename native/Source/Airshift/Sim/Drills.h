// Airshift · practice scenarios. The AI and both players use Ordnance,
// including lock admission, collision, magazines and per-step steering.
#pragma once
#include "Controls.h"
#include "FlightModels.h"
#include "Ordnance.h"
#include "Terrain.h"
#include "OpticalSight.h"
#include "RoutePilot.h"
#include <vector>
namespace air {
// Value-only copy of the helicopter's flight controller. It contains no
// ordnance, world, RNG or HUD. Only the Pro sight rolls this controller ahead.
struct AttackRoute {
    enum class Phase {Approach,Attack,Climb,Commit,Withdraw,Recover};
    Phase phase=Phase::Approach;
    enum class Move {Direct,Weave,Slip,Break,Flank,Top,Dodge,Shadow,Counter};
    Move manoeuvre=Move::Direct;
    int passes=0,withdrawals=0,breaks=0;
    double attackAge=0,level=0,gap=0;
    double attackHeading=pi,attitude=0,bank=0,phaseTime=0,desiredHeight=0,runBearing=0;
    double entry=822.,side=1.,breakAt=-5.,breakSide=1.;
    bool evasive=true,standoff=false;
    // State is copied with the route when the Pro optic forecasts motion.
    // No predicted controller commands or weapon data feed into the opponent.
    bool archiveRoute=false,alertHeld=false;
    int evadeSkill=1,evades=0,lastThreat=0;
    double dodgeLeft=0.,dodgeAge=0.,dodgeSign=0.,dodgeBearing=0.,alertTime=0.;
    Vec3 roof{0,0,1},oldCover{},coverRate{},escape{};
    bool seenCover=false;
    int anticipations=0;
    double pressure=0.,panicSide=1.,coverError=0.,coverRadius=0.,coverAngle=0.;
    int hitReactions=0,relocations=0;
    // A real three-impact burst is distinct from spotting a tracer. The
    // forecast receives a private copy including the two preceding hit times.
    bool reactive=false,levelExit=false;
    int bursts=0;
    double lastImpact=-10.,previousImpact=-10.,breakDuration=0.,breakAge=0.;
    double committedSide=1.,initialAngle=0.,safeFor=0.,breakCooldown=0.;
    static constexpr double burstWindow=.90;
    // The first break heads for the 80-degree stop. Only another confirmed
    // burst can request a follow-up bank on the way there.
    double bankStarted=0.;
    int redirects=0;
    void observeTracer(const Target&,Vec3,Vec3,double);
    bool exposed=false;
    RoutePilot pilot;
    double escapeAge=0.,entryHeading=0.,holdYaw=0.;
    void handFly(Target&,Vec3,Vec3,double,double,double,double,const Terrain*);
    void plan(Target&,Vec3,Vec3,double,double,double,double);
    void underFire(const Target&,Vec3,Vec3);
    void warning(const Ordnance&,const Target&);
    void evade(Target&,Vec3,double);
    const char* manoeuvreName()const;
    void advance(Target& t,Vec3 truck,Vec3 velocity,double aaFraction,
                 double heavyMax,double elevation,double repairing,const Terrain* land=nullptr);
};
struct Lead {
    bool visible=false,reachable=false,aligned=false;
    double time=0.,metres=0.,drop=0.,error=0.;
    Vec3 bore{},future{},observed{};
    bool optical=false;double rangeEstimate=0.;
    // The two sights share launch speed, gravity, range and the same physical bore.
    // A successful solve does not apply a hit. Every round still travels normally.
    static constexpr double tolerance=.22*rad;
};
struct Drills : AttackRoute {
    enum class Result {Active,Intercept,Touchdown,Defended,Lost};
    static constexpr double descent=10.,burn=1.5,flight=descent+burn,releaseDelay=3.,resetDelay=3.;
    // Bounded in units of viewport height. The projection, dot and shot
    // share the same physical bore. The lead marker is a separate cue.
    static constexpr double opticTravel=.0125,leadWindow=.039;
    static constexpr int attackerId=46001,vehicleId=48001,playerId=48100;
    static constexpr Vec3 pivot{-1.560,-.017,-.947},breech{.411,.009,.759};
    static constexpr Unit type(int i){
        constexpr Unit kinds[]={Unit::AA,Unit::Tank,Unit::Hauler,Unit::LightTank,Unit::Runner,Unit::Light};
        return kinds[std::clamp(i,0,Training::count-1)];
    }
    static constexpr double clearance(Unit k){return k==Unit::AA?4.:2.35;}
    static const char* stage(Phase p);
    static const char* resultName(Result r);
    int mode=0;
    Unit target=Unit::AA;
    bool active()const{return Training::active(mode);}
    bool strike()const{return mode==Training::strike;}
    bool delivery()const{return mode==Training::delivery;}
    bool aa()const{return mode==Training::defence;}
    bool done()const{return result!=Result::Active;}
    bool won()const{return result==Result::Intercept||result==Result::Defended;}
    bool suspended()const{return delivery()&&released&&!landed;}
    bool called=false,released=false,landed=false;
    double cargoTime=0,braking=0,canopy=0,wait=0,resetIn=0;
    double landingAge=0.;
    double stationChange=0.;   // Horizontal distance from the destroyed vehicle.
    static constexpr double minRelocation=260.;
    bool retired=false;
    static constexpr double activation=.5;
    bool dropCrew()const{return delivery()&&landed&&target==Unit::AA&&!oldSight;}
    bool dropArmed()const{return dropCrew()&&landingAge+1.e-8>=activation;}
    Vec3 dropAxis{},dropMuzzle{};
    bool dropClear=false;
    int counterShots=0;
    double remaining()const{return released?std::max(0.,flight-cargoTime):flight;}
    Vec3 start{},focus{},pad{};
    double yaw=0,pitch=0,speed=0; // starting position and attitude
    Result result=Result::Active;
    int repairs=0,wireShots=0,rocketShots=0,returns=0;
    double firstWire=0,firstRocket=0;
    double lastDistance=0,lastContact=0,bestTime=0;
    int damageTicks=0,targets=0;
    double dealt=0,received=0;
    int receivedTicks=0,leadMode=1;
    double heavyMax=100.;
    bool autopilot=false,holdFire=false;
    Vec3 crewGoal{},crewAxis{},lastLead{};
    double crewReview=0.,crewTravel=0.,stationAge=0.,switchWait=0.,secondTime=0.;
    int positionChoice=-1,positions=0;
    enum class Crew {Choose,Drive,Hold,Relocate,Recover};
    Crew crew=Crew::Choose;
    void controlAA(Command&,const Options&,const Terrain&,const Jet&,const Ordnance&,
                   const std::vector<Target>&,bool& alternate);
    void setControl(bool on,int sightMode);
    const char* crewState()const;
    bool modeDown=false;
    Lead lead{};
    int proShots=0,proHits=0;
    void visual(const OpticalSight&,const Camera&,const Jet&,const WeaponSpec&,double now);
    Lead sight(const Jet&,const Target&,const WeaponSpec&,Vec3 muzzle,Vec3 dir,
               const Terrain&,const Ordnance& launcher)const;
    // Signed km/h is derived only for presentation. Distances here are metres.
    JetInput steering{}; // current controls are held constant for the Pro lookahead
    double driveSpeed=0,heading=0,steer=0,hullPitch=0,hullBank=0,rollDistance=0;
    double gunYaw=0,gunPitch=0,demandYaw=0,demandPitch=0,yawRate=0,pitchRate=0;
    bool optics=false,viewDown=false,aiming=false;
    bool directView=false,oldSight=false,dualLens=false,centredSight=false;
    int exteriorFov=Training{}.aaFov;
    static constexpr double widerCabin=8.;
    double zoom=0,slopeBonus=0,totalElevation=0;
    int gear=0;
    Vec3 priorPos{},groundPoint{};
    Quat priorRot{},priorGun{};
    double oldZoom=0,priorSteer=0,priorDistance=0;
    bool rollingAA()const{return strike()&&target==Unit::AA;}
    void chassisMotion(Motion& motion,double fraction)const{
        motion.roll=mix(priorSteer,steer,sat(fraction));
        motion.rollMetres=mix(priorDistance,rollDistance,sat(fraction));
    }
    Vec3 barrelPivot(Vec3 p,Quat chassis,double azimuth)const;
    Vec3 aimDir(const Jet& j)const;
    double maxElevation(const Jet& j)const;
    const Ordnance* weaponRack()const{return attacker.empty()?nullptr:&attacker.front();}
    void reset(const Options&,const Terrain&,std::vector<Target>&);
    void armOpponent(const Ordnance&,std::uint32_t seed);
    void drive(Jet&,const JetInput&,const Options&,const Terrain&,Weapon);
    Camera camera(const Jet&,const Terrain&,double alpha,double aspect,int observer=0)const;
    void prepare(const Options&,const Terrain&,const Jet&,const Ordnance&,
                 CombatInput&,std::vector<Target>&,bool request);
    void resolve(const Options&,const Jet&,Ordnance&,const TerrainQuery&,std::vector<Target>&);
    static double fall(double elapsed);
private:
    void driveTo(const Jet&,JetInput&);
    void driveFrame(Jet&,const JetInput&,const Terrain&);
    std::vector<Ordnance> attacker; // only allocated for a player AA session
    std::vector<Target> player;
    double lastSpawn=0.,leg=0,rolling=0,shiftTime=0,triggerDelay=0,nextBurst=0;
    bool mountedWire=false;
    void chassis(Jet&,const Terrain&,Vec3 p);
    void moveTarget(const Options&,const Terrain&,Target&);
    void think(const Jet&,const Ordnance&,Target&,const Terrain&);
    void fire(const Jet&,Ordnance&,Target&,const TerrainQuery&);
    void counter(const Jet&,Ordnance&,const Target&,const TerrainQuery&);
};
} // namespace air
