#include "ReplayDirector.h"
#include "RangeSession.h"

namespace air {
namespace {
constexpr double eyeRadius=.55; // metres, including the exterior near plane
constexpr double pitchLimit=89.8*rad;
constexpr double maxHeight=12000.;

struct Subject {
    Vec3 pos;
    Quat rot;
    Unit kind;
};

// Match the actor draw pass, even before the new rival's AI has started.
// Never interpolate across a death, a replacement hull or a teleport.
bool opponent(const RangeSession& game,double fraction,Subject& subject) {
    if(game.traffic.targets.empty())return false;
    const auto& t=game.traffic.targets.front();
    if(t.hp<=0.||!isAirUnit(t.kind))return false;
    subject={t.pos,t.rot,t.kind};
    if(!game.previous.empty()){
        const auto& old=game.previous.front();
        if(old.id==t.id&&old.hp>0.&&(t.pos-old.pos).length2()<144.){
            subject.pos=mix(old.pos,t.pos,fraction);
            subject.rot=slerp(old.rot,t.rot,fraction);
        }
    }
    return true;
}

// Rounded bounding radii of the complete aircraft, including rotor disks.
double hullRadius(Unit kind) {
    switch(kind){
        case Unit::Scout:return 7.8;
        case Unit::Heavy:return 10.;
        case Unit::Transport:return 19.;
        default:return 8.5;
    }
}

Vec3 boundedEye(const Terrain& map,Vec3 p) {
    const double x=map.extentX-eyeRadius,y=map.extentY-eyeRadius;
    return {clamp(p.x,-x,x),clamp(p.y,-y,y),clamp(p.z,eyeRadius,maxHeight)};
}

// Used on cuts and after clipping. A desired orbit point may be inside a
// tower even when the two pilots and their midpoint are in clear air.
Vec3 clearEye(const Terrain& map,Vec3 p) {
    p=boundedEye(map,p);
    const double floor=map.imported()?map.below(p):map.wheelSurface(p.x,p.y);
    p.z=(std::max)(floor+eyeRadius+.04,p.z);
    if(map.sweep(p,p,eyeRadius)){
        const Vec3 top{p.x,p.y,(std::max)(p.z+100.,2000.)};
        if(const auto roof=map.sweep(top,p,eyeRadius))
            p.z=mix(top.z,p.z,roof.fraction)+.04;
    }
    return p;
}

Vec3 fly(const Terrain& map,Vec3 p,Vec3 travel) {
    // Sweep the entire real-time step, then slide the unused displacement
    // along the contact. This includes thin walls and the underside of bridges.
    for(int i=0;i<3&&travel.length2()>1.e-12;++i){
        const Vec3 end=boundedEye(map,p+travel);
        const auto hit=map.sweep(p,end,eyeRadius);
        if(!hit)return clearEye(map,end);
        const auto contact=mix(p,end,hit.fraction);
        p=contact+hit.normal*(hit.depth+.015);
        travel=end-contact;
        travel-=hit.normal*(std::min)(0.,dot(travel,hit.normal));
    }
    return clearEye(map,p);
}

Quat face(Vec3 delta,double yaw) {
    const double flat=std::hypot(delta.x,delta.y);
    return Quat::euler(flat>1.e-7?std::atan2(delta.y,delta.x):yaw,
                       std::atan2(delta.z,flat),0.);
}

struct Frame {
    // Half of the baseline in world axes, enclosing hull radius, and the
    // desired horizontal and vertical half-frame tangents.
    Vec3 half;
    double radius,h,v;

    double distance(Quat view) const {
        const auto d=view.conj().rotate(half);
        // At depth D the side plane is y=h*D. Leave a full radius measured
        // perpendicular to each plane. Round the absolute values and the
        // larger-of-two choice so crossing the axes never snaps the dolly.
        const double pad=radius*.55;
        const double side=(std::hypot(d.y,pad)+radius*std::hypot(1.,h))/h;
        const double top=(std::hypot(d.z,pad)+radius*std::hypot(1.,v))/v;
        return std::hypot(d.x,pad)+.5*(side+top+std::hypot(side-top,pad));
    }
};

// Swing the arm up as it meets terrain or a map edge. Refit at each
// candidate angle so a low pass or a corner cannot crop one of the planes.
template<class Arm>
Vec3 orbitEye(const Terrain& map,Vec3 centre,Vec3 half,double yaw,double pitch,Arm distance) {
    const auto position=[&](double tilt){
        const auto view=Quat::euler(yaw,tilt,0.);
        return centre-view.forward()*distance(view);
    };
    const auto visible=[&](Vec3 eye){
        if(map.room(eye)<eyeRadius||eye.z<eyeRadius||eye.z>maxHeight)return false;
        if(eye.z<map.wheelSurface(eye.x,eye.y)+eyeRadius+.04||map.sweep(eye,eye,eyeRadius))return false;
        if(half.length2()==0.)return !map.sweep(centre,eye,eyeRadius);
        // The midpoint may actually lie inside a ridge. Trace from each
        // aircraft instead, using the grid ray traversal on long baselines.
        for(const auto target:{centre-half,centre+half})
            if(map.trace(target,eye)<(eye-target).length()-.01)return false;
        return true;
    };
    const auto wanted=position(pitch);
    if(visible(wanted))return wanted;
    double high=-pi*.5,low=pitch;
    if(!visible(position(high))){
        if(half.length2()==0.){
            // Inside a hangar a vertical shot can be blocked too.
            if(const auto hit=map.sweep(centre,wanted,eyeRadius))
                return clearEye(map,mix(centre,wanted,hit.fraction)+hit.normal*(hit.depth+.025));
            return clearEye(map,wanted);
        }
        // A ridge can also block the fitted overhead shot. Try a lower
        // angle, then rise vertically, keeping the full framing distance.
        for(int i=1;i<8;++i){
            const auto candidate=position(mix(low,high,i/8.));
            if(visible(candidate))return candidate;
        }
        const auto fallback=boundedEye(map,position(high));
        auto overhead=fallback;
        while(overhead.z<maxHeight){
            overhead.z=(std::min)(maxHeight,overhead.z*1.5+50.);
            if(visible(overhead))return overhead;
        }
        // A solid roof can preclude a shared line of sight at any height.
        return clearEye(map,fallback);
    }
    for(int i=0;i<16;++i){
        const double mid=(high+low)*.5;
        if(visible(position(mid)))high=mid;
        else low=mid;
    }
    return position(high);
}
} // namespace

void ReplayDirector::reset() {
    *this=ReplayDirector{};
}

void ReplayDirector::select(Mode next,const RangeSession& game,const Camera& current,
                            double fraction,double /*aspect*/) {
    mode=next;
    if(mode==Mode::Free){
        freePos=clearEye(game.terrain,current.pos);
        freeRot=current.rot.unit();
        freeFov=current.vfov;
        return;
    }
    scale=1.;
    const auto sample=game.camera(sat(fraction));
    Subject target{sample.bodyPos,sample.bodyRot,game.craft()};
    const bool hasOther=mode!=Mode::Player&&opponent(game,sat(fraction),target);
    // Pick an initial broadside once. Neither a reversal of the baseline
    // during a pass nor the pilot crossing a pole should flip the horizon.
    if(mode==Mode::Pair){
        const auto axis=target.pos-sample.bodyPos;
        yaw=pi*.5;
        if(hasOther&&std::hypot(axis.x,axis.y)>1.)yaw+=std::atan2(axis.y,axis.x);
        pitch=-18.*rad;
    }else{
        const auto nose=target.rot.forward(),wing=target.rot.right();
        yaw=(std::hypot(nose.x,nose.y)>.05?std::atan2(nose.y,nose.x):
                                            std::atan2(-wing.x,wing.y))+32.*rad;
        pitch=-13.*rad;
    }
}

void ReplayDirector::move(const RangeSession& game,double /*fraction*/,double /*aspect*/,
                          double seconds,double dx,double dy,double wheel,
                          double forward,double right,double up,bool fast) {
    constexpr double sensitivity=.16*rad;
    const double zoom=std::exp(-.14*clamp(wheel,-60.,60.));
    if(mode!=Mode::Free){
        yaw=std::remainder(yaw+dx*sensitivity,2.*pi);
        pitch=clamp(pitch-dy*sensitivity,-pitchLimit,pitchLimit);
        scale=clamp(scale*zoom,mode==Mode::Pair?.8:.38,mode==Mode::Pair?5.:24.);
        return;
    }
    if(wheel!=0.)freeFov=clamp(2.*std::atan(std::tan(freeFov*.5*rad)*zoom)/rad,3.,120.);
    if(dx!=0.||dy!=0.){
        Camera view;
        view.rot=freeRot;
        const auto a=view.viewAngles()*rad;
        // Preserve the inherited bank. Resolve mouse deltas in screen axes
        // so a cut from an inverted cockpit still has right and down controls.
        const double step=sensitivity*(std::min)(1.,freeFov/55.);
        const double turn=(dx*std::cos(a.z)-dy*std::sin(a.z))*step;
        const double tilt=(dy*std::cos(a.z)+dx*std::sin(a.z))*step;
        freeRot=Quat::euler(a.y+turn,clamp(a.x-tilt,-pitchLimit,pitchLimit),a.z);
    }
    Vec3 direction=freeRot.forward()*forward+freeRot.right()*right+Vec3{0,0,up};
    if(seconds>0.&&direction.length2()>1.e-12){
        const double speed=fast?420.:16.*clamp(freeFov/55.,.1,1.35);
        direction/=(std::max)(1.,direction.length());
        freePos=fly(game.terrain,freePos,direction*(seconds*speed));
    }
}

Camera ReplayDirector::camera(const RangeSession& game,double fraction,double aspect) const {
    const double t=sat(fraction);
    aspect=aspect>0.?clamp(aspect,.25,8.):16./9.;
    // Retain the interpolated player model, animation and physical sight.
    // Neither the recorded cockpit nor its shake/reticle steers this lens.
    auto c=game.camera(t);
    if(game.showingCrash()){
        const auto wreck=game.displayCamera(t);
        c.bodyPos=wreck.bodyPos;
        c.bodyRot=wreck.bodyRot;
    }
    c.pilot=c.rear=false;c.spectator=true;
    c.offsetX=c.offsetY=c.sightX=c.sightY=c.pulseX=c.pulseY=c.zoom=0.;
    c.cabinRotation={};
    c.cabinFit=c.cabinShift={};
    if(mode==Mode::Free){
        c.pos=freePos;
        c.rot=freeRot;
        c.vfov=freeFov;
    }else{
        Subject target{c.bodyPos,c.bodyRot,game.craft()};
        const bool hasOther=mode!=Mode::Player&&opponent(game,t,target);
        auto centre=target.pos;
        double radius=hullRadius(target.kind);
        if(mode==Mode::Pair&&hasOther){
            const auto half=(target.pos-c.bodyPos)*.5;
            centre=c.bodyPos+half;
            radius=(std::max)(radius,hullRadius(game.craft()));
            const double tangent=(std::min)({1.6,1.35/aspect,(std::max)(.49,.9/aspect)});
            c.vfov=2.*std::atan(tangent)/rad;
            // Zoom changes the frame margins. The hull and the depth
            // difference must still fit even at the closest wheel setting.
            // Keep both name leaders clear of the top and timeline overlays
            // on a vertical crossing. This changes the orbit, not the lens.
            const Frame frame{half,radius,.78*aspect*tangent/scale,.70*tangent/scale};
            c.pos=orbitEye(game.terrain,centre,half,yaw,pitch,
                           [&](Quat view){return frame.distance(view);});
        }else{
            c.vfov=46.;
            const double narrow=.84*(std::min)(1.,aspect)*std::tan(.5*c.vfov*rad);
            const double range=radius*(std::max)(1.16,scale*std::hypot(1.,1./narrow));
            c.pos=orbitEye(game.terrain,centre,{},yaw,pitch,[range](Quat){return range;});
        }
        c.rot=face(centre-c.pos,yaw);
    }
    c.baseLens=std::tan(.5*c.vfov*rad);
    return c;
}
} // namespace air
