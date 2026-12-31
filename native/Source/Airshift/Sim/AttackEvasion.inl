// An AA drill opponent reacts to a tracked lock or an actively homing round.
// Unguided fire, free-flying radar rounds and the player's aim are invisible.
void AttackRoute::warning(const Ordnance& launcher,const Target& t){
    if(archiveRoute||standoff)return;
    const bool painting=launcher.lockId==t.id&&launcher.lock>0.;
    if(!painting){alertHeld=false;alertTime=0.;}
    else alertTime+=dt;
    bool tracked=false,fresh=false;
    for(const Shot& s:launcher.shots){
        if(s.enemy||s.owner!=Unit::AA||s.weapon!=Weapon::AAPair||s.target!=t.id||
           s.passed||s.diverted||dot(s.dir,t.pos-s.pos)<=0.)continue;
        tracked=true;
        if(s.id>lastThreat){fresh=true;lastThreat=s.id;}
    }
    // One manoeuvre per lock, continued until the last missile has passed.
    // A tighter, better timed turn uses a smaller roll excursion.
    constexpr double reaction[]={.33,.21,.09};
    const bool react=painting&&!alertHeld&&alertTime>=reaction[evadeSkill];
    if(react||fresh){
        alertHeld=true;
        if(dodgeLeft<=0.){
            ++evades;dodgeAge=0.;
            const auto wing=practice::face(attackHeading+pi*.5);
            const double cross=dot(t.vel,wing);
            dodgeSign=std::abs(cross)>2.?std::copysign(1.,cross):side;
            dodgeBearing=attackHeading+dodgeSign*pi*.5;
        }
        dodgeLeft=std::max(dodgeLeft,react?1.64:.48);
    }
    if(tracked)dodgeLeft=std::max(dodgeLeft,.26);
}
void AttackRoute::evade(Target& t,Vec3 truck,double elevation){
    using namespace practice;
    dodgeLeft=std::max(0.,dodgeLeft-dt);dodgeAge+=dt;
    manoeuvre=Move::Dodge;attackAge+=dt;
    if(pilot.body.loaded())return; // handFly supplies the actual crossed pass.
    // Script-only path for pre-211 tapes and stripped test fixtures.
    // Keep the roll, lateral speed and translational acceleration finite.
    // Lock events change only the pilot's requested manoeuvre.
    constexpr double angle[]={64.,45.,27.};
    const double roll=dodgeSign*angle[evadeSkill]*rad;
    bank=approach(bank,roll,97.*rad*dt);
    const double belly=t.pos.z-elevation;
    // Keep crossing the incoming line instead of letting the helicopter
    // accelerate straight out along the final leg of the engagement.
    // Bank and turn together. Flying straight after the first miss leaves
    // the tail in the path of the second round. Stay in the turn until clear.
    dodgeBearing-=dodgeSign*(20.+2.9*evadeSkill)*rad*dt*smooth(.45,1.85,dodgeAge);
    const auto want=face(dodgeBearing)*59.;
    const auto diff=want-plane(t.vel);
    t.vel+=diff.unit()*std::min(diff.length(),(26.+evadeSkill*1.8)*dt);
    const double goal=phase==Phase::Approach?508.:phase==Phase::Commit?200.:425.;
    const double sink=clamp((goal-belly)*.72,-18.,14.);
    t.vel.z=approach(t.vel.z,sink,18.*dt);
    if(t.vel.length2()>61.*61.)t.vel=t.vel.unit()*61.;
    t.pos+=t.vel*dt;
    const auto ray=truck-t.pos;
    const double turnRate=49.*rad*dt;
    if(plane(ray).length()>10.)attackHeading=turn(attackHeading+clamp(turn(yawOf(ray)-dodgeSign*(76.-11.*evadeSkill)*rad-attackHeading),-turnRate,turnRate));
    attitude=approach(attitude,-62.*rad,37.*rad*dt);
    t.rot=Quat::euler(attackHeading,attitude,bank);
    gap=ray.length();level=t.pos.z-elevation;
}


void AttackRoute::observeTracer(const Target& t,Vec3 origin,Vec3 dir,double age){
    if(!evasive||phase!=Phase::Approach||attackAge<=breakAt+4.1||gap>=945.||
       age<.07||dot((t.pos-origin).unit(),dir)<.974)return;
    breakAt=attackAge+1.32;
    const auto crossing=dot(t.vel,practice::face(runBearing+pi*.5));
    breakSide=std::abs(crossing)>4.?(crossing<0.?1.:-1.):side;
    ++breaks;
}
void AttackRoute::underFire(const Target& t,Vec3 truck,Vec3 hit){
    using namespace practice;
    if(reactive&&t.hp>0.&&pilot.body.loaded()){
        const auto now=pilot.age;
        const bool burst=now-previousImpact<=burstWindow+1.e-8;
        previousImpact=lastImpact;lastImpact=now;
        if(breakDuration>0.){
            // Hold a chosen side long enough to move. If the gunner walks
            // another burst onto us after the first bank, cut back across
            // the sight line while the main approach continues. Do not
            // reset the escape clock or turn back out of the blind area.
            pressure=std::max(pressure,1.18);
            if(burst&&!standoff&&dodgeLeft<=0.&&breakAge-bankStarted>=2.65&&
               coverAngle<68.&&coverError>245.){
                previousImpact=lastImpact=-10.;
                bankStarted=breakAge;
                committedSide=-committedSide;
                ++redirects;
            }
            return;
        }
        if(burst&&breakCooldown<=0.){
            previousImpact=lastImpact=-10.;
            const auto offset=t.pos-truck;
            const auto delta=plane(roof)*(std::max(0.,offset.z)/std::max(.6,roof.z))-plane(offset);
            const auto direction=delta.length()>3.?delta.unit():face(attackHeading);
            const auto lateral=Vec3{-direction.y,direction.x,0.};
            const double crossSpeed=dot(t.vel,lateral),impactSide=dot(hit-t.pos,lateral);
            committedSide=std::abs(crossSpeed)>5.?std::copysign(1.,crossSpeed):
                        std::abs(impactSide)>.3?-std::copysign(1.,impactSide):side;
            initialAngle=std::asin(clamp(dot(offset.unit(),roof),-1.,1.))/rad;
            breakDuration=standoff?3.6:clamp(3.8+delta.length()/44.,4.,22.);
            breakAge=bankStarted=safeFor=0.;
            ++bursts;
            if(pressure<=.99)++hitReactions;
            escape=lateral*committedSide;
            panicSide=committedSide;
            pressure=2.55;
            return;
        }
    }
    if(archiveRoute||dodgeLeft>0.||(!standoff&&phase!=Phase::Recover&&phase!=Phase::Withdraw))return;
    // Only an actual body hit may switch the escape lane. A burst should
    // produce a committed move rather than alternating direction per shot.
    if(pressure>.99)return;
    ++hitReactions;
    const auto xy=plane(t.pos-truck);
    const auto view=xy.length()>2.?xy.unit():face(attackHeading+pi);
    const auto lateral=Vec3{-view.y,view.x,0.};
    const auto strike=plane(hit-t.pos);
    const auto cruise=plane(t.vel);
    // Score the two lateral exits and their diagonals. Prefer keeping
    // separation from the impact side and preserving useful momentum. Near
    // the rim, reaching the blind area outranks a longer sideways break.
    const auto edge=xy-plane(roof)*(std::max(0.,t.pos.z-truck.z)/std::max(.6,roof.z));
    const auto toward=coverRate*.35-edge;
    double best=-1.e9;
    for(double sign:{-1.,1.})for(double turnIn:{0.,.58,1.7}){
        const auto candidate=(lateral*sign+toward.unit()*turnIn).unit();
        if(candidate.length2()<.99)continue;
        const auto step=cruise*.38+candidate*15.;
        const auto miss=(step-toward).length();
        const double outside=std::max(0.,miss-.55*coverRadius);
        const double run=dot(candidate,cruise);
        double score=std::abs(dot(candidate,lateral))*6.+run*.27
            -dot(candidate,strike.unit())*2.8;
        if(standoff)score-=turnIn*14.;
        else score-=outside*.79+miss*.12;
        if(sign==((hitReactions%2)?side:-side))score+=.05;
        if(score>best){best=score;escape=candidate;panicSide=sign;}
    }
    pressure=2.55;
}
