// One primary and exactly one secondary. Leave room for the NEXT shot.
// Switching selects the live mount and its own reload/cooling clock.
void Dogfight::coolGun(){
    auto& a=plan;
    auto& g=rack.front();const auto& m=g.mag(primary);const auto& w=g.spec(primary);
    if(!w.heat)return;
    const double ceiling=style==2?.79:style==1?.84:.89;
    if(m.hot||m.heat+w.heat>ceiling){
        a.cooling=true;
        a.burstUntil=0.;
    }else if(m.heat<(style==2?.32:.39))a.cooling=false;
}
void Dogfight::selectStore(const Jet& p,const Terrain& land,const Target& t,const Options&){
    using namespace spar;
    auto& a=plan;auto& g=rack.front();
    coolGun();
    const Vec3 d=p.pos-body.pos;
    const double gap=d.length(),face=dot(d.unit(),body.rot.forward());
    const double aspect=dot(p.rot.forward(),-d.unit());
    const auto& x=g.spec(secondary);const auto& m=g.mag(secondary);
    const bool armed=m.rounds>0&&g.flareLeft<=0.;
    const bool ready=m.ready<=dt+1.e-7;
    const bool straight=face>std::cos(rad*(x.lock?x.lockAngle+2.:17.));
    const bool canLock=armed&&gap<=x.sourceReach()&&straight&&gap>44.;
    a.match=t.kind==Unit::Jet&&p.cfg.aircraft!=0;
    if(a.match){
        // Watch the other hull, not its pilot's inputs, selected weapon or camera.
        if(age>=a.watch){
            a.watch=age+(style==2?.085:style==1?.15:.24);
            a.sighted=land.trace(body.pos,p.pos)>=gap-.001;
            const bool alert=a.sighted&&aspect>std::cos((22.+7.*style+4.*skill)*rad);
            if(alert||age-a.lastThreat<.92||age-a.lastHit<.7)a.seenAt=age;
            a.watching=age-a.seenAt<.56;
            if(a.watching)a.safeSince=age;
            if(a.watching&&gap<805.)a.lastDanger=age;
        }
        selected=primary;
        // Prepare at 500 m, get an actual 450 m lock, keep the same mount
        // through shot two. A radar shot never acquires before launch.
        const bool commit=a.intent==Intent::Rush||a.intent==Intent::Dive;
        if(commit&&straight&&gap>75.&&a.sighted&&m.rounds>0){
            if(x.lock&&canLock&&age>a.ignoreUntil&&(ready||g.lock>0.||a.salvo))selected=secondary;
            else if(x.terminal&&gap<=std::min(500.,x.sourceReach())&&(ready||a.salvo))selected=secondary;
            else if(secondary==Weapon::Rocket70&&gap<x.range&&a.salvo<4)selected=secondary;
        }
        return;
    }
    if(t.kind==Unit::Heavy){
        // Always give the rocket pod a firing pass before trying to build
        // an IR lock. Do not sit on a lock timer during countermeasures.
        selected=primary;
        const bool canSpare=age-a.lastCannon<2.8||g.mag(primary).rounds==0;
        const bool time=age-a.lastLaunch>1.5&&age>a.ignoreUntil;
        if(canLock&&(g.lock>0.||(ready&&time&&canSpare)))selected=secondary;
        return;
    }
    if(t.kind==Unit::Scout){
        // A short rocket ripple, a real gun burst, then another ripple.
        // Delay a switch when no rocket can leave the rack.
        selected=primary;
        const bool close=gap<=x.range&&gap>38.&&face>.88;
        const bool ripple=a.rocketBurst==1&&age-a.lastLaunch<.85;
        const bool next=age-a.lastLaunch>(a.cooling?.55:1.28)&&
                        (age-a.lastCannon<1.5||a.cooling||age-a.lastLaunch>3.3);
        if(close&&m.rounds&&(ripple||(ready&&next)))selected=secondary;
        return;
    }
    if(duel.active&&secondary==Weapon::Rocket70&&selected==secondary&&!a.cooling&&
       (age-a.lastCannon>1.65||age<a.burstUntil||face<.987)&&
       !(a.rocketBurst>0&&a.rocketBurst<3&&age-a.lastLaunch<.52)){
        // A turning target can stay in the rocket search cone forever
        // without crossing the slow rocket sight. Take the gun pass first.
        selected=primary;
    }
    if(selected==secondary&&x.lock){
        // Don't discard the only gun crossing while waiting on the seeker.
        const double passTime=dot(body.vel-p.vel,d.unit());
        if(age<a.ignoreUntil||(!g.lock&&(gap<202.||gap<std::max(0.,passTime)*(x.lockTime+.22))))
            selected=primary;
    }
    if(secondary==Weapon::Rocket70&&gap<x.range&&straight&&m.rounds&&
       a.rocketBurst>0&&a.rocketBurst<3&&age-a.lastLaunch<.52)selected=secondary;
}
void Dogfight::burstFired(const JetInput&,const WeaponSpec& row){
    auto& a=plan;
    if(selected==primary){
        a.lastCannon=age;
        if(a.intent==Intent::Standoff&&body.mode==JetMode::Hover)++a.longShots;
        if(a.intent==Intent::Dive&&body.mode==JetMode::Hover)++a.topShots;
        return;
    }
    const double spacing=age-a.lastLaunch;
    a.lastLaunch=age;
    if(row.lock||row.terminal){
        if(spacing<=row.interval+dt*2.)++a.pairs;
        if(a.match)++a.salvo;
        else cool=row.lock?1.04:3.8;
    }else{
        if(a.match)++a.salvo;
        a.rocketBurst=spacing<row.interval+.34?a.rocketBurst+1:1;
        cool=1.32;
    }
}
