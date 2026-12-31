// Optional local challenges. All shots still go through Ordnance.
#pragma once
#include "Controls.h"
#include "Ordnance.h"
#include "Terrain.h"
#include <array>

namespace air {
struct Arcade {
    static constexpr int swarm=5,coast=6,blockade=7,maxGates=28;
    static bool supported(int mode){return mode>=swarm&&mode<=blockade;}
    struct Rules {
        int seconds=0,quota=0,personnel=0,starStep=0,rings=0;
        double radius=0,spacing=0;
    };
    static Rules rulesFor(int mode,int tier,int aircraft,int pace=100);
    static const char* routeName(int mode,int tier,bool space=false);
    static std::array<Vec3,66> spaceFormation();
    static double gunAccuracy(int craft,int tier,int accuracy);
    static std::array<Vec3,66> formation(int count,std::uint32_t seed,bool archived=false);
    struct Gate {
        Vec3 centre{};
        double radius=0;
        // 0 untouched, 1 missed, 2 cleared, 3 centre
        int result=0;
        Vec3 normal{1,0,0},side{0,1,0},up{0,0,1};
        // Project the exact crossing into the aperture. Units are metres.
        double offsetSide=0,offsetUp=0;
        double mark(Vec3 p)const{return dot(p-centre,normal);}
        Vec3 point(double right,double high,double depth=0.)const{
            return centre+side*right+up*high+normal*depth;
        }
    };
    enum class Finish { Flying, Won, Down, Time, Short };
    int mode=0,tier=1,craft=0;
    Rules rules;
    Vec3 start{},focus{};
    double heading=0,speed=-1;
    std::array<Gate,maxGates> gates{};
    int cursor=0,cleared=0,centres=0,chain=0,peak=0,gunHits=0,gunShots=0;
    int peakIncoming=0,launched=0,dodges=0,kills=0,points=0,bonus=0;
    int live=0,available=0,nearest=-1,cameraPost=-1;
    double elapsed=0,penalty=0,signalAt=-10,chainAt=-10;
    bool scattered=false;
    bool protectedLow=false,unlimited=false,legacy=false,recovering=false;
    int observing=0,inLockBand=0; // Visible active posts. No countdown or RWR on detection.
    Finish finish=Finish::Flying;
    bool active()const{return supported(mode);}
    bool done()const{return finish!=Finish::Flying;}
    bool won()const{return finish==Finish::Won;}
    bool race()const{return mode==coast||mode==blockade;}
    int progress()const{return race()?cleared:dodges;}
    int rating()const;
    double remaining()const{return std::max(0.,rules.seconds-elapsed-penalty);}
    const Gate* goal()const{return cursor<rules.rings?&gates[cursor]:nullptr;}
    void reset(const Options&,const Terrain&,std::vector<Target>&);
    void arm(const Terrain&,const Options&,const Ordnance&,std::vector<Target>&,CombatInput&);
    // Call exactly once after ordnance is resolved. Passing the source list by
    // reference allows a destroyed or spent launcher to cool down visibly.
    void advance(Vec3 before,Vec3 now,const Ordnance&,const std::vector<Target>&);
    double elevation(int index,Vec3 at,Vec3 player)const;
    void guide(Surface& solid,Surface& glow,Vec3 camera,double clock)const;
private:
    struct Post {
        Vec3 at{};
        double ready=0,depart=-1,wake=-1;
        double scanAfter=0;
        bool sees=false;
    };
    static constexpr int maxPosts=66;
    std::array<Post,maxPosts> posts{};
    int stride=5;
    int serial=0,rotation=0,salvoID=0;
    double retry=0.;
    void deploy(std::vector<Target>&,int);
    void schedule(const Terrain&,const Ordnance&,const std::vector<Target>&,CombatInput&);
    void crossing(Vec3 before,Vec3 now);
};

// No names or pilot settings in this file. Buckets are separate for each
// airframe, challenge and difficulty. Replays never submit a result.
struct FlightBook {
    struct Entry {int points=0,stars=0;};
    static constexpr int previousCount=3*3*4,count=previousCount+3*4;
    std::array<Entry,count> entries{};
    bool improved=false,failed=false;
    int previous=0;
    static int key(int mode,int tier,int craft,bool space=false);
    Entry best(int mode,int tier,int craft,bool space=false)const;
    bool read(const std::filesystem::path& file);
    bool submit(const std::filesystem::path& file,const Arcade& round);
};
}
