#include "Arcade.h"
#include "Courses.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace air {
// Surface survey on the baked SpaceCenter geometry. Each six-point layer
// covers all headings. The first two give Easy a complete inner/outer ring.
// Every station has a 3.8 m footing and at least six open sky sectors.
std::array<Vec3,66> Arcade::spaceFormation(){
    return {{
{142,28,0},{50,134,0},{-95,109,0},{-139,-28,0},{-50,-137,0},{101,-109,0},
{284,230,0},{-57,361,0},{-341,131,0},{-281,-233,0},{51,-352,0},{341,-131,0},
{98,232,0},{-158,204,0},{-250,-31,0},{-98,-235,0},{149,-201,0},{250,28,0},
{-41,473,0},{-430,201,0},{-389,-272,0},{41,-476,0},{430,-201,0},{389,272,0},
{-46,68,0},{-82,5,0},{-45,-76,0},{46,-74,0},{85,1,0},{39,76,0},
{-264,146,0},{-250,-153,0},{5,-302,0},{276,-149,0},{259,156,0},{-5,302,0},
{-405,7,0},{-209,-350,0},{196,-360,0},{405,-7,0},{209,347,0},{-196,354,0},
{-192,-98,0},{-26,-215,0},{180,-117,0},{195,95,0},{5,209,0},{-180,117,0},
{-281,-401,0},{207,-444,0},{488,-37,0},{281,401,0},{-207,444,0},{-482,43,0},
{-37,-324,0},{263,-198,0},{303,129,0},{40,327,0},{-263,198,0},{-303,-120,0},
{54,-140,0},{164,-37,0},{95,124,0},{-63,146,0},{-158,22,0},{-116,-124,0},
    }};
}
const char* Arcade::routeName(int mode,int tier,bool space){
    if(space&&mode==swarm)return "航天基地";
    return mode==swarm?"霜湾阵地":mode==coast||mode==blockade?courses::get(mode,tier).title:"";
}

double Arcade::gunAccuracy(int craft,int tier,int accuracy){
    const double cap=craft<2?(tier==0?14.:tier==1?32.:85.):(tier==0?3.:tier==1?7.:16.);
    return clamp(accuracy*(tier==2?1.18:1.),0.,cap);
}
Arcade::Rules Arcade::rulesFor(int mode,int tier,int aircraft,int pace) {
    const int k=std::clamp(tier,0,2);
    Rules r;
    if(mode==swarm) {
        r.seconds=75;r.quota=k==0?3:k==1?6:10;
        r.personnel=12+12*k;
        r.starStep=2+2*k;
        r.spacing=k==0?.84:k==1?.42:.24;
        // At the shortest beat allow a full acquisition (1.30 s), the 5 s
        // stay, and up to 1.46 s before replenishment. Increase real crews
        // in rows of six, never synthesize a shot from an occupied launcher.
        const double minimum=.9*r.spacing*100./std::clamp(pace,50,180);
        const int reserve=6*int(std::ceil(7.76/(minimum*6.)));
        r.personnel=std::clamp(reserve,r.personnel,maxPosts);
    }else if(mode==coast||mode==blockade){
        const auto& plan=courses::get(mode,k);
        r.rings=int(plan.path.size());r.quota=plan.quota;r.radius=plan.radius;
        r.seconds=plan.seconds[std::clamp(aircraft,0,3)];
    }
    return r;
}

// Isolate race rules from tapes recorded before the six new routes.
static Arcade::Rules archivedRules(int mode,int k,int aircraft){
    Arcade::Rules r;
    if(mode==Arcade::swarm)return r;
    if(mode==Arcade::coast) {
        r.rings=10;r.quota=6+k;r.radius=48.-8.*k;
        r.seconds=aircraft==0?58-7*k:aircraft==1?117-14*k:224-24*k;
    } else if(mode==Arcade::blockade) {
        r.rings=6;r.quota=4+k;r.radius=67.-7.*k;
        r.seconds=aircraft==0?42-5*k:aircraft==1?82-8*k:150-15*k;
        // Slower rotorcraft spend several times longer in the firing sector.
        // Change only the drill schedule, never missile guidance or vehicle damage.
        r.spacing=aircraft==0?9.-2.*k:aircraft==1?21.-4.5*k:39.-5.5*k;
    }
    return r;
}

std::array<Vec3,66> Arcade::formation(int count,std::uint32_t seed,bool legacy){
    std::array<Vec3,66> offsets{};
    count=std::clamp(count,12,int(offsets.size()));
    const double pitch=legacy?std::min(25.,125./(count/6-1)):std::min(13.,66./(count/6-1));
    std::uint32_t state=seed^0x5357524du;
    auto jitter=[&](){state=1664525U*state+1013904223U;return state/4294967296.-.5;};
    for(int i=0;i<count;++i){
        const int row=i/6,col=(i%6+row*3)%6;
        const double x=(legacy?42.:21.)*(col-2.5)+(legacy?9.:4.)*jitter();
        const double y=pitch*(row-(count/6-1)*.5)+(legacy?7.:3.)*jitter();
        offsets[i]={x,y,0.};
    }
    return offsets;
}

void Arcade::deploy(std::vector<Target>& team,int slot){
    auto& p=posts[slot];
    p.depart=p.wake=-1.;p.sees=false;p.scanAfter=0.;
    p.ready=0.;
    Target& t=team[slot];
    t=Target{};
    t.id=++serial;
    t.kind=Unit::Infantry;
    t.pos=p.at;
    t.rot=Quat::euler(pi,0,0);
    t.radius=.98;
    t.hp=30.;
}

void Arcade::reset(const Options& opt,const Terrain& terrain,std::vector<Target>& team) {
    *this=Arcade{};
    if(!supported(opt.course))return;
    mode=opt.course;tier=std::clamp(opt.challengeTier,0,2);craft=opt.aircraft;
    legacy=opt.legacyScenario||opt.legacyDistances;
    rules=legacy&&race()?archivedRules(mode,tier,craft):rulesFor(mode,tier,craft,opt.wavePace);
    unlimited=mode==swarm&&opt.stingerFree;
    team.clear();
    const bool jet=craft==0;
    auto pad=[&](double x,double y,double up) {
        return Vec3{x,y,std::max(terrain.wheelSurface(x,y),terrain.floor(x,y)+terrain.overlay(x,y))+up};
    };
    if(mode==swarm) {
        // Six files across the clear centre of the airfield. Keep a persistent
        // ground position for each soldier, including the five seconds after
        // a release. A replacement gets a new id, never an old lock or rack.
        focus=pad(143.,222.,1.49);
        start=focus-Vec3{jet?848.:387.,0.,0.};
        if(legacy)start.z=focus.z+(jet?99.:171.);
        else{
            start.x=focus.x-(jet?760.:302.);
            start.z=terrain.floor(start.x,start.y)+300.;
        }
        scattered=opt.mappedSwarm()&&terrain.imported()&&detailSet(*terrain.personal())=="SpaceCenter";
        if(scattered){
            focus=pad(0.,0.,1.49);
            start=jet?Vec3{-565.,156.,0.}:Vec3{-125.,74.,0.};
            start.z=terrain.floor(start.x,start.y)+300.;
            heading=std::atan2(-start.y,-start.x);
        }
        team.resize(rules.personnel);
        // 5 or 7 is always coprime with the permitted row counts, including
        // 30 and 60. A single circuit should visit every active soldier.
        stride=rules.personnel%5?5:7;
        const auto offsets=scattered?spaceFormation():formation(rules.personnel,opt.seed,legacy);
        for(int i=0;i<rules.personnel;++i){
            const double x=focus.x+offsets[i].x,y=focus.y+offsets[i].y;
            posts[i].at=scattered?Vec3{x,y,terrain.floor(x,y)+1.49}:pad(x,y,1.49);
            deploy(team,i);
        }
        live=rules.personnel;
        rotation=int(opt.seed%std::uint32_t(rules.personnel));
        cameraPost=rotation;
        retry=5.;
    }else if(!legacy){
        const auto path=courses::get(mode,tier).path;
        const auto forward=(path[1]-path[0]).unit();
        heading=std::atan2(forward.y,forward.x);
        const auto approach=Vec3{std::cos(heading),std::sin(heading),0};
        start=path[0]-approach*(jet?(mode==coast?305.:465.):185.);
        if(!jet)speed=21.;
        for(int i=0;i<rules.rings;++i){
            auto& g=gates[i];g.centre=path[i];g.radius=rules.radius;
            const Vec3 before=(path[i]-(i?path[i-1]:start)).unit();
            const Vec3 after=i+1<rules.rings?(path[i+1]-path[i]).unit():before;
            g.normal=(before+after).unit();
            g.side=cross({0.,0.,1.},g.normal).unit();
            g.up=cross(g.normal,g.side).unit();
        }
        focus=path.front();
    }else if(mode==coast){
        // All checkpoints lie over the eastern channel, with both shores
        // providing peripheral motion and clear space for the largest rotor.
        constexpr double line[][2]={{1300,83},{1336,68},{1275,56},{1235,70},{1298,95},
                                    {1364,62},{1326,51},{1243,67},{1266,58},{1325,53}};
        for(int i=0;i<rules.rings;++i)
            gates[i]={{-1520.+i*334.,line[i][0],line[i][1]},rules.radius};
        start=gates[0].centre-Vec3{jet?305.:175.,0,jet?0.:-25.};
        if(!jet)speed=21.;
        focus=gates[0].centre;
    }else{
        // Older recorded courses still need the old six checkpoints.
        constexpr double layout[][3]={{-410,206,92},{-122,185,78},{145,221,73},
                                      {433,252,76},{781,261,94},{1235,280,176}};
        for(int i=0;i<rules.rings;++i)
            gates[i]={{layout[i][0],layout[i][1],layout[i][2]},rules.radius};
        start={jet?-1130.:-672.,206.,jet?105.:125.};
        if(!jet)speed=23.;
        focus=gates[0].centre;
    }
    if(mode==blockade){
        for(int i=0;i<2;i++){
            Target t;
            t.id=++serial;t.kind=Unit::AA;t.secondary=legacy?(i?5:3):0;
            t.pos=pad(courses::guns[i].x,courses::guns[i].y,2.45);
            t.radius=5.25;t.hp=100;
            t.rot=Quat::euler(pi,0.,0.);
            team.push_back(t);
            posts[i].at=t.pos;
            posts[i].ready=i?6.75:5.;
        }
        live=2;
    }
}

void Arcade::arm(const Terrain& terrain,const Options& opt,const Ordnance& ord,
                 std::vector<Target>& targets,CombatInput& in) {
    in.threats.clear();in.duelFire=in.roadFire=false;
    in.allowedTypes=mode==swarm?1:mode==blockade&&legacy?4|16:0;
    in.airfieldTier=mode==blockade&&!legacy?tier:-1;
    in.aaFire=mode==blockade&&!in.protectedStart;
    const double cap=craft<2?(tier==0?14.:tier==1?32.:65.):(tier==0?3.:tier==1?7.:15.);
    in.aaAccuracy=legacy?std::min(double(opt.accuracy),cap):gunAccuracy(craft,tier,opt.accuracy);
    const double t=ord.time+dt;
    const auto& seeker=ord.waveSpec(Weapon::Stinger);
    observing=inLockBand=0;
    for(size_t n=0;n<targets.size();++n){
        Target& actor=targets[n];
        auto& post=posts[n];
        if(mode==swarm){
            if(post.wake>=0.&&t+1.e-8>=post.wake)deploy(targets,int(n));
            else if(post.depart>=0.&&t+1.e-8>=post.depart)actor.hp=0;
        }
        if(actor.hp<=0.)continue;
        const Vec3 off=in.pos-actor.pos;
        const double yaw=std::atan2(off.y,off.x);
        // Base yaw only. The infantry shoulder tube elevates separately.
        if(mode!=swarm)continue;
        if(!seeker.sourceDistances)post.sees=true;
        else if(!seeker.withinDetection(off.length2())){
            post.sees=false;post.scanAfter=0.;
        }else if(t>=post.scanAfter){
            // Stagger visual scans. Every actual lock and launch re-traces LOS.
            post.sees=terrain.trace(actor.pos,in.pos)>=off.length()-.01;
            post.scanAfter=t+dt*(8.+double(n%5));
        }
        if(post.sees){
            actor.rot=Quat::euler(yaw,0.,0.);
            if(post.depart<0.){
                ++observing;
                if(off.length2()<=seeker.lock*seeker.lock+1.e-6)++inLockBand;
            }
        }
    }
    in.beforeWaves=[this,&terrain,&targets](CombatInput& input,const Ordnance& state){
        schedule(terrain,state,targets,input);
    };
}

void Arcade::schedule(const Terrain& terrain,const Ordnance& ord,
                    const std::vector<Target>& targets,CombatInput& in) {
    const double now=ord.time;
    protectedLow=(mode==swarm||legacy)&&in.craft!=Unit::Transport&&in.pos.z-terrain.floor(in.pos.x,in.pos.y)<=30.+1.e-8;
    if(mode==coast||(mode==blockade&&!legacy)||in.crash||in.protectedStart)return;
    auto canSee=[&](const Target& t,double limit){
        const auto off=in.pos-t.pos;
        return off.length2()<=limit*limit+1.e-6&&terrain.trace(t.pos,in.pos)>=off.length()-.01;
    };
    const bool jam=ord.flareLeft>0.||protectedLow;
    auto request=[&](const Target& t,int type,int wave,double delay){
        ThreatRequest req{type,t.pos,t.id,t.kind};
        req.pace=ord.rules().waveScale*.01*ord.rules().waveSpeeds[type]*.01;
        req.wave=wave;req.delay=delay;
        in.threats.push_back(req);
    };
    if(mode==blockade) {
        for(size_t n=0;n<targets.size();++n) {
            const auto& t=targets[n];const int type=t.secondary;
            if(t.hp<=0.||now+1.e-8<posts[n].ready||(type==3&&jam))continue;
            const Weapon w=threatWeapon(type,t.kind);
            const auto& row=ord.waveSpec(w);
            const auto* mag=ord.enemyMag(t.id,w);
            if(mag&&(mag->ready>1.e-8||(mag->capacity&&mag->rounds<(type==3?2:1))))continue;
            if(!canSee(t,row.sourceReach()))continue;
            const auto d=in.pos-t.pos;
            if(d.z>std::hypot(d.x,d.y)*std::tan(80.*rad))continue;
            request(t,type,++salvoID,-1.);
            posts[n].ready=now+rules.spacing;
        }
        return;
    }
    if(jam||now+1.e-8<retry)return;
    const auto& row=ord.waveSpec(Weapon::Stinger);
    // A stream of independent launches. Start ONE countdown per beat, not a
    // burst. Never hold a willing shooter for another squad member. Rotate
    // across the line, skipping destroyed, empty, blocked and out-of-range
    // launchers. Lost time during a flare or a break in LOS is not banked.
    for(int k=0;k<rules.personnel;++k){
        const int n=(rotation+stride*k)%rules.personnel;
        const auto& t=targets[n];auto& post=posts[n];
        if(t.hp<=0.||post.depart>=0.||post.wake>=0.||now+1.e-8<post.ready||!canSee(t,row.sourceReach()))continue;
        request(t,1,++salvoID,-1.);
        post.ready=now+row.wait+.09;
        rotation=(n+stride)%rules.personnel;
        // Small deterministic timing variations break a mechanical cadence
        // without changing the seeker's own acquisition or motion profile.
        const double beat=.90+.02*((salvoID*7+n*13)%11);
        retry=now+rules.spacing*beat*100./std::max(50.,ord.rules().wavePace);
        return;
    }
    retry=now+.05;
}

void Arcade::crossing(Vec3 before,Vec3 now) {
    // Swept, oriented gates. Advance monotonically through this step; on
    // overlapping legs of an eight, crossing a future plane does nothing.
    double used=0.;
    while(cursor<rules.rings){
        Gate& g=gates[cursor];
        const double a=g.mark(before),b=g.mark(now);
        if(a>=0.||b<0.||b<=a)break;
        const double t=-a/(b-a);
        if(t+1.e-9<used)break;
        const auto local=mix(before,now,t)-g.centre;
        const double radius=local.length()/g.radius;
        // A remote intersection with the infinite extension of a gate plane
        // should not skip a checkpoint while returning around a headland.
        if(!legacy&&radius>3.5)break;
        used=t;
        g.offsetSide=dot(local,g.side);g.offsetUp=dot(local,g.up);
        signalAt=elapsed;
        if(radius<=1.+1.e-9){
            g.result=radius<=.38?3:2;
            ++cleared;++chain;
            peak=std::max(peak,chain);
            if(g.result==3)++centres;
        }else{
            g.result=1;
            chain=0;penalty+=4.;
        }
        ++cursor;recovering=false;
    }
    if(const auto* next=goal()){
        if(!legacy){
            const double ahead=next->mark(now);
            if(ahead>=0.)recovering=true;
            else if(ahead<-24.)recovering=false;
        }
        focus=next->centre-next->normal*(recovering?next->radius*3.5:0.);
    }
}

double Arcade::elevation(int index,Vec3 at,Vec3 player)const {
    if(mode!=swarm||index<0||index>=rules.personnel)return 0.;
    const Vec3 d=player-at;
    const double look=clamp(std::atan2(d.z,std::hypot(d.x,d.y)),0.,1.21);
    const double leave=posts[index].depart;
    if(leave<0.)return posts[index].sees?look:0.;
    const double since=elapsed-leave+5.;
    return mix(look,-.25,smooth(.3,1.1,since))+.072*std::exp(-since*9.);
}

void Arcade::advance(Vec3 before,Vec3 now,const Ordnance& ord,const std::vector<Target>& targets) {
    if(!active()||done())return;
    elapsed=ord.time;
    for(const auto& e:ord.events) {
        if(e.kind==EventKind::Launch&&e.enemy&&e.weapon==Weapon::AA30)++gunShots;
        if(e.kind==EventKind::Launch&&e.enemy&&e.weapon!=Weapon::AA30) {
            ++launched;
            if(mode==swarm)for(size_t n=0;n<targets.size();++n)if(targets[n].id==e.source) {
                posts[n].depart=elapsed+5.;
                posts[n].wake=elapsed+6.1+.12*(n%4);
                break;
            }
        }
        if(e.kind==EventKind::Damage){
            if(mode==swarm)chain=0;
            if(e.weapon==Weapon::AA30)++gunHits;
        }
        if(e.kind==EventKind::Kill&&!e.enemy&&mode==swarm){
            for(size_t n=0;n<targets.size();++n)if(targets[n].id==e.target) {
                posts[n].depart=-1.;posts[n].wake=elapsed+12.;break;
            }
        }
    }
    if(mode==swarm&&ord.dodges>dodges) {
        chain+=ord.dodges-dodges;
        peak=std::max(peak,chain);chainAt=elapsed;
    }
    peakIncoming=std::max(peakIncoming,int(std::count_if(ord.alerts.begin(),ord.alerts.end(),[](const Alert& a){
        return a.stage==AlertStage::Incoming;
    })));
    dodges=ord.dodges;kills=ord.kills;
    live=available=0;nearest=-1;double closest=std::numeric_limits<double>::max();
    for(size_t i=0;i<targets.size();++i)if(targets[i].hp>0) {
        ++live;
        if(posts[i].depart>=0.)continue;
        ++available;
        const double gap=(targets[i].pos-now).length2();
        if(gap<closest){closest=gap;nearest=int(i);}
    }
    // Keep one cinematographic cut per departure, even when the first
    // launcher is replaced. Rendering must not affect the selection.
    if(mode==swarm&&(cameraPost<0||cameraPost>=int(targets.size())||targets[cameraPost].hp<=0.)){
        cameraPost=-1;
        for(int k=0;k<rules.personnel;++k){
            const int n=(rotation+stride*k)%rules.personnel;
            if(n>=int(targets.size())||targets[n].hp<=0.)continue;
            if(cameraPost<0)cameraPost=n;
            if(posts[n].depart<0.){cameraPost=n;break;}
        }
    }
    if(race())crossing(before,now);
    const bool complete=race()?cursor==rules.rings:elapsed+1.e-8>=rules.seconds;
    if(ord.hp<=0.)finish=Finish::Down;
    else if(race()&&elapsed+penalty>rules.seconds+1.e-8)finish=Finish::Time;
    else if(unlimited)finish=Finish::Flying;
    else if(complete)finish=progress()>=rules.quota?Finish::Won:Finish::Short;
    else if(remaining()<1.e-8)finish=Finish::Time;
    bonus=won()?500+int(std::lround(remaining()*20.+ord.hp*3.)):0;
    points=(race()?cleared*300+centres*125+peak*35:dodges*100+peak*25)
           +kills*(mode==blockade?450:75)+(mode==blockade?dodges*100:0)+bonus;
}

int Arcade::rating()const {
    if(!won())return 0;
    if(mode==swarm)return 1+(dodges>=rules.quota+rules.starStep)+(dodges>=rules.quota+2*rules.starStep);
    return 1+(cleared==rules.rings)+(cleared==rules.rings&&centres*2>=rules.rings);
}
} // namespace air
