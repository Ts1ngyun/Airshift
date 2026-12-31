// An independent airframe flies the exact AI input sequence. Its full pose
// must agree every tick. Rotating a Target directly cannot pass this test.
#include "RangeSession.h"
#include "Hangar.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <memory>
namespace {
using namespace air;
using W=Weapon;
namespace fs=std::filesystem;
void verify(bool ok,const std::string& reason){if(!ok)throw std::runtime_error(reason);}
void run(RangeSession& g,const fs::path& data,const fs::path& out){
    fs::create_directories(out);
    std::string error;
    verify(g.load(data,error),error);
    Options o;hangar::firstFlight(o);o.course=3;o.volume=0;o.duration=0;o.enemyFire=true;
    for(int owner=0;owner<4;++owner)for(int opponent=0;opponent<4;++opponent){
        o.setAircraft(owner);o.opponent=opponent;g.reset(o);
        auto& t=g.traffic.targets.front();
        verify(std::abs((t.pos-g.jet.pos).length()-1500.)<.001,"initial 3D separation");
        const auto ray=(t.pos-g.jet.pos).unit();
        verify(std::abs(dot(t.rot.forward(),g.jet.rot.forward()))<.9&&dot(ray,g.jet.rot.forward())>.35&&dot(ray,t.rot.forward())<-.28,"crossing entry, no spawn behind");
        verify(std::abs(dot(ray,g.jet.rot.right()))>.17,"no compulsory head-on");
    }
    o.setAircraft(1);o.opponent=0;
    const W arm[]={W::Rocket70,W::JetRadar,W::JetAir,W::Infantry,W::AirMissile};
    const W main[]={W::Cannon25,W::Cannon25,W::Cannon25,W::MG762,W::Vehicle};
    std::ofstream track(out/"duel.csv");
    track<<"type,style,time,x,y,z,agl,range,roll,noseZ,vz,alignment,selected,launches,hits\n";
    for(int type=0;type<5;++type)for(int style:{1,2,0}){
        o.opponent=type<3?0:type-2;
        o.rivalStore=type<3?type:2;o.rivalStyle=style;
        auto original=o.secondary;
        std::stringstream io;o.write(io);Options config;
        verify(config.read(io)&&config.rivalStore==o.rivalStore&&config.secondary==original,"opponent hangar selection persisted independently");
        g.reset(o);g.ord.durability(0);
        const auto initial=g.traffic.targets.front();
        Jet mirror=g.jet;
        mirror.cfg=JetConfig{};mirror.cfg.aircraft=int(initial.kind);mirror.cfg.scoutKeyRoll=100;mirror.cfg.fov=55.;
        mirror.reset(initial.pos,initial.rot,initial.vel.length());
        AirframeContact contact;
        int primary=0,secondary=0,hit=0,lost=0,switches=0;W fired=W::None;double sum=0.;
        double clearance=2000.,maxAngle=0.,peak=0.,high=-1e6,low=1.e6,worstAxis=1.;
        for(int tick=0;tick<120*63;++tick){
            Command cmd;
            cmd.flight.throttle=clamp((400.-g.agl)*.02-g.jet.vel.z*.08,-1.,1.);
            g.step(cmd);
            auto& r=g.traffic.rivalPilot;
            auto& t=g.traffic.targets.front();
            if(t.id!=initial.id||t.hp<=0.||g.finished()){++lost;break;}
            verify(r.primary==main[type]&&r.secondary==arm[type],"unexpected AI loadout");
            verify(std::abs(r.input.yaw)<=1.&&std::abs(r.input.roll)<=1.&&std::abs(r.input.pitch)<=1.&&std::abs(r.input.throttle)<=1.,"axis outside player limits");
            verify(!r.rack.at(0).mag(r.primary).hot,"pilot ran the primary into full overheat");
            auto prior=mirror.pos;auto rot=mirror.rot;double blend=mirror.blend;
            auto floor=[&](double x,double y){return g.terrain.below(x,y,mirror.pos.z+.01);};
            FlightSurface w{g.terrain.extentX,g.terrain.extentY,floor,[&](Vec3 p){return g.terrain.insideBuilding(p,1.65);},r.age<1.25};
            w.contact=[&](double speed){contact.resolve(mirror,g.terrain,prior,rot,blend,0.,speed,w.protectedSpawn);};
            mirror.step(r.input,prior.z-floor(prior.x,prior.y),w);
            verify((mirror.pos-t.pos).length()<1.e-7&&(mirror.vel-t.vel).length()<1.e-7&&std::abs(dot(mirror.rot,t.rot))>.999999999,"AI moved outside player physics");
            auto nose=t.rot.forward();
            maxAngle=std::max(maxAngle,std::acos(clamp(dot(rot.forward(),nose),-1.,1.))/rad);
            double agl=t.pos.z-floor(t.pos.x,t.pos.y);
            clearance=std::min(clearance,agl);high=std::max(high,t.pos.z);low=std::min(low,t.pos.z);
            peak=std::max(peak,t.vel.length());sum+=t.vel.length();
            auto to=g.jet.pos-t.pos;
            for(const auto& e:g.ord.events)if(e.enemy){
                if(e.kind==EventKind::Damage)++hit;
                if(e.kind!=EventKind::Launch)continue;
                verify(e.source==t.id&&e.owner==t.kind,"source mismatch");
                verify(e.weapon==arm[type]||e.weapon==main[type],"foreign weapon");
                verify((e.pos-t.pos).length()<4.,"muzzle disconnected from airframe");
                verify(dot(nose,to)>0.,"backwards shot");
                worstAxis=std::min(worstAxis,dot(e.dir,nose));
                if(fired!=W::None&&fired!=e.weapon)++switches;
                fired=e.weapon;
                if(e.weapon==arm[type])++secondary;else ++primary;
            }
            if(tick%30==0)track<<type<<','<<style<<','<<r.age<<','<<t.pos.x<<','<<t.pos.y<<','<<t.pos.z<<','<<agl<<','<<to.length()<<','
             <<-t.rot.right().z<<','<<nose.z<<','<<t.vel.z<<','<<dot(to.unit(),nose)<<','<<int(r.selected)<<','<<(primary+secondary)<<','<<hit<<'\n';
        }
        std::cout<<"rack "<<type<<" style "<<style<<" fire "<<primary<<" + "<<secondary<<" hits "<<hit<<" swaps "<<switches<<" worst "<<worstAxis
            <<" AGL "<<clearance<<" Z "<<low<<".."<<high<<" speed "<<peak<<" mean "<<sum*3.6/(120*63)<<" Yo "<<g.traffic.rivalPilot.highTurns<<"/"<<g.traffic.rivalPilot.lowTurns<<" deg "<<maxAngle<<" lost "<<lost<<std::endl;
        const auto& summary=g.traffic.rivalPilot.review;
        verify(summary.primaryShots==primary&&summary.secondaryShots==secondary&&summary.swaps==switches&&summary.first>=0.&&
               !summary.overheated&&summary.heat<.92,"review disagrees with the real launch log");
        if(type<3)verify(summary.boost>0.,"no boost time recorded");
        verify(primary>0&&secondary>0&&hit>0&&!lost,"AI failed to use both stores, land a hit or stay airborne");
        if(type==3)verify(switches>=6&&secondary>=6&&primary>=20,"scout did not alternate gun and rocket bursts");
        if(type==4)verify(primary>=9&&primary>secondary,"heavy did not attack with its rocket pod");
        verify(worstAxis>std::cos(6.*rad),"shot outside true forward sight");
        verify(maxAngle<2.1,"unphysical turn");
    }
    o.enemyFire=false;o.opponent=0;g.reset(o);
    for(int i=0;i<120*23;++i){g.step({});verify(!g.ord.fired&&g.ord.shots.empty()&&g.ord.alerts.empty(),"fire off");}
    verify(bool(track),"write duel.csv");
}
}
int main(int argc,char** argv){
    try{if(argc!=3)return 2;run(*std::make_unique<air::RangeSession>(),argv[1],argv[2]);}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
