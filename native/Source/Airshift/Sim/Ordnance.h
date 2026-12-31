// Airshift · offline training rules. See LICENSE and NOTICE.md.
// All positions are in metres, X forward / Y right / Z up. One step is 1/120 s.
#pragma once
#include "AirMath.h"
#include "WeaponFeel.h"
#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace air {
enum class Weapon {
    None, MG762, Cannon20, Cannon25, Cannon30, Rocket70, Wire, AirMissile, JetRadar,
    Infantry, Ground, Vehicle, Stinger, LaserAT4, AAPair, Javelin, AARadar, AT4, FootWire,
    JetAir, AA30, Runner20, Tank, LightTank, Hauler, Laser, Crash, AA20, Count
};
enum class Unit {
    Jet, Scout, Heavy, Transport, AA, Light, Runner, Armor, Tank, LightTank, Hauler,
    Dummy, Infantry, Laser, Count
};
static_assert(static_cast<int>(Weapon::JetAir)+1==static_cast<int>(WeaponFeelSet{}.size()));
enum class AlertStage { None, Laser, Pending, Locked, Incoming };
enum class Trail { Plain, Tracer, Fire, Smoke, Point };
enum class EventKind {
    Launch, Hit, Kill, Damage, Death, Impact, Expire, Burst, Evade,
    Flare, Repair, Resupply, Hot, Cooled, Acquired
};

// Presentation is independent of alert admission, guidance and collision.
Trail trailFor(Weapon w);
Weapon threatWeapon(int type, Unit source=Unit::Infantry);
const char* weaponName(Weapon w);   // UTF-8
const char* unitName(Unit kind);
bool isAirUnit(Unit kind);
constexpr int clearScore() { return 500; } // Project/src/scoring.js

struct Target {
    int id=0;                    // Stable id > 0. Never reuse for a different actor.
    Unit kind=Unit::Light;
    Vec3 pos{}, vel{};
    double radius=5.25, hp=100;  // hp <= 0 is inactive. The scene owns movement and respawn.
    Quat rot{};
    bool useHull=false;          // Optional detailed aircraft silhouette in dogfights.
    int secondary=0;             // AA secondary restriction: 0 any, 3 pair, 5 radar.
    bool scenery=false;           // A displayed footman is not a target in flight.js.
    bool hasPrior=false;
    Vec3 priorPos{};
    Quat priorRot{};
    bool vehicleHull=false;       // Model-aligned, swept ground chassis including parachute targets.
    double travel=0.;             // Distance rolled since route spawn, for wheel motion.
    bool transit=false;           // Route-only AA may fire only when parked.
    bool unlimited=false;         // AA practice only. Record true impact damage without death.
    double flareTime=0.;   // Active only on the hull that deployed countermeasures.
};
struct AirCue {
    int target=0;
    Weapon weapon=Weapon::None;
    Vec3 future{},direction{},origin{};
    double seconds=0.,drop=0.;
    explicit operator bool()const{return target!=0;}
};
struct ThreatRequest {
    int type=0;                  // 1..9 follow Practice.json. 10 = standalone laser.
    Vec3 pos{};
    int source=0;                // Positive follows a Target up to launch; zero uses pos.
    Unit kind=Unit::Infantry;
    double delay=-1;             // Negative selects the card's standard countdown.
    int designator=0;            // Optional live laser target id for cards 2 and 4.
    double pace=1;               // Practice multiplier, applied to the entire ramp.
    int wave=-1;                 // Non-negative only for a scheduled exercise card.
};
struct TerrainQuery {
    std::function<double(double,double)> floor; // above sea level, in metres
    std::function<double(Vec3,Vec3)> trace;     // first blocking metres or +infinity
    std::function<bool(Vec3)> collide;          // point test for flight.js prediction
    std::function<double(Vec3)> under={};       // support below a station on layered mesh maps
};
struct Ordnance;
struct AircraftStrike {
    int first=0,second=0; // zero denotes the local pilot
    Vec3 point{},normal{};
    double lossA=0.,lossB=0.;
};
struct CombatInput {
    Vec3 pos{}, vel{};
    Quat rot{};
    Weapon weapon=Weapon::Cannon25;
    Unit craft=Unit::Jet;
    bool fire=false, flare=false, repair=false, resupply=false;
    bool boost=false, hover=false, aaFire=false, roadFire=false;
    int airfieldTier=-1;           // Gun-only park. Other courses preserve their aim rules.
    double aaAccuracy=55;             // percent at zero distance
    std::vector<ThreatRequest> threats; // enqueue only on the requested tick
    bool protectedStart=false;        // scene controls the round's opening window
    bool crash=false;
    double contactLoss=0;
    Vec3 contactPoint{},contactDirection{};
    int mapRule=0;                    // 0 = practice defaults; no automatic map inference
    int station=1;                    // while resupply, first through fourth station
    bool customAim=false;             // unshaken sight / muzzle, never a free-look camera
    Vec3 muzzle{}, aimOrigin{}, aimDir{1,0,0};
    int allowedTypes=1023;            // bit (n-1) gates new and pending card n only
    bool duelFire=false;
    double duelInterval=3.8;          // pause between three-shot practice bursts
    int duelTarget=0;                 // optional rival id, 0 uses first live aircraft
    bool proZero=false;          // AA practice only, on a verified aligned cannon solution
    bool rear=false;                  // rear view suppresses fire and clears the lock
    double speedFactor=1.;            // old no-table Stinger's jet speed band
    // Traffic installs one-tick hooks. These run after the player's shots and
    // ground effects, so the scheduler sees the actual surviving sources.
    std::vector<AircraftStrike> contacts;
    std::function<void()> beforeGround;
    // The dogfight rack simulates the same one-tick weapon input as a player.
    std::function<void(Ordnance&,const TerrainQuery&)> rivalTrigger;
    std::function<void(CombatInput&,const Ordnance&)> beforeWaves;
    std::function<void(const Ordnance&)> afterWaves;
};
struct OrdnanceRules {
    double stationHalf=0, stationHint=0;
    double markInterval=0, markDeath=0, markThreshold=0, markRatio=0, markMultiplier=0;
    double wavePace=0, waveScale=0, lockStrength=0, groundPace=0;
    std::array<double,10> span{}, waveSpeeds{}; // 1..9, index 0 unused
};
struct Prediction {
    Vec3 pos{};
    double distance=0, seconds=0;
};
struct Course {
    int id=0;
    double metres=0, limit=0;
    std::string reason; // empty while airborne
    double until=0;
    double speed=0,elapsed=0,turnRate=0; // most recent segment, game m/s, s and deg/s
    bool settling=false;
};
struct WeaponSpec {
    double speed=0, top=0, range=0, gravity=0, flat=0, interval=0, spread=0;
    double heat=0, cool=0, overheat=0; // heat fraction per trigger, per second, seconds
    int capacity=0;
    double reload=0, lock=0, lockTime=0, lockAngle=0;
    double delay=0, acc=0, turn=0, jetTurn=0, transportTurn=0;
    double seekAfter=0, terminal=0, cone=0, wait=0, loft=0, ascent=0, up=0, tilt=0;
    std::array<double,static_cast<int>(Unit::Count)> damage{};
    double predictionHz=0, predictionSeconds=0;
    double duration=0, curve=0, classicDamage=0;
    int count=0;
    bool client=true;
    bool tableFire=false;
    double spreadScale=1.;
    bool fitted=false; // Energy/turn settings are frozen at enrollment.
    double detect=0,laserBonus=0;  // Not the range of the projectile.
    bool autoUnlock=false;              // Release the sight only, not the launched projectile.
    bool tracking=false,ignoreLow=false; // Current flight fit and exported target exceptions.
    bool sourceDistances=false;     // False only for older recordings.
    bool withinDetection(double metresSquared) const {
        return detect>0. && metresSquared<=detect*detect+1.e-6;
    }
    // Manual shots stay ungated. A radar launcher can search before its
    // independent projectile seeker is armed. No limit here shortens flight.
    double sourceReach(bool designated=false) const {
        if(lock>0.) {
            const double effective=lock+(designated?laserBonus:0.);
            return detect>0.&&effective>detect?detect:effective;
        }
        return terminal>0.&&detect>0.?detect:range;
    }
};
struct Magazine {
    int rounds=0, capacity=0;
    bool hot=false;
    double heat=0, reload=0, ready=0, coolDelay=0;
    int burst=0;
    std::optional<double> lastTap;
    double bloom=0.;
    std::uint32_t fired=0;
};
struct Shot {
    int id=0, source=0, target=0, type=0;
    Weapon weapon=Weapon::None;
    Unit owner=Unit::Jet;
    bool enemy=false, captured=false, diverted=false, passed=false;
    Vec3 pos{}, prev{}, dir{}, origin{};
    double age=0, travel=0, speed=0;
    // Private to simulation logic. A shot can travel even with no active alert.
    Vec3 wireCommand{};
    bool releaseTurn=false;
    Vec3 launch{}, cursor{}, across{}, bendFrom{}, bendTo{};
    double pace=1, strength=1, bendAge=0, clearTime=0, burstAt=0;
    bool slipped=false, outrun=false, signalled=false, member=false;
    bool practiceOnly=false;  // zero AA accuracy keeps traces, never scores
    bool rangeCannon=false;          // Live AA target: ballistic rounds use the moving aircraft hull.
    bool zeroed=false;
    bool replica=false;       // Display-only copy from the other playable rack, never integrated twice.
    bool duel=false;          // fixed-time three-beat arcade drill
    bool dismissed=false, wasSignalled=false, ground=false, onBeat=false;
    double duration=0, curve=0, opening=0;
    int wave=-1;
    // The old pulse/card retains the profile in effect when it was armed.
    WeaponSpec profile{};
    bool tilted=false, markerSet=false;
    int courseId=0;
    Vec3 radarEntry{};
    double radarAt=0, radarBeat=0;
};
struct Alert {
    AlertStage stage=AlertStage::None;
    Weapon weapon=Weapon::None;
    Vec3 pos{};
    double progress=0;
    int source=0, id=0, type=0;
    double seconds=0;
    // warning-ring.js:21-23 collapses only the unlaunched second member.
    int wave=-1;
    bool member=false;
};
struct CombatEvent {
    EventKind kind=EventKind::Launch;
    Weapon weapon=Weapon::None;
    Vec3 pos{}, dir{};
    int source=0, target=0, id=0;
    bool enemy=false;
    double amount=0, remaining=0, distance=0, time=0;
    Unit owner=Unit::Jet, victim=Unit::Jet;
    Quat sourceRot{};  // ground muzzle artwork only
    Vec3 sourceVel{};
    int scoreDelta=0, wave=-1;
    bool member=false, locked=false,zeroed=false;
    Vec3 segmentStart{}; // for presentation-only surface reconstruction
    bool hasSegment=false;
};
struct Loss {
    double time=0, amount=0, remaining=0;
    Weapon weapon=Weapon::None;
    Unit owner=Unit::Infantry;
    int source=0;
    bool locked=false;
};
struct Ordnance {
    bool load(const std::filesystem::path& file); // Flight/ordnance.dat
    bool loaded() const { return ready_; }
    void configure(bool data210,bool data212,bool classic,int difficulty,
                   int rangeScale=100,int dropScale=100,int travelScale=100,bool defense=true,bool training=false,bool fitted=false,bool tableFire=false,bool legacyDistances=false,bool legacyScenario=false,bool legacy211=false);
    void configureThreats(int groundPace,int wavePace,int waveScale,int lockStrength,
                          const std::array<int,10>& waveSpeeds);
    void configureFeel(const WeaponFeelSet& settings);
    void mount(Unit carrier);
    // Transfer launches, traces and actual contacts from a second, independently
    // simulated rack. Only contacts can harm the player or enter the damage log.
    void observeAttacker(const Ordnance& other,int id,Unit victim);
    void acceptRival(Ordnance& opponent,int source,Unit victim,Vec3 where,Weapon selected);
    bool clientTables() const {return data210_;}
    bool enhanced() const {return data210_ && data212_;}
    bool classicScore() const {return classic_;}
    bool laserLinked(int id) const;
    void reset(std::uint32_t seed=1);
    void step(CombatInput& input, std::vector<Target>& targets, const TerrainQuery& terrain={});
    void step(const CombatInput& input, std::vector<Target>& targets, const TerrainQuery& terrain={}) {
        auto copy=input;
        step(copy,targets,terrain);
    }
    const WeaponSpec& spec(Weapon w) const;
    const WeaponSpec& waveSpec(Weapon w) const;
    const OrdnanceRules& rules() const { return rules_; }
    const Magazine& mag(Weapon w) const;
    const Magazine* enemyMag(int source, Weapon w) const;
    AirCue aircraftCue(const CombatInput&,const std::vector<Target>&,const TerrainQuery&,int retained=0)const;
    static double travelAt(const WeaponSpec& row, double seconds);
    static double dropAt(const WeaponSpec& row,double metres);
    static double flightTime(const WeaponSpec& row, double distance);

    std::vector<Shot> shots;          // only actual in-flight entities
    std::vector<Course> courses;      // wire tracks including two seconds of terminal history
    std::vector<Alert> alerts;        // ordered by priority, shared by sound and HUD
    std::vector<CombatEvent> events;  // current tick. Collect after EACH step.
    std::vector<Loss> losses;         // life history, including lethal blow
    double time=0, hp=100, lock=0, flareLeft=0, flareCool=0, repairLeft=0, repairCool=0;
    double supplyCool=0, invulnerable=0;
    // Natural recovery and repair belong to the physical hull, not to the HUD.
    static constexpr double recoveryDelay=30., recoveryRate=1.;
    double lastHurt=0., interruptedAt=-100.;
    bool regenerating=false, oldRecovery=false;
    void receiveHit();
    void syncHull(double observed);
    void decoyTarget(int id);
    double maxHealth=100.;
    bool unlimited=false;
    void durability(int n){
        unlimited=n==0;
        hp=maxHealth=unlimited?100.:double(std::max(n,1));
        lastHurt=time;interruptedAt=-100.;regenerating=false;
    }
    // Durations of the skill that actually started; may differ by training profile.
    double flareSpan=0,flarePeriod=0,repairSpan=0,repairPeriod=0;
    int lockId=0, fired=0, hits=0, kills=0;
    int arcId=0, dodges=0, shields=0;
    int detectedId=0; // candidate in the unshaken sight, never sufficient to fire
    double detectedDistance=0;
    std::optional<Prediction> prediction;
private:
    friend struct Drills; // Pro may replay in-flight rounds on a detached scratch copy.
    static constexpr int count_=static_cast<int>(Weapon::Count);
    struct Pending {
        ThreatRequest request{};
        int id=0;
        double left=0, wait=0;
        bool member=false;
        int follow=0;
        WeaponSpec profile{};
        double strength=1;
    };
    struct Rack {
        Magazine mag{};
        int burst=0;
        double wait=0;
    };
    struct Skills {
        double flareSeconds=0, flareCooldown=0, repairSeconds=0, repairCooldown=0;
    };
    struct Catalog {
        std::array<WeaponSpec,count_> client{},legacy{},incoming{};
        std::array<std::array<double,static_cast<int>(Unit::Count)>,count_> classic{};
        Skills skills{};
        OrdnanceRules rules{};
        std::array<double,3> difficulty{};
    };
    std::shared_ptr<const Catalog> catalog_;
    std::array<WeaponSpec,count_> rows_{},waveRows_{};
    OrdnanceRules rules_{};
    WeaponFeelSet feel_{};
    std::array<Magazine,count_> magazines_{};
    std::map<std::pair<int,Weapon>,Rack> racks_;
    std::map<int,Skills> skills_;
    std::vector<Pending> pending_;
    bool ready_=false, priorPose_=false, supplying_=false;
    bool data210_=true, data212_=true, classic_=false;
    int difficulty_=1, rangeScale_=100, dropScale_=100, travelScale_=100;
    bool legacy211_=false;
    bool defense_=true,training_=false,fitted_=false,tableFire_=false,legacyDistances_=false,legacyScenario_=false;
    Vec3 prevPos_{};
    Vec3 wireRelease_{};
    Quat prevRot_{};
    Weapon lastWeapon_=Weapon::None;
    Unit carrier_=Unit::Scout;
    std::uint32_t randState_=1,launchSeed_=1;
    int nextId_=1, nextCourse_=1, lastStation_=0;
    double trigger_=0, supplyTime_=0, supplyPause_=0, supplyDelay_=0, supplyCooldown_=0;
    double nextBeat_=0;
    int duelId_=0, beat_=0;
    double randomUnit();
    void rebuildRows(bool changeTables);
    void advanceSkills(const CombatInput&);
    void breakLocks();
    void deflect(Shot&);
    void supply(const CombatInput&);
    void advanceGround(const CombatInput&, const std::vector<Target>&, const TerrainQuery&);
    void advanceDuel(const CombatInput&, const std::vector<Target>&, const TerrainQuery&);
    void enqueue(const CombatInput&, const std::vector<Target>&, const TerrainQuery&);
    void advancePending(const CombatInput&, const std::vector<Target>&, const TerrainQuery&);
    void updatePlayer(const CombatInput&, const std::vector<Target>&, const TerrainQuery&);
    void advancePlayer(const CombatInput&, std::vector<Target>&, const TerrainQuery&);
    void advanceEffects(const CombatInput&, const TerrainQuery&);
    void advanceWaves(const CombatInput&, const TerrainQuery&,const std::vector<Target>&);
    void damage(const Shot&, double value, Unit craft);
};
} // namespace air
