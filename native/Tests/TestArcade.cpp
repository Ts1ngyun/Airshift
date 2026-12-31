// Offline challenge regression checks. Runs against the same tables as the app.
#include "ArcadeChecks.h"
#include "ArcadeAudit.h"
#include "Hangar.h"
#include "Settings.h"
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {
using namespace air;
namespace fs=std::filesystem;
int checks=0;
void verify(bool ok,int at,const char* name){
    if(!ok)throw std::runtime_error("line "+std::to_string(at)+" "+name);
    ++checks;
}
#define VERIFY(x) verify(bool(x),__LINE__,#x)
bool near(double a,double b){return std::abs(a-b)<1.e-6;}
using A=Arcade;
Options options(Pilot& p,int course,int tier,int craft){
    Options o=p.opt;
    hangar::firstFlight(o);
    o.setAircraft(craft);o.course=course;o.challengeTier=tier;
    o.threats=0;o.gunsAA=o.gunsRoad=o.enemyFire=o.defense=false;
    o.duration=120;o.markDelay=15;
    return o;
}
std::string serialize(const Options& o){std::ostringstream buf;o.write(buf);return buf.str();}
void checkHangar(Pilot& p,RangeSession& g,const fs::path& out){
    const auto initial=p.opt;
    auto o=options(p,2,1,0);
    VERIFY(serialize(o).starts_with("P6 "));
    hangar::change(o,hangar::Pick::Course,5);
    hangar::change(o,hangar::Pick::Tier,2);
    hangar::change(o,hangar::Pick::StingerTime,1);
    VERIFY(o.course==5&&o.challengeTier==2&&o.stingerFree);
    o.feel[1].scatter=112;
    const auto bytes=serialize(o);std::istringstream in(bytes);
    Options checked;
    VERIFY(bytes.starts_with("P7 ")&&checked.read(in)&&serialize(checked)==bytes);
    p.opt=o;
    const auto file=out/"pilot.cfg";
    VERIFY(p.save(file));
    Settings s;s.tab=1;
    auto page=s.rows(p);
    VERIFY(page.size()>=8&&page[0].fixed);
    s.row=0;s.adjust(p,1);s.setLevel(p,.5);
    VERIFY(serialize(p.opt)==bytes);
    s.row=3;
    VERIFY(page.at(3).proportion>0.);
    s.setLevel(p,1.);VERIFY(p.opt.wavePace==180);
    s.setLevel(p,-5.);VERIFY(p.opt.wavePace==50);
    s.setLevel(p,.5);VERIFY(p.opt.wavePace==115);
    s.setLevel(p,NAN);VERIFY(p.opt.wavePace==115);
    VERIFY(!p.opt.enemyFire&&!p.opt.defense&&p.opt.threats==0&&p.opt.duration==120);
    auto v=o;v.stingerFree=false;VERIFY(requiresRestart(o,v));
    v=o;v.challengeTier=1;VERIFY(requiresRestart(o,v));
    v=o;v.volume=0;VERIFY(!requiresRestart(o,v));
    g.reset(o);
    VERIFY(g.arcade.unlimited);
    g.ord.time=99.;g.arcade.advance(g.jet.pos,g.jet.pos,g.ord,g.traffic.targets);
    VERIFY(!g.finished());
    g.ord.hp=0;g.arcade.advance(g.jet.pos,g.jet.pos,g.ord,g.traffic.targets);
    VERIFY(g.finished()&&g.arcade.finish==A::Finish::Down);
    o.course=2;g.reset(o);VERIFY(!g.arcade.active()&&!g.arcade.unlimited);
    hangar::Orbit rig;rig.drag(20,20,1.,2.,true);rig.drag(142,73,1.,3.,false);rig.zoom(1);
    const auto c=g.displayCamera();const auto d=hangar::preview(c,o.aircraft,1.778,4.,rig);
    VERIFY((d.bodyPos-c.bodyPos).length()<1.e-7&&d.pos.valid()&&rig.scale<1.);
    VERIFY((d.pos-hangar::preview(c,o.aircraft,1.778,10.,rig).pos).length()<1.e-6);
    p.opt=initial;
}
void waves(Pilot& p,RangeSession& g){
    std::array<int,3> totals{};
    // Isolate the actual launcher schedule with a stationary, damage-protected
    // target on a clear sight line. Never use this guard in the playable runs.
    for(int tier=0;tier<3;++tier){
        auto o=options(p,A::swarm,tier,1);
        o.stingerFree=true;
        g.reset(o);auto& r=g.arcade;auto& roster=g.traffic.targets;
        auto& ord=g.ord;
        const Vec3 at=r.focus+Vec3{-208.,0.,126.};
        VERIFY(int(roster.size())==12*(tier+1)&&r.live==r.rules.personnel);
        std::set<int> ids;
        for(const auto& t:roster){
            VERIFY(t.kind==Unit::Infantry&&t.hp==30.&&t.radius>0&&t.id>0&&!t.scenery);
            VERIFY(ids.insert(t.id).second&&!g.terrain.insideBuilding(t.pos,1.));
        }
        int launches=0,first=0,slot=-1,departed=0,replaced=0;
        double latest=0.,begin=0.,minGap=100.,maxGap=0.;
        std::set<int> fired;
        ord.invulnerable=300.;
        for(int k=0;k<120*82;++k){
            CombatInput cmd;
            cmd.pos=at;cmd.craft=Unit::Scout;cmd.mapRule=-1;cmd.protectedStart=k<599;
            r.arm(g.terrain,o,ord,roster,cmd);
            ord.step(cmd,roster);
            r.advance(at,at,ord,roster);
            if(k<599)VERIFY(ord.alerts.empty()&&ord.shots.empty());
            int thisTick=0;
            for(const auto& e:ord.events)if(e.kind==EventKind::Launch){
                ++thisTick;++launches;
                VERIFY(e.enemy&&e.weapon==Weapon::Stinger&&e.source>0&&e.owner==Unit::Infantry);
                VERIFY(fired.insert(e.source).second);
                const auto actor=std::find_if(roster.begin(),roster.end(),[&](const Target& t){return t.id==e.source;});
                VERIFY(actor!=roster.end()&&actor->hp>0.);
                if(!first){
                    first=e.source;slot=int(actor-roster.begin());begin=ord.time;
                    VERIFY(begin>=5.+ord.waveSpec(Weapon::Stinger).wait-dt*2.);
                }else{
                    const double gap=ord.time-latest;
                    minGap=std::min(minGap,gap);maxGap=std::max(maxGap,gap);
                }
                latest=ord.time;
            }
            VERIFY(thisTick<=1);
            VERIFY(r.cameraPost>=0&&r.cameraPost<int(roster.size())&&roster[r.cameraPost].hp>0.);
            if(slot>=0){
                const auto& t=roster[size_t(slot)];
                if(ord.time<begin+5.-dt)VERIFY(t.hp>0.&&t.id==first);
                if(t.id==first&&ord.time>begin+5.+dt){VERIFY(t.hp<=0.);++departed;}
                if(t.id!=first)++replaced;
            }
        }
        std::cout<<"stream tier "<<tier<<" launches "<<launches<<" interval "<<minGap<<" .. "<<maxGap<<" s\n";
        VERIFY(!r.done()&&near(ord.time,82.)&&launches>3*r.rules.personnel);
        VERIFY(r.launched==launches&&departed&&replaced&&r.peakIncoming>0);
        VERIFY(minGap>=r.rules.spacing*.87&&maxGap<r.rules.spacing*1.15+dt);
        totals[tier]=launches;
    }
    VERIFY(totals[2]>totals[1]&&totals[1]>totals[0]);
}
void recovery(Pilot& p,RangeSession& g){
    // Verify a burst cannot accumulate across blocked LOS, a flare, and an
    // extended flight out of range. Exercise both ends of the rate slider.
    for(int tier=0;tier<3;++tier)for(int pace:{50,100,130,160,180}){
        auto o=options(p,A::swarm,tier,1);o.stingerFree=true;o.wavePace=pace;
        g.reset(o);auto& r=g.arcade;auto& ord=g.ord;auto& roster=g.traffic.targets;
        ord.invulnerable=300.;
        auto lo=o;lo.wavePace=100;
        VERIFY(requiresRestart(o,lo)==(r.rules.personnel!=12*(tier+1)));
        VERIFY(r.rules.personnel==int(roster.size())&&roster.size()<=66);
        for(const auto& actor:roster)VERIFY(!g.terrain.insideBuilding(actor.pos,1.));
        const Vec3 at=r.focus+Vec3{-210.,0.,110.};
        int launched=0,after=0,returned=0;
        double last=-100.,shortest=100.,longest=0.,firstAfter=0.;
        const double wait=ord.waveSpec(Weapon::Stinger).wait;
        for(int k=0;k<120*65;++k){
            CombatInput cmd;
            const bool far=k>=120*28&&k<120*36;
            cmd.pos=far?at-Vec3{930.,0,0}:at;cmd.craft=Unit::Scout;cmd.protectedStart=k<599;
            cmd.flare=k==120*14;cmd.mapRule=-1;
            r.arm(g.terrain,o,ord,roster,cmd);
            ord.step(cmd,roster);r.advance(cmd.pos,cmd.pos,ord,roster);
            if(ord.flareLeft>dt)VERIFY(ord.alerts.empty());
            const int diff=r.launched-launched;
            VERIFY(diff>=0&&diff<=1);
            if(!diff)continue;
            ++launched;
            const double now=ord.time;
            if(now>14.&&now<28.){
                ++after;
                if(!firstAfter)firstAfter=now;
                VERIFY(now>=19.+wait-2.*dt);
            }
            if(now>=28.+wait+dt){
                VERIFY(now>=36.+wait-2.*dt);++returned;
            }
            shortest=std::min(shortest,now-last);
            if(now>40.&&last>=38.)longest=std::max(longest,now-last);
            last=now;
        }
        std::cout<<"recovery tier "<<tier<<" pace "<<pace<<" first after X "<<firstAfter-14.
                 <<" s, shortest "<<shortest<<" s, max sustained "<<longest<<" s, soldiers "<<roster.size()<<", count "<<launched<<'\n';
        VERIFY(after>2&&returned>2&&shortest>=r.rules.spacing*100./pace*.88-dt);
        VERIFY(longest<=r.rules.spacing*100./pace*1.11+dt);
    }
}
void packaged(Pilot& p,RangeSession& g){
    for(int mode:{A::swarm,A::coast,A::blockade}){
        Options o=p.opt;hangar::firstFlight(o);audit::challenge(o,mode);g.reset(o);
        const int frames=mode==A::swarm?240:mode==A::coast?132:300;
        int alerts=0;
        for(int tick=0;tick<4*frames&&!g.finished();++tick){
            g.step(audit::trialInput(g));
            if(!g.ord.alerts.empty())++alerts;
        }
        std::cout<<"package input mode "<<mode<<" ticks "<<g.ticks<<" launches "<<g.arcade.launched
                 <<" gates "<<g.arcade.cleared<<" alert ticks "<<alerts<<" hp "<<g.ord.hp<<'\n';
        VERIFY(g.arcade.mode==mode);
        if(mode==A::swarm)VERIFY(alerts>0&&g.arcade.launched>=4&&g.jet.pilot&&g.ord.alerts.empty()&&g.ord.flareLeft>0.);
        if(mode==A::coast)VERIFY(!alerts&&!g.arcade.launched&&g.arcade.cleared>=1);
        if(mode==A::blockade)VERIFY(!alerts&&!g.arcade.launched&&g.arcade.gunShots>0&&g.arcade.cleared>=1);
    }
}
void covers(Pilot& p,RangeSession& g){
    for(int craft=0;craft<4;++craft){
        auto o=options(p,A::swarm,1,craft);g.reset(o);
        const auto pilot=g.arcade.focus+Vec3{-120.,0.,0.};
        const double base=g.terrain.floor(pilot.x,pilot.y);
        g.ord.time=6.;
        for(int k=0;k<120;++k){
            CombatInput cmd;cmd.pos={pilot.x,pilot.y,base+22.};cmd.craft=Unit(craft);
            g.arcade.arm(g.terrain,o,g.ord,g.traffic.targets,cmd);
            TerrainQuery world;world.floor=[&](double x,double y){return g.terrain.floor(x,y);};
            g.ord.step(cmd,g.traffic.targets,world);
            if(craft!=3)VERIFY(cmd.threats.empty()&&g.ord.alerts.empty());
        }
        VERIFY((craft==3)==!g.ord.alerts.empty());
        g.reset(o);g.ord.time=6.;
        for(int k=0;k<380;++k){
            CombatInput cmd;cmd.pos=pilot+Vec3{0.,0.,98.};cmd.craft=Unit(craft);
            g.arcade.arm(g.terrain,o,g.ord,g.traffic.targets,cmd);
            TerrainQuery world;world.trace=[](Vec3,Vec3){return 0.;};
            g.ord.step(cmd,g.traffic.targets,world);
            VERIFY(g.ord.alerts.empty()&&g.ord.shots.empty());
        }
        g.reset(o);
        Command c;c.flight.brake=craft!=0;
        for(int k=0;k<838;++k)g.step(c);
        VERIFY(!g.ord.alerts.empty()&&!g.ord.shots.empty());
        c.flare=true;g.step(c);c.flare=false;
        VERIFY(g.ord.flareLeft>4.9&&g.ord.alerts.empty()&&!g.ord.shots.empty());
        VERIFY(std::all_of(g.ord.shots.begin(),g.ord.shots.end(),[](const Shot& s){return s.enemy&&s.diverted&&!s.signalled;}));
        const int old=g.arcade.launched;
        for(int k=0;k<570&&!g.finished();++k){g.step(c);VERIFY(g.ord.alerts.empty()&&g.arcade.launched==old);}
        VERIFY(!g.high);
    }
}


void feedback(Pilot& p,RangeSession& g){
    g.reset(options(p,A::swarm,2,0));
    std::vector<Alert> cues;
    for(double az:{-179.,179.,174.,178.,2.,-3.,4.}){
        Alert c;c.stage=AlertStage::Incoming;c.pos={-std::sin(az*rad),std::cos(az*rad),.2};cues.push_back(c);
    }
    Alert wait=cues.front();wait.stage=AlertStage::Pending;cues.push_back(wait);
    auto clusters=[&](){
        const auto layout=g.warning.layout(cues,AlertListener{},Vec3{},1920,1080,true,true,false,0.);
        return WarningView::bundles(layout,cues);
    };
    const auto dense=clusters();
    VERIFY(dense.size()==3&&dense[0].count==4&&dense[1].count==3&&dense[2].count==1);
    VERIFY(std::cos(dense[0].bearing)<-.99&&std::cos(dense[1].bearing)>.99&&dense[2].radius>dense.front().radius);
    cues.resize(2);VERIFY(clusters().size()==2);
    cues.clear();VERIFY(clusters().empty());
    for(int observer:{2,3}){
        const auto original=g.camera();
        const auto lens=g.displayCamera(1.,900,1600,observer);
        VERIFY(lens.pos.valid()&&!lens.pilot&&!lens.rear);
        VERIFY((lens.bodyPos-original.bodyPos).length()<1.e-6&&(lens.aimDir-original.aimDir).length()<1.e-6);
        VERIFY((g.camera().pos-original.pos).length()<1.e-6);
    }
}
void shooting(Pilot& p,RangeSession& g){
    const auto o=options(p,A::swarm,1,1);
    g.reset(o);
    auto& posts=g.traffic.targets;
    auto& a=g.arcade;
    const int old=posts[0].id;
    auto& ord=g.ord;
    const Vec3 target=posts[0].pos;
    // The scout fires from alternating side mounts, converging at 300 m.
    // Aim at that convergence plane rather than the empty space between them.
    const Vec3 at=target+Vec3{-240.,0.,180.};
    const auto w=Weapon::Cannon20;
    std::cout<<"Cannon20 damage to infantry "<<ord.spec(w).damage[int(Unit::Infantry)]<<"\n";
    int tick=-1;
    for(int k=0;k<120*16;++k){
        CombatInput cmd;cmd.pos=at;cmd.craft=Unit::Scout;cmd.mapRule=-1;
        cmd.protectedStart=true;cmd.weapon=w;cmd.fire=tick<0;
        const Vec3 delta=target-at;
        cmd.rot=Quat::euler(0.,std::atan2(delta.z,delta.x),0.);
        cmd.customAim=true;cmd.muzzle=cmd.aimOrigin=cmd.pos;cmd.aimDir=delta.unit();
        a.arm(g.terrain,o,ord,posts,cmd);ord.step(cmd,posts);a.advance(at,at,ord,posts);
        if(posts[0].hp<=0.&&tick<0)tick=k;
        if(tick>=0&&k-tick<1439)VERIFY(posts[0].hp<=0.&&posts[0].id==old);
        if(posts[0].id!=old)break;
    }
    std::cout<<"live hit check tick "<<tick<<" rounds "<<ord.fired<<" hits "<<ord.hits<<" kills "<<a.kills
             <<" original id "<<old<<" replacement "<<posts[0].id<<" HP "<<posts[0].hp<<"\n";
    VERIFY(tick>=0&&a.kills>=1&&posts[0].id!=old&&posts[0].hp==30.);
}
void routes(Pilot& p,RangeSession& g){
    for(int m=5;m<=7;++m)for(int craft=0;craft<4;craft++)for(int tier=0;tier<3;tier++){
        auto o=options(p,m,tier,craft);g.reset(o);
        auto& a=g.arcade;auto& roster=g.traffic.targets;
        VERIFY(a.active()&&!a.done()&&a.craft==craft&&a.tier==tier&&a.mode==m);
        VERIFY((g.jet.pos-a.start).length()<1.e-7&&!g.terrain.insideBuilding(g.jet.pos,1.));
        VERIFY(g.agl>30.);
        if(m==A::swarm){
            VERIFY(roster.size()==size_t(a.rules.personnel)&&a.rules.seconds==75&&near(g.agl,300.));
            for(const auto& t:roster)VERIFY(std::abs(t.pos.x-a.focus.x)<=54.51&&std::abs(t.pos.y-a.focus.y)<=34.51);
            g.ord.time=75.;g.ord.dodges=0;a.advance(g.jet.pos,g.jet.pos,g.ord,roster);
            VERIFY(a.finish==A::Finish::Short&&a.rating()==0);
            continue;
        }
        if(m==A::blockade){
            VERIFY(roster.size()==2&&roster[0].kind==Unit::AA&&roster[1].kind==Unit::AA);
            VERIFY(roster[0].secondary==0&&roster[1].secondary==0&&(roster[0].pos-roster[1].pos).length()>500.);
            for(const auto& t:roster)VERIFY(t.vel.length()==0.&&!g.terrain.insideBuilding(t.pos,1.));
        }else VERIFY(roster.empty());
        Surface solid,glow;a.guide(solid,glow,g.jet.pos,.3);
        VERIFY(!solid.indices.empty()&&!glow.indices.empty()&&solid.indices.size()%3==0);
        for(const auto& mesh:{&solid,&glow})
            VERIFY(*std::max_element(mesh->indices.begin(),mesh->indices.end())<mesh->vertices.size());
        VERIFY(a.rules.rings==(m==A::coast?(tier==0?14:tier==1?20:28):(tier==0?16:tier==1?22:28)));
        const auto first=a.goal()->centre;
        auto dx=a.goal()->normal*80.;
        const auto far=first+a.goal()->up*(a.rules.radius*5.);
        a.advance(far-dx,far+dx,g.ord,roster);
        VERIFY(a.cursor==0&&a.recovering);
        a.advance(first+dx,first-dx,g.ord,roster);
        VERIFY(a.cursor==0);
        a.advance(first-dx,first+dx,g.ord,roster);
        VERIFY(a.centres==1&&a.cleared==1&&a.peak==1&&a.cursor==1);
        dx=a.goal()->normal*80.;
        auto off=a.goal()->centre+a.goal()->side*(a.rules.radius+1.);
        a.advance(off-dx,off+dx,g.ord,roster);
        VERIFY(a.cursor==2&&a.cleared==1&&a.chain==0&&near(a.penalty,4.));
        g.ord.time=a.rules.seconds-3.99;
        a.advance(g.jet.pos,g.jet.pos,g.ord,roster);
        VERIFY(g.finished()&&a.finish==A::Finish::Time);
    }
}
void fly(Pilot& p,RangeSession& g,const fs::path& out){
    FlightBook book;
    const auto file=out/"challenge.scores";
    VERIFY(!book.read(file));
    std::set<int> keys;
    for(int m=5;m<=7;m++)for(int k=0;k<3;k++)for(int n=0;n<4;n++)keys.insert(FlightBook::key(m,k,n));
    VERIFY(keys.size()==36&&*keys.begin()==0&&*keys.rbegin()==35&&FlightBook::key(5,3,0)<0);
    for(int m=5;m<=7;m++)for(int craft=0;craft<4;++craft){
        auto o=options(p,m,1,craft);
        g.reset(o);const auto& a=g.arcade;
        Tape rec;rec.start=o;
        exercise::CheckFlight pilot;
        int guns=0,pairs=0,radar=0;
        while(!g.finished()&&g.ticks<120u*unsigned(a.rules.seconds+2)){
            const Command c=pilot.sample(g);
            rec.data.push_back(c);g.step(c);
            for(const auto& e:g.ord.events)if(e.enemy&&e.kind==EventKind::Launch){
                VERIFY(e.source>0&&e.time>=5.-dt);
                if(m==5)VERIFY(e.owner==Unit::Infantry&&e.weapon==Weapon::Stinger);
                if(m==7){
                    VERIFY(e.owner==Unit::AA);
                    guns+=int(e.weapon==Weapon::AA30);pairs+=int(e.weapon==Weapon::AAPair);radar+=int(e.weapon==Weapon::AARadar);
                }
            }
        }
        std::cout<<"actual inputs course "<<m<<" craft "<<craft<<" seconds "<<a.elapsed<<" HP "<<g.ord.hp<<" launches "<<a.launched
                 <<" dodges "<<a.dodges<<" gates "<<a.cleared<<" score "<<a.points<<" stars "<<a.rating()<<"\n";
        VERIFY(g.finished()&&a.won()&&a.points>0&&a.rating()>0&&!g.high);
        if(m==7)VERIFY(guns>=30&&!pairs&&!radar&&a.gunShots==guns&&!a.launched&&!a.peakIncoming);
        if(m==6)VERIFY(a.launched==0&&g.ord.hp==100.);
        VERIFY(book.submit(file,a)&&book.improved&&book.best(m,1,craft).points==a.points);
        VERIFY(!book.best(m,2,craft).points&&book.submit(file,a)&&!book.improved);
        if(craft)continue;
        const auto score=a.points,ticks=int(g.ticks),evades=a.dodges;
        const auto finish=g.jet.pos;
        const auto path=out/("round"+std::to_string(m)+".flight");
        VERIFY(rec.save(path));
        Tape tape;VERIFY(tape.load(path)&&tape.start.course==m&&tape.start.challengeTier==1);
        g.reset(tape.start);
        for(const auto& command:tape.data)g.step(command);
        VERIFY(int(g.ticks)==ticks&&a.won()&&a.points==score&&a.dodges==evades&&(g.jet.pos-finish).length()<1.e-5);
    }
    FlightBook disk;VERIFY(disk.read(file));
    for(int n=0;n<FlightBook::count;n++)VERIFY(book.entries[n].points==disk.entries[n].points&&book.entries[n].stars==disk.entries[n].stars);
    FlightBook error;VERIFY(!error.submit(out/"missing"/"scores",g.arcade)&&error.failed);
    const auto bad=out/"broken";std::ofstream(bad)<<"AIRSHIFT_BEST_1\n89 9\n";
    VERIFY(!disk.read(bad)&&disk.best(5,1,0).points>0);
    const auto old=out/"older.scores";
    {
        std::ofstream best(old);best<<"AIRSHIFT_BEST_1\n";
        for(int n=0;n<FlightBook::previousCount;n++)best<<1000+n<<" 2\n";
    }
    FlightBook migrated;VERIFY(migrated.read(old));
    VERIFY(migrated.best(5,1,0).points==1004&&!migrated.best(6,0,0).points&&!migrated.best(7,2,3).stars);
    for(int mode=5;mode<=7;++mode){
        Tape legacy; legacy.start=options(p,mode,1,0);legacy.start.legacyScenario=true;
        legacy.data.resize(5);
        const auto file6=out/"tape6.flight";
        VERIFY(legacy.save(file6));
        Tape loaded;VERIFY(loaded.load(file6)&&loaded.start.legacyScenario&&!loaded.start.legacyDistances);
        g.reset(loaded.start);
        VERIFY(g.arcade.legacy&&g.arcade.rules.rings==(mode==5?0:mode==6?10:6));
        if(mode==7)VERIFY(g.traffic.targets[0].secondary==3&&g.traffic.targets[1].secondary==5);
        if(mode==5)VERIFY(!near(g.agl,300.));
        g.arcade.finish=A::Finish::Won;
        VERIFY(!disk.submit(file,g.arcade));
    }
    g.reset(options(p,5,1,0));
    for(int k=0;k<2400&&!g.finished();++k)g.step({});
    VERIFY(g.arcade.finish==A::Finish::Down&&!book.submit(file,g.arcade));
    VERIFY(!g.ord.losses.empty()&&g.ord.losses.back().owner==Unit::Infantry&&g.ord.losses.back().locked);
}
}
int main(int argc,char** argv){
    try{
        VERIFY(argc==3);
        const fs::path source=argv[1],dest=argv[2];fs::create_directories(dest);
        Pilot p;RangeSession game;std::string failure;
        VERIFY(p.load(source,{}));if(!game.load(source,failure))throw std::runtime_error(failure);
        checkHangar(p,game,dest);
        Pilot loaded;VERIFY(loaded.load(source,dest/"pilot.cfg")&&loaded.opt.course==5&&loaded.opt.stingerFree&&loaded.opt.challengeTier==2);
        waves(p,game);recovery(p,game);packaged(p,game);covers(p,game);feedback(p,game);shooting(p,game);routes(p,game);fly(p,game,dest);
        std::cout<<"PASS Arcade  "<<checks<<" checks\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL Arcade "<<e.what()<<"\n";return 1;}
}
