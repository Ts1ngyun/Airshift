// Airshift's local practice simulator only. No outside input or screen data.
// The AA uses its existing steering, eight tyre contacts, turret servos, flight
// prediction and magazine model. Decisions are made on replayable sim ticks.
namespace practice {
void advanceStandoff(AttackRoute& route,Target& t,Vec3 truck,Vec3 velocity,double elevation){
    auto& r=route;
    r.phaseTime+=dt;r.attackAge+=dt;
    const double clock=r.attackAge;
    const double span=(t.pos-truck).length();
    const auto radial=plane(t.pos-truck).unit();
    const auto sideward=Vec3{-radial.y,radial.x,0.};
    // Smooth height reversals and a shorter lateral beat keep the two axes
    // independent. Solve slant distance, not ground distance, as height varies.
    const double h=t.pos.z-elevation,dz=t.pos.z-truck.z;
    const double rising=.245*clock-1.002;
    r.desiredHeight=500.+89.*std::sin(rising);
    const double vz=clamp((r.desiredHeight-h)*1.8+21.805*std::cos(rising),-23.,23.);
    const double sweep=.363*clock+1.183;
    const double goal=850.+27.*std::sin(sweep);
    const double spanRate=clamp(1.35*(goal-span)+9.801*std::cos(sweep),-22.,22.);
    const double outRate=(spanRate*span-dz*(vz-velocity.z))/std::max(80.,plane(t.pos-truck).length());
    // The AA may move during the exercise. Maintain the specified slant
    // band around its current position and vary the crossing when under fire.
    const auto ray=(t.pos-truck).unit();
    r.coverAngle=std::asin(clamp(dot(ray,r.roof),-1.,1.))/rad;
    r.exposed=r.coverAngle<=80.&&span<1000.;
    const double weave=r.exposed?9.*std::sin(1.17*clock+.8):0.;
    const double lane=r.side*(32.*std::cos(.334*clock)+10.*std::sin(.79*clock)+weave);
    const double cross=mix(lane,48.*r.panicSide,smooth(0.,1.1,r.pressure));
    r.manoeuvre=r.pressure>0.?AttackRoute::Move::Counter:AttackRoute::Move::Direct;
    const double normal=clamp(outRate+dot(plane(velocity),radial),-51.,51.);
    const double room=std::sqrt(59.*59.-normal*normal);
    const auto want=radial*normal+sideward*clamp(cross+dot(velocity,sideward)*.4,-room,room);
    const auto change=want-plane(t.vel);
    const auto dv=change.unit()*std::min(change.length(),(r.pressure>0.?33.:26.)*dt);
    t.vel+=dv;t.vel.z=approach(t.vel.z,vz,22.*dt);
    if(t.vel.length2()>61.*61.)t.vel=t.vel.unit()*61.;
    t.pos+=t.vel*dt;
    const auto to=truck-t.pos;
    r.attackHeading=turn(r.attackHeading+clamp(turn(yawOf(to)-r.attackHeading),-51.*rad*dt,51.*rad*dt));
    r.attitude=approach(r.attitude,pitchOf(to),32.*rad*dt);
    r.bank=mix(r.bank,clamp(dot(dv/dt,face(r.attackHeading+pi*.5))*.014,-.34,.34),1.-std::exp(-4.*dt));
    t.rot=Quat::euler(r.attackHeading,r.attitude,r.bank);
    r.gap=to.length();r.level=t.pos.z-elevation;
}
}
void Drills::setControl(bool on,int manualMode){
    autopilot=on;leadMode=on?2:manualMode;
    crew= Crew::Choose;crewReview=stationAge=switchWait=secondTime=0.;
    positionChoice=-1;crewAxis=lastLead={};holdFire=false;lead={};
    demandPitch=gunPitch;demandYaw=gunYaw;
}
const char* Drills::crewState()const{
    switch(crew){
        case Crew::Drive:return "驶向阵位";
        case Crew::Hold:return "驻车跟踪";
        case Crew::Relocate:return "转移阵位";
        case Crew::Recover:return "调整车头";
        default:return "选择阵位";
    }
}
void Drills::driveTo(const Jet& j,JetInput& f){
    using namespace practice;
    const auto delta=plane(crewGoal-j.pos);
    const double metres=delta.length();
    if(positionChoice<0||metres<2.2){
        f.brake=true;crew=positionChoice<0?Crew::Choose:Crew::Hold;
    }else{
        const double error=turn(yawOf(delta)-heading);
        const bool reverse=std::abs(error)>2.24||(std::abs(error)>1.59&&metres<15.);
        const double steerError=reverse?turn(error+pi):error;
        const double vmax=reverse?7.8:driveFields::maxVelocity/3.6;
        const double desired=std::min({vmax,std::sqrt(std::max(0.,2.*6.*(metres-1.3))),mix(15.,5.,sat(std::abs(steerError)))});
        f.throttle=(reverse?-1.:1.)*desired/vmax;
        f.yaw=clamp(steerError*(reverse?-1.:1.)*2.45,-1.,1.);
        f.brake=std::abs(driveSpeed)>desired+.35;
        crew=reverse?Crew::Recover:positions>1?Crew::Relocate:Crew::Drive;
    }
}
void Drills::controlAA(Command& command,const Options& o,const Terrain& land,const Jet& j,
                       const Ordnance& ord,const std::vector<Target>& targetsIn,bool& alternate){
    using namespace practice;
    auto& f=command.flight;
    if(o.training.takeover&&f.mode&&!modeDown)setControl(!autopilot,2);
    if(!autopilot)return;
    const auto camera=f;
    f={};f.view=camera.view;f.zoom=camera.zoom;f.mode=camera.mode;
    command.select=0;command.fire=false;
    command.repair=!ord.unlimited&&ord.hp<ord.maxHealth*.8&&ord.repairCool<=0.&&ord.repairLeft<=0.;
    if(targetsIn.empty()||targetsIn.front().hp<=0.||ord.hp<=0.){f.brake=true;return;}
    const auto& enemy=targetsIn.front();
    const auto to=enemy.pos-j.pos;
    const auto direct=to.unit();
    const double distance=to.length();
    const auto forward=face(heading);
    const auto track=plane(to+enemy.vel*1.55).unit();
    crewTravel+=std::abs(driveSpeed)*dt;
    crewReview-=dt;stationAge+=dt;
    // Evaluate the four playable ramps and four offset firing sites against
    // the actual support surface. Prefer a usable slope with a clear arc.
    const bool shotInFlight=std::any_of(ord.shots.begin(),ord.shots.end(),[](const Shot& s){
        return !s.enemy&&s.zeroed&&s.owner==Unit::AA;
    });
    // Finish the current fire mission before re-planning the entire drive.
    if(positionChoice<0||(crewReview<=0.&&!shotInFlight)){
        crewReview=1.;
        const bool holding=positionChoice>=0&&plane(crewGoal-j.pos).length()<3.1;
        const bool blocked=land.trace(j.pos,enemy.pos)+.1<distance;
        const bool exposed=holding&&(stationAge>14.||(stationAge>6.&&receivedTicks>0));
        const bool blind=totalElevation>maxElevation(j)-3.*rad&&stationAge>3.;
        if(positionChoice<0||blocked||blind||exposed||stationAge>20.){
            double best=-1.e5;Vec3 goal{};int index=-1;
            for(int n=0;n<8;++n){
                const auto axis=face(n*.25*pi);
                auto site=pad+axis*(n%2?70.:29.);
                const double h=altitude(land,site);
                site.z=h+clearance(Unit::AA);
                const auto sightLine=enemy.pos-site;
                if(h<2.||land.insideBuilding(site,3.)||land.trace(site,enemy.pos)+.01<sightLine.length())continue;
                const auto toward=plane(sightLine).unit();
                const double slope=std::atan((altitude(land,site+toward*3.)-altitude(land,site-toward*3.))/6.);
                const auto delta=plane(site-j.pos);
                const double benefit=dot(track,axis)*(blind?-15.:9.)+slope/rad*(blind?1.5:.82);
                double score=benefit-.055*delta.length()+dot(forward,delta.unit())*4.;
                if(n%2&&blind)score+=4.;
                if(n==positionChoice){
                    if(exposed||stationAge>20.)score-=42.;
                    else score+=5.;
                }
                if(score>best){best=score;index=n;goal=site;}
            }
            if(index>=0&&index!=positionChoice){
                positionChoice=index;crewGoal=goal;stationAge=0.;++positions;
            }
        }
    }
    driveTo(j,f);
    const auto gun=loadout(o,false),alt=loadout(o,true);
    const auto& cannon=ord.spec(gun);const auto& barrel=ord.mag(gun);
    const auto& missile=ord.spec(alt);const auto& rounds=ord.mag(alt);
    if(barrel.hot||barrel.heat+cannon.heat>.965)holdFire=true;
    if(!barrel.hot&&barrel.heat<.23)holdFire=false;
    switchWait=std::max(0.,switchWait-dt);
    const bool radar=alt==Weapon::AARadar;
    const bool validDistance=distance<(radar?missile.range-5.:missile.lock-2.);
    const bool useful=holdFire||distance>cannon.range||(!radar&&distance<missile.lock-12.);
    if(alternate){
        secondTime+=dt;
        if(!validDistance||!rounds.rounds||secondTime>std::max(3.5,missile.lockTime+missile.interval+1.)){
            alternate=false;secondTime=0.;switchWait=1.15;
        }
    }else if(useful&&validDistance&&rounds.rounds&&rounds.ready<=.04&&!switchWait){
        alternate=true;secondTime=0.;
    }
    crewAxis=direct;
    if(!alternate&&lead.visible){
        // Apply feed-forward to the mechanical servo. Never substitute a hit.
        auto motion=lead.bore-lastLead;
        if(motion.length2()>.015*.015||lastLead.length2()<.5)motion={};
        crewAxis=(lead.bore+motion*3.3).unit();
        lastLead=lead.bore;
    }else{
        lastLead={};
        if(alternate&&radar){
            const double travel=Ordnance::flightTime(missile,distance);
            if(std::isfinite(travel))crewAxis=(to+enemy.vel*std::min(3.1,travel)).unit();
        }
    }
}
