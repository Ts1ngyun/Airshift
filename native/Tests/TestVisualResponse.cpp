// Airshift | Additional real-data tests for impact presentation and shadowing.
#include "RangeSession.h"
#include "AirShadow.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace air;
namespace {
int checks=0;
void test(bool ok,const char* failure){++checks;if(!ok)throw std::runtime_error(failure);}
constexpr Transform off{{},{},0.};
Vec3 pos(const Vertex& p){return {p.x,p.y,p.z};}
double flash(const Effects& f){return f.lights[0].energy+f.lights[1].energy;}
double opacity(const Surface& g){
    double total=0.;
    for(const auto& v:g.vertices)total+=double(v.color>>24)/255.;
    return total;
}
void validate(const Surface& mesh) {
    for(const auto& v:mesh.vertices) {
        test(pos(v).valid(),"finite point");
        test(std::abs(Vec3{v.nx,v.ny,v.nz}.length2()-1.)<.0003,"unit normal");
    }
    for(auto i:mesh.indices)test(i<mesh.vertices.size(),"surface index range");
}
void inspectLight(const std::filesystem::path& root,const FlightModels& models,RangeSession& g){
    int bakes=0;
    for(const auto& [id,m]:models.all()) {
        if(!std::filesystem::is_regular_file(root/"Lighting"/(id+".dat")))continue;
        int dark=0,light=0,all=0;
        for(const auto& part:m.parts)for(const auto& v:part.geo.vertices){
            dark+=int((v.color&255)<170);
            light+=int((v.color&255)>180);
            all++;
        }
        test(all>100&&dark>0&&light>0,"per-part ambient range");
        ++bakes;
    }
    test(bakes==14,"missing ambient maps");
    std::vector<const Model*> seen;
    for(auto kind:{Weapon::Stinger,Weapon::JetRadar,Weapon::AARadar,Weapon::AAPair,Weapon::Ground,Weapon::JetAir}){
        const Model* item=models.munition(kind);
        test(item&&std::find(seen.begin(),seen.end(),item)==seen.end(),"identical missile silhouette");
        if(kind!=Weapon::Stinger){
            const auto* trim=item->find("trim");
            test(trim&&trim->geo.texture=="Metal","missing missile sleeve");
            validate(trim->geo);
            for(const auto& v:trim->geo.vertices)test(v.x>=-1.&&v.x<=0.,"trim displaced tip or tail");
        }
        seen.push_back(item);
    }
    AirShadow m;
    for(auto a:{Unit::Jet,Unit::Scout,Unit::Heavy,Unit::Transport}){
        const auto& model=*models.airframe(a);
        const double width=a==Unit::Transport?55.:a==Unit::Heavy?35.:27.;
        test(m.update(model,{},Motion{},width),"new model shadow");
        const auto pixels=m.data();
        int painted=0;
        unsigned minimum=65535,maximum=0;
        for(auto rgba:pixels)if(rgba) {
            ++painted;
            test((rgba>>24)==255u,"coverage");
            const auto u=rgba&65535u;
            minimum=std::min(minimum,u);maximum=std::max(maximum,u);
        }
        test(painted>300&&painted<46000&&maximum-minimum>128,"8.8 height distribution");
        test(!m.update(model,{},Motion{},width),"unchanged shadow should be cached");
        test(m.update(model,Quat::euler(.89,.11,-.52),Motion{},width)&&pixels!=m.data(),"shadow rotation");
    }
    auto& f=g.fx;
    Camera eye{};
    std::vector<Target> targets(1);
    auto& target=targets[0];
    target.id=29;target.pos={225.,222.,20.45};
    const Effects::Surroundings scene{g.terrain,models,targets,targets};
    eye.pos=target.pos+Vec3{-13.,-7.,4.};
    for(int k=int(Unit::AA);k<=int(Unit::Hauler);++k) {
        target.kind=Unit(k);
        target.hp=100.;
        f.build(eye,g.ord,.5,0,off,false,&scene);
        test(!f.smoke.vertices.empty()&&opacity(f.smoke)>0.,"missing ground shadow");
        validate(f.smoke);
        for(const auto& p:f.smoke.vertices)test(p.z>18.2f&&p.z<18.4f,"shadow height");
        target.hp=0.;
        f.build(eye,g.ord,.5,0,off,false,&scene);
        test(f.smoke.vertices.empty(),"shadow left when removed");
    }
    std::cout<<"PASS 14 bakes, four moving aircraft masks, seven vehicle kinds\n";
}
void tracer(RangeSession& g) {
    auto& f=g.fx;auto& o=g.ord;
    Camera eye;
    eye.pos={0.,-40.,90.};
    Shot s;
    s.weapon=Weapon::Cannon30;s.dir={1.,0.,0.};s.id=1;s.speed=300.;
    s.pos={0.,0.,100.};
    std::array<Vec3,11> path{};
    path[0]=s.pos;
    for(int i=1;i<=10;++i){
        s.prev=s.pos;
        s.pos=path[i]={i*2.5,0.,100.-.026*i*i};
        s.travel+=(s.pos-s.prev).length();
        s.age+=dt;
        o.shots={s};o.time+=dt;f.tick(g.jet,o);
    }
    f.build(eye,o,1.,2,off,true);
    const auto& smoke=f.smoke.vertices;
    test(smoke.size()>=20,"not enough tracer rows");
    for(int k:{2,7,12,17}){
        const Vec3 p=pos(smoke[k]);
        int i=int(clamp(std::floor(p.x/2.5),0.,9.));
        Vec3 expected=mix(path[i],path[i+1],(p.x-path[i].x)/2.5);
        test((p-expected).length()<.0001,"tracer chord cut a corner");
    }
    eye.pos=s.pos-(s.pos-s.prev).unit()*38.;
    eye.pilot=false;f.build(eye,o,1.,1,off,true);
    double external=opacity(f.additive);
    eye.pilot=true;f.build(eye,o,1.,1,off,true);
    double axial=opacity(f.additive);
    test(axial>.1&&axial<external*.6,"outgoing rounds should not cover the cockpit reticle");
    eye.pos=s.pos+(s.pos-s.prev).unit()*38.;
    f.build(eye,o,1.,1,off,true);
    test(opacity(f.additive)>axial*1.6,"incoming tracers stay visible");
    std::cout<<"PASS non-linear tracer samples and cockpit attenuation\n";
}
void profiles(RangeSession& g){
    auto& f=g.fx;auto& o=g.ord;
    for(Weapon w:{Weapon::Wire,Weapon::FootWire,Weapon::Stinger,Weapon::JetRadar,Weapon::AARadar,Weapon::Javelin,Weapon::AT4,Weapon::Rocket70}){
        f.reset();
        Shot shot;shot.weapon=w;shot.dir={1,0,0};shot.id=12;shot.speed=100.;
        for(int i=0;i<40;++i) {
            shot.age+=dt;shot.prev=shot.pos;shot.travel+=100.*dt;
            shot.pos=shot.dir*shot.travel;
            o.shots={shot};o.time+=dt;
            f.tick(g.jet,o,&g.warning);
        }
        double size=0;
        for(int q=0;q<3;++q)for(double d:{3.,50.,350.,900.}) {
            Camera c;c.pos=shot.pos-Vec3{0,d,2};
            f.build(c,o,.45,q,off,true);
            test(f.rounds.size()==1&&f.rounds[0].first==w,"round mesh lost");
            const double value=f.rounds[0].second.scale;
            if(!size)size=value;
            test(std::abs(value-size)<1.e-10,"incorrect depth-dependent mesh size");
            if(w==Weapon::JetRadar||w==Weapon::AARadar)
                test(f.additive.indices.empty()&&flash(f)==0.&&opacity(f.smoke)>0.,"radar light leak");
            if(w==Weapon::Wire||w==Weapon::FootWire)
                test(value<.35&&!f.additive.indices.empty(),"wire flame");
            f.build(c,o,.45,q,off,false);
            test(f.rounds.size()==1&&f.smoke.indices.empty()&&f.additive.indices.empty()&&flash(f)==0.,"disabling particles lost body or retained lights");
        }
    }
    std::cout<<"PASS constant projectile dimensions at 3 / 50 / 350 / 900 metres and all detail levels\n";
}
void impacts(RangeSession& g){
    auto& o=g.ord;auto& f=g.fx;
    o.shots.clear();
    for(bool water:{false,true}){
        const Vec3 p=water?Vec3{-760,-635,0}:Vec3{225,222,18};
        CombatEvent e{EventKind::Impact,Weapon::Cannon30,p-Vec3{0,0,1},{0,0,-1}};
        e.hasSegment=true;e.segmentStart=p+Vec3{0,0,3};e.distance=72.;e.id=121;
        o.events={e};f.reset();
        Camera cam;cam.pos=p+Vec3{-9,0,5};
        for(int i=0;i<=505;++i){
            o.time+=dt;
            f.tick(g.jet,o,&g.warning,&g.terrain);
            o.events.clear();
            if(i!=1&&i!=27&&i!=239&&i!=505)continue;
            f.build(cam,o,.5,1,off,true);
            validate(f.smoke);validate(f.solid);validate(f.additive);
            if(i==1){
                test(water?flash(f)==0.:flash(f)>0.,"wrong surface flash");
                test(!f.smoke.indices.empty(),"missing near-impact cloud");
            }
            if(i==27)test(flash(f)==0.&&opacity(f.smoke)>0.,"cloud must outlive flash");
            if(i==239) {
                test(water?f.smoke.indices.empty():!f.smoke.indices.empty(),"imprint lifetime or water surface");
                if(!water)for(const auto& v:f.smoke.vertices)test(v.z>18.25&&v.z<18.3,"imprint depth");
            }
            if(i==505)test(f.smoke.indices.empty(),"residue must fade");
        }
    }
    std::cout<<"PASS pavement, water, flash decay, temporary mark depth and expiry\n";
}
void impactPause(RangeSession& g,const FlightModels& models){
    Options o;o.aircraft=0;o.enemyFire=false;o.volume=65;o.effects=true;
    g.reset(o);g.ord.invulnerable=0.;
    const Vec3 start=Vec3{225.,222.,18.}+Quat::euler(8.*rad,0,0).rotate({-208.,208.55,20.});
    g.jet.reset(start,Quat::euler(98.*rad,0,0),105.);
    g.jet.observerSeat(true);
    g.step({});
    test(g.showingCrash()&&g.releasing()&&g.releaseFrame==0,"no fatal release");
    const auto first=g.displayCamera();
    const auto tick=g.ticks;
    const double t=g.ord.time;
    const auto losses=g.ord.losses.size();
    int audio=0;
    for(int i=1;i<=RangeSession::releaseTicks;++i){
        g.advanceCrash();
        test(g.ticks==tick&&g.ord.time==t&&g.ord.losses.size()==losses,"release changed gameplay");
        test(g.releaseFrame==i&&!g.displayCamera().pilot,"crash timing / cabin");
        for(int x:g.pcm)audio=std::max(audio,std::abs(x));
    }
    test(audio>0&&!g.releasing()&&g.showingCrash(),"audio tail / duration");
    test(std::abs(g.fx.aftermath-1.1)<1.e-9&&g.displayCamera().bodyPos.z<first.bodyPos.z,"coast / fall");
    g.advanceCrash();
    test(g.releaseFrame==132,"advance beyond last frame");
    const auto& body=models.get("jet")->find("body")->geo.vertices;
    const auto copy=body;
    auto temp=body;
    g.crush(temp,{});
    int shifted=0,carbon=0,steady=0;
    for(size_t k=0;k<temp.size();++k){
        shifted+=int((pos(temp[k])-pos(body[k])).length()>.1);
        carbon+=int((temp[k].color&0x00ff0000u)<0x00ea0000u);
        steady+=int((pos(temp[k])-pos(body[k])).length()<1.e-6);
    }
    test(shifted>5&&carbon>5&&steady>100,"damage field missing or affects entire mesh");
    test(!std::memcmp(body.data(),copy.data(),copy.size()*sizeof(Vertex)),"damaged shared aircraft");
    g.reset(o);
    temp=body;g.crush(temp,{});
    test(!g.showingCrash()&&g.alive()&&g.releaseFrame==0&&!g.contact.event&&g.fx.aftermath==0.,"reset state");
    test(!std::memcmp(body.data(),temp.data(),temp.size()*sizeof(Vertex)),"residual deformation");
    o.effects=false;g.reset(o);g.ord.invulnerable=0.;
    g.jet.reset(start,Quat::euler(98.*rad,0,0),105.);
    g.step({});
    test(!g.alive()&&!g.showingCrash()&&!g.releasing()&&g.ticks==tick,"unrendered impact changed outcome");
    std::cout<<"PASS crash-only clock, release audio, local body deformation and reset. Moved "<<shifted<<", scorched "<<carbon<<", unchanged "<<steady<<" vertices\n";
}
}
int main(int argc,char** argv)try{
    if(argc!=3)return 2;
    namespace fs=std::filesystem;
    if(!fs::create_directories(fs::path(argv[2])))return 3;
    const auto root=fs::path(argv[1]);
    FlightModels models;RangeSession s;std::string error;
    if(!s.load(root,error)||!models.load(root,error))throw std::runtime_error(error);
    s.reset({});
    inspectLight(root,models,s);tracer(s);profiles(s);impacts(s);impactPause(s,models);
    std::cout<<"PASS VisualResponse: "<<checks<<" checks\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<"VisualResponse failed after "<<checks<<" checks: "<<e.what()<<'\n';return 1;
}
