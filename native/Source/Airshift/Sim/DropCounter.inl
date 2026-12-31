// The landed truck has an independent player AA rack. Forecast from the
// pilot's current controls only. Flight, impact, occlusion, rate and heat
// remain live simulation events. The 60-tick grace begins on wheel contact.
void Drills::counter(const Jet& j,Ordnance& own,const Target& t,const TerrainQuery& world){
    using namespace practice;
    dropClear=false;
    if(attacker.empty()||player.empty()||t.hp<=0.||own.hp<=0.)return;
    auto& guns=attacker.front();
    auto& victim=player.front();
    if(victim.hp>0.&&landingAge>0.)stash(victim);
    victim.pos=j.pos;victim.vel=j.vel;victim.rot=j.rot;
    victim.kind=Unit(j.cfg.aircraft);victim.hp=own.hp;
    const auto& row=guns.spec(Weapon::AA30);
    const auto centre=t.pos+t.rot.rotate(pivot);
    const auto at=j.pos-centre;
    const auto visible=[&](Vec3 a,Vec3 b){
        const double metres=(b-a).length();
        return !world.trace||world.trace(a,b)+.01>=metres;
    };
    const auto current=t.rot.conj().rotate(at);
    const bool tracked=at.length()<=row.range+4.&&visible(centre,j.pos);
    // During warmup rotate the model into position. Neither control inputs
    // nor the view can move bullets that have left the actual barrel.
    Vec3 direction=at.unit();
    bool solved=false;
    if(dropArmed()&&tracked){
        const auto throat=barrelPivot(t.pos,t.rot,yawOf(current));
        const auto muzzle=throat+direction*2.68;
        Jet projection=j;
        auto u=steering;
        u.dx=u.dy=0.;u.view=u.zoom=u.look=u.mode=false;
        Vec3 prior=projection.pos;
        const auto offset=[&](Vec3 p,double seconds){
            return p-muzzle+Vec3{0.,0.,Ordnance::dropAt(row,seconds*row.speed)};
        };
        // Re-run the flight integrator without touching the live aircraft.
        // Re-evaluate on each firing opportunity. Do not sample future keys.
        const int stop=int(std::ceil(row.range/(dt*row.speed)));
        const double ground=world.under?world.under(j.pos):world.floor?world.floor(j.pos.x,j.pos.y):0.;
        for(int n=1;n<=stop;++n){
            projection.step(u,projection.pos.z-ground);
            const double age=n*dt;
            if(offset(projection.pos,age).length()<=age*row.speed){
                double lo=0.,hi=1.;
                for(int b=0;b<12;++b){
                    const double a=(lo+hi)*.5,seconds=dt*(n-1+a);
                    if(offset(mix(prior,projection.pos,a),seconds).length()>seconds*row.speed)lo=a;
                    else hi=a;
                }
                const auto future=mix(prior,projection.pos,hi);
                const double seconds=dt*(n-1+hi);
                const auto line=offset(future,seconds);
                direction=line.unit();
                solved=line.length()<=row.range&&visible(muzzle,future);
                break;
            }
            prior=projection.pos;
        }
    }
    const auto local=t.rot.conj().rotate(direction);
    const double yawAim=yawOf(local),elevation=pitchOf(local);
    const double low=depression(yawAim),high=driveFields::upper*rad;
    const double arm=smooth(0.,activation,landingAge);
    if(tracked){
        gunYaw=yawAim*arm;
        gunPitch=clamp(elevation*arm,depression(gunYaw),high);
    }
    const auto axis=t.rot.rotate(Quat::euler(gunYaw,gunPitch,0.).forward());
    dropAxis=centre+axis*500.;
    dropMuzzle=barrelPivot(t.pos,t.rot,gunYaw)+axis*2.68;
    if(!dropArmed())return;
    dropClear=solved&&elevation>=low&&elevation<=high&&visible(dropMuzzle,j.pos);
    CombatInput cmd;
    cmd.craft=Unit::AA;cmd.pos=t.pos;cmd.rot=t.rot;cmd.weapon=Weapon::AA30;
    cmd.allowedTypes=0;cmd.mapRule=-1;cmd.customAim=true;cmd.aimDir=axis;
    cmd.muzzle=cmd.aimOrigin=dropMuzzle;cmd.proZero=cmd.fire=dropClear;
    guns.step(cmd,player,world);
    for(const auto& event:guns.events)if(event.kind==EventKind::Launch)++counterShots;
    own.observeAttacker(guns,t.id,victim.kind);
}
