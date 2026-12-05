#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "ArenaMesh.h"
#include "CampGameMode.generated.h"

class UProceduralMeshComponent;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UInputAction;
class UEnhancedInputComponent;
class UInputMappingContext;
class UEnhancedInputLocalPlayerSubsystem;
class UCampTrainingProfile;

UCLASS()
class ACampPawn : public APawn
{
    GENERATED_BODY()
public:
    ACampPawn();
    void BeginPlay() override;
    void Tick(float DeltaSeconds) override;
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void UnPossessed() override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    camp::Training Game{camp::GameMode::Campaign};
    bool bTrainingPaused = false;
    bool bMuted = false;
    bool bShowBlade = false;
private:
    UPROPERTY(EditAnywhere, Category="Training") TObjectPtr<UCampTrainingProfile> TrainingProfile;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Controls;
    UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> LocalInput;
    float CameraShakeScale = 1;
    void ReleaseControls();
    void RequestCombatAction(camp::Key Key);
    void ResetDrill();
    void RetryOrReset();
    void CycleGameMode();
    void ToggleWeaponStyle();
    void ToggleLockTarget();
    void TogglePause();
    void ToggleSound();
    void ToggleBlade();
    void UpdateCamera();
    void DrawBladeWindow() const;
    UPROPERTY() TObjectPtr<UCameraComponent> FollowCamera;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Terrain;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Fighters;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TMap<int32,TObjectPtr<UMaterialInstanceDynamic>> Palette;
    camp::Mesh Characters;
    double Accumulator = 0;
    void DrawMesh(UProceduralMeshComponent* Target, const camp::Mesh& Mesh);
    void PlayFeedback(int Kind);
};

UCLASS()
class ACampHUD : public AHUD
{
    GENERATED_BODY()
public:
    void DrawHUD() override;
};

UCLASS()
class ACampGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ACampGameMode();
};

