// Flight decisions only. No writes to the aircraft, velocity or weapon ray.
// A single stick controller flies every leg. Only the demanded sight line,
// turn plane and power schedule change when a new opportunity develops.
bool Dogfight::manoeuvre(const Jet& p,const Options& opt,Vec3 solution,double lower,double upper,
                         bool boundary,bool rising,bool descending,double sightPitch){
    using namespace spar;
    const bool expert=style==2,gentle=style==0;
    const auto delta=p.pos-body.pos;
    const auto velocity=body.vel-p.vel;
    const auto nose=body.rot.forward();
    const double distance=delta.length(),speed=body.vel.length();
    const double heading=body.viewHeading(),roll=std::atan2(-body.rot.right().z,body.rot.up().z);
    const double ahead=dot(nose,delta.unit()),closing=dot(velocity,delta.unit());
    const double targetAspect=dot(p.rot.forward(),-delta.unit());
    const double crossing=std::abs(dot(p.vel,body.rot.right()));
    const double until=dot(delta,velocity)/std::max(1.,velocity.length2());
    const double miss=(delta-velocity*std::max(0.,until)).length();
    const auto right=facing(heading+pi*.5);
    const double off=wrapped(bearing(delta)-heading);
    const bool conflict=until>0.&&until<1.35&&miss<48.;
    const bool merge=distance<(gentle?148.:expert?192.:172.)&&closing>19.;
    const bool roomUp=body.pos.z<upper-122.,roomDown=body.pos.z>lower+148.;
    const bool vertical=leg==Leg::HighYo||leg==Leg::LowYo;
    const auto choose=[&](Leg next){
        leg=next;legAge=0.;reference=body.pos.z;
        if(next==Leg::HighYo)++highTurns;
        if(next==Leg::LowYo)++lowTurns;
        if(next==Leg::Slice)++cuts;
    };
    if(age<dt*1.5){
        side=dot(p.rot.right(),-delta)>=0.?1.:-1.;
        reference=body.pos.z;
    }
    legAge+=dt;
    if(leg==Leg::Offset&&(age>3.2||distance<955.))choose(Leg::Pursuit);
    if(boundary||rising||descending){
        if(leg!=Leg::Recover)choose(Leg::Recover);
    }else if(leg==Leg::Recover&&legAge>.9)choose(Leg::Pursuit);
    else if(vertical||leg==Leg::Break||leg==Leg::Slice){
        const bool returning=legAge>(expert?2.3:2.75)&&ahead>.52&&distance>280.;
        if(legAge>(leg==Leg::Break?2.4:leg==Leg::Slice?3.15:4.35)||returning)
            choose(Leg::Pursuit);
    }else if(leg==Leg::Pursuit&&age-lastBreak>4.95&&
       (conflict||merge||(expert&&distance<370.&&closing>102.&&targetAspect>.45))){
        ++passes;lastBreak=age;
        const double crossVel=dot(p.vel,right);
        if(std::abs(crossVel)>9.)direction=crossVel>=0.?1.:-1.;
        else direction=std::abs(off)>.14?std::copysign(1.,off):side;
        side=-side;exit=facing(heading+direction*(gentle?.49:.88));
        // At excessive closure go above the opponent's turn plane. With
        // opening range/low energy cut below it and accelerate back up.
        const bool high=roomUp&&(speed>86.||closing>106.)&&(highTurns<=lowTurns||!roomDown);
        if(gentle)choose(Leg::Break);
        else if(high)choose(Leg::HighYo);
        else if(roomDown&&lowTurns<=highTurns)choose(Leg::LowYo);
        else choose(Leg::Slice);
    }else if(!gentle&&leg==Leg::Pursuit&&age-lastBreak>7.6&&age>5.&&distance<1020.&&
             (ahead<.25||(crossing>46.&&ahead<.72)||closing< -18.||
              (age-lastBurst>6.4&&distance<390.&&targetAspect<-.4&&p.vel.length()>52.))){
        lastBreak=age;
        direction=std::copysign(1.,off);
        exit=facing(heading+direction*.78);
        if(roomDown&&(closing<0.||speed<85.||highTurns>lowTurns))choose(Leg::LowYo);
        else if(roomUp&&closing>32.&&highTurns<=lowTurns)choose(Leg::HighYo);
        else choose(Leg::Slice);
    }
    const bool high=leg==Leg::HighYo,low=leg==Leg::LowYo;
    const bool breakTurn=high||low||leg==Leg::Break||leg==Leg::Slice;
    const bool firingLeg=leg==Leg::Pursuit&&ahead>.56;
    Vec3 wanted=solution;
    const double pursuit=clamp((p.pos.z-body.pos.z)*.0035-body.vel.z*.005,-.33,.31);
    double targetPitch=firingLeg?clamp(sightPitch,-.53,.54):pursuit;
    if(leg==Leg::Offset){
        const auto outer=p.rot.right()*side;
        wanted=(delta+outer*clamp(.34*distance,220.,475.)+p.vel*1.05).unit();
        targetPitch=clamp(pitch(wanted),-.24,.24);
    }else if(leg==Leg::Recover){
        wanted=boundary?Vec3{-body.pos.x,-body.pos.y,0.}.unit():delta.unit();
        targetPitch=rising?.5:descending?-.32:clamp(pursuit,-.18,.21);
    }else if(breakTurn){
        const double entry=leg==Leg::Break?1.8:leg==Leg::Slice?.34:1.14;
        const double join=smooth(entry,entry+1.18,legAge);
        const auto target=(delta+p.vel*(low?1.36:high?-.72:.62)).unit();
        wanted=mix(exit,target,join).unit();
        // Dip or climb, draw the nose back across the opponent on the
        // descending/rising leg. Preserve escape room under both aircraft.
        const double height=high?128.:low?-104.:leg==Leg::Slice?42.:27.;
        const double peak=clamp(reference+height,lower+30.,std::max(lower+30.,upper-25.));
        const double level=mix(peak,clamp(p.pos.z,lower+28.,std::max(lower+28.,upper-25.)),smooth(1.72,3.75,legAge));
        targetPitch=clamp((level-body.pos.z)*.0054-body.vel.z*.0019,-.54,.61);
    }else if(!firingLeg)wanted=(delta+p.vel*(targetAspect>.25?-.68:.73)).unit();
    double yawError=wrapped(bearing(wanted)-heading);
    // Feed current bearing rate into the stick. With pure position feedback
    // two aircraft in a sustained turn can stay several degrees out of phase
    // forever. Keep the live sight and every projectile on the body axis.
    if(firingLeg&&distance>32.&&ahead>.72){
        const auto rel=p.vel-body.vel;
        const double lateral=cross(delta,rel).z/std::max(1600.,delta.x*delta.x+delta.y*delta.y);
        const double follow=smooth(.72,.96,ahead)*smooth(26.,71.,p.vel.length());
        yawError+=clamp(lateral*(expert?.48:.56),-.19,.19)*follow;
        const double climb=(rel.z-delta.z*dot(delta,rel)/delta.length2())/distance;
        targetPitch+=clamp(climb*.36,-.10,.10)*follow;
    }
    if(std::abs(yawError)>2.48)yawError=std::copysign(std::abs(yawError),direction);
    else if(std::abs(yawError)>.42)direction=std::copysign(1.,yawError);
    // Avoid full, instantaneous reversals of the vertical stick at the
    // entry and exit of each leg. Novice and regular pilots fly shallower arcs.
    if(!expert&&!rising&&!descending)targetPitch=clamp(targetPitch,-.204,.21);
    const double limit=gentle?.73:expert?1.27:.88;
    double wantBank=clamp(yawError*(expert?1.65:1.35),-limit,limit);
    if(rising||descending)wantBank*=.21;
    const double turnLimit=gentle?.61:expert?.99:clamp(.58-.004*(speed-97.),.46,.58);
    const double turnDemand=clamp(2.05*yawError,-turnLimit,turnLimit);
    // At afterburner speed use less stick to close the loop at the
    // bottom of a low Yo-Yo. Speed and bank both amplify vertical load.
    const double pitchLimit=expert||rising||descending?.88:
        (gentle?.15:.135)*clamp(1.-.020*(speed-96.),.43,1.);
    const double verticalDemand=clamp((targetPitch-pitch(nose))*2.46,-pitchLimit,pitchLimit);
    const double localPitch=verticalDemand*std::cos(roll)+turnDemand*std::sin(roll);
    const double localYaw=turnDemand*std::cos(roll)-verticalDemand*std::sin(roll);
    const double response=gentle?.85:expert?1.13:1.;
    input.roll=axis((wantBank-roll)*1.69-body.rollRate*.33);
    input.pitch=axis(localPitch*1.56*response-body.pitchRate*.52);
    input.yaw=axis(localYaw*2.74*response-body.yawRate*.63);
    // Do not idle whenever the target approaches. The same 350/450 km/h
    // engine, induced drag, heat and cooling limits as the player apply.
    const bool ridingTail=firingLeg&&targetAspect<-.56&&distance<275.&&closing>20.;
    const double power=gentle?.82:1.;
    input.throttle=ridingTail?.18:high&&legAge<1.8?.68:power;
    fuelHold=std::max(0.,fuelHold-dt);
    if(burning&&(body.heat>.88||body.hot||ridingTail||high||boundary)){
        burning=false;fuelHold=1.85;
    }
    if(!burning&&!body.hot&&body.heat<.44&&!fuelHold&&!ridingTail&&!high&&!boundary&&
       (distance>960.||low||(!gentle&&speed<85.)||(expert&&closing<0.&&distance>430.)))burning=true;
    input.boost=burning;
    return leg!=Leg::Pursuit;
}
