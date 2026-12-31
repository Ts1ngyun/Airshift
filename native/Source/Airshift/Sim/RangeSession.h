#pragma once
#include "Traffic.h"
#include "Arcade.h"
#include "Drills.h"
#include "DeliveryRig.h"
#include "Loadout.h"
#include "ImpactView.h"
#include "WarningView.h"
#include "FlightAudio.h"
#include "Effects.h"
#include "AirframeContact.h"
#include <deque>

namespace air {

// Render frames consume whole ticks and interpolate the last pair. Time is
// discarded only after a 250 ms discontinuity such as a breakpoint or refocus.
struct FixedClock {
    double fraction=0, skipped=0;
    int advance(double seconds) {
        double use=clamp(seconds,0,.25);
        skipped+=std::max(0.,seconds-use);
        fraction+=use*120;
        const int ticks=int(fraction+1.e-8);
        fraction=std::max(0.,fraction-ticks);
        return ticks;
    }
};
bool requiresRestart(const Options& a,const Options& b);
const char* modeName(JetMode m);

struct RangeSession {
    bool load(const std::filesystem::path& dir,std::string& error);
    void reset(const Options& settings,MapLayoutPtr personal={});
    void configure(const Options& settings);
    void step(Command input,const std::vector<ThreatRequest>* extra=nullptr);
    static constexpr int releaseTicks=132,confirmTicks=66;
    int releaseFrame=0;
    bool showingCrash() const {return !alive()&&damage.weapon==Weapon::Crash&&contact.event&&opt.effects;}
    // The native and UE hosts already support a skippable presentation
    // tail. A last-shot win uses it without recording input or ticking AI.
    bool releasing() const {
        if(showingCrash())return releaseFrame<releaseTicks;
        return alive()&&ended()&&killTime==ord.time&&opt.volume>0&&releaseFrame<confirmTicks;
    }
    void advanceCrash();
    // Local mesh copy only, populated during the short post-impact view.
    void crush(std::vector<Vertex>& vertices,const Transform& local) const;
    bool alive() const {return ord.hp>0;}
    bool ended() const {
        if(arcade.active())return arcade.done();
        if(drill.active()&&(!drill.strike()||drill.done()))return drill.done();
        return !coached()&&opt.duration>0&&ord.time>=double(opt.duration);
    } // flight.js:1262
    bool finished() const {return !alive()||ended();}
    bool inLesson() const {return opt.course==4;}
    bool coached()const{return inLesson()&&!opt.legacy212&&!opt.legacy211&&!opt.legacyFlight;}
    bool duel() const {return opt.course==3||(inLesson()&&opt.lesson>=6&&opt.lesson<=14);}
    Unit craft() const {return drill.aa()?Unit::AA:Unit(opt.aircraft);}
    Weapon selected() const {return loadout(opt,second);}
    Camera camera(double fraction=1.) const;
    bool rivalReplay() const {
        return opt.course==3&&!opt.legacy212&&!opt.legacy211&&!opt.legacyFlight;
    }
    bool watchingRival() const {
        const auto& opponent=traffic.rivalPilot;
        return rivalReplay()&&opponent.thinking&&opponent.body.loaded()&&!opponent.rack.empty()&&
               !showingCrash()&&!traffic.targets.empty()&&traffic.targets.front().id==opponent.source&&
               traffic.targets.front().hp>0.;
    }
    Camera displayCamera(double fraction=1.,int pixelHeight=0,int pixelWidth=0,int observer=0) const;
    const Target* actor(int id) const;
    bool visible(const Target& target,const Camera& eye) const;
    std::string task(const Pilot& pilot) const;
    Transform nozzle(const Camera& camera,const FlightModels& models) const;
    Motion animation(const Camera& camera,double fraction) const;
    std::vector<uint32_t> mapImage(int side=512) const;

    Terrain terrain;
    Jet jet;
    AirframeContact contact;
    AirCue cue{};
    struct TouchPair {int a=0,b=0;double until=0.;};
    std::vector<TouchPair> contactPairs;
    void aircraftContacts(CombatInput&,Vec3 before,Quat startRot,double startBlend);
    ImpactView impact;
    WarningView warning;
    Traffic traffic;
    Arcade arcade;
    Drills drill;
    Ordnance ord;
    FlightAudio audio;
    Effects fx;
    Options opt;
    Command last;
    std::array<std::int16_t,FlightAudio::framesPerTick*FlightAudio::channels> pcm{};
    std::deque<CombatEvent> history;
    std::vector<Target> previous;
    bool second=false,returning=false,grounded=false,mapOpen=false,demo=false;
    bool high=false;
    double previousPhase=0;
    // flight.js:1212-1221. Sample by elapsed time, independent of render rate.
    double sampleIn=0,peak=0;
    std::deque<double> altitudeTrail;
    std::deque<Vec3> mapTrail;
    int station=0,ping=0,score=0,lessonBits=0;
    double agl=0,hoverTime=0,markedLeft=0,nextMark=0,pingLeft=0,modeRejected=0;
    double gear=0,rollMetres=0;
    double groundClearance() const;
    double lastHit=-10,lastDamage=-10,killTime=-10,serviceTime=-10,lastPing=-10;
    CombatEvent hit{},damage{},service{};
    Vec3 waypoint{};
    bool passed=false,miss=false;
    struct PracticeStep {
        int phase=0,target=0;
        double since=0.,height=0.,heading=0.,timeOn=0.,startSpeed=0.,crest=0.,travel=0.,lastAngle=0.;
        Vec3 anchor{},entry{};
        bool left=false,hasFired=false;
        // Measured by the grader after the step. Demonstrations and live
        // pilots share this state and identical completion criteria.
        double lastYaw=0.,sweep=0.,pitchArc=0.,grace=0.,peakSpeed=0.;
        double lastRound=-50.,lastHit=-50.,control=0.,view=0.;
        int bursts=0,goodHits=0,rounds=0;
    } courseStep;
    std::string progress()const;
    std::string lessonReadout()const;
    std::uint64_t ticks=0;
private:
    int baseScore=0;
    int lessonTag=0;
    double lessonPeak=0,flareDemonstration=0;
    double rollSum=0,sessionStartHeading=0;
    double previousGear=0,previousRollMetres=0;
    bool gearDown=false;
    bool markHeld=false,selectHeld=false,flareHeld=false,repairHeld=false;
    bool flyLesson(Command&)const;
    void measureLesson();
    std::string coachHint(const Pilot&)const;
    void commandDemo(Command& input) const;
    void lessonCheck();
    void combatLesson(Command&)const;
    void gradeCombat();
    std::string combatHint(const Pilot&)const;
    void spot(const Camera& camera);
    void highThreat(int currentScore);
    void collect();
};
} // namespace air
