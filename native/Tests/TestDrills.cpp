// Airshift | dedicated training checks. The flights below use only recorded
// Command values. Synthetic health boundary tests are isolated in decisions().
#include "StrikePilot.h"
#include "Hangar.h"
#include "Settings.h"
#include <filesystem>
#include <cmath>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <memory>

namespace {
using namespace air;
namespace fs=std::filesystem;
using W=Weapon;
using E=EventKind;
using P=Drills::Phase;
using R=Drills::Result;
std::string scope;
int checks=0,flights=0,replays=0;
bool near(double x,double y,double eps=1.e-6){return std::abs(x-y)<eps;}
void check(bool ok,const std::string& reason){
    ++checks;if(!ok)throw std::runtime_error(scope+" / "+reason);
}
std::string serialized(const Options& o){std::ostringstream s;o.write(s);return s.str();}
double flat(Vec3 v){return std::hypot(v.x,v.y);}
constexpr int locationCount=3;
struct Run {
    RangeSession g;
    Pilot pilot;
    Options defaults;
    fs::path root,out;
    std::ofstream strike,cargo,ai,profiles;
    Run(fs::path data,fs::path dest):root(std::move(data)),out(std::move(dest)){
        std::string fail;scope="startup";
        check(g.load(root,fail),fail);
        check(pilot.load(root,{}),"load pilot");
        hangar::firstFlight(pilot.opt);defaults=pilot.opt;defaults.duration=0;
        check(fs::create_directories(out),"fresh output directory");
        strike.open(out/"intercepts.csv");cargo.open(out/"drops.csv");
        ai.open(out/"attacker.csv");profiles.open(out/"profiles.csv");
        for(auto p:{&strike,&cargo,&ai,&profiles})*p<<std::setprecision(12);
        strike<<"mode,aircraft,location,weapon,target,speed_kmh,shots,locks,hits,kills,seconds,launcher_agl_m,min_release_rel_m,max_release_rel_m,result,replays\n";
        cargo<<"aircraft,location,target,manual,call_s,drop_s,ignition_s,touch_s,survived,landed,still_active\n";
        ai<<"case,seconds,stage,altitude_m,gap_m,flat_m,attacker_hp,AA_hp,wire,rockets,returns,passes,repair_uses\n";
        profiles<<"aircraft,detect_m,lock_m,flight_m,speed_mps,top_mps,reload_s,impact_damage_AA,auto_unlock,lock_ticks\n";
    }
    void settings(){
        scope="options";
        using K=PlanKind;
        Pilot p=pilot;
        auto& o=p.opt;
        o.course=Training::strike;
        o.training={4,3,2,87,91,true,false,true,1,1,135,48};
        o.normalize();check(o.training.speed==85,"speed cap");
        for(int a=0;a<3;++a){
            o.setAircraft(a);o.secondary[a]=secondaryCount(a)-1;
            check(loadout(o,true)==W::Ground,"AGM offered");
            auto& feel=o.feelFor(10);feel.speed=87+a*5;feel.lockDistance=281+a*17;feel.scatter=a*60;
        }
        o.course=Training::defence;
        check(p.storePlan(K::Sensitivity,2,"炮手低敏"),"named profile");
        check(p.usePlan(K::Sensitivity,0)&&o.training.sensitivity==100&&o.training.scopeSensitivity==65,"factory");
        check(p.usePlan(K::Sensitivity,2)&&o.training.scopeSensitivity==48&&o.training.sensitivity==135,"AA plan");
        check(p.save(out/"training.cfg"),"write profile");
        Pilot b;
        check(b.load(root,out/"training.cfg")&&b.opt.training==o.training&&b.plan(K::Sensitivity,2).name=="炮手低敏","disk reload");
        o.course=b.opt.course=Training::strike;
        check(b.opt.airGround==o.airGround&&b.opt.feel[10]==o.feel[10],"three independent AGM profiles");
        check(serialized(o).starts_with("P9 "),"new profile schema");
        check(serialized(defaults).starts_with("P6 "),"old free-flight schema");
        for(int a=0;a<3;++a){
            b.opt.setAircraft(a);g.reset(b.opt);const auto& spec=g.ord.spec(W::Ground);
            check(near(spec.speed,(a?50.:100.)*(87+a*5)*.01)&&spec.lock==281+a*17&&
                  near(spec.spreadScale,a*.6),"active AGM overrides");
        }
        for(int mode=8;mode<=10;++mode)for(int a=0;a<4;++a){
            auto working=p;
            auto& v=working.opt;v.course=mode;v.setAircraft(a);v.normalize();
            if(mode==9)check(v.aircraft==0||v.aircraft==2,"carrier restriction");
            if(mode==8)check(v.aircraft!=3,"unarmed aircraft excluded");
            Options decoded;std::istringstream in(serialized(v));
            check(decoded.read(in)&&serialized(decoded)==serialized(v),"P9 roundtrip");
            g.reset(v);
            check(g.craft()==(mode==10?Unit::AA:Unit(v.aircraft)),"role selection");
            if(mode==10)check(g.selected()==W::AA30&&loadout(v,true)==W::AARadar,"AA loadout");
            Settings menu;
            for(menu.tab=0;menu.tab<8;++menu.tab){
                const auto rows=menu.rows(working);
                check(!rows.empty(),"empty tab");
                for(int i=0;i<int(rows.size());++i){
                    if(rows[i].fixed)continue;
                    Pilot tmp=working;menu.row=i;menu.adjust(tmp,1);tmp.opt.normalize();
                    if(rows[i].proportion>=0.)menu.setLevel(tmp,.8);
                    check(Training::wing(tmp.opt.course,tmp.opt.aircraft),"settings produced unarmed training plane");
                }
            }
        }
        for(int a:{0,2})for(bool enabled:{false,true})for(bool table:{false,true})for(bool practice:{false,true}){
            auto v=defaults;v.course=practice?8:2;v.setAircraft(a);v.secondary[a]=secondaryCount(a)-1;
            v.craft[a].data210=enabled;v.tableFire=table;
            Pilot p2=pilot;p2.opt=v;
            g.reset(v);const auto& spec=g.ord.spec(W::Ground);
            const bool current=enabled||practice,spreads=practice||(table&&enabled);
            check(spec.lock==(current?(a?380.:500.):315.)&&spec.detect==(current?(a?800.:600.):500.),"legacy prelock");
            check(spec.tableFire==spreads&&(spec.spread>0.)==spreads,"table-fire switch");
            Settings m;const auto rows=m.rows(p2);
            const auto match=std::find_if(rows.begin(),rows.end(),[](const auto& row){return row.name=="副武器";});
            check(match!=rows.end()&&match->note.find("探测 "+std::to_string(int(spec.detect))+" m")!=std::string::npos&&
                match->note.find("锁定 "+std::to_string(int(spec.lock))+" m")!=std::string::npos,"settings distance differs");
        }
    }
    void lockTests(){
        for(int f:{0,2}){
            scope="AGM "+std::to_string(f);
            auto o=defaults;o.course=8;o.setAircraft(f);
            o.secondary[f]=secondaryCount(f)-1;g.reset(o);
            const auto& row=g.ord.spec(W::Ground);
            check(row.lock==(f?380:500)&&row.detect==(f?800:600)&&row.range==1000&&
                row.speed==(f?50:100)&&row.top==(f?100:200)&&row.capacity==2&&row.interval==1&&
                row.reload==(f?15:16)&&near(row.damage[int(Unit::AA)],37.4)&&row.autoUnlock,"source records");
            auto ord=g.ord;
            CombatInput c;c.weapon=W::Ground;c.craft=Unit(f);c.mapRule=-1;
            c.pos=c.aimOrigin=c.muzzle={0.,0.,700.};c.customAim=true;c.fire=true;
            TerrainQuery world;
            std::vector<Target> list(1);
            Target& t=list[0];t.kind=Unit::AA;t.id=9;t.vehicleHull=true;
            t.pos=c.pos+Vec3{row.detect+.01,0.,0.};
            ord.step(c,list,world);
            check(!ord.detectedId,"outside detection");t.pos.x=row.detect;
            ord.step(c,list,world);check(ord.detectedId==9&&!ord.lockId,"detection boundary");
            t.pos.x=row.lock+.01;
            for(int i=0;i<260;++i)ord.step(c,list,world);
            check(!ord.lockId&&!ord.fired,"outside lock");
            t.pos.x=row.lock;
            world.trace=[](Vec3,Vec3){return 100.;};
            for(int i=0;i<160;++i)ord.step(c,list,world);
            check(!ord.detectedId&&!ord.lockId&&!ord.fired,"terrain blocks lock");
            world={};int i=0;
            while(!ord.fired&&i<360){ord.step(c,list,world);++i;}
            check(i==int(std::ceil(row.lockTime*120.-1.e-6))&&ord.fired==1&&!ord.lockId&&
                ord.lock==0.&&ord.shots.front().target==9,"release lock on launch");
            profiles<<f<<','<<row.detect<<','<<row.lock<<','<<row.range<<','<<row.speed<<','<<row.top<<','
                    <<row.reload<<','<<row.damage[int(Unit::AA)]<<','<<row.autoUnlock<<','<<i<<'\n';
            for(int k=0;k<i-1;++k)ord.step(c,list,world);
            check(ord.lockId==9&&ord.lock>0.&&ord.fired==1,"reacquire");
            ord.step(c,list,world);check(ord.fired==2&&!ord.lockId,"second launch");
            c.weapon=W::Cannon30;c.fire=false;c.aimDir={0,1,0};c.rot=Quat::euler(pi/2,0,0);
            ord.step(c,list,world);
            check(ord.shots.size()==2&&std::all_of(ord.shots.begin(),ord.shots.end(),
                [](auto& shot){return shot.target==9;}),"switch does not recall shots");
            for(int k=0;k<600;++k)ord.step(c,list,world);
            check(near(t.hp,25.2),"both shots hit independently");
        }
    }
    void motion(){
        scope="target motion";
        using D=Drills;
        for(int i=0;i<Training::count;++i){
            auto o=defaults;o.course=8;o.setAircraft(2);
            auto& v=o.training;v.target=i;v.moving=false;v.returnFire=false;
            g.reset(o);auto& list=g.traffic.targets;
            check(list.size()==1&&list.front().kind==D::type(i),"target identity");
            const auto first=list.front().pos;
            for(int k=0;k<600;++k)g.step({});
            check((first-list.front().pos).length()<.001&&!list.front().vel.length2()&&g.ord.shots.empty(),"stationary");
            v.moving=true;v.speed=85;
            check(!requiresRestart(g.opt,o),"speed should not reset");g.configure(o);
            const auto tick=g.ticks;
            for(int k=0;k<840;++k)g.step({});
            check(g.ticks==tick+840&&near(flat(list.front().vel)*3.6,85.,1.e-4),"accelerate to selected speed");
            v.moving=false;g.configure(o);g.step({});
            check(!list.front().vel.length2(),"stop");
            v.moving=true;
            for(int speed:{5,35,85}){
                v.speed=speed;g.reset(o);g.step({});
                check(near(flat(list.front().vel)*3.6,speed,1.e-5),"spawn speed");
            }
            // Isolate the moving target from aircraft survival for one full lap.
            CombatInput c;
            bool returnLeg=false,completed=false;
            for(int k=0;k<120*103;++k){
                g.drill.prepare(o,g.terrain,g.jet,g.ord,c,list,false);
                const auto& t=list.front();
                check(flat(t.vel)<=85./3.6+.001&&std::abs(t.pos.z-t.priorPos.z)<.1&&t.hp>0.,"discontinuous target");
                check(!c.aaFire&&!c.roadFire&&!c.allowedTypes,"unsolicited fire");
                if(t.vel.x< -19.)returnLeg=true;
                if(returnLeg&&t.vel.x>19.&&t.pos.x>first.x){completed=true;break;}
            }
            check(completed,"runway return leg");
        }
        for(int accuracy:{-1,0,100}){
            auto o=defaults;o.course=8;o.setAircraft(2);
            auto& v=o.training;v.target=0;v.accuracy=std::max(0,accuracy);v.returnFire=accuracy>=0;
            g.reset(o);int fired=0;
            for(int i=0;i<120*12&&!g.finished();++i){
                g.step({});
                for(auto& e:g.ord.events)if(e.enemy&&e.kind==E::Launch){
                    check(e.weapon==W::AA30&&g.ord.time>=3.-dt,"wrong return fire");++fired;
                }
                check(g.ord.alerts.empty(),"additional lock");
            }
            check(accuracy<0?fired==0:fired>0,"AA enable");
            check(accuracy<=0?near(g.ord.hp,100.):g.ord.hp<100.,"AA accuracy "+std::to_string(accuracy)+" hp="+std::to_string(g.ord.hp)+" fired="+std::to_string(fired));
        }
    }
    void drops(){
        scope="airdrop";
        auto o=defaults;o.course=9;
        for(int loc=0;loc<locationCount;++loc)for(int f:{0,2})for(int type=0;type<Training::count;++type){
            o.setAircraft(f);auto& v=o.training;
            v.location=loc;v.airdrop=type;v.manual=(type%2==0);
            g.reset(o);auto& d=g.drill;auto& list=g.traffic.targets;
            const auto pad=d.pad;
            if(loc==0){
                const auto mid=pad+Vec3{0,0,115};
                check(std::isfinite(g.terrain.trace(mid+Vec3{-355,0,177},mid)),"cave side open");
                check(!std::isfinite(g.terrain.trace(mid+Vec3{0,0,571},mid)),"cave top shut");
            }else if(loc==2){
                const auto mid=pad+Vec3{0,0,80};
                check(d.start.z<pad.z&&pad.z>180.,"cliff launch level");
                check(!std::isfinite(g.terrain.trace(d.start,mid)),"blocked view from below");
            }
            const int start=v.manual?73:360;
            double previous=216.,brakeAt=0.;
            for(int k=1;k<=start+1380;++k){
                Command c;c.mark=v.manual&&(k==start||k==start+33);
                if(f==2&&v.manual)c.flight.throttle=.11;
                g.step(c);
                check(d.landingAge==0.,"dust started before wheel contact");
                if(k<start){check(list.empty()&&!d.released,"early delivery");continue;}
                check(d.released&&list.size()==1&&list[0].kind==Drills::type(type),"delivery count");
                check(near(d.cargoTime,(k-start)*dt)&&d.cargoTime<=Drills::flight,"fall clock");
                const auto& t=list[0];
                const double rel=t.pos.z-d.pad.z-Drills::clearance(t.kind);
                check(rel<=previous+1.e-8&&rel>-.001&&near(rel,Drills::fall((k-start)*dt)),"descent");
                if(!brakeAt&&d.braking>0.)brakeAt=g.ord.time;
                if(k==start)check(near(rel,215.)&&d.canopy>.1,"canopy spawn");
                if(k==start+1199)check(d.braking==0.&&near(rel,15.+20.*dt)&&d.canopy>.99,"canopy speed");
                if(k==start+1290)check(near(rel,3.75)&&d.braking>.9&&d.canopy==0.,"braking");
                if(k<start+1380)check(!d.landed&&!g.finished(),"premature end, loc "+std::to_string(loc)+" craft "+std::to_string(f));
                previous=rel;
            }
            check(d.landed&&near(previous,0.)&&d.canopy==0.&&d.braking==0.&&g.alive(),"wheels contact");
            check(type==0?!g.finished():g.finished()&&d.result==R::Touchdown&&!g.passed,"landing rule");
            cargo<<f<<','<<loc<<','<<type<<','<<v.manual<<','<<(v.manual?start*dt:0.)<<','<<start*dt
                 <<','<<brakeAt<<','<<g.ord.time<<','<<g.alive()<<','<<d.landed<<','<<!g.finished()<<'\n';
            if(type==0){
                for(int k=1;k<=75;++k){
                    g.step({});
                    check(d.dropArmed()==(k>=60),"AA crew activation must be 0.5 s after contact");
                    if(k<60)check(!d.counterShots,"AA fired during landing grace");
                    if(k==60&&loc==1&&f==2)check(d.counterShots==1,"AA did not fire immediately on open ground");
                    for(const auto& e:g.ord.events)if(e.kind==EventKind::Launch&&e.enemy)
                        check(k>=60&&e.weapon==W::AA30&&e.source==Drills::vehicleId&&e.zeroed,"AA crew shot owner");
                }
                check(near(d.landingAge,75.*dt),"landing effect clock with active AA");
                check(g.alive()&&!g.finished()&&list.front().vel.length2()==0.,"AA must remain a target");
            }
        }
        // Leave the island and verify that neither its height nor the added
        // world variant is visible to a normal exercise.
        g.reset(defaults);
        check(g.terrain.variant()==0&&g.terrain.floor(Training::island.x,Training::island.y)<10.,"map recovery");
    }
    void replay(const Tape& input,int hz){
        FixedClock clock;
        g.reset(input.start);
        size_t cursor=0;
        while(g.ticks<input.data.size()){
            int n=clock.advance(1./hz);
            for(int t=0;t<n&&g.ticks<input.data.size();++t){
                while(cursor<input.edits.size()&&input.edits[cursor].tick==g.ticks)g.configure(input.edits[cursor++].settings);
                check(!g.finished(),"premature termination in replay");
                g.step(input.data[g.ticks]);
            }
            const auto view=g.displayCamera(clock.fraction,810,1440,0);
            check(view.pos.valid()&&view.aimDir.valid(),"non-finite observer");
        }
        ++replays;
    }
    void intercepts(){
        for(int mode:{9,8})for(int f:{0,2})for(bool missiles:{true,false})
        for(int index=0;index<(mode==9?3:2);++index){
            scope=std::to_string(mode)+"/"+std::to_string(f)+"/"+(missiles?"AGM":"unguided")+"/"+std::to_string(index);
            auto o=defaults;o.course=mode;o.setAircraft(f);o.primary[0]=1;
            o.secondary[f]=missiles?secondaryCount(f)-1:0;
            auto& s=o.training;
            s.location=mode==9?index:1;s.returnFire=false;s.manual=false;
            s.airdrop=s.target=5;s.speed=35;s.moving=mode==8&&index==1;
            g.reset(o);
            exercise::StrikePilot script{missiles,mode==9};
            Tape tape;tape.start=g.opt;
            double bottom=1.e8,top=-1.e8;
            int locks=0,paired=0;
            while(g.ticks<120*(mode==8?52:31)&&!g.finished()&&!g.drill.targets){
                const auto c=script.sample(g);tape.data.push_back(c);g.step(c);
                for(const auto& e:g.ord.events){
                    if(e.kind==E::Launch){
                        check(!e.enemy,"extra weapon source");
                        if(missiles&&locks>paired)++paired;
                        const double h=g.jet.pos.z-g.drill.pad.z;
                        bottom=std::min(bottom,h);top=std::max(top,h);
                    }
                    if(e.kind==E::Acquired)++locks;
                }
            }
            auto& d=g.drill;
            const double seconds=g.ord.time;
            check(d.targets==1&&near(d.dealt,100.)&&g.alive()&&g.passed,"failed interception, hp="
                +std::to_string(g.ord.hp)+" dealt="+std::to_string(d.dealt));
            if(mode==9){
                check(d.result==R::Intercept&&d.remaining()>0.&&d.suspended()&&g.finished(),"airborne kill");
                if(f==2&&index==2)check(top<0.,"did not fire from below landing pad");
            }
            // The sight may reacquire after the second launch while the magazine refills.
            if(missiles)check(locks>=2&&paired==2&&g.ord.fired==2,"repeated lock count="+
                               std::to_string(locks)+" shots="+std::to_string(g.ord.fired));
            const auto pos=g.jet.pos;
            const auto hits=g.ord.hits;
            const auto label=weaponName(g.selected());
            const auto result=d.result;
            const auto agl=g.agl;
            if(mode==8&&f==2){
                auto hold=Command{};hold.flight.brake=true;hold.flight.throttle=.17;
                const auto old=g.traffic.targets[0].id;
                for(int k=0;k<359;++k)g.step(hold);
                check(g.traffic.targets[0].hp<=0.&&d.resetIn>0.,"early respawn");
                g.step(hold);
                check(g.traffic.targets[0].hp==100.&&g.traffic.targets[0].id!=old&&d.resetIn==0.,"new target after 3 s");
            }
            const auto file=out/"temporary.tape";
            check(tape.save(file),"tape save");
            Tape recording;
            check(recording.load(file)&&recording.data==tape.data&&!recording.start.legacyScenario&&
                serialized(recording.start)==serialized(tape.start),"tape reload");
            fs::remove(file);
            for(int hz:{30,144}){
                replay(recording,hz);
                check(near(seconds,g.ord.time)&&d.result==result&&(g.jet.pos-pos).length()<1.e-7&&g.ord.hits==hits&&
                      d.targets==1&&near(d.dealt,100.),"intercept replay");
            }
            strike<<mode<<','<<f<<','<<s.location<<','<<label<<','<<s.target<<','<<(s.moving?s.speed:0)<<','
                  <<g.ord.fired<<','<<locks<<','<<hits<<','<<d.targets<<','<<seconds<<','<<agl<<','<<bottom<<','<<top<<','
                  <<int(result)<<",2\n";
            ++flights;
        }
    }
    void decisions(){
        scope="AA decision thresholds";
        auto o=defaults;o.course=10;o.training.evasive=false;
        const auto write=[&](const std::string& label){
            const auto& d=g.drill;const auto& a=g.traffic.targets.front();
            ai<<label<<','<<g.ord.time<<','<<Drills::stage(d.phase)<<','<<d.level<<','<<d.gap<<','
              <<flat(a.pos-g.jet.pos)<<','<<a.hp<<','<<g.ord.hp<<','<<d.wireShots<<','<<d.rocketShots<<','
              <<d.returns<<','<<d.passes<<','<<d.repairs<<'\n';
        };
        for(double health:{49.99,50.,50.01}){
            g.reset(o);
            auto& d=g.drill;
            double low=1.e8;int count=0;auto& t=g.traffic.targets.front();
            while(d.phase==P::Approach||d.phase==P::Attack){
                const auto before=t.rot;const auto phase=d.phase;
                if(phase==P::Attack&&d.level<=420.+1.e-6)g.ord.hp=health;
                g.step({});
                const auto diff=before.conj()*t.rot;
                check(diff.forward().x>std::cos(.93*rad)&&diff.up().z>std::cos(.93*rad),"abrupt attitude change");
                if(phase==P::Approach&&d.phase==P::Approach)low=std::min(low,d.level);
                if(count++%60==0||phase!=d.phase)write("at420-"+std::to_string(health));
                check(count<120*34&&g.alive()&&g.ord.alerts.empty(),"attack timeout or wrong alert");
            }
            check(d.passes==1&&low>=500.&&d.firstWire<=900.&&d.firstWire>899.&&
                d.firstRocket<=700.&&d.firstRocket>699.&&d.wireShots==2&&d.returns>=2,"approach envelope");
            check(d.phase==(health<50.?P::Commit:P::Climb)&&d.level<=420.01,"420 m decision");
            if(health>=50.){
                for(int i=0;i<120*13&&!g.finished()&&d.passes<2;++i){
                    g.step({});if(i%60==0)write("repeat");
                }
                check(d.passes>=2&&d.level>=500.&&g.alive(),"another pass after climb");
            }
        }
        for(double chopper:{59.99,60.})for(double health:{49.99,50.,50.01}){
            g.reset(o);auto& d=g.drill;auto& t=g.traffic.targets.front();
            for(int i=0;i<120*28&&d.phase==P::Approach;++i)g.step({});
            check(d.phase==P::Attack,"cannot start dive");
            g.ord.hp=health;t.hp=chopper;
            g.step({});write("hp-boundary");
            const bool withdraw=health>50.&&chopper<60.;
            check((d.phase==P::Withdraw)==withdraw,"hp-trigger");
            if(!withdraw)continue;
            // Keep AA healthy for this branch, since a previously launched
            // rocket may legitimately continue after the AI has withdrawn.
            bool hidden=false;
            for(int i=0;i<120*15&&!g.finished()&&!d.repairs;++i){
                g.ord.hp=100.;
                g.step({});if(i%30==0)write("withdraw");
                if(d.phase==P::Recover){
                    check(d.level>=543.&&flat(t.pos-g.jet.pos)<38.,"repair outside blind zone");
                    hidden=true;
                }
            }
            check(hidden&&d.repairs==1,"no repair");
            for(int i=0;i<120*4&&!g.finished()&&d.phase==P::Recover;++i){
                g.step({});if(i%30==0)write("repair");
            }
            check(t.hp>93.&&d.withdrawals==1&&d.phase==P::Climb&&std::abs(d.level-550.)<2.,"repair then climb");
        }
        // Native 120 Hz replay crossing an in-round sensitivity edit and a
        // change of spectator camera. No boundary conditions injected here.
        g.reset(o);Tape tape;tape.start=g.opt;
        while(!g.finished()&&g.ticks<120*60){
            Command c;
            if(g.ticks==60){
                auto edit=g.opt;edit.training.sensitivity=63;
                g.configure(edit);tape.edits.push_back({60,edit});
            }
            c.flight.view=g.ticks==36;
            if(g.ticks==50)check(g.camera().pilot&&!g.displayCamera(.2,810,1440,-1).pilot&&
                g.displayCamera(.2,810,1440,1).pilot&&g.camera().pilot,"observer changes play camera");
            g.step(c);tape.data.push_back(c);
        }
        check(g.drill.result==R::Lost&&!g.passed&&!g.alive()&&g.drill.targets==0&&g.drill.dealt==0.,"idle defence");
        const auto end=g.ord.time;const auto file=out/"aa.tape";
        check(tape.save(file),"save AA loss");
        Tape again;check(again.load(file)&&again.edits.size()==1,"read edited AA tape");fs::remove(file);
        for(int hz:{30,144}){
            replay(again,hz);
            check(g.drill.result==R::Lost&&near(g.ord.time,end)&&g.opt.training.sensitivity==63,"AA replay mismatch");
        }
    }
    void run(){
        settings();lockTests();motion();drops();intercepts();decisions();
        check(strike&&ai&&profiles&&cargo,"report streams");
        std::cout<<"PASS Drills. "<<checks<<" checks, "<<flights<<" real-command interceptions, "
                 <<replays<<" frame-rate replays, 36 touchdown cases, 9 attacker boundaries\n";
    }
};
}
int main(int argc,char** argv){
    try{
        if(argc!=3)throw std::runtime_error("usage: TestDrills Content/Flight output");
        std::make_unique<Run>(argv[1],argv[2])->run();
    }catch(const std::exception& e){std::cerr<<"FAIL Drills: "<<e.what()<<'\n';return 1;}
}
