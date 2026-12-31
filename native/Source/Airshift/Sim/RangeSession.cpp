#include "RangeSession.h"
#include "Hangar.h"
#include <limits>

namespace air {
namespace {
double angle(double radians) {return std::remainder(radians,2*pi);}
double headingOf(Quat q) {const Vec3 f=q.forward();return std::atan2(f.y,f.x);}
double speedOf(const Jet& j) {return 3.6*j.vel.length();}
double checkInterval(const Options& o,const OrdnanceRules& rules) {
    return o.markDelay==-1?rules.markInterval:o.markDelay==0?std::numeric_limits<double>::infinity():double(o.markDelay);
}
bool inBox(Vec3 point,Vec3 spot,double half) {
    const Vec3 d=point-spot;
    return std::max({std::abs(d.x),std::abs(d.y),std::abs(d.z)})<=half;
}
}
bool requiresRestart(const Options& a,const Options& b){
    const auto& before=a.craft[std::clamp(a.aircraft,0,3)];
    const auto& after=b.craft[std::clamp(b.aircraft,0,3)];
    const auto posts=[](const Options& o){return Arcade::rulesFor(o.course,o.challengeTier,o.aircraft,o.wavePace).personnel;};
    const auto& x=a.training;const auto& y=b.training;
    if(Training::adjustable(a.course)&&x.rules(a.course)!=y.rules(a.course))return true;
    if(a.course==Training::strike&&x.target!=y.target)return true;
    if(a.course==Training::delivery&&(x.airdrop!=y.airdrop||x.location!=y.location||x.iceland!=y.iceland||x.manual!=y.manual))return true;
    if(a.course==Training::defence&&(x.gun!=y.gun||x.missile!=y.missile||x.aaHealth!=y.aaHealth||
       x.heavyHealth!=y.heavyHealth||x.evasive!=y.evasive||x.standoff!=y.standoff))return true;
    return (a.course==Arcade::swarm&&(a.stingerFree!=b.stingerFree||a.spaceSwarm!=b.spaceSwarm||posts(a)!=posts(b)))||
        (Arcade::supported(a.course)&&a.challengeTier!=b.challengeTier)||
        a.aircraft!=b.aircraft||a.course!=b.course||a.lesson!=b.lesson||a.opponent!=b.opponent||(a.course==3&&a.rivalStore!=b.rivalStore)||
        a.spawnHeight!=b.spawnHeight||a.seed!=b.seed||a.classicScore!=b.classicScore||a.rivalStyle!=b.rivalStyle||
        a.skillMap!=b.skillMap||a.markDelay!=b.markDelay||a.duration!=b.duration||a.startRange!=b.startRange||
        before.data210!=after.data210||before.data212!=after.data212;
}
const char* modeName(JetMode m){
    switch(m){
        case JetMode::Cruise:return "巡航";
        case JetMode::Entering:return "转入悬停";
        case JetMode::Leaving:return "恢复巡航";
        default:return "悬停";
    }
}
bool RangeSession::load(const std::filesystem::path& dir,std::string& error){
    if(!terrain.load(dir)) error="coast.grid / range.txt";
    else if(!jet.load(dir/"curves.dat"))error="curves.dat";
    else if(!impact.load(dir/"profile.dat")||!warning.load(dir/"profile.dat"))error="profile.dat";
    else if(!ord.load(dir/"ordnance.dat"))error="ordnance.dat";
    else if(!audio.load(dir/"audio.dat"))error="audio.dat";
    else return true;
    error="Missing or damaged training data: "+error;
    return false;
}
void RangeSession::reset(const Options& settings,MapLayoutPtr personal){
    opt=settings; opt.normalize();
    if(opt.mappedSwarm()&&(!personal||detailSet(*personal)!="SpaceCenter"))opt.spaceSwarm=false;
    if(opt.course!=2&&!opt.mappedSwarm()&&!(opt.course==Training::delivery&&opt.training.iceland))personal.reset();
    terrain.setExercise(opt.training.landscape(opt.course),personal);
    // A custom free-flight session may have no incoming fire or no flares.
    // This isolated course needs both; do not change the saved profile.
    if(inLesson()&&opt.lesson==5){opt.enemyFire=true;opt.defense=true;}
    jet.cfg=opt.craft[opt.aircraft];jet.cfg.legacyConversion=opt.legacyFlight;jet.cfg.legacyCollective=opt.legacy213;
    jet.cfg.legacyEnergy=opt.legacy214||opt.legacy213;
    // ASUE flight.js:324-329. UE's two guided lessons keep their own course anchor.
    const bool training=inLesson()&&(opt.lesson==4||opt.lesson==5);
    Vec3 start=duel()?terrain.entry(false,inLesson(),opt.course==3&&!opt.legacyFlight):training?terrain.range:(opt.aircraft?terrain.rotor:terrain.jet);
    double yaw=duel()?terrain.duelYaw:training?terrain.rangeYaw:(opt.aircraft?terrain.rotorYaw:terrain.jetYaw);
    if(opt.startRange&&(opt.course==0||opt.course==2)&&opt.aircraft!=3){
        start=terrain.calibration-Vec3{double(opt.startRange),0,0};
        yaw=0;
    }
    if(personal){start=personal->start;yaw=personal->yaw;}
    if(inLesson()&&opt.lesson>=15){
        const auto target=terrain.boards.front();
        start=target-Vec3{575.,0.,0.};yaw=0.;
    }
    const double floor=terrain.floor(start.x,start.y);
    const double defaultHeight=training?start.z-floor:(opt.aircraft?400.:600.); // tuning.js:21
    agl=std::min(opt.spawnHeight?double(opt.spawnHeight):defaultHeight,jet.ceiling());
    if(personal)agl=clamp(personal->playerAGL,50.,jet.ceiling());
    start.z=floor+agl;
    arcade={};drill={};
    if(Arcade::supported(opt.course)){
        traffic={};arcade.reset(opt,terrain,traffic.targets);
        start=arcade.start;yaw=arcade.heading;
        agl=start.z-terrain.floor(start.x,start.y);
    }
    if(Training::active(opt.course)){
        traffic={};drill.reset(opt,terrain,traffic.targets);
        start=drill.start;yaw=drill.yaw;agl=start.z-terrain.floor(start.x,start.y);
    }
    if(inLesson()&&opt.lesson>=9){
        // Repeatable exercise geometry only. Never change the saved spawn.
        agl=opt.lesson>=15?230.:opt.lesson==12?655.:500.;
        start.z=floor+agl;
    }
    jet.reset(start,Quat::euler(yaw,drill.pitch,0),inLesson()&&opt.lesson==13&&jet.cfg.legacyEnergy?63.:drill.active()?drill.speed:arcade.speed);
    courseStep={};courseStep.height=start.z;courseStep.entry=start;
    courseStep.heading=courseStep.lastYaw=yaw;courseStep.startSpeed=jet.vel.length();
    if(drill.aa()){jet.rpm=810.;jet.vertical=false;jet.grounded=true;jet.blend=0.;}
    ord.oldRecovery=opt.legacy212||opt.legacy211||opt.legacyFlight;
    ord.mount(craft());
    ord.configure(jet.cfg.data210||drill.active(),jet.cfg.data212||drill.active(),opt.classicScore&&!drill.active(),opt.difficulty,
                  opt.rangeScale,opt.dropScale,opt.travelScale,opt.defense||arcade.active()||drill.active(),opt.skillMap==-1||arcade.active()||drill.active(),opt.fittedGuidance||drill.active(),opt.tableFire||drill.active(),opt.legacyDistances,opt.legacyScenario,opt.legacy211);
    ord.configureFeel(opt.fittedFeel());
    ord.reset(opt.seed);
    ord.configureThreats(opt.groundPace,opt.wavePace,opt.waveScale,opt.lockStrength,opt.waveSpeeds);
    if(drill.aa()){
        ord.durability(opt.training.aaHealth);
    }else if(Training::adjustable(opt.course)&&!opt.legacy213){
        ord.durability(opt.training.rules(opt.course).hp);
    }
    if(drill.aa()||drill.delivery())drill.armOpponent(ord,opt.seed);
    if(drill.aa()&&!opt.legacy211&&!opt.legacyFlight&&!traffic.targets.empty()){
        auto& enemy=traffic.targets.front();
        if(!drill.standoff)enemy.rot=Quat::euler(pi,-39.*rad,0.);
        drill.pilot.reset(jet,enemy);
        drill.entryHeading=drill.holdYaw=pi;
    }
    if(!arcade.active()&&!drill.active())traffic.reset(terrain,opt,opt.classicScore,jet.pos,&jet);
    if(coached()&&opt.lesson==4)
        for(auto& t:traffic.targets)if(t.kind==Unit::Dummy)t.unlimited=true;
    if(inLesson()&&opt.lesson>=15){
        for(auto& t:traffic.targets)if(t.kind==Unit::Dummy){
            t.unlimited=true;courseStep.target=t.id;courseStep.anchor=t.pos;break;
        }
    }
    audio.reset();fx.reset();contact={};cue={};contactPairs.clear();releaseFrame=0;pcm.fill(0); previous=traffic.targets;
    history.clear(); last={};ticks=0;
    second=returning=grounded=mapOpen=demo=high=passed=miss=false;
    previousGear=gear=previousRollMetres=rollMetres=0;
    previousPhase=jet.rotorPhase;
    altitudeTrail.clear();mapTrail.clear();sampleIn=0;peak=agl;
    gearDown=false;
    station=ping=score=lessonBits=baseScore=0;
    lessonTag=0; lessonPeak=flareDemonstration=0;
    hoverTime=markedLeft=pingLeft=modeRejected=rollSum=0;
    nextMark=checkInterval(opt,ord.rules()); sessionStartHeading=yaw;
    lastHit=lastDamage=killTime=serviceTime=lastPing=-10;
    hit={};damage={};service={};waypoint={};
    markHeld=selectHeld=flareHeld=repairHeld=false;
}
void RangeSession::configure(const Options& settings){
    Options o=settings;o.normalize();
    if(requiresRestart(opt,o)){reset(o,terrain.personal());return;}
    if(!o.flightAssist)cue={};
    if(drill.aa()&&(opt.training.leadMode!=o.training.leadMode||opt.training.takeover!=o.training.takeover))
        drill.setControl(o.training.takeover,o.training.leadMode);
    opt=o;
    if(drill.aa())drill.exteriorFov=o.training.aaFov;
    if(inLesson()&&opt.lesson==5){opt.enemyFire=true;opt.defense=true;}
    jet.cfg=opt.craft[opt.aircraft];jet.cfg.legacyConversion=opt.legacyFlight;jet.cfg.legacyCollective=opt.legacy213;
    jet.cfg.legacyEnergy=opt.legacy214||opt.legacy213;
    ord.configure(jet.cfg.data210||drill.active(),jet.cfg.data212||drill.active(),opt.classicScore&&!drill.active(),opt.difficulty,
                  opt.rangeScale,opt.dropScale,opt.travelScale,opt.defense||arcade.active()||drill.active(),opt.skillMap==-1||arcade.active()||drill.active(),opt.fittedGuidance||drill.active(),opt.tableFire||drill.active(),opt.legacyDistances,opt.legacyScenario,opt.legacy211);
    ord.configureFeel(opt.fittedFeel());
    ord.configureThreats(opt.groundPace,opt.wavePace,opt.waveScale,opt.lockStrength,opt.waveSpeeds);
}
Camera RangeSession::camera(double fraction) const {
    if(drill.aa())return drill.camera(jet,terrain,fraction,16./9.);
    return jet.camera(fraction,[this](double x,double y){return terrain.below(x,y,jet.pos.z+.01);},
                      16./9.,opt.legacy213?0.:opt.training.airFov);
}
Camera RangeSession::displayCamera(double fraction,int pixelHeight,int pixelWidth,int observer) const {
    const double aspect=pixelHeight>0&&pixelWidth>0?double(pixelWidth)/pixelHeight:16./9.;
    const auto floor=[this](double x,double y){return terrain.below(x,y,jet.pos.z+.01);};
    if(drill.aa())return drill.camera(jet,terrain,fraction,aspect,observer);
    const double exterior=opt.legacy213?0.:opt.training.airFov;
    Camera c=jet.camera(fraction,floor,aspect,exterior);
    if(showingCrash()) {
        // A cinematic layer only. Stop gameplay at first physical contact.
        // A cockpit pilot cuts outside instead of seeing inside a wall.
        Jet external=jet;
        external.observerSeat(false);
        c=external.camera(1.,floor,aspect,exterior);
        const auto& hit=contact.event;
        const auto n=hit.surface.normal;
        const double t=fx.aftermath;
        const bool water=hit.surface.skin==ContactSkin::Water;
        const double travel=-std::expm1(-t*4.3)/4.3;
        Vec3 offset=jet.vel*travel-Vec3{0,0,(water?4.5:4.905)*t*t};
        if(!water) {
            offset-=n*std::min(0.,dot(offset,n));
            Vec3 probe=jet.pos+offset;
            offset.z=std::max(offset.z,terrain.floor(probe.x,probe.y)+groundClearance()-jet.pos.z);
            if(auto h=terrain.sweep(jet.pos,jet.pos+offset,.8,true,false))offset*=h.fraction;
        }
        c.bodyPos=jet.pos+offset;
        const auto spin=contact.spin;
        // Damping a post-impact angular impulse as quickly as translation
        // can make a wreck hang nose-first against a wall. Pitch into the
        // loss of support after a high nose strike and let off-centre hits
        // retain their roll. Never rotate the simulated or replay pose.
        const double wall=water?0.:1.-smooth(.25,.85,std::abs(n.z));
        const double deflect=wall*smooth(9.,65.,hit.closing);
        const double pitchDown=(hit.station==Station::Nose?.63:.20)*deflect*
                               smooth(.055,1.24,t)*sat(jet.rot.up().z);
        const double angularTravel=mix(travel,-std::expm1(-t*1.45)/1.45,wall);
        c.bodyRot=(Quat::axis(spin,spin.length()*angularTravel)*jet.rot*
                   Quat::euler(0.,-pitchDown,0.)).unit();
        if(!water){
            // Keep the impacting station on the visible side of the plane
            // after angular recoil. Only the render transform is affected.
            const auto lever=c.bodyRot.rotate(jet.rot.conj().rotate(hit.arm));
            const double gap=dot(c.bodyPos+lever-hit.surface.point,n);
            if(gap<0.)c.bodyPos-=n*gap;
        }
        // Preserve the chase side and horizon. Retract an occluded boom,
        // smoothing the camera independently of the wreck's angular motion.
        const Vec3 look=mix(c.bodyPos,hit.surface.point,.36)+Vec3{0,0,.52};
        const double side=dot(hit.arm,c.rot.right())>=0.?1.:-1.;
        const double orbit=side*deflect*.58*smooth(.02,1.02,t);
        const auto pan=Quat::axis({0,0,1},orbit);
        const Vec3 eye=jet.pos+pan.rotate(c.pos-jet.pos)+offset*.29+Vec3{0,0,1.2+1.8*t}+n*(1.45*t);
        c.pos=eye;
        if(auto obstruction=terrain.sweep(look,eye,.34)) {
            c.pos=mix(look,eye,std::max(.04,obstruction.fraction-.015));
        }
        c.pos.z=std::max(c.pos.z,terrain.floor(c.pos.x,c.pos.y)+1.15);
        const Vec3 d=look-c.pos;
        c.rot=Quat::euler(std::atan2(d.y,d.x),std::atan2(d.z,std::hypot(d.x,d.y)),0.);
        c.offsetX=c.offsetY=c.zoom=c.pulseX=c.pulseY=0.;
        c.vfov=clamp(c.vfov,52.,76.);
        c.rear=c.pilot=false;
        return c;
    }
    if(rivalReplay()&&(observer==2||observer==3)){
        if(watchingRival()){
            // The active player's transform and ballistic sight stay intact.
            // Only move the replay lens. Interpolate the rival with the same
            // sample and fraction used by the model draw pass.
            const auto& target=traffic.targets.front();
            const auto& pilot=traffic.rivalPilot.body;
            Vec3 centre=target.pos;
            if(!previous.empty()&&previous.front().id==target.id&&previous.front().hp>0.&&
               (target.pos-previous.front().pos).length()<12.)
                centre=mix(previous.front().pos,target.pos,clamp(fraction,0.,1.));
            const auto rig=pilot.camera(fraction,{},aspect);
            const bool side=observer==3;
            const double scale=target.kind==Unit::Scout?.74:target.kind==Unit::Heavy?1.04:1.;
            // Keep the smoothed chase horizon through a loop, including at
            // the poles. Do not derive an unstable yaw from the nose alone.
            const auto offset=side?Vec3{-9.5,-22.5,5.2}:Vec3{-24.8,2.9,6.3};
            auto from=centre+rig.rot.rotate(offset*scale);
            if(auto obstacle=terrain.sweep(centre,from,.28))
                from=mix(centre,from,std::max(.02,obstacle.fraction-.015));
            from.z=std::max(from.z,terrain.floor(from.x,from.y)+1.);
            const Vec3 lead=side?Vec3{2.5,0.,.35}:Vec3{4.8,0.,1.45};
            const auto view=rig.rot.conj().rotate(centre-from)+lead*scale;
            c.pos=from;
            c.rot=(rig.rot*Quat::euler(std::atan2(view.y,view.x),
                    std::atan2(view.z,std::hypot(view.x,view.y)),0.)).unit();
            c.vfov=side?39.:46.;
            c.pilot=c.rear=false;
            c.offsetX=c.offsetY=c.pulseX=c.pulseY=c.zoom=c.sightX=c.sightY=0.;
            return c;
        }
        observer=0; // Return to the original view while the next hull is spawning.
    }
    if(arcade.active()&&(observer==2||observer==3)){
        // Post-flight range cameras are pure views of the recorded scene.
        // Never retarget a launcher or replace the recorded body transform.
        const bool detail=observer==3;
        const double t=ord.time;
        Vec3 aim{};
        if(arcade.mode==Arcade::swarm){
            const Vec3 site=arcade.focus;
            if(detail&&arcade.cameraPost>=0&&arcade.cameraPost<int(traffic.targets.size())){
                const auto& post=traffic.targets[arcade.cameraPost];
                const auto base=post.pos;
                c.pos=base+Vec3{1.13,4.25,-.46};
                aim=base+Vec3{-.55,0,.29};
                c.vfov=34.;
            }else{
                c.pos=site+Vec3{145.,17.+8.*std::sin(t*.21),12.};
                const double track=smooth(5.25,7.7,t);
                aim=site+Vec3{-24.,-3.,18.+11.5*track};
                c.vfov=24.+3.*track;
            }
        }else if(arcade.mode==Arcade::blockade&&!detail&&traffic.targets.size()==2){
            const auto& aa=traffic.targets[c.bodyPos.x<145.?0:1];
            c.pos=aa.pos+Vec3{10.,-12.,3.};
            aim=aa.pos+Vec3{-2.,-.4,2.3};
            c.vfov=34.;
        }else{
            const double size=opt.aircraft==3?1.86:opt.aircraft==2?1.24:1.;
            const auto tangent=arcade.legacy?Quat{}:Quat::euler(jet.viewHeading(),0.,0.);
            c.pos=c.bodyPos+tangent.rotate(detail?Vec3{9.5,-17.8,2.7}:Vec3{-18.,5.2,3.25})*size;
            aim=c.bodyPos+tangent.rotate({detail?0.:4.,0.,.35});
            c.vfov=detail?30.:34.;
        }
        c.pos.z=std::max(c.pos.z,floor(c.pos.x,c.pos.y)+.7);
        const Vec3 d=aim-c.pos;
        c.rot=Quat::euler(std::atan2(d.y,d.x),std::atan2(d.z,std::hypot(d.x,d.y)),0.);
        c.offsetX=c.offsetY=c.zoom=c.pulseX=c.pulseY=0.;
        c.pilot=c.rear=false;
        return c;
    }
    if(observer==0)jet.frameView(c,fraction);
    if(observer!=0){
        // Viewing a coach or a tape cannot change the recorded controls, aim
        // ray, cockpit zoom, score, or the next step of the demonstration.
        Jet spectator=jet;
        spectator.observerSeat(observer>0);
        Camera view=spectator.camera(fraction,floor,aspect,exterior);
        spectator.frameView(view,fraction);
        view.aimOrigin=c.aimOrigin;view.aimDir=c.aimDir;view.aimUp=c.aimUp;
        c=view;
    }
    // With inertia disabled the rig is rigid. Keep thin wing and
    // skid edges on the same sample grid. Round once at the final resolution,
    // before vibration and hit feedback. The HUD projects with this same eye.
    // Never snap the firing ray, the camera arm, the body or the simulation.
    if(pixelHeight>0&&jet.cfg.follow<=0.&&!c.pilot&&!c.rear&&!jet.observing()&&c.zoom==0.){
        const auto align=[pixelHeight](double offset,double pulse){
            return std::round((offset-pulse)*pixelHeight)/pixelHeight+pulse;
        };
        c.offsetX=align(c.offsetX,c.pulseX);c.offsetY=align(c.offsetY,c.pulseY);
    }
    impact.apply(c,jet,ord.time,lastDamage);
    if(c.pilot&&!c.rear) {
        // The reticle, the glass, the simulated aim ray and the view must
        // agree even during zoom, a C cut, a hit or a coach-seat override.
        // Retain look-around without steering the weapon toward the head.
        if(jet.pilot) {
            // Keep the same longitudinal eye station. A lateral difference
            // between the supplied eye and sight would otherwise give a
            // zero at 300 m only, with parallax that grows under zoom.
            c.pos=c.aimOrigin+c.aimDir*dot(c.pos-c.aimOrigin,c.aimDir);
        }
        const auto basis=jet.observing()?c.bodyRot:c.rot;
        const auto ref=basis.conj().rotate(c.aimOrigin-c.pos+c.aimDir*300.);
        const double lens=std::tan(.5*c.vfov*rad);
        if(ref.x>1.e-6&&lens>0.) {
            const double x=-.5*ref.y/(ref.x*lens),y=-.5*ref.z/(ref.x*lens);
            // Move only the interior shell with small head/impact
            // displacements. The optical axis must not drift with the shell.
            const double dx=clamp(c.offsetX-x,-.02,.02),dy=clamp(c.offsetY-y,-.02,.02);
            const double span=2.*lens*(.5+c.cabinFit.x);
            if(!jet.observing()&&observer==0)c.cabinShift+=Vec3{0.,span*dx,span*dy};
            c.offsetX=x;c.offsetY=y;c.sightX=c.sightY=0.;
            c.pulseX=c.pulseY=0.;
        }
    }
    return c;
}
const Target* RangeSession::actor(int id) const{
    if(id>0)for(const auto& t:traffic.targets)if(t.id==id&&t.hp>0)return &t;
    return nullptr;
}
bool RangeSession::visible(const Target& t,const Camera& eye) const{
    if(t.hp<=0)return false;
    const Vec3 delta=t.pos-eye.pos;
    return dot(delta,eye.rot.forward())>0&&terrain.trace(eye.pos,t.pos)>=delta.length()-.1;
}
void RangeSession::spot(const Camera& c){
    double best=std::cos(7.*rad);
    ping=0;pingLeft=6;lastPing=ord.time;
    for(auto& t:traffic.targets){
        const Vec3 d=t.pos-c.aimOrigin;
        double quality=dot(d.unit(),c.aimDir);
        if(!t.scenery&&t.hp>0&&quality>best&&terrain.trace(c.aimOrigin,t.pos)>=d.length()-.1){best=quality;ping=t.id;}
    }
    if(auto* selectedActor=actor(ping))waypoint=selectedActor->pos;
    else waypoint=c.aimOrigin+c.aimDir*std::min(1600.,terrain.trace(c.aimOrigin,c.aimOrigin+c.aimDir*1600));
}
// flight.js:659-670, client212.js:24-36. Score is sampled after player
// shots and before the current wave. Do not count a dodge twice.
void RangeSession::highThreat(int currentScore) {
    const auto& rules=ord.rules();
    const double now=ord.time;
    if(coached()||!opt.enemyFire||opt.course==0||(opt.course==2&&!opt.threats)||
       (inLesson()&&opt.lesson<5)){markedLeft=0;high=false;return;}
    if(markedLeft>0.) {
        markedLeft=markedLeft<=dt+1.e-8?0:markedLeft-dt;
        if(!markedLeft)nextMark=now+checkInterval(opt,rules);
    }else if(now+1.e-8>=nextMark&&!ended()){
        if(opt.markDelay!=-1||(currentScore-baseScore)*rules.markRatio*rules.markMultiplier>=rules.markThreshold){
            markedLeft=30.;
            if(opt.markDelay==-1)baseScore=currentScore;
            audio.marked();
        }else nextMark=now+checkInterval(opt,rules);
    }
    high=markedLeft>0;
}
void RangeSession::collect(){
    for(const CombatEvent& e:ord.events){
        score=std::max(0,score+e.scoreDelta);
        switch(e.kind){
            case EventKind::Hit:hit=e;lastHit=e.time;break;
            case EventKind::Kill:killTime=e.time;break;
            case EventKind::Death:
                nextMark=ord.time+checkInterval(opt,ord.rules());
                if(opt.markDelay==-1&&markedLeft>0)nextMark=std::max(nextMark,ord.time+ord.rules().markDeath);
                markedLeft=0;high=false;
                [[fallthrough]];
            case EventKind::Damage:damage=e;lastDamage=e.time;break;
            case EventKind::Resupply:
            case EventKind::Repair:
            case EventKind::Flare:if(!e.enemy){service=e;serviceTime=e.time;}break;
            default:continue;
        }
        history.push_front(e);
        if(history.size()>60)history.pop_back();
    }
}
#include "CombatSchool.inl"
void RangeSession::commandDemo(Command& input) const{
    const double t=ord.time;
    const bool wing=opt.aircraft==0;
    input={};input.demo=1;
    if(coached()&&flyLesson(input))return;
    if(opt.lesson>=9){combatLesson(input);return;}
    auto& f=input.flight;
    // Route all assistance through the same input filters as the live pilot.
    // Convert local angular errors into per-tick mouse counts, including the
    // selected profile and zoom. No poses or weapon state are written here.
    const auto steer=[&](Vec3 direction,const Camera* sight=nullptr){
        // Track the unshaken sight, including its downward angle. Aiming
        // straight along the fuselage would leave a permanent vertical error.
        auto local=jet.rot.conj().rotate(direction.unit());
        if(sight) {
            const Vec3 aim=jet.rot.conj().rotate(sight->aimDir);
            local=Quat::euler(0,-std::atan2(aim.z,aim.x),0).rotate(local);
        }
        const auto& cfg=jet.cfg;
        const double sensitivity=cfg.sensitivity*(1.+(cfg.zoomSens*.01-1.)*jet.zoom);
        f.dx=clamp(90.*std::atan2(local.y,local.x)/(sensitivity*cfg.yawGain),-48.,48.);
        f.dy=clamp(78.*std::asin(clamp(local.z,-1.,1.))/(sensitivity*cfg.pitchGain),-44.,44.);
        if(cfg.invertY)f.dy=-f.dy;
    };
    const auto lift=[&](double height){
        f.throttle=clamp(.14+.018*(height-agl)-.13*jet.vel.z,.015,.95);
    };
    switch(opt.lesson){
        case 0:
            f.throttle=t<3?1.:t<5?-1.:0.;f.boost=wing&&t>1&&t<3;
            f.pitch=wing&&t>1.6&&t<2.08?.55:0;f.balance=t>3.;break;
        case 1:
            f.roll=t<1.35?.63:t<3.85?-.68:0;
            f.yaw=t<1.35?.37:t<3.85?-.3:0;f.balance=t>4.;break;
        case 2:
            f.roll=t<1?.68:0;f.view=(t>=1&&t<1.07)||(t>=4&&t<4.07);
            f.look=t>=1.6&&t<3;f.dx=f.look?2.:0.;f.zoom=t>4.6&&t<6.7;
            f.balance=t>3.7;break;
        case 3:
            if(wing||opt.aircraft==3){
                const double until=jet.transitionDuration()+1.8+(wing?jet.cfg.cooldown:0.);
                f.mode=(t>.55&&t<.66)||(t>until&&t<until+.1);
                f.brake=t>=2&&t<until;f.throttle=jet.blend>.6?.31:0;
            }else{f.brake=t>1&&t<3.15;f.throttle=t<.95?.5:0.;f.yaw=t<1?.95:0.;}
            f.balance=t>2;break;
        case 4:{
            const Camera c=camera();
            const Target* target=actor(lessonTag);
            if(!target || !visible(*target,c)){
                // Select the visible practice board nearest the range spawn.
                // Hold that identity instead of switching to every crossing actor.
                target=nullptr;
                double nearest=1.e30;
                for(const auto& a:traffic.targets) if(a.kind==Unit::Dummy&&a.hp>0){
                    const double dist=(a.pos-terrain.range).length2();
                    if(dist<nearest&&visible(a,c)){nearest=dist;target=&a;}
                }
            }
            if(!target) {f.balance=true;break;}
            const auto& round=ord.spec(selected());
            const Vec3 goal=target->pos;
            const Vec3 delta=goal-jet.pos;
            const double range=delta.length();
            const bool observer=opt.aircraft==3;
            // Tap once to enter a rotor seat and once again to engage zoom.
            f.zoom=t>.6&&(!jet.cfg.zoomTap||!jet.pilot||jet.zoom>0||!last.flight.zoom);
            if(!wing)lift(185.);
            if(!wing&&!observer&&range>.83*round.range){
                // Helicopters need a forward tilt to close the distance to the
                // board. Full throttle on a level rotor just climbs in place.
                const Vec3 flat{delta.x,delta.y,0};
                steer(flat.unit()+Vec3{0,0,-.56});
                break;
            }
            if(!wing&&!observer&&jet.vel.length()>(last.flight.brake?2.:20.)){
                // Finish the approach with a normal hover brake. Release it
                // before fine aiming so the levelling assist does not fight pitch.
                f.brake=true;f.throttle=0.;break;
            }
            const Vec3 muzzle=jet.pos+c.aimUp*.8;
            const double distance=(goal-muzzle).length();
            const double speed=std::max(1.,round.speed);
            const double travel=distance/speed,fall=std::max(0.,distance-round.flat)/speed;
            // Mirror the practice model's 300 m convergence and post-flat
            // drop. The live shot still goes through normal spread and traces.
            const Vec3 correction=c.aimOrigin-muzzle;
            const Vec3 lateral=correction-c.aimDir*dot(correction,c.aimDir);
            const Vec3 aim=observer?goal-c.aimOrigin:goal+target->vel*travel-muzzle
                                +Vec3{0,0,.5*round.gravity*fall*fall}-lateral*(distance/300.);
            steer(aim,&c);
            const double error=(aim.unit()-c.aimDir).length();
            input.mark=ping!=target->id && !markHeld && error<.022;
            input.fire=!observer && ping==target->id && distance<round.range && error*distance<4.5;
            break;
        }
        case 5:
            // Show an incoming (not just a red tracking) warning for enough
            // frames to read it. The ejected countermeasure remains visible.
            input.flare=lessonPeak>=.42&&!ord.alerts.empty()&&ord.alerts.front().stage==AlertStage::Incoming;
            f.roll=ord.flareLeft>0?.45:0;f.balance=ord.flareCool>0&&ord.flareLeft<=0;break;
        case 6:
            if(!actor(lessonTag)&&!traffic.targets.empty()) {
                // A low rival may be hidden by the ridgeline at the start.
                // Wait for a clear sight line and align before tapping Mark.
                const auto& rival=traffic.targets.front();
                const auto c=camera();
                const Vec3 bearing=(rival.pos-c.aimOrigin).unit();
                const double front=dot(c.aimDir,bearing);
                if(front>.35&&visible(rival,c)) {
                    if(!wing) lift(410.);
                    steer(bearing,&c);
                    input.mark=t>.35&&!markHeld&&front>std::cos(5.*rad);
                    break;
                }
            }
            if(wing) {
                f.throttle=1;f.boost=t<5;
                f.roll=t>7&&t<8?.75:0;f.balance=t>8.;
            } else {
                lift(375.);
                if(t>.45) steer({std::cos(sessionStartHeading),std::sin(sessionStartHeading),-.55});
            }
            break;
        case 7:
            if(wing){
                // Build speed away from the boundary, then arrest the pull
                // from the measured integrated pitch instead of a fixed time.
                f.boost=t<4.8;
                f.pitch=t>3.7&&rollSum<6.13?1.:0.;
                f.balance=rollSum>=6.13;
            }else{
                f.pitch=t<1?-.5:0;f.yaw=t>1&&t<4?.85:0;
                if(t>=1.&& !opt.legacyFlight){
                    f.pitch=clamp(-std::asin(clamp(jet.rot.forward().z,-1.,1.))*1.75-.41*jet.pitchRate,-.65,.65);
                    lift(405.);
                }else f.balance=t>=4;
            }
            break;
        case 8:{
            const double turn=std::abs(angle(headingOf(jet.rot)-sessionStartHeading));
            const double bank=std::atan2(-jet.rot.right().z,jet.rot.up().z);
            if(wing) {
                f.throttle=t<1.1?.8:.15;
                if(turn<.75&&!lessonBits){
                    f.roll=clamp((.91-bank)*1.9,-.9,.9);
                    f.yaw=.73;f.pitch=bank>.49?.62:0.;
                }else{
                    f.roll=bank>.08?-.68:0.;f.balance=true;
                }
            }else{
                lift(399.);
                if(turn<1.24&&!lessonBits){
                    f.roll=clamp((.38-bank)*2.4,-.85,.85);
                    f.yaw=t>.4?.88:0.;f.pitch=-.19;
                }else{f.brake=true;f.balance=true;}
            }
            break;
        }
    }
}
void RangeSession::lessonCheck(){
    const auto& f=last.flight;
    const bool wing=opt.aircraft==0;
    if(passed)return;
    if(coached()){measureLesson();return;}
    if(opt.lesson>=9){gradeCombat();return;}
    switch(opt.lesson){
        case 0:{
            const double speed=wing?jet.vel.length():jet.vel.z;
            lessonPeak=std::max(lessonPeak,speed);
            if((f.throttle>0||f.boost)&&(wing?jet.acceleration>.2:jet.vel.z>1.))lessonBits|=1;
            if(lessonBits && f.throttle<0 && speed<lessonPeak-.5)lessonBits|=2;
            break;
        }
        case 1:
            if(jet.rollRate>.24)lessonBits|=1;
            if(jet.rollRate<-.24)lessonBits|=2;
            break;
        case 2:
            if(jet.pilot)lessonBits|=1;
            if(lessonBits&&f.look&&(jet.rear||std::hypot(jet.lookYaw,jet.lookPitch)>.002))lessonBits|=2;
            if(lessonBits==3&&f.look)return;
            break;
        case 3:
            if(wing||opt.aircraft==3){
                const bool phase=wing?jet.mode==JetMode::Hover:jet.mode==JetMode::Cruise;
                if(phase)lessonBits|=1;
                if(lessonBits&&(wing?jet.mode==JetMode::Cruise:jet.mode==JetMode::Hover))lessonBits|=2;
            }else{
                if(std::abs(jet.yawRate)>.2)lessonBits|=1;
                if(lessonBits&&(f.brake||f.balance)&&jet.vel.length()<1.)lessonBits|=2;
            }
            break;
        case 4:
            if(ping>0){lessonBits|=1;lessonTag=ping;}
            if(opt.aircraft==3&&ping>0&&jet.zoom>.8)lessonBits|=2;
            for(const auto& e:ord.events)
                if(lessonTag>0&&e.kind==EventKind::Hit&&!e.enemy&&e.target==lessonTag)lessonBits|=2;
            break;
        case 5:
            if(!ord.alerts.empty()&&ord.alerts.front().stage==AlertStage::Incoming){
                lessonPeak+=dt;
                lessonBits|=1;
            }else lessonPeak=0.;
            if(lessonBits&&ord.flareLeft>0&&ord.alerts.empty()){
                flareDemonstration+=dt;
                if(!demo||flareDemonstration>.64)lessonBits|=2;
            }else flareDemonstration=0.;
            break;
        case 6:
            if(ping>0){lessonBits|=1;lessonTag=ping;}
            if(const auto* t=actor(lessonTag);t&&isAirUnit(t->kind)&&ord.time>4){
                const Vec3 startAxis{std::cos(sessionStartHeading),std::sin(sessionStartHeading),0};
                const Vec3 relative=t->pos-jet.pos;
                if(dot(relative,jet.rot.forward())<0&&dot(relative,startAxis)<0)lessonBits|=2;
            }
            break;
        case 7:
            rollSum+=jet.pitchRate*dt;
            if(wing?rollSum>pi*.92&&jet.rot.up().z<-.8:
               std::abs(angle(headingOf(jet.rot)-sessionStartHeading))>1.05)lessonBits|=1;
            if(lessonBits&&jet.rot.up().z>.92&&(!wing||(rollSum>pi*1.9&&std::abs(jet.pitchRate)<.24)))lessonBits|=2;
            break;
        case 8:{
            const double turn=std::abs(angle(headingOf(jet.rot)-sessionStartHeading));
            const double bank=std::abs(jet.rot.right().z);
            lessonPeak=std::max(lessonPeak,bank);
            if(lessonPeak>(wing?.47:.15)&&turn>=(wing?.75:1.24))lessonBits|=1;
            if((lessonBits&1)&&bank<.12&&jet.rot.up().z>.88&&std::abs(jet.rollRate)<.32&&
                (f.balance||f.brake||std::abs(f.roll)>.05))lessonBits|=2;
            break;
        }
    }
    passed=lessonBits==3;
}
std::string RangeSession::task(const Pilot& p) const{
    if(!inLesson())return {};
    if(passed)return demo?"示范完成    F2 接管并从头练习":"已完成    F3 下一项    F2 再看示范";
    if(coached())return coachHint(p);
    if(opt.lesson>=9)return combatHint(p);
    auto key=[&](Act a){return "  "+p.lessonKey(a,true)+"  ";};
    const bool wing=opt.aircraft==0,tilt=opt.aircraft==3,first=(lessonBits&1)!=0;
    const auto& f=last.flight;
    switch(opt.lesson){
        case 0:
            if(demo&&f.throttle>0)return wing?"保持"+key(Act::More)+"建立空速，注意加力热量与升降率。":
                "保持"+key(Act::More)+"增加升力，观察离地高度和升降率。";
            return first?"按"+key(Act::Less)+"减速，留意松杆后的惯性。":"按"+key(Act::More)+(wing?"建立空速。":"建立升力。");
        case 1:
            if(demo&&f.roll>0)return "按住"+key(Act::RollR)+"建立坡度，观察地平线。";
            return first?"按"+key(Act::RollL)+"反打，抵消滚转惯性。":"按"+key(Act::RollR)+"向右横滚。";
        case 2:
            if(lessonBits==3)return "松开"+key(Act::Look)+"，观察视线回到机头。";
            return (first?std::string("按住"):key(Act::Seat)+"进入座舱，按住")+key(Act::Look)+
                   (wing||tilt?"转动鼠标再松开。":"观察后方再松开。");
        case 3:
            if(wing||tilt){
                if(jet.mode==JetMode::Entering||jet.mode==JetMode::Leaving)return "切换中，观察喷口或短舱角度，保持离地高度。";
                if(jet.cool>0)return "等待冷却结束，保持高度。按住切换键不会连续换挡。";
                return "按"+key(Act::Mode)+(wing==first?"恢复巡航，观察速度建立。":"转入悬停，观察下降率。");
            }
            return first?"按"+key(Act::Power)+"制动，观察水平速度回到零附近。":key(Act::Right)+"偏航，先建立转向。";
        case 4:
            if(!first)return "对准目标，按"+key(Act::Mark)+"标记，确认车型和距离。";
            return tilt?"按"+key(Act::Zoom)+"放大观察已标记的目标。":"用"+key(Act::Shoot)+"点射已标记的目标，按弹着修正。";
        case 5:
            if(!ord.alerts.empty()&&ord.alerts.front().stage==AlertStage::Incoming)
                return "现在按"+key(Act::Flare)+"热诱，转向避开仍在直飞的弹体。";
            if(ord.flareLeft>0)return "热诱已生效。保持转向，避开已脱锁的弹体。";
            if(!ord.alerts.empty()&&ord.alerts.front().stage==AlertStage::Locked)
                return "已被锁定，等到显示「导弹来袭」再按"+key(Act::Flare)+"。";
            return "看弧线判断来向，等「导弹来袭」再按"+key(Act::Flare)+"。";
        case 6:return first?"留出横向间距，交会后观察对手转向。":
                "迎头交会前，将准星对准对手，按"+key(Act::Mark)+"标记。";
        case 8:
            if(first||f.balance||f.brake)return (wing?"反打 "+key(Act::RollL)+"，接近平翼时松杆。":"松偏航，用"+key(Act::Power)+"制动收杆。");
            if(f.roll<-.05)return key(Act::RollL)+"反打控制坡度，保持"+key(Act::Right)+"继续转向。";
            if(wing)return f.pitch>.05?"配合"+key(Act::Up)+"和"+key(Act::Right)+"切入圈内，避免继续加大坡度。":
                     "按"+key(Act::RollR)+"压坡度，再配合"+key(Act::Up)+"和"+key(Act::Right)+"切圈。";
            return "用"+key(Act::RollR)+"建立侧移，配合"+key(Act::Right)+"保持偏航。";
        default:
            if(wing){
                if(f.balance||rollSum>=6.13)return "松开上拉，轻点"+key(Act::Down)+"抵消抬头。水平后松杆。";
                if(first)return "已过顶，保持"+key(Act::Up)+"，接近水平时松杆改平。";
                if(demo&&f.boost&&f.pitch==0)return "按住"+key(Act::Boost)+"建立进入 Loop 所需的速度。";
                return key(Act::Up)+"保持抬头越过顶点，看地平线和速度。";
            }
            return first?"反打"+key(Act::Left)+"，轻点"+key(Act::Up)+"收住前速。":key(Act::Right)+"持续转向脱离。";
    }
}
#include "PracticeProgram.inl"
#include "AircraftContacts.inl"
void RangeSession::step(Command input,const std::vector<ThreatRequest>* extra){
    if(finished())return;
    ++ticks;
    if(inLesson()&&input.demo){demo=input.demo==1;if(demo)commandDemo(input);}
    else demo=false;
    if(drill.aa()){
        if(!opt.legacyFlight){
            auto& drive=input.flight;
            drive.pitch=drive.roll=0.;drive.boost=drive.balance=drive.look=false;
            drive.analogPitch=drive.analogRoll=false;input.flare=false;
        }
        drill.controlAA(input,opt,terrain,jet,ord,traffic.targets,second);
    }
    if(input.select&&!selectHeld&&(opt.aircraft!=3||drill.aa()))
        second=input.select==3?!second:input.select==2;
    selectHeld=input.select!=0;
    mapOpen=input.map&&!inLesson();
    const Vec3 before=jet.pos;
    previousPhase=jet.rotorPhase;
    const auto floor=[this](double x,double y){return terrain.below(x,y,jet.pos.z+.01);};
    const auto collide=[this](Vec3 p){return terrain.insideBuilding(p,1.65);};
    FlightSurface scene{terrain.extentX,terrain.extentY,floor,collide,ord.invulnerable>dt+1.e-9};
    const Quat startRot=jet.rot;
    const double startBlend=jet.blend;
    if(!opt.legacyContact)scene.contact=[&](double previousHorizontal) {
        // Only startup grace is physical. Combat hit stun cannot let a
        // second collision tunnel through a wall or survive a fatal impact.
        const bool grace=scene.protectedSpawn&&ord.time<1.25&&ord.losses.empty();
        contact.resolve(jet,terrain,before,startRot,startBlend,gear,previousHorizontal,grace);
    };
    if(drill.delivery())drill.steering=input.flight;
    if(drill.aa())drill.drive(jet,input.flight,opt,terrain,selected());
    else jet.step(input.flight,agl,scene);
    modeRejected=jet.switchBlocked?.65:std::max(0.,modeRejected-dt);
    grounded=jet.grounded;
    returning=jet.returning;
    agl=jet.pos.z-floor(jet.pos.x,jet.pos.y);
    peak=std::max(peak,agl);
    if(!jet.crashed){
        sampleIn-=dt;
        if(sampleIn<=0){
            sampleIn+=.08;
            altitudeTrail.push_back(agl);
            if(altitudeTrail.size()>76)altitudeTrail.pop_front();
            if(!inLesson()){
                mapTrail.push_back(jet.pos);
                if(mapTrail.size()>76)mapTrail.pop_front();
            }
        }
    }
    previousGear=gear;
    previousRollMetres=rollMetres;
    if(!drill.aa()&&opt.aircraft==0) {
        // The supplied track runs for 2 seconds. Airshift's thresholds
        // have hysteresis so a hover on the boundary cannot chatter.
        const double groundSpeed=std::hypot(jet.vel.x,jet.vel.y);
        if(jet.onWheels)gearDown=true;
        else if(jet.blend<.22||groundSpeed>48.||agl>52.)gearDown=false;
        else if(jet.blend>.55&&groundSpeed<36.&&agl<36.)gearDown=true;
        gear=sat(gear+(gearDown?.5:-.5)*dt);
    }
    // Tyres only accumulate rolling distance on supported, fully extended gear.
    if(grounded&&!jet.wall&&gear>.985)rollMetres+=dot(jet.rot.forward(),jet.pos-before);
    const Camera c=camera();
    pingLeft=std::max(0.,pingLeft-dt);
    if(!pingLeft)ping=0;
    const bool call=input.mark&&!markHeld&&drill.delivery()&&!drill.called;
    if(input.mark&&!markHeld&&!call)spot(c);
    markHeld=input.mark;
    CombatInput in;
    in.pos=jet.pos;in.vel=jet.vel;in.rot=jet.rot;in.weapon=selected();in.craft=craft();
    in.fire=input.fire;in.flare=input.flare&&!flareHeld;in.repair=input.repair&&!repairHeld;
    flareHeld=input.flare;repairHeld=input.repair;
    in.boost=jet.boost;in.hover=jet.vertical;in.crash=jet.crashed;in.rear=jet.rear;
    if(contact.event) {
        in.contactLoss=contact.event.damage;
        in.contactPoint=contact.event.surface.point;
        in.contactDirection=contact.event.incoming.unit();
    }
    in.mapRule=arcade.active()||drill.active()?-1:opt.skillMap;in.protectedStart=ord.time+dt<5.-1.e-9;
    in.customAim=true;in.aimOrigin=c.aimOrigin;in.aimDir=c.aimDir;
    in.muzzle=jet.pos+c.aimUp*.8; // ASUE flight.js:225, before convergence.
    station=0;
    const bool enhanced=jet.cfg.data210&&jet.cfg.data212;
    for(size_t n=0;!drill.aa()&&n<terrain.supply.size();++n) {
        const Vec3 spot=terrain.supply[n];
        if(enhanced?inBox(jet.pos,spot,ord.rules().stationHalf):(jet.pos-spot).length2()<=105.*105.) {
            station=int(n+1);in.resupply=true;in.station=station;break;
        }
    }
    previous=traffic.targets;
    if(arcade.active())arcade.arm(terrain,opt,ord,traffic.targets,in);
    else if(drill.active())drill.prepare(opt,terrain,jet,ord,in,traffic.targets,call);
    else traffic.step(terrain,opt,jet,ord,in);
    if(!opt.legacy211&&!opt.legacyFlight&&!drill.active()&&!arcade.active()&&!jet.crashed)
        aircraftContacts(in,before,startRot,startBlend);
    in.beforeWaves=[this,run=std::move(in.beforeWaves)](CombatInput& command,const Ordnance& state) {
        int current=score;
        for(const auto& e:state.events)current=std::max(0,current+e.scoreDelta);
        if(!arcade.active()&&!drill.active())highThreat(current);
        traffic.marked=high;
        if(run)run(command,state);
    };
    if(extra&&!drill.active()&&(!arcade.race()||arcade.legacy)){
        in.protectedStart=false;
        in.threats.insert(in.threats.end(),extra->begin(),extra->end());
        in.allowedTypes=1023;
    }
    TerrainQuery world{floor,[this](Vec3 a,Vec3 b){return terrain.trace(a,b);},collide};
    if(terrain.imported())world.under=[this](Vec3 p){return terrain.below(p);};
    // Unlimited practice armour must not leave an already destroyed
    // airframe frozen in a live session after a fatal terrain impact.
    if(in.crash&&Training::adjustable(opt.course)&&!opt.legacy213&&
       opt.training.rules(opt.course).hp==0)ord.unlimited=false;
    ord.step(in,traffic.targets,world);
    if(drill.active()){
        drill.resolve(opt,jet,ord,world,traffic.targets);
        passed=drill.won()||(drill.strike()&&drill.targets>0&&alive());
    }
    if(opt.flightAssist&&!opt.legacy211&&!jet.observing()&&!drill.aa()&&!mapOpen)
        cue=ord.aircraftCue(in,traffic.targets,world,cue.weapon==in.weapon?cue.target:0);
    else cue={};
    if(ping){if(auto* t=actor(ping))waypoint=t->pos;else{ping=0;pingLeft=0;}}
    collect();last=input;
    if(arcade.active()){
        const int gate=arcade.cursor;
        arcade.advance(before,jet.pos,ord,traffic.targets);
        if(arcade.cursor>gate)audio.gate(arcade.gates[gate].result);
        score=arcade.points;
        passed=arcade.won();
    }
    if(inLesson())lessonCheck();
    if(jet.mode==JetMode::Hover)hoverTime+=dt;
    fx.tick(jet,ord,&warning,&terrain,&contact.event);
    if(contact.event) {
        const double pan=dot(contact.event.arm.unit(),jet.rot.right());
        audio.contactSound(contact.event.surface.skin==ContactSkin::Water,!alive(),
                           clamp((contact.event.closing+.12*contact.event.sliding)/13.,.1,1.),pan);
    }
    audio.tick(ord,jet.pos,drill.aa()?c.rot:jet.rot,craft(),speedOf(jet)/3.6,jet.throttle,jet.boost,jet.blend,
               opt.audioBank,opt.volume*.01,pcm.data(),&warning,&jet,selected(),duel(),in.fire);
}
void RangeSession::crush(std::vector<Vertex>& vertices,const Transform& local) const {
    if(!showingCrash()||fx.aftermath<=0.)return;
    const auto& h=contact.event;
    if(h.surface.skin==ContactSkin::Water)return;
    // Work in the resting frame of the airframe. Every piece samples the
    // same smooth deformation field so shared seams do not split at random.
    const Quat inverse=jet.rot.conj();
    const Vec3 n=inverse.rotate(h.surface.normal);
    const Vec3 origin=inverse.rotate(h.arm);
    const Vec3 travel=inverse.rotate(h.incoming.unit());
    Vec3 shear=travel-n*dot(travel,n);
    const double span=opt.aircraft==3?8.4:opt.aircraft==0?5.8:4.45;
    const double energy=clamp(.39+.61*h.closing/65.,.35,1.);
    const double compression=smooth(0.,.155,fx.aftermath)*energy;
    const double soot=smooth(.012,.51,fx.aftermath)*energy;
    const Vec3 fold=cross(n,std::abs(n.y)<.93?Vec3{0,1,0}:Vec3{1,0,0}).unit();
    const Vec3 lateral=cross(n,fold);
    const Quat toPart=local.rot.conj();
    const double radius2=span*span*1.85;
    for(auto& v:vertices) {
        const Vec3 p=local.point({v.x,v.y,v.z});
        const Vec3 delta=p-origin;
        if(delta.length2()>radius2)continue;
        const double d=delta.length()/span;
        const double q=1.-smooth(.0,1.,d),depth=dot(delta,n);
        const double amount=compression*q;
        const double crease=std::sin(5.31*depth+1.42*dot(delta,lateral));
        const double buckle=std::sin(2.45*dot(delta,fold)+3.57*depth);
        const Vec3 offset=(n*(.23*span+.12*buckle)-shear*(.38*q)+
                           fold*(.15*crease)+lateral*(.14*buckle))*amount;
        const Vec3 shifted=toPart.rotate(p+offset-local.pos)/local.scale;
        const Vec3 normal=(Vec3{v.nx,v.ny,v.nz}+toPart.rotate(fold*crease+lateral*buckle)*(.44*amount)).unit();
        v.x=float(shifted.x);v.y=float(shifted.y);v.z=float(shifted.z);
        v.nx=float(normal.x);v.ny=float(normal.y);v.nz=float(normal.z);
        const double scorched=soot*(1.-smooth(.07,1.34,d))*(.89+.10*crease);
        v.color=(v.color&0xff00ffffu)|(uint32_t(255.*sat(1.-scorched)+.5)<<16);
    }
}
void RangeSession::advanceCrash(){
    if(!releasing())return;
    const int duration=showingCrash()?releaseTicks:confirmTicks;
    audio.release(fx.aftermath,duration*dt,pcm.data());
    fx.aftermath=double(++releaseFrame)*dt;
}
double RangeSession::groundClearance() const {return drill.aa()?Drills::clearance(Unit::AA):opt.legacyContact?2.6:AirframeContact::clearance(opt.aircraft);}
Motion RangeSession::animation(const Camera& c,double alpha) const{
    if(c.previewSeconds>=0.){
        // Slow unpowered rotor drift on the equipment deck only.
        return {c.previewSeconds*.041,c.blend,0.,0.,0.,0.,0.,-1.};
    }
    if(drill.aa())return {ord.time,0.,drill.gunPitch,mix(drill.priorSteer,drill.steer,sat(alpha)),
        drill.gunYaw,0.,mix(drill.priorDistance,drill.rollDistance,sat(alpha)),-1.};
    const double phase=previousPhase+std::remainder(jet.rotorPhase-previousPhase,2*pi)*sat(alpha);
    const double coast=showingCrash()?(1.-std::exp(-fx.aftermath*4.8))/4.8:0.;
    return {std::max(0.,ord.time-(1.-alpha)*dt+coast),c.blend,clamp(c.pitchRate/1.3,-1.,1.),
        clamp(c.rollRate/2.,-1.,1.),clamp(c.yawRate/.85,-1.,1.),
        mix(previousGear,gear,sat(alpha)),mix(previousRollMetres,rollMetres,sat(alpha)),
        opt.aircraft==3?std::fmod(phase+coast*31.+2*pi,2*pi):-1.};
}
Transform RangeSession::nozzle(const Camera& c,const FlightModels& models) const{
    if(craft()!=Unit::Jet)return {{},{},0};
    const auto* model=models.airframe(craft());
    const auto* part=model?model->find("vtol_nozzle"):nullptr;
    if(!part)return {{},{},0};
    const Transform airframe{c.bodyPos,c.bodyRot};
    return (airframe*part->local(animation(c,1.)))*Transform{{-6.234,0,.0165},Quat::euler(pi,0,0)};
}
std::vector<uint32_t> RangeSession::mapImage(int side) const{
    side=std::clamp(side,64,2048);
    if(terrain.imported())return terrain.practiceAtlas(side);
    const double span=2.*std::max(terrain.extentX,terrain.extentY);
    std::vector<uint32_t> rgba(size_t(side)*side);
    auto byte=[](double x){return uint32_t(clamp(x+.5,0,255));};
    auto pack=[&](double r,double g,double b){return 0xff000000u|(byte(b)<<16)|(byte(g)<<8)|byte(r);};
    auto convert=[&](Vec3 p){return Vec3{(.5+p.y/span)*side,(.5-p.x/span)*side,0};};
    for(int y=0;y<side;++y)for(int x=0;x<side;++x){
        const double n=(.5-(y+.5)/side)*span,e=((x+.5)/side-.5)*span;
        const double z=terrain.ground(n,e);
        const double slope=terrain.floor(n+6,e+3)-terrain.floor(n-6,e-3);
        const double light=clamp(1.-slope*.034,.67,1.25),highLand=smooth(0,290,z);
        const double contour=std::abs(std::remainder(z,40.))<1.2?6.:0.;
        rgba[size_t(y)*side+x]=std::abs(e)>terrain.extentY||std::abs(n)>terrain.extentX?pack(13,31,42):
            z<0?pack(17,54+sat((z+15.)/15.)*18,75+sat((z+15.)/15.)*19):
            pack(43+light*(12+53*highLand)+contour,64+light*(26+35*highLand)+contour,68+light*(19+18*highLand)+contour);
    }
    for(size_t i=0;i<terrain.roads.size();i++){
        const auto& road=terrain.roads[i];
        const double radius=clamp(terrain.roadWidths[i]*.5*side/span,.58,3.);
        for(size_t k=1;k<road.size();++k){
            const Vec3 a=convert(road[k-1]),b=convert(road[k]);
            const int steps=std::max(1,int((b-a).length()*2.));
            for(int step=0;step<=steps;++step){
                Vec3 p=mix(a,b,double(step)/steps);
                for(int y=int(p.y-radius);y<=p.y+radius+1;y++)for(int x=int(p.x-radius);x<=p.x+radius+1;x++){
                    if(x<0||x>=side||y<0||y>=side)continue;
                    const double alpha=sat(radius+.5-std::hypot(p.x-x-.5,p.y-y-.5));
                    auto& pixel=rgba[size_t(y)*side+x];
                    if(alpha>0)pixel=pack(std::max(double(pixel&255),alpha*156),
                        std::max(double((pixel>>8)&255),alpha*173),std::max(double((pixel>>16)&255),alpha*169));
                }
            }
        }
    }
    return rgba;
}
} // namespace air
