// Exercise the two embedded, editable documents with the same load path and
// rendering loop used by Player. No user settings or user files are touched.
void verifyPreset(const fs::path& content,const fs::path& out,const fs::path& maps,int region){
    std::string label=region?"SpaceCenter":"Iceland";
    auto dest=out/label,home=dest/"profile";
    fs::create_directories(home/"MapLab");
    // Keep a separate workshop draft while switching to the shipped ranges.
    const auto sample=content.parent_path()/"Examples/地图/霁岚机场.airmap";
    if(fs::exists(sample))fs::copy_file(sample,home/"MapLab/project.airmap");
    auto live=std::make_unique<Live>();live->init(content,out,home,true);
    auto& v=live->video;auto& r=live->host;auto& g=v.game;
    double tick=1.;
    auto frame=[&]{live->update(1600,900,tick+=1./60.,1./60.);};
    auto press=[&](int k){r.Input.key(k,true);r.Input.key(k,false);frame();frame();};
    frame();check(r.Page==Page::Notice,"notice");
    press(13);press('1');r.Pick(hangar::Pick::Aircraft,2);
    auto click=[&](inspection::EHot kind,int arg,int row=-1){
        v.w=r.ViewWidth=1600;v.h=r.ViewHeight=900;live->canvas(true);
        const auto spot=std::find_if(r.Hot.begin(),r.Hot.end(),[&](const auto& x){
            return x.Action==kind&&x.Arg==arg&&(row<0||x.Row==row);
        });
        check(spot!=r.Hot.end(),"missing hangar action");
        r.Input.pointerX=int(spot->X+.5*spot->W);r.Input.pointerY=int(spot->Y+.5*spot->H);
        press(1);
    };
    using Button=inspection::EHot;
    using Pick=hangar::Pick;
    const int index=region+1;
    const auto draftKey=r.PersonalMap?mapIdentity(*r.PersonalMap):0;
    picture(*live,dest/"hangar.png",1920,1080);
    click(Button::SelectMap,index);
    check(r.MapSlot==index,"preset selection");
    check(air_maplab::choose(home,content/"Flight").index==index,"remembered selection");
    r.Pick(hangar::Pick::Fire,0);frame();
    auto data=r.PersonalMap;
    check(data&&data->name==(region?"航天基地":"攀升"),"could not decode named map");
    check(data->routes.size()>=6&&data->meshes.size()>=3&&data->textures.size()>=1,"map incomplete");
    check(air::supportsDetail(*data),"detail geometry identity");
    click(Button::Choose,int(Pick::MapDetail),0);
    press(13);r.Fraction=1.;
    check(g.terrain.imported()&&!g.opt.highMaps&&!v.fine.active()&&v.fine.paint.empty(),"low mesh option");
    const auto lowId=g.terrain.identity();
    auto shootView=[&](const char* suffix,Vec3 origin,Vec3 target,double fov){
        auto c=g.displayCamera(1.,1080,1920);
        auto look=target-origin;
        c.rot=Quat::euler(std::atan2(look.y,look.x),std::atan2(look.z,std::hypot(look.x,look.y)),0.);
        c.pos=origin;c.bodyPos={0,0,-8000};c.offsetX=c.offsetY=0;c.vfov=fov;c.pilot=false;
        picture(*live,dest/(std::string(suffix)+(v.fine.active()?"-high.png":"-low.png")),1920,1080,&c);
    };
    auto compare=[&]{
        if(!region){
            shootView("apronHill",{426.,-558.,341.},{365.,-498.,311.},40.);
            shootView("tarmac",{312.,-444.,328.},{367.,-494.,313.},45.);
            shootView("throat",{130.,-563.,335.},{126.,-561.,270.},52.);
            shootView("inside",{127.,-560.,279.},{103.,-563.,277.},68.);
            shootView("relay",{410.,-579.,405.},{350.,-507.,390.},48.);
            shootView("plateau",{468.,-614.,438.},{333.,-519.,387.},60.);
            shootView("rail",{330.,-555.,338.},{356.,-528.,317.},41.);
            shootView("rim",{156.,-549.,390.},{123.,-559.,279.},37.);
            shootView("ridge",{-147.,-715.,360.},{72.,-510.,230.},43.);
            shootView("mount",{355.,-59.,364.},{129.,-522.,284.},36.);
            shootView("platform",{417.,-646.,380.},{348.,-503.,321.},42.);
        }else{
            shootView("launch",{-43.,336.,189.},{-144.,306.,149.},46.);
            shootView("tower",{-80.,363.,179.},{-144.,306.,145.},63.);
            shootView("towerDeck",{-112.,303.,131.},{-145.,305.,118.},46.);
            shootView("assembly",{138.,-163.,135.},{186.,-180.,96.},45.);
            shootView("factory",{22.,186.,201.},{-65.,121.,111.},52.);
            shootView("tarmac",{-120.,-38.,174.},{35.,-76.,122.},41.);
            shootView("throat",{247.,-187.,149.},{165.,-211.,93.},51.);
            shootView("inside",{67.,-11.,162.},{40.,-101.,110.},42.);
            shootView("mount",{-390.,360.,276.},{-5.,-33.,103.},48.);
        }
    };
    auto profileFlight=[&]{
        if(!std::getenv("AIRSHIFT_PROFILE_GPU"))return;
        @autoreleasepool{
            constexpr int W=1600,H=900;
            v.w=r.ViewWidth=W;v.h=r.ViewHeight=H;
            live->canvas(false);
            auto bitmap=live->upload();
            auto target=v.texture(W,H,MTLPixelFormatBGRA8Unorm,false,true);
            std::vector<double> gpu,frame;
            size_t hi=0,mid=0,blended=0;
            for(int j=-8;j<100;++j)@autoreleasepool{
                auto c=g.displayCamera(1.,H,W);
                const double a=double(j)*.019;
                const Vec3 origin=region?Vec3{-144.,306.,145.}:Vec3{260.,-510.,308.};
                const double d=109.+13.*std::max(0,j);
                c.pos=origin+Vec3{cos(a)*d,sin(a)*d,.43*d+18.};
                c.bodyPos={0,0,-8000};c.offsetX=c.offsetY=0.;
                c.vfov=58.;c.pilot=false;
                c.rot=Quat::euler(a+air::pi,-std::atan2(.43*d+18.,d),0.);
                r.Eye=c;
                const auto t=CFAbsoluteTimeGetCurrent();
                v.draw(false,nil,bitmap,1.,target);
                if(j>=0){
                    frame.push_back(1000.*(CFAbsoluteTimeGetCurrent()-t));
                    gpu.push_back(v.lastGPUms);
                    hi=std::max(hi,v.fine.rendered[0]);mid=std::max(mid,v.fine.rendered[1]);
                    if(v.fine.visible[0]&&v.fine.visible[1])++blended;
                }
            }
            std::sort(frame.begin(),frame.end());std::sort(gpu.begin(),gpu.end());
            std::cout<<label<<" detail "<<v.fine.active()<<" 1600x900 100 frames, CPU+wait p50/p95 ms "
                     <<frame[49]<<"/"<<frame[94]<<" GPU ms "<<gpu[49]<<"/"<<gpu[94]
                     <<" peak LOD0/1 tris "<<hi<<"/"<<mid<<", both active "<<blended<<std::endl;
            if(v.fine.active())check(hi>0&&mid>0&&blended,"tier selection never changed");
        }
    };
    compare();profileFlight();
    r.OpenHangar();frame();
    click(Button::Choose,int(Pick::MapDetail),1);
    const int previousQuality=r.Pilot.opt.quality;
    click(Button::MapQuality,2);
    check(r.Pilot.opt.quality==2&&g.opt.quality==2,"check high rendering preset");
    picture(*live,dest/"apron.png",1920,1080);
    click(Button::MapQuality,previousQuality);
    const double start=CFAbsoluteTimeGetCurrent();
    press(13);r.Fraction=1.;
    check(g.terrain.imported()&&g.traffic.targets.size()==data->routes.size()&&v.personalSun,"practice world");
    std::cout<<label<<" start "<<CFAbsoluteTimeGetCurrent()-start<<"s, "<<data->routes.size()<<" deployments, "
        <<g.agl<<" m AGL, "<<v.userTextures.size()<<" textures\n";
    check(std::abs(g.agl-data->playerAGL)<2.,"wrong AGL at start");
    check(g.terrain.identity()==lowId&&g.opt.highMaps&&v.fine.active(),"high option and stable geometry");
    std::cout<<label<<" "<<v.fine.total[0]<<" close tris / "<<v.fine.total[1]<<" medium; "
             <<v.fine.paint.size()<<" albedos / "<<v.fine.normal.size()<<" normals"<<std::endl;
    check(v.fine.total[0]>(region?1800000u:2100000u)&&v.fine.total[1]>500000u,"detail mesh missing");
    check(region?(v.fine.cuts.size()==56&&v.fine.retired==16558):
                 (v.fine.cuts.empty()&&v.fine.retired==0),"coarse shell selection or cross-map leak");
    std::cout<<label<<" shell sections "<<v.fine.cuts.size()<<", hidden faces "<<v.fine.retired<<std::endl;
    if(v.gpu.supportsBCTextureCompression)check(v.fine.paint.size()==(region?118:131)&&v.fine.normal.size()==(region?66:131),"mip chain count");
    const auto& layer=v.fine.atlas;
    std::cout<<label<<" material slots "<<layer.slots<<", images "<<(layer.images.size()?layer.images.size()-1:0)
             <<" on "<<layer.coverage[0]<<" near / "<<layer.coverage[1]<<" medium faces"<<std::endl;
    if(region&&v.gpu.supportsBCTextureCompression&&v.gpu.argumentBuffersSupport==MTLArgumentBuffersTier2)
        check(layer.slots>=440&&layer.images.size()>1060&&layer.coverage[0]>7600000&&layer.coverage[1]>2300000,"missing SpaceCenter mapped surface");
    else check(!layer.slots,"cross-map material leak");
    picture(*live,dest/"flight.png",1920,1080);
    profileFlight();compare();
    check(v.fine.visible[0]>0&&v.fine.rendered[0]>50000,"high mesh not drawn");
    const TacticalLayer chart(data.get());
    if(region)check(chart.tile&&std::abs(chart.half-654.4287109375)<1.e-4,"photographic chart alignment");
    if(!region){
        const auto& cave=g.traffic.targets.at(5);
        check(std::abs(cave.pos.z-275.65)<.5,"vehicle must be on the caldera floor");
        Vec3 zenith=cave.pos+Vec3{0.,0.,175.},side=cave.pos+Vec3{115.,10.,86.};
        const auto above=g.terrain.trace(zenith,cave.pos),blocked=g.terrain.trace(side,cave.pos);
        std::cout<<"Caldera floor "<<cave.pos.z-2.35<<", above "<<above<<" side "<<blocked<<"/"<<(cave.pos-side).length()<<'\n';
        check(above>174.8&&!g.terrain.sweep(zenith,cave.pos,.13),"vertical attack angle closed");
        check(blocked<(cave.pos-side).length()-3.,"caldera lateral launch must be occluded");
        check(!chart.tile||chart.half==1000.,"caldera radar");
    }
    for(size_t k=0;k<data->routes.size();k++){
        const auto p=data->routes[k].points.front();
        check(std::abs(g.terrain.wheelSurface(p.x,p.y)-p.z)<.21,"deployment height drift");
    }
    r.Input.key('M',true);frame();frame();check(g.mapOpen,"map overlay");
    picture(*live,dest/"chart.png",1600,900);
    r.Input.key('M',false);frame();
    auto shot=[&](const char* name,Vec3 origin,Vec3 target,double fov){
        auto c=g.displayCamera(1.,1080,1920);
        auto look=target-origin;
        c.rot=Quat::euler(std::atan2(look.y,look.x),std::atan2(look.z,std::hypot(look.x,look.y)),0.);
        c.pos=origin;c.bodyPos={0,0,-8000};c.offsetX=c.offsetY=0;c.vfov=fov;c.pilot=false;
        picture(*live,dest/name,1920,1080,&c);
    };
    if(!region){
        shot("summit.png",{215.,64.,675.},{110.,-510.,265.},39.);
        shot("coast.png",{-366.,611.,274.},{54.,-66.,60.},47.);
        shot("pass.png",{319.,-461.,400.},{97.,-505.,270.},41.);
        shot("opening.png",{129.,-540.,411.},{126.,-548.,271.},39.);
        shot("road.png",{-258.,22.,68.},{70.,-37.,50.},29.);
        shot("inlet.png",{-120.,851.,59.},{-74.,392.,30.},28.);
    }else{
        shot("summit.png",{-493.,598.,463.},{36.,-67.,109.},44.);
        shot("coast.png",{527.,546.,510.},{12.,-25.,83.},51.);
        shot("pass.png",{-327.,-112.,162.},{0.,-52.,107.},37.);
        shot("opening.png",{-205.,36.,165.},{-33.,155.,99.},40.);
        shot("road.png",{395.,-511.,212.},{170.,-173.,96.},33.);
        shot("inlet.png",{271.,737.,168.},{-29.,71.,89.},31.);
        shot("exits.png",{247.,-536.,208.},{189.,-290.,103.},54.);
        shot("core.png",{125.,-63.,560.},{-5.,-62.,94.},46.);
        const int level=g.opt.quality;g.opt.quality=2;
        auto hq=[&](const char* label,Vec3 from,Vec3 to,double fov){
            auto eye=g.displayCamera(1.,1440,2560);
            auto dir=to-from;
            eye.rot=Quat::euler(std::atan2(dir.y,dir.x),std::atan2(dir.z,std::hypot(dir.x,dir.y)),0.);
            eye.pos=from;eye.bodyPos={0,0,-8000};eye.offsetX=eye.offsetY=0.;eye.vfov=fov;eye.pilot=false;
            picture(*live,dest/label,2560,1440,&eye);
        };
        hq("campus-1440p.png",{-120.,-38.,174.},{35.,-76.,122.},41.);
        hq("base-1440p.png",{395.,-511.,212.},{170.,-173.,96.},33.);
        g.opt.quality=level;
    }
    std::ofstream table(dest/"deployment.csv");
    table<<"index,unit,x,y,z,meters,kmh\n";
    const auto startTime=CFAbsoluteTimeGetCurrent();
    for(int i=0;i<3600&&!g.finished();++i){
        Command c;c.flight.throttle=clamp(.14+.017*(data->playerAGL-g.agl)-.10*g.jet.vel.z,-.75,1.);
        r.ClockStep(c);
    }
    std::cout<<"30s sim cost "<<CFAbsoluteTimeGetCurrent()-startTime<<"s\n";
    check(g.alive(),"flight ended unexpectedly");
    int moving=0;
    for(size_t k=0;k<data->routes.size();++k){
        auto& t=g.traffic.targets[k];auto& route=data->routes[k];
        table<<k<<','<<int(t.kind)<<','<<t.pos.x<<','<<t.pos.y<<','<<t.pos.z<<','<<t.travel<<','<<route.kph<<'\n';
        check(std::isfinite(t.pos.z)&&t.pos.z>.01,"unit under ground");
        if(route.kph>0){
            ++moving;
            std::cout<<"motion "<<k<<" speed "<<route.kph<<" path "<<t.travel<<" m\n";
            check(t.travel>route.kph/3.6*15.,"vehicle failed to follow track");
        }
    }
    if(region){
        auto traffic=g.traffic;
        std::vector<bool> away(data->routes.size()),homeward(away);
        for(int tick=0;tick<120*135;tick++){
            CombatInput in{};traffic.step(g.terrain,g.opt,g.jet,g.ord,in);
            for(size_t k=0;k<data->routes.size();k++){
                const auto& route=data->routes[k];
                if(route.kph<=0.)continue;
                auto pos=traffic.targets[k].pos;
                if((pos-route.points.back()).length()<3.5)away[k]=true;
                if(away[k]&&(pos-route.points.front()).length()<3.5)homeward[k]=true;
            }
        }
        for(size_t k=0;k<data->routes.size();++k)if(data->routes[k].kph>0.){
            std::cout<<"exit road patrol "<<k<<" outbound="<<away[k]<<" returned="<<homeward[k]<<" metres="<<traffic.targets[k].travel<<std::endl;
            check(homeward[k],"patrol did not complete both legs");
        }
    }
    check(moving>=3,"preset vehicles");table.close();auto end=g.jet.pos;auto last=g.traffic.targets.back().pos;
    check(r.SaveTape(true),"preset recording");
    r.PlayTape(true);while(r.Playing&&r.Page==Page::Fly&&r.PlayingTick<r.Playback.data.size())r.HandleControls(.25);
    check((g.jet.pos-end).length()<.001&&(g.traffic.targets.back().pos-last).length()<.001,"preset replay");
    // Repeat from an editable close approach to exercise source attribution,
    // terrain visibility, air defence guns, missile warnings and the flare.
    // Do not reposition the aircraft independently of its camera.
    auto inbound=std::make_shared<MapLayout>(*data);
    inbound->start=region?Vec3{-138.,85.,0.}:Vec3{-70.,230.,0.};
    inbound->playerAGL=209.;
    inbound->yaw=-1.48;
    r.PersonalMap=inbound;
    for(int group:{4,6}){
        r.OpenHangar();r.Pick(hangar::Pick::Aircraft,2);r.Pick(hangar::Pick::Preset,group);r.StartRound();frame();
        int guns=0,missiles=0,locks=0,capture=-1;
        auto validSource=[&](int id,Unit who){
            for(const auto& t:g.traffic.targets)if(t.id==id&&t.kind==who&&t.hp>0.)return true;
            return false;
        };
        const double z=g.jet.pos.z;
        for(int i=0;i<120*20&&!g.finished();++i){
            Command c;
            c.flight.throttle=clamp(.17+.027*(z-g.jet.pos.z)-.06*g.jet.vel.z,-.72,1.);
            c.flare=capture>=0&&i==capture+1;
            r.ClockStep(c);
            r.Fraction=1.;
            if(i==80&&group==4)picture(*live,dest/"radar.png",1920,1080);
            for(const auto& e:g.ord.events)if(e.kind==EventKind::Launch&&e.enemy){
                check(validSource(e.source,e.owner),"fire from outside preset");
                if(e.weapon==Weapon::AA30)++guns;
                if(e.weapon==Weapon::Stinger||e.weapon==Weapon::AAPair||e.weapon==Weapon::AARadar)++missiles;
            }
            for(const auto& a:g.ord.alerts){
                check(a.weapon!=Weapon::FootWire,"wire must be silent");
                check(g.ord.time>=4.999,"warning during protected entry");
                check(g.ord.flareLeft<=0.,"warning while flaring");
                if(a.stage==AlertStage::Pending||a.stage==AlertStage::Locked)++locks;
                if(group==4&&a.stage==AlertStage::Incoming&&capture<0){
                    capture=i;
                    picture(*live,dest/"alert.png",1920,1080);
                }
            }
            if(capture>=0&&i==capture+30){
                check(g.ord.flareLeft>4.5&&g.ord.alerts.empty(),"flare did not release lock");
                picture(*live,dest/"flare.png",1920,1080);
            }
        }
        std::cout<<"preset "<<group<<" AA30 "<<guns<<" guided "<<missiles<<" lock frames "<<locks<<" flare start "<<capture<<'\n';
        if(group==4)check(missiles>0&&locks>0&&capture>=0&&guns==0,"infantry drill could not lock");
        if(group==6)check(guns>0&&missiles>0,"AA did not fire");
    }
    r.OpenHangar();frame();
    check(!g.terrain.imported()&&v.userTextures.empty()&&!v.personalSun,"returned to stock");
    // Pick the independent delivery preset from both custom maps. Verify it
    // cannot consume the personal draft or deploy regular combat vehicles.
    r.PersonalMap=data;inbound.reset();
    press('5');
    click(Button::Choose,int(Pick::Course),Training::delivery);
    click(Button::Choose,int(Pick::DropMap),0);
    auto countMaps=[&]{
        live->canvas(true);
        int count=0,valid=0;
        for(const auto& b:r.Hot){
            check(b.Action!=Button::SelectMap,"custom maps mixed with delivery sites");
            if(b.Action==Button::Choose&&b.Arg==int(Pick::DropMap)){
                ++count;check(b.Row>=0&&b.Row<=1,"unexpected delivery map");valid|=1<<b.Row;
            }
        }
        check(count==2&&valid==3,"delivery must offer exactly two maps");
    };
    countMaps();
    picture(*live,dest/"drill-home.png",1600,900);
    press(13);
    check(g.drill.delivery()&&!g.terrain.imported()&&!g.opt.training.iceland,"stock delivery");
    r.OpenHangar();frame();
    click(Button::Choose,int(Pick::DropMap),1);countMaps();
    click(Button::Choose,int(Pick::Location),0);
    click(Button::Choose,int(Pick::Manual),region?1:0);
    click(Button::Choose,int(Pick::Target),0);
    click(Button::Choose,int(Pick::MapDetail),region?0:1);
    picture(*live,dest/"drill-iceland.png",1600,900);
    r.SaveProfile();
    Pilot restored;check(restored.load(content/"Flight",r.Profile),"saved delivery properties");
    const auto& config=restored.opt.training;
    check(config.iceland&&config.location==0&&config.manual==bool(region)&&config.airdrop==0&&
          restored.opt.highMaps==!region,"P10 drop options");
    press(13);r.Fraction=1.;
    check(g.terrain.imported()&&g.drill.delivery()&&g.terrain.personal()->name=="攀升"&&
          v.fine.active()==!region&&g.traffic.targets.empty(),"delivery not isolated");
    check(r.MapSlot==index&&r.PersonalMap==data,"preset overwritten by delivery");
    const auto pad=g.drill.pad;
    check((pad-Vec3{126.69515625,-560.8290625,273.30}).length()<.002,"wrong volcano call-in");
    r.Input.key('M',true);frame();frame();
    check(g.mapOpen,"delivery map overlay");picture(*live,dest/"drill-map.png",1600,900);
    r.Input.key('M',false);frame();
    const auto markTick=g.ticks+31;
    for(int i=0;i<1830&&!g.finished();++i){
        Command cmd;cmd.mark=region&&g.ticks==markTick;
        r.ClockStep(cmd);r.Fraction=1.;
        if(region&&g.ticks<=markTick)check(!g.drill.released,"manual drop ignored");
        if(i==62)check(g.drill.released==bool(region),"wrong release trigger");
        if(!g.drill.released)continue;
        check(g.traffic.targets.size()==1&&g.traffic.targets[0].kind==Unit::AA,"stray custom target");
        const auto vehicle=g.traffic.targets[0].pos;
        auto at=[&](double t){return std::abs(g.drill.cargoTime-t)<.003;};
        if(at(4.))shootView("parachutes",vehicle+Vec3{48.,81.,49.},vehicle+Vec3{0.,0.,13.},39.);
        if(at(8.55))shootView("caldera",vehicle+Vec3{10.,-13.,78.},vehicle,43.);
        if(at(10.8))shootView("brake",pad+Vec3{2.,-1.,37.},vehicle,38.);
        if(g.drill.landingAge>.21)break;
    }
    check(g.alive()&&!g.finished()&&g.drill.landingAge>.20,"landed AA not vulnerable");
    const auto expected=g.jet.pos;
    check(r.SaveTape(true),"manual caldera recording");
    r.PlayTape(true);
    check(r.Playing&&g.terrain.imported()&&g.terrain.personal()->name=="攀升","wrong delivery replay");
    while(r.Playing&&r.Page==Page::Fly&&r.PlayingTick<r.Playback.data.size())r.HandleControls(.25);
    check((g.jet.pos-expected).length()<.001&&g.traffic.targets.size()==1&&g.drill.landingAge>.20,"caldera replay");
    r.OpenHangar();frame();press('1');
    check(r.MapSlot==index&&r.PersonalMap==data&&air_maplab::choose(home,content/"Flight").index==index,"selection leaked");
    std::cout<<"PASS independent delivery maps, no unrelated deployments, P10, release and landed AA replay"<<std::endl;
    click(Button::SelectMap,0);
    check(!r.PersonalMap&&r.MapSlot==0,"restore stock");
    if(draftKey){
        click(Button::SelectMap,3);
        check(r.PersonalMap&&mapIdentity(*r.PersonalMap)==draftKey&&r.MapSlot==3,"workshop preservation");
    }
    std::cout<<"PASS Metal "<<label<<": named map, map view, flight, deployment and replay\n";
}
