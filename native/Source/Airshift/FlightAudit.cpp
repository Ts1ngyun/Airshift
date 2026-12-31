#include "FlightRun.h"
#include "Sim/ArcadeAudit.h"
#include "AirshiftGameMode.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformMemory.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"
#include "Slate/SceneViewport.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif
#include <iomanip>
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <dxgi1_4.h>
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"
#endif
#include "FlightAuditParity.inl"

namespace {
uint64 LocalGpuMemory(){
    uint64 Result=0;
#if PLATFORM_WINDOWS
    TRefCountPtr<IDXGIFactory1> Factory;
    if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(Factory.GetInitReference())))){
        for(uint32 I=0;I<16;++I){
            TRefCountPtr<IDXGIAdapter1> Card;
            if(FAILED(Factory->EnumAdapters1(I,Card.GetInitReference())))break;
            DXGI_ADAPTER_DESC1 Desc{};
            if(FAILED(Card->GetDesc1(&Desc))||Desc.VendorId!=0x10de)continue;
            TRefCountPtr<IDXGIAdapter3> Adapter;
            if(FAILED(Card->QueryInterface(IID_PPV_ARGS(Adapter.GetInitReference()))))continue;
            DXGI_QUERY_VIDEO_MEMORY_INFO Status{};
            if(SUCCEEDED(Adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&Status)))
                Result=FMath::Max(Result,uint64(Status.CurrentUsage));
        }
    }
#endif
    return Result;
}
int Number(const TCHAR* Arg,int Default,int Min,int Max){
    int V=Default;
    FParse::Value(FCommandLine::Get(),Arg,V);
    return FMath::Clamp(V,Min,Max);
}
bool Flag(const TCHAR* Name){return FParse::Param(FCommandLine::Get(),Name);}
bool StageName(const FString& Label){
    if(Label.IsEmpty()||Label.Len()>96)return false;
    for(TCHAR Ch:Label)if(!FChar::IsAlnum(Ch)&&Ch!=TEXT('_')&&Ch!=TEXT('-'))return false;
    return true;
}
}
bool FFlightAudit::Setup(){
    Smoke=Flag(TEXT("AirshiftSmoke"));
    Enabled=Smoke||Flag(TEXT("AirshiftTest"));
    if(!Enabled)return false;
    Start=FPlatformTime::Seconds();
    Scenario=TEXT("flight");
    FParse::Value(FCommandLine::Get(),TEXT("AirshiftScenario="),Scenario);
    FString Job;
    FParse::Value(FCommandLine::Get(),TEXT("AirshiftJob="),Job);
    if(!StageName(Job))Job=FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S"));
    if(!StageName(Scenario))Scenario=TEXT("flight");
    Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Jobs")/Job/TEXT("evidence"));
    if(IFileManager::Get().DirectoryExists(*Folder))Folder/=FGuid::NewGuid().ToString(EGuidFormats::Digits);
    IFileManager::Get().MakeDirectory(*Folder,true);
    Benchmark=Scenario==TEXT("bench");
    Inspect=Scenario==TEXT("mode")||Scenario==TEXT("model")||Scenario==TEXT("survey")||Scenario==TEXT("touchdown");
    Capture=Flag(TEXT("AirshiftCapture"));
    Photo=Flag(TEXT("AirshiftPhoto"));
    Instrumented=Scenario==TEXT("input");
    const bool Timing=Scenario==TEXT("cadence");
    Flow=Scenario==TEXT("plans")||Scenario==TEXT("flow")||Scenario==TEXT("handover")||Scenario==TEXT("display")||Scenario==TEXT("pad")||Timing;
    VariableRate=Timing&&Flag(TEXT("AirshiftJitter"));
    Probe=Flag(TEXT("AirshiftProbe"));
    Centered=Flag(TEXT("AirshiftCentered"));
    AA=Number(TEXT("AirshiftAA="),1,0,2);
    Blur=Flag(TEXT("AirshiftBlur"));
    Hz=Number(TEXT("AirshiftRate="),Timing?200:Benchmark?120:Capture?30:60,Timing?24:1,Timing?500:120);
    if(!Timing&&120%Hz!=0)Hz=60;
    if(Scenario==TEXT("display"))Hz=200;
    TicksPerFrame=120/Hz;
    Warm=Number(TEXT("AirshiftWarm="),Smoke?0:Benchmark?120:24,0,2400);
    End=Number(TEXT("AirshiftFrames="),Smoke?1:Benchmark?900:Capture?240:100,1,72000);
    FirstSample=Number(TEXT("AirshiftFirst="),0,0,End-1);
    Snap=Number(TEXT("AirshiftEvery="),Capture?1:0,0,3600);
    FString List;
    if(FParse::Value(FCommandLine::Get(),TEXT("AirshiftSnaps="),List)){
        TArray<FString> Parts;List.ParseIntoArray(Parts,TEXT("+"),true);
        for(auto& Part:Parts)Images.push_back(FCString::Atoi(*Part));
    }
    if(!Benchmark&&!Capture&&Images.empty())Images.push_back(End-1);
    const std::filesystem::path Path(*Folder);
    if(Timing){
        Cadence.open(Path/"cadence.csv");
        Cadence<<std::setprecision(17)<<"frame,hz,jitter,tick,tape,clock,alpha,bx,by,bz,px,py,pz,sx,sy,sz,camera_error_m,rotation_chord,aim_error_m,seat\n";
    }
    Csv.open(Path/"frames.csv");
    Csv<<std::setprecision(13)<<"frame,sim_s,x,y,z,agl,speed,rpm,thrust,heat,mode,blend,cool,cam_x,cam_y,cam_z,qw,qx,qy,qz,bw,bx,by,bz,ray_x,ray_y,ray_z,origin_x,origin_y,origin_z,vfov,hfov,w,h,off_x,off_y,ret_x,ret_y,screen_x,screen_y,error_px,iso_error_px,pilot,zoom,delta_ms,process_bytes,local_gpu_bytes,dispatch_to_tick_ms,dispatch_to_hud_ms,alerts,shots,hp,fired,hits,kills,pitch,yaw,roll,toggle,seat,look,boost,fire,gear,grounded,wheel_travel\n";
    Trace.open(Path/"ticks.csv");
    Trace<<std::setprecision(13)<<"tick,sim_s,mode,blend,cool,x,y,z,vx,vy,vz,qw,qx,qy,qz,rpm,thrust,heat,toggle,seat,boost,wire,stinger,alerts,first_weapon,stage,hp,flare,damage,shots,ord_event_bits\n";
    if(!Benchmark&&!Smoke){
        Audio.open(Path/"stereo-s16le-48000.pcm",std::ios::binary);
        Events.open(Path/"events.csv");
        Events<<std::setprecision(13)<<"tick,sim_s,kind,weapon,enemy,entity,source,target,owner,victim,amount,remaining,distance,x,y,z,alerts\n";
    }
    UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_TEST %s -> %s"),*Scenario,*Folder);
    return true;
}
void FFlightAudit::Configure(air::Options& O){
    const bool Practice=Flag(TEXT("AirshiftPractice"));
    if(Practice)air::hangar::firstFlight(O);
    O.readNotice=Scenario!=TEXT("notice")&&Scenario!=TEXT("flow");
    O.limit=Benchmark?Number(TEXT("AirshiftLimit="),0,0,200):0;
    O.vsync=Flag(TEXT("AirshiftSync"));
    O.quality=Number(TEXT("AirshiftQuality="),0,0,2);
    O.aircraft=Number(TEXT("AirshiftCraft="),0,0,3);
    O.course=Number(TEXT("AirshiftCourse="),Practice?2:0,0,air::Arcade::blockade);
    O.lesson=Number(TEXT("AirshiftLesson="),0,0,air::hangar::classes-1);
    O.hints=!Flag(TEXT("AirshiftNoHints"));
    O.primary[O.aircraft]=Number(TEXT("AirshiftPrimary="),O.primary[O.aircraft],0,1);
    O.secondary[O.aircraft]=Number(TEXT("AirshiftSecondary="),0,0,3);
    O.showTypes=Flag(TEXT("AirshiftShowTypes"))&&!Flag(TEXT("AirshiftHideTypes"));
    O.effects=!Flag(TEXT("AirshiftNoFX"));
    O.preset=Number(TEXT("AirshiftPreset="),0,0,air::presetCount-1);
    O.craft[O.aircraft].shake=Flag(TEXT("AirshiftShake"));
    O.craft[O.aircraft].fov=Number(TEXT("AirshiftFOV="),Practice?55:65,45,110);
    if(Scenario==TEXT("wire")||Scenario==TEXT("mixed")||Scenario==TEXT("at4")||Scenario==TEXT("stinger")){
        O.course=1;
        O.threats=Scenario==TEXT("wire")?64:Scenario==TEXT("at4")?32:Scenario==TEXT("stinger")?1:65;
    }
    if(Scenario==TEXT("swarm"))air::audit::challenge(O,air::Arcade::swarm);
    if(Scenario==TEXT("coast"))air::audit::challenge(O,air::Arcade::coast);
    if(Scenario==TEXT("blockade"))air::audit::challenge(O,air::Arcade::blockade);
    if(Scenario==TEXT("gun")||Scenario==TEXT("lesson")){O.course=4;if(Scenario==TEXT("gun"))O.lesson=4;}
    if(Scenario==TEXT("handover"))O.course=4;
    if(Scenario==TEXT("pad")||Scenario==TEXT("display"))O.padLayout=Number(TEXT("AirshiftLayout="),1,1,3);
    if(Scenario==TEXT("duel")){O.course=3;O.opponent=Number(TEXT("AirshiftOpponent="),0,0,2);}
    if(Scenario==TEXT("aa")){O.course=2;O.gunsAA=true;O.threats=0;O.accuracy=10;}
    if(Scenario==TEXT("road")){O.course=2;O.gunsRoad=true;O.threats=0;O.spawnHeight=115;}
    if(Practice&&(Scenario==TEXT("motion")||Scenario==TEXT("loop")||Scenario==TEXT("flight")||
       Scenario==TEXT("resize")||Scenario==TEXT("plans")||Scenario==TEXT("flow")))air::hangar::apply(O,0);
    O.normalize();
}
air::Command FFlightAudit::Script(FAirshiftRun& Run){
    const int T=int(Run.Game.ticks);
    const double Time=T/120.;
    auto Between=[&](double A,double B){return Time>=A&&Time<B;};
    air::Command C;
    auto& F=C.flight;
    if(Scenario==TEXT("swarm")||Scenario==TEXT("coast")||Scenario==TEXT("blockade"))
        return air::audit::trialInput(Run.Game);
    if(Scenario==TEXT("banks")){
        F.view=T==15;
    }else if(Scenario==TEXT("mode")){
        F.mode=T==45||T==67||T==105||T==221||T==292||T==372||T==400||T==415||T==509||T==560||T==703;
        F.boost=Between(0,.32)||Between(5.5,7.3);
        F.throttle=Between(.51,3.75)?.31:1.;
    }else if(Scenario==TEXT("motion")){
        // Only the aircraft moves. The pilot never asks for a lens change.
        F.boost=Between(1.,4.35);
        F.pitch=Between(.43,1.62)?.58:Between(1.82,3.32)?-.67:Between(3.6,4.18)?.52:0;
        F.roll=Between(4.5,5.72)?.85:Between(5.91,7.1)?-.85:0;
        F.yaw=Between(7.1,7.65)?.90:Between(7.65,8.28)?-.86:0;
        F.balance=Time>8.45;
        if(Flag(TEXT("AirshiftCabin")))F.view=T==2;
    }else if(Scenario==TEXT("flight")||Scenario==TEXT("resize")||Benchmark){
        F.roll=Between(.3,1.06)?.69:Between(2.48,3.6)?-.69:0;
        F.pitch=Between(1.06,1.75)?.58:Between(1.85,2.45)?-.64:0;
        F.view=T==139||T==373;
        F.zoom=Between(3.76,4.96);F.boost=Between(3.8,5.6);
        F.look=Between(5.55,6.35);
        F.dx=F.look?2.7:0;
        F.dy=F.look?-.68:0;
        F.balance=Time>6.42;
        if(Benchmark)C.fire=Between(4.,6.);
    }else if(Scenario==TEXT("loop")){
        F.pitch=Between(.5,7.4)?1:0;F.boost=Time<6.5;
        F.view=T==250||T==592;
        F.balance=Time>7.5;
    }else if(Scenario==TEXT("wire")||Scenario==TEXT("mixed")||Scenario==TEXT("at4")||Scenario==TEXT("stinger")){
        if(Flag(TEXT("AirshiftCabin")))F.view=T==3;
        C.flare=Flag(TEXT("AirshiftFlare"))&&T==835;
    }else if(Scenario==TEXT("cabin")||Scenario==TEXT("wirehit")||Scenario==TEXT("encounter"))
        F.view=T==2&&(Scenario==TEXT("cabin")||Flag(TEXT("AirshiftCabin")));
    else if(Scenario==TEXT("gun")||Scenario==TEXT("lesson"))C.demo=1;
    else if(Scenario==TEXT("map"))C.map=T>=2;
    else if(Scenario==TEXT("fire")){C.fire=Time>.33;F.view=T==255;C.select=!Flag(TEXT("AirshiftHoldGun"))&&Between(3.5,3.65)?2:0;}
    else if(Scenario==TEXT("hover")){F.mode=T==25;F.brake=Time>2.1;}
    else if(Scenario==TEXT("touchdown")){
        F.throttle=Time<9.5?(Run.Game.agl<4.?0.:-.065):1.;
        F.balance=true;
    }
    else if(Scenario==TEXT("crash"))F.pitch=Between(.3,2.3)?-1.:0;
    else if(Instrumented){
        C=Run.Pilot.sample(Run.Input,TicksPerFrame);
        if(InputTime>0&&CommandTime<0&&C.flight.view){
            CommandTime=FPlatformTime::ToSeconds64(FPlatformTime::Cycles64()-uint64(InputTime))*1000.;
        }
    }
    return C;
}
void FFlightAudit::Simulate(FAirshiftRun& Run){
    if(Complete)return;
    auto& G=Run.Game;
    if(Smoke){
        for(int N=0;N<1440&&!G.finished();++N)Run.ClockStep(Script(Run));
        UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_SMOKE ticks=%d hp=%.2f speed=%.3f agl=%.2f"),int(G.ticks),G.ord.hp,G.jet.vel.length(),G.agl);
        Close(Run);FPlatformMisc::RequestExitWithStatus(false,G.ticks==1440?0:4);return;
    }
    if(!Started){
#if WITH_EDITOR
        if(Ready==0){
            FAssetCompilingManager::Get().FinishAllCompilation();
            if(GShaderCompilingManager)GShaderCompilingManager->FinishAllCompilation();
        }
#endif
        if(Ready++<Warm){Run.Fraction=1;return;}
        Started=true;
#if !UE_BUILD_SHIPPING
        if(Scenario==TEXT("parity")&&!AirshiftAuditTrajectory(Run)){
            Run.Failure(TEXT("Flight comparison stream failed"));return;
        }
#endif
        if(Flag(TEXT("AirshiftAudioCheck"))&&Flag(TEXT("DeterministicAudio")))BeginReadback(Run);
        if(Scenario==TEXT("swarm")||Scenario==TEXT("coast")||Scenario==TEXT("blockade"))
        return air::audit::trialInput(Run.Game);
    if(Scenario==TEXT("banks")){
            const auto Bank=Number(TEXT("AirshiftBank="),60,-180,180);
            G.jet.reset(G.jet.pos,air::Quat::euler(0,0,Bank*air::rad),89.);
        }
        if(Scenario==TEXT("touchdown")){
            G.jet.reset({225.,217.,38.},air::Quat::euler(8.*air::rad,0,0),0.);
            G.jet.vertical=true;G.jet.mode=air::JetMode::Hover;G.jet.blend=1.;
            G.jet.vel={.82,.12,-1.6};G.agl=20.;
        }
        FirstFrame=FPlatformTime::Seconds();
        UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_SAMPLING %.3f s after program start"),FirstFrame-GStartTime);
    }
    if(Frame>=End){
        Close(Run);FPlatformMisc::RequestExitWithStatus(false,SilentLeaks?5:FlowErrors?6:0);return;
    }
    if(Flow){ExerciseUI(Run);return;}
    if(Scenario==TEXT("resize")&&(Frame==80||Frame==160||Frame==240)){
        auto* V=Run.Host->GetWorld()->GetGameViewport();
        if(V&&V->GetGameViewport()){
            const int NX=Frame==80?1680:Frame==160?1280:1920;
            const int NY=Frame==80?720:Frame==160?800:1080;
            V->GetGameViewport()->ResizeFrame(NX,NY,EWindowMode::Windowed);
            Run.RefreshViewport();
        }
    }
    CommandTime=-1;LastInputDispatch=0;
    if(Instrumented&&(Frame%8==1||Frame%8==2)){
        const bool Down=Frame%8==1;
        auto Event=FInputKeyEventArgs::CreateSimulated(EKeys::C,Down?IE_Pressed:IE_Released,Down?1.f:0.f);
        LastInputDispatch=FPlatformTime::Seconds();
        Event.EventTimestamp=FPlatformTime::Cycles64();
        Run.PC->InputKey(Event);
    }
    const int Count=Run.Clock.advance(1./Hz);
    if(Run.Page==EFlightPage::Fly)for(int K=0;K<Count&&!G.finished();++K){
        auto C=Script(Run);
        if(Scenario==TEXT("wirehit")||Scenario==TEXT("encounter")){
            // Fixed arcade range fixture. Only the launch request is supplied.
            // Guidance, collision, sounds, losses and visuals run normally.
            std::vector<air::ThreatRequest> Preset;
            if(G.ticks==100){
                const bool Contact=Scenario==TEXT("wirehit");
                Preset.push_back({7,G.jet.pos+air::Vec3{228.,Contact?0.:38.,0.},0,air::Unit::Infantry,.31});
                if(!Contact&&Flag(TEXT("AirshiftStinger")))
                    Preset.push_back({1,G.jet.pos+air::Vec3{330.,-97.,-35.},0,air::Unit::Infantry,1.51});
            }
            if(Flag(TEXT("AirshiftFlare"))&&G.ticks==309)C.flare=true;
            Run.ClockStep(C,&Preset);
        }else Run.ClockStep(C);
        const auto& J=G.jet;
        bool Wire=false,Stinger=false,Leaks=false,Damage=false;
        for(auto& S:G.ord.shots)if(S.enemy){
            if(S.weapon==air::Weapon::FootWire)Wire=true;
            if(S.weapon==air::Weapon::Stinger)Stinger=true;
        }
        for(auto& Alert:G.ord.alerts)Leaks=Leaks||Alert.weapon==air::Weapon::AT4||Alert.weapon==air::Weapon::FootWire;
        int Mask=0;
        for(const auto& Event:G.ord.events){
            Mask|=1<<int(Event.kind);
            if(Events.is_open())Events<<J.ticks<<','<<G.ord.time<<','<<int(Event.kind)<<','<<int(Event.weapon)<<','
                <<Event.enemy<<','<<Event.id<<','<<Event.source<<','<<Event.target<<','<<int(Event.owner)<<','
                <<int(Event.victim)<<','<<Event.amount<<','<<Event.remaining<<','<<Event.distance<<','
                <<Event.pos.x<<','<<Event.pos.y<<','<<Event.pos.z<<','<<G.ord.alerts.size()<<'\n';
            if(Event.kind==air::EventKind::Damage||Event.kind==air::EventKind::Death){
                Damage=true;
                if(Event.weapon==air::Weapon::FootWire&&Event.kind==air::EventKind::Damage)++WireHits;
            }
            if(Event.kind==air::EventKind::Evade&&Event.weapon==air::Weapon::AT4)Leaks=true;
        }
        if(Wire)++WireTicks;
        if(Wire&&Stinger)++MixedTicks;
        if(Leaks)++SilentLeaks;
        if(!G.ord.alerts.empty())++LiveAlerts;
        const auto& A=G.ord.alerts;
        Trace<<J.ticks<<','<<G.ord.time<<','<<int(J.mode)<<','<<J.blend<<','<<J.cool<<','
            <<J.pos.x<<','<<J.pos.y<<','<<J.pos.z<<','<<J.vel.x<<','<<J.vel.y<<','<<J.vel.z<<','
            <<J.rot.w<<','<<J.rot.x<<','<<J.rot.y<<','<<J.rot.z<<','<<J.rpm<<','<<J.thrust<<','<<J.heat<<','
            <<C.flight.mode<<','<<C.flight.view<<','<<C.flight.boost<<','<<Wire<<','<<Stinger<<','<<A.size()<<','
            <<(A.empty()?0:int(A.front().weapon))<<','<<(A.empty()?0:int(A.front().stage))<<','<<G.ord.hp<<','
            <<G.ord.flareLeft<<','<<Damage<<','<<G.ord.shots.size()<<','<<Mask<<'\n';
    }
    if(G.finished())Run.Page=EFlightPage::Debrief;
    Run.Input.consumed();
    Run.Fraction=Run.Clock.fraction;
    if(Scenario==TEXT("model")||Scenario==TEXT("notice"))Run.Fraction=1.;
}
void FFlightAudit::FinishFrame(FAirshiftRun& Run,AAirshiftHUD* Hud){
    if(!Started||Complete||Frame>=End||!Hud||!Run.PC)return;
    const double Now=FPlatformTime::Seconds();
    const double Elapsed=Last>0?(Now-Last)*1000.:0.;Last=Now;
    const auto& G=Run.Game;
    const auto& C=Run.Eye;
    const auto& J=G.jet;
    if(Cadence.is_open()){
        const auto Reference=G.displayCamera(Run.Clock.fraction,Run.ViewHeight,Run.ViewWidth);
        const auto& B=C.bodyPos;
        const auto P=G.camera(0.).bodyPos;
        const auto& S=J.pos;
        Cadence<<Frame<<','<<Hz<<','<<VariableRate<<','<<G.ticks<<','<<Run.Record.data.size()<<','
               <<Run.Clock.fraction<<','<<Run.Fraction<<','<<B.x<<','<<B.y<<','<<B.z<<','
               <<P.x<<','<<P.y<<','<<P.z<<','<<S.x<<','<<S.y<<','<<S.z<<','
               <<(C.pos-Reference.pos).length()<<','<<(C.rot.forward()-Reference.rot.forward()).length()+
                   (C.rot.up()-Reference.rot.up()).length()<<','<<(C.aimOrigin-Reference.aimOrigin).length()<<','<<C.pilot<<'\n';
    }
    const double W=Run.ViewWidth,H=Run.ViewHeight;
    const auto Mark=C.aimOrigin+C.aimDir*300;
    double X=-1,Y=-1;
    FVector2D Screen(-1,-1);
    double Diff=-1,Isotropic=-1;
    const auto Project=[&](air::Vec3 P,FVector2D& V){
        return Run.PC->ProjectWorldLocationToScreen(FlightPosition(P),V,true);
    };
    if(!Inspect&&!Run.Preview()&&C.project(Mark,W,H,X,Y)&&Project(Mark,Screen)){
        Diff=std::hypot(X-Screen.X,Y-Screen.Y);
        MaxReprojection=std::max(MaxReprojection,Diff);
        ++Cases;
        if(C.pilot&&!C.rear&&!J.observing()&&J.pilot&&!Centered){
            ++PilotSamples;
            for(double Range:{25.,300.,1000.}){
                FVector2D At;
                const bool Visible=Project(C.aimOrigin+C.aimDir*Range,At);
                const double Miss=Visible?std::hypot(At.X-.5*W,At.Y-.5*H):W+H;
                PilotMaxPixels=std::max(PilotMaxPixels,Miss);
            }
        }
    }
    FVector2D Zero,Right,Up;
    const auto CenterProbe=C.pos+C.rot.forward()*180.;
    if(Project(CenterProbe,Zero)&&Project(CenterProbe+C.rot.up()*20.,Up)&&Project(CenterProbe+C.rot.right()*20.,Right)){
        Isotropic=std::abs((Up-Zero).Size()-(Right-Zero).Size());
        MaxBodyAngle=std::max(MaxBodyAngle,Isotropic);
    }
    if(!Frame||Frame%30==0||Frame==End-1)Dedicated=LocalGpuMemory();
    const auto Mem=FPlatformMemory::GetStats();
    const auto& F=G.last.flight;
    const double InputHud=CommandTime>=0?(Now-LastInputDispatch)*1000.:-1;
    Csv<<Frame<<','<<G.ord.time<<','<<J.pos.x<<','<<J.pos.y<<','<<J.pos.z<<','<<G.agl<<','<<J.vel.length()<<','
       <<J.rpm<<','<<J.thrust<<','<<J.heat<<','<<int(J.mode)<<','<<J.blend<<','<<J.cool<<','
       <<C.pos.x<<','<<C.pos.y<<','<<C.pos.z<<','<<C.rot.w<<','<<C.rot.x<<','<<C.rot.y<<','<<C.rot.z<<','
       <<C.bodyRot.w<<','<<C.bodyRot.x<<','<<C.bodyRot.y<<','<<C.bodyRot.z<<','
       <<C.aimDir.x<<','<<C.aimDir.y<<','<<C.aimDir.z<<','<<C.aimOrigin.x<<','<<C.aimOrigin.y<<','<<C.aimOrigin.z<<','
       <<C.vfov<<','<<C.hfov(W/H)<<','<<W<<','<<H<<','<<C.offsetX<<','<<C.offsetY<<','<<X<<','<<Y<<','
       <<Screen.X<<','<<Screen.Y<<','<<Diff<<','<<Isotropic<<','<<C.pilot<<','<<C.zoom<<','<<Elapsed<<','
       <<Mem.UsedPhysical<<','<<Dedicated<<','<<CommandTime<<','<<InputHud<<','<<G.ord.alerts.size()<<','<<G.ord.shots.size()<<','
       <<G.ord.hp<<','<<G.ord.fired<<','<<G.ord.hits<<','<<G.ord.kills<<','<<F.pitch<<','<<F.yaw<<','<<F.roll<<','
       <<F.mode<<','<<F.view<<','<<F.look<<','<<F.boost<<','<<G.last.fire<<','
       <<G.gear<<','<<G.grounded<<','<<G.rollMetres<<'\n';
    if((Snap>0&&Frame>=FirstSample&&(Frame-FirstSample)%Snap==0)||
       std::find(Images.begin(),Images.end(),Frame)!=Images.end()){
        const FString Name=Folder/FString::Printf(TEXT("f%05d.png"),Frame);
        FScreenshotRequest::RequestScreenshot(Name,false,false);
        ++ShotCount;
    }
    if(!(Frame%90)) {Csv.flush();Trace.flush();}
    ++Frame;
}
void FFlightAudit::Close(FAirshiftRun& Run){
    if(Complete)return;
    Complete=true;
    if(Readback)EndReadback(Run);
    if(Flow)UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_UI checks=%d errors=%d"),FlowChecks,FlowErrors);
    Csv.close();Trace.close();if(Audio.is_open())Audio.close();
    if(Cadence.is_open())Cadence.close();
    if(Events.is_open())Events.close();
    const auto& G=Run.Game;
    const FString Result=FString::Printf(TEXT("{\"scenario\":\"%s\",\"render_frames\":%d,\"rate\":%d,\"captures_requested\":%d,\"ui_checks\":%d,\"ui_errors\":%d,\"ticks\":%d,\"wire_ticks\":%d,\"mixed_ticks\":%d,\"alert_ticks\":%d,\"silent_leaks\":%d,\"wire_damage\":%d,\"projected\":%d,\"max_delta_px\":%.8f,\"isotropy_px\":%.8f,\"pilot_frames\":%d,\"pilot_center_px\":%.8f,\"first_sample_s\":%.5f,\"hp\":%.3f,\"kills\":%d,\"hits\":%d,\"flight_mps\":%.5f,\"challenge\":%d,\"launches\":%d,\"gun_shots\":%d,\"gates\":%d,\"active_alerts\":%d,\"flare_left\":%.4f}"),
        *Scenario,Frame,Hz,ShotCount,FlowChecks,FlowErrors,int(G.ticks),WireTicks,MixedTicks,LiveAlerts,SilentLeaks,WireHits,Cases,MaxReprojection,
        MaxBodyAngle,PilotSamples,PilotMaxPixels,FirstFrame>0?FirstFrame-GStartTime:0.,G.ord.hp,G.ord.kills,G.ord.hits,G.jet.vel.length(),
        G.arcade.mode,G.arcade.launched,G.arcade.gunShots,G.arcade.cleared,int(G.ord.alerts.size()),G.ord.flareLeft);
    FFileHelper::SaveStringToFile(Result,*(Folder/TEXT("result.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_RESULT %s"),*Result);
}
