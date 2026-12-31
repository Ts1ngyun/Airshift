// Exercise both hangar rule sets, per-target clocks and recorded respawns.
#include "Hangar.h"
#include "StrikePilot.h"
#include <filesystem>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {
using namespace air;
namespace fs=std::filesystem;
using Pick=hangar::Pick;
int checks=0;
void check(bool ok,const char* reason){
    ++checks;if(!ok)throw std::runtime_error(reason);
}
bool near(double a,double b){return std::abs(a-b)<1.e-7;}
double gap(Vec3 p,Vec3 q){return std::hypot(p.x-q.x,p.y-q.y);}
std::string saved(const Options& o){std::ostringstream s;o.write(s);return s.str();}

void menu(const fs::path& data,const fs::path& output,Options o){
    for(int mode:{2,Training::strike}){
        hangar::change(o,Pick::Course,mode);
        auto& r=o.training.rules(mode);
        for(int hp:Training::healthSteps){
            hangar::change(o,Pick::PlayerHealth,hp);
            check(r.hp==hp,"health selection");
        }
        std::set<int> seen;
        const int start=r.delay;
        do{
            check(seen.insert(r.delay).second,"delay cycle");
            const int before=r.delay,next=r.next(1,mode==2);
            hangar::change(o,Pick::Respawn,next);
            check(next==r.delay&&r.next(-1,mode==2)==before,"reverse selector");
            Options copy;std::istringstream in(saved(o));
            check(copy.read(in)&&copy.training==o.training,"rule serialization");
        }while(r.delay!=start);
        check(seen.size()==(mode==2?10u:9u)&&seen.contains(Training::authored)==(mode==2),"map defaults");
    }
    o.training.custom={200,Training::never};o.training.ground={0,15};
    Pilot p;check(p.load(data,{}),"pilot");p.opt=o;
    const auto f=output/"profile.cfg";
    check(saved(o).starts_with("P13 ")&&p.save(f),"save both rule sets");
    Pilot loaded;
    check(loaded.load(data,f)&&loaded.opt.training==o.training,"profile round trip");
    auto changed=o;changed.training.custom.delay=3;
    check(!requiresRestart(o,changed),"inactive rules do not reset a round");
    changed.training.ground.delay=5;
    check(requiresRestart(o,changed),"active rules restart a round");
    for(int bad=0;bad<3;++bad){
        changed=o;
        if(!bad)changed.training.custom.hp=27;
        else if(bad==1)changed.training.custom.delay=4;
        else changed.training.ground.delay=Training::authored;
        std::istringstream broken(saved(changed));Options copy;
        check(!copy.read(broken),"reject malformed practice fields");
    }
    Options old;old.encounter=19;old.course=Training::strike;
    std::istringstream earlier(saved(old));
    check(saved(old).starts_with("P12 ")&&changed.read(earlier,true)&&
          changed.training.custom==Training{}.custom&&changed.training.ground==Training{}.ground,"P12 migration");
}

void armour(RangeSession& g,Options o){
    o.training.accuracy=100;o.training.returnFire=true;o.training.target=0;
    for(int mode:{Training::strike,2}){
        o.course=mode;
        for(int hp:Training::healthSteps){
            hangar::change(o,Pick::PlayerHealth,hp);g.reset(o);
            check(g.ord.unlimited==(hp==0)&&g.ord.hp==(hp?hp:100)&&g.ord.hp==g.ord.maxHealth,"initial health");
            if(mode==Training::strike&&(hp==0||hp==25||hp==200)){
                for(int i=0;i<1440&&!g.finished();++i)g.step({});
                check(g.drill.received>0.&&(hp?g.ord.hp<hp:g.ord.hp==100.&&g.alive()),"return fire and infinite health");
            }
        }
        g.reset(o);
        check(g.ord.unlimited,"unlimited selected");
        g.jet.crashed=true;g.step({});
        check(g.finished()&&!g.alive(),"fatal crash must end unlimited flight");
    }
    o.course=Training::delivery;g.reset(o);
    check(!g.ord.unlimited&&g.ord.maxHealth==100.,"no carryover to other courses");
}

// Isolate the runway clock and duplicate-event guard from long player flights.
void strip(RangeSession& g,Options o){
    o.course=Training::strike;o.training.returnFire=false;o.training.speed=85;
    for(int wait:Training::delays){
        if(wait==Training::authored)continue;
        o.training.ground.delay=wait;
        for(int i=0;i<Training::count;++i){
            o.training.target=i;o.training.moving=i%2!=0;g.reset(o);
            auto& list=g.traffic.targets;auto& t=list.front();auto& d=g.drill;
            CombatInput input;
            const auto step=[&]{d.prepare(o,g.terrain,g.jet,g.ord,input,list,false);};
            const int rounds=wait==0?40:1;
            for(int k=0;k<rounds;++k){
                const auto start=t.pos;
                if(o.training.moving)for(int n=0;n<k*19;++n)step();
                const auto wreck=t.pos;const int id=t.id;
                CombatEvent kill;kill.kind=EventKind::Kill;kill.target=id;
                t.hp=0.;g.ord.events={kill,kill};
                d.resolve(o,g.jet,g.ord,{},list);
                check(d.targets==k+1&&d.retired==(wait==Training::never)&&near(d.resetIn,std::max(0,wait)),"one kill per life");
                if(d.retired){
                    for(int n=0;n<8000;++n)step();
                    check(t.hp==0.&&t.id==id&&!input.aaFire,"single target stays down");break;
                }
                for(int n=1;n<wait*120;++n){
                    step();
                    check(t.hp==0.&&t.id==id&&near(d.resetIn,wait-n*dt)&&!input.aaFire,"exact strike clock");
                }
                step();
                check(t.id==id+1&&t.hp==100.&&d.resetIn==0.,"replacement identity");
                check(gap(t.pos,wreck)>=Drills::minRelocation&&gap(t.pos,start)>40.&&
                      d.stationChange>=Drills::minRelocation&&!g.terrain.insideBuilding(t.pos,1.),"separate runway station");
                check(near(t.pos.z,g.terrain.wheelSurface(t.pos.x,t.pos.y)+Drills::clearance(t.kind))&&
                      t.vel.length()<=85./3.6+.001,"new pose without a teleport sweep");
                d.resolve(o,g.jet,g.ord,{},list);
                check(d.targets==k+1&&d.resetIn==0.,"stale kill ignored");
            }
        }
    }
}

void stock(RangeSession& g,Options o){
    o.course=2;o.threats=1023;
    for(int wait:{Training::instant,Training::never,3}){
        o.training.custom.delay=wait;g.reset(o);
        auto& v=g.traffic.targets;const auto first=v;
        for(auto& t:v)t.hp=0.;
        const int count=int(v.size());
        check(g.traffic.nextLife().waiting==(wait>0?count:0),"stock countdown on destruction");
        const int steps=wait==Training::never?2500:std::max(1,wait*120);
        for(int k=1;k<=steps;++k){
            g.step({});
            if(wait>0&&k<steps){
                const auto next=g.traffic.nextLife();
                check(next.waiting==count&&near(next.remaining,wait-k*dt),"stock countdown to last tick");
            }
        }
        std::set<int> ids;
        check(v.size()==first.size()&&g.traffic.nextLife().waiting==0,"stock roster");
        for(size_t j=0;j<v.size();++j){
            const auto& t=v[j];
            if(wait==Training::never){check(t.id==first[j].id&&t.hp<=0.,"disabled stock replacement");continue;}
            check(t.id>count&&ids.insert(t.id).second&&t.hp>0.&&t.kind==first[j].kind,"new unique stock IDs");
            check(!g.actor(first[j].id)&&!t.hasPrior&&t.pos.valid()&&!g.terrain.insideBuilding(t.pos),"no old target or sweep");
            if(!isAirUnit(t.kind))check(gap(t.pos,first[j].pos)>10.,"new ground position");
            if(t.kind==Unit::AA)check(gap(t.pos,g.jet.pos)>=600.,"AA spawn buffer");
        }
    }
}

void routes(RangeSession& g,Options o){
    auto map=std::make_shared<MapLayout>();
    Surface deck;deck.vertices={{-800,-800,0},{800,-800,0},{800,800,0},{-800,800,0}};
    deck.indices={0,1,2,0,2,3};map->meshes.push_back(deck);
    MapRoute road;road.kind=Unit::Tank;road.points={{0,0,0},{120,0,0},{250,0,0}};road.kph=30.;road.respawn=2.;
    MapRoute post;post.kind=Unit::Laser;post.points={{250,0,0}};post.respawn=0.;
    auto shortWait=post;shortWait.kind=Unit::Infantry;shortWait.points={{0,100,0}};shortWait.respawn=1.;
    map->routes={road,post,shortWait};o.course=2;
    const auto key=mapIdentity(*map);g.reset(o,map);
    auto& v=g.traffic.targets;
    for(auto& t:v)t.hp=0.;
    auto next=g.traffic.nextLife();
    check(next.waiting==2&&near(next.remaining,1.)&&next.kind==Unit::Infantry,"nearest map time");
    for(int i=0;i<120;++i)g.step({});
    check(v[2].hp>0.&&v[1].hp==0.&&v[0].hp==0.&&near(g.traffic.nextLife().remaining,1.),"independent map delays");
    for(int i=0;i<120;++i)g.step({});
    check(v[0].hp>0.&&v[1].hp==0.&&near(v[0].pos.x,0.),"map-defined zero stays disabled");
    o.training.custom={50,Training::instant};g.configure(o);
    check(g.terrain.identity()==key&&g.ord.hp==50.,"configure retains active map");
    v[0].hp=0.;g.step({});
    check(v[0].id>3&&near(v[0].pos.x,120.)&&!v[0].hasPrior,"skip occupied far endpoint");
    const int previous=v[1].id;v[1].hp=0.;g.step({});
    check(v[1].hp>0.&&v[1].id!=previous&&near(v[1].pos.x,250.),"instant beats map zero");
    // A unit on the fixed post clears it on this tick, after the post
    // has attempted to re-enter. No ID is consumed by that attempt.
    const int occupied=v[1].id;
    v[2].pos=v[1].pos;v[1].hp=0.;g.step({});
    next=g.traffic.nextLife();
    check(v[1].hp<=0.&&v[1].id==occupied&&next.waiting==1&&next.remaining==0.,"no occupied fallback");
    for(int i=0;i<60;++i)g.step({});
    check(v[1].hp>0.&&v[1].id==occupied+1&&mapIdentity(*map)==key,"safe retry without editing the map");
    o.training.custom.delay=Training::never;g.configure(o);
    for(auto& t:v)t.hp=0.;
    for(int i=0;i<400;++i)g.step({});
    for(auto& t:v)check(t.hp==0.,"disable all authored delays");
}

// Real input, weapon travel, impact, countdown, new ID and playback.
void playback(RangeSession& g,Options o,const fs::path& dir,bool old){
    o.course=Training::strike;o.training.target=5;o.training.returnFire=false;
    o.legacy213=old;
    if(!old)o.training.ground={0,5};
    g.reset(o);Tape tape;tape.start=g.opt;
    exercise::StrikePilot script;
    const auto step=[&](Command cmd){tape.data.push_back(cmd);g.step(cmd);};
    while(g.ticks<7200&&!g.finished()&&!g.ord.kills)step(script.sample(g));
    check(g.ord.kills==1&&g.drill.targets==1&&g.score==clearScore(),"one actual kill");
    const auto wreck=g.traffic.targets.front();
    auto edit=g.opt;edit.hints=!edit.hints;g.configure(edit);
    tape.edits.push_back({tape.data.size(),edit});
    for(int i=0;i<o.training.ground.delay*120;++i){Command c;c.flight.throttle=.17;step(c);}
    const auto final=g.traffic.targets.front();
    check(final.id!=wreck.id&&final.hp==100.&&(old?near(gap(wreck.pos,final.pos),0.):gap(wreck.pos,final.pos)>=260.),"recorded station");
    const auto f=dir/(old?"previous.flight":"practice.flight");
    Tape replay;
    check(tape.save(f)&&replay.load(f)&&replay.start.legacy213==old&&replay.edits.size()==1&&
          replay.edits.front().settings.legacy213==old&&replay.data==tape.data,"recording and edit version");
    g.reset(replay.start);
    for(size_t k=0;k<replay.data.size();++k){
        if(k==replay.edits.front().tick)g.configure(replay.edits.front().settings);
        g.step(replay.data[k]);
    }
    const auto& t=g.traffic.targets.front();
    check(t.id==final.id&&(t.pos-final.pos).length()<1.e-7&&g.ord.unlimited==!old&&
          g.ord.kills==1&&g.drill.targets==1,"replay health, kills and exact replacement");
}

void personalPlayback(RangeSession& g,Options o,const fs::path& dir){
    auto map=std::make_shared<MapLayout>();map->start={-210.,0.,0.};map->playerAGL=100.;
    MapRoute post;post.kind=Unit::Light;post.respawn=0.;post.points={{0,0,0}};map->routes={post};
    o.course=2;o.secondary[2]=2;o.training.custom={150,3};g.reset(o,map);
    exercise::StrikePilot script{true,false};
    Tape tape;tape.start=g.opt;tape.mapKey=g.terrain.identity();
    const int initial=g.traffic.targets.front().id;
    int elapsed=0;
    while(g.ticks<3000&&!g.finished()&&g.traffic.targets.front().id==initial){
        Command c;
        if(!g.ord.kills)c=script.sample(g);
        else ++elapsed;
        c.flight.throttle=clamp(.17+.027*(map->playerAGL-g.jet.pos.z)-.06*g.jet.vel.z,-.72,1.);
        tape.data.push_back(c);g.step(c);
        if(g.ord.kills&&elapsed<360)check(near(g.traffic.nextLife().remaining,3.-elapsed*dt),"map shot clock");
    }
    const auto final=g.traffic.targets.front();
    check(elapsed==360&&g.ord.kills==1&&final.id!=initial&&final.hp==100.,"authored zero overridden on real kill");
    Tape copy;const auto file=dir/"personal.flight";
    check(tape.save(file)&&copy.load(file)&&copy.start.training.custom==o.training.custom&&
          copy.mapKey==mapIdentity(*map),"personal tape stores rule and original map identity");
    g.reset(copy.start,map);
    for(const auto& c:copy.data)g.step(c);
    check(g.ord.hp==150.&&g.ord.kills==1&&g.traffic.targets.front().id==final.id&&
          g.traffic.targets.front().hp==final.hp&&g.traffic.nextLife().waiting==0,"personal replay");
}
}
int main(int argc,char** argv){
    try{
        check(argc==3,"data and report directory required");fs::create_directories(argv[2]);
        auto sim=std::make_unique<RangeSession>();std::string error;
        if(!sim->load(argv[1],error))throw std::runtime_error(error);
        Options o;hangar::firstFlight(o);o.setAircraft(2);o.volume=0;o.duration=0;o.enemyFire=false;
        menu(argv[1],argv[2],o);armour(*sim,o);strip(*sim,o);stock(*sim,o);routes(*sim,o);
        for(bool old:{false,true})playback(*sim,o,argv[2],old);
        personalPlayback(*sim,o,argv[2]);
        std::cout<<"PASS training rules: "<<checks<<" checks, both courses and tape generations\n";
    }catch(const std::exception& e){std::cerr<<"training rules: "<<e.what()<<'\n';return 1;}
}
