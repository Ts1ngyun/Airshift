// Personal deployments replace (rather than augment) the standard actors.
// Target slots stay ordered for presentation. A new life always gets a new
// ID, so a pending lock or a damage event cannot attach to its replacement.
namespace traffic {
double liftFor(Unit kind){
    return kind==Unit::Infantry?1.49:kind==Unit::Laser?1.55:kind==Unit::AA?4.:2.35;
}
double routeHeight(const Terrain& land,Vec3 p){
    return land.imported()?land.below(p.x,p.y,p.z+.72):land.wheelSurface(p.x,p.y);
}
bool allowedPoint(const Terrain& land,Vec3 base,Vec3 to,double r){
    if(!land.imported()&&(land.ground(to.x,to.y)<.015||land.insideBuilding(to+Vec3{0,0,r+.15},r)))return false;
    if(std::abs(to.z-base.z)>.52||land.room(to)<.5)return false;
    const auto up=Vec3{0,0,r+.09};
    return !land.sweep(base+up,to+up,r,true,false);
}
}
void Traffic::spawnRoute(const Terrain& land,size_t index,Vec3 pilot){
    using namespace traffic;
    auto& t=targets[index];auto& a=actors[index];const auto& route=personal->routes[index];
    size_t start=0;
    if(custom&&t.id!=0){
        // Keep fixed posts and map-defined starts. With a timing override,
        // moving units prefer distant, unoccupied points on their own route.
        const bool alternate=rules.delay>=0&&route.kph>0.&&route.points.size()>1&&route.kind!=Unit::Laser;
        const size_t count=alternate?route.points.size():1;
        double farthest=-1.;
        for(size_t k=0;k<count;++k){
            auto p=route.points[k];
            const double distance=horizontal(p-t.pos);
            if(distance<=farthest)continue;
            p.z=land.wheelSurface(p.x,p.y)+liftFor(route.kind);
            if((p-pilot).length()<18.||land.room(p)<.5||land.insideBuilding(p,t.vehicleHull?1.1:.28))continue;
            const bool busy=std::any_of(targets.begin(),targets.end(),[&](const Target& other){
                if(other.id==t.id||other.hp<=0.)return false;
                if(alternate&&t.kind==Unit::AA&&other.kind==Unit::AA&&horizontal(p-other.pos)<500.)return true;
                return (p-other.pos).length()<(t.vehicleHull||other.vehicleHull?9.:2.);
            });
            if(!busy){farthest=distance;start=k;}
        }
        // Retry without consuming an ID, a random draw or the dead slot.
        if(farthest<0.){a.retry();return;}
    }
    t={};a={};a.job=Job::Personal;a.index=int(index);t.kind=route.kind;
    if(route.points.empty()||!MapLayout::allowed(route.kind)){t.hp=0.;return;}
    t.id=freshID++;t.vehicleHull=route.kind!=Unit::Infantry&&route.kind!=Unit::Laser;
    t.hp=t.vehicleHull?durability(t.kind,classicScore):30.;
    t.radius=t.vehicleHull?(t.kind==Unit::Runner?3.3:4.):.98;
    if(t.kind==Unit::AA){
        a.card=random()<.75?3:5;t.secondary=chooseCard(mask,a.card);
    }
    a.origin=route.points[start];
    a.origin.z=land.wheelSurface(a.origin.x,a.origin.y);
    a.yaw=route.yaw;
    t.rot=Quat::euler(a.yaw,0.,0.);
    t.pos=a.origin+Vec3{0,0,liftFor(t.kind)};
    a.leg.road=route.points.size()>1?1:0;
    if(start){
        a.leg.sign=route.loop||start+1<route.points.size()?1:-1;
        a.leg.road=a.leg.sign==1?(start+1)%route.points.size():start-1;
        a.yaw=yaw(route.points[a.leg.road]-a.origin);
        t.rot=Quat::euler(a.yaw,0.,0.);
    }
    t.transit=t.kind==Unit::AA&&route.points.size()>1&&route.kph>0.;
}
int Traffic::localMask(int bits)const{
    using namespace traffic;
    int allowed=0;
    for(const auto& r:personal->routes){
        if(r.kind==Unit::Infantry)allowed|=bit(1)|bit(6)|bit(7);
        if(r.kind==Unit::Laser)allowed|=bit(10);
        if(r.kind==Unit::AA)allowed|=antiAir;
    }
    if((allowed&bit(1))&&(allowed&bit(10)))allowed|=bit(2)|bit(4);
    return allowed&bits;
}
void Traffic::stepRoutes(const Terrain& land,const Options& opt,const Jet& player){
    using namespace traffic;
    const int bits=localMask(cards(opt));
    if(bits!=mask){
        mask=bits;activeType=0;next=mask&511?3.2:0.;
        for(size_t i=0;i<targets.size();++i)if(targets[i].kind==Unit::AA)
            targets[i].secondary=chooseCard(bits,actors[i].card);
    }
    for(size_t i=0;i<targets.size();++i){
        auto& t=targets[i];auto& a=actors[i];const auto& route=personal->routes[i];
        if(t.hp<=0.){
            if(a.respawn<=0)a.respawn=delayFor(a);
            if(!a.respawn)continue;
            if(--a.respawn<=0)spawnRoute(land,i,player.pos);
            continue;
        }
        t.hasPrior=true;t.priorPos=t.pos;t.priorRot=t.rot;t.vel={};
        auto& leg=a.leg;
        const bool foot=t.kind==Unit::Infantry,aa=t.kind==Unit::AA;
        const bool drive=route.kph>0.&&route.points.size()>1&&t.kind!=Unit::Laser;
        const double radius=foot?.28:aa?1.68:1.13;
        const double turnRate=(foot?185.:aa?43.:68.)*rad;
        t.transit=false;
        if(!drive||leg.pause>1.e-8){
            leg.pause=std::max(0.,leg.pause-dt);
            if(foot&&opt.enemyFire&&mask){
                const double d=wrap(yaw(player.pos-t.pos)-a.yaw);
                a.yaw+=clamp(d,-turnRate*dt,turnRate*dt);
            }
        }else{
            const auto dest=route.points[leg.road];
            const auto delta=dest-a.origin;
            const double gap=horizontal(delta);
            const double diff=gap>1.e-6?wrap(yaw(delta)-a.yaw):0.;
            const double change=clamp(diff,-turnRate*dt,turnRate*dt);
            a.yaw=wrap(a.yaw+change);
            const double top=route.kph/3.6;
            const double speed=top*(1.-smooth(.08,.55,std::abs(diff)));
            const double allowance=speed*dt;
            double step=std::min(gap,allowance);
            const auto dir=Vec3{delta.x,delta.y,0.}/std::max(1.e-8,gap);
            auto sample=[&](double distance){
                Vec3 q=a.origin+dir*distance;
                q.z=routeHeight(land,q);return q;
            };
            // The speed slider is distance along the ground (wheel travel),
            // not map speed. Shorten the projected step once on tilted faces.
            Vec3 candidate=sample(step);
            const double arc=(candidate-a.origin).length();
            if(arc>allowance+1.e-9&&step>1.e-8&&std::abs(candidate.z-a.origin.z)<.52){
                step*=allowance/arc;
                candidate=sample(step);
            }
            const bool stop=step>1.e-8&&!allowedPoint(land,a.origin,candidate,radius);
            if(!stop){t.travel+=(candidate-a.origin).length();a.origin=candidate;}
            t.transit=aa&&!stop;
            const int size=int(route.points.size());
            if(stop||gap<=step+1.e-6){
                if(stop)leg.sign=-leg.sign;
                int k=int(leg.road)+leg.sign;
                const bool end=k<0||k>=size;
                if(route.loop)k=(k+size)%size;
                else if(end){leg.sign=-leg.sign;k=int(leg.road)+leg.sign;}
                leg.road=size_t(std::clamp(k,0,size-1));
                // A moving AA needs a real stationary window to acquire and
                // complete a burst. Corners for the other units are continuous.
                leg.pause=aa?4.5:stop?.9:!route.loop&&end?.45:0.;
                t.transit=false;
            }
        }
        if(t.vehicleHull){
            const auto f=Vec3{std::cos(a.yaw),std::sin(a.yaw),0.};
            auto tilt=[&](Vec3 d){
                auto z=[&](Vec3 v){
                    const auto p=a.origin+v;
                    return clamp(land.below(p.x,p.y,p.z+2.),p.z-2.,p.z+2.);
                };
                return std::atan2(z(d)-z(-d),2.*d.length());
            };
            a.pitch=mix(a.pitch,tilt(f*1.9),.14);
            a.roll=mix(a.roll,-tilt(Vec3{-f.y,f.x,0.}*1.05),.14);
        }
        t.rot=Quat::euler(a.yaw,a.pitch,a.roll);
        // Each waypoint locates the centre vertically above the road.
        // Rotating a full-height offset about a wheel point made vehicles
        // surge forward as the front wheels left a slope.
        t.pos=a.origin+Vec3{0.,0.,liftFor(t.kind)/std::max(.72,t.rot.up().z)};
        t.vel=(t.pos-t.priorPos)/dt;
    }
}
