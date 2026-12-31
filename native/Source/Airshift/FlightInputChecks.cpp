#include "FlightRun.h"
#include "AirshiftGameMode.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"

// Route simulated keys through the same PlayerController and navigation logic
// as live play. This never sends Windows input. Profile, manual and auto saves
// all live in the per-run evidence directory when -AirshiftScenario=flow.
void FFlightAudit::ExerciseUI(FAirshiftRun& R){
    using Page=EFlightPage;
    const auto Check=[&](bool OK,const TCHAR* What){
        ++FlowChecks;
        if(!OK){++FlowErrors;UE_LOG(LogTemp,Error,TEXT("AIRSHIFT_UI_CHECK frame=%d FAIL %s"),Frame,What);}
        else UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_UI_CHECK frame=%d PASS %s"),Frame,What);
    };
    const auto Key=[&](const FKey& K,bool Down){
        auto E=FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f);
        E.EventTimestamp=FPlatformTime::Cycles64();
        R.PC->InputKey(E);
    };
    auto Press=[&](int At,const FKey& K,int Duration=1){
        if(Frame==At)Key(K,true);
        if(Frame==At+Duration)Key(K,false);
    };
    if(Scenario==TEXT("plans")){
        using Kind=air::PlanKind;
        constexpr auto Sens=Kind::Sensitivity,Keys=Kind::Bindings,Body=Kind::Vehicle;
        Press(0,EKeys::Escape);
        for(int I=2;I<=14;I+=2)Press(I,EKeys::Tab);
        Press(16,EKeys::Down);Press(18,EKeys::Down);Press(20,EKeys::Right);
        Press(22,EKeys::T);Press(24,EKeys::Z);Press(26,EKeys::Tab);
        Press(28,EKeys::Down);Press(30,EKeys::Down);Press(32,EKeys::S);Press(34,EKeys::N);
        Press(36,EKeys::S);Press(38,EKeys::Escape);Press(40,EKeys::Right);
        Press(42,EKeys::Down);Press(44,EKeys::Enter);Press(46,EKeys::Right);
        Press(48,EKeys::Down);Press(50,EKeys::S);Press(52,EKeys::Delete);
        Press(54,EKeys::Enter);Press(56,EKeys::Escape);
        R.HandleControls(1./Hz);
        if(Frame==0)Check(R.Page==Page::Settings&&R.Pilot.activePlan(Sens)==0&&
            R.Pilot.activePlan(Keys)==0&&R.Pilot.activePlan(Body)==0,TEXT("fresh defaults"));
        if(Frame==14)Check(R.Menu.tab==7,TEXT("sensitivity page"));
        if(Frame==20)Check(R.Draft.activePlan(Sens)<0&&R.Pilot.activePlan(Sens)==0,TEXT("isolated gain preview"));
        if(Frame==24)Check(R.Menu.probeCounts==360&&R.Menu.probeAlternate&&!R.Game.jet.vertical,TEXT("independent mode probe"));
        if(Frame==26)Check(R.Menu.tab==8&&R.Menu.group()==Sens,TEXT("scheme shelf"));
        if(Frame==34)Check(R.Draft.plan(Sens,2).name=="微调三"&&R.Draft.activePlan(Sens)==2,TEXT("named UTF-8 slot"));
        if(Frame==36)Check(R.Menu.confirm==int(EPlanClick::Store),TEXT("request overwrite confirmation"));
        if(Frame==38)Check(R.Page==Page::Settings&&!R.Menu.confirm,TEXT("cancel overwrite"));
        if(Frame==44)Check(R.Draft.activePlan(Keys)==1&&R.Draft.activePlan(Sens)==2,TEXT("author keys independent of gains"));
        if(Frame==46)Check(R.Menu.group()==Body&&!R.Draft.plan(Body,1).ready()&&R.Draft.activePlan(Body)==0,TEXT("DF only"));
        if(Frame==50)Check(R.Draft.plan(Body,1).name=="试飞三",TEXT("new body preset"));
        if(Frame==54)Check(!R.Draft.plan(Body,1).ready(),TEXT("remove user preset"));
        if(Frame==58){
            air::Pilot Saved;
            const std::filesystem::path Root(*FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()/TEXT("Flight")));
            Check(R.Page==Page::Fly&&Saved.load(Root,R.Profile)&&Saved.activePlan(Sens)==2&&
                Saved.plan(Sens,2).name=="微调三"&&Saved.activePlan(Keys)==1&&Saved.activePlan(Body)==0&&
                !Saved.plan(Body,1).ready(),TEXT("three independent shelves from disk"));
        }
        return;
    }
    if(Scenario==TEXT("cadence")){
        // Only the render delta is prescribed. Use real key dispatch, input
        // buffering, clock advancement and replay recording for this path.
        Press(Hz,EKeys::Q,Hz);
        Press(2*Hz,EKeys::E,Hz);
        Press(3*Hz,EKeys::SpaceBar,Hz);
        Press(4*Hz,EKeys::LeftShift,Hz);
        Press(5*Hz,EKeys::LeftControl,Hz);
        Press(6*Hz,EKeys::C);
        Press(7*Hz,EKeys::C);
        const double Dt=(VariableRate?(Frame%2?1.4:.6):1.)/Hz;
        R.HandleControls(Dt);
        if(Frame==End-1){
            Check(R.Page==Page::Fly&&R.Game.alive(),TEXT("cadence finishes in flight"));
            Check(R.Game.ticks==R.Record.data.size(),TEXT("one recorded command per physics step"));
        }
        return;
    }
    if(Scenario==TEXT("display")){
        if(Frame==0)Key(EKeys::Gamepad_RightThumbstick,false);
        Press(0,EKeys::F8);
        Press(5,EKeys::Gamepad_RightThumbstick);
        Press(10,EKeys::Gamepad_RightThumbstick);
        Press(14,EKeys::Escape);
        for(int I=16;I<=24;I+=2)Press(I,EKeys::Tab);
        Press(26,EKeys::Up);
        Press(28,EKeys::Right);
        Press(32,EKeys::Escape);
        Press(36,EKeys::Escape);
        Press(38,EKeys::Up);
        Press(40,EKeys::Right);
        Press(44,EKeys::Escape);
        R.HandleControls(1./Hz);
        auto* AASetting=IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
        if(Frame==0)Check(!R.Game.ticks&&R.Pilot.opt.telemetry,TEXT("hotkey without a tick"));
        if(Frame==1)Check(R.Game.ticks==1&&R.Pilot.opt.telemetry,TEXT("hotkey only once"));
        if(Frame==6)Check(R.Game.jet.pilot,TEXT("short controller press between ticks"));
        if(Frame==11)Check(!R.Game.jet.pilot,TEXT("controller released and rearmed"));
        if(Frame==26)Check(R.Page==Page::Settings&&R.Menu.tab==5&&R.Menu.row==7,TEXT("edge smoothing row"));
        if(Frame==28)Check(!R.Draft.fxaa&&R.Pilot.fxaa&&AASetting&&AASetting->GetInt()==1,TEXT("draft isolated"));
        if(Frame==32||Frame==44){
            const bool On=Frame==44;
            air::Pilot Saved;
            const std::filesystem::path Root(*FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()/TEXT("Flight")));
            Check(R.Page==Page::Fly&&R.Pilot.fxaa==On&&AASetting&&AASetting->GetInt()==int(On)&&
                  Saved.load(Root,R.Profile)&&Saved.fxaa==On&&Saved.opt.telemetry&&R.Game.ticks>0,
                  On?TEXT("FXAA enabled and restored"):TEXT("FXAA disabled and restored"));
        }
        return;
    }
    if(Scenario==TEXT("handover")){
        // Drive a real demonstrator from an F2 press and leave it alone
        // for longer than the manoeuvre. The old jet would hit the ground.
        Press(2,EKeys::F2);
        Press(End-10,EKeys::F6);
        Press(End-7,EKeys::F2);
        Press(End-4,EKeys::F3);
        const auto Before=R.Game.ticks;
        const auto Size=R.Record.data.size();
        const auto PreviousPosition=R.Game.jet.pos;
        const int PriorLesson=R.Game.opt.lesson;
        R.HandleControls(1./Hz);
        const auto& G=R.Game;
        if(Frame==2)Check(R.Demonstrate&&G.demo&&G.inLesson(),TEXT("F2 enters demonstration"));
        if(Frame==End-18){
            Check(G.passed&&G.alive()&&R.Page==Page::Fly,TEXT("lesson passed without loss"));
            Check(G.ticks==Before&&G.ticks==R.Record.data.size()&&R.Record.data.size()==Size&&
                  (PreviousPosition-G.jet.pos).length2()==0.&&R.Fraction==1.,TEXT("hold at success, no idle commands"));
            if(G.opt.lesson==4&&G.opt.aircraft!=3)Check(G.ord.hits>0&&G.ord.fired>0,TEXT("board hit"));
            UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_LESSON id=%d craft=%d ticks=%d hits=%d shots=%d hp=%.1f"),
                G.opt.lesson,G.opt.aircraft,int(G.ticks),G.ord.hits,G.ord.fired,G.ord.hp);
        }
        if(Frame==End-10)Check(std::filesystem::exists(R.Home/"manual.flight"),TEXT("save completed lesson"));
        if(Frame==End-7)Check(!R.Demonstrate&&!G.passed&&!G.demo&&G.ticks<=uint64(TicksPerFrame)&&G.alive(),
                            TEXT("F2 hands controls to a fresh pilot"));
        if(Frame==End-4)Check(!R.Demonstrate&&G.opt.lesson==(PriorLesson+1)%air::hangar::classes&&G.alive(),TEXT("F3 advances"));
        return;
    }
    if(Scenario==TEXT("pad")){
        auto Axis=[&](const FKey& K,float Value){
            auto Event=FInputKeyEventArgs::CreateSimulated(K,IE_Axis,Value);
            Event.EventTimestamp=FPlatformTime::Cycles64();
            R.PC->InputKey(Event);
        };
        const bool Swap=R.Pilot.opt.padLayout==2;
        const auto& Pitch=Swap?EKeys::Gamepad_LeftY:EKeys::Gamepad_RightY;
        const auto& Assist=Swap?EKeys::Gamepad_RightThumbstick:EKeys::Gamepad_LeftThumbstick;
        if(Frame==0)Axis(Pitch,.72f);
        if(Frame==2)Axis(Pitch,0);
        if(Frame==3)Axis(Pitch,.055f);
        if(Frame==4)Axis(Pitch,.72f);
        if(Frame==6)Axis(Pitch,0);
        Press(5,EKeys::Down);
        Press(6,Assist);
        Press(8,Swap?EKeys::Gamepad_LeftThumbstick:EKeys::Gamepad_RightThumbstick);
        Press(11,EKeys::Gamepad_RightShoulder,2);
        Press(15,EKeys::Gamepad_FaceButton_Right);
        Press(18,EKeys::Gamepad_Special_Right);
        Press(20,EKeys::Gamepad_RightShoulder);
        Press(22,EKeys::Gamepad_FaceButton_Right);
        R.HandleControls(1./Hz);
        const auto& G=R.Game;
        if(Frame==0)Check(R.Input.connected&&G.last.flight.pitch==0,TEXT("pad neutral latch"));
        if(Frame==3)Check(G.last.flight.pitch==0,TEXT("pad deadzone"));
        if(Frame==4)Check(G.last.flight.analogPitch&&G.last.flight.pitch<-.4,TEXT("pad push lowers nose"));
        if(Frame==5)Check(!G.last.flight.analogPitch&&G.last.flight.pitch==1,TEXT("keyboard overrides pitch"));
        if(Frame==6)Check(G.opt.aircraft==0 ? G.last.flight.boost&&!G.last.flight.balance :
                         G.last.flight.balance&&!G.last.flight.boost,TEXT("pad assist by aircraft"));
        if(Frame==8)Check(G.jet.pilot,TEXT("pad seat"));
        if(Frame==11)Check(G.last.fire,TEXT("pad trigger"));
        if(Frame==15)Check(G.opt.aircraft==0?G.jet.mode==air::JetMode::Entering:
                          G.opt.aircraft==3?!G.jet.vertical:G.jet.vertical,TEXT("pad mode by aircraft"));
        if(Frame==18)Check(R.Page==Page::Settings,TEXT("pad menu"));
        if(Frame==20)Check(R.Menu.tab==1,TEXT("pad tab"));
        if(Frame==22)Check(R.Page==Page::Fly,TEXT("pad resume"));
        return;
    }
    Press(1,EKeys::Enter);
    Press(3,EKeys::Enter);
    Press(4,EKeys::C);
    Press(6,EKeys::M,2);
    Press(10,EKeys::C);
    Press(12,EKeys::Z);
    Press(14,EKeys::Z);
    Press(16,EKeys::P);
    Press(18,EKeys::H);
    Press(20,EKeys::Escape);
    Press(22,EKeys::P);
    Press(24,EKeys::Escape);
    for(int I=26;I<=32;I+=2)Press(I,EKeys::Tab);
    Press(34,EKeys::Right);
    Press(36,EKeys::Down);
    Press(38,EKeys::Enter);
    Press(40,EKeys::R);
    Press(42,EKeys::F9);
    Press(44,EKeys::Escape);
    Press(46,EKeys::Escape);
    Press(48,EKeys::R,5);
    Press(54,EKeys::ThumbMouseButton,2);
    Press(56,EKeys::ThumbMouseButton2,2);
    Press(58,EKeys::RightMouseButton,3);
    Press(62,EKeys::LeftMouseButton,4);
    Press(68,EKeys::F6);
    Press(76,EKeys::F7);
    Press(86,EKeys::F5);
    Press(88,EKeys::F1);
    Press(90,EKeys::Enter);
    Press(92,EKeys::LeftShift,2);
    Press(94,EKeys::BackSpace);
    Press(96,EKeys::Escape);
    Press(98,EKeys::BackSpace);
    Press(102,EKeys::F5);
    const auto Before=R.Game.ticks;
    const auto BeforeBlend=R.Game.jet.blend;
    R.HandleControls(1./Hz);
    const auto PageNow=R.Page;
    const auto& G=R.Game;
    switch(Frame){
      case 0: Check(PageNow==Page::Notice&&!R.Pilot.opt.readNotice,TEXT("first notice"));break;
      case 2: Check(PageNow==Page::Hangar&&R.Pilot.opt.readNotice&&G.ticks==0,TEXT("notice leads to hangar"));break;
      case 3: Check(PageNow==Page::Fly&&G.opt.course==2&&G.ticks==0,TEXT("launch from hangar"));break;
      case 4: Check(G.jet.camera().pilot,TEXT("seat"));break;
      case 6: Check(G.mapOpen,TEXT("map"));break;
      case 7: Check(G.mapOpen,TEXT("hold map"));break;
      case 8: Check(!G.mapOpen,TEXT("close map"));break;
      case 10: Check(!G.jet.camera().pilot,TEXT("return seat"));break;
      case 12: Check(G.jet.mode==air::JetMode::Entering&&G.jet.vertical&&G.jet.blend>BeforeBlend,TEXT("transition"));break;
      case 14: Check(G.modeRejected>0&&G.jet.mode==air::JetMode::Entering&&G.jet.vertical&&
                     G.jet.blend>BeforeBlend,TEXT("transition interlock"));break;
      case 16: Check(PageNow==Page::Pause,TEXT("pause"));break;
      case 18: Check(PageNow==Page::Guide,TEXT("guide"));break;
      case 20: Check(PageNow==Page::Pause&&Before==G.ticks,TEXT("back paused"));break;
      case 22: Check(PageNow==Page::Fly,TEXT("resume"));break;
      case 24: Check(PageNow==Page::Settings,TEXT("settings"));break;
      case 32: Check(R.Menu.tab==4,TEXT("binding page"));break;
      case 34: Check(R.Draft.opt.preset==1,TEXT("Kiana preset"));break;
      case 38: Check(R.Menu.capturing,TEXT("begin remap"));break;
      case 40: Check(R.Draft.custom&&R.Draft.label(air::Act::More)=="R",TEXT("custom R"));break;
      case 42: Check(PageNow==Page::Exit,TEXT("exit confirmation"));break;
      case 44: Check(PageNow==Page::Settings&&R.Draft.custom,TEXT("preserve draft"));break;
      case 46:{
        air::Pilot Saved;
        const std::filesystem::path Root(*FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()/TEXT("Flight")));
        Check(PageNow==Page::Fly&&Saved.load(Root,R.Profile)&&Saved.opt.readNotice&&Saved.opt.preset==2&&
              Saved.label(air::Act::More)=="R"&&Saved.bindings[0][0][0]==87&&Saved.bindings[1][0][0]==87,TEXT("reload profile"));
        break;
      }
      case 48: Check(G.last.flight.throttle==1.,TEXT("custom throttle"));break;
      case 54: Check(G.last.flight.pitch<0,TEXT("thumb down"));break;
      case 56: Check(G.last.flight.pitch>0,TEXT("thumb up"));break;
      case 58: Check(G.last.flight.zoom,TEXT("shoulder"));break;
      case 62: Check(G.last.fire,TEXT("trigger"));break;
      case 68: Check(std::filesystem::exists(R.Home/"manual.flight"),TEXT("manual save"));break;
      case 76: Check(R.Playing&&!R.Playback.data.empty(),TEXT("load save"));break;
      case 85: Check(R.Playing&&R.PlayingTick>0,TEXT("replay moving"));break;
      case 86: Check(!R.Playing&&PageNow==Page::Fly,TEXT("live takeover"));break;
      case 88: Check(PageNow==Page::Guide,TEXT("F1 guide"));break;
      case 90: Check(PageNow==Page::Fly,TEXT("guide closed"));break;
      case 92: Check(G.last.flight.boost,TEXT("Kiana boost"));break;
      case 94: Check(G.jet.mode==air::JetMode::Cruise&&G.ord.hp==100,TEXT("respawn"));break;
      case 96: Check(PageNow==Page::Settings,TEXT("settings re-entry"));break;
      case 98: Check(PageNow==Page::Fly,TEXT("discard"));break;
      case 102: Check(R.Playing,TEXT("current tape"));break;
      case 114: Check(PageNow==Page::ReplayDone,TEXT("replay end"));break;
      default: break;
    }
}
