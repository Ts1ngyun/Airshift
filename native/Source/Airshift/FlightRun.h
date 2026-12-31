#pragma once
#include "FlightWorld.h"
#include "Sim/Settings.h"
#include "Sim/Hangar.h"
#include "Sim/ReplayDirector.h"
#include <fstream>
#include <optional>

class AAirshiftPilot;
class AAirshiftHUD;
class AAirshiftPawn;
struct FAirshiftRun;
class USoundWaveProcedural;
class UAudioComponent;
struct FInputKeyEventArgs;

enum class EFlightPage { Notice, Hangar, Fly, Settings, Pause, Guide, Debrief, ReplayDone, Error, Exit, LessonNotice };
enum class EHot { None, Resume, Restart, Exit, Cancel, Tab, Select, Adjust, Replay, Help, Lesson, Scroll, Hangar, Choose, Launch, Plan, ProbeMode, ProbeCounts, Slider, Livery, MapLab, SelectMap, EndPractice, ImportMap, MapQuality, SuppressLesson, Observe, OpenFilm };
enum class EPlanClick { Shelf, Card, Apply, Store, Rename, Restore, Yes, No };
struct FHotspot {
    double X,Y,W,H;
    EHot Action;
    int Arg,Row;
    bool Contains(double Px,double Py)const{return Px>=X&&Py>=Y&&Px<X+W&&Py<Y+H;}
};

struct FFlightAudit {
    bool Enabled=false, Smoke=false, Capture=false, Benchmark=false, Inspect=false, Photo=false;
    int Frame=0, Warm=0,End=0,Hz=60, VideoRate=30, Ready=0, ShotCount=0;
    double Start=0,SceneReady=0,FirstFrame=0,Last=0,PeakMS=0,MaxReprojection=0,MaxBodyAngle=0;
    int64 InputTime=0;
    int LastSample=-1, FirstSample=0, Snap=0, TicksPerFrame=2;
    bool Complete=false,Started=false,Instrumented=false,Flow=false,Blur=false,Probe=false,Centered=false;
    int AA=1;
    bool Readback=false,VariableRate=false;
    void BeginReadback(const FAirshiftRun& Run);
    void EndReadback(const FAirshiftRun& Run);
    int FlowChecks=0,FlowErrors=0;
    double LastInputDispatch=0,CommandTime=-1;
    uint64 Dedicated=0;
    int PilotSamples=0;
    double PilotMaxPixels=0.;
    int Cases=0,SilentLeaks=0,WireTicks=0,MixedTicks=0,LiveAlerts=0,WireHits=0;
    std::vector<int> Images;
    double InputMS=-1;
    FString Scenario,Folder;
    std::ofstream Csv,Audio,Trace,Events,Cadence;
    bool Setup();
    void Configure(air::Options& Opt);
    air::Command Script(FAirshiftRun& Run);
    void Simulate(struct FAirshiftRun& Run);
    void ExerciseUI(struct FAirshiftRun& Run);
    void FinishFrame(struct FAirshiftRun& Run,AAirshiftHUD* Hud);
    void Close(struct FAirshiftRun& Run);
};

struct FAirshiftRun {
    AAirshiftPawn* Host=nullptr;
    AAirshiftPilot* PC=nullptr;
    FFlightWorld World;
    air::Pilot Pilot;
    air::Pilot Draft;
    air::Settings Menu;
    air::RawInput Input;
    air::RangeSession Game;
    air::MapLayoutPtr PersonalMap;
    air::FixedClock Clock;
    air::FlightBook Book;
    double ChangedAt=0.,SelectionAt=0.;
    int ChallengePage=air::Arcade::swarm;
    air::hangar::Orbit Showroom;
    int SliderRow=-1;
    double RailX=0.,RailWidth=1.;
    bool ManualPlayback=false;
    air::Camera Eye;
    air::Tape Record;
    air::Tape Playback;
    FFlightAudit Audit;
    EFlightPage Page=EFlightPage::Fly, Back=EFlightPage::Fly, MenuFrom=EFlightPage::Fly;
    int ObserverSeat=0;
    FString Fault,Message;
    std::filesystem::path Home,Profile;
    TArray<FHotspot> Hot;
    USoundWaveProcedural* Stream=nullptr;
    UAudioComponent* Mixer=nullptr;
    int ViewWidth=1920,ViewHeight=1080,FirstRow=0,RowsVisible=10;
    int AnchorX=-1,AnchorY=-1;
    size_t PlayingTick=0,PlayingEdit=0;
    double Fraction=1,UISeconds=0,MessageUntil=0,InputStamp=-1,LastFrame=0,FPS=0,Latency=-1;
    bool Initialized=false,Playing=false,Demonstrate=false,HasFocus=true,ReplayingSaved=false;
    bool CaptureInput(const FInputKeyEventArgs& Params);
    void Begin(AAirshiftPawn* Pawn);
    void Frame(float Seconds);
    void HandleControls(double Seconds);
    void End();
    void Hud(AAirshiftHUD* Target);
    int Encounter=0;
    bool LessonPreview=false,HideLessonNotice=false;
    void StartRound(bool Show=false,bool Agreed=false);
    void OpenHangar();
    void Pick(air::hangar::Pick Which,int Value);
    void PlayTape(bool Manual=false);
    bool SaveTape(bool Manual=false);
    void ClockStep(const air::Command& C,const std::vector<air::ThreatRequest>* Extra=nullptr);
    void MirrorSettings();
    void ConfigureAudio();
    void RefreshViewport();
    void SaveProfile();
    bool CommitDraft();
    void Change(EFlightPage Dest);
    void ApplyMenu(bool Restart);
    void PlanClick(EPlanClick Action,int Row=-1);
    std::optional<std::string> RequestPlanName(const std::string& Initial);
    void Navigate();
    void Activate(EHot Action,int Arg=0,int Row=-1);
    void Toast(const FString& S);
    void Failure(const FString& Error);
    void ShowAircraft(bool Inspect);
    void Exit();
    double Aspect() const {return double(ViewWidth)/ViewHeight;}
    bool Preview() const {return Page==EFlightPage::Notice||Page==EFlightPage::Hangar||Page==EFlightPage::LessonNotice||
        (Page==EFlightPage::Settings&&MenuFrom==EFlightPage::Hangar)||
        ((Page==EFlightPage::Exit||Page==EFlightPage::Guide)&&Back==EFlightPage::Hangar);}
    // The director is a presentation device. Never put its state in
    // the pilot profile, an input Command or a saved .flight file.
    air::ReplayDirector Director;
    bool Observing=false,Still=false,Clean=false,RequestFilm=false,Seeking=false;
    size_t SeekTo=0;
    air::MapLayoutPtr ReplayMap;
    struct FrameMark {
        size_t tick=0,edit=0;
        std::shared_ptr<const air::RangeSession> state;
    };
    std::deque<FrameMark> Marks;
    bool CanObserve() const {return Playing&&Playback.start.course==3;}
    void ClearDirector();
    void SetView(int Shot);
    air::Camera CurrentView()const;
    void LoadFilm(const std::filesystem::path& File,bool Manual,bool Observe);
    void StartFilm(bool Observe);
    void ApplyFilmEdits();
    void IndexFrame();
    void SkipFilm(int Offset);
    bool FilmControls(double Seconds);
    void Region(double X,double Y,double W,double H,EHot Key,int Arg=0,int Row=-1){
        Hot.Add(FHotspot{X,Y,W,H,Key,Arg,Row});
    }
};
