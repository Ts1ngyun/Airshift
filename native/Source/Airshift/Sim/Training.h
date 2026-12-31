// Local practice presets. Keeping the drills out of the arcade scoreboard
// preserves old personal bests and leaves free-flight threat settings alone.
#pragma once
#include "AirMath.h"
#include <iosfwd>
namespace air {
struct Training {
    static constexpr int strike=8,delivery=9,defence=10;
    static constexpr int count=6;
    static constexpr bool active(int mode){return mode>=strike&&mode<=defence;}
    static constexpr bool wing(int mode,int type){
        return mode==delivery?(type==0||type==2):mode==strike?type>=0&&type<=2:true;
    }
    static constexpr int stepCraft(int mode,int frame,int sign){
        for(int i=0;i<4;++i){frame=(frame+4+sign)%4;if(wing(mode,frame))break;}
        return frame;
    }
    int target=0,airdrop=5,location=1,speed=35,accuracy=55;
    bool moving=false,returnFire=true,manual=false;
    int gun=1,missile=0,sensitivity=100,scopeSensitivity=65;
    // Horizontal angles. Independent of cockpit calibration and physical aim.
    static constexpr int minFov=80,maxFov=120;
    int airFov=86,aaFov=96;
    int padLayout=0,deadzone=12;
    int aaHealth=100,heavyHealth=100,leadMode=1;
    bool evasive=true,standoff=false,takeover=false;
    int pattern()const{return standoff?2:int(evasive);}
    int sightPreset()const{return takeover?3:leadMode;}
    static constexpr const char* patternName(int k){
        return k==2?"挂远打击练习":k==1?"M 字进近":"直线进近";
    }
    void choosePattern(int k){
        standoff=k==2;evasive=k==1;
        // At 800-900 m the 700 m gun cannot reach. Main weapon remains editable.
        if(standoff)gun=1;
    }
    void chooseSight(int k){
        takeover=k==3;leadMode=takeover?2:k;
    }
    // Independent of the selected custom training map and saved workshop draft.
    bool iceland=false,invertTurret=false;
    const char* siteName(int n)const{
        return iceland?(n==0?"火山洞口":n==1?"海岸平地":"山崖边缘"):site(n);
    }
    // HP 0 means unlimited. A map's own "0 seconds" means disabled,
    // so keep that distinct from explicitly choosing instant replacement.
    static constexpr int authored=-2,never=-1,instant=0;
    static constexpr int delays[]={authored,never,instant,3,5,10,15,20,30,60};
    struct Rules {
        int hp=100,delay=authored;
        bool operator==(const Rules&)const=default;
        int next(int step,bool useMap)const{
            constexpr int count=int(sizeof(delays)/sizeof(delays[0]));
            const int start=useMap?0:1;
            for(int i=start;i<count;++i)if(delays[i]==delay)
                return delays[start+(i-start+(step>0?1:step<0?-1:0)+count-start)%(count-start)];
            return useMap?authored:3;
        }
        // Even an instant replacement gets its own tick and its own ID.
        int ticks(int normal)const{
            return delay==authored?normal:delay==never?0:std::max(1,int(std::lround(delay/dt)));
        }
    };
    Rules custom{},ground{100,3};
    static constexpr bool adjustable(int mode){return mode==2||mode==strike;}
    Rules& rules(int mode){return mode==strike?ground:custom;}
    const Rules& rules(int mode)const{return mode==strike?ground:custom;}
    static constexpr int healthSteps[]={25,50,75,100,125,150,200,0};
    static constexpr int stepHealth(int hp,int sign){
        for(int k=0;k<8;++k)if(hp==healthSteps[k])return healthSteps[(k+(sign>0?1:sign<0?7:0))%8];
        return 100;
    }
    static constexpr const char* leadName(int n){
        return n==3?"接管":n==2?"德穆兰 Pro":n==1?"德穆兰":"关闭";
    }
    bool operator==(const Training&) const=default;
    int type(int mode)const{return mode==delivery?airdrop:target;}
    int landscape(int mode)const{
        return mode==defence?3:mode!=delivery?0:location==0?1:location==2?2:0;
    }
    static constexpr Vec3 island{200.,-1136.,0.},strip{225.,222.,18.};
    static constexpr const char* site(int n){
        return n==0?"火山洞口":n==1?"机场平地":"临海悬崖";
    }
    void normalize(){
        target=std::clamp(target,0,count-1);airdrop=std::clamp(airdrop,0,count-1);
        location=std::clamp(location,0,2);speed=std::clamp(speed,5,85);
        accuracy=std::clamp(accuracy,0,100);gun=std::clamp(gun,0,1);
        missile=std::clamp(missile,0,1);sensitivity=std::clamp(sensitivity,10,250);
        scopeSensitivity=std::clamp(scopeSensitivity,10,160);
        airFov=std::clamp(airFov,minFov,maxFov);aaFov=std::clamp(aaFov,minFov,maxFov);
        custom.hp=stepHealth(custom.hp,0);ground.hp=stepHealth(ground.hp,0);
        custom.delay=custom.next(0,true);ground.delay=ground.next(0,false);
        aaHealth=stepHealth(aaHealth,0);heavyHealth=stepHealth(heavyHealth,0);
        padLayout=std::clamp(padLayout,0,3);deadzone=std::clamp(deadzone,0,40);
        leadMode=std::clamp(leadMode,0,2);
    }
    void write(std::ostream&)const;
    bool read(std::istream&,bool extended=true);
};
} // namespace air
