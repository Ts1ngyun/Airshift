// Game pilot for Airshift 0.2.12. Reads current motion, never next-tick
// input, random outcomes, future positions, or the player's key bindings.
namespace spar {
Vec3 curve(Vec3 v,double omega,double seconds){
    if(std::abs(omega)<.018)return v*seconds;
    const double a=omega*seconds,u=std::sin(a)/omega,w=(1.-std::cos(a))/omega;
    return {u*v.x-w*v.y,w*v.x+u*v.y,v.z*seconds};
}
// Short forecast from the *observed* motion. A fast target can change
// its heading significantly during the rocket's travel time.
Vec3 turningCue(const WeaponSpec& w,Vec3 offset,Vec3 v,double rate,double skill){
    if(w.lock>0.)return offset;
    auto result=offset;
    for(int i=0;i<4;++i){
        const double lead=Ordnance::flightTime(w,std::min(result.length(),w.range));
        if(!std::isfinite(lead))return offset;
        result=offset+curve(v,rate,std::min(1.7,lead*skill));
    }
    result.z+=Ordnance::dropAt(w,result.length());
    return result;
}
}
const char* Dogfight::intention()const{
    if(body.crashed)return "坠毁";
    if(body.cfg.aircraft!=0){
        if(age<plan.avoidUntil)return "侧移避让";
        if(plan.withdraw)return "改平补高";
        if(plan.cooling&&selected==primary)return "收火散热";
        if(selected==secondary&&secondary==Weapon::AirMissile)return "空空索敌";
        return shoot?"跟瞄开火":"调整射角";
    }
    if(age<defence.until&&plan.intent==Intent::Reverse)
        return defence.crossing?"错位反咬":body.boost?"加力破尾":"变向破尾";
    switch(plan.intent){
        case Intent::Join:return "侧向切入";
        case Intent::Cut:return "抢内圈";
        case Intent::Reverse:return "急转反咬";
        case Intent::Separate:return "拉开再进";
        case Intent::Brake:return "减速转悬停";
        case Intent::Hover:return "悬停截击";
        case Intent::Escape:return body.mode==JetMode::Cruise?(body.boost?"加力脱离":"拉开间距"):"恢复巡航";
        case Intent::Terrain:return "避障";
        case Intent::Standoff:return "外圈控距";
        case Intent::Climb:return "爬升换位";
        case Intent::Dive:return "悬停攻顶";
        case Intent::Rush:return "侧向突入";
        case Intent::Sidestep:return "交错避碰";
        default:break;
    }
    if(leg==Leg::HighYo)return "高 Yo-Yo";
    if(leg==Leg::LowYo)return "低 Yo-Yo";
    if(leg==Leg::Slice)return "切圈";
    if(leg==Leg::Break)return "脱离";
    return "追击";
}
void Dogfight::observe(const Jet& other){
    using namespace spar;
    auto& a=plan;
    const double track=bearing(other.vel);
    if(a.spotted&&flat(other.vel)>20.){
        const auto rate=clamp(wrapped(track-a.oldTrack)/dt,-1.12,1.12);
        a.turnRate+=(rate-a.turnRate)*(1.-std::exp(-dt*4.));
    }else a.turnRate=0.;
    a.spotted=true;a.oldTrack=track;
    a.quiet=age-lastBurst;
}
void Dogfight::skills(Ordnance& host,Target& t,CombatInput& u){
    auto& a=plan;auto& g=rack.front();
    if(t.hp<=0.)return;
    const bool hit=t.hp<g.hp-1.e-7;
    if(hit)a.lastHit=age;
    g.syncHull(t.hp);
    // Only an acquired, inbound missile is actionable. Radar in search,
    // free rockets, a silent wire and a plain lock do not spend a flare.
    bool incoming=false;
    for(const auto& s:host.shots)if(!s.enemy&&!s.replica&&s.target==source&&!s.passed&&!s.diverted&&
        (s.weapon==Weapon::JetAir||s.weapon==Weapon::AirMissile||(s.captured&&s.weapon==Weapon::JetRadar))){
        if(dot(t.pos-s.pos,s.dir)>0.)incoming=true;
    }
    if(incoming){
        if(a.tracking<=0.)a.flareDelay=style==2?.115:style==1?.21:.36;
        a.tracking+=dt;a.lastThreat=age;
        u.flare=a.tracking>=a.flareDelay&&g.flareCool<=0.&&g.flareLeft<=0.;
    }else a.tracking=0.;
    const double missing=g.maxHealth-t.hp;
    const double calm=age-a.lastHit;
    const bool safe=age-a.lastDanger>.55&&calm>.45;
    u.repair=!hit&&g.repairCool<=0.&&g.repairLeft<=0.&&
             ((missing>=23.&&safe)||(t.hp<34.&&calm>.35)||(missing>=12.&&calm>4.5));
}
void Dogfight::record(Ordnance& host,Target& t){
    auto& g=rack.front();
    if(t.hp<=0.)return;
    t.hp=g.hp;t.flareTime=g.flareLeft;
    for(auto event:g.events){
        if(event.kind==EventKind::Flare){
            host.decoyTarget(t.id);++plan.flares;
        }else if(event.kind==EventKind::Repair)++plan.repairs;
        else continue;
        event.source=t.id;event.enemy=true;event.time=host.time;
        event.sourceVel=body.vel;event.sourceRot=body.rot;
        host.events.push_back(event);
    }
}
bool Dogfight::takeShot(bool danger,Vec3 normal,Vec3 to,const WeaponSpec& row){
    auto& a=plan;
    const double d=to.length();
    if(danger||!enabled||d<15.||d>=row.range||age<.58||dot(body.rot.forward(),to)<=0.)return false;
    const bool gun=row.heat>0;
    const double angle=std::acos(clamp(dot(body.camera().aimDir,normal),-1.,1.))/rad;
    if(row.lock)return angle<=row.lockAngle;
    if(row.terminal)return angle<5.4;
    if(!gun)return angle<clamp(2.3+445./d,2.6,6.6);
    // Start early on a crossing and follow it through the sight. A burst
    // only permits pressing fire. The live muzzle, heat and spread are unchanged.
    auto& mag=rack.front().mag(selected);
    const double reach=clamp((style==2?2.6:3.35)+745./d,3.4,8.6);
    const bool fine=angle<reach*.56;
    // Only the jet can take a short crossing shot in a prolonged
    // turn. It must be visible, in front, inside the usual gun
    // range and within a bounded angular AND apparent lateral window.
    // Keep the existing heat check and never steer a round after firing.
    const bool opening=a.quiet>12.0&&age>=a.burstRest;
    if(window.enabled&&window.visible&&selected==primary&&body.mode==JetMode::Cruise&&
       (opening||age<snapshotUntil)&&age-a.lastThreat>.6&&d>58.0&&angle>reach&&
       angle<17.0&&angle*rad*d<34.0&&!a.cooling&&!mag.hot&&mag.heat<0.47&&
       mag.heat+row.heat<.78){
        if(opening){
            snapshotUntil=a.burstUntil=age+0.12;
            a.burstRest=a.burstUntil+.26;
        }
        return true;
    }
    if(a.cooling||mag.heat+row.heat>=1.-1.e-9||mag.hot||(!fine&&mag.heat>.82)||angle>reach+1.0)return false;
    if(age>=a.burstUntil){
        if((age<a.burstRest&&!fine)||angle>reach)return false;
        const double length=fine?.68:.29;
        a.burstUntil=age+length;
        a.burstRest=a.burstUntil+(mag.heat>.55?.48:.16);
    }
    return true;
}
void Dogfight::decide(const Jet& p,const Options&,const Target& t,double lower,double upper,
                      bool boundary,bool rising,bool descending){
    using namespace spar;
    auto& a=plan;auto& u=input;
    const bool expert=style==2,gentle=style==0;
    const Vec3 d=p.pos-body.pos,los=d.unit(),nose=body.rot.forward(),enemy=p.rot.forward();
    const double gap=d.length(),ahead=dot(los,nose),aspect=dot(-los,enemy);
    const double bank=std::atan2(-body.rot.right().z,body.rot.up().z),heading=body.viewHeading();
    const double closing=dot(los,body.vel-p.vel),off=wrapped(bearing(d)-heading);
    const double angle=std::acos(clamp(dot(body.camera().aimDir,aim.unit()),-1.,1.));
    const bool fast=flat(p.vel)>43.,turning=std::abs(a.turnRate)>.108;
    const double hurt=age-a.lastHit,wait=expert?.105:gentle?.24:.16;
    const bool threatened=(aspect>.78&&gap<645.)||age-a.lastThreat<1.7||hurt<1.1;
    if(threatened)a.lastDanger=age;
    const bool danger=boundary||rising||descending;
    const auto change=[&](Intent next){
        if(a.intent==next)return;
        a.intent=next;a.since=age;a.startHeight=body.pos.z;
        a.hand=std::abs(off)>.11?std::copysign(1.,off):direction;
        a.rise=body.pos.z>lower+180.&&(body.pos.z>upper-170.||p.pos.z>=body.pos.z)?-1.:1.;
        if(next==Intent::Brake){++a.brakes;a.lastHover=age;a.withdraw=false;}
        if(next==Intent::Escape)++a.escapes;
        if(next==Intent::Cut||next==Intent::Reverse||next==Intent::Separate){
            ++a.breaks;a.lastChange=age;
        }
    };
    // A short brake is only considered outside the other pilot's view.
    // Check closing traffic through the entire conversion and cooldown,
    // using just a smoothed observation of this aircraft's present turn.
    auto canStop=[&](){
        if(window.enabled){
            if(danger||!fast||gentle||body.pos.z<lower+125.||body.pos.z>upper-62.||
               std::abs(bank)>1.34||std::abs(nose.z)>.48||p.pos.z-body.pos.z>175.)return false;
            return canConvert(p,t,HoverUse::Intercept);
        }
        // Version 11 replays retain the old decision boundary.
        if(gentle||danger||!fast||hurt<3.3||t.hp<43.||age-a.lastThreat<5.||
           body.cool>dt||body.mode!=JetMode::Cruise||age-a.lastHover<24.||
           gap<185.||gap>685.||aspect>-.11||ahead<-.15||ahead>.985||
           body.pos.z<lower+125.||body.pos.z>upper-62.||std::abs(bank)>1.49||
           std::abs(nose.z)>.5||p.pos.z-body.pos.z>190.||closing>125.)return false;
        for(double seconds:{.85,1.75,2.85}){
            auto after=d+curve(p.vel,a.turnRate,seconds)-body.vel*std::min(.68,seconds*.67);
            const auto f=Quat::axis({0.,0.,1.},a.turnRate*seconds).rotate(enemy);
            if(after.length()<135.||dot(-after.unit(),f)>.66||std::abs(pitch(after))>.5)return false;
            const double sweep=std::abs(cross(after,f).z)*flat(p.vel)/std::max(1.,flat(after)*flat(after));
            if(sweep>.62)return false;
        }
        return true;
    };
    const double elapsed=age-a.since;
    if(body.mode==JetMode::Entering||body.mode==JetMode::Hover){
        if(body.mode==JetMode::Hover&&a.intent!=Intent::Hover)change(Intent::Hover);
        const bool bail=threatened||danger||abandonHover(p,HoverUse::Intercept)||gap<132.||gap>855.||aspect>.48||ahead<-.42||
                        (a.intent==Intent::Hover&&age-a.since>(expert?3.7:4.3));
        a.withdraw|=bail;
        u={};u.analogPitch=u.analogYaw=u.analogRoll=true;
        u.mode=body.mode==JetMode::Hover&&body.cool<=dt+1.e-8&&a.withdraw;
        const double rate=cross(d,p.vel-body.vel).z/std::max(2500.,flat(d)*flat(d));
        const double y=wrapped(bearing(aim)-bearing(body.camera().aimDir))+clamp(rate*.48,-.3,.3);
        double elev=clamp(pitch(aim)+pitch(nose)-pitch(body.camera().aimDir),-.56,.52);
        const double roll=((bail||(window.enabled&&a.withdraw))?.45:.055)*a.hand;
        u.roll=axis(1.8*(roll-bank)-.41*body.rollRate);
        u.brake=body.mode==JetMode::Entering&&body.blend<.70&&!danger&&!(window.enabled&&a.withdraw);
        u.throttle=axis(.16+.016*(a.startHeight-body.pos.z)-.084*body.vel.z);
        if(rising){u.throttle=1.;elev=.29;}
        if(descending)u.throttle=-.51;
        u.yaw=axis(y*2.7-.43*body.yawRate);
        u.pitch=axis((elev-pitch(nose))*2.7-.56*body.pitchRate+.42*std::sin(bank)*u.yaw);
        if(u.mode)change(Intent::Escape);
        return;
    }
    if(body.mode==JetMode::Leaving){
        change(Intent::Escape);
        u.throttle=1.;u.boost=!body.hot&&body.heat<.88;
        u.pitch=axis(2.6*((rising?.42:descending?-.27:.116)-pitch(nose))-.5*body.pitchRate);
        u.roll=axis(-bank*1.7-body.rollRate*.51);
        u.yaw=axis(off*.78-.55*body.yawRate);
        return;
    }
    if(danger){change(Intent::Terrain);return;}
    if(a.intent==Intent::Terrain||a.intent==Intent::Escape)change(Intent::Chase);
    if(age<3.)return;
    if(a.intent==Intent::Sidestep||a.intent==Intent::Separate||a.resist)return;
    if(age>=a.nextCheck){
        a.nextCheck=age+wait;
        const bool pressing=a.intent==Intent::Reverse||a.intent==Intent::Cut||a.intent==Intent::Separate;
        const bool reengage=angle<.155&&gap>105.&&gap<850.;
        if(pressing&&(reengage||elapsed>(a.intent==Intent::Separate?2.1:4.35)))change(Intent::Chase);
        if(age>9.&&a.quiet>(window.enabled?9.8:expert?6.8:7.5)&&canStop()){
            change(Intent::Brake);u.mode=true;u.boost=false;u.brake=true;return;
        }
        if(a.intent==Intent::Join)change(Intent::Chase);
        if(!pressing&&!reengage&&age-a.lastChange>4.7&&fast){
            const bool stalled=a.quiet>(expert?4.8:6.3)&&gap<980.;
            if(ahead<-.24&&aspect>.51&&gap<437.&&!gentle)change(Intent::Reverse);
            else if(stalled&&turning&&gap<790.)change(Intent::Cut);
            else if(stalled&&ahead<.3&&gap<450.)change(Intent::Reverse);
            else if(stalled&&gap>500.&&age>9.)change(Intent::Cut);
        }
    }
    if(!fast)return;
    const bool tight=a.intent==Intent::Reverse||a.intent==Intent::Cut;
    const bool track=angle<.47&&gap>78.&&ahead>.63&&!threatened;
    if(!tight&&!track)return;
    // Change the radius by using the player's throttle, not the position.
    // A turn direction is held across the +/-180 degree seam.
    auto wanted=aim;
    if(tight&&!track){
        const auto future=curve(p.vel,a.turnRate,clamp(gap/155.,.54,2.45));
        wanted=d+future;
        const double lift=a.rise*(a.intent==Intent::Reverse?83.:36.)*(1.-smooth(1.1,3.3,age-a.since));
        wanted.z=clamp(p.pos.z+lift,lower+48.,upper-30.)-body.pos.z;
    }
    const auto liveSight=body.camera().aimDir;
    double y=wrapped(bearing(wanted)-(track?bearing(liveSight):heading));
    if(std::abs(y)>2.25&&tight)y=std::copysign(std::abs(y),a.hand);
    const double lineRate=cross(d,p.vel-body.vel).z/std::max(1200.,flat(d)*flat(d));
    const double turn=clamp(y+(track?clamp(lineRate*.47,-.24,.24):0.),-1.5,1.5);
    double z=clamp(pitch(wanted)+(track?pitch(nose)-pitch(liveSight):0.),-.48,.51);
    if(!track)z=clamp(z,-.34,.39);
    const double bankLimit=gentle?.84:expert?1.42:1.30;
    const double lean=clamp(turn*1.94,-bankLimit,bankLimit);
    const double v=clamp((z-pitch(nose))*2.6,-.86,.86);
    const double r=clamp(turn*(track?2.76:2.2),-1.,1.);
    u.roll=axis(1.86*wrapped(lean-bank)-body.rollRate*.39);
    u.pitch=axis(1.71*(v*std::cos(bank)+r*std::sin(bank))-.48*body.pitchRate);
    u.yaw=axis(2.72*(r*std::cos(bank)-v*std::sin(bank))-.54*body.yawRate);
    if(tight&&!track&&gap<440.){
        u.throttle=a.intent==Intent::Reverse?.25:.43;
        u.boost=false;
    }else if(gap>275.&&closing<28.){
        u.throttle=1.;
    }
}
