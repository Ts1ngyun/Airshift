// One combatant, one physical airframe, one pair of mounts. The pilot
// sees current position and velocity, never future input or replay data.
#include "Dogfight.h"
#include <algorithm>
#include <cmath>
namespace air {
namespace spar {
double flat(Vec3 a){return std::hypot(a.x,a.y);}
double bearing(Vec3 a){return std::atan2(a.y,a.x);}
double pitch(Vec3 a){return std::atan2(a.z,flat(a));}
double wrapped(double a){return std::atan2(std::sin(a),std::cos(a));}
double axis(double v){return clamp(v,-1.,1.);}
Vec3 facing(double a){return {std::cos(a),std::sin(a),0.};}
Vec3 intercept(const WeaponSpec& row,Vec3 delta,Vec3 velocity,double precision){
    if(row.lock>0.)return delta;
    double seconds=0.;
    for(int i=0;i<4;++i){
        const double r=(delta+velocity*seconds).length();
        seconds=Ordnance::flightTime(row,std::min(r,row.range));
        if(!std::isfinite(seconds))return delta;
    }
    auto path=delta+velocity*(seconds*precision);
    path.z+=Ordnance::dropAt(row,path.length());
    return path;
}
}
#include "CombatTurns.inl"
#include "RivalMind.inl"
#include "RivalHover.inl"
#include "RivalStores.inl"
#include "RotorMatch.inl"
#include "RivalAttack.inl"
#include "RivalSpace.inl"
void Dogfight::arm(const Options& opt,const Ordnance& own,const Target& t){
    if(t.hp<=0.||!own.loaded())return;
    if(source==t.id){
        // Options can be changed on the pause screen. Keep the live rack,
        // heat, rounds and independent timers when the rule set is unchanged.
        if(thinking&&!rack.empty()){
            skill=opt.difficulty;
            rack.front().configure(true,true,false,skill,100,100,100,opt.defense,opt.skillMap==-1,
                                   opt.fittedGuidance,true,false,false,opt.legacy211);
        }
        return;
    }
    *this=Dogfight{};
    source=t.id;style=opt.rivalStyle;skill=opt.difficulty;
    thinking=opt.course==3&&!opt.legacy212&&!opt.legacy211&&!opt.legacyFlight;
    enabled=thinking&&opt.enemyFire;
    window.enabled=thinking&&!opt.legacy213&&t.kind==Unit::Jet;
    duel.active=window.enabled&&!opt.legacy214&&!opt.legacy215&&opt.aircraft==int(Unit::Jet);
    direction=(opt.seed+t.id)%2?1.:-1.;
    if(t.kind==Unit::Jet){
        primary=Weapon::Cannon25;
        secondary=opt.rivalStore==0?Weapon::Rocket70:opt.rivalStore==1?Weapon::JetRadar:Weapon::JetAir;
    }else if(t.kind==Unit::Heavy){
        primary=Weapon::Vehicle;secondary=Weapon::AirMissile;
    }else{
        primary=Weapon::MG762;secondary=Weapon::Infantry;
    }
    selected=primary;
    rack.assign(1,own);
    auto& guns=rack.front();
    guns.mount(t.kind);
    guns.configure(true,true,false,skill,100,100,100,!thinking||opt.defense,thinking&&opt.skillMap==-1,
                   opt.fittedGuidance,true,false,false,opt.legacy211);
    guns.configureFeel({});
    guns.reset(opt.seed^(0x91fe70b1U+static_cast<unsigned>(source)));
    victim.resize(1);
}
void Dogfight::fly(const Terrain& land,const Options& opt,const Jet& player,Target& t){
    using namespace spar;
    if(rack.empty()||!player.loaded())return;
    if(!body.loaded()){
        body=player;
        body.cfg=JetConfig{};body.cfg.aircraft=int(t.kind);body.cfg.legacyCollective=opt.legacy213;
        body.cfg.legacyEnergy=opt.legacy214||opt.legacy213;
        body.cfg.scoutKeyRoll=100;body.cfg.fov=55.;
        body.reset(t.pos,t.rot,t.vel.length());
    }
    auto& guns=rack.front();
    const bool plane=t.kind==Unit::Jet, expert=style==2, gentle=style==0;
    const auto nose=body.rot.forward();
    const auto to=player.pos-body.pos;
    const double gap=to.length(),heading=body.viewHeading();
    const double bank=std::atan2(-body.rot.right().z,body.rot.up().z);
    const auto forward=facing(heading);
    const double closing=dot(body.vel-player.vel,to.unit());
    const double bearingError=wrapped(bearing(to)-heading);
    const double front=dot(nose,to.unit());
    const auto& alt=guns.spec(secondary);
    const auto& mag=guns.mag(secondary);
    const bool locking=alt.lock>0.;
    const bool radar=secondary==Weapon::JetRadar;
    const bool acquired=guns.lock>0.;
    const bool inArc=front>std::cos((locking?alt.lockAngle+2.:15.)*rad);
    const double reach=locking?alt.sourceReach():alt.range;
    age+=dt;cycle-=dt;cool-=dt;
    if(thinking){
        enabled=opt.enemyFire;observe(player);
        if(t.hp<guns.hp-1.e-7)plan.lastHit=age;
        if(window.enabled)watchMerge(player,land);
    }
    // Reserve one rack for each pass. A target crossing the nose can break
    // acquisition, and actually changing weapons cancels it as for a pilot.
    const bool ready=mag.rounds>0&&(mag.ready<=.06||(locking&&acquired));
    const bool look=gap<=reach&&gap>(locking?30.:45.)&&inArc;
    if(ready&&look&&(locking||cool<=0.)&&(!radar||gap>120.))selected=secondary;
    else selected=primary;
    if(thinking&&selected==secondary){
        const double sightTime=std::abs(cross(to,player.vel-body.vel).length())/std::max(1.,gap*gap);
        // Don't waste the only short crossing on a lock that cannot finish.
        if((locking&&(cool>0.||guns.flareLeft>0.||(!acquired&&
            (sightTime>.66||(closing>80.&&gap/std::max(1.,closing)<.88)))))||
           (radar&&gap<170.))selected=primary;
    }
    if(thinking)selectStore(player,land,t,opt);
    const auto& row=guns.spec(selected);
    const auto eye=body.camera();
    const auto muzzle=body.pos+eye.aimUp*.8;
    const double precision=skill==0?.76:skill==1?.94:1.;
    const auto correction=eye.aimOrigin-muzzle;
    const auto lateral=correction-eye.aimDir*dot(correction,eye.aimDir);
    aim=intercept(row,player.pos-muzzle,player.vel,precision);
    if(thinking&&!row.lock&&plane){
        const double lead=Ordnance::flightTime(row,std::min(gap,row.range))*precision;
        if(std::isfinite(lead))aim+=spar::curve(player.vel,plan.turnRate,std::min(1.45,lead))-player.vel*std::min(1.45,lead);
    }
    if(thinking&&!plane&&!row.lock&&player.vel.length()>44.)
        aim=spar::turningCue(row,player.pos-muzzle,player.vel,plan.turnRate,precision);
    if(!row.lock)aim-=lateral*(aim.length()/300.);
    const auto normal=aim.unit();

    // Commit to a pass before breaking, then fly back into the merge.
    // Do not turn around a point that just crossed the tail.
    const bool tactics=opt.course==3&&!opt.legacy211;
    if(!tactics&&extend<=0.&&cycle<=0.&&plane&&gap<154.&&closing>0.){
        ++passes;extend=gentle?3.8:expert?1.85:2.6;cycle=5.6;
        exit=forward;direction=dot(player.vel,body.rot.right())>0.?1.:-1.;
    }
    const auto ahead=body.pos+body.vel*3.8;
    const bool boundary=land.room(ahead)<365.&&dot(body.pos,body.vel)>0.;
    const double h=land.floor(body.pos.x,body.pos.y);
    double ridge=land.approachHeight(body.pos.x,body.pos.y);
    for(double t0:{.8,1.65,2.65,3.6}){
        const auto at=body.pos+body.vel*t0;
        ridge=std::max(ridge,land.approachHeight(at.x,at.y));
    }
    const double floor=ridge+(plane?94.:75.);
    const double ceiling=h+body.ceiling()-(plane?65.:48.);
    const bool rising=body.pos.z+body.vel.z*2.0<floor;
    const bool descending=body.pos.z+body.vel.z*1.8>ceiling;
    bool egress=extend>0.||boundary;
    const double spiral=gentle?0.:expert?1.:.61;
    Vec3 desired=normal;
    double yawError=bearingError;
    double demandPitch=pitch(desired)-pitch(eye.aimDir)+pitch(nose);
    if(boundary){
        desired=Vec3{-body.pos.x,-body.pos.y,0.}.unit();extend=0.;
    }else if(egress)desired=exit;
    else if(plane&&front<.45){
        // Lag pursuit for a crossing opponent. Keep the same turning
        // direction through the angular seam, then return to lead pursuit.
        desired=(to-player.vel*(expert?.8:1.65)).unit();
    }
    yawError=wrapped(bearing(desired)-heading);
    if(std::abs(yawError)>2.58)yawError=std::copysign(std::abs(yawError),direction);
    else if(std::abs(yawError)>.45)direction=yawError<0?-1.:1.;
    input={};
    auto& u=input;
    u.analogYaw=u.analogRoll=u.analogPitch=true;
    // All recovery is by stick and throttle. No clearance clamp, pose reset,
    // artificial vertical velocity or teleport at the end of a reversal.
    if(plane&&tactics){
        egress=manoeuvre(player,opt,normal,floor,ceiling,boundary,rising,descending,demandPitch);
        if(thinking){
            if(plan.match)rotorMatch(player,opt,t,floor,ceiling,boundary,rising,descending);
            else if(enabled||body.mode!=JetMode::Cruise)decide(player,opt,t,floor,ceiling,boundary,rising,descending);
            else{
                // A non-firing sparring pilot keeps the smooth join, Yo-Yo,
                // merge avoidance and recovery from manoeuvre(). A closed
                // trigger is not a failed pursuit requiring a snap reversal.
                plan.intent=boundary||rising||descending?Intent::Terrain:
                            leg==Leg::Offset?Intent::Join:Intent::Chase;
            }
        }
    }else if(plane){
        double wantBank=clamp(yawError*(expert?1.35:1.02),-1.08,1.08)*(gentle?.45:1.);
        const double r=std::abs(yawError);
        const bool aimPass=!egress&&front>.54;
        const double trail=(expert?67.:32.)*std::sin(age*.52)*smooth(.36,1.6,r);
        const double level=clamp(player.pos.z+trail,floor+38.,std::max(floor+38.,ceiling-16.));
        const double rejoin=clamp((level-body.pos.z)*.0026-body.vel.z*.005,-.34,.35);
        if(!aimPass)demandPitch=rejoin;
        else demandPitch=clamp(demandPitch,-.5,.52);
        if(egress){wantBank=boundary?wantBank:0.;demandPitch=clamp(rejoin+.125*spiral,-.24,.3);}
        if(rising||descending){
            wantBank*=.26;
            demandPitch=rising?.46:-.24;
        }
        const double pitchError=demandPitch-pitch(nose);
        const double rate=gentle?.78:expert?1.1:.96;
        const double turnDemand=clamp(1.9*yawError,-.8,.8);
        const double vertical=clamp(pitchError*2.3,-.73,.73);
        const double localPitch=vertical*std::cos(bank)+turnDemand*std::sin(bank);
        const double localYaw=turnDemand*std::cos(bank)-vertical*std::sin(bank);
        u.roll=axis((wantBank-bank)*1.52-body.rollRate*.34);
        u.pitch=axis(localPitch*1.49*rate-body.pitchRate*.56);
        u.yaw=axis(localYaw*2.68*rate-body.yawRate*.67);
        u.throttle=clamp((gap-395.)/540.-r*.19-(closing>75.?.28:0.),-.6,1.);
        u.boost=expert&&gap>1040.&&!egress&&front>.85&&body.heat<.87;
    }else{
        // A helicopter has to trade aim for translation. Break sideways,
        // nose down to close, pitch back to arrest the pass, then re-aim.
        const double distance=flat(to);
        const double lead=flat(body.vel)>1.?dot(body.vel,forward):0.;
        const double target=clamp(player.pos.z+25.+spiral*32.*std::sin(age*.45),floor+32.,std::max(floor+32.,ceiling-12.));
        const double height=target-body.pos.z;
        // The attack helicopter needs a closing leg after each firing
        // pass or it stalls permanently just outside air-to-air range.
        const bool heavy=t.kind==Unit::Heavy;
        const bool shootPod=thinking&&heavy&&selected==primary&&gap<row.range&&gap>75.&&
            front>.55&&guns.mag(primary).rounds&&(age-plan.lastCannon>1.9||std::fmod(age,4.3)<1.61);
        const bool approach=heavy&&!shootPod&&gap>alt.sourceReach()*.74&&
                         (gap>row.range*.94||std::fmod(age,8.)<6.05);
        const bool transit=boundary||approach||gap>row.range*.95||front<.58;
        const double speed=boundary?30.:heavy?clamp((distance-180.)*.205,-18.,tactics?64.:59.):clamp((distance-210.)*(tactics?.155:.115),-18.,tactics?62.:50.);
        double travel=heavy?clamp((lead-speed)*.028,-.85,.22):clamp((lead-speed)*.013,tactics?-.55:-.43,.24);
        const double strafe=std::sin(.55*age+direction)+.34*std::sin(1.15*age);
        double wantBank=clamp((tactics?.30:.18)*spiral*strafe-dot(body.vel,body.rot.right())*.008,-.40,.40);
        if(transit&&!shootPod)demandPitch=travel;
        else demandPitch=clamp(demandPitch,-.43,.43);
        if(distance<100.||rising||descending){
            demandPitch=clamp(lead*.01,-.21,.24);wantBank*=.4;
        }
        if(thinking&&!transit&&distance>100.&&!rising&&!descending&&front>.75){
            // Match the cue to the real sight, including camera roll and
            // relative bearing rate. Briefly level the rocket pod to fire.
            const double sweep=cross(to,player.vel-body.vel).z/std::max(1500.,distance*distance);
            yawError=wrapped(bearing(aim)-bearing(eye.aimDir))+clamp(.38*sweep,-.14,.14);
            if(heavy)wantBank*=.32;
        }
        const double pitchErr=demandPitch-pitch(nose);
        const double rate=t.kind==Unit::Scout?.7:1.;
        u.roll=axis((wantBank-bank)*1.35-body.rollRate*.34);
        u.pitch=axis(pitchErr*(t.kind==Unit::Scout?1.8:2.12)-body.pitchRate*.43);
        u.yaw=axis(yawError*rate*(gentle?.94:1.66)-body.yawRate*.42);
        u.throttle=axis(.013*height-.077*body.vel.z+.16*(1.-body.rot.up().z));
        if(rising)u.throttle=1.;
        else if(descending)u.throttle=-.55;
    }
    if(thinking&&!plane&&!boundary&&!rising&&!descending){
        // A rotorcraft sees a fast jet sweep from horizon to overhead
        // in one pass. Follow the motion of the cue, including while
        // outside the old +/-25 deg transit attitude. Stay inside the
        // player's axes and leave the shot itself on the actual sight.
        auto& a=plan;
        const Vec3 v=body.vel-player.vel;
        const double flatRange=flat(to);
        const double soon=dot(to,v)/std::max(1.,v.length2());
        const Vec3 miss=to-v*clamp(soon,0.,3.3);
        const double incoming=dot(player.rot.forward(),-to.unit());
        const bool rapid=player.vel.length()>44.;
        const bool follow=rapid&&gap<row.range&&gap>45.&&age>2.6;
        if(follow){
            const double look=clamp(gap/310.,.19,.65);
            const auto next=to+curve(player.vel,a.turnRate,look)-body.vel*look;
            const auto lead=turningCue(row,next,Quat::axis({0,0,1},a.turnRate*look).rotate(player.vel),a.turnRate,precision);
            const auto cue=lead-lateral*(lead.length()/300.);
            const double y=wrapped(bearing(cue)-bearing(eye.aimDir));
            const double vertical=pitch(cue)-pitch(eye.aimDir);
            const double pace=expert?1.1:gentle?.88:1.;
            const double c=std::cos(bank),s=std::sin(bank);
            const double k=flatRange<45.?.48:1.;
            const double turn=clamp(y*2.26*k,-1.25,1.25);
            const double pull=clamp(vertical*2.91,-1.12,1.12);
            u.yaw=axis((turn*c-pull*s)*pace-body.yawRate*.41);
            u.pitch=axis((pull*c+turn*s)*pace-body.pitchRate*.49);
            if(std::abs(pitch(nose))>.99&&u.pitch*pitch(nose)>0.)u.pitch=0.;
        }
        // Sidestep a fast nose-on pass. Hold one side until the merge.
        const bool fastPass=player.vel.length()>105.;
        const bool heavy=t.kind==Unit::Heavy;
        const double warningTime=fastPass?(heavy?3.30:2.45):3.05;
        if(age>a.avoidUntil+.36&&gap<455.&&closing>34.&&incoming>.70&&
           soon>0.&&soon<warningTime&&miss.length()<64.){
            a.avoidUntil=age+soon+.21;
            a.rise=body.pos.z<floor+155.?1.:body.pos.z>ceiling-170.?-1.:miss.z>0.?-1.:1.;
            a.hand=dot(miss,body.rot.right())>0.?-1.:1.;
        }
        if(age<a.avoidUntil&&closing>0.){
            const double roll=a.hand*(fastPass?1.5:1.03);
            u.roll=axis((roll-bank)*1.95-body.rollRate*.49);
            u.throttle=a.rise;
            if(gap<115.)u.pitch=axis((-pitch(nose)-.14)*2.-.5*body.pitchRate);
            // The heavy takes longer to sidestep. Arrest the drift on
            // a fast crossing. The lighter scout can keep sliding.
            if(fastPass&&heavy){
                if(soon<1.8)u.throttle=-a.rise;
                if(soon<1.12&&soon>.4)u.brake=true;
            }
        }else if(rapid){
            // Persist in the recovery until we can point at the target
            // without sitting under it at full back-stick and sinking.
            const double high=std::min(player.pos.z,ceiling-22.);
            const double deficit=high-body.pos.z;
            if(!a.withdraw&&(deficit>93.||body.pos.z<floor+82.)&&
               (a.quiet>1.25||body.vel.z< -9.))a.withdraw=true;
            if(a.withdraw&&deficit<27.&&body.pos.z>floor+112.)a.withdraw=false;
            if(a.withdraw){
                u.throttle=1.;
                u.roll=axis(-bank*1.8-body.rollRate*.43);
                u.pitch=axis((.015-pitch(nose))*2.3-body.pitchRate*.48);
                if(body.vel.z< -6.&&std::abs(pitch(nose))>.21)u.brake=true;
            }
        }
    }

    if(thinking&&t.kind==Unit::Heavy&&!body.cfg.legacyCollective&&
       age>plan.avoidUntil&&!rising&&!u.brake){
        // With independent PC input, S is strongest while already climbing.
        // Ease off W before the top of a normal intercept and bleed off
        // vertical speed before asking for a descent. A sidestep still gets
        // full collective. This only selects pilot inputs, not body speeds.
        const double climb=body.vel.z;
        if(plan.withdraw){
            const double room=std::min(player.pos.z,ceiling-22.)-body.pos.z;
            const double excess=climb*1.68+12.-room;
            u.throttle=std::min(u.throttle,1.-smooth(0.,30.,excess));
        }
        if(climb>0.)u.throttle=std::max(u.throttle,-mix(.64,.15,smooth(2.,21.,climb)));
    }
    if(thinking&&enabled&&plane&&!plan.match&&body.mode==JetMode::Cruise&&!rising&&!descending&&!u.mode){
        if(boundary){
            // A gentle return to the interior cannot outrank an imminent
            // collision. Keep the inward turn but leave the common height.
            const auto dv=body.vel-player.vel;
            const double near=dot(to,dv)/std::max(1.,dv.length2());
            if(near>0.&&near<1.5&&(to-dv*near).length()<55.){
                const double away=body.pos.z<floor+190.?1.:body.pos.z>ceiling-185.?-1.:to.z<0.?1.:-1.;
                pilotAim(wrapped(bearing(-body.pos)-heading),away*.72,0.,1.12);
                u.boost=false;
            }
        }else if(breakAway(player,floor,ceiling))egress=true;
    }
    if(opt.course==4){
        // The coach flies a repeatable pass, using the same pilot axes.
        u={};u.analogPitch=u.analogRoll=u.analogYaw=true;
        u.throttle=opt.lesson==13?.95:opt.lesson==14?.1:-.45;
        const double turn=opt.lesson==11||opt.lesson==12?.45:0.;
        u.yaw=turn;
        u.roll=axis((turn*.75-bank)*1.35-body.rollRate*.34);
        u.pitch=axis(-pitch(nose)*1.8-.52*body.pitchRate+turn*.21);
    }
    extend=std::max(0.,extend-dt);
    const auto previous=body.pos;
    const auto orientation=body.rot;
    const double blend=body.blend;
    const auto floorAt=[&](double x,double y){return land.below(x,y,body.pos.z+.01);};
    FlightSurface world{land.extentX,land.extentY,floorAt,[&](Vec3 p){return land.insideBuilding(p,1.65);},age<1.25};
    world.contact=[&](double rate){contact.resolve(body,land,previous,orientation,blend,0.,rate,world.protectedSpawn);};
    body.step(u,previous.z-floorAt(previous.x,previous.y),world);
    if(thinking){
        if(body.boost)review.boost+=dt;
        if(plane&&body.mode==JetMode::Hover)review.hover+=dt;
        if(review.first>=0.)review.pause=std::max(review.pause,age-lastBurst);
    }
    t.pos=body.pos;t.vel=body.vel;t.rot=body.rot;
    if(body.crashed)t.hp=0.;
    else if(contact.event)t.hp=std::max(0.,t.hp-contact.event.damage);
    // A firing solution can request a trigger, never a barrel rotation.
    const double cone=row.lock?row.lockAngle:row.terminal?4.6:clamp(1.0+410./std::max(30.,gap),1.05,4.);
    shoot=!egress&&dot(body.camera().aimDir,normal)>std::cos(cone*rad)&&
          dot(body.rot.forward(),to)>0.&&gap<row.range&&gap>14.&&age>.5;
    if(thinking)shoot=takeShot(boundary||rising||descending,normal,to,row);
}
void Dogfight::fire(Ordnance& host,const TerrainQuery& land,Target& t,const CombatInput& in,bool active){
    if(!body.loaded()||rack.empty()||t.id!=source)return;
    auto& guns=rack.front();
    auto& p=victim.front();
    p.hasPrior=p.id>0;p.priorPos=p.pos;p.priorRot=p.rot;
    p.id=1;p.kind=in.craft;p.pos=in.pos;p.rot=in.rot;p.vel=in.vel;p.useHull=true;p.unlimited=true;p.hp=100.;
    CombatInput trigger;
    trigger.pos=body.pos;trigger.rot=body.rot;trigger.vel=body.vel;
    trigger.craft=t.kind;trigger.weapon=selected;
    const auto eye=body.camera();
    trigger.customAim=true;trigger.muzzle=body.pos+eye.aimUp*.8;
    trigger.aimOrigin=eye.aimOrigin;trigger.aimDir=eye.aimDir;
    const auto& row=guns.spec(selected);
    if(thinking){trigger.mapRule=in.mapRule;skills(host,t,trigger);}
    const bool can=active&&t.hp>0.&&host.hp>0.&&host.time>=(thinking&&!row.lock&&!row.terminal?1.25:5.)&&
         (!row.lock||(!in.protectedStart&&host.flareLeft<=0.))&&
         dot(in.pos-body.pos,body.rot.forward())>0.;
    trigger.rear=!can;
    const auto ray=in.pos-trigger.muzzle;
    const bool clear=!land.trace||land.trace(trigger.muzzle,in.pos)>=ray.length()-.01;
    trigger.fire=can&&clear&&shoot;
    guns.step(trigger,victim,land);
    if(thinking&&selected==secondary&&row.lock&&guns.lock==0.){
        // A failed acquisition needn't consume the whole crossing.
        if(age-plan.passStart>.36)plan.ignoreUntil=age+.82;
    }else if(thinking)plan.passStart=age;
    if(thinking&&t.hp>0.){
        record(host,t);
        const auto& mag=guns.mag(primary);
        review.heat=std::max(review.heat,mag.heat);
        review.overheated|=mag.hot;
    }
    for(const auto& event:guns.events){
        if(event.kind!=EventKind::Launch||event.enemy)continue;
        if(thinking){
            if(age-lastBurst>.32||plan.bursts==0)++plan.bursts;
            if(review.first<0.)review.first=age;
            if(review.last!=Weapon::None&&review.last!=event.weapon)++review.swaps;
            review.last=event.weapon;
            if(event.weapon==primary)++review.primaryShots;
            else ++review.secondaryShots;
            burstFired(input,row);
        }
        lastBurst=age;
        if(!thinking&&selected==secondary&&!row.lock)cool=row.terminal?3.8:1.4;
    }
    host.acceptRival(guns,t.id,in.craft,t.pos,selected);
}
} // namespace air
