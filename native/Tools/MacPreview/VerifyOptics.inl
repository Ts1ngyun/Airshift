// Test-only observer. Ground truth is logged only after the image is rendered.
// Everything is confined to an isolated simulation and the render read-back.
void opticalShots(const fs::path& content,const fs::path& dest){
    auto live=std::make_unique<Live>();
    live->init(content,dest,dest/"profile",true);
    auto& v=live->video;auto& r=live->host;auto& g=v.game;
    auto step=[&]{live->update(1600,900,r.UISeconds+1./60.,1./60.);};
    step();
    auto press=[&](int key){r.Input.key(key,true);r.Input.key(key,false);step();step();};
    press(13);
    r.Pick(hangar::Pick::Course,Training::defence);
    r.Pick(hangar::Pick::Evasive,2);
    r.Pick(hangar::Pick::AAHealth,0);
    r.Pick(hangar::Pick::HeavyHealth,0);step();
    picture(*live,dest/"aa-training.png",1600,900);
    press(13);
    check(g.drill.aa()&&g.drill.standoff,"optical trial launch");
    std::ofstream file(dest/"optical.csv");
    file<<"view,t,observed_width,observed_range,reference_range,error_pixels,lead_error_pixels,found,ready,quality,dx,dy,cx,cy,focal,weight\n";
    int w=1600,h=900;
    auto target=v.texture(w,h,MTLPixelFormatBGRA8Unorm,false,true);
    r.Fraction=1.;
    auto checkLens=[&](bool inside,bool zoomed,int exterior){
        const auto& cam=r.Eye;
        const double aspect=double(v.w)/v.h;
        const double tangent=aspect*std::tan(cam.vfov*.5*rad);
        const double expected=std::tan((exterior+(inside?8.:0.))*.5*rad)/(zoomed?2.8:1.);
        check(cam.pilot==inside&&std::abs(tangent-expected)<1.e-6,"AA optical view or magnification");
    };
    for(int mode:{0,1,2,3,4,5}){
        if(mode==3){
            auto o=g.opt;o.training.choosePattern(1);g.reset(o);
            for(int tick=0;tick<120*12;++tick)g.step(exercise::track(g,false));
        }
        int frames=0,got=0,leads=0;
        double total=0.,angular=0.;
        for(int i=0;i<120*4;++i){
            auto c=exercise::track(g,false);
            // A human-equivalent tracker holds the visible body near centre
            // for validation. Disable predictor feedback to avoid selection bias.
            const auto to=g.jet.rot.conj().rotate(g.traffic.targets.front().pos-g.jet.pos);
            const auto gain=.108*rad*mix(1.,.65,g.drill.zoom);
            c.flight.dx=clamp(std::remainder(std::atan2(to.y,to.x)-g.drill.demandYaw,2.*air::pi)/gain,-14.,14.);
            c.flight.dy=clamp((g.drill.demandPitch-std::atan2(to.z,std::hypot(to.x,to.y)))/gain,-14.,14.);
            // Right mouse must leave both the exterior lens and seat alone.
            c.flight.zoom=mode==2||mode==5||(mode==0&&i<120);
            c.flight.view=(mode==1||mode==4)&&!i;
            g.step(c);
            if(i%5==4) @autoreleasepool{
                r.Eye=g.displayCamera(1.,h,w);
                if(i>=20)checkLens(mode%3!=0,mode%3==2,g.opt.training.aaFov);
                v.viewer.update(v.c,v.game,v.content);
                live->canvas();
                v.draw(false,nil,live->upload(),1.,target);
                v.glass.poll(g,r.Eye);
                const auto& m=v.glass.track;
                const auto& a=g.traffic.targets.front();
                const auto& l=g.drill.lead;
                const auto& cam=r.Eye;
                const double truth=(a.pos-cam.pos).length();
                const double focal=.5*h/std::tan(cam.vfov*.5*rad);
                const bool seen=m.active(g.ord.time);
                ++frames;
                double px=0.,py=0.;cam.project(a.pos,w,h,px,py);
                auto predicted=a.pos+a.vel*truth/g.ord.spec(g.selected()).speed;
                auto bore=predicted-cam.aimOrigin;
                bore.z+=Ordnance::dropAt(g.ord.spec(g.selected()),bore.length());
                const auto err=std::acos(clamp(dot(m.bearing,(a.pos-cam.pos).unit()),-1.,1.))*focal;
                const auto aimErr=std::acos(clamp(dot(l.bore,bore.unit()),-1.,1.))*focal;
                if(seen){++got;angular+=err;total+=std::abs(m.distance/truth-1.);}
                if(l.visible)++leads;
                file<<mode<<','<<g.ord.time<<','<<m.size*truth<<','<<m.distance<<','<<truth<<','<<err<<','<<aimErr
                    <<','<<seen<<','<<l.visible<<','<<m.confidence<<','<<m.rate.y<<','<<m.rate.z<<','<<px<<','<<py<<','<<focal<<','<<m.size<<'\n';
            }
        }
        std::cout<<"frame samples "<<frames<<" observed "<<got<<" leads "<<leads
            <<" mean pos px "<<angular/std::max(1,got)<<" range rel "<<total/std::max(1,got)<<std::endl;
        check(got>=frames*.9&&leads>=frames*.85,"scene-only optical acquisition");
        check(angular/got<2.5&&total/got<.16,"scene-only calibration");
        r.Fraction=1.;
        picture(*live,dest/("aa-"+std::to_string(mode)+".png"),1600,900);
        double x=0,y=0;const auto& t=g.traffic.targets.front();const auto& cam=r.Eye;
        cam.project(t.pos,1600,900,x,y);
        std::cout<<mode<<" xy "<<x<<","<<y<<" vfov "<<cam.vfov<<" depth "<<(t.pos-cam.pos).length()<<"\n";
        picture(*live,dest/("aa-"+std::to_string(mode)+"-clear.png"),1600,900,&cam);
    }
    // Pan off the subject, without modifying the target or the frame buffer.
    // Once the old track has expired a blank patch of sky must not create a lead.
    int off=0,suggestions=0,regained=0;
    for(int i=0;i<120*5;++i){
        auto c=exercise::track(g,false); c.flight.zoom=true;
        const bool lookAway=i<120*2;
        if(lookAway){
            // Near the elevation stop a yaw-only pan can leave the subject
            // above the bore but still on screen. Sweep down as well.
            c.flight.dx=i<114?12.:0.;
            c.flight.dy=i<65?8.:0.;
        }
        g.step(c);
        if(i%5==4) @autoreleasepool{
            r.Eye=g.displayCamera(1.,h,w);v.viewer.update(v.c,v.game,v.content);
            live->canvas();v.draw(false,nil,live->upload(),1.,target);v.glass.poll(g,r.Eye);
            const auto& a=g.traffic.targets.front();
            double x=0.,y=0.;
            const bool inside=r.Eye.project(a.pos,w,h,x,y)&&x>0&&x<w&&y>0&&y<h;
            if(lookAway&&i>=120&&!inside){++off;if(g.drill.lead.visible)++suggestions;}
            if(!lookAway&&inside&&g.drill.lead.visible&&v.glass.track.active(g.ord.time))++regained;
            if(i==204)picture(*live,dest/"aa-pan-away.png",1600,900);
        }
    }
    std::cout<<"out of frame "<<off<<" false marks "<<suggestions<<" reacquired "<<regained<<std::endl;
    check(off>=18&&!suggestions&&regained>12,"optical disappearance and reacquisition");
    // Change resolution and camera magnification. The reference is only a
    // test fixture for camera placement. It never enters the optical observer.
    const auto defaults=g.opt;
    struct LensCase {int fov,quality;};
    const LensCase cases[]={{80,2},{120,1},{defaults.training.aaFov,defaults.quality}};
    for(auto lens:cases)for(int height:{540,720,1080,1440,2160}) @autoreleasepool{
        const bool endpoint=lens.fov!=defaults.training.aaFov;
        if(endpoint&&height!=540)continue;
        int width=height*16/9;
        auto color=v.texture(width,height,MTLPixelFormatBGRA8Unorm,false,true);
        auto opt=defaults;opt.training.choosePattern(2);opt.training.chooseSight(1);
        opt.training.aaFov=lens.fov;opt.quality=lens.quality;
        g.reset(opt);v.glass.reset();v.h=r.ViewHeight=height;v.w=r.ViewWidth=width;
        for(int phase=0;phase<2;++phase){
            int frames=0,detected=0,aims=0,wrong=0;double range=0.,centre=0.,bias=0.,apparent=0.;
            for(int tick=0;tick<120*3;++tick){
                const auto a=g.traffic.targets.front().pos;
                auto c=Command{};
                const auto to=g.jet.rot.conj().rotate(a-g.jet.pos);
                const auto gain=.108*rad*mix(1.,.65,g.drill.zoom);
                c.flight.dx=clamp(std::remainder(std::atan2(to.y,to.x)-g.drill.demandYaw,2.*air::pi)/gain,-14.,14.);
                c.flight.dy=clamp((g.drill.demandPitch-std::atan2(to.z,std::hypot(to.x,to.y)))/gain,-14.,14.);
                c.flight.zoom=bool(phase);c.flight.view=!phase&&!tick;
                g.step(c);
                if(tick%4!=3)continue;
                @autoreleasepool{
                    r.Eye=g.displayCamera(1.,height,width);
                    if(tick>=20)checkLens(true,bool(phase),lens.fov);
                    v.viewer.update(v.c,g,v.content);
                    live->canvas();v.draw(false,nil,live->upload(),1.,color);v.glass.poll(g,r.Eye);
                    auto& m=v.glass.track;auto& l=g.drill.lead;
                    const auto rel=g.traffic.targets.front().pos-r.Eye.pos;
                    ++frames;
                    if(m.active(g.ord.time)){
                        const double ang=std::acos(clamp(dot(m.bearing,rel.unit()),-1.,1.));
                        if(ang>.008)++wrong;
                        ++detected;bias+=m.distance/rel.length()-1.;apparent+=rel.length()*m.size;range+=std::abs(m.distance/rel.length()-1.);centre+=ang/rad;
                    }
                    if(l.visible)++aims;
                }
            }
            std::cout<<"Optics "<<height<<"p zoom "<<phase<<" detected "<<detected<<"/"<<frames<<" leads "<<aims
                     <<" exterior FOV "<<lens.fov<<" samples "<<v.samples<<" bad "<<wrong<<" avg angle deg "<<centre/std::max(1,detected)
                     <<" avg rel "<<range/std::max(1,detected)<<" bias "<<bias/std::max(1,detected)<<" estimate "<<apparent/std::max(1,detected)<<std::endl;
            check(!wrong&&detected>=84&&aims>=78&&range/detected<.10,"resolution-dependent sight error");
            const auto suffix=endpoint?"-fov"+std::to_string(lens.fov):"";
            picture(*live,dest/("optic-"+std::to_string(height)+"-"+std::to_string(phase)+suffix+".png"),width,height);
        }
    }
    // Test only. After framing for one second, follow only the most recent
    // visible marker with synthetic mouse deltas. Retain actual player-side
    // spread, recoil and AA heat. No heading or damage writes in this loop.
    int visualHits=0,visualShots=0;
    bool burstsOK=true;
    for(int pattern:{2,1})for(bool scoped:{false,true}) @autoreleasepool{
        auto opt=g.opt;opt.training.choosePattern(pattern);opt.training.chooseSight(1);opt.training.gun=1;
        if(pattern!=2)opt.seed^=0xB5;
        g.reset(opt);v.glass.reset();v.h=r.ViewHeight=h;v.w=r.ViewWidth=w;
        if(pattern==1){
            for(int i=0;i<120*11;++i)g.step(exercise::track(g,false));
        }
        int tracked=0,bad=0,total=0,shots=0,hits=0,resets=0,prompts=0;double drift=0.,hold=0.;
        Vec3 guide{};
        std::ofstream sample(dest/((pattern==2?"burst-":"inbound-")+std::to_string(int(scoped))+".csv"));
        sample<<"time,ex,ey,ez,bx,by,bz,vx,vy,vz,distance,drift,tx,ty,tz,ax,ay,az,trigger,gx,gy,gz,flight\n";
        sample.precision(11);
        int launched=0;
        for(int tick=0;tick<120*12;++tick){
            auto c=Command{};c.flight.view=tick==0;c.flight.zoom=scoped;
            if(tick<120)guide=(g.traffic.targets.front().pos-g.jet.pos).unit();
            const auto to=g.jet.rot.conj().rotate(guide);
            const auto gain=.108*rad*mix(1.,.65,g.drill.zoom);
            c.flight.dx=clamp(std::remainder(std::atan2(to.y,to.x)-g.drill.demandYaw,2.*air::pi)/gain,-12.,12.);
            c.flight.dy=clamp((g.drill.demandPitch-std::atan2(to.z,std::hypot(to.x,to.y)))/gain,-12.,12.);
            c.fire=tick>=195&&tick<1240&&hold>0.&&tick%230<64;
            hold-=dt;g.step(c);
            check(!g.drill.autopilot&&g.drill.leadMode==1&&!g.drill.proShots,"test accidentally using Pro");
            for(const auto& e:g.ord.events)if(!e.enemy){
                if(e.kind==EventKind::Launch){++shots;++launched;}
                if(e.kind==EventKind::Hit)++hits;
            }
            if(tick%4!=3)continue;
            @autoreleasepool{
                r.Eye=g.displayCamera(1.,h,w);v.viewer.update(v.c,g,v.content);live->canvas();
                v.draw(false,nil,live->upload(),1.,target);v.glass.poll(g,r.Eye);
                const auto& lead=g.drill.lead;
                if(lead.visible){guide=lead.bore;hold=.071;}
                const auto& glass=v.glass.track;
                const auto draw=[&](Vec3 p){sample<<p.x<<','<<p.y<<','<<p.z<<',';};
                sample<<g.ord.time<<',';
                draw(r.Eye.pos);draw(glass.bearing);draw(glass.rate);
                sample<<glass.distance<<','<<glass.radial<<',';
                draw(g.traffic.targets.front().pos);draw(lead.bore);sample<<launched<<',';
                draw(r.Eye.aimDir);sample<<lead.time<<'\n';launched=0;
                if(tick<120)continue;
                ++total;
                if(lead.visible)++prompts;
                const auto& m=v.glass.track;
                if(m.active(g.ord.time)){
                    ++tracked;
                    const auto actual=(g.traffic.targets.front().pos-r.Eye.pos).unit();
                    const double angle=std::acos(clamp(dot(actual,m.bearing),-1.,1.));
                    if(angle>.009)++bad;
                    drift+=angle/rad;
                }else if(m.samples==0)++resets;
                if(tick==491||tick==971)picture(*live,dest/((pattern==2?"firing-":"weave-")+std::to_string(int(scoped))+"-"+std::to_string(tick)+".png"),w,h);
            }
        }
        visualHits+=hits;visualShots+=shots;
        std::cout<<(pattern==2?"Burst":"Weave")<<" optics zoom "<<scoped<<" frames "<<tracked<<"/"<<total<<" false "<<bad<<" lost "<<resets
                 <<" centre "<<drift/std::max(1,tracked)<<" degrees, fired "<<shots<<" actual hits "<<hits<<" visible "<<prompts<<std::endl;
        burstsOK&=tracked>=total*.93&&prompts>=total*.87&&bad==0&&shots>=16;
    }
    std::cout<<"Optical-only bursts "<<visualHits<<" / "<<visualShots<<" hits"<<std::endl;

    // Inspect urban clutter, the horizon and the upper sky. The original
    // subject remains in the world but is well behind the viewing camera.
    for(bool scoped:{false,true}) @autoreleasepool{
        auto opt=g.opt;opt.training.choosePattern(2);opt.training.chooseSight(1);
        g.reset(opt);v.glass.reset();
        int missed=0,visible=0,active=0;double longest=0.,streak=0.;
        bool capture=true;
        std::ofstream negatives(dest/("negative-"+std::to_string(int(scoped))+".csv"));
        negatives<<"time,camera_pitch,measured_pitch,angVel,dist,suggestions,pan\n";
        for(int tick=0;tick<120*8;++tick){
            Command c;
            c.flight.view=tick==0;c.flight.zoom=scoped;
            const double yaw=air::pi*(.78+.36*std::sin(tick*.006));
            const double elev=(tick<480?-7.:tick<720?1.:13.)*rad;
            const auto gain=.108*rad*mix(1.,.65,g.drill.zoom);
            c.flight.dx=clamp(std::remainder(yaw-g.drill.demandYaw,2.*air::pi)/gain,-12.,12.);
            c.flight.dy=clamp((g.drill.demandPitch-elev)/gain,-12.,12.);
            g.step(c);
            if(tick%5!=4||tick<240)continue;
            @autoreleasepool{
                r.Eye=g.displayCamera(1.,h,w);v.viewer.update(v.c,g,v.content);
                live->canvas();v.draw(false,nil,live->upload(),1.,target);v.glass.poll(g,r.Eye);
                const auto& enemy=g.traffic.targets.front();
                double x=0.,y=0.;
                if(r.Eye.project(enemy.pos,w,h,x,y)&&x>0.&&x<w&&y>0.&&y<h)continue;
                ++missed;
                if(v.glass.track.active(g.ord.time)){
                    ++active;const auto& optic=v.glass.track;
                    negatives<<g.ord.time<<','<<std::asin(r.Eye.rot.forward().z)/rad<<','<<std::asin(optic.bearing.z)/rad
                             <<','<<optic.rate.length()<<','<<optic.distance<<','<<g.drill.lead.visible
                             <<','<<std::atan2(optic.bearing.y,optic.bearing.x)/rad<<'\n';
                }
                if(g.drill.lead.visible){
                    ++visible;streak+=5.*dt;longest=std::max(streak,longest);
                    if(capture){picture(*live,dest/("clutter-"+std::to_string(int(scoped))+".png"),w,h);capture=false;}
                }else streak=0.;
            }
        }
        std::cout<<"Clutter scan zoom "<<scoped<<" away "<<missed<<" detections "<<active
                 <<" false prompts "<<visible<<" longest "<<longest<<std::endl;
        check(missed>=120&&visible==0,"clutter created a false lead");
    }
    check(burstsOK,"loss of optical guidance during shooting");
    check(visualShots>60&&visualHits>0,"visual lead never led to a real contact");
    // Inspect the exact Canvas labels in the two updated hangar sections.
    r.OpenHangar();press('3');r.Pick(hangar::Pick::Aircraft,0);r.Pick(hangar::Pick::Lesson,16);step();
    check(r.Pilot.rebind(Act::Mode,0,'J')&&r.Pilot.rebind(Act::RollR,0,'K'),"temporary test bindings");
    picture(*live,dest/"training-advanced.png",1600,900);
    press(113);check(r.Page==Page::LessonNotice,"training notice");
    picture(*live,dest/"training-notice.png",1600,900);
    press(13);check(r.Demonstrate,"orbit demo start");
    picture(*live,dest/"training-brake.png",1600,900);
    for(int j=0;j<26&&g.courseStep.phase<2;++j)r.HandleControls(.25);
    check(g.courseStep.phase==2,"orbit phase 3");
    picture(*live,dest/"training-orbit.png",1600,900);
    press(r.Pilot.mapping()[size_t(Act::Seat)][0]);
    r.Eye=g.displayCamera(r.Fraction,900,1600,r.ObserverSeat);
    picture(*live,dest/"training-seat.png",1600,900);
    press(113);check(!r.Demonstrate&&!g.passed,"orbit manual control");
    r.OpenHangar();press('2');r.Pick(hangar::Pick::Opponent,0);r.Pick(hangar::Pick::RivalStore,1);step();
    picture(*live,dest/"dogfight.png",1600,900);
    r.Pick(hangar::Pick::Course,Training::defence);r.Pick(hangar::Pick::Evasive,2);
    r.Pick(hangar::Pick::LeadMode,3);r.Pick(hangar::Pick::Level,2);step();
    picture(*live,dest/"takeover.png",1600,900);
    press(13);for(int i=0;i<19;++i)r.HandleControls(.25);
    check(g.drill.autopilot&&g.drill.crewTravel>1.,"auto driver not moving");
    picture(*live,dest/"auto-play.png",1600,900);
    // Full in-game cockpit samples. No reticle offset or target adjustment.
    for(int k=0;k<4;++k) @autoreleasepool{
        r.OpenHangar();press('1');r.Pick(hangar::Pick::Aircraft,k);step();press(13);
        check(r.Page==Page::Fly,"cockpit sample launch");
        for(int j=0;j<125;++j){
            Command flight{};flight.flight.view=j==0;flight.flight.pitch=j<43?-.32:0.;
            flight.flight.throttle=.42;g.step(flight);
        }
        check(g.jet.pilot,"sample stayed outside");
        picture(*live,dest/("cabin-"+std::to_string(k)+".png"),1600,900);
    }
}
