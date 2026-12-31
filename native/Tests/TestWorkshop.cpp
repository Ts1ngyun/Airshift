// End-to-end workshop runtime tests. Meshes below are generated in metres.
// The production simulation knows only immutable points, indices and routes.
#include "RangeSession.h"
#include "Hangar.h"
#include "StrikePilot.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string_view>
namespace fs=std::filesystem;
using namespace air;
namespace {
int checks=0;
void check(bool ok,std::string_view msg){++checks;if(!ok)throw std::runtime_error(std::string(msg));}
bool close(double a,double b,double eps=.0001){return std::abs(a-b)<=eps;}
using Map=std::shared_ptr<MapLayout>;
void quad(Map m,Vec3 a,Vec3 b,Vec3 c,Vec3 d){
    auto& s=m->meshes.emplace_back();s.name="training";s.texture="Scenery";
    auto up=cross(b-a,d-a).unit();
    for(auto v:{a,b,c,d})s.vertices.push_back({float(v.x),float(v.y),float(v.z),float(up.x),float(up.y),float(up.z)});
    s.indices={0,1,2,0,2,3};
}
Map field(){
    auto m=std::make_shared<MapLayout>();m->name="霁岚测试";m->start={-200.,0.,0.};m->playerAGL=114.;
    quad(m,{-640,-640,0},{640,-640,0},{640,640,0},{-640,640,0});
    return m;
}
MapRoute line(Unit kind,std::vector<Vec3> path,double speed=0.,bool loop=false){
    MapRoute route;route.kind=kind;route.points=std::move(path);
    route.kph=speed;route.respawn=1.;route.loop=loop;return route;
}
struct Run{
    RangeSession g;
    Options o;
    fs::path dir;
    std::ofstream report;
    Run(const fs::path& data,const fs::path& output):dir(output){
        fs::create_directories(dir);report.open(dir/"map-flight.csv");
        report<<"scenario,tick,x,y,z,kind,id,hp,travel\n";
        std::string error;check(g.load(data,error),error);
        hangar::firstFlight(o);o.course=2;o.volume=0;o.aircraft=2;o.duration=0;
        o.enemyFire=false;o.threats=0;o.gunsAA=o.gunsRoad=false;
    }
    void log(std::string_view scene,int n=0){
        const auto& t=g.traffic.targets.at(n);report<<scene<<','<<g.ticks<<','<<t.pos.x<<','<<t.pos.y<<','<<t.pos.z<<','
            <<int(t.kind)<<','<<t.id<<','<<t.hp<<','<<t.travel<<'\n';
    }
    void mesh(){
        auto& a=g.terrain;
        auto before=a.floor(20,20);auto stations=a.supply.size();auto roads=a.roads.size();
        auto m=field();m->name="离线个人地图名字过长时应缩短";m->yaw=.41;
        m->start={-1500,2,0};
        quad(m,{20,-10,18},{20,10,18},{-20,10,18},{-20,-10,18});
        quad(m,{40,-18,0},{40,-18,62},{40,18,62},{40,18,0});
        quad(m,{83,-20,0},{147,-20,32},{147,20,32},{83,20,0});
        g.reset(o,m);
        const int tag=a.variant();
        check(g.traffic.targets.empty()&&a.supply.empty()&&a.roads.empty(),"no phantom actors roads or stations");
        check(a.imported()&&a.extentX>=1800&&a.extentY>=1200&&a.identity()==mapIdentity(*m),"matching world dimensions");
        check(close(g.agl,114.)&&g.jet.pos.x==-1500.&&close(g.jet.rot.forward().y,std::sin(.41)),"deployment override");
        check(mapCaption(*m,4)=="离线个人…","safe UTF-8 title");
        check(close(a.floor(0,0),18.)&&close(a.below({0,0,17.9}),0.)&&close(a.below({0,0,21}),18.),"overpass support");
        check(close(a.trace({0,0,30},{0,0,1}),12.)&&close(a.trace({0,0,2},{0,0,22}),16.),"two sided roof trace");
        check(std::isinf(a.trace({-32,0,6},{32,0,6}))&&close(a.trace({-32,0,6},{48,0,6}),72.),"no solid tunnel");
        check(close(a.trace({50,30,5},{50,30,-2}),5.),"apron floor");
        check(!a.sweep({-32,0,10},{32,0,10},4.),"moving sphere in opening");
        const auto wing=a.sweep({11,0,4},{67,0,4},2.);
        check(wing&&wing.structure()&&close(wing.fraction,27./56.)&&wing.normal.x<-.99,"continuous swept wall collision");
        const auto deck=a.sweep({0,0,65},{0,0,1},2.);
        check(deck&&deck.normal.z>.99&&close(deck.fraction,45./64.),"landing deck contact");
        check(a.sweep({0,0,3},{0,0,23},1.).normal.z<-.99,"roof from below");
        check(a.insideBuilding({39.5,0.,3.},1.)&&!a.insideBuilding({34.,0.,3.},1.),"wall overlap");
        check(close(a.floor(115.,8.),16.)&&close(a.wheelSurface(115.,8.),16.),"ramp sample");
        const auto normal=a.sweep({115,2,50},{115,2,0},.5).normal;
        check(close(normal.z,2./std::sqrt(5.))&&normal.x<0,"ramp normal");
        auto atlas=g.mapImage(256);std::set<uint32_t> shades(atlas.begin(),atlas.end());
        check(atlas.size()==256*256&&shades.size()>3,"map rendered from model");
        auto meshes=a.build(0);
        check(meshes.size()==m->meshes.size()+1&&meshes[0].texture=="MapLab_Color"&&meshes.back().texture=="MapLab_Base","material isolation");
        g.reset(o,m);check(a.variant()==tag,"no duplicate upload on restart");
        auto copy=std::make_shared<MapLayout>(*m);copy->name="another";copy->meshes[0].texture="Scenery";
        check(mapIdentity(*copy)==a.identity(),"rename only permits replay");
        copy->meshes[1].vertices[0].z+=1;check(mapIdentity(*copy)!=a.identity(),"changed terrain rejects replay");
        for(auto [tag,kind]:std::array<std::pair<const char*,ContactSkin>,3>{{
                {"Airshift.Water.v1",ContactSkin::Water},
                {"Airshift.Landscape.v1",ContactSkin::Earth},
                {"Airshift.Rock.v1",ContactSkin::Stone}}}){
            auto tagged=std::make_shared<MapLayout>(*m);
            tagged->meshes[1].name=tag;
            check(mapIdentity(*tagged)!=a.identity(),"physical material changes replay identity");
            Terrain patch=a;patch.setExercise(0,tagged);
            auto impact=patch.sweep({0.,0.,42.},{0.,0.,6.},1.);
            check(impact&&impact.skin==kind,"preset surface contact");
            if(kind==ContactSkin::Water)check(patch.build(0)[1].texture=="Water","water appearance matches impact");
        }
        g.reset(o,copy);check(tag!=a.variant(),"different map rebuilds caches");
        auto old=o;old.course=Training::defence;g.reset(old,m);
        check(a.variant()==3&&!a.personal()&&a.supply.size()==stations&&a.roads.size()==roads,"independent modes");
        g.reset(o);check(!a.imported()&&a.variant()==0&&a.identity()==0&&close(a.floor(20,20),before),"stock restored");
        m=field();m->meshes.clear();m->routes.push_back(line(Unit::Tank,{{0,0,0}}));g.reset(o,m);
        check(!a.imported()&&a.identity()!=0&&a.supply.size()==stations&&g.traffic.targets.size()==1,"deployment on stock map");
    }
    void chart(){
        auto m=field();
        m->meshes[0].texture="MapLab_0";
        for(auto& vertex:m->meshes[0].vertices){
            vertex.u=(vertex.y+640.f)/1280.f-3.f;vertex.v=(640.f-vertex.x)/1280.f+2.f;
        }
        auto& paint=m->textures.emplace_back();
        paint.name="MapLab_0";paint.width=paint.height=2;
        paint.rgba={255,16,16,255, 8,255,16,255, 16,16,255,255, 225,225,225,255};
        g.reset(o,m);
        auto map=g.mapImage(240);
        auto read=[&](int east,int south,int channel){return (map[south*240+east]>>(channel*8))&255u;};
        check(read(88,88,0)>read(88,88,1)+42,"red NW, negative UV");
        check(read(152,88,1)>read(152,88,0)+50,"green NE");
        check(read(88,152,2)>read(88,152,0)+60,"blue SW, positive UV wrap");
        check(read(152,152,0)>107&&read(152,152,2)>123,"runway SE");
        auto photograph=std::make_shared<MapLayout>(*m);
        photograph->textures.emplace_back(photograph->textures.front()).name="MapLab_Chart_SpaceCenter_v1";
        check(mapIdentity(*photograph)==mapIdentity(*m),"chart is independent of replay");
        const TacticalLayer shadow(photograph.get());
        check(shadow.half>654.42&&shadow.half<654.43,"tactical scale");
        check((shadow.composite(310,-335,0xff000000u)&255u)>210,"red NW in source chart");
        check(((shadow.composite(310,335,0xff000000u)>>8)&255u)>210,"green NE in source chart");
        check(shadow.composite(701,4,0xff123456u)==0xff123456u,"no repetitions outside map bounds");
        check((shadow.composite(310,-335,0x67112233u)>>24)==0x67u,"retain radar transparency");
        g.reset(o,photograph);map=g.mapImage(240);
        check(read(88,88,0)>220&&read(151,88,1)>220,"overlay projected onto world atlas");
        auto geometry=g.terrain.build(0);
        double summit=0.;
        for(const auto& p:geometry.back().vertices){
            if(std::abs(p.x)<=g.terrain.extentX&&std::abs(p.y)<=g.terrain.extentY)
                check(p.z<0.f&&p.z>-.05f,"visual apron cannot penetrate flight surface");
            summit=std::max(summit,double(p.z));
        }
        check(summit>300.,"distant backdrop");
        auto broken=std::make_shared<MapLayout>(*m);broken->textures[0].rgba.pop_back();
        g.reset(o,broken);
        map=g.mapImage(240);
        check(read(88,88,2)>read(88,88,0)&&read(88,88,0)>117,"short image falls back to vertex colour");
    }
    void driving(){
        auto m=field();
        quad(m,{0,-120,0},{100,-120,30},{100,-60,30},{0,-60,0});
        quad(m,{16,-4,0},{16,-4,12},{16,4,12},{16,4,0});
        m->routes={line(Unit::AA,{{2,-100,0},{88,-100,27}},36),
                   line(Unit::Tank,{{-10,0,0},{70,0,0}},45),line(Unit::Infantry,{{0,60,0},{8,60,0},{8,70,0}},18,true),
                   line(Unit::Hauler,{{-40,-32,0}}),line(Unit::LightTank,{{64,32,0}}),
                   line(Unit::Runner,{{10,160,0},{40,160,0}},36),line(Unit::Light,{{5,50,0}}),
                   line(Unit::Laser,{{14,49,0}})};
        m->routes[3].respawn=0.;
        g.reset(o,m);
        auto& v=g.traffic.targets;
        check(v.size()==8,"route roster");
        int id=v[0].id,foot=v[2].id;
        double height=0,closest=-999.,furthest=-999.;int negative=0,stopped=0;
        for(int i=0;i<2390;++i){
            if(i==6){v[2].hp=0;v[3].hp=0;}
            g.step({});
            if(i%30==0){log("slope");log("wall",1);log("loop",2);}
            check(g.alive()&&v.size()==8,"quiet map kept pilot and actors");
            if(i==124)check(v[2].hp==0,"no early respawn");
            if(i==125)check(v[2].hp>0&&v[2].id!=foot&&v[2].travel==0.,"respawn on scheduled tick");
            check(v[0].id==id&&v[0].rot.up().z>.8,"route orientation");
            check(v[1].pos.x<16.,"blocked at wall");
            check((v[6].pos-Vec3{5.,50.,2.35}).length()<.001,"stationary vehicle");
            check(v[7].pos.z==1.55&&v[7].vel.length2()<1.e-10,"static laser");
            check(g.ord.alerts.empty()&&g.ord.shots.empty(),"fire disabled");
            if(i==119)check(close(v[5].travel,10.,.01),"km/h scale");
            if(i==359){
                check(close(v[0].travel,30.,.01),"slope measured in ground metres");
                check(close(v[0].pos.x,2.+30./std::sqrt(1.09),.01),"incline is not extra distance");
                check(close(v[0].vel.length()*3.6,36.,.01),"incline speed");
            }
            height=std::max(height,v[0].pos.z);closest=std::max(closest,v[1].pos.x);
            furthest=std::max(furthest,v[2].pos.y);
            negative+=v[0].vel.x< -4.;stopped+=!v[0].transit;
        }
        check(height>29.&&negative>80&&stopped>120,"AA climbed, held and returned");
        check(closest>13.&&furthest>69.&&v[3].hp==0.,"path reached wall, loop and zero respawn");
    }
    void incoming(){
        // Inspect actual scheduled weapon ownership. No injected requests.
        for(int type:{1,2,3,4,5,6,7,8,9,10,11,12}){
            auto m=field();m->start={0,0,0};m->playerAGL=80.;
            const bool aa=type==3||type==5||type==11;
            m->routes={line(aa?Unit::AA:type==12?Unit::Tank:Unit::Infantry,{{220,0,0}})};
            if(type==2||type==4||type==10)m->routes.push_back(line(Unit::Laser,{{210,10,0}}));
            auto opt=o;opt.enemyFire=true;opt.threats=type<11?1<<(type-1):0;opt.gunsAA=type==11;opt.gunsRoad=type==12;
            g.reset(opt,m);
            bool launched=false,marked=false;
            for(int i=0;i<120*15&&!g.finished();++i){
                g.step({});
                for(const auto& a:g.ord.alerts){
                    if(a.weapon==Weapon::Laser)marked=true;
                    check(type!=6&&type!=7,"no cue on unguided foot round");
                }
                for(const auto& e:g.ord.events)if(e.enemy&&e.kind==EventKind::Launch){
                    check(e.source==g.traffic.targets.front().id,"real launch owner");
                    launched=true;
                }
                if(launched)break;
            }
            std::cout<<"type "<<type<<" launched="<<launched<<" designated="<<marked<<'\n';
            if(type==10)check(marked&&!launched,"only designation");
            else if(type==8||type==9)check(!launched,"no phantom patrols");
            else check(launched,"source did not fire");
            if(type==2||type==4)check(marked,"live designator prerequisite");
        }
        for(int negative:{0,1,2}){
            auto m=field();m->start={0,0,0};m->playerAGL=100.;
            if(negative==0)m->routes={line(Unit::Infantry,{{185,0,0}})};
            if(negative==1){
                m->routes={line(Unit::AA,{{200,0,0}}),line(Unit::Infantry,{{225,0,0}}),line(Unit::Laser,{{230,0,0}})};
                quad(m,{84,-170,0},{84,-170,500},{84,170,500},{84,170,0});
            }
            if(negative==2)m->routes={line(Unit::AA,{{215,0,0},{490,0,0}},18)};
            auto opt=o;opt.enemyFire=true;opt.threats=negative==0?10:1023;opt.gunsAA=true;opt.gunsRoad=true;
            g.reset(opt,m);
            for(int i=0;i<1440;++i){
                g.step({});
                check(g.ord.alerts.empty()&&g.ord.shots.empty(),"no marker, behind structure or AA in transit");
            }
        }
    }
    void attack(){
        for(int mode:{0,1,2}){
            auto m=field();m->start={-210.,0.,0.};m->playerAGL=100.;
            m->routes={line(Unit::Light,{{0,0,0}})};
            auto config=o;config.secondary[2]=mode==1?0:2;
            g.reset(config,m);exercise::StrikePilot pilot{mode!=0,false};
            Tape tape;tape.start=config;tape.mapKey=g.terrain.identity();
            int hits=0,fired=0;double damage=0.;
            for(int i=0;i<120*11&&!g.finished()&&!g.ord.kills;++i){
                auto in=pilot.sample(g);
                in.flight.throttle=clamp(.17+.027*(m->playerAGL-g.jet.pos.z)-.06*g.jet.vel.z,-.72,1.);
                if(mode==1)in.fire=true;
                g.step(in);tape.data.push_back(in);
                for(const auto& e:g.ord.events)if(!e.enemy){
                    fired+=e.kind==EventKind::Launch;
                    if(e.kind==EventKind::Hit){++hits;damage+=e.amount;}
                }
            }
            std::cout<<"mode "<<mode<<": "<<hits<<" hits / "<<fired<<" fired, damage "<<damage<<'\n';
            check(hits>0&&damage>0.,"actual firing on map");
            const auto state=g.jet.pos;
            const auto file=dir/("map"+std::to_string(mode)+".flight");
            Tape t;check(tape.save(file)&&t.load(file)&&t.mapKey==mapIdentity(*m)&&!t.start.legacyScenario,"personal tape");
            g.reset(t.start,m);
            for(const auto& in:t.data)g.step(in);
            check((state-g.jet.pos).length()<.001&&g.ord.hits==hits&&g.ord.fired==fired,"map playback exact");
        }
    }
};
}
int main(int argc,char** argv){
    try{
        check(argc==3,"arguments");auto f=std::make_unique<Run>(argv[1],argv[2]);
        f->mesh();f->chart();f->driving();f->incoming();f->attack();
        std::cout<<"PASS workshop "<<checks<<" checks\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
