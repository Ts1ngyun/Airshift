// Airshift exercise only. Play the AA profile through its normal input and
// compare the helicopter's behaviour against the real simulated projectiles.
#include "TurretGuide.h"
#include "PilotReplay.h"
#include "Hangar.h"
#include <iostream>
#include <fstream>
#include <map>
#include <memory>
#include <stdexcept>
#include <iomanip>
namespace {
using namespace air;
void expect(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
double flat(Vec3 u){return std::hypot(u.x,u.y);}
struct Trial {
    RangeSession g;
    Options o;
    std::ofstream log;
    int shots=0,misses=0,runs=0,replayed=0;
    Trial(const std::filesystem::path& data,const std::filesystem::path& home){
        std::string error;
        if(!g.load(data,error))throw std::runtime_error(error);
        std::filesystem::create_directories(home);
        log.open(home/"dodge.csv");
        log<<"difficulty,approach,driver,seed,shot,closest_to_origin,passed,expiry,path_length,peak_roll,total_hull_hits\n";
        hangar::firstFlight(o);o.course=Training::defence;o.volume=0;
        o.training.aaHealth=o.training.heavyHealth=0;o.training.leadMode=0;
    }
    void trial(int level,int mode,int driver,int seed){
        o.difficulty=level;o.training.choosePattern(mode);o.seed=seed;g.reset(o);
        const auto& d=g.drill;const auto& t=g.traffic.targets.front();
        expect(std::abs(flat(t.pos-g.jet.pos)-1200.)<.01,"spawn horizontal distance");
        test::PilotReplay replay(g.jet,t);
        double bank=0,closest=1e5,peak=0,maxRot=0,horizontal=0.;
        int captures=0,contacts=0;
        struct Miss {double gap=1e5,travel=0;bool passed=false,expired=false;};
        std::map<int,Miss> records;
        for(int i=0;i<120*80&&!g.finished();++i){
            auto c=exercise::track(g,false);
            if(!i)c.select=2;
            c.fire=i<120*73;
            if(driver==1){
                bool stop=d.groundPoint.x-d.pad.x>=17.||i>=120*5;
                c.flight.throttle=stop?0.:1.;c.flight.brake=stop;
            }else if(driver==2){
                c.flight.throttle=.45;c.flight.yaw=.76;
            }
            const auto before=t.pos;
            const auto orientation=t.rot;
            g.step(c);
            if(!o.legacy211){
                replay.step(g.terrain,d.pilot.input,t);
                ++replayed;
            }
            horizontal=std::max(horizontal,flat(t.vel));
            peak=std::max(peak,(t.pos-before).length()/dt);
            auto rot=orientation.conj()*t.rot;
            maxRot=std::max(maxRot,2.*std::acos(clamp(std::abs(rot.w),0.,1.))/rad/dt);
            if(d.manoeuvre==AttackRoute::Move::Dodge)bank=std::max(bank,std::abs(d.bank)/rad);
            if(!records.empty())closest=std::min(closest,d.gap);
            for(const auto& e:g.ord.events)if(!e.enemy&&e.weapon==Weapon::AAPair){
                if(e.kind==EventKind::Acquired)++captures;
                if(e.kind==EventKind::Launch){expect(e.target==t.id&&captures,"launch without lock");records[e.id]={};}
                if(e.kind==EventKind::Hit)++contacts;
                if(e.kind==EventKind::Expire){records.at(e.id).expired=true;records.at(e.id).travel=e.distance;}
            }
            for(const auto& s:g.ord.shots)if(!s.enemy&&s.weapon==Weapon::AAPair){
                auto& l=records.at(s.id);l.passed|=s.passed;
                l.gap=std::min(l.gap,(s.pos-t.pos).length());
            }
        }
        int complete=0;
        const double limit=g.ord.spec(Weapon::AAPair).range;
        for(const auto& [id,r]:records){
            log<<level<<','<<mode<<','<<driver<<','<<seed<<','<<id<<','<<r.gap<<','<<r.passed<<','<<r.expired
               <<','<<r.travel<<','<<bank<<','<<contacts<<'\n';
            if(r.expired&&r.passed&&std::abs(r.travel-limit)<.02)++complete;
        }
        std::cout<<"AA "<<level<<'/'<<mode<<'/'<<driver<<'/'<<seed<<" lock "<<captures<<" fired "<<records.size()
                 <<" hit "<<contacts<<" expired "<<complete<<" bank "<<bank<<" speed "<<peak<<" rot "<<maxRot<<'\n';
        ++runs;shots+=int(records.size());misses+=complete;
        // The old scripted route clipped total velocity. A flown helicopter
        // limits horizontal speed independently of vertical translation.
        expect(t.useHull&&t.radius>0.&&horizontal<61.001&&maxRot<157.,"airframe moved discontinuously");
        expect(o.legacy211?peak<61.001:peak<80.,"flight envelope");
        expect(contacts==0,"helicopter hull hit");
        expect(complete>=2&&complete==int(records.size())&&d.evades>0,"missing authentic double salvo and near pass");
        if(o.legacy211)expect(std::abs(bank-(level==0?64:level==1?45:27))<.1,"roll profile");
        else{
            // The actual roll includes overshoot during a yawing dive.
            constexpr double low[]={56.,39.,23.},high[]={88.,54.,36.};
            expect(bank>low[level]&&bank<high[level],"difficulty roll band");
        }
    }
    void cover(bool slope){
        auto s=o;s.difficulty=1;s.training.choosePattern(1);s.training.leadMode=2;
        s.training.heavyHealth=100;s.training.aaHealth=0;g.reset(s);
        const auto& d=g.drill;const auto& t=g.traffic.targets.front();
        double displacement=0,lowest=180.,moving=0,tilt=0;
        Vec3 first;int samples=0;
        bool brake=false,hit=false;
        for(int i=0;i<120*60&&!g.finished();++i){
            if(t.hp<60.)hit=true;
            Command c=exercise::track(g,!hit);
            if(slope){brake|=d.groundPoint.x-d.pad.x>=17.;c.flight.throttle=brake?0.:1.;c.flight.brake=brake;}
            g.step(c);
            tilt=std::max(tilt,d.hullPitch/rad);
            if(d.phase==AttackRoute::Phase::Recover){
                if(!samples)first=t.pos;
                displacement=std::max(displacement,flat(t.pos-first));
                lowest=std::min(lowest,d.coverAngle);
                moving=std::max(moving,flat(t.vel));
                ++samples;
            }
            if(samples&&d.phase==AttackRoute::Phase::Climb)break;
        }
        std::cout<<"Cover ramp "<<slope<<" incline "<<tilt<<" shadow "<<lowest<<" duration "<<samples*dt
          <<" drift "<<displacement<<" speed "<<moving<<" repairs "<<d.repairs<<" relative XY "<<flat(t.pos-g.jet.pos)<<'\n';
        expect(samples>120&&moving>1.&&displacement>3.&&lowest>80.&&d.repairs,"did not repair within moving blind zone");
        if(slope)expect(tilt>10.&&flat(t.pos-g.jet.pos)>55.,"failed to follow sloped AA");
    }
    void movingRamp(){
        auto s=o;s.difficulty=1;s.training.choosePattern(1);s.training.leadMode=2;
        s.training.heavyHealth=100;s.training.aaHealth=0;g.reset(s);
        const auto& d=g.drill;const auto& t=g.traffic.targets.front();
        int hiding=0,atRest=0,recovered=0;double tilt=0.,shift=0.,held=0.;
        bool stop=false,hit=false;Vec3 old;
        for(int i=0;i<120*75&&!g.finished();++i){
            if(t.hp<60.)hit=true;
            auto c=exercise::track(g,!hit);
            if(hiding>120){
                stop|=d.groundPoint.x-d.pad.x>=17.;
                c.flight.throttle=stop?0.:1.;c.flight.brake=stop;
            }
            g.step(c);
            tilt=std::max(tilt,d.hullPitch/rad);
            if(d.phase==AttackRoute::Phase::Recover){
                if(!hiding)old=t.pos;
                if(hiding<120)held=std::max(held,flat(t.pos-old));
                ++hiding;
                if(stop&&d.coverAngle>80.){
                    ++recovered;shift=std::max(shift,flat(t.pos-old));
                }
                if(flat(t.vel)<.25)++atRest;
            }
            if(stop&&recovered>120*2)break;
        }
        std::cout<<"Moving AA: pitch "<<tilt<<" advance warning "<<d.anticipations<<" relocations "<<d.relocations
                 <<" hover shift "<<held<<" new cover "<<shift<<" safe "<<recovered*dt<<" still "<<atRest*dt<<std::endl;
        expect(tilt>10.&&hiding>120&&held>2.&&d.relocations&&d.anticipations&&shift>80.&&recovered>=120,"moving blind spot was not followed");
    }
    std::vector<Vec3> quiet;
    void pressuredHover(bool fire,int drive=0){
        // Fly into the blind area through normal damage and repair logic.
        // After it settles, drive up the ramp and try a short burst before
        // the changing shadow has moved out of the turret's reach again.
        auto s=o;s.difficulty=2;s.training.choosePattern(1);s.training.leadMode=2;
        s.training.heavyHealth=150;s.training.aaHealth=0;g.reset(s);
        const auto& d=g.drill;const auto& t=g.traffic.targets.front();
        bool retreat=false,brake=false;int held=0,shift=-1,first=-1,contact=-1,breakTick=-1,restored=-1;
        int before=0,bursts=0,breaks=0,still=0;
        double mean=0.,top=0.,drift=0.,turn=0.,low=90.;
        Vec3 position{},init{},incoming{};
        double afterQuarter=0.,afterHalf=0.,afterOne=0.,peak=0.;
        if(!fire)quiet.clear();
        for(int tick=0;tick<120*85&&!g.finished();++tick){
            retreat|=t.hp<90.;
            const bool trigger=fire&&shift>=0&&bursts<2;
            Command c=exercise::track(g,!retreat||trigger);
            if(shift>=0){
                const double x=d.groundPoint.x-d.pad.x;
                if(drive==1){
                    // Cross the crest under power, stop on the other side.
                    brake|=x>=84.;
                }else if(drive==2){
                    brake|=tick-shift>120*6?x<=5.:x>=17.;
                    if(tick-shift==120*6)brake=false;
                }else brake|=x>=17.;
                c.flight.throttle=brake?0.:(drive==2&&tick-shift>=120*6?-1.:1.);
                c.flight.brake=brake;
            }
            g.step(c);
            if(d.phase==AttackRoute::Phase::Recover&&shift<0){
                if(held==120*4)init=t.pos;
                if(held>=120*4){
                    mean+=flat(t.vel);top=std::max(top,flat(t.vel));
                    still+=flat(t.vel)<.5;
                    drift=std::max(drift,flat(t.pos-init));
                }
                if(++held>120*8){shift=tick;before=d.hitReactions;}
            }
            if(shift<0)continue;
            if(!fire)quiet.push_back(t.pos);
            peak=std::max(peak,t.vel.length());
            for(const auto& e:g.ord.events)if(!e.enemy){
                if(e.kind==EventKind::Launch)++bursts;
                if(e.kind==EventKind::Hit&&contact<0){
                    contact=tick;position=t.pos;incoming=t.vel;
                }
            }
            low=std::min(low,d.coverAngle);
            if(first<0&&d.anticipations)first=tick;
            if(contact>=0){
                if(size_t(tick-shift)<quiet.size()){
                    const auto change=flat(t.pos-quiet[size_t(tick-shift)]);
                    if(tick-contact==30)afterQuarter=change;
                    if(tick-contact==60)afterHalf=change;
                    if(tick-contact==120)afterOne=change;
                }
                if(d.manoeuvre==AttackRoute::Move::Counter){
                    if(breakTick<0)breakTick=tick;
                    ++breaks;
                }
                if(tick-contact<=120)turn=std::max(turn,flat(t.pos-position-incoming*((tick-contact)*dt)));
            }
            if(brake&&first>=0&&tick>first+120&&(drive!=2||tick-shift>120*9)&&d.phase==AttackRoute::Phase::Recover&&d.coverAngle>83.&&restored<0)restored=tick;
            if(restored>=0&&tick-restored>120*3)break;
        }
        std::cout<<"Ramp drill "<<drive<<" fire="<<fire<<" steady mean/peak "<<mean/std::max(1,held-480)<<"/"<<top
             <<" range "<<drift<<" still "<<still*dt<<" tilt alert "<<first-shift<<" lowest "<<low
             <<" shots "<<bursts<<" contact "<<contact<<" break "<<breakTick<<" choices "<<d.hitReactions-before
             <<" responding "<<breaks*dt<<" deflection1 "<<turn<<" restored "<<(restored-shift)*dt
             <<" vs quiet 250/500/1000 ms "<<afterQuarter<<"/"<<afterHalf<<"/"<<afterOne<<std::endl;
        expect(shift>0&&restored>shift&&first>0&&drift>4.&&drift<55.&&still<24&&top<25.&&peak<=61.001,
               "hover, warning, or recovery after AA drove over ramp");
        if(fire&&(o.legacy211?drive==1:contact>=0)){
            expect(contact>=0&&breakTick==contact+1&&breaks>=120&&d.hitReactions-before==1,
                   "failed to react to a real hit in one step");
            // In the live model a stick input first rotates the aircraft.
            // It cannot apply an immediate lateral acceleration to the hull.
            expect(o.legacy211?(afterQuarter>.18&&afterHalf>1.&&afterOne>4.):
                                (afterQuarter>.001&&afterHalf>.03&&afterOne>.4&&turn>3.),
                   "hit changed the manoeuvre label without changing the flight path");
        }else{
            if(!o.legacy211&&fire&&drive==1)expect(false,"slope failed to produce a real hit");
            expect(contact<0&&d.hitReactions==before,"false hit reaction");
        }
    }
    void range(){
        for(int i:{0,1,2}){
            auto op=o;op.course=Training::strike;op.setAircraft(i);g.reset(op);
            const auto& t=g.traffic.targets.front();
            double dist=flat(t.pos-g.jet.pos);
            expect(std::abs(dist-(i==0?1250.:820.))<.01,"strike run-in");
            expect(g.terrain.trace(g.jet.pos,t.pos)+.5>=(g.jet.pos-t.pos).length(),"obstructed opening");
        }
    }
    void cases(){
        range();cover(false);cover(true);movingRamp();for(int i:{0,1,2}){pressuredHover(false,i);pressuredHover(true,i);}
        for(int mode:{0,1})for(int driver:{0,1,2})for(int seed:{112,113})for(int level=0;level<3;++level)trial(level,mode,driver,seed);
        expect(log.good(),"write trace");
    }
    void run(){
        cases();
        expect(replayed>300000,"live aircraft replay coverage");
        std::cout<<"Live input replay "<<replayed<<" ticks, "<<misses<<"/"<<shots<<" passed the hull\n";
        o.legacy211=true;
        cases();
        std::cout<<"PASS "<<runs<<" cases, "<<shots<<" launches, "<<misses<<" past hull and expired\n";
    }
};
}
int main(int argc,char** argv){
    try{if(argc!=3)return 2;std::make_unique<Trial>(argv[1],argv[2])->run();}
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
