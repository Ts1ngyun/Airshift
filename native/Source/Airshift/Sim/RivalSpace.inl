// Keep a minimum pass distance without displacing either aircraft. Use
// relative velocity to detect a crossing before the silhouettes intersect.
bool Dogfight::breakAway(const Jet& p,double lower,double upper){
    using namespace spar;
    auto& a=plan;auto& u=input;
    const auto d=p.pos-body.pos,v=body.vel-p.vel,n=body.rot.forward();
    const double gap=d.length(),heading=body.viewHeading(),ahead=dot(n,d.unit());
    const double aspect=dot(p.rot.forward(),-d.unit());
    const double closest=dot(d,v)/std::max(1.,v.length2());
    const auto miss=d-v*clamp(closest,0.,1.7);
    const double sideError=wrapped(bearing(d)-heading);
    const auto vertical=[&](){
        if(body.pos.z<lower+215.)return 1.;
        if(body.pos.z>upper-220.)return -1.;
        return miss.z<0.?1.:-1.;
    };
    const bool stuck=a.quiet>24.&&age-a.lastHit>1.;
    if(body.cfg.legacyEnergy){
        // Exact old throttle hold for tapes through format 12 only.
        // A fixed timer lets the pilot abort when the other nose is still
        // 100 m astern. Only extend a live deceleration with a closing pursuer.
        if(age<a.hold&&a.hold-age<.18&&aspect>.6&&ahead<-.45&&gap<140.&&
           age-a.since<14.&&dot(v,d.unit())>4.&&age-a.lastHit>1.){
            a.hold+=dt;
        }

        // Slow in cruise and make a pursuing rival cross the nose. Choose
        // clearance vertically, then hold heading rather than turning into them.
        if(age>a.hold+(stuck?3.2:4.5)&&a.quiet>2.6&&aspect>.71&&ahead<-.64&&gap<570.&&gap>(stuck?89.:115.)&&age>8.2){
            a.intent=Intent::Reverse;a.resist=true;a.since=age;a.hold=age+9.0;
            a.rise=body.pos.z<lower+290.?1.:body.pos.z>upper-290.?-1.:d.z>0.?-1.:1.;a.startHeight=body.pos.z;a.heading=heading;
            a.hand=std::copysign(1.,sideError);++a.breaks;
        }
        if(age<a.hold){
            const double t=age-a.since;
            const double behind=dot(body.pos-p.pos,facing(a.heading));
            const double climb=a.rise*(behind>215.?0.02:behind>72.?1.4:-0.92);
            const double y=wrapped(a.heading-heading);
            if((behind<(stuck?48.:34.0)&&t>.6)||aspect<0.18){
                a.hold=age;a.jetPass=true;a.resist=true;a.intent=Intent::Cut;a.lastChange=age;a.since=age;
            }else{
                pilotAim(y,climb,clamp(y*1.35,-1.,1.),1.1);
                u.throttle=behind>215.?-0.85:behind>72.?-0.43:-0.65;u.boost=false;
                return true;
            }
        }
        if(a.jetPass&&(age-a.hold>4.7||gap>345.))a.jetPass=false;
    }
    // Anticipate an approaching high-speed turn by extrapolating the
    // currently observed yaw rate for at most two seconds.
    bool bending=false;
    if(gap<365.&&gap>132.&&closest>.18&&closest<1.74&&std::abs(a.turnRate)>.16&&
       aspect>.77&&ahead>.57&&v.length()>161.&&p.vel.length()>105.){
        for(double at:{closest-.18,closest,closest+.18}){
            if((d+curve(p.vel,a.turnRate,at)-body.vel*at).length()<47.)bending=true;
        }
    }

    // An aircraft turning across our nose can have a large linear miss.
    // Use two observed paths, staying within the near term prediction.
    if(!body.cfg.legacyEnergy&&gap<350.&&closest>.18&&closest<1.8&&
       ahead>.35&&aspect>.25&&v.length()>75.){
        const double myTurn=clamp(cross(n,body.rot.right()).z*body.yawRate
                                  -body.pitchRate*body.rot.right().z,-.95,.95);
        for(double at:{closest-.18,closest,closest+.18})
            if((d+curve(p.vel,a.turnRate,at)-curve(body.vel,myTurn,at)).length()<32.)bending=true;
    }
    const bool passing=gap<265.&&closest>0.&&closest<(ahead>.78&&aspect>.75?1.32:1.58)&&
                       miss.length()<50.&&v.length()>18.;
    const bool converging=gap<83.&&closest>0.&&dot(v,d.unit())>7.;
    const bool merge=gap<53.&&dot(v,d.unit())>-5.;
    const bool collision=a.jetPass?((passing||converging)&&miss.length()<22.)||gap<23.:
                                    passing||converging||merge;
    if((collision||bending)&&age>a.avoidUntil+.37){
        a.avoidUntil=age+(gap>155.?1.47:1.23);
        a.rise=vertical();a.heading=heading+(.59*(dot(miss,body.rot.right())>0.?-1.:1.));
        // A short pass is too close for a full reversal. Under a steep
        // bank favour vertical separation before requesting another turn.
        if(window.enabled&&gap<118.&&std::abs(d.z)>14.&&dot(v,d.unit())>0.&&
           body.pos.z>lower+130.&&body.pos.z<upper-130.){
            a.rise=d.z>0.?-1.:1.;
            if(std::abs(body.rot.right().z)>.70)a.heading=heading+(a.heading-heading)*.22;
        }
        a.intent=Intent::Sidestep;a.resist=false;
    }
    // Don't pitch back into a wingman still abreast of us. At very
    // low relative speed the time-of-closest-approach is poorly defined.
    if(duel.active&&age<a.avoidUntil&&gap<54.&&dot(n,p.rot.forward())>.55){
        a.avoidUntil=std::max(a.avoidUntil,age+.27);
    }
    if(age<a.avoidUntil){
        defence.until=-1.;
        if(!body.cfg.legacyEnergy&&age>=defence.nextReview&&gap>21.&&closest>0.&&closest<1.75)
            chooseClearance(p,lower,upper,closest);
        if(duel.active&&emergencyPass(p,lower,upper))return true;
        const double y=wrapped(a.heading-heading);
        pilotAim(y,a.rise*.73,clamp(y*1.2,-.52,.52),1.18);
        u.boost=false;u.throttle=1.;
        return true;
    }
    // Keep a single turn through the merge. New jet-v-jet practice only.
    if(duel.active&&pressJet(p,lower,upper))return true;
    // Collision avoidance has priority even over a pilot reacting to fire.
    if(!body.cfg.legacyEnergy&&defendTail(p,lower,upper))return true;
    if(!body.cfg.legacyEnergy&&a.intent==Intent::Sidestep&&a.quiet>12.&&age-window.lastMerge<3.8){
        a.intent=Intent::Cut;a.since=age;a.resist=true;
        a.hand=std::copysign(1.,wrapped(a.heading-heading));a.separateUntil=age;
    }
    if(a.intent==Intent::Sidestep){
        if((gap<172.&&dot(d.unit(),v)<32.)||a.quiet>5.2){
            a.intent=Intent::Separate;a.since=age;a.hand=std::copysign(1.,sideError);
            a.heading=heading;a.startHeight=body.pos.z;
            a.rise=vertical();a.separateUntil=age+8.38;a.guard=false;
        }else{a.intent=Intent::Chase;a.since=age;}
    }
    const bool chased=ahead<-.36&&aspect>.76&&gap<520.;
    a.tail=chased?std::min(3.,a.tail+dt):std::max(0.,a.tail-dt*2.);
    const bool crowded=gap<135.&&ahead>.78&&aspect<-.53&&a.cooling&&age-a.lastAttack>18.;
    const bool recycle=(a.quiet>(style==2?8.2:9.5)&&gap<850.)||
                       (a.tail>1.65&&a.quiet>6.8)||crowded;
    if(!a.resist&&(ahead<.67||crowded)&&a.intent!=Intent::Separate&&age>7.8&&age-a.separateUntil>(stuck?18.:5.6)&&recycle){
        a.intent=Intent::Separate;a.since=age;a.rise=vertical();a.startHeight=body.pos.z;
        a.hand=std::abs(sideError)>.09?std::copysign(1.,sideError):direction;
        a.heading=heading-a.hand*(crowded?.37:.26);a.lastAttack=age;
        a.separateUntil=age+(crowded?1.18:stuck?8.:chased?8.38:7.6);
        a.guard=crowded;
        ++a.breaks;
    }
    if(a.intent==Intent::Separate){
        if(age<a.separateUntil&&gap<688.){
            const double y=wrapped(a.heading-heading);
            const double desired=clamp(a.startHeight+a.rise*(a.guard?45.:40.),lower+105.,upper-95.);
            const double climb=clamp((desired-body.pos.z)*.0057-body.vel.z*.002,-.54,.59);
            pilotAim(y,climb,clamp(y*1.7,-1.17,1.17),1.06);
            if(body.heat>.93||body.hot)a.throttleTime=age+2.95;
            u.throttle=1.;u.boost=!a.guard&&age>a.throttleTime&&!body.hot;
            return true;
        }
        a.resist=true;a.intent=Intent::Cut;a.since=age;
        a.hand=std::abs(sideError)>.12?std::copysign(1.,sideError):a.hand;

    }
    if(!a.resist&&a.quiet<3.45&&!(age>7.5&&ahead>.68&&aspect>.6&&gap<700.))return false;
    const bool tracking=ahead>.65&&gap>80.;
    if(tracking&&std::abs(sideError)<.67){
        if(a.resist){a.resist=false;a.intent=Intent::Chase;a.since=age;a.lastChange=age;}
        const double r=cross(d,p.vel-body.vel).z/std::max(1800.,flat(d)*flat(d));
        const auto sight=body.camera().aimDir;
        const double y=wrapped(bearing(aim)-bearing(sight))+clamp(r*.44,-.29,.29);
        const double z=pitch(aim)+pitch(n)-pitch(sight)+(p.vel.z-body.vel.z-d.unit().z*dot(p.vel-body.vel,d.unit()))*.43/gap;
        pilotAim(y,clamp(z,-1.36,1.36),clamp(y*1.82,-1.31,1.31),1.06);
        u.throttle=a.jetPass&&gap<145.?-.58:1.;u.boost=false;
        return true;
    }
    if(a.resist&&age-a.since>7.)a.resist=false;
    const auto lead=curve(p.vel,a.turnRate,clamp(gap/250.,.32,1.42));
    const auto goal=d+lead;
    double y=wrapped(bearing(goal)-heading);
    if(std::abs(y)>2.24)y=std::copysign(std::abs(y),a.hand);
    else if(std::abs(y)>.43)a.hand=std::copysign(1.,y);
    const double verticalError=clamp(pitch(goal),-1.16,1.15);
    pilotAim(y,verticalError,clamp(y*2.62,-1.53,1.53),1.13);
    if(!body.cfg.legacyEnergy&&(age-defence.last<5.||(a.quiet>12.&&gap<575.))&&std::abs(y)>.45){
        u.throttle=-1.;u.boost=false;
    }else{
        u.throttle=1.;u.boost=gap>350.&&std::abs(y)>1.&&body.heat<.87&&!body.hot;
    }
    return true;
}

// Airshift practice pilot policy. Turn a pursuit into a crossing instead
// of waiting for a pursuer at matching speed to overtake. Never read
// opponents' control input, execute a teleport, or steer a shot.
bool Dogfight::defendTail(const Jet& p,double lower,double upper){
    using namespace spar;
    auto& a=plan;auto& b=defence;auto& u=input;
    const auto d=p.pos-body.pos,axis=d.unit(),f=body.rot.forward();
    const double gap=d.length(),aft=-dot(f,axis),aimed=-dot(p.rot.forward(),axis);
    const double closing=dot(body.vel-p.vel,axis);
    const double left=std::max(0.,body.pos.z-lower),room=std::max(0.,upper-body.pos.z);
    const bool hit=age-a.lastHit<.7;
    const bool threat=(window.visible&&gap<rack.front().spec(Weapon::Cannon25).range&&
                       aft>.42&&aimed>(style==2?.75:.82))||(hit&&aft>.04);
    const bool fresh=hit&&a.lastHit>b.reaction;
    // When stuck in repeated head-on passes, finish the inside turn
    // before breaking away again. A hit overrides this preference.
    const bool committed=!hit&&age-window.lastMerge<=3.&&a.quiet>=12.;
    const bool extended=a.intent==Intent::Separate&&aft>.62&&age-a.since>.85&&gap>235.;
    const bool start=!committed&&(threat||extended)&&age>=b.until&&(age-b.last>3.6||fresh);
    const auto chooseRise=[&](){
        if(left<210.||room<210.)return room>left?1.:-1.;
        if(std::abs(d.z)>30.)return d.z>0.?-1.:1.;
        return body.vel.z>0.?-1.:1.;
    };
    if(start){
        // Commit the side across the 180 degree bearing discontinuity.
        const double side=dot(axis,facing(body.viewHeading()+pi*.5));
        b.side=std::abs(side)>.10?std::copysign(1.,side):
               std::abs(body.rot.right().z)>.16?std::copysign(1.,-body.rot.right().z):direction;
        b.up=room>left?1.:-1.;b.last=age;b.until=age+4.9;b.reaction=a.lastHit;
        b.crossing=!hit&&closing>0.&&gap/closing<2.1&&gap>80.;
        a.jetPass=a.guard=false;a.resist=true;a.intent=Intent::Reverse;
        a.since=a.lastChange=age;a.hand=b.side;a.separateUntil=age;
        ++a.breaks;
    }
    if(b.until<0.)return false;
    if(a.intent!=Intent::Reverse||age>=b.until||aft<-.55||gap>1100.){
        b.until=-1.;
        if(a.intent==Intent::Reverse){
            a.resist=true;a.intent=Intent::Cut;a.since=age;a.lastChange=age;
            a.hand=b.side;
        }
        return false;
    }
    // Damage cancels a brake immediately. Change plane without alternating
    // roll at the machine-gun rate. Recheck terrain before every pull.
    if(fresh&&age-b.reaction>.68){
        b.crossing=false;b.reaction=age;
        b.up=left>220.&&room>220.?-b.up:chooseRise();
    }
    if(b.crossing&&(hit||closing<=0.||gap/closing>2.1||gap<60.||age-b.last>1.1))
        b.crossing=false;
    if(left<150.||room<150.)b.up=chooseRise();
    // The first pull changes plane immediately. Roll back toward the
    // horizon while preserving input direction in the current body axes.
    if(!b.crossing&&age-b.last<2.65){
        const double bank=std::atan2(-body.rot.right().z,body.rot.up().z);
        const double lean=b.up*b.side*.05;
        u.roll=spar::axis(1.88*wrapped(lean-bank)-.39*body.rollRate);
        u.pitch=spar::axis(b.up*1.7*std::cos(bank)+b.side*.14*std::sin(bank));
        u.yaw=spar::axis(b.side*.14*std::cos(bank)-b.up*1.7*std::sin(bank));
        u.throttle=1.;u.boost=!body.hot&&body.heat<.93;
        return true;
    }
    const bool press=hit||age-b.last<1.5;
    const bool canTighten=!hit&&gap>135.;
    const double bank=b.crossing?.83:press?1.15:1.46;
    const double tilt=b.crossing?.72:press?.47:.17;
    pilotAim(b.side,b.up*tilt,b.side*bank,style==2?1.18:style==1?1.1:1.);
    u.brake=false;
    // Tighten the second half of the turn. Trading all available
    // energy for radius while still in the gun cone would be too late.
    const bool tighten=canTighten&&age-b.last>.7;
    u.throttle=(b.crossing||tighten)?-1.:1.;
    u.boost=!b.crossing&&!tighten&&press&&!body.hot&&body.heat<.93;
    return true;
}

// Check the sidestep against both a continued turn and a roll-out. Only
// the local airframe is simulated ahead. No future inputs, motion edits,
// target aim or weapon selection are involved in this decision.
void Dogfight::chooseClearance(const Jet& p,double lower,double upper,double timeToPass){
    using namespace spar;
    const int steps=int(std::ceil(std::min(1.75,timeToPass+.22)/dt));
    const auto clearance=[&](double heading,double rise){
        auto flight=body;
        JetInput stick;
        stick.analogRoll=stick.analogPitch=stick.analogYaw=true;
        stick.throttle=1.;
        double room=1.e6;
        for(int i=1;i<=steps;++i){
            if((i-1)%4==0){
                const double yaw=wrapped(heading-flight.viewHeading());
                aimStick(flight,stick,yaw,rise*.73,clamp(yaw*1.2,-.52,.52),1.18);
            }
            flight.step(stick);
            if(i%3&&i!=steps)continue;
            const double t=i*dt;
            const auto line=p.pos+p.vel*t-flight.pos;
            const auto bend=p.pos+curve(p.vel,plan.turnRate,t)-flight.pos;
            room=std::min({room,line.length(),bend.length(),upper-flight.pos.z,flight.pos.z-lower});
            if(room<3.)break;
        }
        return room;
    };
    double best=clearance(plan.heading,plan.rise);
    if(best<28.){
        for(double hand:{-1.,1.})for(double rise:{-1.,1.}){
            const double heading=body.viewHeading()+hand*.59;
            const double room=clearance(heading,rise);
            if(room>best+1.){best=room;plan.rise=rise;plan.heading=heading;}
        }
    }
    defence.nextReview=age+.28;
}
