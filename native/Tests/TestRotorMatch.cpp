// Fly the test helicopter on the pilot's own inputs. Observe the nose,
// range and actual armament events, not just an internal state name.
#include "RangeSession.h"
#include "Hangar.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace air;
namespace {
void verify(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
struct Result {
    double near=0.,frontal=0.,boost=0.,peak=0.,lastMissile=-10.,minimum=9999.;
    int guns=0,far=0,top=0,missiles=0,pairs=0,hot=0,hits=0;
    bool escape=false;
};
Result test(RangeSession& g,int pilot,int style,int attention,int store,std::ostream& log){
    Options o;hangar::firstFlight(o);o.setAircraft(pilot);o.course=3;o.volume=0;o.duration=0;
    o.opponent=0;o.enemyFire=true;o.rivalStyle=style;o.rivalStore=store;o.difficulty=style;
    g.reset(o);g.ord.durability(0);
    const auto id=g.traffic.targets.front().id;
    const auto& r=g.traffic.rivalPilot;
    Result m;
    for(int i=0;i<120*64;++i){
        auto& jet=g.jet;
        const auto& target=g.traffic.targets.front();
        auto d=target.pos-jet.pos;
        const bool watch=attention==1||(attention==3&&i>=120*9+1);
        Command c;
        auto& u=c.flight;
        u.throttle=clamp((400.-g.agl)*.02-jet.vel.z*.08,-1.,1.);
        u.analogPitch=u.analogYaw=u.analogRoll=true;
        const double y=std::remainder(std::atan2(d.y,d.x)-jet.viewHeading()+(watch?0.:pi),2.*pi);
        u.yaw=clamp(y*1.84-.44*jet.yawRate,-1.,1.);
        const double pitch=watch?std::asin(d.unit().z):0.;
        u.pitch=clamp(2.3*(pitch-std::asin(jet.rot.forward().z))-.42*jet.pitchRate,-1.,1.);
        g.step(c);
        verify(!g.finished()&&target.id==id&&target.hp>0.,"mixed flight ended early");
        verify(r.rack.front().mag(r.primary).heat<.92,"gun overheat margin spent");
        verify(!r.body.switchBlocked,"pilot tried to skip conversion cooldown");
        d=target.pos-jet.pos;
        const double range=d.length(),aspect=dot(jet.rot.forward(),d.unit()),face=dot(target.rot.forward(),-d.unit());
        m.minimum=std::min(range,m.minimum);
        if(aspect>.85&&face>.85){m.frontal+=dt;if(range<700.)m.near+=dt;}
        if(r.body.boost){m.boost+=dt;if(m.pairs&&r.age-m.lastMissile<=.4)m.escape=true;}
        m.peak=std::max(m.peak,target.pos.z);
        for(const auto& e:g.ord.events)if(e.enemy){
            if(e.kind==EventKind::Damage)++m.hits;
            if(e.kind!=EventKind::Launch)continue;
            verify(e.owner==Unit::Jet&&e.source==id&&face>0.,"source, aircraft or direction wrong");
            if(e.weapon==Weapon::Cannon25){
                ++m.guns;
                verify(range<1001.5,"outside gun reach");
                if(r.body.mode==JetMode::Hover){
                    if(range>=700.)++m.far;
                    if(d.unit().z>.66&&target.rot.forward().z<-.64)++m.top;
                }
            }else{
                verify(e.weapon==r.secondary,"mixed stores on same airframe");
                if(store==0)continue;
                ++m.missiles;
                if(store==2){
                    verify(range<=451.25&&r.rack.front().lock>.999,"unearned lock");
                }else verify(range<=501.25&&!r.rack.front().lock,"radar release");
                const double wait=r.age-m.lastMissile;
                verify(wait>=1.-.0001,"weapon cooldown skipped");
                if(wait<1.06)++m.pairs;
                m.lastMissile=r.age;
            }
        }
    }
    log<<pilot<<','<<style<<','<<attention<<','<<store<<','<<m.guns<<','<<m.missiles<<','<<m.pairs<<','
       <<m.hits<<','<<m.far<<','<<m.top<<','<<m.frontal<<','<<m.near<<','<<m.minimum<<','<<m.boost<<','<<m.peak<<'\n';
    verify(m.guns>0&&m.hits>0&&m.boost>.5,"no attack, hit or escape");
    if(pilot==2&&attention==1){
        verify(m.near<.2&&m.far>0,"charged a watching heavy instead of holding range");
        if(style==2)verify(m.top&&m.peak>875.,"expert missed high approach");
    }
    if(attention==2&&store)verify(m.pairs&&m.escape,"no two-round pass and powered exit");
    return m;
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    auto session=std::make_unique<RangeSession>();std::string message;
    if(!session->load(argv[1],message))throw std::runtime_error(message);
    std::filesystem::create_directories(argv[2]);
    std::ofstream log(std::filesystem::path(argv[2])/"rotors.csv");
    log<<"pilot,style,awareness,rack,gun,missiles,pairs,hits,far,top,front,near,closest,boost,peak\n";
    double exposure[3]{};
    for(int pilot:{1,2})for(int style=0;style<3;++style)for(int attention=1;attention<=3;++attention)
        for(int store=0;store<3;++store){
            const auto x=test(*session,pilot,style,attention,store,log);
            exposure[style]+=x.near;
        }
    for(double value:exposure)std::cout<<" close "<<value;
    verify(exposure[0]>exposure[1]&&exposure[1]>exposure[2],"no risk difference by skill");
    std::cout<<"\nPASS RotorMatch\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
