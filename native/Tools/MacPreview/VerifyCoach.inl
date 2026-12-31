// Apple Silicon acceptance pass. Run on a disposable profile with the same
// host, key dispatch, Metal rendering and canvas as the installed game.
void coachShots(const fs::path& content,const fs::path& dest){
    auto live=std::make_unique<Live>();
    live->init(content,dest,dest/"profile",true);
    auto& r=live->host;auto& g=live->video.game;
    auto step=[&](){live->update(1600,900,r.UISeconds+1./60.,1./60.);};
    auto tap=[&](int key){r.Input.key(key,true);r.Input.key(key,false);step();step();};
    auto shoot=[&](std::string name){picture(*live,dest/(name+".png"),1600,900);};
    step();tap(13);
    std::ofstream notes(dest/"coach.csv");notes<<"lesson,time,phase,laps,heading,orbit,rounds,hits\n";
    for(const int lesson:{9,10,14,15,16}){
        r.OpenHangar();tap('3');
        r.Pick(hangar::Pick::Aircraft,0);r.Pick(hangar::Pick::Lesson,lesson);
        if(lesson==9)check(r.Pilot.rebind(Act::RollR,0,'K')&&r.Pilot.rebind(Act::Mode,0,'J'),"test profile rebind");
        if(lesson==14)r.Pick(hangar::Pick::Main,1);
        step();
        if(lesson==9)shoot("school");
        tap(113);check(r.Page==Page::LessonNotice,"show lesson notice");
        tap(13);check(r.Demonstrate&&g.coached(),"enter demo");
        if(lesson==9)check(g.task(r.Pilot).find("[K]")!=std::string::npos,"wrong profile key in flight");
        const double frame=lesson==9?26.:lesson==10?49.:lesson==14?5.36:lesson==15?9.7:22.;
        for(int i=0;i<480&&g.ord.time<frame&&!g.passed;++i)r.HandleControls(.125);
        check(!g.passed&&g.alive(),"demo concluded before its motion");
        if(lesson==10||lesson==16)tap(r.Pilot.mapping()[size_t(Act::Seat)][0]);
        r.Eye=g.displayCamera(r.Fraction,900,1600,r.ObserverSeat);
        const auto& b=g.courseStep;
        notes<<lesson<<','<<g.ord.time<<','<<b.phase<<','<<g.progress()<<','<<b.sweep/rad<<','<<b.travel/rad<<','<<g.ord.fired<<','<<g.ord.hits<<std::endl;
        shoot("lesson-"+std::to_string(lesson));
        if(lesson==10)picture(*live,dest/"lesson-compact.png",1280,800);
        for(int i=0;i<360&&!g.passed;++i)r.HandleControls(.25);
        check(g.passed,"in-app demo failed");
        if(lesson==16)shoot("orbit-done");
        tap(113);check(!g.passed&&!r.Demonstrate&&g.courseStep.phase==0,"take controls");
    }
    r.OpenHangar();tap('2');r.Pick(hangar::Pick::Aircraft,2);r.Pick(hangar::Pick::Opponent,0);
    r.Pick(hangar::Pick::RivalStore,2);r.Pick(hangar::Pick::Style,2);r.Pick(hangar::Pick::Time,120);
    if(!r.Pilot.opt.enemyFire)r.Pick(hangar::Pick::Fire,1);
    step();shoot("duel-setup");tap(13);
    check(g.opt.course==3,"duel launch");
    const auto checkView=[&](const std::string& name){
        check(g.watchingRival(),"missing active opponent");
        const auto original=g.displayCamera(r.Fraction,900,1600);
        const auto alt=g.displayCamera(r.Fraction,900,1600,r.ObserverSeat);
        check(!alt.pilot&&!alt.rear&&(alt.bodyPos-original.bodyPos).length()<1.e-7&&
              (alt.aimDir-original.aimDir).length()<1.e-7,"rival camera moved the player");
        double x=0,y=0;
        check(alt.project(g.traffic.targets.front().pos,1600,900,x,y)&&
              x>400&&x<1200&&y>210&&y<700,"rival out of frame");
        shoot(name);
        std::cout<<"VIEW "<<name<<" at "<<g.ord.time<<" s, centre "<<x<<","<<y<<std::endl;
    };
    bool active=false,fired=false;
    for(int tick=0;tick<120*22&&g.alive();++tick){
        Command cmd;
        cmd.flight.throttle=clamp((400.-g.agl)*.02-g.jet.vel.z*.08,-1.,1.);
        r.ClockStep(cmd);
        auto& rival=g.traffic.rivalPilot;
        const auto& t=g.traffic.targets.front();
        if(!rival.thinking)continue;
        active=true;
        if(rival.body.mode==JetMode::Hover&&rival.plan.longShots>=24&&!fired){
            const auto d=(t.pos-g.jet.pos).length();
            std::cout<<"F-45A standoff "<<d<<" m at "<<g.ord.time<<" s"<<std::endl;
            shoot("duel-pass");fired=true;break;
        }
    }
    check(active&&fired,"no standoff cannon run");
    if(g.alive()){
        tap(r.Pilot.mapping()[size_t(Act::Pause)][0]);
        check(r.Page==Page::Pause,"pause for live review");
        shoot("duel-review");tap(13);
    }
    if(!g.traffic.rivalPilot.review.primaryShots)throw std::runtime_error("empty pilot review");
    for(int frame=0;frame<540&&r.Page==Page::Fly;++frame)r.HandleControls(.25);
    check(r.Page==Page::Debrief&&g.finished(),"natural duel debrief");
    shoot("duel-report");
    tap(116);check(r.Playing&&g.rivalReplay(),"F5 duel replay");
    tap(115);check(r.ObserverSeat==2,"F4 chase");
    for(int i=0;i<38&&g.ord.time<6.55;++i)r.HandleControls(.2);
    checkView("watch-jet");
    tap(115);check(r.ObserverSeat==3,"F4 side");
    for(int i=0;i<12&&g.ord.time<8.3;++i)r.HandleControls(.2);
    checkView("watch-jet-side");
    picture(*live,dest/"watch-compact.png",1280,800);
    tap(115);check(!r.ObserverSeat,"F4 restore");
    tap(115);tap(r.Pilot.mapping()[size_t(Act::Seat)][0]);
    check(r.ObserverSeat==1&&r.Eye.pilot,"back to pilot from rival view");
    // A fresh opponent in each case. Use the normal weapon racks and the
    // host pause binding. Wait for real, alternating shots before taking a frame.
    for(int type:{1,2}){
        r.OpenHangar();tap('2');
        r.Pick(hangar::Pick::Aircraft,1);r.Pick(hangar::Pick::Opponent,type);
        r.Pick(hangar::Pick::Style,2);r.Pick(hangar::Pick::Time,120);
        step();tap(13);
        check(g.opt.course==3&&g.opt.opponent==type,"mixed duel roster");
        bool ready=false;
        for(int i=0;i<120*60&&g.alive();++i){
            Command keep;
            keep.flight.throttle=clamp((400.-g.agl)*.02-g.jet.vel.z*.08,-1.,1.);
            r.ClockStep(keep);
            const auto& stats=g.traffic.rivalPilot.review;
            check(!stats.overheated,"AI allowed full primary overheat");
            if(stats.swaps>=(type==1?5:2)&&stats.primaryShots>=(type==1?62:7)&&stats.secondaryShots>=1){
                ready=true;break;
            }
        }
        check(ready&&g.alive(),"no live rotation");
        tap(r.Pilot.mapping()[size_t(Act::Pause)][0]);
        check(r.Page==Page::Pause,"pause on rotation");
        const auto& stats=g.traffic.rivalPilot.review;
        std::cout<<"ROTATION "<<type<<" time "<<g.ord.time<<" primary "<<stats.primaryShots
            <<" secondary "<<stats.secondaryShots<<" changes "<<stats.swaps<<" peak "<<stats.heat<<std::endl;
        shoot(type==1?"scout-review":"heavy-review");
        tap(13);
        const auto to=g.ord.time-.2;
        tap(116);check(r.Playing&&g.rivalReplay(),"rotor replay");
        tap(115);
        if(type==2)tap(115);
        for(int jump=0;jump<330&&g.ord.time<to-.26;++jump)r.HandleControls(.25);
        for(int f=0;f<25&&g.ord.time<to;++f)step();
        check(g.traffic.rivalPilot.review.primaryShots>0,"no real replay fire");
        checkView(type==1?"watch-scout":"watch-heavy");
    }
    std::cout<<"PASS flight school, two seats, manual handover, mixed duel and two rotor reviews"<<std::endl;
}
