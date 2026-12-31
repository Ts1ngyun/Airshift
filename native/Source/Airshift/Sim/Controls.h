#pragma once
#include "Jet.h"
#include "Training.h"
#include "WeaponFeel.h"
#include <array>
#include <string>
#include <bitset>
#include <vector>
#include <iosfwd>

namespace air {
// VK codes are the stable, platform-neutral on-disk identifiers for this Win64 project.
enum class Act { More, Less, Left, Right, RollL, RollR, Down, Up, Power, Boost, Mode, Level, Look, Map,
                 Primary, Secondary, Toggle, Shoot, Zoom, Mark, Flare, Repair, Seat, Restart, Pause, Help, Count };
inline constexpr size_t actionCount=size_t(Act::Count);
inline constexpr std::array gunnerActions{
    Act::More,Act::Less,Act::Left,Act::Right,Act::Power,Act::Seat,Act::Zoom,Act::Mode,
    Act::Primary,Act::Secondary,Act::Toggle,Act::Shoot,Act::Mark,Act::Repair,
    Act::Map,Act::Restart,Act::Pause,Act::Help};
constexpr bool gunnerAction(Act id){for(auto a:gunnerActions)if(a==id)return true;return false;}
using Keys=std::array<std::array<int,2>,actionCount>;
inline constexpr int presetCount=6; // Stable PC, author, custom IDs, then default, Windows A/B.
struct RawInput {
    std::bitset<256> down{},pressed{},pending{};
    double dx=0,dy=0;
    double lx=0,ly=0,rx=0,ry=0,lt=0,rt=0;
    unsigned pad=0,padPressed=0;
    bool connected=false;
    int device=-1;
    // Window coordinates and held/click information for menus.
    int pointerX=-1,pointerY=-1,wheel=0;
    bool active(int vk) const{return vk>0&&vk<256&&(down[vk]||pressed[vk]||pending[vk]);}
    bool edge(int vk) const{return vk>0&&vk<256&&pressed[vk];}
    // Timestamps use one monotonic seconds clock. Zero means an untimed source.
    void key(int vk,bool held,double time=0);
    void move(double x,double y,double time=0);
    void padDevice(int id);
    void padButton(unsigned mask,bool held){
        if(held){padPressed|=mask&~pad;pad|=mask;}
        else pad&=~mask;
    }
    // Navigation is sampled every frame. Keep short taps and mouse deltas
    // for flight until a physics tick can use them, without repeating F keys.
    void deferFlight(){pending|=pressed;pressed.reset();wheel=0;}
    void consumed();
private:
    friend struct Pilot;
    struct KeyEvent { double time; int code; bool held; uint64_t order; };
    struct Motion { double time,x,y; uint64_t order; };
    std::vector<KeyEvent> events;
    std::vector<Motion> pointer;
    std::bitset<256> timed{},sampled{};
    size_t nextKey=0,nextMove=0;
    uint64_t sequence=0;
    bool sampling=false;
};
struct Command {
    JetInput flight{};
    bool fire=false,flare=false,repair=false,mark=false,map=false;
    int select=0;
    int demo=0;
    bool operator==(const Command& b) const;
};
struct Options {
    int aircraft=0, course=0, opponent=0, lesson=0, difficulty=1;
    bool stingerFree=false;
    Training training{};
    bool highMaps=true; // Optional built-in near meshes. Never changes ballistics or replay IDs.
    int challengeTier=1; // independent from the three standard training difficulties
    std::array<int,4> primary{0,1,0,0},secondary{0,0,0,0};
    int threats=(1<<0)|(1<<6);
    bool gunsAA=false, gunsRoad=false, showTypes=true;
    int accuracy=55,markDelay=45,skillMap=0,spawnHeight=0;
    bool enemyFire=true;
    // P3/P4 retain the original exercise. The new hangar explicitly opts in.
    bool fittedGuidance=false;
    int rivalStore=2; // AI F-45A only: 70 mm / radar / air-to-air
    bool flightAssist=true,spaceSwarm=false;
    int encounter=0; // Round variation. Stored on tape without changing the saved seed.
    bool mappedSwarm()const{return course==5&&spaceSwarm;}
    bool legacy215=false; // Tapes through 13 use the original AA servo and duel policy.
    bool legacy214=false; // Tape 12 and earlier preserve the old F-45A brake and pursuit decisions.
    bool legacy213=false; // Replay only. Keep historical hover timing on tape 11 and older.
    bool legacy212=false; // Playback only. 0.2.11 and earlier use the original pilot, lessons and repair.
    bool legacy211=false; // Playback only. Tape 9 used the older turn and encounter logic.
    bool legacyFlight=false; // Tape 3 to 8 preserve the old merge, firing and VTOL paths.
    bool legacyScenario=false; // Tapes 3 to 6 keep their route and old steering rules.
    bool legacyDistances=false; // Tape 3/4/5 playback only. A live pilot always uses the current rows.
    bool legacyContact=false; // recording metadata only, never inherited by a live settings profile
    bool tableFire=true;  // live profiles migrate, P3 to P5 recordings keep the old launch model.
    std::array<JetConfig,4> craft{};
    int preset=0,padLayout=0,audioBank=0,volume=38,quality=0,limit=120,deadzone=12;
    bool padInvert=false,vsync=true,hints=true,effects=true,telemetry=false,readNotice=false;
    bool mapNorth=true;
    bool classicScore=false,showArc=true,defense=true,cockpit=true;
    int startRange=0,rangeScale=100,dropScale=100,travelScale=100,duration=120,mapSpan=300;
    // Retain the saved scale index. The gunner needs a close map for the
    // four short ramps. Hiding the disc still leaves the full chart available.
    int mapRadius()const{
        if(course!=Training::defence||!mapSpan)return mapSpan;
        return mapSpan==300?110:mapSpan==450?160:mapSpan==700?250:360;
    }
    int rivalStyle=1,groundPace=100,wavePace=100,waveScale=100,lockStrength=100;
    std::array<int,10> waveSpeeds{}; // settings.js:32-43. Index zero is unused.
    WeaponFeelSet feel{};
    std::array<WeaponFeel,2> airGround{}; // F-45A, AH-1035D. MH-33D keeps legacy slot 10.
    int groundSlot() const {return aircraft==0?0:aircraft==2?1:-1;}
    WeaponFeel& feelFor(int k){return k==10&&groundSlot()>=0?airGround[groundSlot()]:feel[k];}
    const WeaponFeel& feelFor(int k)const{return k==10&&groundSlot()>=0?airGround[groundSlot()]:feel[k];}
    WeaponFeelSet fittedFeel() const {auto out=feel;out[10]=feelFor(10);return out;}
    uint32_t seed=213;
    std::array<int,4> heights{};   // settings.js profileOf and selectFrame
    std::array<int,4> savedAxes{}; // settings.js syncPresetAxes
    Options();
    void normalize();
    void setAircraft(int index);
    void write(std::ostream& out) const;
    bool read(std::istream& in,bool live=false);
};
enum class PlanKind : int { Sensitivity, Bindings, Vehicle };
inline constexpr int planCount=4;
struct PilotPlan {
    std::string name,data;
    bool ready() const {return !data.empty();}
};
using PlanShelf=std::array<std::array<PilotPlan,planCount>,3>;
struct Pilot {
    struct MountInfo {
        bool heat=false,gravity=false;
        int angle=0,lock=0,lock210=0,limit=0,limit210=0;
    };
    std::array<MountInfo,WeaponFeelSet{}.size()> mounts{};
    Options opt;
    Keys bindings[presetCount+2]{}; // Two additional rotor variants for the Windows snapshots.
    Keys gunnerKeys{};
    bool gunner()const{return opt.course==Training::defence;}
    int bindingRows()const{return gunner()?int(gunnerActions.size()):int(actionCount);}
    Act bindingAt(int row)const{
        if(row<0||row>=bindingRows())return Act::Count;
        return gunner()?gunnerActions[size_t(row)]:Act(row);
    }
    bool skipLessonNotice=false;
    // Language is a local UI preference. Each host opts in when it has the
    // alternate copy installed. Neither flag is part of Options or tapes.
    bool languageMenu=false,catChinese=false;
    bool custom=false,fxaa=true; // Display preference lives outside the replay stream.
    bool load(const std::filesystem::path& flight,const std::filesystem::path& profile);
    bool save(const std::filesystem::path& profile) const;
    const Keys& mapping() const;
    bool held(const RawInput& r,Act a) const;
    bool edge(const RawInput& r,Act a) const;
    std::string label(Act a) const;
    std::string lessonKey(Act a,bool compact=false) const;
    void setPreset(int n);
    // Named slots stay local to the pilot. Tapes only serialize the actual
    // active options and input samples, never names or other personal slots.
    PlanShelf plans{};
    std::array<int,3> selectedPlan{{0,0,0}};
    static bool cleanName(std::string& utf8);
    static bool hasFactory(PlanKind kind,int index);
    const PilotPlan& plan(PlanKind kind,int index) const;
    int activePlan(PlanKind kind) const;
    std::string currentPlan(PlanKind kind) const;
    bool storePlan(PlanKind kind,int index,std::string title);
    bool renamePlan(PlanKind kind,int index,std::string title);
    bool usePlan(PlanKind kind,int index);
    bool resetPlan(PlanKind kind,int index);
    bool cyclePlan(PlanKind kind,int direction);
    std::string exportPlan(PlanKind kind) const;
    void refreshPlans();
    bool rebind(Act a,int slot,int key);
    Command sample(const RawInput& r,int ticks=1);
    Command sampleTick(RawInput& r,int ticks,int index,double end,double fraction,bool inSeat=false);
    void detachPad(){armed=seatDown=modeDown=false;}
private:
    PlanShelf factory_{};
    PlanShelf groundPlans_{},groundDefaults_{};
    std::array<int,3> groundSelected_{};
    bool groundPlan(PlanKind group)const{return gunner()&&group!=PlanKind::Vehicle;}
    void readGroundPlans(std::istream&);
    void writeGroundPlans(std::ostream&)const;
    Command groundInput(const RawInput&,const std::bitset<256>&,double,double);
    bool applyPlan(PlanKind kind,const std::string& text);
    void readPlans(std::istream& in);
    void writePlans(std::ostream& out) const;
    bool armed=false,seatDown=false,modeDown=false;
    int lastLayout=-1,lastDevice=-1,lastAircraft=-1,lastDeadzone=-1;
    bool lastInvert=false;
    Command dispatch(const RawInput& r,const std::bitset<256>& keys,double x,double y);
};
std::string keyName(int vk);
const char* actionName(Act a);
const char* courseName(int course);
const char* frameName(int frame);
const char* presetName(int preset);
const char* lessonName(int index);
int limitAt(int i);
int limitIndex(int value);

struct Tape {
    Options start;
    std::vector<Command> data;
    struct Edit { size_t tick; Options settings; };
    std::vector<Edit> edits;
    std::uint64_t mapKey=0; // Tapes with a personal map need the same positions and routes.
    bool save(const std::filesystem::path& file) const;
    bool load(const std::filesystem::path& file);
};
} // namespace air
