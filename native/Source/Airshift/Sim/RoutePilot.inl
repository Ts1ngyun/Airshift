void RoutePilot::reset(const Jet& flight,const Target& t){
    *this=RoutePilot{};
    source=t.id;body=flight;
    body.cfg=JetConfig{};body.cfg.aircraft=int(t.kind);body.cfg.legacyCollective=flight.cfg.legacyCollective;
    body.cfg.legacyEnergy=flight.cfg.legacyEnergy;
    body.reset(t.pos,t.rot,t.vel.length());
    body.vel=t.vel;
    side=(source%2)?1.:-1.;
}
void RoutePilot::bump(const Target& t,Vec3 impulse,const Strike& hit){
    body.pos=t.pos;body.vel=t.vel;
    contact.spin+=cross(hit.arm,impulse)*.026;
    if(contact.spin.length()>1.4)contact.spin=contact.spin.unit()*1.4;
}
void RoutePilot::navigate(Vec3 goal,double speed,double lower,double upper,bool hazard,bool cruise){
    using namespace traffic;
    target=goal;
    const int kind=body.cfg.aircraft;
    const bool jet=kind==0,scout=kind==1,tilt=kind==3;
    const double heading=body.viewHeading();
    const auto nose=body.rot.forward();
    const auto front=Vec3{std::cos(heading),std::sin(heading),0.};
    const auto right=Vec3{-front.y,front.x,0.};
    const auto d=goal-body.pos;
    const double bank=std::atan2(-body.rot.right().z,body.rot.up().z);
    double error=wrap(yaw(d)-heading);
    if(std::abs(error)>2.62)error=std::copysign(std::abs(error),side);
    else if(std::abs(error)>.32)side=error<0.?-1.:1.;
    const double altitude=clamp(goal.z,lower,std::max(lower,upper));
    const double dz=altitude-body.pos.z;
    const auto axis=[](double a){return clamp(a,-1.,1.);};
    input={};
    auto& u=input;
    u.analogPitch=u.analogRoll=u.analogYaw=true;
    if(jet){
        const double bankTarget=clamp(error*1.46,-1.12,1.12)*(hazard?.46:1.);
        const double pitchTarget=clamp(.0024*dz-body.vel.z*.0065,-.18,.18);
        const double turn=clamp(1.55*error,-.62,.62);
        const double lift=clamp((pitchTarget-pitch(nose))*2.33,-.22,.22);
        u.roll=axis((bankTarget-bank)*1.49-body.rollRate*.34);
        u.pitch=axis((lift*std::cos(bank)+turn*std::sin(bank))*1.62-body.pitchRate*.55);
        u.yaw=axis((turn*std::cos(bank)-lift*std::sin(bank))*2.44-body.yawRate*.62);
        u.throttle=axis(.72+(speed-horizontal(body.vel))*.046);
        u.boost=!cruise&&speed>98.&&body.heat<.85&&std::abs(error)<.6;
    }else{
        const double forward=dot(body.vel,front),drift=dot(body.vel,right);
        const double approach=speed*clamp(std::cos(.82*error),-.18,1.);
        const double wantPitch=clamp((forward-approach)*(scout?.017:tilt?.018:.024)-.056,
                                     tilt?-.36:scout?-.52:-.68,.26);
        const double bankTarget=clamp(error*.47-drift*(scout?.025:.021),-.51,.51);
        u.roll=axis((bankTarget-bank)*1.45-body.rollRate*.35);
        u.pitch=axis((wantPitch-pitch(nose))*(scout?1.78:2.18)-body.pitchRate*.49);
        u.yaw=axis(error*(scout?.96:1.3)-body.yawRate*.49);
        const double request=clamp(dz*.31,-13.,15.);
        u.throttle=axis((request-body.vel.z)*.082+.15*(1.-body.rot.up().z));
        if(hazard)u.throttle=1.;
    }
}
void RoutePilot::fly(const Terrain& land,Target& t){
    age+=dt;
    const auto before=body.pos;
    const auto pose=body.rot;
    const double blend=body.blend;
    const auto ground=[&](double x,double y){return land.below(x,y,before.z+.01);};
    FlightSurface world{land.extentX,land.extentY,ground,[&](Vec3 p){return land.insideBuilding(p,1.65);},age<1.25};
    world.contact=[&](double rate){contact.resolve(body,land,before,pose,blend,0.,rate,world.protectedSpawn);};
    body.step(input,before.z-ground(before.x,before.y),world);
    t.pos=body.pos;t.vel=body.vel;t.rot=body.rot;
    if(body.crashed)t.hp=0.;
    else if(contact.event)t.hp=std::max(0.,t.hp-contact.event.damage);
}
void Traffic::pilotRoute(const Terrain& terrain,const Jet& player,Actor& a,Target& t){
    using namespace traffic;
    auto& pilot=pilots[t.id];
    if(pilot.source!=t.id)pilot.reset(player,t);
    auto& j=pilot.body;
    const bool jet=t.kind==Unit::Jet;
    Vec3 goal;
    double speed=jet?97.:t.kind==Unit::Scout?45.:54.;
    if(a.job==Job::Flyby){
        // The ellipse supplies a look-ahead waypoint, not the aircraft position.
        // The old phase is measured back from the actual plane each tick.
        const double major=horizontal(a.swing);
        if(major<1.e-6||paceScale<=0.)return;
        const Vec3 along=a.swing/major;
        const Vec3 across=Vec3{-along.y,along.x,0}*(a.index%2?1.:-1.);
        const double minor=major*(jet?.78:t.kind==Unit::Transport?.77:.81);
        const auto offset=t.pos-a.origin;
        const double phase=std::atan2(dot(offset,along)/major,dot(offset,across)/minor);
        speed=(jet?94.:t.kind==Unit::Transport?47.:t.kind==Unit::Scout?33.:43.)*
              clamp((.88+.06*level)*paceScale,.12,1.1);
        const double look=clamp(speed*(jet?2.95:3.65)/major,.18,1.19);
        goal=a.origin+a.swing*std::sin(phase+look)+across*(minor*std::cos(phase+look));
        goal.z=a.height;
    }else if(a.job==Job::Rival){
        // A marked merge is an observation exercise. Fly a separate lane
        // across the start axis and continue past it instead of ramming.
        const auto track=Vec3{std::cos(a.yaw),std::sin(a.yaw),0.};
        if(pilot.age==0.)pilot.departure=t.pos;
        goal=pilot.departure+track*(std::max(3800.,horizontal(pilot.departure-player.pos)+1350.))+
             Vec3{-track.y,track.x,0.}*(a.swing.y>0.?167.:-167.);
        goal.z=a.height;
    }else{
        const auto to=player.pos-j.pos;
        const auto dir=j.rot.forward();
        const double range=horizontal(to);
        const bool wide=jet&&a.index==1;
        if(pilot.extend<=0.&&range<(jet?107.:48.)&&dot(dir,to)>0.){
            pilot.extend=jet?2.65:1.4;pilot.departure=dir;
        }
        if(pilot.extend>0.){
            pilot.extend-=dt;goal=j.pos+pilot.departure*530.;
        }else{
            const auto lead=std::min(1.45,range/150.);
            const double offset=jet?35.:28.;
            goal=player.pos+player.vel*lead+Vec3{std::cos(a.phase),std::sin(a.phase),0.}*offset;
            if(!jet){
                const auto n=Vec3{to.x,to.y,0.}.unit();
                goal+=Vec3{-n.y,n.x,0.}*(63.*std::sin(a.age*.38+a.phase));
            }
        }
        goal.z=a.height+clamp((player.pos.z-a.height)*.58,-168.,142.);
        if(jet&&!wide)goal.z=player.pos.z+clamp(a.height-player.pos.z,-110.,110.);
        if(jet&&range>818.)speed=111.;
        if(!jet)speed=clamp((range-146.)*.36+15.*std::sin(a.age*.43),-20.,54.);
    }
    const auto ahead=j.pos+j.vel*(jet?4.4:3.7);
    const bool border=terrain.room(ahead)<(jet?390.:265.)&&dot(j.pos,j.vel)>0.;
    if(border){
        pilot.extend=0.;
        goal.x=clamp(j.pos.x,-terrain.extentX+940.,terrain.extentX-940.);
        goal.y=clamp(j.pos.y,-terrain.extentY+940.,terrain.extentY-940.);
    }
    double ridge=terrain.approachHeight(j.pos.x,j.pos.y);
    for(double n:{1.,2.4,3.8}){
        const auto at=j.pos+j.vel*n;
        ridge=std::max(ridge,terrain.approachHeight(at.x,at.y));
    }
    const double lower=ridge+95.;
    const double upper=terrain.floor(j.pos.x,j.pos.y)+j.ceiling()-49.;
    pilot.navigate(goal,speed,lower,upper,j.pos.z+j.vel.z*2.<lower,a.job==Job::Flyby);
    pilot.fly(terrain,t);
}
