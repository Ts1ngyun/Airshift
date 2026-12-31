// All full-round scenarios below steer the actual turret at 120 Hz. The
// fixture cannot set the aim vector or bypass shot creation and collision.
#include "TurretGuide.h"
#include "Hangar.h"
#include "Settings.h"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <filesystem>
namespace {
using namespace air;
using W=Weapon;
using E=EventKind;
namespace fs=std::filesystem;
int checks=0;
void require(bool ok, const std::string& why){
    ++checks;
    if(!ok)throw std::runtime_error(why);
}
bool near(double a,double b,double tolerance=.00001){return std::abs(a-b)<=tolerance;}
struct Exercise {
    RangeSession g;
    Options base;
    std::ofstream track,aim;
    Exercise(const fs::path& data,const fs::path& out){
        fs::create_directories(out);
        std::string error;
        require(g.load(data,error),error);
        hangar::firstFlight(base);
        base.course=Training::defence;base.training.heavyHealth=base.training.aaHealth=0;
        base.volume=0;
        track.open(out/"track.csv");aim.open(out/"aim.csv");
        track<<std::fixed<<std::setprecision(7)
             <<"scenario,time_s,x_m,y_m,level_m,phase,move,bank_deg,range_m,AA_hp,Heavy_hp\n";
        aim<<std::fixed<<std::setprecision(7)
           <<"scenario,gun,mode,seconds,shots,hits,pro_shots,pro_hits,dealt,received\n";
    }
    void profile(){
        using namespace air::hangar;
        for(int hull:Training::healthSteps)for(int enemy:Training::healthSteps){
            Options a=base;
            change(a,Pick::AAHealth,hull);change(a,Pick::HeavyHealth,enemy);
            for(int mode=0;mode<=2;mode++){
                change(a,Pick::LeadMode,mode);
                std::stringstream stream;a.write(stream);Options b;
                require(b.read(stream)&&b.training==a.training,"P9 drill options roundtrip");
            }
            g.reset(a);
            require(g.ord.hp==(hull?hull:100)&&g.ord.unlimited==!hull&&
                    g.traffic.targets.front().hp==(enemy?enemy:100)&&
                    g.traffic.targets.front().unlimited==!enemy,"spawn durability");
            auto changed=a;changed.training.aaHealth=Training::stepHealth(hull,1);
            require(requiresRestart(a,changed),"health must restart");
            changed=a;changed.training.leadMode=0;
            require(!requiresRestart(a,changed),"optic stays live");
            g.step({});g.configure(changed);
            require(g.ticks==1&&g.drill.leadMode==0&&!g.finished(),"optic did not apply");
            for(int i=0;i<3;i++){
                Command c;c.flight.mode=true;
                g.step(c);g.step(c);g.step({});
                require(g.drill.leadMode==(i+1)%3&&g.opt.training.leadMode==0,"held sight mode or altered preset");
            }
            require(!g.drill.lead.visible,"lead remains on after disabling");
        }
        auto limited=base;limited.training.aaHealth=150;limited.training.heavyHealth=200;
        g.reset(limited);
        CombatInput input;input.pos={0,0,800};input.mapRule=-1;input.repair=true;
        std::vector<Target> vacant;
        auto sample=g.ord;
        sample.hp=137.;
        for(int i=0;i<245;++i){sample.step(input,vacant);input.repair=false;}
        require(near(sample.hp,150.),"quick repair must respect 150 HP");
        auto invalid=base;
        invalid.training.aaHealth=-30;invalid.training.heavyHealth=999999;invalid.training.leadMode=5;
        invalid.normalize();
        require(invalid.training.aaHealth==100&&invalid.training.heavyHealth==100&&invalid.training.leadMode==2,"invalid profile");
    }
    void run(bool evasive,int gun,int mode){
        auto settings=base;
        auto& x=settings.training;x.evasive=evasive;x.gun=gun;x.leadMode=mode;
        g.reset(settings);
        int hits=0,shots=0,missed=0,latched=0,active=0;
        double received=0,dealt=0,apex=0,trough=1000,minimum=1000,maximum=0;
        double left=0,right=0,angle=0,baseline=0;
        int inCover=0;bool interrupted=false;
        const auto label=evasive?"weave":"direct";
        const bool trace=gun==1&&mode==2;
        auto& d=g.drill;
        const auto& t=g.traffic.targets.front();
        for(int i=0;i<120*68;++i){
            auto command=air::exercise::track(g,i<120*66);
            // Continue manual fire when no colour frames are being supplied.
            if(mode==1)command.fire=i<120*66&&d.gap<g.ord.spec(g.selected()).range;
            const auto before=t.rot;
            g.step(command);
            const auto p=t.pos-g.jet.pos;
            if(!d.bursts&&d.phase==Drills::Phase::Approach&&!d.passes)
                baseline=std::max(baseline,std::abs(p.y));
            if(d.bursts&&d.coverAngle>80.)++inCover;
            if(d.bursts&&!d.passes&&p.x>400.)interrupted=true;
            if(trace&&i%12==0)
                track<<label<<','<<g.ord.time<<','<<p.x<<','<<p.y<<','<<d.level<<','<<Drills::stage(d.phase)
                     <<','<<d.manoeuvreName()<<','<<d.bank/rad<<','<<d.gap<<','<<g.ord.hp<<','<<t.hp<<'\n';
            for(const auto& e:g.ord.events){
                if(e.kind==E::Damage&&e.enemy)received+=e.amount;
                if(e.kind==E::Hit&&!e.enemy){dealt+=e.amount;++hits;}
                if(e.kind==E::Launch&&!e.enemy){++shots;if(e.zeroed)++latched;}
                if((e.kind==E::Expire||e.kind==E::Impact)&&!e.enemy&&e.zeroed)++missed;
                require(e.kind!=E::Kill&&e.kind!=E::Death,"false terminal event in unlimited sparring");
            }
            if(d.phase==Drills::Phase::Approach&&!d.passes){
                minimum=std::min(minimum,d.level);
                maximum=std::max(maximum,d.level);
                if(p.x<563.&&p.x>402.)trough=std::min(trough,d.level);
                if(p.x<396.)apex=std::max(apex,d.level);
                left=std::min(left,p.y);right=std::max(right,p.y);
            }
            auto delta=before.conj()*t.rot;
            angle=std::max(angle,std::acos(clamp(delta.forward().x,-1.,1.))/rad);
            require(g.ord.hp==100.&&t.hp==100.&&g.ord.kills==0&&g.ord.alerts.empty()&&!g.finished(),"unlimited HP or lock alert");
            if(d.lead.visible){
                ++active;
                require(d.lead.time>0.&&d.lead.bore.valid()&&near(d.lead.bore.length(),1.)&&
                        d.lead.metres<=g.ord.spec(g.selected()).range+.001,"invalid ballistic solution");
            }
        }
        aim<<label<<','<<(gun?30:20)<<','<<mode<<','<<g.ord.time<<','<<shots<<','<<hits<<','<<d.proShots<<','
           <<d.proHits<<','<<dealt<<','<<received<<'\n';
        std::cout<<label<<' '<<(gun?30:20)<<" mode="<<mode<<" hits="<<hits<<'/'<<shots<<" assisted="<<d.proHits<<'/'
                 <<latched<<" misses="<<missed<<" AA="<<received<<" opponent="<<dealt<<" passes="<<d.passes
                 <<" XZ="<<left<<","<<right<<" altitude="<<minimum<<".."<<maximum<<" mid="<<trough<<" end="<<apex
                 <<" breaks="<<d.breaks<<" rot="<<angle<<std::endl;
        require(shots==g.ord.fired&&hits==g.ord.hits&&latched==d.proShots,"shot accounting");
        require(near(received,d.received)&&near(dealt,d.dealt),"damage accounting");
        // A sustained, accurate barrage can force the attacker off its
        // firing line. It still has to reacquire and fire after the break.
        require(received>0.||(d.bursts&&inCover&&d.wireShots&&d.rocketShots),"uncontested attacker silent");
        require(minimum>=500.&&angle<.95&&d.passes>=2,"flight envelope");
        // No render target is attached in this portable exercise. An
        // image-only sight must never manufacture an observation from AI data.
        require(mode==2?active>100:!active,"optical sight used simulation data without an image");
        if(mode!=2)require(!d.proShots&&!d.proHits,"assistance outside Pro");
        else require(latched>10&&latched==d.proHits&&missed==0,"aligned Pro shots must intersect the hull");
        if(evasive){
            require(std::max(std::abs(left),std::abs(right))>25.&&maximum>=553.,"M entry");
            require(interrupted?(hits>=3&&inCover>0):apex>trough+12.,"M manoeuvre or confirmed pressure break");
            require(d.breaks>0,"no reaction to incoming fire");
        }else require(!d.breaks&&baseline<.0001,"straight approach before a confirmed burst");
        if(d.bursts)require(hits>=3&&inCover>0,"counter without impacts or no move toward cover");
    }
    void all(){
        profile();
        for(bool e:{false,true})for(int gun:{0,1})for(int mode:{0,1,2})run(e,gun,mode);
        track.flush();aim.flush();
        require(aim&&track,"write Havok evidence");
        std::cout<<"PASS Havok, "<<checks<<" checks\n";
    }
};
}
int main(int argc,char** argv){
    try{
        if(argc!=3)throw std::runtime_error("usage: TestHavok Content/Flight output");
        std::make_unique<Exercise>(argv[1],argv[2])->all();
    }catch(const std::exception& e){std::cerr<<"FAIL Havok: "<<e.what()<<'\n';return 1;}
}
