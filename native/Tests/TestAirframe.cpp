// Physical regressions in the real map. No mocked heights or wall shapes.
#include "RangeSession.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace air;
namespace {
int checks=0;
void verify(bool value,const char* message){++checks;if(!value)throw std::runtime_error(message);}
Vec3 runway(double u,double v,double z=20.) {
    const Quat q=Quat::euler(8*rad,0,0);
    return Vec3{225,222,18}+q.rotate({u,v,z});
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    namespace fs=std::filesystem;
    const fs::path out(argv[2]);
    if(!fs::create_directories(out))return 3;
    RangeSession s;std::string reason;
    if(!s.load(fs::path(argv[1]),reason))throw std::runtime_error(reason);
    const auto& t=s.terrain;
    const Quat q=Quat::euler(8.*rad,0,0);
    const auto wall=t.sweep(runway(-208,192),runway(-208,255),.42);
    verify(wall.structure()&&std::abs(wall.fraction*63.-24.23)<1.e-6,"swept sphere vs tower");
    verify(dot(wall.normal,-q.right())>.999999,"tower normal");
    verify((wall.point-runway(-208,216.65)).length()<1.e-6,"surface point");
    const auto overlap=t.sweep(runway(-208,216.4),runway(-208,216.2),.5);
    verify(std::abs(overlap.depth-.25)<1.e-7,"existing penetration");
    const auto sea=t.sweep({-760,-635,15},{-760,-635,-5},.35);
    verify(sea.skin==ContactSkin::Water&&std::abs(sea.point.z)<1.e-9,"sea");
    const auto bridge=t.sweep({728,713.5,71},{728,713.5,11},.37);
    verify(bridge.structure()&&dot(bridge.normal,{0,0,1})>.99&&std::abs(bridge.point.z-33.1)<1.e-7,"bridge deck");
    const auto underside=t.sweep({728,713.5,11},{728,713.5,71},.26);
    verify(underside.structure()&&underside.normal.z<-.9,"under bridge normal");
    verify(!t.sweep({679,713.5,13},{778,713.5,13},2.),"under bridge passage");
    verify(!t.sweep(runway(210,149,6),runway(210,227,6),2.24),"open hangar");
    verify(t.sweep(runway(90,149,6),runway(90,227,6),.12).structure(),"closed hangar");
    const auto pad=t.sweep(runway(10,0,13),runway(10,0,-1),.52);
    verify(pad.skin==ContactSkin::Pavement&&std::abs(pad.point.z-18.)<1.e-8,"paved runway strut reference");
    const auto mast=t.sweep({966,-68,366},{966,-68,250},1.);
    verify(mast.structure()&&std::abs(mast.point.z-310.)<1.e-5,"round building");
    verify(t.sweep({-753,-603,2},{-753,-589,2},.1).structure(),"boat");
    // Random fast segments against an independent zero-radius LOS oracle.
    uint32_t state=920;
    const auto random=[&](){state=state*1664525U+1013904223U;return double(state)/4294967296.;};
    for(int trial=0;trial<10000;++trial) {
        Vec3 a{},b{};
        if(trial%3==0){
            a=runway(-295.+720.*random(),147.+152.*random(),70.);
            b=runway(-295.+720.*random(),147.+152.*random(),2.+9.*random());
        } else {
            a={random()*3500.-1750.,random()*3400.-1700.,0.};
            a.z=t.floor(a.x,a.y)+35.+85.*random();
            b={a.x+160.*random()-80.,a.y+160.*random()-80.,0.};
            b.z=t.floor(b.x,b.y)-22.+32.*random();
        }
        const auto h=t.sweep(a,b,0.);
        const double d=t.trace(a,b);
        verify(bool(h)==std::isfinite(d),"terrain sweep disagrees with first hit visibility");
        if(!h)continue;
        verify(std::abs(h.fraction*(b-a).length()-d)<.0005,"first hit position");
        verify(h.normal.valid()&&std::abs(h.normal.length()-1.)<1.e-6,"unit normal");
        const auto thick=t.sweep(a,b,.43);
        verify(thick&&thick.fraction<=h.fraction+1.e-6,"positive radius tunnels");
    }
    std::ofstream csv(out/"contacts.csv");
    csv<<"case,craft,station,surface,closing,slide,damage,fraction,vx,vy,vz,spin,crash\n";
    auto hit=[&](const char* label,int craft,Vec3 begin,Quat pose,Vec3 speed,double blend,bool immune=false) {
        Jet& j=s.jet;
        j.cfg.aircraft=craft;
        j.reset(begin,pose,0.);
        j.blend=blend;
        j.pos+=speed*dt;j.vel=speed;
        s.contact={};
        s.contact.resolve(j,t,begin,pose,blend,0.,std::hypot(speed.x,speed.y),immune);
        const auto& h=s.contact.event;
        csv<<label<<','<<craft<<','<<int(h.station)<<','<<int(h.surface.skin)<<','<<h.closing<<','<<h.sliding<<','
           <<h.damage<<','<<h.surface.fraction<<','<<j.vel.x<<','<<j.vel.y<<','<<j.vel.z<<','<<s.contact.spin.length()<<','<<j.crashed<<'\n';
        verify(j.vel.valid()&&j.pos.valid()&&j.rot.length2()>.99999,"finite after contact");
        return h;
    };
    const Vec3 approach=q.right(),along=q.forward();
    const Quat nose=Quat::euler(98.*rad,0,0);
    const auto impact=hit("head-on",0,runway(-208,208.55),nose,approach*112.,0.);
    verify(impact.severe&&s.jet.crashed&&impact.station==Station::Nose,"fast nose collision");
    verify(impact.surface.fraction>0.&&impact.surface.fraction<1.,"subtick contact");
    verify(dot(s.jet.vel,approach)<0.,"reject inward momentum");
    const auto immune=hit("grace",0,runway(-208,208.55),nose,approach*112.,0.,true);
    verify(immune&&!immune.severe&&!s.jet.crashed&&immune.damage==0.&&dot(s.jet.vel,approach)<=0.,"protected separation");
    const auto wing=hit("scrape",0,runway(-206,211.26),q,along*29.+approach*5.,0.);
    verify(wing.station==Station::Wing&&!s.jet.crashed&&wing.damage>0.&&wing.damage<60.,"wing scrape survival");
    verify(dot(s.jet.vel,along)>20.&&dot(s.jet.vel,approach)<0.&&s.contact.spin.length()>.01,"tangent with angular impulse");
    const auto light=hit("skid",0,runway(-206,211.27),q,along*9.+approach*1.8,0.);
    verify(light&&light.damage<wing.damage,"contact severity");
    const auto rotor=hit("rotor",1,runway(-208,211.48),q,approach*4.,1.);
    verify(rotor.station==Station::Rotor&&!s.jet.crashed&&rotor.damage>0.,"scout rotor strike");
    const auto heavy=hit("heavy",2,runway(-208,211.21),q,approach*12.,1.);
    verify(heavy.station==Station::Rotor&&s.jet.crashed,"attack rotor strike");
    const auto transport=hit("transport",3,runway(-208,200.09),q,approach*10.,1.);
    verify(transport.station==Station::Rotor&&s.jet.crashed,"outboard transport rotor");
    const auto small=hit("smaller craft",1,runway(-208,200.09),q,approach*10.,1.);
    verify(!small&&!s.jet.crashed,"clearance of smaller craft");
    hit("under span",0,{727,713.5,13},{},{105,0,0},0.);
    verify(!s.jet.crashed&&!s.jet.wall,"full airframe under bridge");
    const auto water=hit("ocean",2,{-760,-635,2.67},{},{0,0,-12},1.);
    verify(water.surface.skin==ContactSkin::Water&&s.jet.crashed,"ocean vs runway");
    const auto landing=hit("runway",2,runway(1,0,2.67),q,{0,0,-12},1.);
    verify(landing.surface.skin==ContactSkin::Pavement&&!s.jet.crashed&&s.jet.grounded,"firm runway landing");
    Options o;o.aircraft=0;o.enemyFire=false;o.duration=0;
    s.reset(o);s.ord.invulnerable=0.;
    auto& j=s.jet;j.reset(runway(-206,211.26),q,0.);
    j.vel=along*29.+approach*5.;
    s.step({});
    verify(s.alive()&&!s.ord.losses.empty()&&s.ord.losses.back().weapon==Weapon::Crash,"scrape in damage history");
    const double hp=s.ord.hp;
    for(int k=0;k<17;++k)s.step({});
    verify(s.ord.hp==hp,"scrape is not charged each frame");
    s.reset(o);s.ord.invulnerable=0.;
    j.reset(runway(-208,208.55),nose,105.);
    s.step({});
    verify(!s.alive()&&s.ord.losses.size()==1&&s.ticks==1,"one lethal strike");
    s.step({});
    verify(s.ticks==1,"after crash freeze");
    for(bool legacy:{false,true}) {
        Tape test;
        test.start=o;test.start.legacyContact=legacy;
        test.data.resize(3);test.edits.push_back({1,test.start});
        const auto path=out/(legacy?"v4.flight":"v5.flight");
        verify(test.save(path),"save tape");
        Tape read;
        verify(read.load(path)&&read.start.legacyContact==legacy&&read.edits[0].settings.legacyContact==legacy,"recording version migration");
        s.reset(read.start);s.ord.invulnerable=0.;j.reset(runway(-208,208.55),nose,105.);
        s.step({});
        verify(s.alive()==legacy,"legacy playback collision");
    }
    std::cout<<"PASS Airframe: "<<checks<<" checks including continuous casts, impacts and v4/v5 replay\n";
    return 0;
}catch(const std::exception& e){std::cerr<<checks<<" checks, "<<e.what()<<'\n';return 1;}
