#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "AirshiftGameMode.generated.h"

struct FAirshiftRun;

// A resize request can force a synchronous draw between simulation ticks.
// Always derive this draw's lens from its own viewport, including that redraw.
UCLASS(Transient)
class AIRSHIFT_API UAirshiftLocalPlayer : public ULocalPlayer
{
    GENERATED_BODY()
public:
    virtual void GetViewPoint(FMinimalViewInfo& OutViewInfo) const override;
};

UCLASS()
class AIRSHIFT_API AAirshiftGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AAirshiftGameMode();
};

UCLASS()
class AIRSHIFT_API AAirshiftPilot : public APlayerController
{
    GENERATED_BODY()
public:
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    virtual void SetupInputComponent() override;
};

UCLASS()
class AIRSHIFT_API AAirshiftPawn : public APawn
{
    GENERATED_BODY()
public:
    AAirshiftPawn();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    TSharedPtr<FAirshiftRun> Run;

    // Keep runtime-only textures and material instances visible to GC.
    UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Resources;
};

UCLASS()
class AIRSHIFT_API AAirshiftHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    UCanvas* FlightCanvas() const { return Canvas.Get(); }
};
