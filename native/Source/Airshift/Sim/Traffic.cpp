// Airshift | an offline practice schedule adapted from v2.1.3. See NOTICE.md.
// The scene selects an exercise and its visible sources. Ordnance remains the
// only authority for acquiring, releasing, hitting and raising an actual cue.
#include "Traffic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace air {
namespace traffic {
constexpr double eps=1.e-8,inf=std::numeric_limits<double>::infinity();
constexpr int bit(int type) {return 1<<(type-1);}
constexpr int designations=bit(2)|bit(4)|bit(10);
constexpr int aircraft=bit(8)|bit(9);
constexpr int antiAir=bit(3)|bit(5);
constexpr bool guided(int type) {return type==1||type==2||type==3||type==4||type==9||type==10;}
constexpr bool duel(const Options& opt) {return opt.course==3||(opt.course==4&&opt.lesson>=6&&opt.lesson<=14);}
constexpr int cards(const Options& opt) {
    if(opt.course==1||opt.course==2) return opt.threats&1023;
    if(opt.course==3) return opt.opponent==1?0:opt.opponent==2?bit(9):aircraft;
    if(opt.course==4&&opt.lesson==5) return bit(1);
    return 0;
}
constexpr double band(Unit kind) {
    switch(kind) {
    case Unit::Jet:return 600;
    case Unit::Transport:return 450;
    case Unit::Heavy:return 410;
    default:return 200;
    }
}
constexpr double pace(Unit kind) {
    switch(kind) {
    case Unit::Light:return 19;
    case Unit::Runner:return 26;
    case Unit::Tank:return 11;
    case Unit::LightTank:return 16;
    case Unit::Hauler:return 13;
    default:return 0;
    }
}
constexpr double rivalPace(Unit kind,int level) {
    return (kind==Unit::Jet?350./3.6:kind==Unit::Heavy?61.:68.)*(.83+.08*level);
}
constexpr int chooseCard(int mask,int preferred) {
    if((mask&antiAir)==antiAir) return preferred;
    return mask&bit(3)?3:mask&bit(5)?5:0;
}
double unit(std::uint32_t& state) {
    state=1664525u*state+1013904223u;
    return state/4294967296.;
}
double wrap(double a) {return std::atan2(std::sin(a),std::cos(a));}
double horizontal(Vec3 p) {return std::hypot(p.x,p.y);}
double yaw(Vec3 p) {return std::atan2(p.y,p.x);}
double pitch(Vec3 p) {return std::atan2(p.z,horizontal(p));}
double ease(double seconds,double k) {return 1.-std::exp(-seconds*k);}
bool visible(const Terrain& terrain,Vec3 a,Vec3 b) {return terrain.trace(a,b)>=(b-a).length()-eps;}
double height(const Terrain& terrain,Vec3 point) {return point.z-terrain.below(point);}
double durability(Unit kind,bool classic) {
    // flight.js paths, stage.js initStage. Rival and live air-patrol actors
    // always use a 100-point bar, unlike the classic airborne marks.
    if(kind==Unit::Laser) return classic ? 40. : 30.;
    if(!classic) return 100.;
    if(kind==Unit::Light || kind==Unit::Dummy) return 40.;
    if(kind==Unit::Runner) return 30.;
    return isAirUnit(kind) ? 50. : 100.;
}
Vec3 onGround(const Terrain& terrain,double x,double y,double lift) {
    return {x,y,terrain.floor(x,y)+lift};
}
Vec3 roadAt(const Terrain& terrain,std::size_t route,const std::vector<double>& lengths,double distance) {
    const auto& samples=terrain.roads[route];
    distance=clamp(distance,0,lengths.back());
    const auto it=std::upper_bound(lengths.begin()+1,lengths.end()-1,distance);
    const std::size_t k=static_cast<std::size_t>(it-lengths.begin());
    const auto p=mix(samples[k-1],samples[k],(distance-lengths[k-1])/(lengths[k]-lengths[k-1]));
    return onGround(terrain,p.x,p.y,2.45);
}
double closest(const std::vector<Vec3>& samples,const std::vector<double>& lengths,Vec3 point) {
    double best=inf,along=0;
    for(std::size_t k=1;k<samples.size();++k) {
        auto offset=point-samples[k-1],direction=samples[k]-samples[k-1];
        offset.z=0;direction.z=0;
        const double f=sat(dot(direction,offset)/direction.length2());
        const double gap=(offset-direction*f).length2();
        if(gap<best) {best=gap;along=mix(lengths[k-1],lengths[k],f);}
    }
    return along;
}
} // namespace traffic

#include "PracticeRoutes.inl"
#include "RoutePilot.inl"

void Traffic::pushAircraft(int id,Vec3 shift,Vec3 impulse,const Strike& hit){
    for(auto& t:targets)if(t.id==id){
        t.pos+=shift;t.vel+=impulse;
        if(auto pos=pilots.find(id);pos!=pilots.end())pos->second.bump(t,impulse,hit);
        if(rivalPilot.source==id&&rivalPilot.body.loaded()){
            auto& r=rivalPilot;
            r.body.pos=t.pos;r.body.vel=t.vel;
            r.contact.spin+=cross(hit.arm,impulse)*.026;
            if(r.contact.spin.length()>1.4)r.contact.spin=r.contact.spin.unit()*1.4;
        }
        return;
    }
}
double Traffic::random() {return traffic::unit(rng);}
Target& Traffic::add(Unit kind,Job job,Vec3 pos,int index) {
    static constexpr double sizes[]{6.4,5.25,4.25};
    auto& record=actors.emplace_back();
    record.job=job;
    record.index=index;
    auto& target=targets.emplace_back();
    target.id=freshID++;
    target.kind=kind;target.pos=pos;
    target.radius=sizes[level]*(kind==Unit::Dummy?.62:1.);
    target.hp=job==Job::Rival||job==Job::AirPatrol ? 100. : traffic::durability(kind,classicScore);
    target.scenery=job==Job::Crew;
    target.useHull=job==Job::Rival;
    return target;
}

void Traffic::reset(const Terrain& terrain,const Options& opt,bool classic,std::optional<Vec3> spawn,
                    const Jet* pilot) {
    using namespace traffic;
    *this=Traffic{};
    classicScore=classic;
    fixedStart=opt.startRange!=0;
    targets.reserve(48);actors.reserve(48);
    session=opt.course;
    custom=session==2&&!opt.legacy213;
    if(custom)rules=opt.training.custom;
    lesson=opt.lesson;
    level=std::clamp(opt.difficulty,0,2);
    rng=opt.seed^0x41534654u;
    auto sourceRng=opt.seed^0x43554553u;
    angle=(unit(sourceRng)-.5)*.72;
    const bool entry=duel(opt);
    const bool training=session==1||session==2||(session==4&&(lesson==4||lesson==5));
    Vec3 player=entry?terrain.entry(false,session==4,session==3&&!opt.legacyFlight):training?terrain.range:opt.aircraft?terrain.rotor:terrain.jet;
    if(opt.spawnHeight>0) player.z=terrain.floor(player.x,player.y)+opt.spawnHeight;
    if(spawn) player=*spawn;
    if(session==2&&(personal=terrain.personal())){
        auto n=personal->routes.size();targets.resize(n);actors.resize(n);
        mask=localMask(cards(opt));next=mask&511?3.2:0.;
        for(size_t i=0;i<n;++i)spawnRoute(terrain,i,player);
        return;
    }
    if(entry) enterRival(terrain,opt,player,pilot);
    else {
        if(session!=1) setupRange(terrain);
        if(session==1 || session==2) setupAA(terrain,player,opt.aircraft==0);
    }
    selectCards(terrain,opt,player,cards(opt));
}

void Traffic::setupRange(const Terrain& terrain) {
    using namespace traffic;
    distances.resize(terrain.roads.size());
    for(std::size_t id=0;id<terrain.roads.size();++id) {
        const auto& points=terrain.roads[id];
        auto& lengths=distances[id];
        lengths.resize(points.size());
        for(std::size_t k=1;k<points.size();++k)
            lengths[k]=lengths[k-1]+horizontal(points[k]-points[k-1]);
    }
    // Keep stable gameplay identities while taking every anchor from this range.
    constexpr int routes[]{1,6,0,4,3,9,2,8,7,0,11,12,-1,-1,-1,-1,-1,-1,-1,-1,5,1,10};
    constexpr Unit kinds[]{Unit::Light,Unit::Runner,Unit::Hauler,Unit::Light,Unit::Runner,Unit::Hauler,
        Unit::Light,Unit::Runner,Unit::Hauler,Unit::Light,Unit::Runner,Unit::Hauler,
        Unit::Scout,Unit::Heavy,Unit::Dummy,Unit::Dummy,Unit::Dummy,
        Unit::Jet,Unit::Transport,Unit::Scout,Unit::Runner,Unit::Tank,Unit::LightTank};
    for(int i=0;i<23;++i) {
        const auto kind=kinds[i];
        if(routes[i]>=0) {
            const auto road=static_cast<std::size_t>(routes[i]);
            if(road>=distances.size()||distances[road].size()<2||distances[road].back()<32) continue;
            auto& t=add(kind,Job::Road,{},i);
            auto& a=actors.back();
            auto& leg=a.leg;leg.road=road;
            const auto& points=terrain.roads[road];
            const auto& lengths=distances[road];
            const double last=lengths.back();
            leg.at=i?mix(14.,last-14.,.08+.84*random()):closest(points,lengths,terrain.calibration);
            roadPose(terrain,a,t);
            if(i==0) t.pos=terrain.calibration;
            continue;
        }
        const bool flying=isAirUnit(kind);
        const std::size_t slot=static_cast<std::size_t>(i<14?i-12:i<=16?i-14:i-15);
        if(flying?slot>=terrain.flybys.size():slot>=terrain.boards.size()) continue;
        const auto centre=flying?terrain.flybys[slot]:terrain.boards[slot];
        const auto swing=flying?terrain.swings[slot]:Vec3{};
        const double phase=flying?2*pi*random():0;
        const auto p=centre+swing*std::sin(phase);
        auto& t=add(kind,flying?Job::Flyby:Job::Board,onGround(terrain,p.x,p.y,flying?band(kind):2.45),i);
        auto& a=actors.back();
        a.phase=phase;a.origin=centre;a.swing=swing;
        a.yaw=pi;
        if(flying)flyRoute(terrain,a,t,true);
        else t.rot=Quat::euler(a.yaw,0,0);
    }
}

void Traffic::setupAA(const Terrain& terrain,Vec3 player,bool fixedWing) {
    using namespace traffic;
    if(terrain.aa.size()<2) return;
    const int loadouts[]{random()<.75?3:5,random()<.75?3:5};
    std::vector<Vec3> eligible,nearby;
    for(const auto p:terrain.aa) {
        if(terrain.insideBuilding(p,1.65)) continue;
        eligible.push_back(p);
        if(horizontal(p-player)<(fixedWing?395.:360.)) nearby.push_back(p);
    }
    if(eligible.empty()) return;
    const auto choose=[&](const std::vector<Vec3>& pool) {
        return pool[static_cast<std::size_t>(pool.size()*random())];
    };
    const auto first=choose(nearby.empty()?eligible:nearby);
    nearby.clear();
    std::erase_if(eligible,[&](Vec3 p){return horizontal(p-first)<=500;});
    if(eligible.empty()) return;
    for(const auto p:eligible) {
        const double d=horizontal(p-player);
        if(d<870&&d>horizontal(first-player)) nearby.push_back(p);
    }
    const auto second=choose(nearby.empty()?eligible:nearby);
    for(int i=0;i<2;++i) {
        auto& t=add(Unit::AA,Job::AA,i?second:first,i);
        actors.back().card=loadouts[i];
        t.rot=Quat::euler(yaw(player-t.pos),0,0);
    }
}

void Traffic::enterRival(const Terrain& terrain,const Options& opt,Vec3 player,const Jet* pilot) {
    using namespace traffic;
    // exercise.js "cycle" is a truthy opponent. The no-option Flight path
    // uses the same fleet but follows anchor()/place() instead of edgeEntry().
    constexpr Unit fleet[]{Unit::Jet,Unit::Heavy,Unit::Scout};
    const auto frame=session==4&&lesson>=9?Unit::Jet:opt.opponent>=0&&opt.opponent<3 ? static_cast<Unit>(opt.opponent) : fleet[cycle%3];
    if(!targets.empty()) {
        pilots.clear();
        actors.clear();
        targets.clear();
    }
    auto& t=add(frame,Job::Rival,{});
    auto& a=actors.front();
    a.rate=2*pi/((level==0?32:level==1?26:21)+(cycle%3==1?4:cycle%3==2?2:0));
    a.swing.x=290+20*random();
    a.swing.y=(random()<.5?-1:1)*(188+12*level+8*random());
    if(session==4&&lesson>=9){
        const auto offset=lesson==13?Vec3{-205.,-13.,18.}:lesson==14?Vec3{1500.,30.,0.}:Vec3{770.,265.,12.};
        t.pos=player+offset;
        a.yaw=lesson==14?pi:lesson==13?0.:.28;
        a.speed=lesson==13?96.:lesson==14?84.:76.;
        t.rot=Quat::euler(a.yaw,0.,0.);t.vel=t.rot.forward()*a.speed;
        t.unlimited=true;companion.reset();rivalPilot={};return;
    }
    const bool lateral=session==3&&!opt.legacyFlight&&!opt.legacy211;
    const unsigned pattern=(unsigned(opt.seed)*103u+unsigned(opt.encounter)*41u+unsigned(cycle)*17u+
                            unsigned(frame)*11u+unsigned(opt.rivalStyle)*19u);
    const double hand=pattern%2?1.:-1.;
    if(opt.opponent<0) {
        const auto path=pilot?pilot->rot.forward():Vec3{1.,0.,0.};
        const double main=yaw(path);
        t.pos=player+Vec3{std::cos(main),std::sin(main),0}*a.swing.x;
        t.pos.x=clamp(t.pos.x,-terrain.extentX+110.,terrain.extentX-110.);
        t.pos.y=clamp(t.pos.y,-terrain.extentY+110.,terrain.extentY-110.);
    }else if(session==3&&!opt.legacyFlight){
        // Preserve distinct altitude bands. Solve the slant range after
        // sampling the terrain, including on a replacement pass at an edge.
        const double front=(cycle&&pilot?pilot->viewHeading():terrain.duelYaw)+
            (lateral?hand*(18.+(pattern%29u))*rad:0.);
        const double target=Terrain::mergeDistance;
        for(int n=0;n<=24;++n){
            const double theta=front+(n&1?1.:-1.)*((n+1)/2)*pi/12.;
            const auto ray=Vec3{std::cos(theta),std::sin(theta),0};
            auto at=[&](double d){
                auto p=player+ray*d;
                p.z=std::max(band(frame)+terrain.floor(p.x,p.y),terrain.approachHeight(p.x,p.y)+158.);
                return p;
            };
            if(terrain.room(player+ray*target)<150.)continue;
            double lo=0.,hi=target;
            for(int k=0;k<40;++k){
                const double mid=(lo+hi)*.5;
                if((at(mid)-player).length2()<target*target)lo=mid;else hi=mid;
            }
            t.pos=at(hi);break;
        }
    }else t.pos=terrain.entry(player.x<=0,session==4);
    a.height=band(frame)+terrain.floor(t.pos.x,t.pos.y);
    t.pos.z=std::max(a.height,terrain.approachHeight(t.pos.x,t.pos.y)+158.);
    a.yaw=yaw(player-t.pos);
    if(lateral)a.yaw=wrap(a.yaw+hand*(24.+pattern%34u)*rad);
    a.speed=lateral&&frame==Unit::Jet?350./3.6:rivalPace(frame,level);
    t.rot=Quat::euler(a.yaw,0,0);
    t.vel=t.rot.forward()*a.speed;
    companion.reset();loopAfter=13;
    rivalPilot={};
}

void Traffic::selectCards(const Terrain& terrain,const Options& opt,Vec3 player,int bits) {
    using namespace traffic;
    // Preserve all unaffected actors and their damage on live menu changes.
    const bool entry=duel(opt);
    // In mode 1 the old variant picker had mixed/all, single 8 and single 9.
    // Variant 8 also showed the helicopter, at its full band. Mode 2 uses
    // the explicit types array and can select only the wide jet.
    const bool originalWide=opt.course==1&&((bits&511)==bit(8)||(bits&511)==511);
    const auto wanted=[&](Job job,Unit kind) {
        if(job==Job::Designator) return !entry&&(bits&designations)!=0;
        if(job==Job::AirPatrol)
            return !entry&&(kind==Unit::Jet?(bits&aircraft)!=0:originalWide||(bits&bit(9))!=0);
        return true;
    };
    for(std::size_t i=actors.size();i-->0;) {
        auto& a=actors[i];
        auto& t=targets[i];
        if(a.job==Job::Crew&&!(bits&bit(a.index))) {
            actors.erase(actors.begin()+i);
            targets.erase(targets.begin()+i);
            continue;
        }
        if(!wanted(a.job,t.kind)) {
            if(a.hiddenHP<0) a.hiddenHP=t.hp;
            t.hp=0;
        } else if(a.hiddenHP>=0) {
            t.hp=a.hiddenHP;
            a.hiddenHP=-1;
        }
    }
    const auto contains=[&](Job job,Unit kind) {
        for(std::size_t i=0;i<actors.size();++i)
            if(actors[i].job==job&&targets[i].kind==kind) return true;
        return false;
    };
    if(wanted(Job::Designator,Unit::Laser)&&!contains(Job::Designator,Unit::Laser)) {
        for(std::size_t i=0;i+2<terrain.lasers.size();i+=3) {
            const auto offset=static_cast<std::size_t>(3*random());
            const std::size_t at=i+offset;
            auto& t=add(Unit::Laser,Job::Designator,terrain.lasers[at],static_cast<int>(i/3));
            t.rot=Quat::euler(yaw(player-t.pos),0,0);
        }
    }
    for(const auto kind:{Unit::Heavy,Unit::Jet}) {
        if(!wanted(Job::AirPatrol,kind)||contains(Job::AirPatrol,kind)) continue;
        auto& t=add(kind,Job::AirPatrol,{},(bits&bit(8))?1:0);
        auto& a=actors.back();
        a.phase=.24+.16*random();a.origin=player;
        a.height=kind==Unit::Heavy&&!originalWide?std::min(band(kind),height(terrain,player)+220):band(kind);
        movePatrol(terrain,player,a,t,true);
    }
    for(std::size_t i=0;i<actors.size();++i)
        if(actors[i].job==Job::AA) targets[i].secondary=chooseCard(bits,actors[i].card);
    mask=bits;
    next=entry?5.:bits&511?3.2:0.;
    activeType=0;
}

void Traffic::roadPose(const Terrain& terrain,Actor& a,Target& t) {
    using namespace traffic;
    const auto& leg=a.leg;
    const auto at=[&](double s){return roadAt(terrain,leg.road,distances[leg.road],s);};
    t.pos=at(leg.at);
    const auto heading=(at(leg.at+5)-at(leg.at-5))*leg.sign;
    a.yaw=yaw(heading);a.pitch=pitch(heading);
    t.rot=Quat::euler(a.yaw,a.pitch,0);
}

void Traffic::plan(const Terrain& terrain,Actor& a,const Target& t,bool first) {
    using namespace traffic;
    auto& p=a.leg;
    const auto& ranges=distances[p.road];
    const double end=ranges.back()-14;
    p.from=p.at;
    if(p.sign>0?p.from>=end:p.from<=14) p.sign=-p.sign;
    else if(!first&&std::min(p.from-14,end-p.from)>20&&random()<.2) p.sign=-p.sign;
    const double speed=pace(t.kind)*(.8+.2*level)*(.82+.36*random());
    p.to=clamp(p.from+p.sign*speed*(2+3*random()),14,end);
    p.travel=1.5*std::abs(p.to-p.from)/speed;
    const auto forward=roadAt(terrain,p.road,ranges,p.at+5)-roadAt(terrain,p.road,ranges,p.at-5);
    p.yaw=a.yaw;p.delta=wrap(yaw(forward*p.sign)-p.yaw);
    const double wait=first?(a.index>1?std::max(0.,4*random()-2):0):.85+2.6*random();
    p.pause=std::max(wait,std::abs(p.delta)/2.4);
    p.elapsed=0;p.planned=true;
}

void Traffic::moveRoad(const Terrain& terrain,Actor& a,Target& t) {
    using namespace traffic;
    auto& p=a.leg;
    if(a.index==0&&(fixedStart||(session==0&&a.card==0)||(session==2&&ticks<=600))) return;
    if(!paceScale) return;
    if(!p.planned) plan(terrain,a,t,true);
    double remaining=dt*paceScale;
    while(remaining>0) {
        const double total=p.pause+p.travel;
        const double step=std::min(remaining,total-p.elapsed);
        remaining-=step;p.elapsed+=step;
        if(p.elapsed<p.pause) {
            a.yaw=p.yaw+p.delta*smooth(0,p.pause,p.elapsed);
            t.rot=Quat::euler(a.yaw,a.pitch,0);
        } else {
            p.at=mix(p.from,p.to,smooth(0,std::max(eps,p.travel),p.elapsed-p.pause));
            roadPose(terrain,a,t);
        }
        if(p.elapsed<total) break;
        p.at=p.to;
        plan(terrain,a,t,false);
    }
}

// Closed traffic patterns retain the authored long axis and each seeded
// spawn. A tangent replaces the old cos(phase) sign flip at both endpoints.
void Traffic::flyRoute(const Terrain& terrain,Actor& a,Target& t,bool start) {
    using namespace traffic;
    const double major=horizontal(a.swing);
    if(major<1.e-6||(!start&&paceScale<=0.))return;
    const bool jet=t.kind==Unit::Jet,tilt=t.kind==Unit::Transport;
    const Vec3 along=a.swing/major;
    const Vec3 across=Vec3{-along.y,along.x,0}*(a.index%2?1.:-1.);
    const double minor=major*(jet?.78:tilt?.77:.81);
    auto point=[&](double p){return a.origin+a.swing*std::sin(p)+across*(minor*std::cos(p));};
    auto tangent=[&](double p){return a.swing*std::cos(p)-across*(minor*std::sin(p));};
    const double top=jet?103.:tilt?68.:t.kind==Unit::Scout?32.:49.;
    const double cruise=jet?86.:tilt?57.:t.kind==Unit::Scout?23.:36.;
    const double speed=std::min(top,cruise*(.77+.13*level)*paceScale);
    if(start) {
        a.origin-=across*(minor*std::cos(a.phase));
        a.height=t.pos.z;
        // A patrol circuit holds a pressure altitude, not a copy of the
        // ground mesh. Size the circuit once, including a ridge margin.
        for(int k=0;k<128;++k){
            const auto pos=point(2.*pi*k/128.);
            a.height=std::max(a.height,terrain.floor(pos.x,pos.y)+143.);
        }
        a.speed=speed;
    }else{
        a.speed=mix(a.speed,speed,ease(dt,1.6));
        const double half=a.phase+.5*dt*a.speed/tangent(a.phase).length();
        a.phase=wrap(a.phase+dt*a.speed/tangent(half).length());
    }
    t.pos=point(a.phase);t.pos.z=a.height;
    const double nextYaw=yaw(tangent(a.phase));
    const double turn=start?0.:wrap(nextYaw-a.yaw)/dt;
    a.yaw=nextYaw;
    const double bank=clamp(std::atan(turn*a.speed/(jet?14.:tilt?22.:34.)),-.88,.88);
    a.roll=mix(a.roll,bank,ease(dt,2.4));
    t.rot=Quat::euler(a.yaw,0.,a.roll);
    if(start)t.vel=t.rot.forward()*a.speed;
}

// Waypoint pilot for armed patrols and duels. Pursuit, extension and
// re-entry use one continuous position and attitude, even at the map edge.
void Traffic::steerAir(const Terrain& terrain,Actor& a,Target& t,Vec3 goal,
                       double topRate,double speed,double z,bool combat){
    using namespace traffic;
    const bool jet=t.kind==Unit::Jet;
    const Vec3 dir{std::cos(a.yaw),std::sin(a.yaw),0.};
    a.speed+=clamp((speed-a.speed)*1.25,-13.,13.)*dt;
    const double turnRadius=a.speed/topRate;
    const double margin=std::max(340.,2.*turnRadius+1.6*a.speed);
    const auto edge=[&](double p,double v,double extent){
        return std::abs(p)>extent-margin&&p*v>-.28*std::abs(p);
    };
    const bool border=edge(t.pos.x,dir.x,terrain.extentX)||edge(t.pos.y,dir.y,terrain.extentY);
    const auto d=goal-t.pos;
    if(border){
        goal.x=clamp(t.pos.x,-terrain.extentX+margin+390.,terrain.extentX-margin-390.);
        goal.y=clamp(t.pos.y,-terrain.extentY+margin+390.,terrain.extentY-margin-390.);
        a.extend=0.;
    }else if(a.extend<=0.&&horizontal(d)<(jet?125.:76.)&&dot(d,dir)>0.){
        // Carry the pass through the merge. A moving target behind the
        // nose is not a reason to flip the yaw controller every tick.
        a.extend=(jet?2.9:2.3)+(combat?.35:.76);
    }
    const bool extending=a.extend>0.;
    a.extend=std::max(0.,a.extend-dt);
    double error=wrap(yaw(goal-t.pos)-a.yaw);
    if(std::abs(error)>2.62&&std::abs(a.bankRate)>.07)
        error=std::copysign(std::abs(error),a.bankRate);
    const double demand=extending?0.:clamp(1.68*error,-topRate,topRate);
    const double accel=jet?1.32:1.13;
    a.bankRate+=clamp((demand-a.bankRate)*4.,-accel,accel)*dt;
    a.yaw=wrap(a.yaw+a.bankRate*dt);
    const Vec3 v=Vec3{std::cos(a.yaw),std::sin(a.yaw),0.}*a.speed;
    t.pos+=v*dt;
    // Ridge anticipation is a continuous envelope, not an emergency
    // position correction. Limit climb, sink and their acceleration.
    const Vec3 lead=t.pos+v*1.7;
    const double safe=std::max(terrain.approachHeight(t.pos.x,t.pos.y),
                               terrain.approachHeight(lead.x,lead.y));
    const double target=std::max(z,safe+156.);
    const double rate=jet?26.:21.;
    const double wanted=clamp((target-t.pos.z)*.87,-rate,rate);
    a.climb+=clamp(2.35*(wanted-a.climb),-11.,13.5)*dt;
    t.pos.z+=a.climb*dt;
    const double pitchTarget=std::atan2(a.climb,std::max(21.,a.speed));
    a.pitch+=clamp((pitchTarget-a.pitch)*3.2,-.47,.47)*dt;
    const double bank=clamp(a.bankRate*(jet?1.21:.78),-1.04,1.04);
    a.roll=wrap(a.roll+clamp(3.65*wrap(bank-a.roll),-1.42,1.42)*dt);
    t.rot=Quat::euler(a.yaw,a.pitch,a.roll);
}

void Traffic::movePatrol(const Terrain& terrain,Vec3 player,Actor& a,Target& t,bool start) {
    using namespace traffic;
    const bool jet=t.kind==Unit::Jet,wide=jet&&a.index==1;
    const double radius=wide?708.:jet?272.:196.;
    const double speed=jet?87.:51.;
    if(start){
        const auto v=Vec3{std::cos(a.phase),jet?std::sin(a.phase):-std::sin(a.phase),0.};
        t.pos=player+v*radius;
        const auto fit=[&](double p,double r,double e){
            return std::abs(p+r)>e-345.?p-r:p+r;
        };
        t.pos.x=clamp(fit(player.x,v.x*radius,terrain.extentX),-terrain.extentX+90.,terrain.extentX-90.);
        t.pos.y=clamp(fit(player.y,v.y*radius,terrain.extentY),-terrain.extentY+90.,terrain.extentY-90.);
        t.pos.z=std::max(a.height+terrain.floor(t.pos.x,t.pos.y),terrain.approachHeight(t.pos.x,t.pos.y)+158.);
        a.speed=speed;a.yaw=yaw(player-t.pos);
        t.rot=Quat::euler(a.yaw,0.,0.);t.vel=t.rot.forward()*a.speed;
        return;
    }
    const double p=a.phase+a.age*(wide?.145:.206);
    const double gap=wide?134.:jet?78.:56.;
    const Vec3 goal=player+Vec3{std::cos(p),std::sin(p),0.}*gap;
    const double height=a.height+clamp((player.z-a.height)*.36,-76.,105.);
    steerAir(terrain,a,t,goal,jet?(wide?.53:.72):.64,speed,height,false);
}

void Traffic::moveRival(const Terrain& terrain,const Options& opt,const Jet& player,Actor& a,Target& t) {
    using namespace traffic;
    const bool jet=t.kind==Unit::Jet,cruise=opt.rivalStyle==0;
    const bool expert=opt.rivalStyle==2,active=opt.rivalStyle==1||expert;
    // A demonstration loop is flown with the same engine and angular rates
    // as the player's jet. Never run the manoeuvre next to a boundary.
    if(!companion&&jet&&expert&&player.loaded()&&a.age>=loopAfter&&
        std::abs(t.pos.x)<=terrain.extentX-370&&std::abs(t.pos.y)<=terrain.extentY-370&&
        t.pos.z>=500&&t.pos.z<=890&&std::abs(std::atan2(-t.rot.right().z,t.rot.up().z))<=1.4) {
        companion=player;
        // makeCompanion uses the old default pilot, independent of the
        // player's preset and shoulder camera.
        companion->cfg=JetConfig{};
        companion->cfg.legacyEnergy=opt.legacy214||opt.legacy213;
        companion->cfg.recorded=false;
        companion->cfg.data210=false;
        companion->cfg.keyMouse=false;
        companion->cfg.bodyAim=false;
        companion->cfg.zoomTap=false;
        companion->cfg.scoutKeyRoll=100;
        companion->cfg.aircraft=0;
        companion->reset(t.pos,t.rot,a.speed);
        companion->vel=t.vel;
        loopTime=0;loopAngle=0;settle=0;
    }
    if(companion) {
        JetInput input{};
        const bool done=loopAngle>=6.16;
        input.pitch=!done&&loopTime>.8?1.:0.;
        input.balance=input.pitch==0;
        companion->step(input,height(terrain,companion->pos),{terrain.extentX,terrain.extentY,
            [&terrain](double x,double y){return terrain.floor(x,y);},
            [&terrain](Vec3 p){return terrain.insideBuilding(p,1.65);}});
        loopTime+=dt;loopAngle+=companion->pitchRate*dt;
        if(done) settle+=dt;
        t.pos=companion->pos;t.rot=companion->rot;
        a.speed=companion->vel.length();
        a.pitch=pitch(t.rot.forward());a.yaw=yaw(t.rot.forward());
        a.roll=std::atan2(-t.rot.right().z,t.rot.up().z);
        if(settle>.8 || loopTime>9 || companion->crashed) {
            a.climb=companion->vel.z;
            a.speed=horizontal(companion->vel);
            a.bankRate=0.;a.extend=1.3;
            companion.reset();loopAfter=a.age+16;
        }
        return;
    }
    const double phase=a.age*a.rate*(expert?1.44:1.);
    const double beat=.5-.5*std::cos(a.age*.51);
    const double factor=cruise?.86:active?.85+beat*(expert&&jet?.38:.15):1.;
    const double rise=std::sin(pi*sat((std::fmod(a.age+2.,17.)-5.)/9.));
    const double climb=active&&jet?rise*rise:0.;
    const double goalSpeed=rivalPace(t.kind,level)*factor-(jet?std::abs(a.roll)*8.:0.)-14*climb;
    const double maxTurn=cruise?.39:expert?.87:active?.69:.59;
    const double gap=cruise?141.:expert?57.:92.;
    const Vec3 goal=player.pos+Vec3{-gap*std::cos(phase),gap*std::sin(phase),0.};
    const double offset=active?(expert?39.:22.)*std::sin(phase*1.12):0.;
    const double base=band(t.kind);
    const double intercept=clamp((player.pos.z-base)*.55,-136.,180.);
    const double target=base+intercept+offset+climb*(expert?78.:42.);
    steerAir(terrain,a,t,goal,maxTurn,goalSpeed,target,true);
}

// Use simulation ticks throughout. Negative/disabled is distinct from
// instant (the tick immediately after a kill). Never reassign a live ID.
int Traffic::delayFor(const Actor& a)const{
    if(a.job==Job::Rival)return 360;
    if(a.job==Job::Crew)return 0; // Visual trace of a completed Stinger shot.
    int normal=a.job==Job::AA?2400:a.job==Job::Designator?0:900;
    if(a.job==Job::Personal){
        const auto& route=personal->routes[size_t(a.index)];
        if(route.points.empty()||!MapLayout::allowed(route.kind))return 0;
        normal=int(std::lround(route.respawn/dt));
    }
    return rules.ticks(normal);
}
Traffic::NextLife Traffic::nextLife()const{
    NextLife out;
    if(!custom)return out;
    for(size_t i=0;i<actors.size();++i){
        const auto& a=actors[i];const auto& t=targets[i];
        if(t.hp>0.||a.hiddenHP>=0.)continue;
        const int time=a.respawn>0?a.respawn:delayFor(a);
        if(time<=0||(!a.respawn&&time==1))continue;
        if(!out.waiting)out.kind=t.kind;
        if(!a.blocked&&(out.remaining==0.||time*dt<out.remaining)){
            out.remaining=time*dt;out.kind=t.kind;
        }
        ++out.waiting;
    }
    return out;
}
bool Traffic::replaceRoad(const Terrain& land,Actor& a,Target& t,Vec3 pilot){
    using namespace traffic;
    // Pick from the existing road polyline, never across terrain. Check the
    // locations of the other vehicles, including replacements on this tick.
    const size_t road=a.leg.road;
    const auto& lengths=distances[road];
    const double total=lengths.back();
    double best=-1.,chosen=a.leg.at;
    for(int k=0;k<19;++k){
        const double along=14.+(total-28.)*k/18.;
        const auto p=roadAt(land,road,lengths,along);
        double room=90.;
        for(const auto& other:targets)
            if(other.id!=t.id&&other.hp>0.&&!isAirUnit(other.kind))room=std::min(room,horizontal(p-other.pos));
        if(room<15.||(p-pilot).length()<25.||land.insideBuilding(p,1.5))continue;
        const double score=std::min(horizontal(p-t.pos),345.)+room+
                           std::min(horizontal(p-pilot),225.)*.22+random()*40.;
        if(score>best){best=score;chosen=along;}
    }
    if(best<0.)return false;
    a.leg={};a.leg.road=road;a.leg.at=chosen;a.leg.sign=chosen>total*.5?-1:1;
    roadPose(land,a,t);
    return true;
}
bool Traffic::replacePost(const Terrain& land,const Actor& a,Target& t,Vec3 pilot)const{
    using namespace traffic;
    double best=-1.;Vec3 point{};
    const auto consider=[&](Vec3 p){
        const auto distance=horizontal(p-t.pos);
        if(distance<=best||(p-pilot).length()<18.||land.insideBuilding(p,1.))return;
        for(const auto& other:targets)if(other.hp>0.&&(p-other.pos).length()<12.)return;
        best=distance;point=p;
    };
    if(a.job==Job::Designator){
        const size_t base=size_t(a.index)*3;
        for(size_t k=base;k<base+3&&k<land.lasers.size();++k)consider(land.lasers[k]);
    }else{
        // Keep practice boards near their home field, leaving all three
        // authored stations in each laser group free for the laser team.
        for(int k=0;k<8;++k){
            const double angle=k*pi/4.;
            const auto p=onGround(land,a.origin.x+96.*std::cos(angle),a.origin.y+96.*std::sin(angle),2.45);
            if(land.room(p)<12.||land.ground(p.x,p.y)<.015)continue;
            if(std::any_of(land.lasers.begin(),land.lasers.end(),[&](Vec3 q){return horizontal(p-q)<12.;}))continue;
            consider(p);
        }
    }
    if(best<0.)return false;
    t.pos=point;t.rot=Quat::euler(yaw(pilot-point),0.,0.);
    return true;
}
void Traffic::moveActors(const Terrain& terrain,const Options& opt,const Jet& player) {
    using namespace traffic;
    const bool liveFlight=player.loaded()&&!opt.legacy211&&!opt.legacyFlight;
    for(std::size_t i=0;i<actors.size();++i) {
        auto& a=actors[i];
        auto& t=targets[i];
        if(a.hiddenHP>=0 || (a.job==Job::AirPatrol&&!liveFlight&&(!custom||t.hp>0.)) || a.job==Job::AA ||
           (a.job==Job::Designator&&(t.hp>0.||rules.delay<0)) ||
           a.job==Job::Crew) continue;
        t.hasPrior=t.useHull;
        t.priorPos=t.pos;
        t.priorRot=t.rot;
        a.age+=dt;
        bool replaced=false;
        if(t.hp<=0) {
            t.vel={};
            if(!a.respawn) {
                pilots.erase(t.id);
                a.respawn=delayFor(a);
                if(!a.respawn)continue;
                if(a.job==Job::Rival) {
                    companion.reset();
                    next=7.;activeType=0;
                }
            }
            if(--a.respawn>0) continue;
            if(a.job==Job::Rival) {
                ++cycle;
                enterRival(terrain,opt,player.pos,&player);
                continue;
            }
            if(a.job==Job::Road&&a.index==0&&session==0&&level>0) a.card=1;
            if(custom){
                const bool post=a.job==Job::Designator||a.job==Job::Board;
                if((a.job==Job::Road&&!replaceRoad(terrain,a,t,player.pos))||
                   (post&&!replacePost(terrain,a,t,player.pos))){a.retry();continue;}
                a.blocked=false;
                a.age=0.;t.hasPrior=false;t.travel=0.;
                if(a.job==Job::Flyby||a.job==Job::AirPatrol)a.phase=wrap(a.phase+pi);
            }
            t.id=freshID++;t.hp=durability(t.kind,classicScore);
            if((liveFlight||custom)&&a.job==Job::AirPatrol){
                t.hp=100.;a.age=0.;movePatrol(terrain,player.pos,a,t,true);t.hasPrior=false;continue;
            }
            if(liveFlight&&a.job==Job::Flyby){
                auto old=paceScale;paceScale=1.;
                flyRoute(terrain,a,t,false);
                paceScale=old;
                t.vel=t.rot.forward()*a.speed;t.hasPrior=false;continue;
            }
            replaced=true;
        }
        if(liveFlight&&(a.job==Job::Flyby||a.job==Job::AirPatrol||
                        (a.job==Job::Rival&&session==4&&lesson<9))){
            pilotRoute(terrain,player,a,t);continue;
        }
        const auto prior=t.pos;
        switch(a.job) {
            case Job::Road:moveRoad(terrain,a,t);break;
            case Job::Flyby:flyRoute(terrain,a,t,false);break;
            case Job::Rival:
                if((session==3&&!opt.legacyFlight||session==4&&lesson>=9)&&player.loaded()){
                    rivalPilot.fly(terrain,opt,player,t);
                    continue;
                }
                moveRival(terrain,opt,player,a,t);break;
            default:break;
        }
        t.vel=replaced?Vec3{}:(t.pos-prior)/dt;
    }
}

void Traffic::advanceAA(const Terrain& terrain,Vec3 player) {
    using namespace traffic;
    for(std::size_t i=0;i<actors.size();++i) {
        auto& a=actors[i];
        auto& t=targets[i];
        if(a.job!=Job::AA || t.hp>0) continue;
        if(!a.respawn)a.respawn=delayFor(a);
        if(!a.respawn)continue;
        if(--a.respawn>0) continue;
        std::vector<Vec3> choices;
        for(const auto p:terrain.aa) {
            if(horizontal(p-player)<600 || horizontal(p-t.pos)<=100 || terrain.insideBuilding(p,1.65)) continue;
            const bool occupied=std::any_of(targets.begin(),targets.end(),[&](const Target& other) {
                if(other.hp<=0.)return false;
                if(other.kind==Unit::AA)return horizontal(p-other.pos)<=500.;
                return custom&&!isAirUnit(other.kind)&&horizontal(p-other.pos)<15.;
            });
            if(!occupied) choices.push_back(p);
        }
        if(choices.empty()) {a.retry(120);continue;}
        a.blocked=false;
        t.pos=choices[static_cast<std::size_t>(choices.size()*random())];
        a.card=random()<.75?3:5;
        t.secondary=chooseCard(mask,a.card);
        t.rot=Quat::euler(yaw(player-t.pos),0,0);
        t.id=freshID++;
        t.hp=100;
    }
    for(std::size_t i=actors.size();i-->0;) {
        auto& a=actors[i];
        if(a.job==Job::Crew && (a.age+=dt)>=5.-eps) {
            actors.erase(actors.begin()+i);
            targets.erase(targets.begin()+i);
        }
    }
}

void Traffic::advancePatrol(const Terrain& terrain,Vec3 player) {
    // air-patrol.js advances even during the actor's respawn, and does so
    // after all of the player's pulses have been tested.
    for(std::size_t i=0;i<actors.size();++i) {
        auto& a=actors[i];
        auto& t=targets[i];
        if(a.job!=Job::AirPatrol || a.hiddenHP>=0) continue;
        if(t.hp<=0) {
            if(custom)continue; // Replacements run before the player's next shot.
            if(!a.respawn) a.respawn=900;
            if(--a.respawn==0) {
                t.hp=100;
                t.id=freshID++;
            }
        }
        const auto prior=t.pos;
        a.age+=dt;
        movePatrol(terrain,player,a,t,false);
        t.vel=(t.pos-prior)/dt;
    }
}

const Target* Traffic::activeAA(const Terrain& terrain,const Ordnance& ord,Vec3 player,int type) const {
    using namespace traffic;
    const Target* best=nullptr;
    double bestD=inf;
    for(const auto& t:targets) {
        if(t.kind!=Unit::AA || t.hp<=0 || t.transit || !t.secondary || (type && type!=t.secondary)) continue;
        const auto weapon=threatWeapon(t.secondary,t.kind);
        const auto& row=ord.waveSpec(weapon);
        const auto delta=player-t.pos;
        const double d=delta.length2(),limit=row.sourceReach();
        if(d>bestD || d>limit*limit+1.e-6 || pitch(delta)>80.*rad+eps || !visible(terrain,t.pos,player)) continue;
        const auto* rack=ord.enemyMag(t.id,weapon);
        if(rack && (rack->ready>eps || (rack->capacity && rack->rounds<(t.secondary==3 ? 2 : 1)))) continue;
        best=&t;bestD=d;
    }
    return best;
}

bool Traffic::request(const Terrain& terrain,const Ordnance& ord,CombatInput& in,
                      int type,int designator) {
    using namespace traffic;
    if((type==2||type==4)&&!designator) return false;
    const auto pos=in.pos;
    const auto& rules=ord.rules();
    ThreatRequest cue;
    cue.type=type;
    cue.wave=wave;
    cue.designator=type==2||type==4 ? designator : 0;
    cue.pace=(level==0?.85:level==1?1.:1.16)*(rules.waveScale/100.)*(rules.waveSpeeds[type]/100.);
    if(type==3 || type==5 || type==8 || type==9) {
        const Target* source=nullptr;
        if(type==3 || type==5) source=activeAA(terrain,ord,pos,type);
        else {
            // arcade.js:79-88 picks the first eligible live patrol, with
            // an alternating preference only for the shared air card.
            const auto eligible=[&](Unit kind)->const Target* {
                for(std::size_t i=0;i<actors.size();++i) {
                    const auto& t=targets[i];
                    if(t.hp<=0 || t.kind!=kind ||
                       (actors[i].job!=Job::Rival && actors[i].job!=Job::AirPatrol)) continue;
                    const auto weapon=threatWeapon(type,t.kind);
                    const auto& row=ord.waveSpec(weapon);
                    const auto delta=pos-t.pos;
                    const double limit=row.sourceReach();
                    if((limit && delta.length2()>limit*limit+1.e-6) || dot(delta,t.rot.forward())<=1.e-6 ||
                       !visible(terrain,t.pos,pos)) continue;
                    const auto* rack=ord.enemyMag(t.id,weapon);
                    if(rack && (rack->ready>eps || (rack->capacity && !rack->rounds))) continue;
                    return &t;
                }
                return nullptr;
            };
            if(type==8) source=eligible(Unit::Jet);
            else {
                source=eligible(wave%2 ? Unit::Jet : Unit::Heavy);
                if(!source) source=eligible(wave%2 ? Unit::Heavy : Unit::Jet);
            }
        }
        if(!source) return false;
        cue.source=source->id;
        cue.kind=source->kind;
        cue.pos=source->pos;
    } else if(personal) {
        const auto weapon=threatWeapon(type);
        const auto& row=ord.waveSpec(weapon);
        const double limit=row.sourceDistances?row.sourceReach(cue.designator>0):row.lock;
        if(targets.empty())return false;
        for(size_t n=0;n<targets.size();++n){
            const auto& t=targets[(n+wave)%targets.size()];
            if(t.hp<=0||t.kind!=Unit::Infantry)continue;
            if(limit>0&&(t.pos-pos).length2()>limit*limit+1.e-6)continue;
            const auto* m=ord.enemyMag(t.id,weapon);
            if(m&&(m->ready>eps||(m->capacity&&!m->rounds)))continue;
            if(!visible(terrain,t.pos,pos))continue;
            cue.source=t.id;cue.kind=t.kind;cue.pos=t.pos;break;
        }
        if(!cue.source)return false;
    } else {
        const auto& row=ord.waveSpec(threatWeapon(type));
        const double limit=row.sourceDistances?row.sourceReach(cue.designator>0):row.lock;
        constexpr double pattern[]{.49,.78,1.2,2.16,.23,2.66,.94};
        constexpr double shifts[]{0,-.08,.12,.22,.30,.4,.5,.6,-.3,-.6,.9,-.9,1.5,-1.5,2.25,-2.25,pi};
        const double side=wave%2?1.:-1.;
        const double base=yaw(in.rot.forward())+side*pattern[wave%std::size(pattern)]+angle*(wave||session==2?1.:.14);
        const auto clear=[&](Vec3 p) {
            if(!p.valid() || std::abs(p.x)+.65>terrain.extentX || std::abs(p.y)+.65>terrain.extentY ||
               terrain.insideBuilding(p,1.65)) return false;
            if(limit && (p-pos).length2()>limit*limit+1.e-6) return false;
            const double floor=p.z-4.;
            for(int k=-1;k<12;++k) {
                const double a=pi*k/6.,radius=k<0 ? 0. : .65;
                const double x=p.x-radius*std::cos(a),y=p.y+radius*std::sin(a);
                const double h=terrain.floor(x,y);
                if(!std::isfinite(h) || h<=0 || std::abs(h-floor)>.09 || terrain.ground(x,y)!=h ||
                   terrain.insideBuilding({x,y,floor+1.},1.65)) return false;
            }
            return visible(terrain,p,pos);
        };
        bool found=false;
        for(double scale:{1.,.76,.55}) {
            for(double shift:shifts) {
                const auto a=base+side*shift;
                const auto point=[&](double d){return onGround(terrain,pos.x+std::cos(a)*d,pos.y+std::sin(a)*d,4.);};
                auto p=point(rules.span[type]*scale);
                if(limit && (p-pos).length()>limit) {
                    const double dz=pos.z-p.z;
                    const double lateral=std::sqrt(std::max(0.,limit*limit-dz*dz));
                    if(lateral<25.) continue;
                    p=point(.93*lateral);
                }
                if(!clear(p)) continue;
                cue.pos=p;
                cue.kind=Unit::Infantry;
                found=true;
                break;
            }
            if(found) break;
        }
        if(!found) return false;
    }
    cue.delay=std::max(0.,next+dt);
    in.threats.push_back(cue);
    activeType=type;
    return true;
}

void Traffic::defer(const Ordnance& ord,int type,bool rival) {
    // Flight.deferWave: a rejected request consumes a mixed exercise row.
    // In a duel it does not rotate the rival's next weapon.
    if(!rival) ++wave;
    activeType=0;
    next=rival ? ord.waveSpec(threatWeapon(type)).wait+.24 : 2.65;
}

void Traffic::schedule(const Terrain& terrain,const Ordnance& ord,CombatInput& in,bool rival) {
    using namespace traffic;
    const bool protectedLock=in.protectedStart || ord.flareLeft>0;
    const bool low=in.craft!=Unit::Transport && height(terrain,in.pos)<=30.+eps;
    int marker=0;
    double closest=inf;
    if((mask&designations)&&!protectedLock) {
        for(const auto& t:targets) {
            if(t.kind!=Unit::Laser||t.hp<=0) continue;
            const double d=(t.pos-in.pos).length2();
            if(d>500.*500. || !visible(terrain,t.pos,in.pos)) continue;
            const bool linked=ord.laserLinked(t.id);
            if(low&&!linked) continue;
            if(!linked) in.threats.push_back({10,t.pos,t.id,Unit::Laser});
            if(d<closest) {marker=t.id;closest=d;}
        }
    }
    if(rival && (targets.empty() || targets.front().hp<=0)) {
        activeType=0;next=7.;return;
    }
    if(rival && targets.front().kind==Unit::Scout) {activeType=0;return;}
    if(activeType && guided(activeType) && ord.flareLeft>0) activeType=0;
    std::array<int,9> available{};
    int count=0;
    for(int type=1;type<=9;++type) if(mask&bit(type)) available[count++]=type;
    if(!count) {activeType=0;next=0;return;}
    int type=activeType;
    if(!type) {
        if(rival) type=targets.front().kind==Unit::Jet && duelShot%2 ? 8 : 9;
        else {
            type=available[wave%count];
            if(type==3||type==5)
                if(const auto* aa=activeAA(terrain,ord,in.pos,0)) type=aa->secondary;
        }
    }
    const double wait=ord.waveSpec(threatWeapon(type)).wait;
    if(!activeType && guided(type) && protectedLock) {
        next=std::max(wait+dt,next-dt);
        return;
    }
    if(marked && !activeType && next>wait+dt)
        next=std::max(wait+dt,next-dt*1.6);
    next-=dt;
    if(!activeType && next<=wait+1.e-9) {
        if((low&&guided(type)&&!ord.waveSpec(threatWeapon(type)).ignoreLow) || !request(terrain,ord,in,type,marker)) defer(ord,type,rival);
    }
}

void Traffic::resolve(const Ordnance& ord,bool rival) {
    // Source validity is checked on the final countdown frame in Ordnance.
    // Count exactly the leader of this scheduled wave, even for an AA pair.
    if(!activeType || next>1.e-9) return;
    const auto release=std::find_if(ord.events.begin(),ord.events.end(),[&](const CombatEvent& e) {
        return e.kind==EventKind::Launch && e.enemy && !e.member && e.wave==wave;
    });
    if(release==ord.events.end()) {defer(ord,activeType,rival);return;}
    if(activeType==1&&!personal) {
        auto& footman=add(Unit::Infantry,Job::Crew,release->pos,activeType);
        footman.rot=Quat::euler(traffic::yaw(release->dir),0.,0.);
    }
    ++wave;
    if(rival) ++duelShot;
    const double interval=rival?(level==0?12.:level==1?9.:7.):(level==0?8.:level==1?6.1:4.7);
    next=interval*100./ord.rules().wavePace;
    activeType=0;
}

void Traffic::step(const Terrain& terrain,const Options& opt,const Jet& player,
                   const Ordnance& ord,CombatInput& in) {
    using namespace traffic;
    if(session!=opt.course || (session==4 && lesson!=opt.lesson) || classicScore!=ord.classicScore())
        reset(terrain,opt,ord.classicScore(),player.pos,&player);
    ++ticks;
    level=std::clamp(opt.difficulty,0,2);
    paceScale=ord.rules().groundPace*.01;
    const int bits=cards(opt);
    // For current custom sessions the first timer tick always follows
    // the killing shot, including the map's default 20-second AA delay.
    const bool earlyAA=custom&&!personal;
    if(personal)stepRoutes(terrain,opt,player);
    else {
        if(earlyAA)advanceAA(terrain,player.pos);
        if(bits!=mask) selectCards(terrain,opt,player.pos,bits);
        if(((session==3&&!opt.legacyFlight)||(session==4&&lesson>=9&&lesson<=14))&&!targets.empty())rivalPilot.arm(opt,ord,targets.front());
        moveActors(terrain,opt,player);
    }
    const bool live=ord.loaded()&&ord.hp>0&&opt.enemyFire&&!in.crash;
    const bool groundFire=live&&session==2;
    in.threats.clear();
    in.aaFire=groundFire&&opt.gunsAA&&(aaTime-=dt)<=0;
    in.roadFire=groundFire&&opt.gunsRoad&&(roadTime-=dt)<=0;
    in.aaAccuracy=clamp(opt.accuracy,0,100);
    in.speedFactor=player.cfg.flightSpeed*.01;

    const bool physical=session==3&&!opt.legacyFlight;
    in.duelFire=live&&session==3&&!physical;
    in.duelTarget=in.duelFire&&!targets.empty()?targets.front().id:0;
    in.duelInterval=level==0?4.8:level==1?3.8:3.;
    in.allowedTypes=live?(mask|((mask&designations)?bit(10):0)):0;
    const bool rival=duel(opt);
    if(session==4&&lesson>=9){in.allowedTypes=0;next=0.;activeType=0;return;}
    if(physical){
        next=0.;activeType=0;
        in.rivalTrigger=[this,frame=in,live](Ordnance& host,const TerrainQuery& scene){
            if(!targets.empty())rivalPilot.fire(host,scene,targets.front(),frame,live);
        };
        return;
    }
    if(!personal&&!earlyAA)in.beforeGround=[this,&terrain,pos=in.pos]{advanceAA(terrain,pos);};
    const bool oldPatrol=!player.loaded()||opt.legacy211||opt.legacyFlight;
    in.beforeWaves=[this,&terrain,rival,live,oldPatrol](CombatInput& frame,const Ordnance& sim) {
        if(!personal&&oldPatrol)advancePatrol(terrain,frame.pos);
        if(live&&(mask||rival)) schedule(terrain,sim,frame,rival);
        else {if(!rival) next=0;activeType=0;}
    };
    in.afterWaves=[this,rival](const Ordnance& sim){resolve(sim,rival);};
}
} // namespace air
