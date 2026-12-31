// A collision is evaluated once per pair. Presentation, scoring and the
// death report consume a single bilateral event on the same combat tick.
void RangeSession::aircraftContacts(CombatInput& in,Vec3 before,Quat startRot,double startBlend){
    std::erase_if(contactPairs,[&](const auto& p){return p.until<=ord.time;});
    auto& actors=traffic.targets;
    const AirSweep local{int(craft()),before,jet.pos,startRot,jet.rot,startBlend,jet.blend,gear};
    const auto sweep=[&](const Target& t,const Target& old){
        const double tilt=t.kind==Unit::Jet?0.:1.;
        return AirSweep{int(t.kind),old.pos,t.pos,old.rot,t.rot,tilt,tilt,0.};
    };
    // A timed foot soldier can disappear ahead of a flight in the array.
    // Use stable identities for interpolation and for the per-pair cooldown.
    const auto prior=[&](std::size_t i)->const Target*{
        const auto& t=actors[i];
        if(!isAirUnit(t.kind)||t.hp<=0.||t.scenery)return nullptr;
        const auto* old=i<previous.size()&&previous[i].id==t.id?&previous[i]:nullptr;
        if(!old)for(const auto& item:previous)if(item.id==t.id){old=&item;break;}
        if(!old||old->kind!=t.kind||old->hp<=0.||(t.pos-old->pos).length2()>=64.)return nullptr;
        return old;
    };
    const auto apply=[&](int a,int b,const AirImpact& hit){
        if(!hit)return;
        const bool ongoing=std::any_of(contactPairs.begin(),contactPairs.end(),[&](const auto& p){return (p.a==a&&p.b==b)||(p.a==b&&p.b==a);});
        if(!a){
            jet.pos+=hit.shiftA;jet.vel+=hit.impulseA;
            in.vel=jet.vel;in.pos=jet.pos;
            if(!ongoing){
                contact.event=hit.a;
                contact.event.severe=!ord.unlimited&&hit.a.damage>=ord.hp;
                contact.spin+=cross(hit.a.arm,hit.impulseA)*.026;
                if(contact.spin.length()>1.4)contact.spin=contact.spin.unit()*1.4;
            }
        }else traffic.pushAircraft(a,hit.shiftA,hit.impulseA,hit.a);
        traffic.pushAircraft(b,hit.shiftB,hit.impulseB,hit.b);
        if(ongoing)return;
        if(hit.a.damage>0.||hit.b.damage>0.){
            in.contacts.push_back({a,b,hit.a.surface.point,hit.a.surface.normal,hit.a.damage,hit.b.damage});
            contactPairs.push_back({a,b,ord.time+.45});
        }
    };
    for(std::size_t i=0;i<actors.size();++i){
        const auto* old=prior(i);
        if(!old)continue;
        const auto& other=actors[i];
        const auto path=sweep(other,*old);
        if(ord.time>=1.25)apply(0,other.id,airImpact(local,path));
        for(std::size_t k=0;k<i;++k)if(auto* earlier=prior(k))
            apply(actors[k].id,other.id,airImpact(sweep(actors[k],*earlier),path));
    }
}
