// QA only. Record three new bouts through the normal 120 Hz host. Choose
// short windows with real weapon changes and film the actual F4 playback.
// Never open a pilot profile, inject a projectile or set an aircraft pose.
std::ofstream actions(dir/"duel.csv");
actions<<"frame,opponent,tape_time,seat,main,secondary,swaps,heat,range,boost,hover,fix,decoy,action\n";
const auto send=host.audio;
constexpr int chapter=8*fps;
for(int type=0;type<3;++type){
    host.audio={};
    host.OpenHangar();
    host.Pick(Pick::Aircraft,type?1:2);
    host.Pick(Pick::Course,3);
    host.Pick(Pick::Opponent,type);
    host.Pick(Pick::RivalStore,2);
    host.Pick(Pick::Style,2);
    host.Pick(Pick::Time,120);
    host.Pilot.opt.quality=2;
    host.Pilot.opt.effects=true;
    host.Pilot.opt.enemyFire=true;
    host.Pilot.opt.volume=52;
    host.Activate(Hot::Launch);
    check(host.Page==Page::Fly&&sim.opt.course==3,"reel duel launch");
    std::vector<air::Dogfight::Review> samples;
    for(int i=0;i<120*(type?61:18)&&sim.alive();++i){
        air::Command c;
        c.flight.throttle=air::clamp((400.-sim.agl)*.02-sim.jet.vel.z*.08,-1.,1.);
        host.ClockStep(c);
        const auto& r=sim.traffic.rivalPilot;
        check(!r.review.overheated,"reel overheat");
        if(i%2==1)samples.push_back(r.review);
    }
    check(samples.size()>chapter+fps,"record too short");
    // Use an unbroken 8 s window per opponent. Evaluate only after the
    // recorded flight is over. No edits to the tape or the flight model.
    int begin=3*fps;double high=-1.e9;
    if(type)for(int i=15;i+chapter+5<int(samples.size());++i){
        const auto& a=samples[i];
        const auto& b=samples[i+chapter-5];
        const auto& first=samples[i+fps],last=samples[i+chapter-fps];
        const double score=(b.swaps-a.swaps)*5.+(last.swaps-first.swaps)*8.+
            std::min(40,b.primaryShots-a.primaryShots)*.3+
            (b.secondaryShots-a.secondaryShots)*1.55;
        if(score>high){high=score;begin=i;}
    }
    host.PlayTape(false);
    check(host.Playing&&host.Playback.data.size()>=size_t((begin+chapter)*2),"short F5 replay");
    for(int i=0;i<begin;){
        const int n=std::min(10,begin-i);
        host.HandleControls(double(n)/fps);i+=n;
    }
    host.audio=send;
    int best=-1;
    for(int f=0;f<chapter;++f){
        if(!f||f==chapter/2)press(115);
        const auto& r=sim.traffic.rivalPilot;
        const auto& stats=r.review;
        const bool fired=stats.first>=0.&&r.age-r.lastBurst<=.03;
        const bool show=fired&&(type==1?stats.last==r.secondary:stats.last==r.primary);
        const int preference=show?2:0;
        const std::string mark=std::string(type==0?"Jet":type==1?"Scout":"Heavy")+
            (f<chapter/2?"-chase":"-side");
        if(f==chapter/2)best=-1;
        const bool capture=f%(chapter/2)>12&&preference>best;
        if(capture)best=preference;
        save(capture?mark+(show?"-fire":"-flight"):"");
        check(host.Playing&&host.Page==Page::Fly&&sim.watchingRival()&&
              host.ObserverSeat==(f<chapter/2?2:3),"rival replay seat or timing");
        const int tick=int(host.PlayingTick/2);
        const auto& expected=samples.at(std::max(0,tick-1));
        check(stats.primaryShots==expected.primaryShots&&stats.secondaryShots==expected.secondaryShots&&
              stats.swaps==expected.swaps,"tape/view divergence");
        actions<<number-1<<','<<type<<','<<sim.ord.time<<','<<host.ObserverSeat<<','
            <<stats.primaryShots<<','<<stats.secondaryShots<<','<<stats.swaps<<','
            <<r.rack.front().mag(r.primary).heat<<','<<(r.body.pos-sim.jet.pos).length()<<','
            <<r.body.boost<<','<<(r.body.mode==air::JetMode::Hover)<<','<<r.plan.repairs<<','
            <<r.plan.flares<<','<<r.intention()<<'\n';
    }
    std::cout<<"SECTION "<<type<<" begin "<<begin/double(fps)<<" s, record "<<samples.size()
             <<" frames, active "<<sim.ord.time<<" s"<<std::endl;
}
check(actions&&number==3*chapter,"incomplete duel preview");
