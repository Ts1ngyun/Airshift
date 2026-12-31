// Read-only HUD solution. This is intentionally outside updatePlayer and
// never alters the trigger, spread sequence, lock state, aim ray or rack.
AirCue Ordnance::aircraftCue(const CombatInput& in,const std::vector<Target>& targets,
                            const TerrainQuery& world,int retained)const{
    const auto w=in.weapon;
    if(!ready_||hp<=0.||in.rear||in.craft>=Unit::Transport||w==Weapon::None)return {};
    const auto& row=spec(w);
    if(row.lock>0.||row.terminal>0.||row.speed<=0.||row.range<=0.)return {};
    const auto axis=ord::sightDir(in),eye=ord::sightOrigin(in);
    const auto muzzle=ord::rackPoint(in,row,mag(w).fired);
    const auto bore=ord::shotLine(in,row,muzzle);
    const double range2=row.range*row.range;
    AirCue result;
    double best=1.e10;
    for(const auto& t:targets){
        if(t.kind>=Unit::Dummy||!ord::selectable(row,t)||!t.pos.valid()||!t.vel.valid())continue;
        const auto delta=t.pos-eye;
        const double d=delta.length();
        if(d<6.||(t.pos-muzzle).length2()>range2||dot(t.pos-in.pos,in.rot.forward())<=0.)continue;
        const double cosine=dot(axis,delta)/d;
        if(cosine<std::cos((retained==t.id?10.:8.)*rad))continue;
        const double score=(1.-cosine)+.00036*d/row.range-(retained==t.id?.00048:0.);
        if(score>=best||!ord::clearLine(world,eye,t.pos,.05)||!ord::clearLine(world,muzzle,t.pos,.05))continue;
        const auto centre=t.pos+(t.kind==Unit::AA?t.rot.rotate({-.46,0.,-1.24}):Vec3{});
        // Intersect the target's current velocity with the weapon time of
        // flight, including the actual slot, acceleration and flat segment.
        const bool wire=w==Weapon::Wire;
        const auto displacement=[&](double t0){
            const auto p=centre+t.vel*t0;
            return p-muzzle+Vec3{0.,0.,wire?0.:dropAt(row,travelAt(row,t0))};
        };
        const auto travel=[&](double t0){return wire?row.speed*t0:travelAt(row,t0);};
        double lo=0.,hi=wire?row.range/row.speed:flightTime(row,row.range);
        if(hi<=0.||!std::isfinite(hi))continue;
        // Find the earliest solution even when a fast crossing target will
        // leave the envelope before the full range time.
        bool solve=false;
        for(int i=1;i<=16;++i){
            const double test=hi*i/16.;
            if(displacement(test).length2()<=travel(test)*travel(test)){hi=test;solve=true;break;}
            lo=test;
        }
        if(!solve)continue;
        for(int i=0;i<17;++i){
            const double sec=(lo+hi)*.5;
            if(displacement(sec).length2()>travel(sec)*travel(sec))lo=sec;else hi=sec;
        }
        const auto future=centre+t.vel*hi;
        const auto wanted=displacement(hi).unit();
        // Undo the same 300 m parallax used by shotLine. The wire follows
        // the sight itself and only indicates an initial interception point.
        const auto cue=wire?(future-eye).unit():(axis+wanted-bore).unit();
        if(!cue.valid()||dot(axis,cue)<std::cos(29.*rad))continue;
        bool clear=true;
        Vec3 last=muzzle;
        double path=0.;
        for(int k=1;k<=5;++k){
            const double elapsed=hi*k/5.,span=travel(elapsed);
            const auto pt=muzzle+wanted*span-Vec3{0.,0.,wire?0.:dropAt(row,span)};
            path+=(pt-last).length();
            if(path>row.range+.01||!ord::clearLine(world,last,pt,.05)){clear=false;break;}
            last=pt;
        }
        if(!clear)continue;
        best=score;
        result={t.id,w,future,cue,muzzle,hi,wire?0.:dropAt(row,travel(hi))};
    }
    return result;
}
