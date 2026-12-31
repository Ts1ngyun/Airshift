// AIRSHIFT practice controls: the pilot rolls into the same vertical plane
// as the observed target and pulls through it, including over the top.
bool Dogfight::pressJet(const Jet& p,double lower,double upper){
    using namespace spar;
    auto& a=plan;auto& u=input;auto& z=duel;
    const auto d=p.pos-body.pos,rel=p.vel-body.vel;
    const double distance=d.length();
    if(!window.visible||distance>1170.||age<6.8||!enabled)return false;
    const auto los=d.unit(),f=body.rot.forward(),sight=body.camera().aimDir;
    const double aspect=-dot(los,p.rot.forward()),front=dot(los,f);
    const double closing=-dot(rel,los);
    const auto calc=aim.unit();
    const double angle=std::acos(clamp(dot(calc,sight),-1.,1.));
    const bool track=angle<.86&&distance>48.;
    const auto tangent=(rel-los*dot(rel,los))/std::max(distance,60.);
    if(front<-.43&&aspect>.75&&distance<720.&&age-defence.last>4.8&&
       (age-a.lastHit<.65||age-a.lastThreat<.6||(age>=z.commit+.9&&angle>2.12))&&defendTail(p,lower,upper)){
        z.commit=age;
        return true;
    }
    if(age<defence.until&&age-defence.last<1.15&&front<0.&&defendTail(p,lower,upper))return true;
    // After a merge, change plane on the opponent's blind side. A
    // matched-radius orbit may also warrant trading speed for altitude.
    const bool crossed=front<-.41&&distance<265.&&aspect<-.08&&closing< -30.;
    const bool orbit=a.quiet>5.5&&distance<390.&&angle>(a.quiet>10.?.22:.51)&&aspect<.61;
    if(age>z.since+8.&&(crossed||orbit)){
        z.since=age;z.commit=age+3.3+std::clamp(tangent.length()*.6,.1,.86);
        z.rise=body.pos.z>upper-286.?-1.:body.pos.z<lower+286.?1.:d.z>0.?-1.:1.;
        z.exitHeading=body.viewHeading();++z.cuts;
    }
    if(age<z.commit){
        const bool limited=body.pos.z>upper-255.||body.pos.z<lower+255.;
        if(distance>625.||(angle<.22&&age>z.since+.45)||aspect>.965||age-a.lastHit<.55||limited)z.commit=age;
        else{
            a.intent=Intent::Separate;a.resist=false;
            pilotAim(wrapped(z.exitHeading-body.viewHeading()),z.rise*1.21,0.,1.2);
            u.throttle=std::abs(f.z)<.75?1.:-1.;u.boost=!body.hot&&body.heat<.92&&std::abs(f.z)<.68;
            return true;
        }
    }
    // In a prolonged equal turn, point to the observed curved path
    // instead of continuing to turn about the present sight line.
    if(a.quiet>21.&&distance>95.&&distance<495.&&angle>.21&&angle<2.34&&aspect<.77){
        const double horizon=clamp(distance/350.,.34,1.);
        const auto future=d+curve(p.vel,a.turnRate,horizon)-body.vel*horizon;
        const auto delta=body.rot.conj().rotate((future.unit()+calc*.62).unit());
        u.pitch=axis(delta.z*4.8-body.pitchRate*.37);
        u.yaw=axis(delta.y*5.8-body.yawRate*.27);
        u.roll=axis(std::remainder(std::atan2(delta.y,delta.z),pi)*1.56-body.rollRate*.33);
        u.throttle=closing>0.?-1.:1.;u.boost=false;
        return true;
    }
    // After a long unproductive circle, stop chasing the changing
    // sight at maximum rate. Unload briefly to put the target back
    // in the pitch plane, then resume the ordinary pursuit.
    if(a.quiet>12.&&distance>94.&&distance<420.&&angle>.20&&angle<2.42&&aspect<.8&&
       std::fmod(a.quiet-12.,7.0)<2.1){
        const auto delta=body.rot.conj().rotate((calc+tangent*0.21).unit());
        u.pitch=axis(delta.z*5.-body.pitchRate*.38);
        u.yaw=axis(delta.y*6.-body.yawRate*.35);
        u.roll=axis(std::remainder(std::atan2(delta.y,delta.z),pi)*1.42-body.rollRate*.36);
        u.throttle=-1.;u.boost=false;
        return true;
    }
    if(track){
        // Pitch and yaw are body axes. Use the relative motion of the
        // sight line in that same frame, even in an inverted pass.
        const auto local=body.rot.conj().rotate(calc-sight);
        const auto rate=body.rot.conj().rotate(tangent);
        const double ay=local.y+rate.y*.39,az=local.z+rate.z*.37;
        u.yaw=axis(ay*9.2-body.yawRate*.48);
        u.pitch=axis(az*5.2-body.pitchRate*.40);
        const double roll=std::remainder(std::atan2(ay,az),pi);
        const double phase=roll-clamp(roll,-.39,.39);
        u.roll=axis(1.65*phase*smooth(.085,.29,std::hypot(ay,az))-body.rollRate*.38);
        a.resist=false;a.intent=Intent::Chase;
        u.throttle=distance<320.&&closing>0.?-1.:1.;u.boost=false;
        return true;
    }
    if(a.quiet<1.)return false;

    defence.until=-1.;
    a.resist=false;a.intent=Intent::Cut;
    // Choose one sign across a long pull.
    const auto delta=body.rot.conj().rotate((calc+tangent*.55).unit());
    if(!z.side||front>.05||delta.z*z.side<-.26)z.side=delta.z<0.?-1.:1.;
    if(f.z>.55&&body.pos.z>upper-170.)z.side=body.rot.up().z>0.?-1.:1.;
    if(f.z<-.55&&body.pos.z<lower+170.)z.side=body.rot.up().z>0.?1.:-1.;
    const double lean=std::atan2(delta.y,z.side*delta.z);
    if(std::abs(lean)>.43||!z.align)z.align=std::copysign(1.,lean);
    const double r=lean-z.align*.32;
    u.roll=axis(z.side*1.65*r-body.rollRate*.37);
    u.pitch=z.side;
    u.yaw=axis(delta.y*5.5-body.yawRate*.18);
    u.throttle=distance<400.?-1.:1.;u.boost=false;
    return true;
}

// During an imminent merge, a steeply banked aircraft can take longer to
// reorient than it has left before contact. Compare short holds of real
// pilot axes. Forecast both a roll-out and the observed turn, then release
// as soon as the paths have crossed. No velocity or position adjustment.
bool Dogfight::emergencyPass(const Jet& p,double lower,double upper){
    using namespace spar;
    auto& z=duel;
    const auto d=p.pos-body.pos,v=body.vel-p.vel;
    const double t=dot(d,v)/std::max(1.,v.length2());
    if(t<=0.||d.length()>230.||t>1.23||v.length()<45.){
        z.escapeUntil=-1.;return false;
    }
    if(age>=z.nextPlan){
        z.nextPlan=age+.16;
        const int steps=int(std::ceil((t+.16)/dt));
        auto room=[&](const JetInput& controls,bool servo){
            Jet copy=body;
            JetInput u=controls;
            double gap=1.e6;
            for(int i=1;i<=steps;++i){
                if(servo&&i%4==1)aimStick(copy,u,wrapped(plan.heading-copy.viewHeading()),plan.rise*.73,
                      clamp(wrapped(plan.heading-copy.viewHeading())*1.2,-.52,.52),1.18);
                copy.step(u);
                if(i%4&&i!=steps)continue;
                const double time=i*dt;
                gap=std::min({gap,(p.pos+p.vel*time-copy.pos).length(),
                       (p.pos+curve(p.vel,plan.turnRate,time)-copy.pos).length(),
                       upper-copy.pos.z,copy.pos.z-lower});
            }
            return gap;
        };
        JetInput axes;
        axes.throttle=1.;axes.analogPitch=axes.analogYaw=axes.analogRoll=true;
        double best=room(axes,true);
        if(best<25.){
            for(double pitch:{1.,-1.})for(double yaw:{1.,-1.}){
                axes.pitch=pitch;axes.yaw=yaw;
                const double gap=room(axes,false);
                if(gap>best+1.5){
                    best=gap;z.escapeStick={pitch,yaw,0.};z.escapeUntil=age+.26;
                }
            }
        }
    }
    if(age>=z.escapeUntil)return false;
    input.pitch=z.escapeStick.x;input.yaw=z.escapeStick.y;input.roll=0.;
    input.throttle=1.;input.boost=false;
    return true;
}
