#include "Drills.h"
#include "AADriveFields.h"
#include "Loadout.h"
#include <algorithm>
#include <cmath>
namespace air {
namespace practice {
double yawOf(Vec3 v){return std::atan2(v.y,v.x);}
double pitchOf(Vec3 v){return std::atan2(v.z,std::hypot(v.x,v.y));}
double turn(double radians){return std::remainder(radians,pi*2.);}
// The physical wheel centres are in the supplied LAV-AA display mesh.
// Vehicle speed units, terrain damping and torque delivery are practice fits.
constexpr double axles[]={3.126960,1.182257,-1.411388,-3.192034};
constexpr double halfTrack=1.883236,span=axles[0]-axles[3];
double depression(double yaw){
    using namespace driveFields;
    const double theta=turn(yaw)/rad;
    for(int i=1;i<9;++i)if(theta<=azimuth[i])
        return rad*mix(lower[i-1],lower[i],(theta-azimuth[i-1])/(azimuth[i]-azimuth[i-1]));
    return lower[8]*rad;
}
int transmission(int current,double v){
    if(std::abs(v)<.15)return 0;
    if(v<0.)return -1;
    const auto kph=3.6*v;
    current=std::clamp(current,1,5);
    while(current<5&&kph>=driveFields::up[current-1])++current;
    while(current>1&&kph<driveFields::down[current-1])--current;
    return current;
}
double approach(double x,double end,double change){return x+clamp(end-x,-change,change);}
Vec3 plane(Vec3 p){return {p.x,p.y,0};}
Vec3 face(double a){return {std::cos(a),std::sin(a),0};}
double altitude(const Terrain& land,Vec3 p){return land.wheelSurface(p.x,p.y);}
Target vehicle(Unit type,int id,Vec3 p,double yaw){
    Target t;t.kind=type;t.id=id;t.rot=Quat::euler(yaw,0,0);
    t.pos=p;t.radius=type==Unit::Runner?3.3:4.;t.vehicleHull=true;
    return t;
}
void stash(Target& t){
    t.priorPos=t.pos;t.priorRot=t.rot;t.hasPrior=true;
}
constexpr double stripYaw=8*rad,arc=15.,straight=362.;
// The three existing landing surfaces in Iceland.airmap, in world metres.
// Keep the caldera's authored bearing: its oblong opening admits the longest
// truck and the cradle on this axis. The other two pads face along the ledge.
struct LandingSite {double x,y,bearing;};
constexpr LandingSite icelandSites[]={
    {126.69515625,-560.8290625,325.7313766479492*rad},
    {480.3,117.7,144.*rad},
    {299.56,-469.20,219.*rad} // Open rock shelf southeast of the radio mast.
};
constexpr double length=straight*4.+2*pi*arc;
Vec3 runwayPoint(double along,double& az){
    double x=0,y=0;
    double s=std::fmod(along+straight,length);
    if(s<=2.*straight){az=0.;x=s-straight;y=-arc;}
    else if((s-=2.*straight)<=pi*arc){
        az=s/arc;x=straight+std::sin(az)*arc;y=-std::cos(az)*arc;
    }else if((s-=pi*arc)<=2.*straight){az=pi;x=straight-s;y=arc;}
    else{az=pi+(s-2.*straight)/arc;x=-straight+std::sin(az)*arc;y=-std::cos(az)*arc;}
    az+=stripYaw;
    return Training::strip+Quat::euler(stripYaw,0,0).rotate({x,y,0});
}
// Only the two flat straightaways are valid entry lanes. Rank by
// separation from both the wreck and the previous spawn, then use a
// deterministic seed to vary the lane and the distance. No live RNG consumed.
double nextLane(Vec3 wreck,double previous,Vec3 pilot,std::uint32_t seed,int count){
    double az=0.,best=-1.e9,selected=0.;
    const Vec3 last=runwayPoint(previous,az);
    uint32_t state=seed+uint32_t(count)*0x9e3779b9u;
    for(int k=-14;k<=14;++k){
        const double x=k*25.;
        const double candidate=x<=0.?x+length:2.*straight+pi*arc-x;
        // Face the long part of the straight after spawning.
        const auto p=runwayPoint(candidate,az);
        // A moving target may have crossed the whole runway before it
        // died. Exclude the old start as well as the wreck. Keep a metre
        // in hand for the first movement tick, even at 85 km/h.
        const auto fromLast=plane(p-last).length(),fromPilot=plane(p-pilot).length();
        if(plane(p-wreck).length()<Drills::minRelocation+1.||fromLast<45.||fromPilot<25.)continue;
        state=1664525u*state+1013904223u;
        const double rank=std::min(280.,fromLast)+std::min(320.,fromPilot)*.32+(state>>16)*(112./65536.);
        if(rank>best){best=rank;selected=std::fmod(candidate,length);}
    }
    return selected;
}
} // namespace practice

const char* Drills::stage(Phase p){
    switch(p){
        case Phase::Approach:return "高空进近";
        case Phase::Attack:return "俯冲攻顶";
        case Phase::Climb:return "复飞拉高";
        case Phase::Commit:return "压低强攻";
        case Phase::Withdraw:return "脱离爬升";
        case Phase::Recover:return "盲区快修";
    }
    return "";
}
const char* Drills::resultName(Result r){
    switch(r){
        case Result::Intercept:return "空投拦截成功";
        case Result::Touchdown:return "载具已落地";
        case Result::Defended:return "防空成功";
        case Result::Lost:return "载具被击毁";
        default:return "训练中";
    }
}

double Drills::fall(double elapsed){
    // 10 s of steady descent, then 1.5 s of reverse thrust. Velocity and position
    // are continuous at ignition, with zero vertical speed at wheel contact.
    constexpr double rate=20.;
    const double t=clamp(elapsed,0.,flight);
    const double left=flight-t;
    return t<=descent?rate*(descent-t+.5*burn):.5*rate*left*left/burn;
}
void Drills::reset(const Options& o,const Terrain& land,std::vector<Target>& list){
    using namespace practice;
    *this={};mode=o.course;list.clear();oldSight=o.legacy211||o.legacyFlight;
    dualLens=!o.legacy213&&!oldSight;exteriorFov=o.training.aaFov;
    centredSight=aa()&&dualLens&&!o.legacy214&&!o.legacy215;
    const auto& settings=o.training;
    target=aa()?Unit::Heavy:type(settings.type(mode));
    const bool jet=o.aircraft==0;
    const bool iceland=delivery()&&settings.iceland&&land.imported();
    if(iceland){
        const auto& site=icelandSites[settings.location];
        pad={site.x,site.y,0.};
    }else{
        pad=settings.landscape(mode)?Training::island:Training::strip;
        if(delivery()&&settings.location==2)pad.x+=6.5;
    }
    pad.z=altitude(land,pad);
    if(iceland&&settings.location==2){
        // Use the axle span and track to fit the wheel plane on the ledge.
        // The antenna and its crossbars stay outside the descent corridor.
        const auto bearing=icelandSites[2].bearing;
        const auto grade=[&](Vec3 offset){
            return (altitude(land,pad+offset)-altitude(land,pad-offset))/(2.*offset.length());
        };
        hullPitch=std::atan(grade(face(bearing)*3.2));
        hullBank=-std::atan(grade(face(bearing+pi*.5)*1.9)*std::cos(hullPitch));
        // Clearance is perpendicular to the wheel plane. Convert its height
        // to the vertical offset at the vehicle's fixed horizontal centre.
        pad.z+=clearance(target)*(1./(std::cos(hullPitch)*std::cos(hullBank))-1.);
    }else if(iceland){
        // At the coast a shallow ridge runs under the centre of the load.
        // Seat on its crest instead of embedding the inner track in the mesh.
        for(double x:{-.75,.75})for(double y:{-.75,.75})
            pad.z=std::max(pad.z,altitude(land,pad+Vec3{x,y,0.}));
    }
    focus=pad;
    if(strike()){
        double bearing=0;
        focus=runwayPoint(0.,bearing);
        focus.z=altitude(land,focus)+clearance(target);
        list.push_back(vehicle(target,vehicleId,focus,bearing));
        // Put the runway across the sight so lateral lead matters immediately.
        yaw=stripYaw+pi*.5;
        start=focus-face(yaw)*(o.legacyFlight?(jet?824.:519.):(jet?1250.:820.));
        start.z=pad.z+(jet?262.:249.);
        // Put the target by the fuselage, not behind it. The runway is
        // still perpendicular to the initial line to the practice target.
        yaw+=6.*rad;
        pitch=(o.legacyFlight?(jet?-10.:-13.):(jet?-7.:-10.))*rad;speed=jet?88.:0.;
        rolling=settings.moving?settings.speed/3.6:0.;
        list.front().vel=face(bearing)*rolling;
        return;
    }
    if(delivery()){
        wait=releaseDelay;called=!settings.manual;
        focus=pad+Vec3{0,0,clearance(target)};
        if(settings.location==0){
            yaw=0.;start=pad-Vec3{jet?235.:82.,0.,0.};
            start.z=pad.z+(jet?777.:539.);pitch=-12.*rad;
        }else if(settings.location==2){
            yaw=iceland?240.*rad:0.;start=pad-face(yaw)*(jet?843.:134.);
            start.z=iceland?pad.z-(jet?59.:4.):(jet?133.:192.);
            pitch=(jet?8.:9.)*rad;
        }else{
            yaw=iceland?215.*rad:stripYaw;start=pad-face(yaw)*(jet?820.:350.);
            start.z=pad.z+(jet?337.:289.);pitch=jet?-8.*rad:-6.*rad;
        }
        speed=jet?87.:0.;
        return;
    }
    if(aa()){
        groundPoint=pad;
        setControl(settings.takeover,settings.leadMode);
        standoff=settings.standoff;evasive=settings.evasive&&!standoff;
        heavyMax=settings.heavyHealth>0?double(settings.heavyHealth):100.;
        priorPos=start=pad+Vec3{0,0,clearance(Unit::AA)};
        Target t;t.kind=Unit::Heavy;t.id=attackerId;t.radius=5.2;t.useHull=true;
        t.unlimited=settings.heavyHealth==0;t.hp=heavyMax;
        archiveRoute=o.legacyFlight;reactive=!o.legacy213&&!o.legacy211&&!archiveRoute;evadeSkill=std::clamp(o.difficulty,0,2);
        levelExit=centredSight&&reactive;
        entry=archiveRoute?822.:1200.;
        t.pos=pad+Vec3{entry,0.,544.};t.vel={-42.,0.,0.};
        side=(o.seed&1)?1.:-1.;
        level=544.;attackHeading=pi;attitude=-13.*rad;
        if(standoff){
            level=desiredHeight=425.;
            const double dz=level-clearance(Unit::AA);
            t.pos=pad+Vec3{std::sqrt(875.*875.-dz*dz),0.,level};
            t.vel={0.,side*31.,0.};
            attitude=pitchOf(start-t.pos);
        }
        t.rot=Quat::euler(attackHeading,attitude,0.);
        list.push_back(t);focus=t.pos;
        gap=(t.pos-start).length();
        gunPitch=demandPitch=pitchOf(t.pos-start);
        priorGun=Quat::euler(0.,gunPitch,0.);
        totalElevation=gunPitch;
    }
}
void Drills::armOpponent(const Ordnance& own,std::uint32_t seed){
    if(!aa()&&!(delivery()&&target==Unit::AA&&!oldSight))return;
    attacker.assign(1,own);
    auto& rack=attacker.front();
    rack.mount(aa()?Unit::Heavy:Unit::AA);
    // A player's personalised weapons never change the opposing aircraft.
    rack.configure(true,true,false,1,100,100,100,true,true,true,true,false,false,oldSight);
    rack.configureFeel({});rack.reset(seed^0xaab055U);
    if(delivery()){
        player.resize(1);
        player[0].id=playerId;player[0].useHull=true;player[0].unlimited=true;
        leadMode=2;
        return;
    }
    rack.durability(int(heavyMax));
    player.assign(1,practice::vehicle(Unit::AA,playerId,start,heading));
    player[0].unlimited=own.unlimited;
}
void Drills::moveTarget(const Options& o,const Terrain& land,Target& t){
    using namespace practice;
    stash(t);
    const double position=std::fmod(leg+straight,2.*straight+pi*arc);
    const double straightLeft=std::max(0.,2.*straight-position);
    // Brake into the two hairpins on the apron, then return to requested speed.
    const double cap=std::sqrt(8.*8.+8.*straightLeft);
    const double wanted=o.training.moving?std::min(o.training.speed/3.6,cap):0.;
    rolling=wanted>0.?approach(rolling,wanted,(rolling>wanted?4.8:3.6)*dt):0.;
    leg=std::fmod(leg+rolling*dt,length);
    double az=0.;t.pos=runwayPoint(leg,az);t.rot=Quat::euler(az,0.,0.);
    if(t.kind==Unit::AA){
        // Unwrapped travel keeps wheel phase continuous at the lap seam.
        priorDistance=rollDistance;rollDistance+=rolling*dt;
        priorSteer=steer;
        const double headingChange=turn(az-yawOf(t.priorRot.forward()));
        const double angle=rolling>.001?std::atan(headingChange*span/(rolling*dt)):0.;
        steer=approach(steer,clamp(angle/(driveFields::front*rad),-1.,1.),driveFields::rise*dt);
    }
    t.pos.z=altitude(land,t.pos)+clearance(t.kind);
    t.vel=(t.pos-t.priorPos)/dt;focus=t.pos;
}
Vec3 Drills::barrelPivot(Vec3 p,Quat chassisRot,double az)const{
    return p+chassisRot.rotate(pivot+Quat::euler(az,0.,0.).rotate(breech));
}
Vec3 Drills::aimDir(const Jet& j)const{
    return j.rot.rotate(Quat::euler(gunYaw,gunPitch,0.).forward());
}
double Drills::maxElevation(const Jet& j)const{
    // Maximum along the current azimuth can occur before the mechanical stop
    // when a pitched chassis carries the gun past vertical.
    const auto forward=j.rot.rotate(practice::face(gunYaw));
    const auto up=j.rot.up();
    const double local=clamp(std::atan2(up.z,forward.z),0.,driveFields::upper*rad);
    return practice::pitchOf(forward*std::cos(local)+up*std::sin(local));
}
void Drills::chassis(Jet& j,const Terrain& land,Vec3 p){
    using namespace practice;
    const auto f=face(heading),right=face(heading+pi*.5)*halfTrack;
    // Least-squares support plane from all eight contact patches. A single
    // raised wheel no longer tilts the vehicle like an entire axle.
    double sx=0.,sxx=0.,sz=0.,sxz=0.,crossSlope=0.;
    for(double x:axles){
        const auto axle=p+f*x;
        const auto l=altitude(land,axle-right),r=altitude(land,axle+right);
        const auto mid=.5*(l+r);
        sx+=x;sxx+=x*x;sz+=mid;sxz+=x*mid;crossSlope+=l-r;
    }
    const auto gradient=(sxz-.25*sx*sz)/(sxx-.25*sx*sx);
    const double fore=std::atan(gradient);
    const double bankAngle=std::atan2(crossSlope,8.*halfTrack);
    const double damping=1.-std::exp(-22.*dt);
    hullPitch=mix(hullPitch,fore,damping);hullBank=mix(hullBank,bankAngle,damping);
    groundPoint=p;groundPoint.z=.25*(sz-gradient*sx);
    j.rot=Quat::euler(heading,hullPitch,hullBank);
    j.pos=groundPoint+j.rot.up()*clearance(Unit::AA);
    j.vel=(j.pos-priorPos)/dt;
}
void Drills::driveFrame(Jet& j,const JetInput& input,const Terrain& land){
    using namespace practice;
    priorPos=j.pos;
    const double throttle=clamp(input.throttle,-1.,1.);
    const double wheel=clamp(input.yaw,-1.,1.);
    const bool increasing=std::abs(wheel)>std::abs(steer)&&wheel*steer>=0.;
    steer=approach(steer,wheel,(increasing?driveFields::rise:driveFields::fall)*dt);
    // 70 is the supplied MaxVelocity entry. km/h conversion, resistance,
    // wheelbase and reverse limit are practice fits, not a telemetry trace.
    const double maxForward=driveFields::maxVelocity/3.6,maxReverse=7.8;
    const double requested=input.brake?0.:throttle*(throttle<0?maxReverse:maxForward);
    const bool brake=input.brake||requested*driveSpeed<0.;
    const double accel=brake?10.6:requested==0.?2.6:std::abs(requested)<std::abs(driveSpeed)?5.:4.2;
    driveSpeed=approach(driveSpeed,requested,accel*dt);
    if(!input.brake&&std::abs(driveSpeed)>.1)driveSpeed-=std::sin(hullPitch)*5.2*dt;
    driveSpeed=clamp(driveSpeed,-maxReverse,maxForward);
    const double steerArc=.5*(std::tan(steer*driveFields::front*rad)+std::tan(steer*driveFields::middle*rad))/span;
    const double turnLimit=std::min(.86,10.5/std::max(1.,std::abs(driveSpeed)));
    const double turnSpeed=clamp(driveSpeed*steerArc,-turnLimit,turnLimit);
    const double oldHeading=heading;heading=turn(heading+turnSpeed*dt);
    Vec3 next=groundPoint+face(heading)*(driveSpeed*dt*std::cos(hullPitch));
    const auto blocked=[&](Vec3 q){
        const double z=altitude(land,q);q.z=z+2.;
        return z<1.5||std::abs(z-groundPoint.z)>4.8||land.insideBuilding(q,2.3);
    };
    const auto axle=face(heading)*3.4,rim=face(heading+pi*.5)*1.93;
    if(blocked(next+axle-rim)||blocked(next+axle+rim)||blocked(next-axle-rim)||blocked(next-axle+rim)){
        next=groundPoint;driveSpeed=0.;heading=oldHeading;
    }
    chassis(j,land,next);
    rollDistance+=driveSpeed*dt;
}
#include "GunnerControl.inl"
void Drills::drive(Jet& j,const JetInput& input,const Options& o,const Terrain& land,Weapon w){
    using namespace practice;
    priorPos=j.pos;priorRot=j.rot;oldZoom=zoom;
    priorSteer=steer;priorDistance=rollDistance;
    priorGun=j.rot*Quat::euler(gunYaw,gunPitch,0.);
    if(input.mode&&!modeDown&&!o.training.takeover)leadMode=(leadMode+1)%3;
    modeDown=input.mode;
    if(input.view&&!viewDown)optics=!optics;
    viewDown=input.view;
    // External RMB is inert, including scope sensitivity, servo selection
    // and the interpolated frame on the way out of a magnified seat.
    aiming=input.zoom&&(!dualLens||optics);
    if(dualLens&&!optics)oldZoom=zoom=0.;
    else zoom=approach(zoom,aiming?1.:0.,dt*7.);
    const double oldHeading=heading;
    steering=input;steering.zoom=aiming;
    driveFrame(j,input,land);
    const double throttle=clamp(input.throttle,-1.,1.);
    shiftTime=std::max(0.,shiftTime-dt);
    const int requestedGear=transmission(gear,driveSpeed);
    const bool shifting=!shiftTime&&gear!=requestedGear;
    if(shifting){gear=requestedGear;shiftTime=driveFields::shiftSeconds;}
    // Separate five physical ratios from the four simulated engine-sound
    // bands. At low speeds blend converter slip into the measured wheel RPM.
    const auto ratio=gear<0?-driveFields::reverse:gear?driveFields::ratio[gear-1]:0.;
    const double wheels=std::abs(driveSpeed)*60./(2.*pi*driveFields::radius);
    const double revs=wheels*ratio*driveFields::finalRatio;
    const int band=std::clamp(gear-1,0,3);
    const auto target=driveFields::audioLoad[band]*driveFields::maxRPM;
    j.throttle=mix(j.throttle,std::abs(throttle),1.-std::exp(-driveFields::audioRise[band]*dt));
    const double slip=gear?j.throttle*std::max(0.,target-revs)*driveFields::audioFraction:0.;
    const double rpm=clamp(revs+slip,810.,driveFields::maxRPM);
    j.rpm=mix(j.rpm,rpm,shifting?.32:.082);
    // Local pitch limit follows the turret azimuth. The eight sampled tyre
    // heights rotate the sight, projectile, optics and barrel by the same pose.
    const bool missile=w==Weapon::AAPair||w==Weapon::AARadar;
    const double yawCap=missile?45.:120.,pitchCap=missile?45.:90.;
    const double factor=.108*rad*o.training.sensitivity*.01*mix(1.,o.training.scopeSensitivity*.01,zoom);
    const bool archive=o.legacyFlight;
    const double tilt=((archive?j.cfg.invertY:o.training.invertTurret)?1.:-1.)*input.dy*factor;
    // A mouse supplies displacement for THIS tick, never an angle to chase.
    // Consume only what the turret can traverse and discard any excess before
    // wrapping. Keep the interpolated servo only for the crew and old tapes.
    const bool manual=centredSight&&!autopilot;
    const bool direct=manual||(!oldSight&&!autopilot&&!optics&&!aiming);
    if(direct||directView!=direct){
        demandYaw=gunYaw;demandPitch=gunPitch;
    }
    directView=direct;
    if(manual){
        const double pan=input.dx*factor-turn(heading-oldHeading);
        demandYaw=turn(gunYaw+clamp(pan,-yawCap*dt*rad,yawCap*dt*rad));
        demandPitch=std::min(gunPitch+clamp(tilt,-pitchCap*dt*rad,pitchCap*dt*rad),driveFields::upper*rad);
    }else{
        demandYaw=turn(demandYaw+input.dx*factor-turn(heading-oldHeading)+(archive?input.roll:0.)*dt*yawCap*rad);
        demandPitch=clamp(demandPitch+tilt+(archive?input.pitch:0.)*dt*pitchCap*rad,-25.*rad,driveFields::upper*rad);
    }
    if(autopilot&&crewAxis.length2()>.5){
        const auto local=j.rot.conj().rotate(crewAxis);
        demandYaw=yawOf(local);
        demandPitch=std::min(pitchOf(local),driveFields::upper*rad);
    }
    const double recentYaw=gunYaw,recentPitch=gunPitch;
    const auto servo=[](double error,double cap){return clamp(error*(1.-std::exp(-36.*dt)),-cap*rad*dt,cap*rad*dt);};
    gunYaw=direct?demandYaw:turn(gunYaw+servo(turn(demandYaw-gunYaw),yawCap));
    const double floorAngle=depression(gunYaw);
    demandPitch=std::max(floorAngle,demandPitch);
    gunPitch=direct?demandPitch:clamp(gunPitch+servo(demandPitch-gunPitch,pitchCap),floorAngle,driveFields::upper*rad);
    yawRate=turn(gunYaw-recentYaw)/dt;pitchRate=(gunPitch-recentPitch)/dt;
    j.pilot=optics||aiming;j.zoom=zoom;j.yawRate=yawRate;j.pitchRate=pitchRate;
    j.grounded=true;j.boost=false;j.vertical=false;j.blend=0.;
    totalElevation=pitchOf(aimDir(j));slopeBonus=totalElevation-gunPitch;
}
Camera Drills::camera(const Jet& j,const Terrain& land,double alpha,double aspect,int observer)const{
    using namespace practice;
    Camera c;const double u=sat(alpha);
    c.bodyPos=mix(priorPos,j.pos,u);c.bodyRot=slerp(priorRot,j.rot,u);
    const auto mount=j.rot*Quat::euler(gunYaw,gunPitch,0.);
    // Interpolate vehicle travel as usual. A manual mouse delta is already
    // integrated on this tick and must not trail by one render frame.
    const auto aim=directView?c.bodyRot*Quat::euler(gunYaw,gunPitch,0.):slerp(priorGun,mount,u);
    const auto base=c.bodyRot.conj().rotate(aim.forward());
    const double az=yawOf(base);
    const auto throat=barrelPivot(c.bodyPos,c.bodyRot,az);
    c.aimOrigin=throat+aim.forward()*2.68;c.aimDir=aim.forward();c.aimUp=aim.up();
    c.pilot=observer?observer>0:optics||aiming;c.zoom=observer<0?0.:mix(oldZoom,zoom,u);
    c.pitchRate=pitchRate;c.yawRate=yawRate;
    const double horizontal=dualLens?exteriorFov+(c.pilot?widerCabin:0.):driveFields::hFov;
    const double lens=std::tan(horizontal*rad*.5)/(1.+1.8*smooth(0.,1.,c.zoom));
    c.vfov=2.*std::atan(lens/std::max(.7,aspect))/rad;
    c.rot=aim;
    if(c.pilot){
        c.pos=c.aimOrigin;
        if(!archiveRoute&&!centredSight){
            // Optical parallax only. Never pull an aim point toward a target
            // or move a projectile to agree with a clamped screen position.
            const double dx=-yawRate/(120.*rad),dy=-pitchRate/(90.*rad);
            const double a=opticTravel/std::max(1.,std::hypot(dx,dy));
            c.sightX=c.offsetX=dx*a;c.sightY=c.offsetY=dy*a;
        }
    }
    else if(dualLens){
        // Use the turret ring to carry the chase arm through the zenith.
        // The horizontal projection of the bore reverses on a steep ramp.
        // On level ground keep the calibrated horizon at every elevation.
        const double elevation=pitchOf(c.aimDir);
        const auto ring=c.bodyRot.rotate(face(az));
        const auto up=c.bodyRot.up();
        const double overhead=smooth(48.*rad,72.*rad,std::max(elevation,pitchOf(base)))*
                              smooth(0.,.01,1.-up.z);
        const auto back=plane(mix(c.aimDir,ring,overhead)).unit();
        const double halfY=std::tan(.5*c.vfov*rad);
        const double high=smooth(8.*rad,32.*rad,elevation);
        // A long arm on a narrow vertical lens climbs the opposite ramp.
        // Bring the eye in and down as the shot approaches the top edge.
        const double narrow=1.-smooth(.33,.61,halfY);
        const double tuck=smooth(4.*rad,26.*rad,elevation);
        const double shortArm=std::max(15.5,4.2+3.4/halfY)*mix(1.5,1.,tuck);
        double reach=mix(std::max(15.6,5.4+8.45/halfY)+high*2.,shortArm,narrow);
        if(centredSight){
            // At normal elevation give the tyres room below a centred bore.
            // Tuck down on a slope. Never move the firing ray to fit the hull.
            // Below the lip of the surrounding ramps a shorter boom
            // gets a lower, clearer line past the vehicle than a long one.
            const double shoulder=smooth(2.*rad,25.*rad,elevation);
            const double raised=15.78+1.35*smooth(.59,.82,halfY);
            reach=mix(reach,raised,shoulder*(1.-smooth(.06,.55,std::hypot(up.x,up.y))));
        }
        const double targetBottom=std::atan((centredSight?.89:.85)*halfY)-elevation;
        const double groundRise=std::min(0.,reach*dot(up,back)/std::max(.5,up.z));
        const double rise=clamp((reach-4.1)*std::tan(clamp(targetBottom,-.7,.75)),
                                (centredSight?.22:mix(1.85,.45,narrow))+groundRise,9.6);
        auto end=c.bodyPos-back*reach+Vec3{0.,0.,rise-clearance(Unit::AA)};
        const auto convergence=c.aimOrigin+c.aimDir*430.;
        // When looking downhill, extend the 430 m sight line back over
        // the deck, launch rails and antenna. A fixed lift cap can leave
        // the entire reticle behind the hull at full depression.
        if(elevation<48.*rad){
            // Roughly 4% of screen height, correcting for oblique views.
            const double margin=(centredSight?.074:.08)*halfY/std::max(.5,1.-c.aimDir.z*c.aimDir.z);
            const auto above=[&](Vec3 local){
                const auto p=c.bodyPos+c.bodyRot.rotate(local);
                const double depth=dot(p-end,back);
                const double height=p.z+depth*margin;
                end.z=std::max(end.z,height+depth*(height-convergence.z)/dot(convergence-p,back));
            };
            const auto traverse=Quat::euler(az,0.,0.);
            above(pivot+traverse.rotate({-1.48,.90,2.54}));
            for(double y:{-1.98,1.98})above(pivot+traverse.rotate({0.,y,1.12}));
            for(double x:{-4.6,4.6})for(double y:{-2.22,2.22})above({x,y,-.73});
        }
        end.z=std::max(end.z,land.floor(end.x,end.y)+(centredSight?.22:mix(1.65,.20,narrow)));
        const auto origin=throat+Vec3{0.,0.,.75};
        // Lift the arm over convex crests before testing for solid blockers.
        // An abrupt cut to the first terrain intersection pops the camera.
        for(int i=1;i<24;++i){
            const double t=i/24.;
            const auto p=mix(origin,end,t);
            end.z+=std::max(0.,land.floor(p.x,p.y)+.25-p.z)/t;
        }
        const auto arm=end-origin;
        const auto blocker=land.trace(origin,end);
        if(blocker<arm.length())end=origin+arm.unit()*std::max(.1,blocker-.38);
        c.pos=end;
        const auto ray=convergence-c.pos;
        // Measure the visible tyre contacts in the current chassis pose.
        // At high elevation reserve space for the target and top HUD.
        const auto axis=plane(mix(ray.unit(),ring,overhead)).unit();
        const double viewPitch=std::atan2(ray.z,dot(ray,axis));
        const auto frame=Quat::euler(yawOf(axis),viewPitch,0.);
        if(centredSight){
            // Use the same 430 m convergence plane as the projectile sight.
            // The ring reference keeps the horizon continuous over a crest.
            c.rot=frame*Quat::euler(yawOf(frame.conj().rotate(ray)),0.,0.);
            const double bias=std::min(.225,halfY*.38)*smooth(.48,.98,viewPitch/halfY)
                                *(1.-smooth(.56,.84,viewPitch));
            c.rot*=Quat::euler(0.,-bias,0.);
            c.offsetY=-.5*std::tan(bias)/halfY;
            return c;
        }
        double down=-pi*.5;
        for(double axle:{axles[0],axles[3]})for(double track:{-halfTrack,halfTrack}){
            const auto foot=c.bodyPos+c.bodyRot.rotate({axle,track,-clearance(Unit::AA)})-c.pos;
            down=std::max(down,std::atan2(-foot.z,std::max(1.,dot(foot,axis))));
        }
        const double demand=viewPitch+down-std::atan(1.01*halfY);
        const double limit=std::atan((.32+.07*narrow)*halfY);
        const double lower=clamp(demand,0.,limit);
        c.rot=frame*Quat::euler(yawOf(frame.conj().rotate(ray)),-lower,0.);
        c.offsetY=.105;c.sightY=c.offsetY+.5*std::tan(lower)/halfY;
    }
    else if(!oldSight){
        // A gravity-level chase boom, centred behind the turret. No camera
        // spring, no tilt with the suspension and no steep-angle boom flip.
        const double bearing=yawOf(c.aimDir);
        const auto back=face(bearing);
        const double elevation=pitchOf(c.aimDir);
        const double up=smooth(0.,68.*rad,elevation);
        const double length=15.4-7.1*up;
        const double lift=4.45-5.95*std::sin(elevation);
        const auto origin=throat+Vec3{0.,0.,.75};
        auto end=throat-back*length+Vec3{0.,0.,lift};
        end.z=std::max(end.z,land.floor(end.x,end.y)+1.8);
        const auto arm=end-origin;
        const auto blocker=land.trace(origin,end);
        if(blocker<arm.length())end=origin+arm.unit()*std::max(.1,blocker-.38);
        c.pos=end;
        const auto ray=c.aimOrigin+c.aimDir*430.-c.pos;
        c.rot=Quat::euler(yawOf(ray),pitchOf(ray),0.);
    }
    else {
        // A shallow boom stays above the wheels at 80 degrees elevation.
        const auto back=face(heading+az);
        const double elevation=pitchOf(c.aimDir)/rad;
        const double lift=mix(3.7,-1.04,smooth(0.,32.,elevation));
        c.pos=throat-back*12.8+Vec3{0,0,lift};
        c.pos.z=std::max(c.pos.z,land.floor(c.pos.x,c.pos.y)+1.5);
        const auto ray=c.aimOrigin+c.aimDir*430.-c.pos;
        const auto diff=aim.conj().rotate(ray);
        c.rot=aim*Quat::euler(yawOf(diff),pitchOf(diff),0.);
        // Maintain the actual optical axis for both cannon and launcher.
        // The exterior view used to offset the gun by 26.2% of the image
        // height, causing a large jump on entering or leaving the optic.
        const double offset=mix(.009,.018,smooth(0.,34.,elevation))*(1.-smooth(37.,71.,elevation));
        c.sightY=offset;c.rot=c.rot*Quat::euler(0.,-std::atan(offset*2.*std::tan(c.vfov*rad*.5)),0.);
    }
    return c;
}

const char* AttackRoute::manoeuvreName()const{
    if(breakDuration>0.&&manoeuvre==Move::Counter)return standoff?"连中抬高":"连中切入盲区";
    if(manoeuvre==Move::Shadow)return "盲区盘旋";
    if(manoeuvre==Move::Counter)return "受击换位";
    if(manoeuvre==Move::Dodge)return "扭弹规避";
    if(standoff)return "挂远打击";
    switch(manoeuvre){
        case Move::Weave:return "M 字进近";
        case Move::Slip:return "侧滑攻顶";
        case Move::Break:return "急转规避";
        case Move::Flank:return "侧向复飞";
        case Move::Top:return "移入盲区";
        default:return "";
    }
}
#include "AttackEvasion.inl"
#include "AttackPilot.inl"
void Drills::think(const Jet& j,const Ordnance& ord,Target& t,const Terrain& land){
    roof=j.rot.up();warning(ord,t);
    // React after observing a visible shot, never the gunner's fire button.
    if(evasive&&phase==Phase::Approach&&attackAge>breakAt+4.1&&gap<945.){
        for(const auto& s:ord.shots){
            if(!s.enemy&&s.owner==Unit::AA)observeTracer(t,s.pos,s.dir,s.age);
        }
    }
    advance(t,j.pos,j.vel,ord.hp/ord.maxHealth,heavyMax,pad.z,weaponRack()->repairLeft,&land);
    focus=t.pos;
}
void AttackRoute::advance(Target& t,Vec3 truck,Vec3 velocity,double aaFraction,
                         double heavyMax,double elevation,double repairing,const Terrain* land){
    if(pilot.body.loaded())handFly(t,truck,velocity,aaFraction,heavyMax,elevation,repairing,land);
    else plan(t,truck,velocity,aaFraction,heavyMax,elevation,repairing);
}
void AttackRoute::plan(Target& t,Vec3 truck,Vec3 velocity,double aaFraction,
                         double heavyMax,double elevation,double repairing){
    using namespace practice;
    stash(t);
    pressure=std::max(0.,pressure-dt);
    const auto horizontal=plane(t.pos-truck);
    const double radius=horizontal.length();
    const double h=t.pos.z-elevation;
    breakCooldown=std::max(0.,breakCooldown-dt);
    if(dodgeLeft>0.){evade(t,truck,elevation);return;}
    if(breakDuration>0.){
        breakAge+=dt;
        const double angle=std::asin(clamp(dot((t.pos-truck).unit(),roof),-1.,1.))/rad;
        safeFor=angle>83.?safeFor+dt:0.;
        if(breakAge>=breakDuration||(!standoff&&safeFor>.48&&breakAge>1.35)){
            breakDuration=0.;breakCooldown=standoff?3.2:phase==Phase::Climb?9.:5.5;
            previousImpact=lastImpact=-10.;pressure=0.;
            if(standoff)pressure=1.1;
        }
    }
    if(standoff){
        if(pilot.body.loaded()){
            phaseTime+=dt;attackAge+=dt;
            coverAngle=std::asin(clamp(dot((t.pos-truck).unit(),roof),-1.,1.))/rad;
            exposed=coverAngle<=80.&&gap<1000.;
            manoeuvre=pressure>0.||breakDuration>0.?Move::Counter:Move::Direct;
        }else advanceStandoff(*this,t,truck,velocity,elevation);
        return;
    }
    // The AA's 80 degree limit belongs to its chassis. Climbing a ramp
    // moves the dead cone away from world vertical. Follow its centre using
    // the current eight-wheel pose and the truck's visible velocity.
    const auto coverOffset=archiveRoute?Vec3{}:plane(roof)*((550.+elevation-truck.z)/std::max(.6,roof.z));
    // The pilot observes the change in chassis inclination, never the
    // driver's keys or the future route. Limit extrapolation on sharp crests.
    const auto change=seenCover?(coverOffset-oldCover)/dt:Vec3{};
    seenCover=true;oldCover=coverOffset;
    coverRate=mix(coverRate,change.unit()*std::min(90.,change.length()),1.-std::exp(-dt/.16));
    const auto shadow=plane(truck)+coverOffset+plane(velocity)*.52+coverRate*.37;
    coverRadius=(t.pos-truck).length()*std::sin(10.*rad);
    coverAngle=std::asin(clamp(dot((t.pos-truck).unit(),roof),-1.,1.))/rad;
    coverError=archiveRoute?radius:(plane(t.pos)-shadow).length();
    const auto ahead=plane(t.pos)+plane(t.vel)*.45-shadow;
    const bool danger=ahead.length()>.78*coverRadius&&dot(ahead,plane(t.vel-velocity)-coverRate)>0.;
    const bool vulnerable=(coverAngle<82.||danger)&&h>435.;
    if(!archiveRoute&&phase==Phase::Recover&&!exposed&&vulnerable&&coverAngle>80.)++anticipations;
    if(!archiveRoute&&phase==Phase::Recover&&vulnerable&&!exposed)++relocations;
    exposed=vulnerable;
    const auto command=[&](Phase p){
        if(phase==p)return;
        phase=p;phaseTime=0.;
        if(p==Phase::Attack)++passes;
        if(p==Phase::Withdraw)++withdrawals;
        if(p==Phase::Climb){
            runBearing=yawOf(radius>4.?horizontal:face(attackHeading+pi));
            if(evasive){
                runBearing=turn(runBearing+side*(passes%2?.83:1.17));side=-side;
            }
        }
        if(p==Phase::Approach){runBearing=yawOf(horizontal);entry=radius;}
    };
    phaseTime+=dt;attackAge+=dt;
    if(t.hp<.6*heavyMax&&aaFraction>.5&&phase!=Phase::Recover)command(Phase::Withdraw);
    if(phase==Phase::Withdraw&&coverError<38.&&h>=543.&&(archiveRoute||!exposed))command(Phase::Recover);
    if(phase==Phase::Recover&&!archiveRoute&&exposed)command(Phase::Withdraw);
    if(breakDuration>0.){
        manoeuvre=Move::Counter;
        return;
    }
    // At the end of a burst escape the helicopter may already be in the
    // correct position to re-enter. Flying all the way back into the gun
    // to complete an interrupted climb would start an endless retreat loop.
    if(reactive&&bursts>0&&breakCooldown>0.&&phase==Phase::Climb&&
       h>=516.&&coverAngle>82.&&attackAge-lastImpact>.35&&radius<138.)command(Phase::Approach);
    if(phase==Phase::Recover&&phaseTime>2.15&&t.hp>=.6*heavyMax&&repairing<=0.)command(Phase::Climb);
    if(phase==Phase::Approach&&radius<=138.&&h>=500.)command(Phase::Attack);
    if(phase==Phase::Attack&&h<=420.+1.e-7)command(aaFraction<.5?Phase::Commit:Phase::Climb);
    if(phase==Phase::Climb&&h>=516.&&radius>=(evasive?424.:130.))command(Phase::Approach);
    if(phase==Phase::Commit&&h<183.&&phaseTime>12.)command(Phase::Climb);

    const bool under=phase==Phase::Attack||phase==Phase::Commit;
    const bool hiding=phase==Phase::Withdraw||phase==Phase::Recover;
    manoeuvre=Move::Direct;
    if(pilot.body.loaded()){
        if(hiding)manoeuvre=pressure>0.?Move::Counter:exposed?Move::Top:Move::Shadow;
        else if(evasive&&under)manoeuvre=Move::Slip;
        else if(evasive&&phase==Phase::Climb)manoeuvre=Move::Flank;
        else if(evasive)manoeuvre=breakAt>attackAge?Move::Break:Move::Weave;
        return;
    }
    // The rest is the historical velocity-driven route. A running player
    // airframe must never be moved by this branch, even in Pro lookahead.
    const auto centre=plane(truck)+plane(velocity)*.38;
    Vec3 next=centre;
    double maxSpeed=53.,vz=0.;
    switch(phase){
        case Phase::Approach:
            desiredHeight=531.;vz=clamp((desiredHeight-h)*.65,-5.,12.);break;
        case Phase::Attack:
            desiredHeight=420.;vz=-24.;
            next+=face(attackHeading+pi)*38.;maxSpeed=28.;break;
        case Phase::Commit:
            desiredHeight=170.;vz=clamp((desiredHeight-h)*.52,-29.,12.);
            next+=face(attackHeading+pi)*36.;maxSpeed=30.;break;
        case Phase::Climb:
            desiredHeight=541.;vz=clamp((desiredHeight-h)*.77,-7.,23.);
            next+=face(runBearing)*(evasive?489.:184.);maxSpeed=evasive?46.:32.;break;
        case Phase::Withdraw:case Phase::Recover:
            desiredHeight=550.;vz=clamp((desiredHeight-h)*1.02,-9.,26.);maxSpeed=59.;break;
    }
    if(hiding&&!archiveRoute){
        // Small continuous displacement, scaled down near the edge of the
        // cone. A hit adds a lateral break but the safe centre stays primary.
        const double beat=attackAge*(.55+.06*evadeSkill)*side;
        const double inside=1.-smooth(21.,std::max(46.,.79*coverRadius),coverError);
        const auto sway=Vec3{16.*std::cos(beat),13.*std::sin(beat*1.23),0.};
        const auto kick=escape*(std::min(31.,.37*coverRadius)*smooth(0.,1.2,pressure));
        next=shadow+(sway+kick)*inside;
        vz+=inside*(1.15*std::cos(1.1*beat));
        manoeuvre=pressure>0.?Move::Counter:exposed?Move::Top:Move::Shadow;
    }
    // Limit horizontal acceleration, then orient the body by a separate
    // continuous pitch and bank control. No position or heading teleports.
    const Vec3 error=next-plane(t.pos);
    Vec3 want=error.unit()*std::min(maxSpeed,error.length()*(hiding?1.8:.73));
    if(phase!=Phase::Approach)want+=plane(velocity)*.8;
    if(hiding&&!archiveRoute){
        want+=coverRate*(exposed?.48:.24);
        // Crossing the ramp crest can put the whole blind area well away
        // from the pilot. The small hover offset is intentionally faded
        // out there. Keep a short diagonal break in *velocity* as well,
        // or a hit would change the label without changing the flight path.
        const double urgency=smooth(.34*coverRadius,.87*coverRadius,coverError)*
                             smooth(.65,1.95,pressure);
        if(urgency>0.){
            const auto inbound=(shadow-plane(t.pos)).unit();
            const auto tangent=Vec3{-inbound.y,inbound.x,0.};
            const double lateral=dot(tangent,escape);
            const double sign=std::abs(lateral)>.06?std::copysign(1.,lateral):panicSide;
            const auto diagonal=inbound*46.+tangent*(sign*34.);
            want=mix(want,diagonal,urgency);
        }
    }
    // M approach in plan and elevation. Two high shoulders, a central
    // notch and a settling leg. Traverse speed, attitude and inertia remain
    // continuous, including when a moving AA crosses the approach course.
    if(evasive){
        if(phase==Phase::Approach){
            const auto axis=face(runBearing),across=face(runBearing+pi*.5);
            const double forward=dot(horizontal,axis);
            const double u=sat((entry-forward)/std::max(1.,entry-138.));
            const double wave=.5-.5*std::cos(4.*pi*u);
            const double amplitude=clamp((entry-138.)*.114,28.,78.);
            const double offset=side*amplitude*(wave-.49*std::sin(pi*u));
            const double settle=smooth(138.,226.,radius)*(1.-smooth(.89,1.,u));
            const double age=attackAge-breakAt;
            const double dodge=smooth(0.,.56,age)*(1.-smooth(.66,1.92,age));
            manoeuvre=dodge>.12&&settle>.1?Move::Break:Move::Weave;
            const double lateral=clamp((offset-dot(horizontal,across))*.97,-37.,37.);
            const double cross=mix(lateral,breakSide*43.,dodge);
            const auto course=-axis*(dodge>.1?34.:43.)+across*cross+plane(velocity)*.74;
            want=mix(want,course,settle);
            desiredHeight=mix(531.,526.+wave*48.-11.*std::sin(pi*u)+dodge*13.,settle);
            vz=clamp((desiredHeight-h)*1.38,-17.,18.);
        }else if(under){
            manoeuvre=Move::Slip;
            const double sideSpeed=side*std::sin(phaseTime*1.48)*smooth(0.,1.,phaseTime);
            want+=face(attackHeading+pi*.5)*(sideSpeed*(phase==Phase::Commit?10.:14.));
        }else if(phase==Phase::Climb){
            manoeuvre=Move::Flank;
            want+=face(runBearing+pi*.5)*(side*13.*std::sin(std::min(phaseTime*.44,pi)));
        }else if(phase==Phase::Withdraw&&archiveRoute)manoeuvre=Move::Top;
        if(want.length2()>59.*59.)want=want.unit()*59.;
    }
    if(!archiveRoute&&want.length2()>59.*59.)want=want.unit()*59.;
    const auto adjust=want-plane(t.vel);
    const double limit=(hiding?33.:under?22.:evasive?(manoeuvre==Move::Break?30.:23.):14.)*dt;
    const auto dv=adjust.unit()*std::min(limit,adjust.length());
    t.vel+=dv;t.vel.z=approach(t.vel.z,vz,(under?17.:24.)*dt);
    if(!archiveRoute&&t.vel.length2()>61.*61.)t.vel=t.vel.unit()*61.;
    t.pos+=t.vel*dt;
    if(phase==Phase::Approach&&t.pos.z<elevation+500.){t.pos.z=elevation+500.;t.vel.z=std::max(t.vel.z,0.);}
    if(phase==Phase::Attack&&t.pos.z<elevation+420.&&h>=420.)t.pos.z=elevation+420.;
    const auto delta=truck-t.pos;
    if(radius>16.){
        const double desired=yawOf(delta);
        attackHeading=turn(attackHeading+clamp(turn(desired-attackHeading),-52.*rad*dt,52.*rad*dt));
    }
    const double desiredPitch=phase==Phase::Climb?12.*rad:hiding?(phase==Phase::Recover?0.:-9.*rad):
        clamp(pitchOf(delta),under?-87.*rad:-65.*rad,0.);
    attitude=approach(attitude,desiredPitch,41.*rad*dt);
    const double slip=dot(dv/dt,face(attackHeading+pi*.5));
    const double roll=mix(bank,clamp(slip*.011,-.36,.36),1.-std::exp(-dt*4.));
    bank=archiveRoute?roll:approach(bank,roll,97.*rad*dt);
    t.rot=Quat::euler(attackHeading,attitude,bank);
    gap=(t.pos-truck).length();level=t.pos.z-elevation;
}
void Drills::fire(const Jet& j,Ordnance& own,Target& t,const TerrainQuery& world){
    using namespace practice;
    if(attacker.empty()||player.empty()||t.hp<=0.||own.hp<=0.)return;
    auto& rack=attacker.front();
    auto& victim=player.front();
    stash(victim);victim.pos=j.pos;victim.vel=j.vel;victim.rot=j.rot;victim.hp=own.hp;
    rack.syncHull(t.hp);
    CombatInput cmd;cmd.pos=t.pos;cmd.vel=t.vel;cmd.rot=t.rot;cmd.craft=Unit::Heavy;
    cmd.customAim=true;cmd.allowedTypes=0;cmd.mapRule=-1;
    cmd.repair=(phase==Phase::Recover||standoff)&&rack.repairCool<=0.&&rack.hp<.6*heavyMax;
    // The opponent must re-select its wire sight after each salvo. Its rockets
    // cannot guide a missile and the wire itself never produces a lock cue.
    const bool attack=phase==Phase::Approach||phase==Phase::Attack||phase==Phase::Commit;
    const auto& wire=rack.mag(Weapon::Wire);
    const auto& rocket=rack.mag(Weapon::Vehicle);
    const bool guide=std::any_of(rack.shots.begin(),rack.shots.end(),[](const Shot& s){return s.weapon==Weapon::Wire;});
    triggerDelay=std::max(0.,triggerDelay-dt);
    nextBurst=std::max(0.,nextBurst-dt);
    const bool standoffRelease=standoff&&pilot.body.loaded();
    const bool launchWire=attack&&gap<=900.&&wire.rounds&&wire.ready<=dt&&triggerDelay<=0.&&
                          (!standoffRelease||!guide);
    const bool volley=!standoff&&attack&&gap<=700.&&rocket.rounds&&rocket.ready<=dt&&nextBurst<=0.&&!launchWire;
    cmd.weapon=launchWire||(guide&&!volley&&triggerDelay<=0.&&attack&&!standoffRelease)?Weapon::Wire:Weapon::Vehicle;
    if(cmd.weapon==Weapon::Wire&&guide&&!mountedWire)++returns;
    mountedWire=cmd.weapon==Weapon::Wire;
    cmd.fire=launchWire||volley;
    // Use the same body-relative rack and finite ballistic drop as the pilot.
    const auto& row=rack.spec(cmd.weapon);
    const double travel=Ordnance::flightTime(row,gap);
    const double reaction=mountedWire?.21:std::min(travel,1.28)*.84;
    Vec3 point=victim.pos+j.rot.rotate({-.46,0.,-1.24})+plane(j.vel)*reaction;
    if(!mountedWire){
        const double dropT=std::max(0.,gap-row.flat)/std::max(1.,row.speed);
        point.z+=.5*row.gravity*dropT*dropT;
    }
    const auto ray=point-t.pos;
    if(pilot.body.loaded()){
        const auto eye=pilot.body.camera();
        cmd.aimOrigin=eye.aimOrigin;cmd.aimDir=eye.aimDir;cmd.muzzle=t.pos+eye.aimUp*.8;
        const auto wanted=(point-cmd.aimOrigin).unit();
        // A standoff pilot sights the vehicle, releases and switches away
        // to preserve the last wire pin while manoeuvring back out to the hold.
        const double allowance=standoff?(std::fmod(attackAge,15.)<1.74?.093:1.7):
                               mountedWire?5.:phase==Phase::Commit?.85:2.8;
        if(dot(wanted,cmd.aimDir)<std::cos(allowance*rad)||dodgeLeft>0.)cmd.fire=false;
    }else {cmd.aimOrigin=t.pos;cmd.aimDir=ray.unit();cmd.muzzle=t.pos;}
    if(dot(cmd.aimDir,t.rot.forward())<std::cos(20.*rad)||
       (world.trace&&world.trace(cmd.pos,point)+.1<ray.length()))cmd.fire=false;
    rack.step(cmd,player,world);
    for(const auto& event:rack.events){
        if(event.kind==EventKind::Repair)++repairs;
        if(event.kind!=EventKind::Launch)continue;
        if(event.weapon==Weapon::Wire){
            if(!wireShots)firstWire=gap;
            ++wireShots;
        }else if(event.weapon==Weapon::Vehicle){
            if(!rocketShots)firstRocket=gap;
            ++rocketShots;
            triggerDelay=.145;
            // Short, widely spaced approach shots, then a sustained top attack.
            nextBurst=phase==Phase::Approach?4.48:phase==Phase::Commit?.46:2.2;
        }
    }
    t.hp=rack.hp;
    own.observeAttacker(rack,t.id,Unit::AA);
}
// Airshift, Sky over Havoc. Shared drop calculation and launch frame.
// Normal sight uses only image measurements and the observer's camera,
// vehicle and gun. The caller supplies no target or route, even on a miss.
void Drills::visual(const OpticalSight& optic,const Camera& view,const Jet& j,
                    const WeaponSpec& row,double now){
    using namespace practice;
    if(leadMode!=1||archiveRoute)return;
    lead={};lead.optical=true;
    if(!optic.active(now)||row.speed<=0.)return;
    const double lag=clamp(now-optic.last,0.,.125);
    const auto estimated=[&](double elapsed){
        return optic.origin+optic.projected(elapsed)*
               std::max(1.,optic.distance+optic.radial*elapsed);
    };
    const auto start=view.aimOrigin;
    lead.observed=estimated(lag);
    lead.rangeEstimate=(lead.observed-start).length();
    if(lead.rangeEstimate>row.range)return;
    double flight=lead.rangeEstimate/row.speed;
    Vec3 offset;
    for(int k=0;k<4;++k){
        lead.future=estimated(lag+flight);
        lead.drop=Ordnance::dropAt(row,flight*row.speed);
        offset=lead.future-start+Vec3{0.,0.,lead.drop};
        flight=offset.length()/row.speed;
    }
    lead.metres=flight*row.speed;
    if(lead.metres>row.range||lead.metres<.1)return;
    lead.bore=offset.unit();lead.time=flight;
    lead.error=std::acos(clamp(dot(view.aimDir,lead.bore),-1.,1.));
    auto local=j.rot.conj().rotate(lead.bore);
    const double e=pitchOf(local);
    lead.visible=true;lead.reachable=e<=driveFields::upper*rad&&e>=depression(yawOf(local));
    lead.aligned=lead.reachable&&lead.error<=Lead::tolerance;
}
// Only Pro and archived tapes use the simulation solver below.
Lead Drills::sight(const Jet& j,const Target& enemy,const WeaponSpec& row,
                   Vec3 startPoint,Vec3 axis,const Terrain& land,const Ordnance& launcher)const{
    Lead l;
    if((leadMode!=2&&!archiveRoute)||!leadMode||enemy.hp<=0.||row.speed<=0.||row.range<=0.)return l;
    const auto centre=enemy.pos;
    if((centre-startPoint).length()>row.range+1.e-8||
       land.trace(startPoint,centre)+.01<(centre-startPoint).length())return l;
    // Advance one physical tick at a time until the shell crosses the future
    // position. Sub-tick contact is interpolated just as for the swept hull.
    const bool pro=leadMode==2;
    const auto observed=enemy.hasPrior?(centre-enemy.priorPos)/dt:Vec3{};
    AttackRoute route;
    // Solve the branch the opponent will actually take. A volley may cross
    // the retreat threshold well before this new shell gets there. Use only
    // ALREADY fired rounds. No read of future input, no extra live damage.
    std::unique_ptr<Ordnance> pending;
    std::vector<Target> body;
    CombatInput input;
    TerrainQuery scene;
    Drills vehicle;
    Jet chassis;
    bool mobile=false;
    double aaFraction=1.;
    if(pro){
        route=static_cast<const AttackRoute&>(*this);body.push_back(enemy);
        aaFraction=launcher.hp/launcher.maxHealth;
        mobile=std::abs(driveSpeed)>.001||std::abs(steering.throttle)>.001||j.vel.length2()>.001;
        if(mobile){
            vehicle.heading=heading;vehicle.steer=steer;vehicle.driveSpeed=driveSpeed;
            vehicle.groundPoint=groundPoint;vehicle.hullPitch=hullPitch;vehicle.hullBank=hullBank;
            vehicle.positionChoice=positionChoice;vehicle.crewGoal=crewGoal;
            chassis.pos=j.pos;chassis.rot=j.rot;chassis.vel=j.vel;
        }
        if((reactive||!enemy.unlimited||standoff||phase==Phase::Recover||phase==Phase::Withdraw||dodgeLeft>0.)&&std::any_of(launcher.shots.begin(),launcher.shots.end(),
                [](const Shot& s){return !s.enemy&&s.owner==Unit::AA;})){
            pending=std::make_unique<Ordnance>(launcher);
            std::erase_if(pending->shots,[](const Shot& s){return s.enemy||s.owner!=Unit::AA;});
            input.craft=Unit::AA;input.weapon=launcher.lastWeapon_;
            input.pos=j.pos;input.customAim=true;input.aimOrigin=startPoint;input.aimDir=axis;
            scene.floor=[&land](double x,double y){return land.floor(x,y);};
            scene.trace=[&land](Vec3 x,Vec3 y){return land.trace(x,y);};
        }
    }
    const double repair=pro&&weaponRack()?weaponRack()->repairLeft:0.;
    const auto along=[&](double seconds){return Ordnance::dropAt(row,seconds*row.speed);};
    const auto corrected=[&](Vec3 point,double time){
        return point-startPoint+Vec3{0.,0.,along(time)};
    };
    Vec3 old=centre;
    double t=0.;
    for(int i=1;i<=162;++i){
        const double end=i*dt;
        Vec3 candidate;
        if(pro){
            auto& forecast=body.front();
            if(pending&&!pending->shots.empty()){
                // The current step advances existing shells after think(),
                // before launching the next one. Keep this order in the copy.
                pending->events.clear();pending->time+=dt;
                pending->advancePlayer(input,body,scene);
                if(forecast.hp<=0.)return {};
                for(const auto& event:pending->events)if(event.kind==EventKind::Hit&&!event.enemy)
                    route.underFire(forecast,mobile?chassis.pos:j.pos,event.pos);
                route.warning(*pending,forecast);
            }
            if(reactive&&route.evasive&&route.phase==Phase::Approach){
                // Resolve the same visible projectile decision as think().
                // The candidate round is only a sighting, never an early hit.
                if(pending)for(const auto& s:pending->shots)
                    route.observeTracer(forecast,s.pos,s.dir,s.age);
                const auto age=(i-1)*dt;
                if(age>=.07)route.observeTracer(forecast,startPoint+axis*(row.speed*age),axis,age);
            }
            if(mobile){
                JetInput drive;
                if(autopilot)vehicle.driveTo(chassis,drive);
                else drive=steering;
                vehicle.driveFrame(chassis,drive,land);
            }
            route.roof=(mobile?chassis.rot:j.rot).up();
            route.advance(forecast,mobile?chassis.pos:j.pos,mobile?chassis.vel:Vec3{},aaFraction,
                          heavyMax,pad.z,std::max(0.,repair-end));
            candidate=forecast.pos;
        }else candidate=centre+observed*end;
        if(corrected(candidate,end).length2()<=row.speed*row.speed*end*end){
            double lo=0.,hi=1.;
            for(int n=0;n<18;++n){
                const double a=(lo+hi)*.5,v=t+a*dt;
                if(corrected(mix(old,candidate,a),v).length2()>row.speed*row.speed*v*v)lo=a;
                else hi=a;
            }
            l.time=t+hi*dt;
            l.future=mix(old,candidate,hi);
            l.drop=along(l.time);
            l.bore=corrected(l.future,l.time).unit();
            l.error=std::acos(clamp(dot(axis,l.bore),-1.,1.));
            break;
        }
        t=end;old=candidate;
    }
    if(l.time<=0.)return {};
    Vec3 last=startPoint;
    for(int n=1;n<=162;++n){
        const double elapsed=std::min(l.time,dt*n);
        const auto next=startPoint+l.bore*(elapsed*row.speed)-Vec3{0.,0.,along(elapsed)};
        l.metres+=(next-last).length();
        last=next;
        if(elapsed>=l.time)break;
    }
    if(l.metres>row.range+1.e-7)return {};
    // No sight through a hill or into a building. A shot that is fired
    // afterwards still goes through the world collision query.
    if(land.trace(startPoint,l.future)+.01<(l.future-startPoint).length())return {};
    const auto local=j.rot.conj().rotate(l.bore);
    const auto elev=practice::pitchOf(local);
    l.reachable=elev<=driveFields::upper*rad+1.e-8&&elev>=practice::depression(practice::yawOf(local))-1.e-8;
    l.visible=true;
    l.aligned=l.reachable&&l.error<=Lead::tolerance;
    return l;
}


void Drills::prepare(const Options& o,const Terrain& land,const Jet& j,const Ordnance& rack,
                     CombatInput& cmd,std::vector<Target>& list,bool request){
    using namespace practice;
    cmd.allowedTypes=0;cmd.roadFire=false;cmd.aaFire=false;
    if(strike()){
        if(list.empty())return;
        auto& t=list.front();
        if(t.hp<=0.){
            if(retired)return;
            resetIn=std::max(0.,resetIn-dt);
            if(resetIn>1.e-8)return;
            resetIn=0.;
            if(!o.legacy213){
                leg=lastSpawn=nextLane(t.pos,lastSpawn,j.pos,o.seed,targets);
                rolling=o.training.moving?o.training.speed/3.6:0.;
                steer=priorSteer=rollDistance=priorDistance=0.;
            }
            double bearing=0;auto p=runwayPoint(leg,bearing);p.z=altitude(land,p)+clearance(target);
            stationChange=plane(p-t.pos).length();
            t=vehicle(target,vehicleId+targets,p,bearing);
            lastContact=rack.time;
        }
        moveTarget(o,land,t);
        cmd.aaFire=t.kind==Unit::AA&&o.training.returnFire&&rack.time>=3.-dt;
        cmd.aaAccuracy=o.training.accuracy;
    }else if(delivery()){
        if(request&&!called){called=true;wait=0.;}
        if(!called)return;
        const bool iceland=o.training.iceland&&land.imported();
        const bool cave=iceland&&o.training.location==0;
        const double bearing=iceland?icelandSites[o.training.location].bearing:stripYaw;
        if(!released){
            wait=std::max(0.,wait-dt);
            if(wait>1.e-8)return;
            released=true;wait=0.;cargoTime=0.;
            list.push_back(vehicle(target,vehicleId,focus+Vec3{0,0,fall(0.)},bearing));
        }else cargoTime=std::min(flight,cargoTime+dt);
        auto& t=list.front();
        stash(t);
        if(landed)landingAge+=dt;
        if(cargoTime>=flight-1.e-8){landed=true;cargoTime=flight;}
        focus=pad+Vec3{0,0,clearance(target)+fall(cargoTime)};
        // Dampen the pendulum before the rig enters the lip. Reef the three
        // canopies above the rock, then complete the normal flare on time.
        const double sway=(1.-smooth(cave?5.8:8.,cave?6.95:descent,cargoTime))*smooth(0.,1.,cargoTime);
        const double az=bearing+.041*std::sin(1.9*cargoTime)*sway;
        const double settle=iceland&&o.training.location==2?smooth(descent,flight,cargoTime):0.;
        t.rot=Quat::euler(az,.036*std::cos(1.7*cargoTime)*sway+hullPitch*settle,
                         .046*std::sin(2.1*cargoTime)*sway+hullBank*settle);
        t.pos=focus+Vec3{1.18*std::sin(.92*cargoTime),.96*std::cos(1.16*cargoTime),0.}*sway;
        t.vel=landed?Vec3{}:cargoTime==0.?Vec3{0,0,-20.}:(t.pos-t.priorPos)/dt;
        canopy=landed?0.:(.23+.77*smooth(0.,.51,cargoTime))*(1.-smooth(descent,descent+.49,cargoTime));
        if(cave)canopy*=1.-.69*smooth(7.2,8.5,cargoTime);
        braking=landed?0.:smooth(descent,descent+.13,cargoTime)*(1.-smooth(flight-.25,flight,cargoTime));
    }else if(aa()){
        evadeSkill=std::clamp(o.difficulty,0,2);
        cmd.flare=cmd.resupply=cmd.boost=cmd.hover=cmd.crash=false;
        cmd.mapRule=-1;cmd.muzzle=cmd.aimOrigin;
        // Offset the launch origins on alternating sides; the gun barrel is
        // the sight reference. Side rails do not move the cannon camera.
        if(cmd.weapon==Weapon::AAPair||cmd.weapon==Weapon::AARadar){
            const auto az=j.rot*Quat::euler(gunYaw,gunPitch,0.);
            const double sideSign=(rack.mag(cmd.weapon).fired&1)?1.:-1.;
            cmd.muzzle=barrelPivot(j.pos,j.rot,gunYaw)+az.rotate({.75,sideSign*1.62,.08});
        }
        lead={};lead.optical=leadMode==1&&!archiveRoute&&(cmd.weapon==Weapon::AA20||cmd.weapon==Weapon::AA30);
        if(!list.empty()){
            think(j,rack,list.front(),land);
            if(cmd.weapon==Weapon::AA20||cmd.weapon==Weapon::AA30){
                if(leadMode==2||archiveRoute)
                    lead=sight(j,list.front(),rack.spec(cmd.weapon),cmd.muzzle,cmd.aimDir,land,rack);
                if(autopilot)cmd.fire=lead.aligned&&!holdFire;
                if(leadMode==2&&lead.aligned&&cmd.fire){
                    cmd.aimDir=lead.bore;
                    cmd.proZero=true;
                }
            }else if(autopilot){
                const auto ray=list.front().pos-cmd.muzzle;
                const auto& row=rack.spec(cmd.weapon);
                cmd.fire=ray.length()<=row.range&&land.trace(cmd.muzzle,list.front().pos)+.01>=ray.length()
                    &&dot(cmd.aimDir,crewAxis)>.9996&&(!row.lock||(list.front().pos-j.pos).length()<=row.lock);
            }
        }
    }
    if(!list.empty())gap=(list.front().pos-j.pos).length();
}
#include "DropCounter.inl"
void Drills::resolve(const Options& opt,const Jet& j,Ordnance& own,const TerrainQuery& world,std::vector<Target>& list){
    if(aa()&&!list.empty())fire(j,own,list.front(),world);
    if(dropCrew()&&!list.empty())counter(j,own,list.front(),world);
    for(const auto& e:own.events){
        if(e.zeroed&&!e.enemy){
            proShots+=e.kind==EventKind::Launch;
            proHits+=e.kind==EventKind::Hit;
        }
        if(e.kind==EventKind::Damage&&e.enemy){
            received+=e.amount;++receivedTicks;
        }else if(e.kind==EventKind::Hit&&!e.enemy){
            lastDistance=e.distance;dealt+=e.amount;++damageTicks;
            if(aa()&&!list.empty()&&(!reactive||e.target==list.front().id))underFire(list.front(),j.pos,e.pos);
        }else if(e.kind==EventKind::Kill&&!e.enemy){
            // Only one life is active on the strip. An old projectile or
            // duplicate notification cannot score or rewind a running timer.
            if(strike()&&!opt.legacy213&&(list.empty()||list.front().id!=e.target||
               e.target!=vehicleId+targets||list.front().hp>0.))continue;
            ++targets;
            const double elapsed=own.time-lastContact;
            bestTime=bestTime>0.?std::min(bestTime,elapsed):elapsed;
            resetIn=resetDelay;
            if(strike()&&!opt.legacy213){
                const auto delay=opt.training.ground.delay;
                retired=delay==Training::never;
                resetIn=std::max(0,delay);
            }
        }
    }
    if(own.hp<=0.)result=Result::Lost;
    else if(aa()&&!list.empty()&&list.front().hp<=0.)result=Result::Defended;
    else if(delivery()&&released&&!list.empty()){
        // Resolve the last airborne segment before the landing rule. No active
        // projectile shield on the AA. The landed crew can still fire back.
        if(list.front().hp<=0.)result=Result::Intercept;
        else if(landed&&target!=Unit::AA)result=Result::Touchdown;
    }
}
} // namespace air
