#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/PoyingCombatTypes.h"
#include "Core/PoyingComboGraph.h"
#include "Core/PoyingHitFeelConfig.h"
#include "Data/PoyingMoveDataAsset.h"
#include "Data/PoyingWeaponDataAsset.h"
#include "PoyingCombatComponent.generated.h"

class APoyingHeroCharacter;
class APoyingEnemyCharacter;
class UCameraComponent;
class USpringArmComponent;
class UPoyingBladeTraceComponent;
class UPoyingBoonComponent;

UENUM(BlueprintType)
enum class EPoyingCombatInput : uint8
{
    None,
    Light,
    Heavy,
    Dodge,
    Musou,
    Guard
};

UENUM(BlueprintType)
enum class EPoyingCalloutType : uint8
{
    None,
    JustDodge,
    Deflect,
    Explosion,
    GuardBreak,
    Parry,
    AirSlam,
    BossSlain,
    Milestone50,
    Milestone100
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingSwingStarted, EPoyingMoveType, MoveType);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingBladePulseState, bool, bWindowOpen);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPoyingCalloutTriggered, EPoyingCalloutType, Callout, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnPoyingHitConfirmed, AActor*, Target, int32, Damage, bool, bBlocked);

UCLASS(ClassGroup = (Poying), meta = (BlueprintSpawnableComponent))
class POYING_API UPoyingCombatComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPoyingCombatComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void SetActiveWeaponData(UPoyingWeaponDataAsset* NewWeaponData);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void QueueCombatInput(EPoyingCombatInput InputKey);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void SetComboWindowOpen(bool bOpen);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void SetSteeringWindowOpen(bool bOpen) { bSteeringWindowOpen = bOpen; }

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void OnMoveMontageEnded();

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void TriggerJustDodge();

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void TriggerPerfectParry(const FVector& AttackerLocation);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void AddMusou(float Amount);

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    EPoyingMoveType GetCurrentMove() const { return CurrentMove; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    float GetMusouPercent() const { return MusouGauge / MaxMusou; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    int32 GetComboCount() const { return ComboCount; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    int32 GetTotalKO() const { return TotalKO; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool HasSuperArmor() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsSteeringWindowOpen() const { return bSteeringWindowOpen; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsComboFeverActive() const { return bComboFeverActive; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsDashAttackActive() const { return bDashAttackActive; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsRiposteReady() const { return RiposteBuffTimer > 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    float GetMoveElapsedSeconds() const { return MoveElapsedSeconds; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    float GetComboHeatPercent() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsComboHeatPreserved() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsBladePulseWindowOpen() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    int32 GetCurrentAuraTier() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    float GetAuraAttackSpeedMultiplier() const { return CurrentAura.attackSpeedMult; }

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    bool TriggerSwitchCancelAttack();

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    bool TriggerLauncherUppercut();

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool HasLaunchFollowWindow() const { return LaunchFollowWindowTimer > 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsLaunchFollowWindowOpen() const { return LaunchFollowWindowTimer > 0.f; }

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    bool TryTriggerLaunchChaseJump();

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    int32 ExecuteMidAirHoverSlashSweep(int32 AirStep, float SweepRadiusCm = 270.f);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    int32 ExecuteAirPlungeLandingImpact(float SlamRadiusCm = 290.f);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void ResetComboOnDamage();

    const FPoyingHitFeelTuning& GetHitFeelTuning() const { return HitFeelTuning; }
    FPoyingHitFeelTuning& GetMutableHitFeelTuning() { return HitFeelTuning; }
    void SetHitFeelTuning(const FPoyingHitFeelTuning& NewTuning) { HitFeelTuning = NewTuning; }

    bool GetCurrentAttackCurveProgress(float& OutAlpha, bool& bOutHeavyOrCharge) const;
    bool IsTimedGuandaoAttack() const;
    bool IsTimedGuandaoMusou() const;
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnGuandaoMusouBeat, int32);
    FOnGuandaoMusouBeat OnGuandaoMusouBeat;
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnGuandaoWindup, EPoyingMoveType);
    FOnGuandaoWindup OnGuandaoWindup;
    float GetGuandaoClipProgress() const;
    float GetActivePhaseStartSeconds() const;
    float GetActivePhaseEndSeconds() const;
    bool IsFramedGuandaoMove() const;
    float GetCameraShakeScale() const;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Events")
    FOnPoyingSwingStarted OnSwingStarted;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Events")
    FOnPoyingBladePulseState OnBladePulseWindowChanged;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Events")
    FOnPoyingCalloutTriggered OnCalloutTriggered;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Events")
    FOnPoyingHitConfirmed OnHitConfirmed;

protected:
    UFUNCTION()
    void HandleBladeHitActor(AActor* HitActor, const FHitResult& HitResult);

    bool CanConsumeQueuedInputNow() const;
    void ExecuteMove(EPoyingCombatInput InputKey);
    bool HasAirborneEnemyNearby() const;
    void StartBossKillCam(float RealDurationSeconds = 0.45f, float GlobalDilation = 0.2f);
    void UpdateComboFeverState();
    void TriggerCameraFovKick(float KickDeltaDeg);
    void TriggerCameraShake(float MagnitudeCm, float DurationSeconds);
    void TickFallbackMove(float DeltaTime);
    void PerformFallbackSweepArc(const camp::Swing& SwingData, float LoRad, float HiRad, const FColor& TrailColor, float PrevAngleRad, float CurrAngleRad);
    EPoyingMoveType ResolveNextMove(EPoyingMoveType Previous, EPoyingCombatInput InputKey, bool bAirborneNearby) const;
    void RegisterComboHits(int32 AddedHits = 1);
    void SetBladePulseWindowState(bool bNewOpen);
    void RefreshBladePulseWindowState();

    void SpawnHeavyAuraBladeWave();
    void SpawnExBurstBladeWave();

    static camp::Swing GetBaseSwingData(EPoyingMoveType InMove, camp::HeroStyle Style);
    static camp::Swing GetSwingDataForMove(EPoyingMoveType InMove, camp::HeroStyle Style);
    static bool IsHeavyCommitMove(EPoyingMoveType InMove);
    static bool IsHeavyOrChargeMove(EPoyingMoveType InMove);
    static bool IsGroundedHeavyWaveMove(EPoyingMoveType InMove);
    static camp::Move ToCoreMove(EPoyingMoveType InMove);
    static EPoyingMoveType FromCoreMove(camp::Move InMove);
    static camp::Key ToCoreKey(EPoyingCombatInput InKey);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Combat")
    TObjectPtr<UPoyingWeaponDataAsset> ActiveWeaponData;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Combat")
    float InputBufferDuration = 0.22f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Combat")
    float MaxMusou = 100.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Combat")
    float ParryShockRadiusCm = 300.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|State")
    EPoyingMoveType CurrentMove = EPoyingMoveType::Idle;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|State")
    float MusouGauge = 0.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|State")
    int32 ComboCount = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|State")
    int32 TotalKO = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|State")
    bool bComboFeverActive = false;

private:
    TWeakObjectPtr<APoyingHeroCharacter> HeroOwner;
    TWeakObjectPtr<UCameraComponent> HeroCamera;
    TWeakObjectPtr<USpringArmComponent> HeroCameraBoom;
    TWeakObjectPtr<UPoyingBladeTraceComponent> BladeTrace;
    TWeakObjectPtr<UPoyingBoonComponent> BoonComp;

    FVector BaseCameraBoomTargetOffset = FVector::ZeroVector;
    float CameraShakeRemaining = 0.f;
    float CameraShakeDuration = 0.f;
    float CameraShakeMagnitude = 0.f;

    EPoyingCombatInput QueuedInput = EPoyingCombatInput::None;
    float InputBufferRemaining = 0.f;
    float PostAttackRecoveryTimer = 0.f;
    float MoveElapsedSeconds = 0.f;
    float PrevMoveElapsed = 0.f;
    float JustDodgeSurgeTimer = 0.f;
    float JustDodgeSlowMoTimer = 0.f;
    float RiposteBuffTimer = 0.f;
    float DashAttackWindowTimer = 0.f;
    float KillCamRemainingRealSeconds = 0.f;
    float BaseCameraFov = 75.f;
    float CurrentFovKickOffset = 0.f;

    // Musou Combo System (Wave 2): Dynamic Combo Heat, Gap-Closer, Switch-Cancel, Air Juggle & Blade Pulse EX
    camp::ComboHeatState ComboHeat{};
    camp::AuraStats CurrentAura{};
    float SprintTowardEnemyScanTimer = 0.f;
    bool bCachedMovingTowardEnemy = false;
    bool bComboHeatPreserved = false;

    float GapCloseTimer = 0.f;
    FVector GapCloseVelocity = FVector::ZeroVector;

    float SwitchCancelChainTimer = 0.f;
    float SwitchCancelWeaponPoseTimer = 0.f;
    bool bSwitchCancelChainReady = false;

    float LaunchFollowWindowTimer = 0.f;

    bool bBladePulseWindowCurrentlyOpen = false;
    bool bExBurstUsedThisChain = false;
    bool bExFinisherActive = false;
    bool bHeavyWaveSpawnedThisSwing = false;

    int32 CurrentSwingHits = 0;
    int32 FallbackMusouPhase = -1;
    float CurrentSwingHitstopUsedSec = 0.f;
    bool bFrozenOnceThisSwing = false;
    bool bComboWindowOpen = false;
    bool bSteeringWindowOpen = false;
    bool bSurgeActive = false;
    bool bDashAttackActive = false;
    bool bRiposteConsumedThisSwing = false;
    bool bUsingFallbackMoveTimer = false;

    FVector FallbackDodgeDir = FVector::ForwardVector;
    TSet<TWeakObjectPtr<AActor>> FallbackStruckActors;

    camp::FeedbackTiming CoreTiming{};
    FPoyingHitFeelTuning HitFeelTuning{};
};
