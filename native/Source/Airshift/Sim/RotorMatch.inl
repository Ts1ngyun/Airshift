// Mixed duel. The F-45A has no turret. Distances here choose a manoeuvre,
// never change the weapon table, the thrust model, or the lock state.
namespace spar {
// Identical stick controller in the real pilot and in the short collision
// previews. Neither may change a craft's velocity or attitude directly.
void aimStick(const Jet& body,JetInput& u,double yawError,double elevation,double lean,double response){
    const double bank=std::atan2(-body.rot.right().z,body.rot.up().z);
    const double err=elevation-pitch(body.rot.forward());
    const double turn=clamp(yawError*2.48,-1.,1.);
    const double v=clamp(err*2.58,-.94,.94);
    const double c=std::cos(bank),s=std::sin(bank);
    u.roll=axis(1.88*wrapped(lean-bank)-body.rollRate*.39);
    u.pitch=axis(response*1.76*(v*c+turn*s)-.49*body.pitchRate);
    u.yaw=axis(response*2.65*(turn*c-v*s)-.54*body.yawRate);
}
} // namespace spar
void Dogfight::pilotAim(double yawError,double elevation,double lean,double response){
    spar::aimStick(body,input,yawError,elevation,lean,response);
}
void Dogfight::rotorMatch(const Jet& p,const Options& opt,const Target& hull,double lower,double upper,
                          bool boundary,bool rising,bool descending){
    using namespace spar;
    auto& a=plan;auto& u=input;
    const auto& guns=rack.front();
    const auto& mag=guns.mag(secondary);
    const bool heavy=p.cfg.aircraft==int(Unit::Heavy);
    const bool scout=p.cfg.aircraft==int(Unit::Scout);
    const double caution=.32*style+.18*skill;
    const auto d=p.pos-body.pos,los=d.unit(),nose=body.rot.forward();
    const double gap=d.length(),horizontal=flat(d),height=-d.z,heading=body.viewHeading();
    const double front=dot(nose,los),closing=dot(body.vel-p.vel,los);
    const double off=wrapped(bearing(d)-heading),aspect=dot(p.rot.forward(),-los);
    const auto sight=body.camera().aimDir;
    const double aimOff=wrapped(bearing(aim)-bearing(sight)),elev=pitch(aim)+pitch(nose)-pitch(sight);
    const bool retreat=age-a.lastThreat<1.45||age-a.lastHit<.68||hull.hp<22.;
    const bool free=age-a.safeSince>.46+caution*.76&&!a.watching&&!retreat&&a.sighted;
    const bool above=height>280.&&height>horizontal*.82;
    const bool active=a.watching&&!above;
    const bool safePass=free&&(aspect<(.89-.36*caution)||!heavy);
    const bool seen=heavy&&(active||(window.enabled&&a.watching&&front>.64))&&gap<700.+125.*caution;
    const bool vertical=body.mode==JetMode::Hover||body.mode==JetMode::Entering;
    const auto change=[&](Intent next){
        if(a.intent==next)return;
        a.since=age;a.intent=next;a.startHeight=body.pos.z;
        if(next==Intent::Escape){
            ++a.escapes;++passes;a.withdraw=true;a.lastAttack=age;
            // Turn away from the sight line and keep going until clear.
            // Do not chase a new bearing through the tail while extending.
            double hand=std::abs(off)>.065?-std::copysign(1.,off):a.hand;
            a.heading=heading+hand*(gap<595.?1.14:1.58);
            a.hand=hand;
        }
    };
    auto run=[&](Intent next){
        // Don't climb into a second stop on every circuit.
        if(window.enabled&&next==Intent::Climb&&age-window.lastTop<32.)next=Intent::Standoff;
        a.salvo=0;a.high=next==Intent::Climb;a.withdraw=false;
        a.hand=std::abs(off)>.14?std::copysign(1.,off):direction;
        a.goalHeight=a.high?upper-45.:clamp(p.pos.z+(heavy?145.:65.),lower+105.,std::max(lower+105.,upper-115.));
        ++a.wave;change(next);
    };
    if(!vertical&&body.mode!=JetMode::Leaving&&(boundary||rising||descending)){
        change(Intent::Terrain);
        return; // use the common terrain recovery controller
    }
    if(a.intent==Intent::Terrain||a.intent==Intent::Join){
        // An offset entry allows time to observe the helicopter before
        // committing. A high-skill pilot increasingly favours a side entry.
        if(age<1.75)return;
        const unsigned route=(unsigned(opt.encounter)*7u+opt.seed+unsigned(a.wave)*3u)%10u;
        const bool jump=safePass&&mag.rounds&&(scout||route<8.-4.*caution);
        if(jump||(scout&&!a.wave))run(Intent::Rush);
        else if(heavy&&a.wave%2==1&&upper-p.pos.z>360.)run(Intent::Climb);
        else run(Intent::Standoff);
    }
    if(a.intent==Intent::Escape){
        if(gap>935.&&age-a.since>2.55&&body.mode==JetMode::Cruise){
            // Avoid repeating climb / extension loops without a gun pass.
            if(window.enabled&&a.quiet>19.&&heavy)run(Intent::Standoff);
            else if(safePass&&mag.rounds>0&&(scout||a.wave%3!=0))run(Intent::Rush);
            else if(heavy&&!a.high&&upper-p.pos.z>360.)run(Intent::Climb);
            else run(Intent::Standoff);
        }
    }
    // Start converting early enough to absorb the live approach speed.
    // Standoff uses the 25 mm pod. It is not an out-of-range lock.
    const double stopAt=heavy?800.+55.*caution:655.+80.*caution;
    const bool conversion=body.cool<=dt+1.e-8&&body.mode==JetMode::Cruise&&!boundary&&!rising&&!descending;
    const bool approaching=front>.66&&closing>8.;
    const double coast=clamp(closing*.86,28.,122.);
    // If the rotor is looking at us, a refused conversion must not
    // degrade into another low, nose-on pass. Start turning while the
    // wing still has room to arc away from the other pilot's sight.
    const double exitRange=heavy?822.:active?700.+120.*caution:575.;
    if(!vertical&&a.intent==Intent::Standoff){
        if(age-a.since>1.8&&safePass&&mag.rounds&&gap>620.&&age-a.lastAttack>5.&&
            (scout||(!a.wave||a.wave%3!=1)))run(Intent::Rush);
        else if(conversion&&approaching&&gap<=stopAt+coast&&gap>=(heavy?735.:470.)&&
                canConvert(p,hull,HoverUse::Standoff)){
            u.mode=true;a.lastHover=age;++a.brakes;
        }else if(gap<(window.enabled?exitRange:(heavy?738.:425.))&&closing>0.)
            change(Intent::Escape);
    }
    if(!vertical&&a.intent==Intent::Rush){
        const int count=secondary==Weapon::Rocket70?4:2;
        const double scoutBreak=window.enabled?390.+280.*caution:235.+140.*caution;
        const bool warn=seen||(scout&&active&&gap<scoutBreak);
        const bool complete=a.salvo>=count||(!mag.rounds&&a.salvo);
        const bool overshoot=gap<142.||(gap<500.&&closing< -3.)||(gap<338.&&front<.32);
        if(complete||overshoot||(retreat&&gap<950.)||
           (warn&&(heavy||!a.salvo||gap<187.||(window.enabled&&age-a.lastLaunch>.24)))){
            change(Intent::Escape);
        }else if(heavy&&active&&gap>=770.&&caution>.17){
            // The rotor has turned to meet an originally unobserved pass.
            if(gap<1070.&&age-a.since>1.25)change(Intent::Escape);
            else run(Intent::Standoff);
        }
    }
    if(!vertical&&a.intent==Intent::Climb){
        if(window.enabled){
            // If the other pilot descends during our climb, carry the
            // firing window down too. A stop 1 km above has no gun pass.
            a.goalHeight=clamp(p.pos.z+718.,lower+110.,std::max(lower+110.,upper-45.));
        }
        if(conversion&&height>255.&&horizontal<(window.enabled?326.:255.)+coast*.6&&front>-.15&&
           canConvert(p,hull,HoverUse::Top)){
            change(Intent::Dive);u.mode=true;++a.brakes;a.lastHover=age;
            if(window.enabled)window.lastTop=age;
        }else if(window.enabled&&horizontal<138.&&height>230.)change(Intent::Escape);
        else if(gap<495.&&active&&!above)change(Intent::Escape);
        else if(age-a.since>20.)change(Intent::Escape);
    }
    if(vertical||u.mode){
        if(body.mode==JetMode::Hover&&a.intent==Intent::Climb)change(Intent::Dive);
        const bool dive=a.intent==Intent::Dive;
        const double parked=age-a.lastHover-body.transitionDuration();
        const bool danger=boundary||rising||descending||retreat||gap<185.||
             (dive?(active||height<198.||horizontal<45.):(seen&&gap<737.+24.*caution));
        a.withdraw|=danger||abandonHover(p,dive?HoverUse::Top:HoverUse::Standoff)||parked>(dive?3.5:4.3+.6*style)||(a.cooling&&parked>1.9)||
                    (parked>.6&&gap>1030.);
        const bool edge=u.mode;
        u={};u.analogPitch=u.analogRoll=u.analogYaw=true;
        u.mode=edge||(a.withdraw&&body.mode==JetMode::Hover&&body.cool<=dt+1.e-8);
        if(u.mode&&!edge)change(Intent::Escape);
        u.brake=(edge||(body.mode==JetMode::Entering&&body.blend<.83))&&!rising&&!(window.enabled&&a.withdraw);
        u.throttle=axis(.07+.012*(a.goalHeight-body.pos.z)-.08*body.vel.z);
        const double lead=clamp(cross(d,p.vel-body.vel).z/std::max(2300.,horizontal*horizontal)*.37,-.16,.16);
        const double roll=a.withdraw?.44*a.hand:.075*std::sin(age*.91);
        pilotAim(aimOff+lead,clamp(elev,dive?-1.38:-.83,.56),roll,1.03);
        if(rising){u.throttle=1.;u.pitch=.84;}
        if(descending)u.throttle=-.47;
        return;
    }
    u={};u.analogPitch=u.analogRoll=u.analogYaw=true;
    u.throttle=1.;
    if(a.intent==Intent::Escape||body.mode==JetMode::Leaving){
        const double y=wrapped(a.heading-heading);
        const double up=upper-body.pos.z<142.?-.14:.26;
        pilotAim(y,up,clamp(y*1.75,-1.14,1.14),1.);
        if(body.heat>.92||body.hot)a.throttleTime=age+1.85;
        u.boost=age>=a.throttleTime&&!body.hot&&age-a.since<4.55;
        return;
    }
    const bool climb=a.intent==Intent::Climb;
    const bool rush=a.intent==Intent::Rush;
    // A clean oblique shot from the upper part of the climb can be
    // taken without switching to hover. Exit early if the AH turns to us.
    const bool descent=window.enabled&&heavy&&a.quiet>14.&&height>270.&&
                       gap>775.&&gap<1210.&&front>.57&&a.sighted&&
                       !retreat&&(!a.watching||gap>880.);
    const bool tracking=(!climb&&front>.68&&gap<1150.)||descent;
    Vec3 goal=d+p.vel*(climb?1.8:1.1);
    goal.z=a.goalHeight-body.pos.z;
    if(climb&&height<300.&&horizontal<825.){
        goal+=facing(bearing(d)+a.hand*pi*.5)*clamp(805.-height,160.,640.);
    }
    double y=tracking?aimOff:wrapped(bearing(goal)-heading);
    if(std::abs(y)>2.6)y=std::copysign(std::abs(y),a.hand);
    const double angular=cross(d,p.vel-body.vel).z/std::max(1800.,horizontal*horizontal);
    if(tracking)y+=clamp(angular*.42,-.17,.17);
    double z=tracking?elev:clamp(goal.z*.004-body.vel.z*.003,-.32,climb?.57:.33);
    if(tracking)z+=clamp((p.vel.z-body.vel.z-los.z*dot(los,p.vel-body.vel))*.36/gap,-.09,.09);
    pilotAim(y,clamp(z,descent?-.93:-.64,.65),clamp(y*1.79,-1.26,1.26),.935+.065*style);
    u.boost=gap>1220.&&front>.76&&!body.hot&&body.heat<.49;
    if(rush&&gap<640.&&secondary!=Weapon::Rocket70&&closing>86.)u.throttle=-.22;
}
