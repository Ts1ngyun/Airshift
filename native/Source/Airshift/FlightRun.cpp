#include "FlightRun.h"
#include "AirshiftGameMode.h"
#include "Components/AudioComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Sound/SoundWaveProcedural.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"

namespace {
using PageId=EFlightPage;
void SetNumber(const TCHAR* Name,int32 Value){
    if(auto* CV=IConsoleManager::Get().FindConsoleVariable(Name))CV->Set(Value,ECVF_SetByCode);
}
}
void FAirshiftRun::Begin(AAirshiftPawn* Pawn){
    Host=Pawn;
    Audit.Setup();
    PC=Cast<AAirshiftPilot>(Host->GetController());
    if(!PC)PC=Cast<AAirshiftPilot>(Host->GetWorld()->GetFirstPlayerController());
    if(!PC){Failure(TEXT("Airshift player controller was not created."));return;}
    const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()/TEXT("Flight"));
    Home=std::filesystem::path(*FPaths::ConvertRelativePathToFull(Audit.Enabled?
        Audit.Folder:FPaths::ProjectSavedDir()/TEXT("Pilot")));
    std::error_code Ec;
    std::filesystem::create_directories(Home,Ec);
    Profile=Home/"settings.cfg";
    const std::filesystem::path Root(*Dir);
    std::string Error;
    if(!Pilot.load(Root,Profile)){Failure(TEXT("Missing or invalid Flight/keys.dat or Flight/profile.dat"));return;}
    if(!Game.load(Root,Error)){Failure(FlightString(Error));return;}
    if(Audit.Enabled)Audit.Configure(Pilot.opt);
    else if(!Pilot.opt.readNotice)air::hangar::firstFlight(Pilot.opt);
    StartRound();
    MirrorSettings();RefreshViewport();
    if(!Audit.Smoke){
        if(!World.Initialize(Host,Game,Dir,Fault)){Failure(Fault);return;}
        ConfigureAudio();
    }
    Initialized=true;
    PC->SetViewTarget(Host);
    if(!Pilot.opt.readNotice)Change(PageId::Notice);
    else if(!Audit.Enabled||Audit.Scenario==TEXT("hangar"))OpenHangar();
    else Change(PageId::Fly);
    if(Audit.Scenario==TEXT("menu"))Change(PageId::Settings);
    if(Audit.Scenario==TEXT("guide"))Change(PageId::Guide);
    Eye=Game.displayCamera(Fraction,ViewHeight,ViewWidth);
    if(Preview())ShowAircraft(false);
    if(!Audit.Smoke)World.Draw(Game,Eye,Fraction,Preview());
    Audit.SceneReady=FPlatformTime::Seconds()-GStartTime;
    UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_READY %s %dx%d actors=%d sections=%d d3d=%d ready_s=%.4f scene_s=%.4f"),
        *FlightString(air::frameName(Game.opt.aircraft)),ViewWidth,ViewHeight,int(Game.traffic.targets.size()),
        World.NumSections,int(!Audit.Smoke),Audit.SceneReady,Audit.Enabled?FPlatformTime::Seconds()-Audit.Start:0.);
}
void FAirshiftRun::RefreshViewport(){
    if(!PC)return;
    int32 W=0,H=0;
    PC->GetViewportSize(W,H);
    if(W>100&&H>100){ViewWidth=W;ViewHeight=H;}
}
void FAirshiftRun::MirrorSettings(){
    auto& O=Pilot.opt;
    SetNumber(TEXT("r.VSync"),O.vsync?1:0);
    SetNumber(TEXT("t.MaxFPS"),O.limit);
    SetNumber(TEXT("r.ScreenPercentage"),100);
    SetNumber(TEXT("r.DynamicRes.OperationMode"),0);
    const int AntiAlias=Audit.Enabled&&!Audit.Flow?Audit.AA:int(Pilot.fxaa);
    SetNumber(TEXT("r.AntiAliasingMethod"),AntiAlias);
    SetNumber(TEXT("r.FXAA.Quality"),O.quality<=1?4:5); // Share the existing medium filter on low to preserve thin edges.
    SetNumber(TEXT("r.MaxAnisotropy"),4<<O.quality);
    SetNumber(TEXT("r.MotionBlurQuality"),Audit.Blur?3:0);
    SetNumber(TEXT("r.SceneColorFringeQuality"),0);
    if(Audit.Enabled)UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_VIDEO quality=%d cap=%d sync=%d aa=%d blur=%d calibration=%d"),
        O.quality,O.limit,int(O.vsync),AntiAlias,int(Audit.Blur),int(Audit.Probe));
}
void FAirshiftRun::ConfigureAudio(){
    if(FParse::Param(FCommandLine::Get(),TEXT("nosound")))return;
    if(!Mixer){
        Mixer=NewObject<UAudioComponent>(Host);
        Host->AddInstanceComponent(Mixer);
        Mixer->bAutoActivate=false;
        Mixer->bAllowSpatialization=false;
        Mixer->bIsUISound=true;
        Mixer->RegisterComponent();
    }else{
        // ResetAudio is asynchronous and would zero the queued-byte counter
        // after we submit a new batch. Detach the stopped wave instead.
        Mixer->Stop();
        Mixer->SetSound(nullptr);
        Host->Resources.Remove(Stream);
    }
    Stream=NewObject<USoundWaveProcedural>(Host);
    Host->Resources.Add(Stream);
    Stream->SetSampleRate(air::FlightAudio::sampleRate);
    Stream->NumChannels=2;
    Stream->Duration=INDEFINITELY_LOOPING_DURATION;
    Stream->bLooping=false;
    Stream->SoundGroup=SOUNDGROUP_Effects;
    Mixer->SetSound(Stream);
}
void FAirshiftRun::SaveProfile(){
    if((!Audit.Enabled||Audit.Flow)&&!Pilot.save(Profile))Toast(TEXT("未能保存本地设置"));
}
bool FAirshiftRun::SaveTape(bool Manual){
    if((Audit.Enabled&&!Audit.Flow)||Playing||Record.data.size()<2||(!Manual&&ReplayingSaved))return false;
    const bool Result=Record.save(Home/(Manual?"manual.flight":"last.flight"));
    if(Result&&!Manual)ReplayingSaved=true;
    return Result;
}
void FAirshiftRun::End(){
    if(!Audit.Enabled&&Initialized){SaveTape();SaveProfile();}
    if(Audit.Enabled)Audit.Close(*this);
    if(Mixer)Mixer->Stop();
    Initialized=false;
}
bool FAirshiftRun::CommitDraft(){
    Draft.opt.normalize();
    Menu.saveFailed=(!Audit.Enabled||Audit.Flow)&&!Draft.save(Profile);
    if(Menu.saveFailed)return false;
    Pilot=Draft;
    MirrorSettings();
    return true;
}
void FAirshiftRun::OpenHangar(){
    const bool Editing=Page==PageId::Settings;
    if(Editing){
        air::hangar::open(Draft.opt);
        if(!CommitDraft())return;
    }
    if(Initialized)SaveTape();
    air::hangar::open(Pilot.opt);
    Book.read(Home/"challenge.scores");
    if(air::Arcade::supported(Pilot.opt.course))ChallengePage=Pilot.opt.course;
    auto preview=Pilot.opt;
    // A low course spawn would put the orbit inside a hill in the hangar.
    preview.course=2;preview.startRange=0;preview.spawnHeight=0;
    Game.reset(preview);
    ClearDirector();Clock={};Fraction=1.;Record={};Playback={};Playing=false;
    Demonstrate=false;ObserverSeat=0;ReplayingSaved=true;
    MessageUntil=0.;
    if(!Editing)SaveProfile();
    Change(PageId::Hangar);
}
void FAirshiftRun::Pick(air::hangar::Pick Which,int Value){
    if(Page!=PageId::Hangar)return;
#ifdef AIRSHIFT_MAC_PLAYER
    if(Which==air::hangar::Pick::SwarmMap&&Value==2&&!Installed[2]){RequestZip=true;return;}
    if(Which==air::hangar::Pick::DropMap&&Value==1&&!Installed[1]){RequestZip=true;return;}
#endif
    const int prior=Pilot.opt.aircraft;
    air::hangar::change(Pilot.opt,Which,Value);
    SelectionAt=UISeconds;
    if(air::Arcade::supported(Pilot.opt.course))ChallengePage=Pilot.opt.course;
    if(prior!=Pilot.opt.aircraft||Which==air::hangar::Pick::Aircraft){
        auto preview=Pilot.opt;preview.course=2;preview.startRange=0;preview.spawnHeight=0;
        Game.reset(preview);
    }
}
void FAirshiftRun::StartRound(bool Show,bool Agreed){
    if(Initialized&&Pilot.opt.course==4&&!Pilot.skipLessonNotice&&!Agreed){
        LessonPreview=Show;HideLessonNotice=false;
        Change(PageId::LessonNotice);return;
    }
    ObserverSeat=0;
    Book.failed=Book.improved=false;Book.previous=0;
    if(Initialized)SaveTape();
    auto Map=PersonalMap;
#ifdef AIRSHIFT_MAC_PLAYER
    if(Pilot.opt.mappedSwarm()){
        Map=swarmField();
        if(!Map||air::detailSet(*Map)!="SpaceCenter"){
            if(Page==PageId::Hangar)RequestZip=true;
            Toast(TEXT("请导入航天基地地图包，或改选霜湾阵地"));return;
        }
    }
    if(Pilot.opt.course==air::Training::delivery&&Pilot.opt.training.iceland){
        Map=dropField();
        if(!Map){if(Page==PageId::Hangar)RequestZip=true;Toast(TEXT("请导入攀升地图包，或改选自制图"));return;}
    }
#endif
    auto Round=Pilot.opt;
    if(Round.course==3){Round.encounter=Encounter;Encounter=(Encounter+1)&65535;}
    ClearDirector();
    Game.reset(Round,Map);
    Record={};Record.start=Game.opt;Record.mapKey=Game.terrain.identity();
    Playing=false;PlayingTick=0;PlayingEdit=0;Playback={};
    ReplayingSaved=false;
    Clock={};Fraction=1;Demonstrate=Show&&Game.inLesson();
    Eye=Game.displayCamera(Fraction,ViewHeight,ViewWidth);
    if(Initialized)Change(PageId::Fly);
}
void FAirshiftRun::PlayTape(bool Manual){
    if(!Playing&&!Manual)SaveTape();
    LoadFilm(Home/(Manual?"manual.flight":"last.flight"),Manual,false);
}
void FAirshiftRun::LoadFilm(const std::filesystem::path& File,bool Manual,bool Observe){
    air::Tape Temp;
    std::error_code Error;
    if(!std::filesystem::is_regular_file(File,Error)||Error){
        Toast(Manual?TEXT("暂无手动存档    F6 保存"):TEXT("没有找到回放，先完成一局或打开 .flight 文件"));return;
    }
    if(!Temp.load(File)){
        Toast(TEXT("无法读取 .flight 文件，请检查版本或文件是否完整"));return;
    }
    auto Map=Temp.mapKey?PersonalMap:nullptr;
#ifdef AIRSHIFT_MAC_PLAYER
    if(Temp.mapKey&&Temp.start.mappedSwarm())Map=swarmField();
    if(Temp.mapKey&&Temp.start.course==air::Training::delivery&&Temp.start.training.iceland)Map=dropField();
#endif
    if(Temp.mapKey&&(!Map||air::mapIdentity(*Map)!=Temp.mapKey)){
        Toast(TEXT("回放需要录制时的地图和部署，请在地图工坊启用原方案"));return;
    }
    ClearDirector();
    Playback=std::move(Temp);ManualPlayback=Manual;ReplayMap=Map;
    StartFilm(Observe);
}
void FAirshiftRun::ClearDirector(){
    Observing=Still=Clean=Seeking=false;SeekTo=0;Director.reset();
    ReplayMap.reset();Marks.clear();
}
void FAirshiftRun::StartFilm(bool Observe){
    PlayingTick=PlayingEdit=0;Playing=true;ObserverSeat=0;
    Observing=Still=Clean=Seeking=false;SeekTo=0;Director.reset();Marks.clear();
    Game.reset(Playback.start,ReplayMap);
    Demonstrate=false;Clock={};Fraction=1.;
    Change(PageId::Fly);
    Eye=CurrentView();
    if(Observe&&CanObserve())SetView(1);
    else if(CanObserve())Toast(TEXT("O   观察者     ·     F4   对手跟拍     ·     F5   结束回放"));
    else Toast(ManualPlayback?TEXT("正在回放手动存档    F5 结束"):TEXT("正在回放训练    F5 结束"));
}
air::Camera FAirshiftRun::CurrentView()const{
    if(Observing&&CanObserve())return Director.camera(Game,Fraction,Aspect());
    return Game.displayCamera(Fraction,ViewHeight,ViewWidth,(Playing||Demonstrate)?ObserverSeat:0);
}
void FAirshiftRun::SetView(int Shot){
    if(!CanObserve())return;
    const auto Prior=CurrentView();
    Observing=Shot>0;
    ObserverSeat=0;MessageUntil=0.;
    if(Observing){
        Director.select(air::ReplayDirector::Mode(std::clamp(Shot,1,4)-1),Game,Prior,Fraction,Aspect());
    }else{
        Still=Clean=false;
        Toast(TEXT("原始视角    ·    O  切换观察者"));
    }
}
void FAirshiftRun::ApplyFilmEdits(){
    while(PlayingEdit<Playback.edits.size()&&Playback.edits[PlayingEdit].tick==PlayingTick)
        Game.configure(Playback.edits[PlayingEdit++].settings);
}
void FAirshiftRun::IndexFrame(){
    // 40 seconds of recent keyframes. Each is a private snapshot of
    // simulation state, including the random streams and mid-tape edits.
    if(!CanObserve()||!PlayingTick||PlayingTick%600||Game.finished())return;
    if(!Marks.empty()&&Marks.back().tick>=PlayingTick)return;
    if(Marks.size()>=8)Marks.pop_front();
    Marks.push_back({PlayingTick,PlayingEdit,std::make_shared<air::RangeSession>(Game)});
}
void FAirshiftRun::SkipFilm(int Offset){
    if(!CanObserve()||Playback.data.empty())return;
    const int Prior=int(Seeking?SeekTo:PlayingTick);
    SeekTo=size_t(std::clamp(Prior+Offset,0,int(Playback.data.size())));
    if(SeekTo<PlayingTick){
        // Recent jumps are bounded to five seconds of resimulation. Older
        // seeks rebuild in chunks so window events are never blocked.
        const auto It=std::find_if(Marks.rbegin(),Marks.rend(),[&](const auto& M){return M.tick<=SeekTo;});
        if(It!=Marks.rend()){Game=*It->state;PlayingTick=It->tick;PlayingEdit=It->edit;}
        else{Game.reset(Playback.start,ReplayMap);PlayingTick=PlayingEdit=0;}
    }
    Seeking=PlayingTick!=SeekTo;
    Still=true;Clock={};Fraction=1.;
#ifdef AIRSHIFT_METAL_CANVAS
    if(flush)flush();
#else
    if(Stream&&Mixer)ConfigureAudio();
#endif
}
bool FAirshiftRun::FilmControls(double Seconds){
    if(!CanObserve())return false;
    if(Observing){
        const auto Axis=[&](int A,int B){return double(Input.active(A))-double(Input.active(B));};
        Director.move(Game,Fraction,Aspect(),air::clamp(Seconds,0.,.1),Input.dx,Input.dy,Input.wheel,
                      Axis('W','S'),Axis('D','A'),Axis('E','Q'),Input.active(16)||Input.active(160)||Input.active(161));
    }
    if(Seeking){
        size_t Budget=240;
        while(PlayingTick<SeekTo&&Budget&&!Game.finished()){
            ApplyFilmEdits();Game.step(Playback.data[PlayingTick++]);IndexFrame();--Budget;
        }
        Seeking=PlayingTick<SeekTo&&!Game.finished();
        Fraction=1.;Input.consumed();return true;
    }
    if(Still){Fraction=1.;Input.consumed();return true;}
    return false;
}
void FAirshiftRun::Failure(const FString& Error){
    UE_LOG(LogTemp,Error,TEXT("AIRSHIFT_FAILURE %s"),*Error);
    Fault=Error;
    Page=PageId::Error;
    if(Audit.Enabled)FPlatformMisc::RequestExitWithStatus(false,3);
}
void FAirshiftRun::Toast(const FString& S){Message=S;MessageUntil=UISeconds+2.5;}
void FAirshiftRun::Exit(){
    if(!Audit.Enabled){SaveTape();SaveProfile();}
    UKismetSystemLibrary::QuitGame(Host,PC,EQuitPreference::Quit,false);
}
void FAirshiftRun::Change(PageId Dest){
    if(Dest==PageId::Settings&&Page!=PageId::Exit&&Page!=PageId::Guide){
        MenuFrom=Page;Draft=Pilot;Menu.saveFailed=false;
        Menu.probeAlternate=(Pilot.opt.aircraft==0&&Game.jet.vertical)||(Pilot.opt.aircraft==3&&!Game.jet.vertical);
        Menu.row=0;Menu.capturing=false;Menu.confirm=0;Menu.notice.clear();FirstRow=0;
    }
    if(Dest==PageId::Guide||Dest==PageId::Exit)Back=Page;
    SliderRow=-1;Showroom.held=false;
    ChangedAt=UISeconds;
    Page=Dest;
    if(Stream&&Mixer&&(Mixer->IsPlaying()||Stream->GetAvailableAudioByteCount()!=0))ConfigureAudio();
    Input={};Pilot.detachPad();Hot.Reset();
    if(!PC||Audit.Enabled)return;
    const bool Pointer=Page!=PageId::Fly;
    PC->SetShowMouseCursor(Pointer);
    if(Pointer){
        FInputModeGameAndUI Cursor;
        Cursor.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock).SetHideCursorDuringCapture(false);
        if(auto* V=Host->GetWorld()->GetGameViewport();V&&V->GetGameViewportWidget().IsValid())
            Cursor.SetWidgetToFocus(V->GetGameViewportWidget());
        PC->SetInputMode(Cursor);
    }else{
        FInputModeGameOnly Captured;
        Captured.SetConsumeCaptureMouseDown(false);
        PC->SetInputMode(Captured);
    }
}
void FAirshiftRun::ApplyMenu(bool Restart){
    Draft.opt.normalize();
    const bool New=Restart||air::requiresRestart(Pilot.opt,Draft.opt)||Playing||Game.finished();
    if(!Restart&&MenuFrom==PageId::Hangar){OpenHangar();return;}
    if(!CommitDraft())return;
    if(New){StartRound();return;}
    Game.configure(Pilot.opt);
    if(Record.data.empty())Record.start=Game.opt;
    else if(!Record.edits.empty()&&Record.edits.back().tick==Record.data.size())Record.edits.back().settings=Game.opt;
    else Record.edits.push_back({Record.data.size(),Game.opt});
    Change(PageId::Fly);
    Toast(TEXT("设置已保存"));
}
void FAirshiftRun::PlanClick(EPlanClick Action,int Row){
    using Op=EPlanClick;
    if(Page!=PageId::Settings||Menu.tab!=air::Settings::plansPage||Menu.naming)return;
    const bool Confirmed=Action==Op::Yes;
    if(Menu.confirm){
        if(Action==Op::No){Menu.confirm=0;return;}
        if(!Confirmed)return;
        Action=static_cast<Op>(Menu.confirm);Menu.confirm=0;
    }else if(Confirmed||Action==Op::No)return;
    Menu.notice.clear();
    if(Action==Op::Shelf){
        Menu.planGroup=std::clamp(Row,0,2);
        Menu.planSlot=std::max(0,Draft.activePlan(Menu.group()));
        return;
    }
    if(Row>=0)Menu.planSlot=std::clamp(Row,0,air::planCount-1);
    const int Picked=Menu.planSlot;
    const auto Group=Menu.group();
    const auto& Slot=Draft.plan(Group,Picked);
    if(Action==Op::Card)return;
    if(Action==Op::Apply){
        if(!Slot.ready()){Menu.notice="空位可保存当前参数";return;}
        Menu.notice=Draft.usePlan(Group,Picked)?"已套用，按 Esc 保存设置":"该方案无法读取";
        return;
    }
    if((Action==Op::Restore||Action==Op::Rename)&&!Slot.ready())return;
    if(!Confirmed&&Slot.ready()&&(Action==Op::Restore||Action==Op::Store)){
        Menu.confirm=int(Action);return;
    }
    if(Action==Op::Restore){
        if(!Draft.resetPlan(Group,Picked))Menu.notice="有同名方案，请先更改名称";
        else Menu.notice=Draft.plan(Group,Picked).ready()?"已恢复原始方案，点套用后启用":"已清空，当前设置不变";
        return;
    }
    if(Action!=Op::Store&&Action!=Op::Rename)return;
    std::string Title=Slot.name;
    if(!Slot.ready()||Action==Op::Rename){
        Menu.naming=true;
        const auto Answer=RequestPlanName(Title.empty()?"方案 "+std::to_string(Picked+1):Title);
        Menu.naming=false;
        Input={};
        if(!Answer)return;
        Title=*Answer;
    }
    const bool Ok=Action==Op::Rename?Draft.renamePlan(Group,Picked,Title):Draft.storePlan(Group,Picked,Title);
    Menu.notice=Ok?(Action==Op::Rename?"已改名，按 Esc 保存设置":"已存入方案，按 Esc 保存设置"):
                   "请使用 1 到 12 个字符，名称不可重复";
}
void FAirshiftRun::Activate(EHot Action,int Arg,int Row){
    if(Page==PageId::Settings&&(Menu.naming||(Menu.confirm&&Action!=EHot::Plan)))return;
    switch(Action){
        case EHot::ProbeCounts:
            Menu.probeCounts=Menu.probeCounts==120?360:Menu.probeCounts==360?60:120;break;
        case EHot::ProbeMode:
            Menu.probeAlternate=!Menu.probeAlternate;break;
        case EHot::Plan:PlanClick(static_cast<EPlanClick>(Arg),Row);break;
        case EHot::Livery:
#ifdef AIRSHIFT_MAC_PLAYER
            if(Page==PageId::Hangar)RequestLivery=true;
#endif
            break;
        case EHot::MapQuality:
#ifdef AIRSHIFT_MAC_PLAYER
            if(Page==PageId::Hangar&&Arg>=0&&Arg<=2&&Arg!=Pilot.opt.quality){
                Game.opt.quality=Pilot.opt.quality=Arg;
                Showroom.held=false;SaveProfile();
            }
#endif
            break;
        case EHot::ImportMap:
#ifdef AIRSHIFT_MAC_PLAYER
            if(Page==PageId::Hangar)RequestZip=true;
#endif
            break;
        case EHot::SelectMap:
#ifdef AIRSHIFT_MAC_PLAYER
            if(Page==PageId::Hangar&&Pilot.opt.course==2&&Arg>=0&&Arg<=4&&Arg!=MapSlot){
                if(Arg>=1&&Arg<=2&&!Installed[Arg])RequestZip=true;
                else RequestPreset=Arg;
            }
#endif
            break;
        case EHot::MapLab:
#ifdef AIRSHIFT_MAC_PLAYER
            if(Page==PageId::Hangar)RequestMap=true;
#endif
            break;
        case EHot::EndPractice:
            if(Page==PageId::Pause&&Game.drill.aa()&&!Playing){
                SaveTape();Change(PageId::Debrief);
            }
            break;
        case EHot::Hangar:OpenHangar();break;
        case EHot::Choose:Pick(static_cast<air::hangar::Pick>(Arg),Row);break;
        case EHot::Launch:if(Page==PageId::Hangar){SaveProfile();StartRound(Arg!=0);}break;
        case EHot::SuppressLesson:
            if(Page==PageId::LessonNotice)HideLessonNotice=!HideLessonNotice;
            break;
        case EHot::Resume:
            if(Page==PageId::LessonNotice){
                if(HideLessonNotice){Pilot.skipLessonNotice=true;SaveProfile();}
                StartRound(LessonPreview,true);
            }else if(Page==PageId::Notice){
                Pilot.opt.readNotice=true;
                OpenHangar();
            }else if(Page==PageId::Settings)ApplyMenu(false);
            else if(Page==PageId::Guide)Change(Back);
            else if(Page==PageId::Debrief||Page==PageId::ReplayDone)StartRound();
            else Change(PageId::Fly);
            break;
        case EHot::Cancel:
            if(Page==PageId::LessonNotice)OpenHangar();
            else if(Page==PageId::Exit||Page==PageId::Guide)Change(Back);
            else if(Page==PageId::Settings)Change(MenuFrom);
            else Change(PageId::Fly);
            break;
        case EHot::Exit:if(Page==PageId::Exit||Page==PageId::Error||Page==PageId::Notice)Exit();else Change(PageId::Exit);break;
        case EHot::Restart:if(Page==PageId::Settings)ApplyMenu(true);else StartRound();break;
        case EHot::Help:Change(PageId::Guide);break;
        case EHot::OpenFilm:
            if(Page==PageId::Hangar)RequestFilm=true;
            break;
        case EHot::Observe:
            if(Playing&&CanObserve()){
                if(Page==PageId::ReplayDone)StartFilm(true);
                else{Change(PageId::Fly);SetView(1);}
            }else if(!Playing){
                if(Page!=PageId::Hangar){
                    if(Record.data.size()<2){Toast(TEXT("本局还没有足够的回放记录"));return;}
                    if(!ReplayingSaved&&!SaveTape()){Toast(TEXT("未能保存本局，已保留当前进度"));return;}
                }
                LoadFilm(Home/"last.flight",false,true);
            }
            break;
        case EHot::Replay:
            if(Playing&&Page!=PageId::ReplayDone)StartRound();
            else{
                if(Playing)StartFilm(Observing);else PlayTape(false);
                if(Playing&&Game.arcade.active()&&Arg==2){ObserverSeat=2;MessageUntil=0.;}
            }
            break;
        case EHot::Lesson:
            if(!Playing&&Game.inLesson()){
                if(!Arg)StartRound(!Demonstrate,true);
                else{Pilot.opt.lesson=(Pilot.opt.lesson+1)%air::hangar::classCount(Pilot.opt.aircraft);SaveProfile();StartRound();}
            }
            break;
        case EHot::Tab:
            if(Page!=PageId::Settings)Change(PageId::Settings);
            if(Arg==air::Settings::plansPage){
                if(Row>=0)Menu.planGroup=std::clamp(Row,0,2);
                else Menu.planGroup=Menu.tab==4?1:Menu.tab==2?2:0;
                Menu.planSlot=std::max(0,Draft.activePlan(Menu.group()));
            }
            Menu.tab=Arg;Menu.row=0;Menu.capturing=false;Menu.confirm=0;Menu.notice.clear();FirstRow=0;break;
        case EHot::Select:
        case EHot::Adjust:
            if(Row>=0)Menu.row=Row;
            if(Action==EHot::Adjust)Menu.adjust(Draft,Arg);
            break;
        case EHot::Scroll:FirstRow+=Arg;break;
        default:break;
    }
}
void FAirshiftRun::Navigate(){
    using air::Act;
    auto Edge=[&](int K){return Input.edge(K);};
    if(Page==PageId::Fly){
        if(CanObserve()){
            if(Edge('O')){SetView(Observing?0:1);return;}
            if(Observing){
                if(Edge(8)){OpenHangar();return;}
                if(Edge(27)||Edge('P')){Change(PageId::Pause);return;}
                if(Edge(116)){Activate(EHot::Replay);return;}
                if(Edge(115)){SetView(0);ObserverSeat=2;MessageUntil=0.;return;}
                if(Edge(32)){
                    Still=!Still;Clock={};Fraction=1.;
#ifdef AIRSHIFT_METAL_CANVAS
                    if(flush)flush();
#else
                    if(Stream&&Mixer)ConfigureAudio();
#endif
                }
                if(Edge('V'))Clean=!Clean;
                if(Edge(9))SetView((int(Director.mode)+1)%4+1);
                for(int I=1;I<=4;++I)if(Edge('0'+I))SetView(I);
                if(Edge(37)||Edge(39))SkipFilm(Edge(37)?-600:600);
                if(Edge(188)||Edge(190))SkipFilm(Edge(188)?-1:1);
                if(Edge(36))SkipFilm(-int(Playback.data.size()));
                return;
            }
        }
        if(Game.releasing()){
            if(Edge(13)||Edge(27)){
                Game.releaseFrame=air::RangeSession::releaseTicks;
                Change(Playing?PageId::ReplayDone:PageId::Debrief);
            }
            return;
        }
        if(Playing&&(Game.arcade.active()||Game.rivalReplay())&&Edge(115)){
            ObserverSeat=ObserverSeat==2?3:ObserverSeat==3?0:2;
            MessageUntil=0.;
            return;
        }
        if((Demonstrate||Playing)&&Pilot.edge(Input,Act::Seat)){
            ObserverSeat=Eye.pilot?-1:1;
            return;
        }
        if(Edge(27)){Change(PageId::Settings);return;}
        if(Pilot.edge(Input,Act::Pause)){Change(PageId::Pause);return;}
        if(Pilot.edge(Input,Act::Help)||Edge(112)){Change(PageId::Guide);return;}
        if(Pilot.edge(Input,Act::Restart)){StartRound();return;}
        if(Edge(113)||Edge(114)){Activate(EHot::Lesson,Edge(114)?1:0);return;}
        if(Edge(116)){Activate(EHot::Replay);return;}
        if(Edge(117)){Toast(SaveTape(true)?TEXT("已保存本次训练    F7 回放存档"):TEXT("暂无可保存的训练片段"));return;}
        if(Edge(118)){PlayTape(true);return;}
        if(Edge(119)){Pilot.opt.telemetry=!Pilot.opt.telemetry;Game.opt.telemetry=Pilot.opt.telemetry;SaveProfile();}
        return;
    }
    float Mx=-1,My=-1;
    if(PC&&PC->GetMousePosition(Mx,My)){Input.pointerX=FMath::RoundToInt(Mx);Input.pointerY=FMath::RoundToInt(My);}
    if(Page==PageId::Settings&&Menu.capturing){
        if(Edge(27)){Menu.capturing=false;return;}
        for(int K=1;K<256;++K)if(Edge(K)){
            if(!Menu.captureKey(Draft,K))Toast(TEXT("请换一个按键，系统键和主键受保护"));
            return;
        }
        return;
    }
    if(Page==PageId::Settings&&Menu.naming)return;
    if(Page==PageId::Settings&&Menu.confirm&&!Edge(1)){
        if(Edge(13))PlanClick(EPlanClick::Yes);
        if(Edge(27)||Edge(8))PlanClick(EPlanClick::No);
        return;
    }
    const auto trainingSlider=[&](){
        using Field=air::hangar::Pick;
        const auto key=static_cast<Field>(SliderRow);
        const double t=air::sat((Input.pointerX-RailX)/RailWidth);
        if(key==Field::Accuracy)Pilot.opt.training.accuracy=int(std::round(t*100.));
        if(key==Field::Speed)Pilot.opt.training.speed=5+int(std::round(t*80.));
    };
    if(Page==PageId::Hangar&&SliderRow>=0){
        if(!Input.down[1])SliderRow=-1;
        else{trainingSlider();return;}
    }
    if(Page==PageId::Settings&&SliderRow>=0){
        if(!Input.down[1])SliderRow=-1;
        else{
            Menu.row=SliderRow;
            Menu.setLevel(Draft,(Input.pointerX-RailX)/RailWidth);
            return;
        }
    }
    if(Page==PageId::Hangar&&Showroom.held){
        if(!Input.down[1])Showroom.held=false;
        else{
            Showroom.drag(Input.pointerX,Input.pointerY,std::min(ViewWidth/1660.,ViewHeight/1080.),UISeconds,false);
            return;
        }
    }
    if(Edge(1)){
        for(int32 I=Hot.Num()-1;I>=0;--I){
            const FHotspot Spot=Hot[I];
            if(!Spot.Contains(Input.pointerX,Input.pointerY))continue;
            if(Spot.Action==EHot::Slider){
                SliderRow=Spot.Row;
                RailX=Spot.X;RailWidth=std::max(1.,Spot.W);
                if(Page==PageId::Hangar){trainingSlider();return;}
                Menu.row=SliderRow;
                Menu.setLevel(Draft,(Input.pointerX-RailX)/RailWidth);
                return;
            }
            Activate(Spot.Action,Spot.Arg,Spot.Row);return;
        }
    }
    if(Page==PageId::LessonNotice){
        if(Edge(13))Activate(EHot::Resume);
        else if(Edge(32))Activate(EHot::SuppressLesson);
        else if(Edge(27))Activate(EHot::Cancel);
        return;
    }
    if(Page==PageId::Notice){
        if(Edge(13))Activate(EHot::Resume);
        else if(Edge(27))Exit();
        return;
    }
    if(Page==PageId::Hangar){
        const double Scale=std::max(.001,std::min(ViewWidth/1660.,ViewHeight/1080.));
        const double A=Input.pointerX/Scale,B=Input.pointerY/Scale;
        const double Side=std::max(54.,ViewWidth/(2.*Scale)-1040.);
        const bool Model=A>Side+385.&&A<ViewWidth/Scale-Side-(Pilot.opt.course>=5?344.:0.)&&B>109.&&B<ViewHeight/Scale-420.;
        if(Model&&Edge(1)&&Input.down[1])Showroom.drag(Input.pointerX,Input.pointerY,Scale,UISeconds,true);
        if(Model&&Input.wheel)Showroom.zoom(Input.wheel);
        if(Model&&Edge(2))Showroom={};
        using Choice=air::hangar::Pick;
        const auto& O=Pilot.opt;
        if(Edge('O')){Activate(EHot::Observe);return;}
#ifdef AIRSHIFT_MAC_PLAYER
        if(Edge('B')){Activate(EHot::OpenFilm);return;}
#endif
        if(Edge(118)){PlayTape(true);return;}
        if(Edge(13))Activate(EHot::Launch);
#ifdef AIRSHIFT_MAC_PLAYER
        else if(Edge('L'))Activate(EHot::Livery);
        else if(Edge('M'))Activate(EHot::MapLab);
        else if(Edge('I'))Activate(EHot::ImportMap);
#endif
        else if(Edge(113)&&O.course==4)Activate(EHot::Launch,1);
        else if(Edge(27))Activate(EHot::Exit);
        else if(Edge(112)||Pilot.edge(Input,Act::Help))Activate(EHot::Help);
        else if(Edge(9))Pick(Choice::Course,O.course>=8?2:O.course>=5?8:O.course==4?ChallengePage:O.course+1);
        else if(Edge('5'))Pick(Choice::Course,air::Training::strike);
        else if(Edge(52))Pick(Choice::Course,ChallengePage);
        else if(O.course==air::Arcade::swarm&&Edge('T'))Pick(Choice::StingerTime,!O.stingerFree);
        else if(air::Arcade::supported(O.course)&&(Edge('Q')||Edge('E')))Pick(Choice::Tier,(O.challengeTier+(Edge('Q')?2:1))%3);
        else if(Edge(38)||Edge(40))Pick(Choice::Aircraft,air::Training::stepCraft(O.course,O.aircraft,Edge(38)?-1:1));
        else if(Edge(37)||Edge(39)){
            const int D=Edge(37)?-1:1;
            if(O.course>=8)Pick(Choice::Course,8+(O.course-8+D+3)%3);
            else if(O.course>=5)Pick(Choice::Course,5+(O.course-5+D+3)%3);
            else if(O.course==4)Pick(Choice::Lesson,(O.lesson+D+air::hangar::classCount(O.aircraft))%air::hangar::classCount(O.aircraft));
            else if(O.course==3)Pick(Choice::Opponent,(O.opponent+D+4)%4);
            else Pick(Choice::Preset,(std::max(0,air::hangar::preset(O))+D+air::hangar::presetTotal)%air::hangar::presetTotal);
        }
        else if(Edge(49)||Edge(50)||Edge(51))Pick(Choice::Course,Edge(49)?2:Edge(50)?3:4);
        return;
    }
    if(Page==PageId::Exit){
        if(Edge(13))Exit();
        else if(Edge(27))Activate(EHot::Cancel);
        return;
    }
    if(Page==PageId::Settings){
        const int Tabs=int(Menu.tabs(Draft).size());
        if(Edge(27)){ApplyMenu(false);return;}
        if(Edge(8)){Activate(EHot::Cancel);return;}
        if(Edge(120)){Activate(EHot::Exit);return;}
        if(Edge(33)||Edge(34)||Edge(9)){
            int Shift=Edge(33)||(Edge(9)&&(Input.active(160)||Input.active(161)))?-1:1;
            Activate(EHot::Tab,(Menu.tab+Tabs+Shift)%Tabs);return;
        }
        if(Menu.tab==air::Settings::plansPage){
            using Op=EPlanClick;
            if(Edge(37)||Edge(39))PlanClick(Op::Shelf,(Menu.planGroup+(Edge(37)?2:1))%3);
            else if(Edge(38)||Edge(40)||Input.wheel)PlanClick(Op::Card,(Menu.planSlot+(Edge(38)||Input.wheel>0?3:1))%air::planCount);
            else if(Edge(13))PlanClick(Op::Apply);
            else if(Edge('S'))PlanClick(Op::Store);
            else if(Edge('N'))PlanClick(Op::Rename);
            else if(Edge(46))PlanClick(Op::Restore);
            else if(Edge(32))ApplyMenu(true);
            return;
        }
        if(Menu.tab==air::Settings::sensitivityPage){
            if(Edge('Z')&&(Draft.opt.aircraft==0||Draft.opt.aircraft==3)){Activate(EHot::ProbeMode);return;}
            if(Edge('T')){Activate(EHot::ProbeCounts);return;}
        }
        const int N=int(Menu.rows(Draft).size());
        if(Edge(38)||Edge(40)||Input.wheel){
            const int Step=Edge(38)||Input.wheel>0?-1:1;
            Menu.row=Input.wheel?std::clamp(Menu.row+Step*2,0,N-1):(Menu.row+Step+N)%N;
        }
        if(Edge(13)||Edge(37)||Edge(39))Menu.adjust(Draft,Edge(13)?0:Edge(37)?-1:1);
        if(Edge(32))ApplyMenu(true);
        return;
    }
    if(Page==PageId::Guide){
        if(Edge(27)||Edge(13)||Edge(112)||Pilot.edge(Input,Act::Help))Activate(EHot::Cancel);
    }else if(Page==PageId::Pause){
        if(Edge('O')&&Game.opt.course==3){Activate(EHot::Observe);return;}
        if(Edge(13)||Pilot.edge(Input,Act::Pause)||(Observing&&Edge('P')))Change(PageId::Fly);
        else if(Edge(27))Change(PageId::Settings);
        else if(Edge('T')&&!Playing&&Game.drill.aa())Activate(EHot::EndPractice);
        else if(Edge(116))Activate(EHot::Replay);
        else if(Edge(112)||Pilot.edge(Input,Act::Help))Change(PageId::Guide);
    }else if(Page==PageId::ReplayDone||Page==PageId::Debrief){
        if(Edge('O')&&Game.opt.course==3){Activate(EHot::Observe);return;}
        if(Edge(13)||Pilot.edge(Input,Act::Restart))StartRound();
        if(Edge(27)){if(Game.arcade.active()||Game.drill.active())OpenHangar();else Change(PageId::Settings);}
        if(Edge(116))Activate(EHot::Replay);
    }
}
void FAirshiftRun::ClockStep(const air::Command& C,const std::vector<air::ThreatRequest>* Extra){
    const bool Release=Game.releasing();
    if(Release)Game.advanceCrash();else Game.step(C,Extra);
    if(!Release&&!Playing&&(!Audit.Enabled||Audit.Flow)&&Record.data.size()<4320000){
        Record.data.push_back(C);ReplayingSaved=false;
    }
    if(Audit.Audio.is_open()){
        Audit.Audio.write(reinterpret_cast<const char*>(Game.pcm.data()),sizeof(Game.pcm));
    }
    if(Stream&&Mixer){
        if(Stream->GetAvailableAudioByteCount()>23040)ConfigureAudio();
        Stream->QueueAudio(reinterpret_cast<const uint8*>(Game.pcm.data()),int32(sizeof(Game.pcm)));
        if(!Mixer->IsPlaying()&&Stream->GetAvailableAudioByteCount()>=4800)Mixer->Play();
    }
}
void FAirshiftRun::ShowAircraft(bool Inspect){
    const double Time=Audit.Enabled?Game.ord.time:UISeconds;
    if(!Inspect&&Preview()){
        Eye=air::hangar::preview(Eye,Game.opt.aircraft,Aspect(),Time,Showroom,Pilot.opt.course>=5);
        return;
    }
    const double Size=Game.craft()==air::Unit::Transport?1.42:1.;
    const auto B=Eye.bodyRot;
    const auto C=Eye.bodyPos;
    auto Offset=Inspect?air::Vec3{-13.,10.,6.5}:air::Vec3{13.,12.,5.4+.75*std::sin(.35*Time)};
    if(Audit.Scenario==TEXT("model")){
        if(Time>4.)Offset={-5.,10.,-13.};
        else if(Time>2.)Offset={-1.,16.,.5};
        else Offset={-4.,7.,15.};
    }
    Eye.pos=C+B.rotate(Offset*Size);
    if(Audit.Scenario==TEXT("touchdown")){
        const double Angle=.33+.092*Time;
        const double H=std::max(19.35,C.z-3.9+1.85*std::sin(Time*.65));
        Eye.pos={C.x-16.8*std::cos(Angle),C.y-16.8*std::sin(Angle),H};
        const auto Aim=C+air::Vec3{0.,0.,-.28}-Eye.pos;
        Eye.rot=air::Quat::euler(std::atan2(Aim.y,Aim.x),std::atan2(Aim.z,std::hypot(Aim.x,Aim.y)),0.);
        Eye.vfov=36.;Eye.pilot=false;Eye.offsetX=Eye.offsetY=0;
        return;
    }
    if(Audit.Scenario==TEXT("survey")){
        // QA-only photographs of the actual range mesh and its materials.
        // A full cycle holds each observation point for 12 GPU submissions.
        struct Site {air::Vec3 From,To;double Fov;};
        static constexpr Site Places[]={
            {{-998,-398,519},{391,34,105},48.},
            {{-760,82,87},{200,218,38},37.},
            {{383,644,120},{708,669,37},36.},
            {{-810,-770,75},{-777,-525,10},35.},
            {{-975,69,103},{-869,227,31},34.},
            {{795,-218,451},{987,-87,270},34.},
            {{-107,-843,100},{101,-760,43},38.},
            {{219,91,97},{330,453,31},39.},
            {{-67,327,58},{177,398,31},35.},
            {{921,-561,371},{535,143,65},49.},
            {{-1485,873,547},{-181,45,104},48.},
            {{294,-44,91},{1046,-115,241},43.},
            {{-654,100,421},{12,207,0},42.},
            {{1231,669,81},{1122,422,8},36.},
            {{223,1200,756},{80,251,123},51.},
            {{1121,-295,248},{604,-95,114},38.},
            {{-228,159,27.5},{375,243,21},43.},
            {{-50,-980,16},{110,-753,59},48.},
        };
        const auto& Sample=Places[(Audit.Frame/12)%std::size(Places)];
        Eye.pos=Sample.From;
        const auto Direction=Sample.To-Sample.From;
        Eye.rot=air::Quat::euler(std::atan2(Direction.y,Direction.x),
            std::atan2(Direction.z,std::hypot(Direction.x,Direction.y)),0.);
        Eye.vfov=Sample.Fov;
        Eye.pilot=false;
        Eye.offsetX=Eye.offsetY=0;
        return;
    }
    const auto Look=C-Eye.pos;
    Eye.rot=air::Quat::euler(std::atan2(Look.y,Look.x),std::atan2(Look.z,std::hypot(Look.x,Look.y)),0);
    Eye.pilot=false;Eye.vfov=Inspect?39.:44.;
    Eye.offsetX=Inspect?0.:.195*Aspect();Eye.offsetY=Inspect?0.:.012;
}
void FAirshiftRun::Frame(float Seconds){
    if(!Initialized||!PC)return;
    const auto LastView=Eye;
    RefreshViewport();
    const double Now=FPlatformTime::Seconds();
    if(LastFrame>0.&&Now-LastFrame>1.e-5)FPS=air::mix(FPS,1./(Now-LastFrame),FPS>0?.08:1.);
    LastFrame=Now;
    UISeconds+=Seconds;
    if(Audit.Enabled){
        Audit.Simulate(*this);
        if(Audit.Smoke)return;
    }else{
        const bool Active=!FSlateApplication::IsInitialized()||FSlateApplication::Get().IsActive();
        if(HasFocus&&!Active){Input={};Pilot.detachPad();if(Page==PageId::Fly)Change(PageId::Pause);}
        HasFocus=Active;
        if(!Active)return;
        if(Input.connected&&!FSlateApplication::Get().IsGamepadAttached()){
            Input.pad=Input.padPressed=0;Input.connected=false;Input.lx=Input.ly=Input.rx=Input.ry=Input.lt=Input.rt=0;
            Pilot.detachPad();
        }
        HandleControls(Seconds);
    }
    Eye=CurrentView();
    if(Preview()||Audit.Inspect)ShowAircraft(Audit.Inspect);
    if(Audit.Centered)Eye.offsetX=Eye.offsetY=0;
    if(PC->PlayerCameraManager&&(Eye.pilot!=LastView.pilot||Eye.rear!=LastView.rear||
        (Eye.pos-LastView.pos).length2()>36.*36.)){
        // A separate cockpit pass isn't needed, but the previous exterior
        // depth buffer must not decide if an inset cockpit panel is visible.
        PC->PlayerCameraManager->SetGameCameraCutThisFrame();
    }
    World.Draw(Game,Eye,Fraction,Preview(),Audit.Inspect,Audit.Probe);
}
void FAirshiftRun::HandleControls(double Seconds){
        const auto Was=Page;
        Navigate();
        if(Page==PageId::Fly&&Was==PageId::Fly){
            if(FilmControls(Seconds))return;
            if(Game.releasing()){
                const int TailTicks=Clock.advance(Seconds);
                for(int N=0;N<TailTicks&&Game.releasing();++N)ClockStep({});
                Fraction=1.;
                Input.consumed();
                if(!Game.releasing())Change(Playing?PageId::ReplayDone:PageId::Debrief);
                return;
            }
            // Hold the successful demonstrator pose until the next pilot
            // action. Keep handling menus, F2/F3 and replay, without
            // accruing simulation time or appending idle tape samples.
            if(Demonstrate&&Game.passed&&!Playing){
                Fraction=1.;
                Input.consumed();
                return;
            }
            const int Ticks=Clock.advance(Seconds);
            if(Ticks){
                if(Audit.InputTime>0){
                    const uint64 Stamp=FPlatformTime::Cycles64();
                    if(Stamp>=uint64(Audit.InputTime))Latency=FPlatformTime::ToSeconds64(Stamp-uint64(Audit.InputTime))*1000.;
                    Audit.InputTime=0;
                }
                const double FrameEnd=FPlatformTime::ToSeconds64(FPlatformTime::Cycles64());
                for(int N=0;N<Ticks;++N){
                    auto C=Playing?air::Command{}:Pilot.sampleTick(Input,Ticks,N,FrameEnd,Clock.fraction,Game.jet.pilot);
                    if(Demonstrate)C.demo=1;
                    if(Playing){
                        if(PlayingTick>=Playback.data.size()){Change(PageId::ReplayDone);break;}
                        ApplyFilmEdits();
                        C=Playback.data[PlayingTick++];
                    }
                    ClockStep(C);
                    if(Playing)IndexFrame();
                    if(Game.finished()){
                        if(!Playing&&Game.arcade.won())Book.submit(Home/"challenge.scores",Game.arcade);
                        SaveTape();
                        // Use any remaining samples in this frame for release
                        // audio. No dead-time input or tape entries are added.
                        for(int M=N+1;M<Ticks&&Game.releasing();++M)ClockStep({});
                        if(!Game.releasing())Change(Playing?PageId::ReplayDone:PageId::Debrief);
                        break;
                    }
                    if(Demonstrate&&Game.passed&&!Playing)break;
                }
                Input.consumed();
            }else if(Playing)Input.consumed();else Input.deferFlight();
            // A frame shorter than one tick still moves along the last
            // physics segment. Sample the camera, aircraft and aim together.
            Fraction=Game.releasing()||(Demonstrate&&Game.passed&&!Playing)?1.:Clock.fraction;
        }else Input.consumed();
}
