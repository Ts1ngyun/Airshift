// Matched flight tests. All motion in the comparison is produced by Jet::step.
// A source is given an immediate launch request to isolate the travel phase;
// the separate admission checks below also use a normal acquisition countdown.
#include "Hangar.h"
#include "RangeSession.h"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <filesystem>
#include <stdexcept>
#include <array>
#include <map>
#include <tuple>
using namespace air;
namespace {
using W=Weapon;
using U=Unit;
namespace fs=std::filesystem;
long checks=0;
std::string detail;
void test(bool ok,const char* message){
    ++checks;if(!ok)throw std::runtime_error(detail+" "+message);
}
struct Source {
    const char* name;
    int type;
    U unit;
    W weapon;
    bool bypass;
    bool radar()const{return type==5||type==8;}
    bool laser()const{return type==2||type==4;}
};
constexpr Source cases[]={
    {"stinger",1,U::Infantry,W::Stinger,false},
    {"laserAT4",2,U::Infantry,W::LaserAT4,false},
    {"aa_pair",3,U::AA,W::AAPair,true},
    {"javelin",4,U::Infantry,W::Javelin,false},
    {"aa_radar",5,U::AA,W::AARadar,false},
    {"jet_radar",8,U::Jet,W::JetRadar,false},
    {"heavy_air",9,U::Heavy,W::AirMissile,true},
    {"jet_air",9,U::Jet,W::JetAir,true}
};
struct World {
    CombatInput in;
    std::vector<Target> targets;
    Ordnance ord;
    World(const Ordnance& base,const Source& src,U player,double x,double height,bool old=false,double delay=0.):ord(base){
        ord.configure(true,true,false,1,100,100,100,true,true,true,true,false,old);
        ord.reset(213);
        // These requests model a live sortie well past spawn protection. If
        // kept active, the first 1.25 s mask real hull impacts at short range.
        ord.invulnerable=0.;
        ord.configureThreats(100,100,100,100,{});
        in.pos={x,0,height};in.craft=player;in.mapRule=-1;in.weapon=W::None;
        const double z=isAirUnit(src.unit)?height+10.:src.unit==U::AA?2.45:1.5;
        targets={{1,src.unit,{0.,0.,z}},{2,U::Laser,{10.,10.,1.5}}};
        in.threats.push_back({src.type,{},1,src.unit,delay,src.laser()?2:0});
    }
    void step(const TerrainQuery& world={}){
        ord.step(in,targets,world);in.threats.clear();
    }
};
void admission(const Ordnance& base){
    for(const auto& src:cases)for(auto craft:{U::Jet,U::Scout,U::Heavy,U::Transport}){
        detail=std::string("admission ")+src.name+"/"+std::to_string(int(craft));
        for(auto h:{22.,30.,30.01,100.}){
            World s(base,src,craft,204.,h);
            const auto& w=s.ord.waveSpec(src.weapon);
            test(w.tracking&&w.ignoreLow==src.bypass,"bypass field");
            const bool acquire=craft==U::Transport||src.bypass||h>30.;
            s.step();
            test(!s.ord.shots.empty()==(src.radar()||acquire),"release gate");
            if(src.radar()){
                for(int i=0;i<120&&s.ord.hp==100.;++i)s.step();
                test(s.ord.hp<100.||!s.ord.shots.empty(),"radar disappeared");
                if(!s.ord.shots.empty())test(s.ord.shots.front().captured==acquire,"terminal low state");
                if(!acquire)test(s.ord.alerts.empty(),"radar alarm while hidden");
            }
            World blocked(base,src,craft,210.,83.);
            TerrainQuery ridge;ridge.trace=[](Vec3,Vec3){return 5.;};
            blocked.step(ridge);test(blocked.ord.shots.empty()&&blocked.ord.alerts.empty(),"terrain");
        }
        World pending(base,src,craft,205.,46.,false,-1.);
        if(src.laser())pending.in.threats.push_back({10,{},2,U::Laser});
        pending.step();
        if(!src.radar()){
            test(!pending.ord.alerts.empty(),"no pending lock");
            pending.in.pos.z=26.;
            for(int i=0;i<570&&pending.ord.shots.empty();++i)pending.step();
            test(!pending.ord.shots.empty(),"descent invalidated existing lock");
        }
        World clear(base,src,craft,218.,92.);
        clear.step();
        test(!clear.ord.shots.empty(),"clear launch failed");
        int id=clear.ord.shots.front().id;
        for(int n=0;n<100&&clear.ord.alerts.empty();++n)clear.step();
        test(!clear.ord.alerts.empty(),"missing warning");
        clear.in.flare=true;clear.step();clear.in.flare=false;
        test(clear.ord.alerts.empty()&&clear.ord.flareLeft>4.9,"flare retained warning");
        test(!clear.ord.shots.empty()&&clear.ord.shots.front().id==id&&clear.ord.shots.front().diverted,
             "flare removed body instead of diverting it");
        Vec3 after{};
        for(int n=0;n<570&&clear.ord.hp>0;++n){
            clear.step();test(clear.ord.alerts.empty(),"alarm during protection");
            for(const auto& s:clear.ord.shots)if(s.id==id){
                test(s.diverted&&!s.signalled,"reacquired after flare");
                if(n==24)after=s.dir;
                if(n>24)test((s.dir-after).length()<1.e-6,"post-flare path not straight");
            }
        }
    }
}
void playerGates(const Ordnance& base){
    for(const auto w:{W::JetAir,W::AirMissile,W::JetRadar,W::Ground})for(double h:{24.,65.}){
        detail="player "+std::to_string(int(w));
        auto o=base;o.configure(true,true,false,1,100,100,100,true,true,true,true);o.reset(37);
        CombatInput c;c.weapon=w;c.craft=w==W::AirMissile?U::Heavy:w==W::Ground?U::Scout:U::Jet;
        c.pos={0.,0.,h};c.mapRule=-1;c.fire=true;
        const bool radar=w==W::JetRadar;
        std::vector<Target> targets={{1,w==W::Ground?U::Tank:U::Jet,{205.,0.,h}}};
        bool sent=false,captured=false;
        for(int t=0;t<600;++t){
            if(sent){c.fire=false;c.rot=Quat::euler(pi,0.,0.);}
            o.step(c,targets);
            if(!o.shots.empty()){
                const auto& shot=o.shots.front();sent=true;
                if(radar){
                    test(!o.lockId&&o.lock==0.,"radar required prelock");
                    captured|=shot.captured;
                }else test(shot.target==1,"post-launch camera dropped target");
            }
            if(sent&&o.shots.empty())break;
        }
        test(sent,"player could not launch");
        if(radar)test(captured==(h>30.),"radar did not respect status");
        else test(targets[0].hp<100.,"player air/ground lost target");
    }
}
// Match the high-speed jet grid against low-speed helicopter controls.
// Motion here is prescribed. These runs isolate capture and sustained
// tracking and are not measurements of real piloting or win rates.
void rotorControls(const fs::path& folder,const Ordnance& base){
    std::ofstream out(folder/"rotor-controls.csv");
    out<<"source,craft,distance_xy,altitude,side_mps,release_s,signal_s,damage_s,damage,furthest_m\n";
    int fired=0,hit=0,still=0,jav=0;
    for(const auto& src:cases)for(auto u:{U::Scout,U::Heavy,U::Transport})
        for(double distance:{145.,250.,310.})for(double h:{85.,180.})for(double speed:{-16.,0.,16.}){
            detail=std::string("rotor ")+src.name+" / "+std::to_string(int(u));
            World s(base,src,u,distance,h);
            double released=-1.,signal=-1.,impact=-1.,furthest=0.;
            for(int frame=0;frame<2900;++frame){
                s.in.pos.y=speed*frame*dt;
                s.in.vel={0.,speed,0.};
                s.step();
                for(const auto& e:s.ord.events){
                    if(e.kind==EventKind::Launch&&released<0.)released=s.ord.time;
                    if(e.kind==EventKind::Damage&&impact<0.)impact=s.ord.time;
                }
                if(!s.ord.alerts.empty()&&signal<0.)signal=s.ord.time;
                for(const auto& shot:s.ord.shots){
                    furthest=std::max(furthest,shot.travel);
                    test(shot.pos.valid()&&shot.dir.valid(),"finite movement");
                    if(src.weapon==W::Javelin)test(!shot.outrun&&!shot.passed,"javelin dropped stationary lock");
                }
                if(impact>=0.||(frame>3&&s.ord.shots.empty()))break;
            }
            out<<src.name<<','<<int(u)<<','<<distance<<','<<h<<','<<speed<<','<<released<<','<<signal<<','
               <<impact<<','<<100.-s.ord.hp<<','<<furthest<<'\n';
            if(released>0.)++fired;
            if(impact>0.){++hit;if(!speed)++still;if(src.weapon==W::Javelin)++jav;}
        }
    std::cout<<"Helicopter controls: fired "<<fired<<", damaged "<<hit<<", stationary "<<still<<", javelin "<<jav<<std::endl;
    test(out.good()&&fired==432&&hit==432&&still==144&&jav==54,"unopposed rotor controls");
}
struct Outcome {
    int launched=0,armed=0,first=0,hits=0,decoys=0;
    double close=1.e6,travel=0.,minHeight=1.e6;
};
struct Count {
    int runs=0,launched=0,armed=0,hit=0,impacts=0,rounds=0,damaged=0;
    void add(const Outcome& s){++runs;launched+=s.launched>0;armed+=s.armed;hit+=s.first;impacts+=s.hits;rounds+=s.launched;damaged+=s.hits>0;}
};
constexpr const char* paths[]={"straight","bank","turn","power","flare"};
Outcome fly(const Ordnance& base,Jet& jet,const Source& src,bool old,double alt,double x,int az,int manoeuvre,int speed,std::ostream* trace,std::ostream* film){
    World s(base,src,U::Jet,x,alt,old);
    jet.reset(s.in.pos,Quat::euler(az*rad,0,0),speed/3.6);
    int lead=0;
    std::map<int,int> lastStatus;
    Outcome result;
    const double side=az<0?-1.:1.;
    for(int frame=0;frame<3200;++frame){
        const double t=frame*dt;
        JetInput in;
        if(manoeuvre==1||manoeuvre==2){
            // Real key axes. Roll in, hold the bank and pull through a turn.
            const auto q=jet.rot;
            const double bank=std::atan2(-q.right().z,q.up().z);
            in.roll=clamp((side*1.16-bank)*3.-jet.rollRate*.26,-1.,1.);
            in.analogRoll=true;
            if(manoeuvre==2&&t>.4){
                in.pitch=clamp(1.-q.forward().z*6.,-.35,1.);
                in.yaw=side*clamp(q.forward().z*2.9,-.6,.6);
                in.analogPitch=in.analogYaw=true;
            }
        }
        if(manoeuvre==3){in.boost=true;in.throttle=1.;}
        if(frame)jet.step(in,jet.pos.z);
        s.in.rot=jet.rot;s.in.pos=jet.pos;s.in.vel=jet.vel;s.in.boost=in.boost;
        s.in.flare=manoeuvre==4&&frame==46;
        result.minHeight=std::min(result.minHeight,jet.pos.z);
        test(s.in.pos.valid()&&s.in.vel.valid()&&jet.pos.z>0.,"invalid flight");
        s.step();
        for(const auto& e:s.ord.events){
            if(e.kind==EventKind::Launch){
                test(e.enemy&&e.source==1&&e.weapon==src.weapon,"unexpected launch");
                if(!lead)lead=e.id;
                ++result.launched;
            }
            if(e.kind==EventKind::Damage){
                ++result.hits;
                if(e.id==lead)++result.first;
            }
            if(e.id==lead&&(e.kind==EventKind::Impact||e.kind==EventKind::Expire))
                result.travel=std::max(result.travel,e.distance);
        }
        // The handbook displays only the current model. Keep shot identities
        // separate even when the second launcher fires after the first hit.
        // Sample at 20 Hz, adding exact 120 Hz cue and terminal transitions.
        if(film){
            auto log=[&](int id,Vec3 p,double distance,int state){
                const int previous=lastStatus.contains(id)?lastStatus[id]:-1;
                if(previous==state&&frame%6!=0&&!s.in.flare)return;
                lastStatus[id]=state;
                *film<<src.name<<','<<alt<<','<<paths[manoeuvre]<<','<<frame<<','<<jet.pos.x<<','<<jet.pos.y<<','
                    <<jet.pos.z<<','<<id<<','<<p.x<<','<<p.y<<','<<p.z<<','<<distance<<','<<state<<'\n';
            };
            for(const auto& shot:s.ord.shots){
                const int state=int(shot.signalled)+2*int(shot.diverted)+4*int(shot.passed||shot.outrun);
                log(shot.id,shot.pos,shot.travel,state);
            }
            for(const auto& e:s.ord.events)if(e.kind==EventKind::Impact||e.kind==EventKind::Expire){
                const bool damage=std::any_of(s.ord.events.begin(),s.ord.events.end(),[&](const auto& ev){
                    return ev.id==e.id&&ev.kind==EventKind::Damage;
                });
                log(e.id,e.pos,e.distance,damage?8:e.kind==EventKind::Expire?16:32);
            }
            if(!lead)log(0,{},0.,64);
        }
        if(!lead)break;
        for(const auto& shot:s.ord.shots)if(shot.id==lead){
            const double gap=(shot.pos-jet.pos).length();
            result.close=std::min(result.close,gap);
            result.travel=std::max(result.travel,shot.travel);
            if(src.radar()&&!result.armed&&shot.signalled)
                test(jet.pos.z>30.,"radar captured inside low band");
            result.armed|=shot.signalled;
            result.decoys|=shot.diverted;
            if(shot.weapon==W::Javelin&&!old&&!shot.diverted)test(!shot.outrun&&!shot.passed,"premature loss");
            if(trace&&frame%6==0)*trace<<src.name<<','<<old<<','<<alt<<','<<paths[manoeuvre]<<','<<t<<','
              <<jet.pos.x<<','<<jet.pos.y<<','<<jet.pos.z<<','<<shot.pos.x<<','<<shot.pos.y<<','<<shot.pos.z<<','
              <<gap<<','<<shot.travel<<','<<shot.signalled<<','<<shot.diverted<<','<<shot.passed<<'\n';
        }
        if(s.ord.hp<=0.||(s.ord.shots.empty()&&(src.type!=3||t>1.2)))break;
    }
    test(result.travel<=1000.0001,"travel beyond maximum");
    test(result.hits<=result.launched,"duplicate hit");
    return result;
}
void grid(const fs::path& folder,const Ordnance& base,Jet& jet){
    std::ofstream summary(folder/"pursuit.csv"),trace(folder/"traces.csv"),runs(folder/"scenarios.csv");
    summary<<"weapon,legacy,agl,control,attempts,launched_cases,warned_cases,first_hits,all_rounds,hits,damaged_cases\n";
    trace<<"weapon,legacy,agl,control,seconds,px,py,pz,sx,sy,sz,gap,distance,signalled,diverted,passed\n";
    runs<<"weapon,legacy,agl,control,position_x,yaw,start_kmh,launched,signalled,first_hits,hits,closest,distance,min_altitude\n";
    std::ofstream film(folder/"playback.csv");
    film<<"weapon,agl,control,frame,px,py,pz,id,sx,sy,sz,travel,state\n"<<std::fixed<<std::setprecision(4);
    int total=0;
    for(const auto& src:cases)for(bool old:{true,false})for(double alt:{22.,55.,105.}){
        Count sample,flare;
        for(int path=0;path<5;++path){
            Count window;
            for(double x:{180.,245.,300.,335.})for(int yaw:{-90,90,-145,145,0})for(int speed:{280,350}){
                detail=std::string(src.name)+" "+paths[path]+" "+std::to_string(alt)+" "+std::to_string(yaw);
                const auto result=fly(base,jet,src,old,alt,x,yaw,path,speed,
                    x==300.&&yaw==90&&speed==350&&alt<=55.?&trace:nullptr,
                    x==300.&&yaw==90&&speed==350&&!old?&film:nullptr);
                window.add(result);if(path<3)sample.add(result);else if(path==4)flare.add(result);++total;
                runs<<src.name<<','<<old<<','<<alt<<','<<paths[path]<<','<<x<<','<<yaw<<','<<speed<<','
                    <<result.launched<<','<<result.armed<<','<<result.first<<','<<result.hits<<','
                    <<result.close<<','<<result.travel<<','<<result.minHeight<<'\n';
            }
            summary<<src.name<<','<<old<<','<<alt<<','<<paths[path]<<','<<window.runs<<','<<window.launched<<','
                   <<window.armed<<','<<window.hit<<','<<window.rounds<<','<<window.impacts<<','<<window.damaged<<'\n';
        }
        std::cout<<src.name<<" old="<<old<<" agl="<<alt<<" held/twist first hits: "<<sample.hit<<"/"<<sample.launched
                 <<" damaged "<<sample.damaged<<"  total rounds "<<sample.impacts<<"/"<<sample.rounds<<" | flare "<<flare.hit<<"/"<<flare.launched<<'\n';
        if(alt==22.&&!src.radar())test((old||!src.bypass)==(sample.launched==0),"low gate regression");
        // Crossing out of the band during a pull-up permits a first radar capture.
        if(src.type==3&&!old){
            test(sample.launched==120&&sample.rounds==240&&sample.hit>65,"AA missile availability");
            // Both the closest pass and the wider turns can hit. Require
            // genuine misses in the pair and a response to countermeasures
            // instead of assuming some first hits must be lost to immunity.
            if(alt==22.)test(sample.impacts<sample.rounds&&flare.damaged<10,"no AA evasion or flare response");
        }
    }
    test(bool(summary)&&bool(trace)&&bool(runs)&&bool(film),"writing flight records");
    std::cout<<"PASS Pursuit "<<total<<" actual input comparisons, "<<checks<<" checks\n";
}
}
int main(int argc,char** argv){
    try{
        test(argc==3,"expected input and output directories");
        const fs::path folder=argv[2];fs::create_directories(folder);
        Pilot p;test(p.load(argv[1],{}),"missing controls");hangar::firstFlight(p.opt);
        Jet jet;test(jet.load(fs::path(argv[1])/"curves.dat"),"missing flight data");jet.cfg=p.opt.craft[0];
        Ordnance base;test(base.load(fs::path(argv[1])/"ordnance.dat"),"missing ordnance");
        rotorControls(folder,base);admission(base);playerGates(base);grid(folder,base,jet);return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL Pursuit "<<e.what()<<'\n';return 1;}
}
