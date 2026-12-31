// Optional QA reel with the local stereo game mix, generated directly from the same viewer as the app.
// Uses the actual recorder, 120 Hz simulation and native, spatial-only HUD pass.
// No screen recording, third-party video, external audio or window automation.
#import <AVFoundation/AVFoundation.h>
static int makeReel(const fs::path& dir,bool onlyWire=false,bool impacts=false,bool arcade=false,bool duel=false,bool aaFilm=false){
    using Pick=air::hangar::Pick;
    using Hot=inspection::EHot;
    check(!fs::exists(dir),"Please select a new reel directory");
    fs::create_directories(dir);
    constexpr int width=1600,height=900,fps=60;
    auto app=std::make_unique<Live>();
    auto bundle=fs::path(NSBundle.mainBundle.resourcePath.fileSystemRepresentation);
    app->init(bundle/"Content",bundle,dir/"TestProfile",true);
    auto& host=app->host;
    auto& sim=host.Game;
    auto& video=app->video;
    auto surface=video.texture(width,height,MTLPixelFormatBGRA8Unorm,false,true);
    const auto outfile=dir/"Flight.mp4";
    NSError* error=nil;
    auto* visualURL=[NSURL fileURLWithPath:NS((dir/"Picture.mp4").string())];
    auto* soundURL=[NSURL fileURLWithPath:NS((dir/"Sound.m4a").string())];
    auto* soundWriter=[[AVAssetWriter alloc] initWithURL:soundURL fileType:AVFileTypeAppleM4A error:&error];errorIf(error);
    auto* movie=[[AVAssetWriter alloc] initWithURL:visualURL
        fileType:AVFileTypeMPEG4 error:&error];errorIf(error);
    NSDictionary* settings=@{AVVideoCodecKey:AVVideoCodecTypeH264,AVVideoWidthKey:@(width),AVVideoHeightKey:@(height),
        AVVideoCompressionPropertiesKey:@{AVVideoAverageBitRateKey:@14000000,AVVideoExpectedSourceFrameRateKey:@(fps),
            AVVideoMaxKeyFrameIntervalKey:@(fps),AVVideoAllowFrameReorderingKey:@NO}};
    auto* input=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:settings];
    input.expectsMediaDataInRealTime=NO;
    auto* px=[AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput:input
         sourcePixelBufferAttributes:@{(id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA),
            (id)kCVPixelBufferWidthKey:@(width),(id)kCVPixelBufferHeightKey:@(height),
            (id)kCVPixelBufferIOSurfacePropertiesKey:@{}}];
    check([movie canAddInput:input],"H264 track unavailable");[movie addInput:input];
    // Capture ONLY the live 120 Hz game mixer. This does not open any audio
    // device. Exactly one PCM buffer for each 60 Hz image, including menus.
    constexpr int hz=air::FlightAudio::sampleRate,frames=hz/fps;
    static_assert(air::FlightAudio::framesPerTick*2==frames && air::FlightAudio::channels==2);
    AudioStreamBasicDescription desc{};
    desc.mSampleRate=hz;desc.mFormatID=kAudioFormatLinearPCM;
    desc.mFormatFlags=kAudioFormatFlagIsSignedInteger|kAudioFormatFlagIsPacked;
    desc.mBytesPerPacket=desc.mBytesPerFrame=4;
    desc.mFramesPerPacket=1;desc.mChannelsPerFrame=2;desc.mBitsPerChannel=16;
    CMAudioFormatDescriptionRef fmt=nullptr;
    check(CMAudioFormatDescriptionCreate(kCFAllocatorDefault,&desc,0,nullptr,0,nullptr,nullptr,&fmt)==noErr,"PCM format");
    NSDictionary* soundSettings=@{AVFormatIDKey:@(kAudioFormatMPEG4AAC),AVNumberOfChannelsKey:@2,
        AVSampleRateKey:@(hz),AVEncoderBitRateKey:@192000};
    auto* stereo=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeAudio outputSettings:soundSettings sourceFormatHint:fmt];
    stereo.expectsMediaDataInRealTime=NO;
    check([soundWriter canAddInput:stereo],"AAC track unavailable");[soundWriter addInput:stereo];
    check([soundWriter startWriting],"Cannot start AAC stream");
    [soundWriter startSessionAtSourceTime:kCMTimeZero];
    std::array<int16_t,frames*2> pcm{};
    size_t written=0;
    host.audio=[&](const int16_t* p,size_t n){
        check(written+n<=pcm.size(),"too much audio per frame");
        std::copy(p,p+n,pcm.begin()+written);
        written+=n;
    };
    std::ofstream levels(dir/"audio.csv");levels<<"frame,samples_per_channel,peak_pcm,rms_pcm\n";
    double qaGain=1.;
    auto audioFrame=[&](int frame){
        if(qaGain<1.)for(auto& sample:pcm)sample=int16_t(std::round(sample*qaGain));
        const auto deadline=CACurrentMediaTime()+10.;
        while(!stereo.readyForMoreMediaData&&soundWriter.status==AVAssetWriterStatusWriting&&CACurrentMediaTime()<deadline)
            [NSThread sleepForTimeInterval:.001];
        check(stereo.readyForMoreMediaData,"AAC stalled");
        CMBlockBufferRef memory=nullptr;
        check(CMBlockBufferCreateWithMemoryBlock(nullptr,nullptr,sizeof(pcm),kCFAllocatorDefault,nullptr,
            0,sizeof(pcm),0,&memory)==noErr,"PCM allocation");
        check(CMBlockBufferReplaceDataBytes(pcm.data(),memory,0,sizeof(pcm))==noErr,"PCM write");
        CMSampleBufferRef buffer=nullptr;
        check(CMAudioSampleBufferCreateReadyWithPacketDescriptions(kCFAllocatorDefault,memory,fmt,frames,
              CMTimeMake(int64_t(frame)*frames,hz),nullptr,&buffer)==noErr,"PCM packet");
        const auto ok=[stereo appendSampleBuffer:buffer];
        CFRelease(buffer);CFRelease(memory);
        if(!ok)errorIf(soundWriter.error);
        check(ok,"AAC frame not accepted");
        int peak=0;double energy=0;
        for(int sample:pcm){peak=std::max(peak,std::abs(sample));energy+=double(sample)*sample;}
        levels<<frame<<','<<written/2<<','<<peak<<','<<std::sqrt(energy/pcm.size())<<'\n';
    };
    check([movie startWriting],"Cannot start video");[movie startSessionAtSourceTime:kCMTimeZero];
    std::ofstream trace(dir/"camera.csv");
    trace<<"frame,time,craft,seat,x,y,z,roll_deg,pitch_deg,heading_deg,vfov,hfov,hp,guided,shots,passed,body_roll_deg,body_pitch_deg,relative_bank_deg,zoom,page,weapon,aiming,center_px,near_px,far_px,pilot_axis,observer_seat\n";
    int number=0;
    std::function<void(air::Camera&)> observe;
    std::string caption;
    std::ofstream events;
    if(impacts){
        events.open(dir/"response.csv");
        events<<"frame,sim_tick,chapter,release_tick,hp,shots,smoke_vertices,additive_vertices,watts0,watts1,recorded_ticks\n";
    }
    auto save=[&](const std::string& label){
        @autoreleasepool {
            auto now=100.+double(number+1)/fps;
            written=0;pcm.fill(0);
            app->update(width,height,now,1./fps);
            app->canvas();
            if(observe){
                // This camera operates on the rendering copy after input and
                // ballistics. The unmodified pilot camera is restored by update.
                observe(video.c);
                std::memset(app->layer.bitmapData,0,size_t(width)*height*4);
                inspection::AAirshiftHUD hud(app->layer);
                using namespace inspection::air_ui;
                hud.DrawRect(Ink(0x091016,.77f),48,768,390,84);
                hud.DrawRect(Ink(0x80d8c3),48,768,4,84);
                hud.text("AIRSHIFT    /    0.2.15      观察机位",72,782,15,Ink(0x9bdace),0,true,false);
                hud.text(caption.c_str(),72,807,23,Ink(0xf0f4f3),0,true,false);
            }
            video.draw(host.Preview(),nil,app->upload(),host.Fraction,surface);
            if(impacts)events<<number<<','<<sim.ticks<<','<<caption<<','<<sim.releaseFrame<<','<<sim.ord.hp<<','
                <<sim.ord.shots.size()<<','<<sim.fx.smoke.vertices.size()<<','<<sim.fx.additive.vertices.size()<<','
                <<sim.fx.lights[0].energy<<','<<sim.fx.lights[1].energy<<','<<host.Record.data.size()<<'\n';
            CVPixelBufferRef pixels=nullptr;
            check(CVPixelBufferPoolCreatePixelBuffer(nullptr,px.pixelBufferPool,&pixels)==kCVReturnSuccess,"pixel buffer");
            CVPixelBufferLockBaseAddress(pixels,0);
            void* data=CVPixelBufferGetBaseAddress(pixels);
            size_t stride=CVPixelBufferGetBytesPerRow(pixels);
            [surface getBytes:data bytesPerRow:stride fromRegion:MTLRegionMake2D(0,0,width,height) mipmapLevel:0];
            if(!label.empty()){
                auto* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:width pixelsHigh:height bitsPerSample:8
                    samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:width*4 bitsPerPixel:32];
                for(int y=0;y<height;++y){
                    auto* read=(uint8_t*)data+y*stride;
                    uint8_t* dest=rep.bitmapData+y*width*4;
                    for(int x=0;x<width;++x,read+=4,dest+=4){
                        dest[0]=read[2];dest[1]=read[1];dest[2]=read[0];dest[3]=255;
                    }
                }
                auto* png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
                check([png writeToFile:NS((dir/(label+".png")).string()) atomically:YES],"frame write");
            }
            CVPixelBufferUnlockBaseAddress(pixels,0);
            const auto end=CACurrentMediaTime()+10.;
            while(!input.readyForMoreMediaData&&movie.status==AVAssetWriterStatusWriting&&CACurrentMediaTime()<end)
                [NSThread sleepForTimeInterval:.002];
            check(input.readyForMoreMediaData,"video encoder stalled");
            const auto ok=[px appendPixelBuffer:pixels withPresentationTime:CMTimeMake(number,fps)];
            CVPixelBufferRelease(pixels);
            if(!ok)errorIf(movie.error);
            check(ok,"Video frame not accepted");
            audioFrame(number);
            const auto& eye=host.Eye;
            const auto v=eye.viewAngles();
            auto body=eye;body.rot=eye.bodyRot;
            const auto bv=body.viewAngles();
            const auto rel=eye.rot.conj()*eye.bodyRot;
            const double diff=std::atan2(-rel.right().z,rel.up().z)/air::rad;
            const bool aiming=eye.pilot&&!sim.drill.aa()&&!sim.jet.observing()&&!eye.rear;
            const auto drift=[&](double metres) {
                double x=0,y=0;
                if(!aiming||!eye.project(eye.aimOrigin+eye.aimDir*metres,width,height,x,y))return -1.;
                return std::hypot(x-.5*width,y-.5*height);
            };
            // A copied observer seat keeps the third-person recording's
            // aim ray. Only its 300 m reference marker is on the axis.
            const int observer=(host.Playing||host.Demonstrate)?host.ObserverSeat:0;
            const bool pilotAxis=aiming&&sim.jet.pilot;
            const double centre=drift(300.),nearError=drift(25.),farError=drift(1000.);
            const auto centred=[](double pxError){return pxError>=0.&&pxError<1.e-6;};
            if(aiming)check(centred(centre),"cockpit marker drift");
            if(pilotAxis)check(centred(nearError)&&centred(farError),"cockpit aiming ray drift");
            if(aiming&&!pilotAxis)check(observer>0,"unaccounted seat override");
            trace<<number<<','<<sim.ord.time<<','<<sim.opt.aircraft<<','<<eye.pilot<<','<<sim.jet.pos.x<<','<<sim.jet.pos.y
                <<','<<sim.jet.pos.z<<','<<v.z<<','<<v.x<<','<<v.y<<','<<eye.vfov<<','<<eye.hfov(double(width)/height)
                <<','<<sim.ord.hp<<','<<sim.ord.alerts.size()<<','<<sim.ord.shots.size()<<','<<sim.passed
                <<','<<bv.z<<','<<bv.x<<','<<diff<<','<<eye.zoom<<','<<int(host.Page)<<','
                <<int(air::loadout(sim.opt,sim.second))<<','<<aiming<<','<<centre<<','<<nearError<<','<<farError
                <<','<<pilotAxis<<','<<observer<<'\n';
            if(!label.empty())std::cout<<number<<" "<<label<<"\n"<<std::flush;
            ++number;
        }
    };
    host.Activate(Hot::Resume);
    auto hold=[&](int key,bool enabled){host.Input.key(key,enabled);};
    auto press=[&](int key){hold(key,true);hold(key,false);};
    if(aaFilm){
        #include "GunnerReel.h"
    }else if(duel){
        #include "DuelReel.h"
    }else if(arcade){
        #include "ArcadeReel.h"
    }else if(impacts){
        // Isolated profile, recorded in real time. The prepared starting
        // poses below exercise real contacts on the unmodified range.
        #include "ImpactReel.h"
    }else{
    if(!onlyWire){
    host.Pick(Pick::Aircraft,0);
    for(int j=0;j<fps+15;++j)save(j==47?"01-Hangar":"");
    host.Pick(Pick::Preset,0);
    host.Activate(Hot::Launch);
    for(int j=0;j<450;++j){
        hold('W',j<170);hold('E',j>30&&j<61);hold('Q',j>190&&j<221);
        hold(160,(j>=62&&j<86)||(j>=163&&j<190));hold(162,j>108&&j<153);
        hold('D',j>196&&j<240);
        hold('V',j>=238&&j<302);
        if(j>=238&&j<302)host.Input.move(j<270?4.8:-4.8,j<270?-1.7:1.7);
        hold(164,j>=339&&j<429);
        if(j==97||j==320)press('C');
        save(j==5?"02-Approach":j==61?"03-Bank":j==96?"04-Before":j==97?"05-Cockpit":j==253?"06-Look":j==375?"07-Return":"");
        check(sim.alive(),"manual course hit terrain");
    }
    host.OpenHangar();host.Pick(Pick::Course,4);host.Pick(Pick::Lesson,7);
    for(int j=0;j<48;++j)save(j==26?"08-School":"");
    host.Activate(Hot::Launch,1);
    for(int j=0;j<745;++j){
        if(j==320||j==484)press('C');
        save(j==190?"09-Boost":j==315?"10-Pull":j==369?"11-Vertical":j==450?"12-Inverted":j==535?"13-Dive":j==714?"14-Pass":"");
        if(sim.passed&&j>=722)break;
    }
    check(sim.passed,"Loop did not finish");
    host.OpenHangar();host.Pick(Pick::Aircraft,1);host.Pick(Pick::Lesson,5);
    for(int j=0;j<38;++j)save(j==19?"15-Scout":"");
    host.Activate(Hot::Launch,1);
    bool seen=false,launch=false,red=false,cleared=false;
    for(int j=0;j<475;++j){
        const auto& cues=sim.ord.alerts;
        std::string mark;
        if(!cues.empty()&&!seen){mark="16-Warning";seen=true;}
        if(!cues.empty()&&!launch&&cues.front().stage==AlertStage::Locked){mark="17-Lock";launch=true;}
        if(!cues.empty()&&!red&&cues.front().stage==AlertStage::Incoming){mark="18-Incoming";red=true;}
        if(red&&sim.ord.flareLeft>0&&!cleared&&cues.empty()){mark="19-Clear";cleared=true;}
        save(mark);
        if(sim.passed&&j>=456)break;
    }
    check(sim.passed&&seen&&red&&cleared,"evasion class");
    host.OpenHangar();host.Pick(Pick::Course,2);host.Pick(Pick::Preset,0);host.Pick(Pick::Main,1);
    host.Activate(Hot::Launch);
    bool scoutBank=false,scoutSeat=false;
    for(int j=0;j<330;++j){
        hold('W',j<164);
        hold('E',j>=34&&j<73);hold('Q',j>=131&&j<171);
        hold('D',j>=47&&j<126);
        if(j==86||j==196)press('C');
        if(j==230)press(2);
        if(j==277)press('C');
        if(j==299)press('2');
        save(j==21?"20-Scout20":j==84?"21-ScoutBank":j==87?"22-ScoutSeat":j==241?"23-ScoutLeftRMB":
             j==314?"24-ScoutRocket":"");
        if(j==84){
            const auto rel=host.Eye.rot.conj()*host.Eye.bodyRot;
            scoutBank=std::abs(std::atan2(rel.right().z,rel.up().z)/air::rad)>18.;
        }
        if(j==87)scoutSeat=host.Eye.pilot&&dot(host.Eye.rot.up(),host.Eye.bodyRot.up())>.99;
        if(j==87||j==241){
            const auto lateral=dot(host.Eye.pos-host.Eye.bodyPos,host.Eye.bodyRot.right());
            check(host.Eye.pilot&&std::abs(lateral+.359110794)<1.e-6,"scout did not enter left driver seat");
        }
        check(sim.alive(),"scout flight");
    }
    check(scoutBank&&scoutSeat,"scout horizon or first seat");
    host.OpenHangar();host.Pick(Pick::Aircraft,0);host.Pick(Pick::Main,0);host.Pick(Pick::Alt,0);
    host.Activate(Hot::Launch);
    for(int j=0;j<300;++j){
        hold('W',j<258);hold('D',j>=28&&j<120);
        if(j==42||j==148)press(2);
        if(j==117)press('2');
        if(j==215)press('1');
        hold(1,(j>=84&&j<104)||(j>=173&&j<190));
        save(j==31?"25-Jet25":j==81?"26-Shoulder":j==135?"27-ShoulderRocket":j==178?"28-JetRocket":
             j==242?"29-JetReturn":"");
        if(j==81)check(!host.Eye.pilot&&host.Eye.zoom>.9,"jet shoulder");
        check(sim.alive(),"jet flight");
    }
    host.Activate(Hot::Tab,7);
    for(int j=0;j<224;++j){
        if(j==0)host.Menu.row=2;
        if(j==63)host.Activate(Hot::ProbeCounts);
        if(j==106)host.Activate(Hot::ProbeMode);
        if(j==151)host.Activate(Hot::Tab,8,0);
        save(j==25?"30-Sensitivity":j==87?"31-QuickSwipe":j==120?"32-Hover":j==186?"33-Plans":"");
    }
    host.Activate(Hot::Plan,int(inspection::EPlanClick::Shelf),1);
    for(int j=0;j<51;++j)save(j==30?"34-Bindings":"");
    host.Activate(Hot::Plan,int(inspection::EPlanClick::Shelf),2);
    for(int j=0;j<48;++j)save(j==25?"35-Vehicle":"");
    check(!sim.jet.vertical&&host.Menu.group()==air::PlanKind::Vehicle,"preview should not change flight");
    host.OpenHangar();
    }
    // Interactive path through the real controller. No teleports or forced
    // projectile poses. Shoot twice, stow the wire, return to manual guidance.
    host.Pick(Pick::Aircraft,2);host.Pick(Pick::Course,2);
    host.Pick(Pick::Preset,0);host.Pick(Pick::Alt,0);
    host.Pilot.opt.spawnHeight=350; // existing training option, this temporary QA profile only
    for(int j=0;j<45;++j)save(j==20?"36-Heavy":"");
    host.Activate(Hot::Launch);
    std::ofstream course(dir/"wire.csv");
    course<<"frame,t_s,id,active,x_m,y_m,z_m,path_m,age_s,speed_mps,screen_x,screen_y,in_front\n";
    int wires=0,most=0;bool stowed=false,returned=false;
    for(int j=0;j<574;++j){
        hold('W',j<344);
        hold(38,(j>=5&&j<17)||(j>=103&&j<119)||(j>=206&&j<236));
        if(j==29||j==362)press('2');
        if(j==227||j==417)press('C');
        if(j==350)sim.opt.telemetry=true; // extra course readouts on this QA run only
        if(j==309)press('1');
        hold(1,(j>=47&&j<54)||(j>=197&&j<204)||(j>=318&&j<334));
        if(j==294||j==379)press(2);
        if(j>=258&&j<277)host.Input.move(1.5,2.);
        if(j>=375&&j<397)host.Input.move(-2.7,-.5);
        save(j==28?"37-HeavyApproach":j==52?"38-Launch":j==100?"39-Flight":
             j==159?"40-Slew":j==211?"41-Double":j==233?"42-Pilot":j==267?"43-TwoInAir":
             j==328?"44-Rockets":j==369?"45-ReturnWire":j==393?"46-Transfer":j==413?"47-Late":
             j==438?"48-HeavyReturn":j==303?"49-Zoom":j==261?"50-Split":j==282?"51-Sight":j==506?"52-Tracking":j==562?"53-Impact":"");
        int count=0;
        for(const auto& s:sim.ord.shots)if(!s.enemy&&s.weapon==air::Weapon::Wire){
            ++count;wires=std::max(wires,s.id);
            double x=0,y=0;
            const bool visible=host.Eye.project(s.pos,width,height,x,y);
            course<<number-1<<','<<sim.ord.time<<','<<s.id<<','<<(sim.selected()==air::Weapon::Wire)<<','
               <<s.pos.x<<','<<s.pos.y<<','<<s.pos.z<<','<<s.travel<<','<<s.age<<','<<s.speed<<','
               <<x<<','<<y<<','<<visible<<'\n';
            check(s.profile.tableFire&&std::abs(s.speed-100.)<.00001,"incorrect airborne weapon");
        }
        most=std::max(count,most);
        if(j>309&&sim.selected()!=air::Weapon::Wire&&count)stowed=true;
        if(j>362&&sim.selected()==air::Weapon::Wire&&count)returned=true;
        check(sim.alive()&&sim.ord.alerts.empty(),"unexpected threat during wire test");
    }
    check(wires>=2&&most==2&&stowed&&returned,"dual wire switching");
    }
    [input markAsFinished];[stereo markAsFinished];
    auto done=dispatch_semaphore_create(0);
    [movie finishWritingWithCompletionHandler:^{dispatch_semaphore_signal(done);}];
    check(!dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,20*NSEC_PER_SEC)),"movie timeout");
    [soundWriter finishWritingWithCompletionHandler:^{dispatch_semaphore_signal(done);}];
    check(!dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,20*NSEC_PER_SEC)),"audio timeout");
    errorIf(soundWriter.error);check(soundWriter.status==AVAssetWriterStatusCompleted,"audio error");
    CFRelease(fmt);
    errorIf(movie.error);check(movie.status==AVAssetWriterStatusCompleted,"video error");
    // Independent encoder queues avoid A/V interleave stalls in offline mode.
    auto* mix=[AVMutableComposition composition];
    auto track=[&](NSURL* url, AVMediaType kind){
        NSError* why=nil;
        auto* source=[AVURLAsset URLAssetWithURL:url options:@{AVURLAssetPreferPreciseDurationAndTimingKey:@YES}];
        auto* single=[source tracksWithMediaType:kind].firstObject;
        check(single!=nil,"empty track");
        auto* target=[mix addMutableTrackWithMediaType:kind preferredTrackID:kCMPersistentTrackID_Invalid];
        auto span=CMTimeMinimum(single.timeRange.duration,CMTimeMake(number,fps));
        check(std::abs(CMTimeGetSeconds(span)-double(number)/fps)<.025,"incomplete track");
        if(![target insertTimeRange:CMTimeRangeMake(single.timeRange.start,span) ofTrack:single atTime:kCMTimeZero error:&why])
            errorIf(why);
    };
    track(visualURL,AVMediaTypeVideo);track(soundURL,AVMediaTypeAudio);
    auto* exporter=[[AVAssetExportSession alloc] initWithAsset:mix presetName:AVAssetExportPresetPassthrough];
    exporter.outputFileType=AVFileTypeMPEG4;
    exporter.outputURL=[NSURL fileURLWithPath:NS(outfile.string())];
    exporter.shouldOptimizeForNetworkUse=YES;
    [exporter exportAsynchronouslyWithCompletionHandler:^{dispatch_semaphore_signal(done);}];
    check(!dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,60*NSEC_PER_SEC)),"mux timeout");
    errorIf(exporter.error);check(exporter.status==AVAssetExportSessionStatusCompleted,"mux error");
    std::cout<<"Saved "<<number<<" Metal frames to "<<outfile.string()<<"\n";
    return 0;
}
