// Airshift | replay fixed inputs through the production 120 Hz solver.
// These are game tests. No on-screen sample is treated as world telemetry.
#include "RangeSession.h"
#include "Hangar.h"
#include "LaunchData.h"
#include "Settings.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
namespace {
using namespace air;
namespace fs=std::filesystem;
using W=Weapon;using U=Unit;
int checks=0;
std::string label;
void check(bool ok,const std::string& what){
    ++checks;if(!ok)throw std::runtime_error(label+" / "+what);
}
bool near(double x,double y,double tol=1.e-6){return std::abs(x-y)<tol;}
double degrees(Vec3 a,Vec3 b){return std::atan2(cross(a,b).length(),dot(a,b))/rad;}
constexpr double inf=std::numeric_limits<double>::infinity();
struct Row{const char* name;W w;U craft;double opening,burst;bool paired;};
constexpr Row rows[]={
    {"mg762",W::MG762,U::Scout,.2,.25,true},{"cannon20",W::Cannon20,U::Scout,.15,.25,true},
    {"cannon25",W::Cannon25,U::Jet,.2,.25,false},{"cannon30",W::Cannon30,U::Jet,.15,.25,false},
    {"rocket70",W::Rocket70,U::Jet,0,0,true},{"infantry",W::Infantry,U::Scout,0,0,true},
    {"vehicle",W::Vehicle,U::Heavy,0,0,true},{"wire",W::Wire,U::Heavy,0,0,false},
    {"jetRadar",W::JetRadar,U::Jet,0,0,true},{"ground",W::Ground,U::Scout,3,3,true},
    {"heavyAir",W::AirMissile,U::Heavy,3,3,true},{"jetAir",W::JetAir,U::Jet,3,3,true}
};
struct Rig {
    Ordnance o;
    CombatInput in;
    std::vector<Target> targets;
    TerrainQuery world;
    Rig(const Ordnance& base,bool table,int seed=213,int speed=100):o(base){
        o.configure(true,true,false,1,100,100,speed,true,true,true,table);
        o.reset(seed);
        in.craft=U::Heavy;in.weapon=W::Wire;in.pos={0,0,850};in.customAim=true;
        in.aimOrigin=in.muzzle=in.pos;in.aimDir={1,0,0};
    }
    void step(){o.step(in,targets,world);}
    const Shot& fire(){
        in.fire=true;
        for(int n=0;n<440;++n){
            step();
            if(std::any_of(o.events.begin(),o.events.end(),[](const auto& e){return e.kind==EventKind::Launch&&!e.enemy;})){
                in.fire=false;return o.shots.back();
            }
        }
        throw std::runtime_error(label+" / never fired");
    }
    void plane(double x){
        world.trace=[x](Vec3 a,Vec3 b){
            if(a.x>=x)return 0.;
            return b.x>=x?(b-a).length()*(x-a.x)/(b.x-a.x):inf;
        };
    }
};
struct Stats {
    double sum=0,sum2=0,peak=0;int n=0;
    void add(double v){sum+=v;sum2+=v*v;peak=std::max(peak,v);++n;}
    double rms()const{return std::sqrt(sum2/n);}
};
void dispersion(const Ordnance& base,const fs::path& dir){
    std::ofstream summary(dir/"dispersion.csv"),hits(dir/"impacts.csv");
    summary<<"weapon,version,shots,first_rms_deg,first_max_deg,second_rms_deg,second_max_deg,ports_span_m,plane_m,first_offset_rms_m,second_offset_rms_m\n";
    hits<<"weapon,version,seed,shot,port_y,launch_deg,plane_x,plane_y,plane_z,arrival_s\n";
    summary<<std::setprecision(9);hits<<std::setprecision(8);
    for(const auto& r:rows)for(bool table:{false,true}){
        label=std::string(r.name)+(table?" table":" legacy");
        Stats angles[2],offsets[2];double span=0.;
        const bool locked=r.opening>=1.;
        const double x=locked?85.:250.;
        for(int seed=1;seed<=128;++seed){
            Rig t(base,table,int((std::uint32_t(seed)*2654435761U)>>1));
            check(t.o.spec(r.w).tableFire==table,"wrong launch data path");
            t.in.weapon=r.w;t.in.craft=r.craft;
            if(locked){
                Target target;target.kind=r.w==W::Ground?U::AA:U::Jet;target.pos=t.in.pos+Vec3{185.,0.,0.};
                target.id=1;target.hp=10000.;target.radius=1.;t.targets.push_back(target);
            }
            // The plane is a ruler, not an obstacle. Interpolate the two
            // crossing samples, using the real post-guidance projectile.
            t.in.fire=true;
            int starts=0,crossings=0;Vec3 ports[2]{};double shotAngle[2]{};
            for(int frame=0;frame<1100&&crossings<2;++frame){
                t.step();
                for(const auto& e:t.o.events)if(e.kind==EventKind::Launch){
                    check(starts<2,"unexpected extra launch");
                    ports[starts]=e.pos;
                    if(starts==1)span=std::abs(ports[0].y-ports[1].y);
                    const auto y=e.pos.y-t.in.aimOrigin.y,z=e.pos.z-t.in.aimOrigin.z;
                    const Vec3 expected=r.w==W::Wire?Vec3{std::sqrt(1.e6-y*y-z*z),-y,-z}.unit():
                        (t.in.aimOrigin+Vec3{300.+e.pos.x,0,0}-e.pos).unit();
                    const auto a=degrees(expected,e.dir);
                    angles[starts].add(a);shotAngle[starts]=a;
                    if(table)check(a<=(starts?r.burst:r.opening)+.000001,"angle outside table");
                    if(++starts==2)t.in.fire=false;
                }
                for(const auto& s:t.o.shots){
                    if(s.prev.x>=x||s.pos.x<x)continue;
                    const double f=(x-s.prev.x)/(s.pos.x-s.prev.x);
                    const auto hit=mix(s.prev,s.pos,f)-t.in.pos;
                    int index=s.id-1;
                    check(index==0||index==1,"shot order");
                    offsets[index].add(std::hypot(hit.y,hit.z));
                    hits<<r.name<<','<<table<<','<<seed<<','<<index+1<<','<<ports[index].y<<','<<shotAngle[index]
                        <<','<<x<<','<<hit.y<<','<<hit.z<<','<<s.age-(1.-f)*dt<<'\n';
                    ++crossings;
                }
            }
            check(crossings==2,"ruler not reached by both shots");
        }
        for(int j=0;j<2;++j){
            check(angles[j].n==128&&offsets[j].n==128,"lost shots");
            if(!table)continue;
            const auto radius=j?r.burst:r.opening;
            if(radius==0.)check(angles[j].peak<1.e-6,"invented random spread");
            else{
                check(angles[j].rms()>radius*.61&&angles[j].rms()<radius*.80,"distribution collapsed");
                check(angles[j].peak>.93*radius,"cone not covered");
            }
        }
        if(table)check(r.paired?span>2.:span<1.e-6,"unexpected port sequence");
        else check(span<1.e-6,"legacy unexpectedly moved");
        summary<<r.name<<','<<table<<','<<angles[0].n*2<<','<<angles[0].rms()<<','<<angles[0].peak<<','
               <<angles[1].rms()<<','<<angles[1].peak<<','<<span<<','<<x<<','<<offsets[0].rms()<<','<<offsets[1].rms()<<'\n';
    }
}
void transfers(const Ordnance& base,const fs::path& dir){
    std::ofstream out(dir/"tracking.csv"),summary(dir/"retarget.csv");
    out<<"profile,time_s,x_m,y_m,z_m,crosshair_y_m,heading_deg,segment_m,path_m\n";
    summary<<"profile,wall_m,sight_shift_m,slew_deg_s,displacement_m,miss_m,flight_s,path_m\n";
    for(int range:{135,250,400,600})for(bool table:{false,true}){
        label="wall "+std::to_string(range);
        Rig r(base,table);
        r.plane(range);
        Vec3 from=r.fire().pos,previous=from,heading=r.o.shots.front().dir;
        const double y=.16*range;
        bool done=false;
        double peak=0,walked=0;
        for(int i=1;i<1400&&!done;++i){
            const double t=i*dt;
            const double aim=y*smooth(.4,.7,t);
            r.in.aimDir=Vec3{double(range),aim,0}.unit();
            r.step();
            check(!r.o.lockId&&r.o.alerts.empty(),"manual steering created a lock");
            if(!r.o.shots.empty()){
                const auto& s=r.o.shots[0];
                const double turn=degrees(heading,s.dir)/dt;
                peak=std::max(turn,peak);
                check(turn<60.0001,"unbounded turn");
                const auto d=(s.pos-previous).length();
                check(near(d,dt*100.),"wrong speed");walked+=d;
                check(near(walked,s.travel),"distance counter");
                if(range==250&&(i%3)==0)out<<table<<','<<t<<','<<s.pos.x<<','<<s.pos.y<<','<<s.pos.z-r.in.pos.z<<','<<aim<<','
                    <<std::atan2(s.dir.y,s.dir.x)/rad<<','<<d<<','<<s.travel<<'\n';
                previous=s.pos;heading=s.dir;
            }
            for(const auto& e:r.o.events)if(e.kind==EventKind::Impact){
                walked+=(e.pos-previous).length();
                check(near(walked,e.distance,.0001)&&near(e.pos.x,range,.00011),"impact mismatch");
                double miss=std::hypot(e.pos.y-y,e.pos.z-r.in.pos.z);
                if(table)check(miss<.02,"did not reach sight point");
                summary<<table<<','<<range<<','<<y<<','<<peak<<','<<(e.pos-from).length()<<','<<miss<<','<<t<<','<<e.distance<<'\n';
                done=true;
            }
        }
        check(done,"never hit wall");
    }
}
void lastAim(const Ordnance& base,const fs::path& dir){
    std::ofstream proof(dir/"wire-coast.csv");
    proof<<"table_fire,elevation_deg,drop_percent,metres,seconds,max_path_error_m\n";
    label="wire coast, last point and re-entry";
    for(bool table:{false,true})for(int elevation:{-22,0,29})for(int drop:{0,100,200}){
        Rig r(base,table);
        r.o.configure(true,true,false,1,100,drop,100,true,true,true,table);
        WeaponFeelSet set{};set[static_cast<int>(W::Wire)].drop=drop;r.o.configureFeel(set);
        r.in.aimDir=Quat::euler(.12,elevation*rad,0.).forward();
        const auto launch=r.fire();
        check(launch.profile.gravity==0&&r.o.waveSpec(W::FootWire).gravity==0,"drop scale leaked");
        r.in.weapon=W::Vehicle;
        double error=0.;bool ended=false;
        for(int i=1;i<=1200;++i){
            r.in.aimDir=Quat::euler(i*.017,.4,0.).forward();
            r.in.aimOrigin=r.in.pos+=Vec3{.15,.09,-.07};
            r.step();
            if(!r.o.shots.empty()){
                const auto& q=r.o.shots.front();
                const auto miss=(q.pos-launch.pos-launch.dir*q.travel).length();
                error=std::max(miss,error);
                check(miss<1.e-7&&dot(q.dir,launch.dir)>1.-1.e-10,"curved with no command");
            }
            for(const auto& e:r.o.events)if(e.kind==EventKind::Expire){
                check((e.pos-launch.pos-launch.dir*1000.).length()<1.e-7&&i==1200,"endpoint");
                proof<<table<<','<<elevation<<','<<drop<<','<<e.distance<<','<<i*dt<<','<<error<<'\n';
                ended=true;
            }
        }
        check(ended,"range not reached");
    }
    for(int mode=0;mode<2;++mode)for(bool table:{false,true})for(bool client:{false,true}){
        Rig r(base,table);
        r.o.configure(client,true,false,1,100,200,100,true,true,true,table);
        r.plane(660.);r.fire();
        for(int i=0;i<64;++i)r.step();
        Vec3 spot{660.,210.,878.};
        r.in.aimDir=(spot-r.in.pos).unit();r.step();
        check((r.o.shots.at(0).cursor-spot).length()<1.e-6,"sampled the wrong point");
        if(mode)r.in.rear=true;else r.in.weapon=W::Vehicle;
        r.in.aimDir={0.,-1.,0.};
        r.in.pos=r.in.aimOrigin={45.,50.,880.};
        bool struck=false;
        for(int i=0;i<1100&&!struck;++i){
            r.step();
            for(const auto& e:r.o.events)if(e.kind==EventKind::Impact){
                check((e.pos-spot).length()<.002,"lost last point during release turn");
                struck=true;
            }
        }
        check(struck,"missed last world-space point");
    }
    Rig old(base,true);
    old.o.configure(true,true,false,1,100,100,100,true,true,true,true,false,false,true);
    auto launch=old.fire();old.in.weapon=W::Vehicle;
    for(int i=0;i<240;++i)old.step();
    check(near(launch.profile.gravity,10.)&&old.o.shots.at(0).dir.z<-.1,"legacy tape changed");
}
// The same release must fly the same path when a target moves or disappears.
// The last surface crossing is not a second lock, fuse, or range limit.
void coastPastTarget(const Ordnance& base,const fs::path& dir){
    label="stowed wire keeps a fixed world point after a moving target leaves";
    std::ofstream csv(dir/"wire-moving.csv");
    csv<<"table,mode,removed,closest_m,continued_m,total_path_m,max_replay_error_m\n";
    for(bool table:{false,true})for(bool rear:{false,true}){
        std::vector<Vec3> trace;
        for(bool removed:{false,true}){
            Rig r(base,table);
            r.in.mapRule=-1;r.in.allowedTypes=0;
            r.fire();
            for(int n=0;n<52;++n)r.step();
            Target t;t.id=114;t.kind=U::Light;t.radius=3.75;t.pos={540.,82.,902.};
            r.targets.push_back(t);
            r.in.aimDir=(t.pos-r.in.aimOrigin).unit();
            r.step();
            const auto pin=r.o.shots.at(0).cursor;
            check((pin-(t.pos-r.in.aimDir*t.radius)).length()<1.e-7,"failed surface sample");
            if(rear)r.in.rear=true;else r.in.weapon=W::Vehicle;
            if(removed)r.targets.clear();
            double miss=inf,extra=0.,total=0.,error=0.;
            bool past=false,expired=false;
            Vec3 tangent{},prev=r.o.shots.at(0).pos;
            std::size_t i=0;
            for(;i<1240&&!expired;++i){
                r.in.aimDir=Quat::euler(i*.027,-.2,0.).forward();
                r.in.pos+=Vec3{.02,-.04,.06};r.in.aimOrigin=r.in.pos;
                if(!removed){
                    auto& moving=r.targets.front();moving.vel={0.,19.,0.};
                    moving.priorPos=moving.pos;moving.hasPrior=true;moving.pos+=moving.vel*dt;
                }
                r.step();
                Vec3 now{};
                if(r.o.shots.empty()){
                    for(const auto& e:r.o.events)if(e.kind==EventKind::Expire&&!e.enemy){
                        expired=true;now=e.pos;total=e.distance;
                    }
                    check(expired,"disappeared before reaching the path limit");
                }else{
                    const auto& s=r.o.shots.at(0);
                    check(!s.target&&(s.cursor-pin).length()<1.e-8,"actor tracking or sight leak");
                    now=s.pos;
                }
                const auto line=now-prev;
                const auto u=clamp(dot(pin-prev,line)/line.length2(),0.,1.);
                miss=std::min(miss,(prev+line*u-pin).length());
                if(past){
                    check(dot(line.unit(),tangent)>1.-1.e-8,"turn-back at the old target");
                    extra+=line.length();
                }else if(dot(now-pin,line)>=0.){
                    past=true;tangent=line.unit();
                }
                if(!removed)trace.push_back(now);
                else error=std::max(error,(now-trace.at(i)).length());
                prev=now;
            }
            check(expired&&past&&near(total,1000.)&&extra>400.&&miss<.002,"failed pass/coast");
            check(trace.size()==i&&error<1.e-8,"motion of the old target affected flight");
            csv<<table<<','<<(rear?"rear":"stow")<<','<<removed<<','<<miss<<','<<extra<<','<<total<<','<<error<<'\n';
        }
    }
}

void release(const Ordnance& base,const fs::path& dir){
    label="dual wire change and release";
    Rig r(base,true);std::ofstream log(dir/"handoff.csv");
    log<<"time_s,manual,id,x_m,y_m,z_m,metres,age_s,turn_deg_s\n";
    const auto& spec=r.o.spec(W::Wire);
    check(near(spec.speed,100)&&near(spec.top,100)&&near(spec.gravity,0)&&near(spec.flat,20)&&near(spec.range,1000)
         &&near(spec.interval,2.5)&&near(spec.reload,30)&&spec.capacity==2,"wrong reference");
    check(near(r.o.spec(W::FootWire).speed,40)&&near(r.o.spec(W::FootWire).lock,0),"infantry mixup");
    Vec3 pos[3]{},head[3]{};double legs[3]{};int expired=0,admitted=0;bool independent=false;
    for(int i=0;i<1580;++i){
        const double t=i*dt;
        r.in.fire=i==0||i==300;
        const bool manual=!(i>=370&&i<465)&&!(i>=610&&i<681);
        r.in.weapon=manual?W::Wire:W::Vehicle;
        r.in.aimDir=Quat::euler(.48*std::sin(t*2.5),.1*std::cos(1.2*t),0.).forward();
        if(!manual)r.in.aimDir={0,-1,0};
        r.step();
        check(r.o.alerts.empty(),"wire was announced");
        for(const auto& e:r.o.events){
            check(e.id==1||e.id==2,"unexpected event");
            if(e.kind==EventKind::Launch){pos[e.id]=e.pos;head[e.id]=e.dir;++admitted;}
            if(e.kind==EventKind::Expire){
                legs[e.id]+=(pos[e.id]-e.pos).length();++expired;
                check(near(legs[e.id],1000)&&near(e.distance,1000),"wire did not travel 1000");
                check(i==(e.id==1?1200:1500),"wrong expiration time");
            }
        }
        for(const auto& s:r.o.shots){
            auto& p=pos[s.id];auto& h=head[s.id];
            const double turn=degrees(h,s.dir)/dt;
            check(turn<=60.00001,"instant release or reacquisition");
            legs[s.id]+=(p-s.pos).length();
            check(near(legs[s.id],s.travel)&&near(s.travel,100*s.age),"projection instead of path");
            check(near(s.speed,100.)&&s.dir.valid()&&s.pos.valid(),"speed, numeric");
            const auto c=std::find_if(r.o.courses.begin(),r.o.courses.end(),[&](const auto& q){return q.id==s.courseId;});
            check(c!=r.o.courses.end()&&near(c->speed,s.speed)&&near(c->elapsed,s.age)&&
                near(c->turnRate,turn,.0002)&&c->settling==s.releaseTurn,"telemetry disagrees");
            if(s.age>0&&i%3==0)log<<t<<','<<manual<<','<<s.id<<','<<s.pos.x<<','<<s.pos.y<<','<<s.pos.z<<','<<s.travel<<','<<s.age<<','<<turn<<'\n';
            if(!manual)check(dot(s.wireCommand,r.in.aimDir)<.98,"tracked stowed aim");
            if(i==465||i==681)check(!s.releaseTurn,"did not take control again");
            p=s.pos;h=s.dir;
        }
        if(!manual&&r.o.shots.size()==2&&degrees(r.o.shots[0].dir,r.o.shots[1].dir)>.1)independent=true;
    }
    check(admitted==2&&expired==2&&independent,"independent dual shots");
}
void mounts(const fs::path& data,const Ordnance& base){
    label="measured sockets";
    FlightModels m;std::string error;check(m.load(data,error),"mesh "+error);
    for(const auto& r:rows){
        if(!(r.paired||r.w==W::Wire))continue;
        Rig t(base,true);t.in.weapon=r.w;t.in.craft=r.craft;
        const char* p=r.craft==U::Jet?"bay_doors":r.craft==U::Scout?
            (r.w==W::Cannon20||r.w==W::MG762?"body_5":"body_3"):r.w==W::Vehicle?"body_4":"body_3";
        const Model* model=m.airframe(r.craft);check(model!=nullptr,"airframe");
        auto part=model->find(p);check(part!=nullptr,"mount mesh");
        t.in.rot=Quat::euler(-.3,.51,-.6);t.in.aimDir=t.in.rot.forward();
        Target target;target.kind=r.w==W::Ground?U::AA:U::Jet;target.pos=t.in.pos+t.in.aimDir*180.;
        target.id=1;t.targets.push_back(target);
        auto port=t.in.rot.conj().rotate(t.fire().pos-t.in.pos);
        double x=-inf;const auto at=model->pose(*part,{});
        for(const auto& v:part->geo.vertices){
            auto q=at.point({v.x,v.y,v.z});
            if(q.y>(r.craft==U::Jet?1.45:r.craft==U::Heavy&&r.w!=W::Vehicle?2.:.5))x=std::max(x,q.x);
        }
        int count=0;Vec3 centroid{};
        for(const auto& v:part->geo.vertices){
            auto q=at.point({v.x,v.y,v.z});
            if(q.y>(r.craft==U::Jet?1.45:r.craft==U::Heavy&&r.w!=W::Vehicle?2.:.5)&&q.x>x-(r.craft==U::Heavy&&r.w!=W::Vehicle?.012:.01)){
                ++count;centroid+=q;
            }
        }
        check(count>0&&(port-centroid/count).length()<.004,std::string("port vs model ")+r.name);
    }
}
void adjustments(const fs::path& data,const Ordnance& base,const fs::path& folder){
    label="independent multipliers";
    Pilot pilot;check(pilot.load(data,{}),"read settings");
    hangar::firstFlight(pilot.opt);
    pilot.opt.setAircraft(2);pilot.opt.secondary[2]=0;
    std::ofstream csv(folder/"multipliers.csv");
    csv<<"global_pct,per_weapon_pct,display_mps,launch_mps,measured_1s_m,in_flight_mps,next_mps\n";
    const auto wire=static_cast<size_t>(W::Wire);
    for(const auto global:{50,100,125,150})for(const auto local:{50,100,125,150}){
        Rig t(base,true,11,global);
        WeaponFeelSet feel{};feel[wire].speed=local;
        pilot.opt.travelScale=global;pilot.opt.feel=feel;
        t.o.configureFeel(feel);
        const double expected=global*local*.01;
        auto shot=t.fire();
        const auto options=Settings{}.rows(pilot);
        auto entry=std::find_if(options.begin(),options.end(),[](const auto& row){return row.name=="副武器 · 弹体速度";});
        check(entry!=options.end(),"speed row missing");
        const auto delim=entry->value.find(" / ");
        check(delim!=std::string::npos,"effective speed missing");
        const double displayed=std::stod(entry->value.substr(delim+3));
        check(near(displayed,expected,.051)&&near(shot.speed,expected)&&near(shot.profile.top,expected),"effective speed");
        // Reconfigure during travel, then measure the original course in world space.
        t.o.configure(true,true,false,1,100,100,100,true,true,true,true);
        t.o.configureFeel({});
        for(int i=0;i<120;++i)t.step();
        const auto after=t.o.shots.at(0);
        check(near(after.travel,expected)&&near((after.pos-shot.pos).length(),expected,.01),"old course retimed");
        auto next=t.fire();
        check(next.id!=after.id&&near(next.speed,100.)&&near(after.speed,expected),"next shot not reconfigured");
        csv<<global<<','<<local<<','<<displayed<<','<<shot.speed<<','<<after.travel<<','<<after.speed<<','<<next.speed<<'\n';
    }
    for(const auto multiplier:{0,50,100,200}){
        Rig r(base,true,379);r.in.craft=U::Scout;r.in.weapon=W::MG762;
        WeaponFeelSet feel{};feel[static_cast<size_t>(W::MG762)].scatter=multiplier;
        r.o.configureFeel(feel);
        check(near(r.o.spec(W::MG762).spread/rad,.2*multiplier/100.),"spread multiplier");
        check(r.o.spec(W::Cannon20).spread>0&&r.o.spec(W::Wire).spread==0,"spread leak");
        const auto shot=r.fire();
        const auto axis=(r.in.aimOrigin+Vec3{300.+shot.pos.x,0,0}-shot.pos).unit();
        const double a=degrees(axis,shot.dir);
        check(a<=.2*multiplier*.01+1.e-7&&(multiplier!=0?a>0.:a<1.e-9),"scatter did not reach launch");
        check(std::abs(shot.pos.y)>1.39,"scatter disabled the mount");
        for(int i=0;i<100;++i)r.step();
        const auto second=r.fire();
        check(shot.pos.y*second.pos.y<0,"alternating barrels");
        const auto other=(r.in.aimOrigin+Vec3{300.+second.pos.x,0,0}-second.pos).unit();
        check(degrees(other,second.dir)<=.2*multiplier*.01+1.e-7,"bloom did not recover");
    }
}
void contact(const Ordnance& base){
    label="wire contact and cover";
    for(int mode=0;mode<6;++mode){
        Rig r(base,true);
        const auto initial=r.fire();
        auto& s=r.o.shots.front();
        // Aligned horizontal segment. Keep the new guidance off while testing
        // sub-step impacts; all these probes are inside the zero-gravity part.
        r.in.weapon=W::Vehicle;
        s.wireCommand=s.dir=s.launch={1,0,0};
        s.cursor=s.pos+s.dir*1000.;
        Target t;t.kind=U::AA;t.id=7;t.radius=.1;t.hp=1000.;
        t.pos=initial.pos+Vec3{.6,mode==0?.199:.201,0.};
        if(mode==2||mode==3){
            t.pos.y=initial.pos.y;
            r.plane(initial.pos.x+(mode==2?.22:.54));
        }else if(mode>=4){
            t.kind=U::Scout;t.useHull=true;t.radius=10.;
            // Intersect the main fuselage from the forward side by reversing it.
            t.rot=Quat::euler(pi,0,0);
            t.pos=initial.pos+Vec3{(.65+3.45)*.8+.10+.25,0.,-.07*.8};
            if(mode==5){t.hasPrior=true;t.priorRot=t.rot;t.priorPos=t.pos+Vec3{.20,0,0};}
        }
        r.targets.push_back(t);r.step();
        if(mode==1){check(r.o.shots.size()==1&&r.o.hits==0,"inflated small target");continue;}
        check(r.o.shots.empty(),"missed sub-step impact");
        check(!r.o.courses.empty(),"course record");
        const double at=r.o.courses[0].metres;
        if(mode==2)check(r.o.hits==0&&near(at,.22,.0001),"hit through cover");
        if(mode==0)check(near(at,.60-std::sqrt(.04-.199*.199),.00001),"radius omitted");
        if(mode==3)check(near(at,.4,.0001),"target before cover");
        if(mode==4)check(near(at,.25,.00001),"aircraft contact delayed to end of tick");
        if(mode==5)check(near(at,.45*(100.*dt)/(100.*dt+.20),.00001),"moving body entry");
    }
}
void live(const fs::path& data){
    label="live session";Pilot p;RangeSession session;std::string err;
    check(p.load(data,{})&&session.load(data,err),"load");
    hangar::firstFlight(p.opt);p.opt.setAircraft(2);p.opt.course=2;p.opt.secondary[2]=0;
    p.opt.gunsAA=p.opt.gunsRoad=p.opt.enemyFire=false;p.opt.threats=0;
    for(int hz:{30,60,90,120,144}){
        session.reset(p.opt);FixedClock clock;int tick=0;
        for(int frame=0;frame<hz*2;++frame){
            int count=clock.advance(1./hz);
            while(count--){
                Command c;c.select=tick==0?2:0;c.fire=tick==0;session.step(c);++tick;
            }
        }
        check(session.selected()==W::Wire&&session.ord.shots.size()==1,"session did not fire");
        auto& a=session.ord.shots[0];
        check(tick==240&&a.profile.tableFire&&near(a.speed,100.)&&near(a.travel,239.*dt*100),"render clock speed");
    }
}
}
int main(int argc,char** argv){
    try{
        check(argc==3,"TestLaunch <Flight> <output>");
        const fs::path dir=argv[2],data=argv[1];fs::create_directories(dir);
        Ordnance base;check(base.load(data/"ordnance.dat"),"ordnance");
        dispersion(base,dir);transfers(base,dir);lastAim(base,dir);coastPastTarget(base,dir);release(base,dir);mounts(data,base);live(data);adjustments(data,base,dir);contact(base);
        std::cout<<"PASS Launch "<<checks<<" checks, 6144 shots, 4 transfer distances, dual control, 5 render rates, 16 paired multipliers and 6 contact cases\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL Launch "<<e.what()<<"\n";return 1;}
}
