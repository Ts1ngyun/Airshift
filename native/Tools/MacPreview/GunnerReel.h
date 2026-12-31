// QA-only reel. Record a normal bout into an isolated profile, then render
// that very same recording with the AA sight followed by an observer eye.
// Only read the aircraft pose. Neither the viewer nor HUD drives the pilot.
using namespace air;
const auto send=host.audio;
host.audio={};
host.OpenHangar();
host.Pick(Pick::Course,Training::defence);
auto& settingsAA=host.Pilot.opt;
settingsAA.training.aaHealth=settingsAA.training.heavyHealth=0;
settingsAA.training.choosePattern(1);
settingsAA.training.chooseSight(2);
settingsAA.training.gun=1;
settingsAA.quality=2;settingsAA.effects=true;settingsAA.volume=46;
host.Activate(Hot::Launch);
check(host.Page==Page::Fly&&sim.drill.aa(),"AA reel launch");
const auto& d=sim.drill;
struct Moment {Vec3 place;int hits;double slope;};
std::vector<Moment> recorded;
std::ofstream movement(dir/"escape.csv");
movement<<"frame,s,view,body_hits,gun_relative_elevation_deg,bank_deg,range_m,turns,over_limit\n";
int cut=-1,firstBank=-1,reverse=-1,arrival=-1;
auto angle=[&](){
    return std::asin(clamp(dot((sim.traffic.targets.front().pos-sim.jet.pos).unit(),sim.jet.rot.up()),-1.,1.))/rad;
};
for(int tick=0;tick<120*34;++tick){
    auto u=exercise::track(sim,true);
    // Use a short side-to-rear turret pan during the chase-view segment.
    // The shot opens on the whole hull before tracking the incoming aircraft.
    if(tick<3*120){
        const double secs=tick*dt;
        const double yaw=52.*(smooth(.12,.80,secs)-smooth(1.90,2.90,secs));
        const double pitch=9.+17.*smooth(1.90,2.90,secs);
        const double factor=.108*settingsAA.training.sensitivity*.01;
        u.flight.dx=clamp((yaw-d.demandYaw/rad)/factor,-11.,11.);
        u.flight.dy=(settingsAA.training.invertTurret?1.:-1.)*clamp((pitch-d.demandPitch/rad)/factor,-11.,11.);
    }
    u.flight.view=tick==120*3;
    u.flight.zoom=(tick>=120&&tick<270)||tick>=120*5;
    host.ClockStep(u);
    if(tick%2==0)continue;
    const auto f=int(recorded.size());
    recorded.push_back({sim.traffic.targets.front().pos,d.damageTicks,angle()});
    if(d.bursts&&cut<0)cut=f;
    if(cut>=0&&firstBank<0&&std::abs(d.bank/rad)>53.)firstBank=f;
    if(cut>=0&&reverse<0&&d.redirects&&std::abs(d.bank/rad)>37.)reverse=f;
    if(cut>=0&&arrival<0&&angle()>80.5)arrival=f;
    if(arrival>=0&&f>arrival+2*fps)break;
}
check(cut>=0&&firstBank>cut&&reverse>firstBank&&arrival>reverse,"AA response sequence");
host.PlayTape(false);
check(host.Playing&&host.Playback.data.size()==recorded.size()*2,"AA input recording incomplete");
host.audio=send;
host.MessageUntil=host.UISeconds; // hide only the F5 toast on the offline reel
for(int f=0;f<arrival+fps;++f){
    const bool closeup=f>=cut;
    if(f==cut){
        observe=[&](Camera& image){
            const auto& actual=sim.traffic.targets.front();
            const auto& before=sim.previous.front();
            const Vec3 point=mix(before.pos,actual.pos,host.Fraction);
            const double elapsed=(number-cut)/double(fps);
            const double blend=smooth(2.5,10.,elapsed);
            // Fixed world horizon, continuous travel into a more oblique
            // shot. Keep both rotors within frame throughout the bank.
            const double bearing=mix(.40,1.20,blend);
            const double dip=mix(.45,.75,blend);
            const auto dir=Quat::euler(bearing,dip,0.).forward();
            image.pos=point+dir*mix(46.,53.,blend);
            const Vec3 look=point-image.pos;
            image.rot=Quat::euler(std::atan2(look.y,look.x),std::atan2(look.z,std::hypot(look.x,look.y)),0.);
            image.pilot=image.rear=false;
            image.offsetX=image.offsetY=image.zoom=image.pulseX=image.pulseY=0.;
            image.vfov=25.;
            const char* action=angle()>80.?"切入盲区":d.redirects?"反向切入":"连中侧闪";
            char title[128];
            std::snprintf(title,sizeof(title),"%s    仰角 %.1f°    坡度 %.0f°",action,angle(),d.bank/rad);
            caption=title;
        };
    }
    std::string mark;
    if(f==92)mark="01-chase";
    if(f==240)mark="02-optics";
    if(f==cut-6)mark="03-scope";
    if(f==firstBank)mark="04-bank";
    if(f==reverse)mark="05-return";
    if(f==arrival)mark="06-blind";
    save(mark);
    const auto& e=recorded.at(f);
    check(host.Playing&&host.Page==Page::Fly&&int(host.PlayingTick)==(f+1)*2,"AA tape timing");
    check(d.damageTicks==e.hits&&std::abs(angle()-e.slope)<1.e-6&&
          (sim.traffic.targets.front().pos-e.place).length()<1.e-6,"AA film diverged from real flight");
    if(f==120)check(!host.Eye.pilot&&host.Eye.zoom==0.,"chase right click changed optics");
    if(f==240)check(host.Eye.pilot&&host.Eye.zoom==0.,"cockpit without scope");
    if(f==cut-6)check(host.Eye.pilot&&host.Eye.zoom>.995,"gun optics not magnified");
    movement<<f<<','<<sim.ord.time<<','<<(closeup?"observer":host.Eye.pilot?"gunner":"chase")<<','<<d.damageTicks<<','
            <<angle()<<','<<d.bank/rad<<','<<d.gap<<','<<d.redirects<<','<<(angle()>80.)<<'\n';
}
observe={};
check(bool(movement),"AA film telemetry");
std::cout<<"AA recorded at 120 Hz; all "<<number<<" rendered poses, hit counts and chassis angles agree with the tape. Third hit at "<<cut/double(fps)<<" s, crossing at "<<arrival/double(fps)<<" s\n";
