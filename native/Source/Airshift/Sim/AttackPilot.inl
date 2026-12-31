// Independent simulated pilot for AA practice. The shared route planner
// handles phase changes and threat perception. It cannot animate this body.
// All position, speed and attitude changes come from the same 120 Hz Jet
// and the same legal axes as the player's attack helicopter.
void AttackRoute::handFly(Target& t,Vec3 truck,Vec3 velocity,double aaFraction,
                          double heavyMax,double elevation,double repairing,const Terrain* land){
    using namespace practice;
    auto& j=pilot.body;
    const auto pos=j.pos,v=j.vel;
    const auto delta=truck-pos;
    const auto along=plane(delta).unit(),sideway=Vec3{-along.y,along.x,0.};
    const auto range=plane(delta).length(),height=pos.z-elevation;
    const auto span=delta.length();
    const auto oldPhase=phase;
    plan(t,truck,velocity,aaFraction,heavyMax,elevation,repairing);
    auto& u=pilot.input;
    u={};u.analogYaw=u.analogPitch=u.analogRoll=true;
    if(oldPhase!=phase){
        entryHeading=j.viewHeading();
        if(phase==Phase::Withdraw||phase==Phase::Recover)holdYaw=j.viewHeading();
    }
    u.view=pilot.age==0.;
    const double sight=yawOf(delta);
    const double dive=pitchOf(delta);
    const double advanceSpeed=dot(plane(v-velocity),along);
    const double sidewaysSpeed=dot(plane(v-velocity),sideway);
    double wantYaw=sight,wantPitch=dive+.029,wantBank=0.;
    const auto axis=[](double x){return clamp(x,-1.,1.);};
    const auto heightControl=[&](double z,double maxRise=15.,double maxSink=20.){
        const double rate=clamp((z-height)*.74,-maxSink,maxRise);
        return axis(.055+.026*rate+.068*(rate-v.z));
    };
    const auto faceAim=[&]{
        const auto correction=plane(velocity)*.45+Vec3{-.46,0.,-1.24};
        const auto ahead=delta+correction+(velocity-v)*.392;
        const auto raw=ahead+j.rot.up()*(.021*ahead.length()-.8);
        wantYaw=yawOf(raw);wantPitch=clamp(pitchOf(raw),-85.*rad,.22);
    };
    const auto move=[&](Vec3 goal,Vec3 drift,double heading,double maxTilt,double reach){
        const auto diff=plane(goal-pos);
        const auto wish=diff.unit()*std::min(reach,diff.length()*.74)+plane(drift);
        const auto change=wish-plane(v);
        const double forward=dot(change,face(heading));
        const double cross=dot(change,face(heading+pi*.5));
        wantYaw=heading;
        wantPitch=clamp(-forward*.029,-maxTilt,14.*rad);
        wantBank=clamp(cross*.033,-maxTilt,maxTilt);
        if(diff.length()<1.32*plane(v-drift).length()&&plane(v-drift).length()>8.)u.brake=true;
    };
    if(manoeuvre==Move::Dodge){
        // Crossing the emitter reverses its bearing. Keep the inertial
        // escape heading, otherwise the pilot would brake into round two.
        if(dodgeAge<1.5*dt)pilot.departure=plane(v).length()>12.?plane(v).unit():face(dodgeBearing);
        const double track=yawOf(pilot.departure)+dodgeSign*(20.+std::max(0.,dodgeAge-.4)*23.)*rad;
        wantBank=dodgeSign*(evadeSkill==0?64.:evadeSkill==1?45.:27.)*rad;
        if(reactive){
            // Near the pole, yaw is already rolling the apparent horizon.
            // Unload the stick before an opposite-heading climb overshoots.
            const double excess=bank*dodgeSign-std::abs(wantBank)+std::max(0.,dodgeSign*j.rollRate)*.25;
            wantBank-=dodgeSign*clamp(1.95*excess,0.,21.*rad);
        }
        wantPitch=-74.*rad;
        wantYaw=turn(track-std::atan2(std::sin(wantBank),-std::sin(wantPitch)*std::cos(wantBank)));
        u.throttle=1.;
    }else if(breakDuration>0.&&!standoff){
        // On a slope the inaccessible direction is the roof normal, not
        // world up. Intersect that ray at the current flight height, lead
        // only observed chassis motion and keep steering as the AA drives.
        const double rise=std::max(pos.z-truck.z,0.);
        const auto centre=plane(truck)+plane(roof)*(rise/std::max(.6,roof.z))
                         +plane(velocity)*.58+coverRate*.28;
        const auto deltaCover=centre-plane(pos);
        const auto rangeCover=deltaCover.length();
        const double bearing=rangeCover>12.?yawOf(deltaCover):holdYaw;
        const double inbound=dot(plane(v-velocity),deltaCover.unit());
        if(rangeCover>70.)holdYaw=bearing;
        // Slip hard across the burst first, then roll toward the moving
        // blind cone. Brake with the pilot's brake on the far rim only.
        const auto first=1.-smooth(1.06,2.18,breakAge-bankStarted);
        const double energy=bankStarted>0.?smooth(132.,286.,rangeCover)*.84:1.;
        const double tilt=committedSide*(5.+49.*first*energy)*rad;
        if(rangeCover>std::max(68.,1.35*inbound)&&rangeCover>coverRadius*.65){
            wantYaw=bearing-tilt*.14;
            wantBank=tilt;
            wantPitch=-(clamp(52.+(height-550.)*.18,31.,57.)-8.*first)*rad;
            u.throttle=1.;
        }else{
            move(centre,velocity,holdYaw,38.*rad,45.);
            u.throttle=heightControl(553.);
            if(height<534.&&!u.brake)u.throttle=1.;
        }
    }else if(standoff){
        // Move across the line of sight. To arrest or reverse the radial
        // closure the pilot has to stop aiming, brake, bank or pitch back.
        const double beat=attackAge;
        desiredHeight=500.+73.*std::sin(beat*.175-1.15);
        const double urgency=breakDuration>0.?1.-smooth(1.25,3.6,breakAge):0.;
        desiredHeight+=urgency*std::min(62.,std::max(0.,578.-desiredHeight));
        const double targetSpan=862.+11.*std::sin(.34*beat+.94)-urgency*9.;
        const double lane=side*28.*std::cos(.32*beat)+panicSide*smooth(0.,1.25,pressure)*17.;
        const double offset=span-targetSpan;
        const double projected=offset-1.28*advanceSpeed+v.z*.84;
        const auto period=std::fmod(attackAge,15.);
        const bool onSight=(urgency<.55||period<1.8)&&period<3.1&&projected> -28.&&height>416.;
        const double closing=clamp(.62*offset+.70*v.z,-21.,25.);
        wantPitch=clamp((advanceSpeed-closing)*.032,-.40,14.7*rad);
        wantBank=clamp((lane-sidewaysSpeed)*.037,-.67,.67);
        if(urgency>0.)wantBank=clamp(wantBank+committedSide*.61*urgency,-.89,.89);
        if(onSight)faceAim();
        if(projected< -36.&&advanceSpeed>5.)u.brake=true;
        u.throttle=heightControl(desiredHeight);
        if(std::abs(wantPitch)<.11)u.throttle=axis(u.throttle+.33);
    }else if(phase==Phase::Withdraw||phase==Phase::Recover){
        const auto centre=plane(truck)+plane(roof)*((550.+elevation-truck.z)/std::max(.6,roof.z));
        const double clock=attackAge*.56*side;
        const auto sway=Vec3{16.*std::cos(clock),14.*std::sin(clock*1.18),0.};
        const auto added=escape*(29.*smooth(0.,1.6,pressure));
        const auto diff=centre-plane(pos);
        const auto shift=diff.length()>100.?yawOf(diff):holdYaw;
        if(diff.length()>100.)holdYaw=shift;
        const auto target=centre+(sway+added)*(1.-smooth(50.,112.,diff.length()))+
                          plane(velocity)*.58+coverRate*.28;
        move(target,velocity,shift,34.*rad,46.);
        if(pressure>0.){
            const double response=smooth(.55,1.56,pressure);
            const double power=reactive?1.45:1.;
            wantBank=clamp(wantBank+response*dot(escape,face(shift+pi*.5))*.84*power,-.91,.91);
            wantPitch=clamp(wantPitch-response*dot(escape,face(shift))*.74*power,-.75,.56);
            u.brake=false;
        }
        u.throttle=heightControl(550.);
        if(std::abs(wantPitch)<.105)u.throttle=axis(u.throttle+.34);
        if(height<524.&&!u.brake)u.throttle=1.;
    }else if(phase==Phase::Climb){
        // Leave the overhead pass with a real pitch recovery. Once level
        // use the normal collective to build height for the next attack.
        const double distance=evasive?445.:149.;
        const auto escapePoint=plane(truck)+face(runBearing)*distance;
        move(escapePoint,velocity,runBearing,(evasive?35.:24.)*rad,evasive?49.:34.);
        if(levelExit&&evades>0){
            // Let pitch recover before the reciprocal turn. A shortest
            // rotation toward a target behind a diving airframe can take
            // it through the pole and into the following lock already inverted.
            const double offset=turn(wantYaw-j.viewHeading());
            const double tilt=std::abs(pitchOf(j.rot.forward()));
            const double limit=mix(1.08,.24,smooth(.44,1.14,tilt));
            if(std::abs(offset)>limit){
                wantYaw=j.viewHeading()+clamp(offset,-limit,limit);
                wantPitch=std::max(wantPitch,-.23);
                wantBank=clamp(wantBank,-.31,.31);
            }
        }
        u.throttle=1.;
        u.brake=false;
    }else if(phase==Phase::Commit){
        // Re-enter on the reciprocal track after overflying the target.
        // Exit the steep pass before asking for yaw, never turn on the spot.
        if(oldPhase!=phase){escapeAge=0.;holdYaw=j.viewHeading();}
        if(range<73.&&advanceSpeed>0.&&escapeAge<=0.){escapeAge=2.4;holdYaw=j.viewHeading();}
        escapeAge=std::max(0.,escapeAge-dt);
        const double turnLeft=turn(sight-j.viewHeading());
        if(escapeAge>0.){
            wantPitch=-33.*rad;wantYaw=holdYaw;
            u.throttle=heightControl(305.,12.,16.);
        }else if(std::abs(turnLeft)>.78){
            wantPitch=-14.*rad;
            wantYaw=j.viewHeading()+clamp(turnLeft,-1.1,1.1);
            u.throttle=heightControl(314.,11.,16.);
        }else{
            faceAim();
            u.throttle=height>297.?-.06:1.;
        }
    }else if(phase==Phase::Approach){
        // Build energy before the first firing window. The two shallow
        // changes in climb rate draw the M without imposing a path.
        const double first=clamp((entry-range)/std::max(145.,entry-130.),0.,1.);
        const double wave=std::cos((first-.27)*4.*pi);
        const double target=evasive?552.+20.*wave:541.;
        const double crossing=evasive?side*std::sin(2.*pi*(first+.16))*19.:0.;
        const double breakStep=evasive?smooth(0.,.38,breakAt-attackAge)*breakSide*26.:0.;
        wantBank=clamp((crossing+breakStep-sidewaysSpeed)*.032,-.72,.72);
        const double transit=(evasive?-45.:-49.)*rad;
        if(span>965.||phaseTime<1.1){
            wantPitch=transit;
            u.throttle=.955;
        }else{
            faceAim();
            u.throttle=1.;
            if(evasive&&first<.71&&height>target+1.&&v.z> -9.&&height>535.)u.throttle=-.07;
            if(!evasive&&height>558.&&v.z> -5.)u.throttle=-.02;
        }
        if(evasive&&passes==0&&span<692.&&range>393.){wantPitch=-28.*rad;u.throttle=1.;}
        if(height<521.&&v.z<0.){wantPitch=-39.*rad;u.throttle=1.;}
        if(range<61.){wantYaw=entryHeading;wantPitch=-25.*rad;u.throttle=1.;}
    }else{
        faceAim();
        if(range<58.||phaseTime>3.){wantYaw=entryHeading;wantPitch=-83.*rad;}
        if(evasive)wantBank=.12*std::sin(1.38*phaseTime);
        u.throttle=-.36;
        if(phase==Phase::Attack&&height<492.){
            wantYaw=entryHeading;wantPitch=-11.*rad;
            u.throttle=v.z< -13.?1.:-.32;
        }
    }
    if(std::abs(pitchOf(j.rot.forward()))>.21||std::abs(std::asin(clamp(j.rot.right().z,-1.,1.)))>.23)u.brake=false;
    // A limit based on height above the ground can step abruptly when
    // crossing a ridge. Ease off before the local ceiling is ever touched.
    // The cap is a pilot input and is also used in the sight forecast.
    if(reactive&&manoeuvre!=Move::Dodge&&!standoff&&u.throttle>0.){
        const double excess=height+std::max(0.,v.z)*.94-(breakDuration>0.?569.:556.);
        if(excess>0.)u.throttle=std::min(u.throttle,clamp(1.-excess*.047,-.24,1.));
    }
    const auto want=Quat::euler(wantYaw,wantPitch,wantBank);
    const auto error=(j.rot.conj()*want).unit();
    const double sign=error.w<0.?-1.:1.;
    // Shortest body-relative rotation, including steeply banked passes.
    const double pitchError=-2.*sign*error.y;
    const double yawError=2.*sign*error.z;
    const double bankError=-2.*sign*error.x;
    u.pitch=clamp(pitchError*3.52-j.pitchRate*.51,-.87,.87);
    u.yaw=axis(yawError*2.84-j.yawRate*.44);
    u.roll=clamp(bankError*2.48-j.rollRate*.45,-.59,.59);
    if(land)pilot.fly(*land,t);
    else{
        pilot.age+=dt;
        j.step(u,height);
        t.pos=j.pos;t.vel=j.vel;t.rot=j.rot;
    }
    attackHeading=j.viewHeading();
    attitude=pitchOf(t.rot.forward());
    bank=std::atan2(-t.rot.right().z,t.rot.up().z);
    gap=(truck-j.pos).length();level=j.pos.z-elevation;
}
