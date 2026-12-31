// Fire the actual AA gun using visible reticle movement, then replay every
// helicopter axis in a separate unassisted player Jet instance.
#include "TurretGuide.h"
#include "PilotReplay.h"
#include "Hangar.h"
#include <memory>
#include <iostream>
#include <iomanip>
#include <fstream>
#include <stdexcept>
namespace {
using namespace air;
namespace fs=std::filesystem;
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
struct Tests {
    RangeSession g;
    Options base;
    int count=0,replayed=0,blind=0;
    std::ofstream log,trace;
    Tests(const fs::path& dir,const fs::path& dest){
        fs::create_directories(dest);
        std::string error;
        if(!g.load(dir,error))throw std::runtime_error(error);
        hangar::firstFlight(base);
        base.course=Training::defence;base.volume=0;
        base.training.aaHealth=base.training.heavyHealth=0;
        base.training.chooseSight(2);
        log.open(dest/"escape.csv");trace.open(dest/"curve.csv");
        log<<std::fixed<<std::setprecision(3)
           <<"pattern,driver,gun_mm,fire,hp,actual_hits,burst_at_s,angle_at_hit_deg,angle_after_4s_deg,peak_angle_deg,bank_4s_deg,over_80_deg_after_s,redirects,player_ticks\n";
        trace<<std::fixed<<std::setprecision(4)
             <<"pattern,driver,gun_mm,fire,elapsed_s,distance_m,height_m,angle_deg,roll_deg,pitch_deg,roll_axis,pitch_axis,yaw_axis,collective_axis,hits,redirects,bank_time\n";
    }
    void trial(int pattern,int driver,int gun,int limit,int hp=0){
        auto o=base;auto& x=o.training;x.choosePattern(pattern);x.gun=gun;x.heavyHealth=hp;
        g.reset(o);
        auto& d=g.drill;
        const auto& t=g.traffic.targets.front();
        test::PilotReplay replay(g.jet,t);
        auto angle=[&](){return std::asin(clamp(dot((t.pos-g.jet.pos).unit(),g.jet.rot.up()),-1.,1.))/rad;};
        int shots=0,first=-1,third=-1,lastShot=-10000,previousRedirect=-10000;
        double start=0.,peak=-90.,at4=0.,bank=0.,safe=-1.,opposite=0.,side=1.,maxLevel=-1.,minLevel=1.e5,lowGap=1.e5,highGap=0.;
        const bool expected=limit==3||limit==0;
        std::cerr<<"trial "<<pattern<<" "<<driver<<" "<<gun<<" "<<limit<<" "<<hp<<"\n";
        for(int i=0;i<120*39&&!g.finished();++i){
            // -1 never fires, -2 separates three real impacts by more than
            // one burst window. Zero means sustained fire with actual heat.
            const bool permission=limit==0||(limit>0&&shots<limit)||
                                  (limit==-2&&shots<3&&i-lastShot>168);
            auto c=exercise::track(g,permission);
            if(driver==1){
                const bool stop=d.groundPoint.x-d.pad.x>=17.;
                c.flight.throttle=stop?0.:1.;c.flight.brake=stop;
            }else if(driver==2){c.flight.throttle=.45;c.flight.yaw=.76;}
            const int past=d.redirects;
            g.step(c);
            replay.step(g.terrain,d.pilot.input,t);
            for(auto& e:g.ord.events)if(!e.enemy&&e.kind==EventKind::Launch){++shots;lastShot=i;}
            if(d.damageTicks>=3&&third<0)third=i;
            if(d.bursts&&first<0){
                first=i;start=angle();side=d.committedSide;
                check(third==i&&d.damageTicks>=3,"burst before actual third body hit");
                if(driver==1&&!pattern)check(std::abs(d.hullPitch/rad)>10.,"ramp not exercised");
            }
            if(d.redirects>past){
                check(i-previousRedirect>=316&&first>=0&&i-first>=316,"uncommitted bank reversal");
                previousRedirect=i;
            }
            if(first<0){
                if(!expected&&i>120*24)break;
                continue;
            }
            const double elapsed=(i-first)*dt;
            peak=std::max(peak,angle());
            if(angle()>80.5&&safe<0.)safe=elapsed;
            if(i-first<=480)bank=std::max(bank,std::abs(d.bank/rad));
            if(i-first==480)at4=angle();
            if(d.redirects==1)opposite=std::max(opposite,-side*d.bank/rad);
            maxLevel=std::max(maxLevel,d.level);minLevel=std::min(minLevel,d.level);
            lowGap=std::min(lowGap,d.gap);highGap=std::max(highGap,d.gap);
            if(hp==0&&gun==1&&(i-first)%12==0){
                const auto& a=d.pilot.input;
                trace<<pattern<<','<<driver<<",30,"<<limit<<','<<elapsed<<','<<d.gap<<','<<d.level<<','<<angle()<<','<<d.bank/rad<<','<<d.attitude/rad<<','<<a.roll<<','<<a.pitch<<','<<a.yaw<<','<<a.throttle<<','<<d.damageTicks<<','<<d.redirects<<','<<d.bankStarted<<'\n';
            }
            if(elapsed>=(pattern==2?9.:19.))break;
        }
        log<<pattern<<','<<driver<<','<<(gun?30:20)<<','<<limit<<','<<hp<<','<<d.damageTicks<<','<<(first<0?-1.:first*dt)<<','<<start<<','<<at4<<','<<peak<<','<<bank<<','<<safe<<','<<d.redirects<<','<<replay.ticks<<'\n';
        log.flush();++count;replayed+=replay.ticks;
        if(limit!=0)check(d.damageTicks==(limit==-2?3:std::max(0,limit)),"wrong number of real hits");
        if(!expected){check(first<0&&!d.bursts&&!d.redirects,"single hits or near misses initiated burst");return;}
        check(first>=0&&bank>=45.&&bank<75.,"missing or unstable break");
        if(limit==3)check(d.bursts==1&&!d.redirects,"extra reversal after cease fire");
        if(pattern==2){
            check(lowGap>=800.&&highGap<=900.&&minLevel>400.&&maxLevel<600.,"standoff lost range or height");
            check(peak>start+2.&&safe<0.,"standoff missing climbing slip");
        }else{
            check(at4>start+1.&&safe>0.&&safe<=18.&&peak>83.,"did not cross chassis elevation limit");
            ++blind;
            if(!limit&&!driver&&gun&&pattern==1)check(d.redirects>=1&&opposite>=30.,"no return bank after fresh hits");
        }
    }
    void run(){
        for(int limit:{-1,1,2,-2})trial(1,0,1,limit);
        for(int pattern:{0,1})for(int driver:{0,1,2})for(int gun:{0,1})trial(pattern,driver,gun,3);
        for(int driver:{0,1,2})trial(1,driver,1,0);
        trial(1,0,1,3,100);trial(2,0,1,3);trial(2,0,1,0);
        check(log&&trace,"write");
        std::cout<<"PASS "<<count<<" gun trials, "<<blind<<" entries past the elevation limit, "<<replayed<<" player ticks\n";
    }
};
}
int main(int argc,char** argv){
    try{if(argc!=3)return 2;std::make_unique<Tests>(argv[1],argv[2])->run();}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
