#pragma once
#include "Controls.h"
#include <string>
#include <array>
namespace air::hangar {
// Keep courses 0 and 1 for old tapes. Challenges share the fourth tab.
struct Preset {const char* name;int mask;bool aa=false,road=false;};
inline constexpr int field=1|2|32|512;
inline constexpr Preset presets[]={
    {"来袭全关",0},{"模拟实战",field|4|16,true},{"模拟实战（无 AA）",field},
    {"我全都要",1023,true,true},{"毒刺与线控",1|64},{"步兵混合",1|2|8|32|64|512},
    {"防空车",4|16,true},{"机载",128|256},{"镭射协同",2|8|512}};
inline constexpr int presetTotal=int(std::size(presets));
inline constexpr int classes=17;
inline constexpr int classCount(int frame){return frame==0?classes:9;}
std::string keyLine(const Pilot&,int lesson);
enum class Pick {Aircraft,Course,Preset,Main,Alt,Opponent,Style,Fire,Lesson,Level,Time,Loadout,Tier,StingerTime,Target,Speed,Moving,ReturnFire,Accuracy,Location,Manual,MainAA,AltAA,AAHealth,HeavyHealth,LeadMode,Evasive,DropMap,MapDetail,RivalStore,SwarmMap,PlayerHealth,Respawn};
int preset(const Options& o);
void apply(Options& o,int group);
void firstFlight(Options& o);
void open(Options& o);
void change(Options& o,Pick fieldId,int value);
const char* title(int craft,int lesson);
const char* tip(int craft,int lesson);
// A hangar-only orbit. It is never saved in the pilot or the input tape.
struct Orbit {
    double yaw=0.,height=0.,scale=1.,time=-1.;
    int x=0,y=0;
    bool held=false;
    void drag(int px,int py,double unit,double clock,bool begin);
    void zoom(int wheel);
};
Camera preview(Camera c,int craft,double aspect,double seconds,const Orbit& rig={},bool briefing=false);
} // namespace air::hangar
