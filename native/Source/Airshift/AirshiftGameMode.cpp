#include "AirshiftGameMode.h"
#include "FlightRun.h"
#include "Camera/CameraTypes.h"
#include "Components/SceneComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "InputKeyEventArgs.h"
#include "InputCoreTypes.h"

namespace {
void SetLens(const air::Camera& C,double Aspect,FMinimalViewInfo& View){
    // LocalPlayer may query after a camera manager cache has advanced. Pose,
    // lens and cockpit near plane must all come from the same fixed-tick sample.
    const auto Angles=C.viewAngles();
    View.Location=FlightPosition(C.pos);
    View.Rotation=FRotator(Angles.x,Angles.y,Angles.z);
    View.ProjectionMode=ECameraProjectionMode::Perspective;
    View.PerspectiveNearClipPlane=C.pilot?1.5f:float(air::mix(35.,7.,C.zoom));
    View.FOV=float(C.hfov(Aspect));
    View.DesiredFOV=View.FOV;
    View.AspectRatio=float(Aspect);
    View.bConstrainAspectRatio=false;
    View.AspectRatioAxisConstraint=AspectRatio_MaintainXFOV;
    View.OffCenterProjectionOffset=FVector2D(-2.*C.offsetX/Aspect,-2.*C.offsetY);
}
}
void UAirshiftLocalPlayer::GetViewPoint(FMinimalViewInfo& View)const{
    Super::GetViewPoint(View);
    auto* Controller=GetPlayerController(GetWorld());
    if(!Controller)return;
    const auto* Pawn=Cast<AAirshiftPawn>(Controller->GetPawn());
    if(!Pawn||!Pawn->Run||!Pawn->Run->Initialized)return;
    int32 W=0,H=0;
    Controller->GetViewportSize(W,H);
    if(W>0&&H>0)SetLens(Pawn->Run->Eye,double(W)/H,View);
}

AAirshiftGameMode::AAirshiftGameMode(){
    DefaultPawnClass=AAirshiftPawn::StaticClass();
    PlayerControllerClass=AAirshiftPilot::StaticClass();
    HUDClass=AAirshiftHUD::StaticClass();
    bStartPlayersAsSpectators=false;
}
AAirshiftPawn::AAirshiftPawn(){
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("FlightReference"));
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    bFindCameraComponentWhenViewTarget=false;
    SetCanBeDamaged(false);
    SetReplicates(false);
}
void AAirshiftPawn::BeginPlay(){
    Super::BeginPlay();
    Run=MakeShared<FAirshiftRun>();
    Run->Begin(this);
}
void AAirshiftPawn::Tick(float Seconds){
    Super::Tick(Seconds);
    if(Run)Run->Frame(Seconds);
}
void AAirshiftPawn::CalcCamera(float Seconds,FMinimalViewInfo& View){
    if(!Run||!Run->Initialized){Super::CalcCamera(Seconds,View);return;}
    const auto& C=Run->Eye;
    const double Aspect=Run->Aspect();
    SetLens(C,Aspect,View);
    View.PostProcessBlendWeight=1;
    auto& Post=View.PostProcessSettings;
    Post.bOverride_AutoExposureBias=true;Post.AutoExposureBias=0;
    Post.bOverride_AutoExposureMethod=true;Post.AutoExposureMethod=AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;Post.AutoExposureApplyPhysicalCameraExposure=false;
    Post.bOverride_AutoExposureMinBrightness=true;Post.AutoExposureMinBrightness=1;
    Post.bOverride_AutoExposureMaxBrightness=true;Post.AutoExposureMaxBrightness=1;
    Post.bOverride_MotionBlurAmount=true;Post.MotionBlurAmount=Run->Audit.Blur?.5f:0.f;
}
void AAirshiftPawn::EndPlay(const EEndPlayReason::Type Reason){
    if(Run){Run->End();Run.Reset();}
    Resources.Empty();
    Super::EndPlay(Reason);
}
void AAirshiftPilot::SetupInputComponent(){Super::SetupInputComponent();}
bool AAirshiftPilot::InputKey(const FInputKeyEventArgs& Params){
    bool Used=false;
    if(auto* P=Cast<AAirshiftPawn>(GetPawn());P&&P->Run)Used=P->Run->CaptureInput(Params);
    // Consume Airshift's mapped keys before Development's debug bindings
    // (in particular F1..F7) can toggle a render mode while navigating.
    return Used||Super::InputKey(Params);
}
void AAirshiftHUD::DrawHUD(){
    Super::DrawHUD();
    if(!Canvas||!PlayerOwner)return;
    if(auto* P=Cast<AAirshiftPawn>(PlayerOwner->GetPawn());P&&P->Run)P->Run->Hud(this);
}

namespace {
int WinKey(const FKey& K){
    if(K==EKeys::LeftMouseButton)return 1;
    if(K==EKeys::RightMouseButton)return 2;
    if(K==EKeys::MiddleMouseButton)return 4;
    if(K==EKeys::ThumbMouseButton)return 5;
    if(K==EKeys::ThumbMouseButton2)return 6;
    if(K==EKeys::BackSpace)return 8;
    if(K==EKeys::LeftShift)return 160;
    if(K==EKeys::RightShift)return 161;
    if(K==EKeys::LeftControl)return 162;
    if(K==EKeys::RightControl)return 163;
    if(K==EKeys::LeftAlt)return 164;
    if(K==EKeys::RightAlt)return 165;
    const uint32* Code=nullptr,*Letter=nullptr;
    FInputKeyManager::Get().GetCodesFromKey(K,Code,Letter);
    if(Code&&*Code<256)return int(*Code);
    if(Letter&&*Letter<128)return FChar::ToUpper(TCHAR(*Letter));
    return 0;
}
}
bool FAirshiftRun::CaptureInput(const FInputKeyEventArgs& P){
    if(!Initialized||(Audit.Enabled&&!P.IsSimulatedInput()))return false;
    const auto& K=P.Key;
    const double EventTime=!Audit.Enabled&&P.EventTimestamp?FPlatformTime::ToSeconds64(P.EventTimestamp):0.;
    if(P.IsGamepad())Input.padDevice(P.InputDevice.GetId());
    if(P.Event==IE_Axis){
        const double Amt=P.AmountDepressed;
        if(K==EKeys::MouseX)Input.move(Amt,0.,EventTime);
        else if(K==EKeys::MouseY)Input.move(0.,-Amt,EventTime);
        else if(K==EKeys::Gamepad_LeftX)Input.lx=Amt;
        else if(K==EKeys::Gamepad_LeftY)Input.ly=Amt;
        else if(K==EKeys::Gamepad_RightX)Input.rx=Amt;
        else if(K==EKeys::Gamepad_RightY)Input.ry=Amt;
        else if(K==EKeys::Gamepad_LeftTriggerAxis)Input.lt=Amt;
        else if(K==EKeys::Gamepad_RightTriggerAxis)Input.rt=Amt;
        else return false;
        if(P.IsGamepad())Input.connected=true;
        if(std::abs(Amt)>.0001&&P.EventTimestamp)Audit.InputTime=int64(P.EventTimestamp);
        return true;
    }
    if(P.Event==IE_Repeat)return true;
    const bool Down=P.Event!=IE_Released;
    if(K==EKeys::MouseScrollUp||K==EKeys::MouseScrollDown){
        if(Down)Input.wheel+=K==EKeys::MouseScrollUp?1:-1;
        return true;
    }
    if(Down&&P.EventTimestamp)Audit.InputTime=int64(P.EventTimestamp);
    if(P.IsGamepad()){
        Input.connected=true;
        unsigned B=0;
        if(K==EKeys::Gamepad_DPad_Up)B=1;
        if(K==EKeys::Gamepad_DPad_Down)B=2;
        if(K==EKeys::Gamepad_DPad_Left)B=4;
        if(K==EKeys::Gamepad_DPad_Right)B=8;
        if(K==EKeys::Gamepad_Special_Right)B=16;
        if(K==EKeys::Gamepad_Special_Left)B=32;
        if(K==EKeys::Gamepad_LeftThumbstick)B=64;
        if(K==EKeys::Gamepad_RightThumbstick)B=128;
        if(K==EKeys::Gamepad_LeftShoulder)B=256;
        if(K==EKeys::Gamepad_RightShoulder)B=512;
        if(K==EKeys::Gamepad_FaceButton_Bottom)B=4096;
        if(K==EKeys::Gamepad_FaceButton_Right)B=8192;
        if(K==EKeys::Gamepad_FaceButton_Left)B=16384;
        if(K==EKeys::Gamepad_FaceButton_Top)B=32768;
        Input.padButton(B,Down);
        if(B==16)Input.key(27,Down);
        if(Page!=EFlightPage::Fly){
            const int Id=B==4096?13:B==8192?27:B==1?38:B==2?40:B==4?37:B==8?39:B==256?33:B==512?34:0;
            if(Id)Input.key(Id,Down);
        }
        return B!=0;
    }
    const int Vk=WinKey(K);
    if(Vk)Input.key(Vk,Down,EventTime);
    return Vk!=0;
}
