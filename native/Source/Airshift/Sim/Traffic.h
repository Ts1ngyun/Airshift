// Airshift | seeded courses and actor movement. See Docs/TRAFFIC.md.
#pragma once
#include "Controls.h"
#include "Ordnance.h"
#include "Terrain.h"
#include "Dogfight.h"
#include "RoutePilot.h"
#include <map>
#include <array>
#include <optional>

namespace air {

struct Traffic {
    std::vector<Target> targets; // Ordnance owns hp changes. Do not reorder between ticks.
    bool marked=false;          // Host sets before step. Shortens only time between cues.
    Dogfight rivalPilot;
    std::map<int,RoutePilot> pilots;
    void pushAircraft(int id,Vec3 shift,Vec3 impulse,const Strike&);
    int wave=0,duelShot=0,activeType=0;
    double next=0;              // Seconds to the nearest scheduled release attempt.
    std::uint64_t ticks=0;
    struct NextLife {
        int waiting=0;
        double remaining=0.;  // Zero while all due positions are occupied.
        Unit kind=Unit::Light;
    };
    NextLife nextLife()const;

    void reset(const Terrain& terrain,const Options& options,bool classic=false,std::optional<Vec3> spawn={},
               const Jet* pilot=nullptr);
    // Call once immediately before Ordnance::step. Its one-tick hooks update
    // ground/air actors, then the single wave clock and same-frame release.
    void step(const Terrain&,const Options&,const Jet&,const Ordnance&,CombatInput&);

private:
    enum class Job { Road, Board, Flyby, AA, Designator, AirPatrol, Rival, Crew, Personal };
    struct Leg {
        std::size_t road=0;
        int sign=1;
        double at=0,from=0,to=0,pause=0,travel=0,elapsed=0,yaw=0,delta=0;
        bool planned=false;
    };
    struct Actor {
        Job job=Job::Board;
        int index=0,respawn=0,card=0;
        bool blocked=false;
        void retry(int ticks=60){blocked=true;respawn=ticks;}
        Vec3 origin{},swing{},entry{};
        double age=0,phase=0,height=0,yaw=0,pitch=0,roll=0,speed=0,rate=0;
        double bankRate=0.,climb=0.,extend=0.;
        double hiddenHP=-1; // Save wounds while a linked optional card is disabled.
        Leg leg;
    };
    MapLayoutPtr personal;
    bool custom=false;
    Training::Rules rules{};
    int delayFor(const Actor&)const;
    bool replaceRoad(const Terrain&,Actor&,Target&,Vec3);
    bool replacePost(const Terrain&,const Actor&,Target&,Vec3)const;
    void spawnRoute(const Terrain&,size_t,Vec3 pilot);
    void stepRoutes(const Terrain&,const Options&,const Jet&);
    int localMask(int bits)const;
    std::vector<Actor> actors;
    std::vector<std::vector<double>> distances;
    std::optional<Jet> companion;
    double loopTime=0,loopAngle=0,settle=0,loopAfter=13;
    std::uint32_t rng=1;
    int freshID=1,mask=-1,cycle=0,session=-1,level=1,lesson=-1;
    double angle=0,paceScale=1,aaTime=4.5,roadTime=3.9;
    bool classicScore=false,fixedStart=false;

    double random();
    Target& add(Unit,Job,Vec3,int index=0);
    void setupRange(const Terrain&);
    void setupAA(const Terrain&,Vec3 player,bool fixedWing);
    void enterRival(const Terrain&,const Options&,Vec3 player,const Jet* pilot);
    void selectCards(const Terrain&,const Options&,Vec3 player,int bits);
    void plan(const Terrain&,Actor&,const Target&,bool first);
    void roadPose(const Terrain&,Actor&,Target&);
    void moveRoad(const Terrain&,Actor&,Target&);
    void flyRoute(const Terrain&,Actor&,Target&,bool start);
    void steerAir(const Terrain&,Actor&,Target&,Vec3 goal,double topRate,double speed,double z,bool combat);
    void pilotRoute(const Terrain&,const Jet&,Actor&,Target&);
    void movePatrol(const Terrain&,Vec3 player,Actor&,Target&,bool start);
    void moveRival(const Terrain&,const Options&,const Jet&,Actor&,Target&);
    void moveActors(const Terrain&,const Options&,const Jet&);
    void advanceAA(const Terrain&,Vec3 player);
    void advancePatrol(const Terrain&,Vec3 player);
    void schedule(const Terrain&,const Ordnance&,CombatInput&,bool rival);
    void resolve(const Ordnance&,bool rival);
    void defer(const Ordnance&,int type,bool rival);
    const Target* activeAA(const Terrain&,const Ordnance&,Vec3 player,int type) const;
    bool request(const Terrain&,const Ordnance&,CombatInput&,int type,int designator);
};

} // namespace air
