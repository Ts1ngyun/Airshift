// Included in namespace air after the flight model.
// The ASUE camera is the geometric reference for the sight and weapon ray.
// The baseline projection is rigid. frameView adds a damped chase orbit
// around the fuselage without changing magnification or weapon direction.
namespace camera_detail {

using namespace flight_detail;
using State=JetCameraState;
#include "ScoutSeat.inl"

// jet-camera.js:22-63. The transport has different curves with the same
// names. Its Jet-prefixed speed keys are normalised once by Tools/flight.py.
static void sampleRig(State& v,const Profile& f,double anglePitch,double bank,
                      double pitchRate,double rollRate,double yawRate,double weight=1.) {
    auto& r=v.rig;
    r.weight=damp(r.weight,weight,16);
    const double pitch=anglePitch/rad,roll=bank/rad;
    const double p=pitchRate/rad,q=rollRate/rad,y=yawRate/rad;
    const double up=std::cos(bank)*std::cos(anglePitch);
    const double right=-std::sin(bank)*std::cos(anglePitch),forward=std::sin(anglePitch);
    const double yawRoll=mix(f("JetYawRotationOffsetFromRoll",q),
        f("JetYawReverseRotationOffsetFromRoll",q)*f("JetYawReverseRotationOffsetFromRoll_PitchScalar",pitch),
        (std::max)(0.,-up));
    auto follow=[&](double& out,std::string_view speed,double value){out=damp(out,value,f(speed));};
    follow(r.yaw,"speed_YawRotationOffset",
           f("JetYawRotationOffsetFromYaw",y)+yawRoll+f("JetYawRotationOffsetFromUpRightCos",right));
    follow(r.roll,"speed_RollRotationOffset",f("JetRollRotationOffsetFromRoll",q));
    follow(r.pitch,"speed_PitchRotationOffset",f("JetPitchRotationOffsetFromUpUpCos",up));
    follow(r.springY,"speed_SpringOriginYOffset",f("JetSpringOriginYOffsetFromRollVel",q)+
           f("JetSpringOriginYOffsetFromUpRightCos",right)+f("JetSpringOriginYOffsetFromYawVel",y));
    follow(r.springZ,"speed_SpringOriginZOffset",f("JetSpringOriginZOffsetFromUpCos",up));
    const double bend=f("JetPitchRotationOffsetFromPitch",50*v.pitch/.79);
    r.chasePitch=bend*(bend>0?.046/14:.076/10)*f("JetPitchRotationOffsetFromPitch_RollScalar",q);

    follow(r.rightVelocity,"speed_FPPRightTargetOffsetWithAngularVelocity",
           f("FPPRightTargetOffsetWithAngularVelocity",y));
    follow(r.pitchTarget,"speed_FPPPitchTargetRotationOffset",f("FPPPitchTargetRotationOffset",pitch));
    follow(r.rollTarget,"speed_FPPRollTargetRotationOffset",f("FPPRollTargetRotationOffset",roll));
    follow(r.rollScalar,"speed_FPPRollTargetRotationScalarOffsetWithPitch",
           f("FPPRollTargetRotationScalarOffsetWithPitch",pitch));
    follow(r.pitchVelocity,"speed_FPPPitchVelocityTargetRotationOffset[0]",
           f("FPPPitchVelocityTargetRotationOffset[0]",p));
    follow(r.fppPitch,"speed_FPPCamPitchRotOffset",f("JetFPPCamPitchRotOffsetFromPitchAngle",pitch)+
           f("JetFPPCamPitchRotOffsetFromPitchVel",p));
    follow(r.fppYaw,"speed_FPPCamYawRotOffset",f("JetFPPCamYawRotOffsetFromYawVel",y));
    follow(r.fppRoll,"speed_FPPCamRollRotOffset",f("JetFPPCamRollRotOffsetFromRollAngle",roll)*
           f("JetFPPCamRollRotOffsetScalarFromPitchAngle",pitch)+f("JetFPPCamRollRotOffsetFromRollVel",q));
    follow(r.shoulderPitch,"speed_OverShoulderPitchRotationOffset",
           f("JetOverShoulderPitchRotOffsetFromPitchVel",p)*f("JetOverShoulderPitchRotOffsetScalarFromForwardUpCos",forward));
    follow(r.shoulderRoll,"speed_OverShoulderRollRotationOffset",
           f("JetOverShoulderRollRotOffsetFromRollVel",q)*f("JetOverShoulderRollRotOffsetScalarFromRightUpCos",right));
    follow(r.shoulderYaw,"speed_OverShoulderYawRotationOffset",f("JetOverShoulderYawRotOffsetFromYawVel",y));
}

// camera212.js:29-34. Several keys exist on only one of the two helicopters.
// A missing curve contributes exactly zero. Assemble the speed key on the stack.
template<std::size_t N>
static double seatCurve(const Profile& f,double& out,const char (&key)[N],double input) {
    const Curve& c=f.curve(key);
    if(c.points.empty())return 0.;
    char speed[6+N];
    std::memcpy(speed,"speed_",6);
    std::memcpy(speed+6,key,N);
    return out=damp(out,c(input),f(speed));
}

static void updateSeat(State& v,const Profile& f,const Jet& j,double anglePitch,double bank,double liftRpm) {
    using namespace flight_detail;
    if(!j.cfg.data210||!j.cfg.data212||!j.cfg.rotor64||!j.cfg.recorded) {
        v.seat={};v.rig={};
        return;
    }
    auto& s=v.seat;
    const double p=j.pitchRate/rad,y=j.yawRate/rad;
    if(j.cfg.aircraft==transport) {
        v.pitch=clip(j.pitchRate,.79);
        sampleRig(v,f,anglePitch,bank,j.pitchRate,j.rollRate,j.yawRate);
        const auto& r=v.rig;
        s.side=clip(-.003*r.yaw+.0001*r.springY,.034);
        s.up=clip(r.chasePitch*.24+.00015*r.springZ+.001*r.pitch,.032);
        s.eye={0,clip(r.rightVelocity*.006,.032),clip((r.pitchTarget+r.pitchVelocity+r.fppPitch)*.003,.022)};
        s.roll=clip((r.fppRoll-.55*r.rollTarget*r.rollScalar)*rad*.5,.056);
        s.yaw=clip(r.fppYaw*rad*.5,.023);
        return;
    }
    const double accel=(y-s.y)/dt,nod=(p-s.p)/dt;
    s.p=p;s.y=y;
    const double pitch=anglePitch/rad,up=std::cos(anglePitch)*std::cos(bank);
    s.eye.y=.01*(seatCurve(f,s.rightVelocity,"FPPRightTargetOffsetWithAngularVelocity",y)+
                 seatCurve(f,s.rightAcceleration,"FPPRightTargetOffsetWithAngularAcceleration",accel));
    s.eye.z=.01*(seatCurve(f,s.upVelocity,"FPPUpTargetOffset",j.vel.z)+
                 seatCurve(f,s.pitchAcceleration,"FPPPitchTargetOffsetWithAngularAcceleration",nod));
    s.eye.x=.01*seatCurve(f,s.pitchTarget,"FPPPitchTargetOffset",pitch);
    s.angle=seatCurve(f,s.pitchRotation,"FPPPitchTargetRotationOffset",pitch)*rad;
    s.side=clip(.00019*(seatCurve(f,s.sideBank,"RightTargetOffsetCurves[0]",bank/rad)+
                         seatCurve(f,s.sideYaw,"RightTargetOffsetCurveWithAngularVelocities[0]",y))+
                std::sin(bank)*.000065*seatCurve(f,s.sideTilt,"UpAngleTargetOffsetWithSide[0]",up),.045);
    s.up=clip(.00026*seatCurve(f,s.upSpeed,"UpTargetOffsetCurves[0]",j.vel.z)+
              .00008*seatCurve(f,s.upAngle,"UpAngleTargetOffset[0]",up)+
              .00007*seatCurve(f,s.lift,"HelicopterLiftRpmTargetOffsetCurve",liftRpm),.045);
    s.arm=-.005*seatCurve(f,s.forwardPitch,"ForwardTargetOffsetCurves[0]",pitch);
}

// jet-motion.js:25-39 and jet-cruise.js:115-130. The longitudinal shake
// channel would change the scale of the airframe. Only Y/Z enter the picture.
static void updateChase(State& v,const Profile& f,const Jet& j,double anglePitch,double bank,bool cruise,double wingWeight) {
    const double load=std::hypot(j.pitchRate-v.pitch,j.yawRate-v.turn,(j.rollRate-v.roll)*.54);
    v.shock=damp(v.shock,sat(load*2.7),load*2.7>v.shock?16:4.6);
    v.pitch=damp(v.pitch,j.pitchRate,9.5);
    v.turn=damp(v.turn,j.yawRate,8.5);
    v.roll=damp(v.roll,j.rollRate,7);
    if(wingWeight>0.&&j.cfg.cruise16==1)
        sampleRig(v,f,anglePitch,bank,j.pitchRate,j.rollRate,j.yawRate,wingWeight);
    else if(v.rig.weight>0) {
        v.rig.weight*=std::exp(-16*dt);
        if(j.cfg.cruise16!=1||!j.cfg.recorded||v.rig.weight<.001)v.rig={};
    }
    if(cruise||v.rush>.00001) {
        const bool on=cruise&&j.boost;
        v.rush=double(on)+(v.rush-double(on))*std::exp(-f("SpeedUpCameraShakeInterpSpeed")*dt);
        v.extraFov=f("SpeedUpExtraFOV")*f("SpeedUpExtraFOVChangeCurve",v.rush);
        if(on&&!v.wasBoosting)v.boostAge=0;
        v.boostAge=on||v.boostAge?(std::min)(.75,v.boostAge+dt):0.;
        v.wasBoosting=on;
    } else {
        v.rush=v.boostAge=v.extraFov=0;
        v.wasBoosting=false;
    }
    v.burn=damp(v.burn,double(j.boost),j.boost?6.5:4.3);
    v.shake=cruise&&v.boostAge>0?
        Vec3{0,f("SpeedUpCameraShakeYOffsetCurve",v.boostAge),f("SpeedUpCameraShakeZOffsetCurve",v.boostAge)}
        *(.01*v.rush):Vec3{};
    const double time=j.ticks*dt;
    v.shake+=Vec3{0,std::sin(time*39.7),std::sin(time*52.9+.9)}*(.021*v.shock);
}

} // namespace camera_detail

// flight.js:905-971. Call from steer after automatic levelling. bankChange
// and flat come from the attitude immediately before levelling. Velocity,
// boost and lift RPM are still those from the previous propulsion tick.
void Jet::opticsStep(double bankChange,double flat,bool idleInput,bool levelling) {
    using namespace flight_detail;
    const auto& f=data->profile(cfg.aircraft,cfg.legacyEnergy);
    auto& v=optics;
    const bool autoView=cfg.cameraReturn&&blend>0;
    if(autoView) {
        const double basis=wrap(bankChange-rollRate*dt);
        v.viewBank=wrap(v.viewBank+basis*(1-smooth(.12,.36,flat)));
    } else if(flat<.028||std::abs(bankChange)>pi/2)v.viewBank=wrap(v.viewBank+bankChange);

    const bool plane=cfg.aircraft==jet,recorded=plane&&cfg.recorded,cruise=useCruise16();
    const double weight=wingControl();
    const double fallback=damp(v.wingLag,clip(rawRoll*(recorded?.145:.102),recorded?.38:.255),recorded?6.8:9);
    const double live=weight>0.?damp(v.wingLag,f("JetRollRotationOffsetFromRoll",rollRate/rad)*rad,f("FollowJetLerpSpeedRoll_TPP")):fallback;
    v.wingLag=weight==1.?live:mix(fallback,live,weight);
    if(plane) {
        camera_detail::updateChase(v,f,*this,anglePitch,bank,cruise,weight);
        if(v.rig.weight>0)v.wingLag=damp(v.wingLag,v.rig.roll*rad,.1*v.rig.weight*f("FollowJetLerpSpeedRoll_TPP"));
    } else {
        // Null rotorMotion at spawn uses the explicit fallback of camera212.js:45.
        camera_detail::updateSeat(v,f,*this,anglePitch,bank,ticks<=1?3000.:liftRpm);
    }
    const bool inverted=!autoView&&!levelling&&std::cos(v.viewBank)<0;
    const bool idle=idleInput&&std::abs(rawRoll)+std::abs(turn)+std::abs(rawPitch)<.09;
    v.chaseIdle=autoView?clamp(v.chaseIdle+(idle&&std::abs(bank)>.04?dt:-3*dt),0,.9):0;
    const double lean=std::sin(bank)*f("follow")*(1-smooth(.36,.9,v.chaseIdle));
    const double follow=inverted?pi-lean:lean;
    const double horizon=recorded?0:blend;
    const double target=bank+wrap(follow-bank)*horizon;
    const double relative=wrap(v.viewBank-bank),error=wrap(target-bank-relative);
    double correction=error*(1-std::exp(-15*smooth(.028,.36,flat)*dt));
    if(autoView) {
        const double rate=15-11*smooth(.04,.22,std::abs(error));
        correction=clip(error*(1-std::exp(-rate*dt)),7*dt)*smooth(.006,.135,flat);
    }
    const double lagged=relative+correction;
    v.viewBank=wrap(bank+lagged*horizon-(1-blend)*v.wingLag*
                    (recorded?1:smooth(.045,.55,std::cos(anglePitch)))*cfg.follow*.01);
    v.riseLag=damp(v.riseLag,smooth(.15,1.8,pitchRate)*smooth(-.12,.68,anglePitch),7.4);
    v.armLag=damp(v.armLag,std::sin(bank-v.viewBank),5.25);
}

// flight.js:1172,1196-1211. Integrate the shortest twist increment through
// the +/-pi seam. The latch controls the destination, not the live button.
void Jet::opticsEnd(bool zooming,double prevZoom) {
    using namespace flight_detail;
    auto& v=optics;
    v.cameraLift=damp(v.cameraLift,clamp(-vel.z*.103,-1.53,1.88),6.4);
    const double twist=wrap(bank-v.viewBank);
    if(zoom>.0001) {
        const double track=v.hasTwist?v.twist+wrap(twist-v.lastTwist)*(1-prevZoom):twist;
        const double to=zooming?0:twist;
        v.twist=wrap(track+clip(wrap(to-track)*(1-std::exp(-13*dt)),dt*15));
    }
    v.hasTwist=zoom>.0001;
    v.lastTwist=twist;

    // The observer is not a child of the mesh. Use the earlier Airshift
    // horizon follow for rotorcraft, including its pole-crossing correction.
    // Damp the signed difference, never two wrapped Euler headings.
    const bool wing=cfg.aircraft==jet;
    const double lift=wing?smooth(.12,.94,blend):1.;
    const double goal=wing?mix(clip(.81*twist+.044*rollRate,.32),twist,lift):twist;
    // Attenuate the target, never a wrapped interpolated angle. A partial
    // follow cannot cause an instantaneous inversion when bank wraps at pi.
    const double gain=sat(cfg.follow*.01);
    const double bankGoal=gain*std::sin(goal)+smooth(.1,.95,gain)*(goal-std::sin(goal));
    const double delta=wrap(bankGoal-v.trailRoll);
    if(wing) {
        constexpr double omega=21.;
        const double acceleration=omega*omega*delta-2*omega*v.rollSpeed;
        v.rollSpeed=clip(v.rollSpeed+acceleration*dt,7.);
        v.trailRoll=wrap(v.trailRoll+v.rollSpeed*dt);
    }else{
        // opticsStep already damps horizon roll. A second body-space spring
        // made the horizon rock in the opposite direction on each reversal.
        v.trailRoll=wrap(v.trailRoll+clip(delta,7.*dt));
    }
    const double swing=wing?.069:cfg.aircraft==scout?.096:.105;
    v.trailPitch=damp(v.trailPitch,clip(-pitchRate*swing,wing?.083:.113),wing?9.:10.5);
    v.trailYaw=damp(v.trailYaw,clip(-yawRate*(wing?.065:.081),.094),9.5);
    // In the small cabin the acceleration tables have a strong impulse as
    // keys change direction. Settle that local pilot lean without moving aim.
    const double soft=cfg.aircraft==scout?10.:19.;
    v.softEye=mix(v.softEye,v.seat.eye,1.-std::exp(-soft*dt));
}

Vec3 Camera::viewAngles() const {
    // Do not interpolate three wrapped angles across a loop. Unpack the
    // interpolated quaternion only once, at the UE view boundary.
    const auto f=rot.forward(),r=rot.right(),u=rot.up();
    const double horizontal=std::hypot(f.x,f.y);
    const double yaw=horizontal>1.e-9?std::atan2(f.y,f.x):std::atan2(-r.x,r.y);
    const double bank=horizontal>1.e-9?std::atan2(-r.z,u.z):0.;
    return {std::atan2(f.z,horizontal)/rad,yaw/rad,bank/rad};
}

double Camera::hfov(double aspect) const {
    return 2*std::atan(aspect*std::tan(vfov*rad*.5))/rad;
}

bool Camera::project(Vec3 world,double width,double height,double& x,double& y) const {
    const Vec3 local=rot.conj().rotate(world-pos);
    if(local.x<=1.e-6 || width<=0 || height<=0 || !local.valid()) return false;
    const double focal=.5*height/std::tan(vfov*rad*.5);
    x=width*.5+height*offsetX+focal*local.y/local.x;
    y=height*(.5-offsetY)-focal*local.z/local.x;
    return std::isfinite(x)&&std::isfinite(y);
}

namespace camera_detail {

// f35n.js:173-181 and rotor-cabin.js:93-98 move a second, instrument-only
// camera in Three. UE has one world eye. Apply the inverse eye delta to the
// pre-aligned cabin in the local body frame, never to the horizon or ray.
struct Cabin {
    Vec3 eye{};
    double pitch=0, yaw=0, roll=0;
};
static Cabin pilotEye(const State& v,bool plane) {
    if(!plane)return {v.seat.eye,v.seat.angle,v.seat.yaw,v.seat.roll};
    const auto& r=v.rig;
    const bool rig=r.weight>0;
    const double roll=rig?(r.fppRoll-.55*r.rollTarget*r.rollScalar)*rad*.5:.061*v.roll+.065*v.turn;
    const double nod=rig?(r.pitchTarget+r.pitchVelocity)*.006:v.pitch*.059;
    const double lean=rig?r.rightVelocity*.007:-v.turn*.105;
    return {{0,clip(lean,.05),-clip(nod,.033)},0,0,clip(roll,.08)};
}
static void cabinPose(Camera& c,const State& prev,const State& now,double alpha,
                      bool plane,double headYaw,double headPitch,double gain) {
    const auto a=pilotEye(prev,plane),b=pilotEye(now,plane);
    const double k=gain*(1-c.zoom*.78);
    const double yaw=mix(a.yaw,b.yaw,alpha)*k,pitch=mix(a.pitch,b.pitch,alpha)*k,roll=mix(a.roll,b.roll,alpha)*k;
    const Quat neutral=Quat::euler(headYaw,headPitch-.021,0);
    const Quat eye=Quat::euler(headYaw-yaw,headPitch-.021+pitch,-roll);
    c.cabinRotation=(neutral*eye.conj()).unit();
    c.cabinShift=-c.cabinRotation.rotate(mix(a.eye,b.eye,alpha)*k);
}

// flight.js:144-176. Reconstruct an unshaken aim(s) using a single body
// sample. In UE coordinates (forward,right,up) = (-JS.z,JS.x,JS.y).
using Floor=std::function<double(double,double)>;
static void aboveGround(Vec3& eye,const Floor& floorAt) {
    if(floorAt)eye.z=(std::max)(eye.z,floorAt(eye.x,eye.y)+1);
}

static void aim(Camera& c,const State& prev,const State& now,double alpha,
                const Jet& j,const Profile* f,const Floor& floorAt,double base,double headGain) {
    const auto& cfg=j.cfg;
    const bool plane=cfg.aircraft==jet,shoulder=plane&&!j.pilot;
    const double blend=j.pilot?1:shoulder?0:c.zoom;
    auto read=[alpha](double from,double to){return mix(from,to,alpha);};
    auto rig=[&](double State::Rig::* key){return read(prev.rig.*key,now.rig.*key);};
    auto seat=[&](double State::Seat::* key){return read(prev.seat.*key,now.seat.*key);};
    auto twist=[&](const State& v){return v.hasTwist?v.twist:v.lastTwist*(1-blend);};
    const double bank=j.pilot?0:wrap(twist(prev)+alpha*wrap(twist(now)-twist(prev)));
    const Quat ref=(c.bodyRot*Quat::euler(0,-.029+.008*blend,-bank)).unit();
    c.aimDir=ref.forward();
    c.aimUp=ref.up();
    const Vec3 lateral=ref.right();
    const double tilt=std::cos(bank),side=std::sin(bank);
    const double follow=cfg.follow*.01,returnGain=1-smooth(.36,.9,read(prev.chaseIdle,now.chaseIdle));
    const double orbit=c.blend*follow*returnGain,cruise=plane?1-c.blend:0;
    const double followSeat=(1-blend)*follow*returnGain;
    c.sightY=seat(&State::Seat::up)*followSeat+
        (.11*(1-cruise)-orbit*(.154*(1-tilt)-.033*side*side))*(1-blend);
    c.sightX=seat(&State::Seat::side)*followSeat+
        (.014*side+.145*read(prev.armLag,now.armLag))*orbit*(1-blend);
    double arm=cfg.aircraft==scout?19.:cfg.aircraft==heavy?23.8:plane?27+16*cruise:38.;
    const bool rotor=cfg.aircraft==scout||cfg.aircraft==heavy;
    if(f&&rotor&&!j.pilot&&cfg.data210&&cfg.rotor64&&cfg.recorded) {
        // rotor64.js:35-41, shared arm in centimetres.
        const auto forward=c.bodyRot.forward();
        const double pitch=std::atan2(forward.z,std::hypot(forward.x,forward.y))/rad;
        const double length=(*f)("SpringLengthCurve_M1",pitch)-(*f)("SpringLengthCurve_M1",0);
        arm+=(.38*length-(*f)("SpringTargetOffsetXCurve_M1",pitch))*.01;
    }
    arm+=seat(&State::Seat::arm)*followSeat;
    const double focal=2*base*arm;
    const double over=cfg.recorded&&rotor?read(prev.riseLag,now.riseLag)*(.5+.5*tilt):0;
    const double cameraLift=read(prev.cameraLift,now.cameraLift);
    const double rise=(.09+.03*cruise+c.sightY-.082*over)*focal+cameraLift*follow;
    c.aimOrigin=c.bodyPos+c.aimUp*(rise*(1-blend)+.8*blend)+lateral*(focal*c.sightX)
                +c.aimDir*(-arm+(arm+2.4)*blend);
    if(j.pilot&&cfg.aircraft==scout&&!cfg.legacyScoutAxis)c.aimOrigin+=lateral*scoutPilotY;
    if(!shoulder||!cfg.recorded)aboveGround(c.aimOrigin,floorAt);
    const double weight=rig(&State::Rig::weight);
    if(j.pilot&&plane&&weight>0) {
        // jet-camera.js:80-89
        const double gain=weight*headGain*(1-c.zoom*.75);
        c.sightX-=gain*rig(&State::Rig::fppYaw)*.005;
        c.sightY+=gain*clip(rig(&State::Rig::fppPitch)*.004,.035);
    }
    if(!shoulder)return;

    // jet-motion.js:44-97. Keep the original virtual arm, including
    // the afterburner lens and dive arc, exclusively on the aiming side.
    const double pad=clamp(follow,0,1.35);
    const double yaw=read(prev.turn,now.turn);
    if(cfg.recorded) {
        const double burn=read(prev.burn,now.burn);
        const double pitch=clip(read(prev.pitch,now.pitch)/.79,1);
        const double normalLens=1+.39*follow;
        const bool cruise16=cfg.cruise16!=0&&!j.vertical&&c.blend==0;
        const double wide=cruise16||read(prev.rush,now.rush)>0?
            std::tan(std::atan(base*normalLens)+.5*rad*read(prev.extraFov,now.extraFov)*(std::min)(1.,follow))/base:
            normalLens+.095*burn*follow;
        const double normal=2*base*wide;
        const double distance=clamp(35/(normal/(1+.055*burn))+1.15,16.4,47);
        const double scale=normal*distance;
        c.sightX=.016*pad*clip(yaw/.38,1);
        c.sightY=.003+pad*pitch*(pitch>0?.046:.076);
        const double ride=clip(cameraLift,1.5)*.064*pad;
        const double drop=pad*pitch*(pitch>0?.036:.048);
        const double shift=scale*c.sightX*1.88+rig(&State::Rig::springY)*weight*pad*.01;
        const double lift=scale*(.081+drop)+ride+rig(&State::Rig::springZ)*weight*pad*.01;
        const double clearance=1.84+weight*(.14+std::abs(shift)*.34);
        c.aimOrigin=c.bodyPos-c.aimDir*distance+c.aimUp*(std::max)(clearance,lift)+lateral*shift;
    }
    const double t=smooth(0,1,c.zoom);
    if(t>0) {
        const double down=smooth(.06,.96,-c.aimDir.z);
        const Vec3 eye=c.bodyPos+c.aimDir*(-.5+2.87*down)+lateral*(-1.19+.12*down)+c.aimUp*(1.24-.50*down);
        c.aimOrigin=mix(c.aimOrigin,eye,t)+c.aimUp*(std::sin(t*pi)*1.35);
        c.sightY*=1-t;c.sightX*=1-t;
        if(cfg.recorded)c.sightX+=.065*t*follow*smooth(0,1,c.blend)*clip(yaw/.741,1);
    }
    if(cfg.recorded&&weight>0) {
        // jet-camera.js:65-78. Roll only rotates the source up vector.
        const double close=pad*weight*t;
        c.sightX=mix(c.sightX,clip(-rig(&State::Rig::yaw)*.0053,.07)*pad*(1-t),weight);
        c.sightY=mix(c.sightY,(.003+pad*(rig(&State::Rig::chasePitch)+rig(&State::Rig::pitch)*.002))*(1-t),weight);
        c.sightX-=close*.006*rig(&State::Rig::shoulderYaw);
        c.sightY+=close*.005*rig(&State::Rig::shoulderPitch);
        const double roll=close*rig(&State::Rig::shoulderRoll)*rad*.35;
        if(roll)c.aimUp=(ref*Quat::euler(0,0,roll)).up();
    }
    aboveGround(c.aimOrigin,floorAt);
}

} // namespace camera_detail

void Jet::frameView(Camera& c,double alpha) const {
    if(c.rear)return;
    const auto& a=previous.lens;
    const auto& b=optics;
    const double t=sat(alpha);
    const double lens=std::tan(c.vfov*.5*rad);
    const bool plane=cfg.aircraft==flight_detail::jet;
    const bool light=cfg.aircraft==flight_detail::scout;
    const double gain=clamp(cfg.follow*.01,0.,1.5);
    const double blendZoom=smooth(0.,1.,c.zoom);
    if(c.pilot) {
        if(light){
            // Smooth only the visual instrument mount. Keep the first frame
            // of every seat cut aligned to actual body bank and pitch.
            const auto soft=mix(a.softEye,b.softEye,t);
            const double k=gain*(1.-c.zoom*.78);
            c.cabinShift=-c.cabinRotation.rotate(soft*(.46*k));
        }
        return;
    }
    const double weight=(1.-blendZoom)*gain;
    if(weight<=1.e-9)return;
    const double twist=a.trailRoll+t*std::remainder(b.trailRoll-a.trailRoll,2.*pi);
    const double yaw=mix(a.trailYaw,b.trailYaw,t)*weight;
    const double pitch=mix(a.trailPitch,b.trailPitch,t)*weight;
    const Quat swivel=Quat::euler(yaw,pitch,-twist*(1.-blendZoom));
    const auto local=c.bodyRot.conj().rotate(c.pos-c.bodyPos);
    const double separation=plane?.145:light?.34:cfg.aircraft==flight_detail::heavy?.10:.065;
    // Follow the aircraft about a fixed pivot. The camera arm is longer
    // on the scout to keep the rotor out of the centre of the sight.
    const auto arm=local*(1.+separation*sat(gain)*(1.-blendZoom));
    c.rot=(c.bodyRot*swivel).unit();
    c.pos=c.bodyPos+c.rot.rotate(arm);
    const auto mark=c.rot.conj().rotate(c.aimOrigin-c.pos+c.aimDir*300.);
    if(mark.x<=.01)return;
    // Lean and heave are bounded relative to the sight. As in the footage,
    // the aircraft may roll under it. The ray remains the weapon's real ray.
    const double moving=sat(weight);
    const double x=plane?c.sightX-.21*yaw:
        c.sightX*.54-.22*yaw;
    const double y=plane?c.sightY-.18*pitch:
        (.050+.42*(c.sightY-.11)-.18*pitch);
    c.sightX=mix(c.sightX,x,moving);
    c.sightY=mix(c.sightY,y,moving);
    c.offsetX=c.sightX-.5*mark.y/(mark.x*lens)+c.pulseX;
    c.offsetY=c.sightY-.5*mark.z/(mark.x*lens)+c.pulseY;
}

Camera Jet::camera(double alpha,const std::function<double(double,double)>& floorAt,double viewAspect,double externalHfov) const {
    using namespace flight_detail;
    const double a=bounded(alpha,0,1,1);
    const auto& b=previous;
    Camera c;
    c.bodyPos=mix(b.pos,pos,a);c.bodyRot=slerp(b.rot,rot,a);
    c.pitchRate=mix(b.pitchRate,pitchRate,a);c.rollRate=mix(b.rollRate,rollRate,a);
    c.yawRate=mix(b.yawRate,yawRate,a);c.blend=mix(b.blend,blend,a);
    c.pilot=pilot&&!rear;
    c.rear=rear;
    // Cut directly to the new seat. Never blend the two eyes or carry a
    // chase horizon into the first cockpit frame, even mid-roll.
    const double t=b.pilot!=pilot?1:a;
    c.zoom=mix(b.zoom,zoom,t);
    const double headYaw=mix(b.lookYaw,lookYaw,t),headPitch=mix(b.lookPitch,lookPitch,t);
    const double headGain=cfg.follow*.01*(1-sat(std::hypot(headPitch,headYaw)*2));
    // ASUE settings.js:98 supports 45..110. Retain 35 for old presets
    // and the original motion test's extra narrow-angle stress case.
    const double requested=bounded(cfg.fov,35,110,65);
    const double sightLens=std::tan(.5*requested*rad);
    // Rectilinear optics. Keep the requested vertical FOV at 16:9 and 4:3.
    // At ultrawide aspect ratios use a bounded horizontal field. User-selected
    // wide lenses remain selectable. The viewport never scales one axis alone.
    const double aspect=bounded(viewAspect,.25,8.,16./9.);
    const double halfWidth=(std::max)(std::tan(47.*rad),sightLens*(16./9.));
    // At 32:9 the 94-degree fit requires 33.56 vertical degrees. A
    // 35-degree floor would undo the horizontal guard on that display.
    // A third-person override belongs to the picture. Camera aim() still
    // uses the calibrated sightLens so changing the slider cannot steer fire.
    const bool exterior=!c.pilot&&externalHfov>=80.&&externalHfov<=120.;
    const double base=exterior?std::tan(externalHfov*rad*.5)/aspect:
                              clamp(halfWidth/aspect,std::tan(16.*rad),sightLens);
    const double fov=2.*std::atan(base)/rad;
    c.baseLens=base;
    const bool plane=cfg.aircraft==jet;
    const auto* f=data&&cfg.aircraft>=0&&cfg.aircraft<4?&data->profile(cfg.aircraft,cfg.legacyEnergy):nullptr;
    camera_detail::aim(c,b.lens,optics,a,*this,f,floorAt,sightLens,headGain);

    // The visual camera retains the motion fix: stationary body-relative
    // geometry at every user-selected zoom setting. The world and body use
    // a common focal length, even when the virtual ASUE arm changes length.
    const double nominal=cfg.aircraft==scout?19.:cfg.aircraft==heavy?23.8:38.;
    const double minimumLens=std::tan(22.5*rad);
    const double normalLens=std::tan(.5*65*rad);
    const double followEnvelope=clamp(cfg.follow*.01,1.,1.5);
    // An inverted transport can combine the entire .154*(1-cos bank)
    // orbit with camera212's .032 vertical seat limit. At follow >100%
    // preserve the ratio of the default to remaining lower half-frame.
    constexpr double lower=.5+.11, travel=2*.154+.032;
    const double envelope=cfg.aircraft==transport?
        (lower-travel)/(lower-travel*followEnvelope):followEnvelope;
    const double distance=plane?clamp(3.61+15.325/base,16.4,exterior?84.:47.):
        nominal*(std::max)(1.,normalLens/base)*envelope;
    // The reference now points .029 rad below the fuselage in chase.
    // Preserve the former clearance at the fuselage station by adding
    // that fixed slope over the fixed arm. This depends only on FOV.
    // flight.js:161-169 splits rotor framing into a .09 rise and a .11
    // chase offset. Limit the full .20 rise to the original 45-degree
    // framing envelope while retaining the .11 chase line on wider lenses.
    // This leaves room for a full inverted chase offset without a live crop.
    const double rise=(std::max)(.11*base,.20*minimumLens);
    // For the jet at the wide end of settings.js:98, the open lift fan
    // can overtake the fixed 4.05 m chase height during shoulder entry.
    // Keep at least the source's neutral framing: jet-motion.js:50,64,73
    // with default follow=100%, no boost, no pitch/drop, no ride.
    const double jetNeutral=.081*2*base*(1+.39)*distance;
    const double neutralHeight=plane?(std::max)(4.05,jetNeutral):2*rise*nominal;
    const Vec3 chase{-distance,0,neutralHeight+distance*std::tan(.029)};
    if(rear) {
        // flight.js:178-197. Rear is a cut to the opposite side of the
        // same rigid follow rig. The forward targeting reference survives.
        c.rot=(c.bodyRot*Quat::euler(pi,0,0)).unit();
        const double radius=chase.length();
        c.pos=c.bodyPos-c.rot.forward()*radius+c.rot.up()*(radius*.13);
        camera_detail::aboveGround(c.pos,floorAt);
        c.vfov=fov;
        return c;
    }
    Vec3 arm=chase;
    double lens=base;
    if(pilot||!plane) {
        // A seat cut is not a zoom. A former 21 degree boost to the cockpit
        // lens stretched the sky and terrain at the edge of the frame.
        const double initial=fov;
        const bool optical=cfg.data210&&cfg.data212&&cfg.opticalZoom>=2&&cfg.opticalZoom<=5;
        lens=optical?std::tan(initial*rad*.5)/(1+(cfg.opticalZoom-1)*c.zoom):
                     std::tan(initial*(1-c.zoom*.49)*rad*.5);
        if(pilot) {
            // Keep the authored eye clear of the chair. The combat view
            // lets the dark console fall below the lower edge, instead of
            // pulling the pilot back to fit an entire instrument screen.
            // Fixed in local space, independent of zoom, aspect or pitch.
            constexpr double lower[]={.042,.026,.035,.032};
            c.cabinFit.z=-lower[std::clamp(cfg.aircraft,0,3)];
            const double side=cfg.aircraft==scout&&!cfg.legacyScoutAxis?camera_detail::scoutPilotY:0.;
            arm=plane?Vec3{4.8613633,0,.83875435}:Vec3{2.4,side,.8};
            if(cfg.data210&&(plane||cfg.data212))
                camera_detail::cabinPose(c,b.lens,optics,a,plane,headYaw,headPitch,headGain);
        }
    } else {
        const double view=smooth(0,1,c.zoom);
        const Vec3 shoulder{-.5,-1.19,1.24};
        arm=mix(chase,shoulder,view)+Vec3{0,0,std::sin(view*pi)*1.35};
        lens=mix(base,base*.55,view);
    }
    c.pos=c.bodyPos+c.bodyRot.rotate(arm);
    c.rot=(c.bodyRot*Quat::euler(headYaw,headPitch,0)).unit();
    c.vfov=2*std::atan(lens)/rad;

    // Match the ASUE projected mark at 300 m in the unglanced frame.
    // A glance changes only the rendered basis, never the physical sight.
    const Vec3 reference=c.bodyRot.conj().rotate(c.aimOrigin-c.bodyPos+c.aimDir*300)-arm;
    c.offsetX=c.sightX;c.offsetY=c.sightY;
    if(reference.x>1.e-6) {
        c.offsetX-=.5*reference.y/(reference.x*lens);
        c.offsetY-=.5*reference.z/(reference.x*lens);
    }
    if(cfg.shake&&!looking) {
        // Preserve the existing two-pixel cap at 1080p. No FOV, longitudinal,
        // rotational or independent body vibration enters the view.
        const Vec3 pulse=mix(b.lens.shake,optics.shake,a);
        const double scale=(1-c.zoom)*(pilot?.2:1.)/(std::max)(36.,540.*pulse.length());
        c.pulseX=-scale*pulse.y;c.pulseY=-scale*pulse.z;
        c.offsetX+=c.pulseX;c.offsetY+=c.pulseY;
    }
    return c;
}
