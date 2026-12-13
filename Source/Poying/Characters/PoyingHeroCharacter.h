#pragma once

#include "CoreMinimal.h"
#include "Characters/PoyingCharacterBase.h"
#include "Data/PoyingMoveDataAsset.h"
#include "InputActionValue.h"
#include "PoyingHeroCharacter.generated.h"

class UAnimSequence;
class APoyingEnemyCharacter;
class USpringArmComponent;
class UCameraComponent;
class UInputMappingContext;
class UInputAction;
class UNavigationInvokerComponent;
class UPoyingCombatComponent;
class UPoyingBladeTraceComponent;
class UPoyingBoonComponent;
class UPoyingAudioComponent;
class UPoyingVfxComponent;
class UPoyingWeaponDataAsset;
class UPoyingPauseSettingsWidget;
class UPoyingVfxDebugWidget;
class UPoyingHitFeelDebugWidget;

UENUM(BlueprintType)
enum class EPoyingWeaponStyle : uint8
{
    Guandao     UMETA(DisplayName = "Guandao (青龙长刀)"),
    TwinHalberd UMETA(DisplayName = "Twin Halberd (烈风双戟)")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPoyingExecutionFinisher, AActor*, ExecutedTarget, const FText&, CalloutText);

UCLASS()
class POYING_API APoyingHeroCharacter : public APoyingCharacterBase
{
    GENERATED_BODY()

public:
    APoyingHeroCharacter();

    virtual void Tick(float DeltaSeconds) override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void ToggleWeaponStyle();

    UFUNCTION(BlueprintCallable, Category = "Poying|LockOn")
    void ToggleHardLockOn();

    UFUNCTION(BlueprintCallable, Category = "Poying|LockOn")
    void ClearHardLockOn();

    UFUNCTION(BlueprintPure, Category = "Poying|LockOn")
    AActor* GetHardLockTarget() const { return HardLockTarget.Get(); }

    UFUNCTION(BlueprintPure, Category = "Poying|LockOn")
    AActor* FindSoftLockTarget(float SearchRadiusCm = 420.f, float HalfConeDeg = 55.f) const;

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    EPoyingWeaponStyle GetWeaponStyle() const { return WeaponStyle; }

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    bool ReceiveEnemyHit(int32 Damage, const FVector& AttackerLocation);

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsHurtInvulnerable() const { return HurtInvulnRemaining > 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool HasExecutableEnemyNearby() const;

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    bool TryExecuteBrokenEnemy();

    UPROPERTY(BlueprintAssignable, Category = "Poying|Events")
    FOnPoyingExecutionFinisher OnExecutionFinisher;

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    UPoyingCombatComponent* GetCombatComponent() const { return CombatComponent.Get(); }

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void ActivateValorBuff(float DurationSeconds);

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsValorBuffActive() const { return ValorBuffTimer > 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    float GetValorDamageMultiplier() const { return ValorBuffTimer > 0.f ? 1.25f : 1.0f; }

    UFUNCTION(BlueprintCallable, Category = "Poying|Mount")
    void ToggleMount();

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    void ToggleVfxDebugPanel();

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void ToggleHitFeelDebugPanel();

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void TriggerSelectiveHitStop(float DurationSeconds);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void TriggerDirectionalImpactCamera(const FVector& SlashDir, bool bHeavy, bool bMusou, float ComboSign);

    UFUNCTION(BlueprintPure, Category = "Poying|Mount")
    bool IsMounted() const { return bIsMounted; }

    void RefreshMovementSpeed();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    void HandleMove(const FInputActionValue& Value);
    void HandleLook(const FInputActionValue& Value);
    void HandleLightAttack();
    void HandleHeavyAttack();
    void PerformMidAirHoverSlash();
    void TriggerAirborneJumpCleave();
    void ResetAirborneJuggleState();
    void HandleJump();
    void HandleDodge();
    void HandleGuard();
    void HandleMusou();
    void HandleToggleDebugBlade();
    void HandleResetDrill();
    void HandleToggleDrillPreset();
    void HandleTogglePause();
    void UpdateHardLockCamera(float DeltaSeconds);
    void UpdateCharacterAnimation(float DeltaSeconds);
    bool HasClearLineOfSight(const AActor* Target) const;
    void ApplyActiveWeaponSetup();
    void SetMounted(bool bNewMounted);
    void InitializeWarhorseVisuals();
    void ApplyMountVisualOffsets(bool bMounted);
    void UpdateMountedCavalry(float DeltaSeconds);
    void TriggerTrampleCameraShake(float Magnitude, float DurationSeconds);
    void UpdateTrampleCameraShake(float DeltaSeconds);
    APoyingEnemyCharacter* FindExecutableEnemy(float MaxRangeCm = 360.f) const;
    void RefreshExecutableEnemyCache();
    void UpdateExecutionCinematic(float RealDelta);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Camera")
    TObjectPtr<USpringArmComponent> CameraBoom;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Camera")
    TObjectPtr<UCameraComponent> FollowCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Combat")
    TObjectPtr<UPoyingCombatComponent> CombatComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Combat")
    TObjectPtr<UPoyingBladeTraceComponent> BladeTraceComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Combat")
    TObjectPtr<UPoyingBoonComponent> BoonComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<UPoyingAudioComponent> AudioComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UPoyingVfxComponent> VfxComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<USceneComponent> WarhorseRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseBodyMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseBardingMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseSaddleMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseNeckMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseHeadMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseHeadArmorMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseManeMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseTailMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseLegFLMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseLegFRMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseLegBLMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Mount")
    TObjectPtr<UStaticMeshComponent> WarhorseLegBRMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Navigation")
    TObjectPtr<UNavigationInvokerComponent> HeroNavInvoker;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> WarhorseCoatMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> WarhorseBardingMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> WarhorseManeMID;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Weapons")
    TObjectPtr<UPoyingWeaponDataAsset> GuandaoWeaponData;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Weapons")
    TObjectPtr<UPoyingWeaponDataAsset> TwinHalberdWeaponData;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> IdleAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> WalkAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> RunAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> LightAttackAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> LightAttackAnim2;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> LightAttackAnim3;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> HeavyAttackAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TMap<EPoyingMoveType, TObjectPtr<UAnimSequence>> GuandaoMoves;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> GuandaoWalk;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> GuandaoRun;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> GuandaoJump;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TArray<TObjectPtr<UAnimSequence>> GuandaoAirCombo;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> GuardBreakAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> JumpAttackAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> DodgeAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> MusouAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> HitReactAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> DeathAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputMappingContext> CombatMappingContext;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> MoveAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> LookAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> LightAttackAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> HeavyAttackAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> DodgeAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> GuardAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> MusouAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ToggleLockAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ToggleWeaponStyleAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ToggleDebugBladeAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ResetDrillAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ToggleDrillPresetAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> PauseAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Movement")
    float WalkSpeedCm = 265.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Movement")
    float SprintSpeedCm = 600.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Movement")
    float GuandaoMoveSpeedCm = 400.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Movement")
    float TwinHalberdMoveSpeedCm = 445.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Mount")
    float MountedMoveSpeedCm = 960.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Mount")
    float MountRiderZOffsetCm = 88.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Mount")
    float TrampleMinSpeedCm = 520.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Mount")
    float TrampleRadiusCm = 150.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Mount")
    int32 TrampleDamage = 18;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Mount")
    float TrampleEnemyCooldownSeconds = 0.32f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Mount")
    bool bIsMounted = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Camera")
    float MinCameraPitchDeg = -35.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Camera")
    float MaxCameraPitchDeg = 55.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|LockOn")
    float HardLockMaxRangeCm = 1600.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|LockOn")
    float HardLockCameraInterpSpeed = 8.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Combat")
    EPoyingWeaponStyle WeaponStyle = EPoyingWeaponStyle::Guandao;

private:
    UAnimSequence* SelectGuandaoPose(EPoyingMoveType Move, bool bFalling, float Speed, float& Phase, float& Rate) const;
    bool bUseGuandaoGrip = false;
    void UpdateGuandaoGrip();
    void RestoreGuandaoGrip();
    TOptional<FTransform> PreGuandaoWeaponTransform;

    TWeakObjectPtr<AActor> HardLockTarget;
    TWeakObjectPtr<UPoyingPauseSettingsWidget> ActivePauseWidget;
    TWeakObjectPtr<UPoyingVfxDebugWidget> ActiveVfxDebugWidget;
    UPROPERTY(Transient)
    TObjectPtr<UPoyingHitFeelDebugWidget> HitFeelDebugWidget;
    TWeakObjectPtr<UAnimSequence> ActivePlayedAnim;
    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> LastCombatAnim;
    EPoyingMoveType LastAnimMove = EPoyingMoveType::Idle;
    float AttackFollowThroughTimer = 0.f;
    float LastCombatAnimPlayRate = 1.0f;
    bool bAirPlungeActive = false;
    float AirPlungeAnimTimer = 0.f;
    float AirHoverTimer = 0.f;
    float AirSlashAnimTimer = 0.f;
    float AirWeaponPoseTimer = 0.f;
    int32 AirComboStep = 0;
    uint64 LastJumpHandledFrame = 0;
    uint64 LastDodgeHandledFrame = 0;
    float HurtInvulnRemaining = 0.f;
    float HitReactAnimTimer = 0.f;
    float ValorBuffTimer = 0.f;
    float BaseMoveSpeedCm = 400.f;
    bool bSprintToggled = false;
    bool bIsSprinting = false;
    float ShiftHoldDuration = 0.f;
    float FeverAuraDrawTimer = 0.06f;

    float CachedSkelMeshBaseZ = -88.f;
    float CachedBodyBaseZ = -5.f;
    float CachedHeadBaseZ = 68.f;
    float CachedShouldersBaseZ = 34.f;
    float CachedHelmetCrestBaseZ = 92.f;
    float CachedWeaponPivotBaseZ = 18.f;
    float WarhorseBaseZ = -88.f;
    float GallopAnimPhase = 0.f;
    float HoofDustTimer = 0.f;
    float TrampleShakeRemaining = 0.f;
    float TrampleShakeDuration = 0.f;
    float TrampleShakeMagnitude = 0.f;
    TMap<TWeakObjectPtr<AActor>, float> TrampleCooldownMap;

    TWeakObjectPtr<APoyingEnemyCharacter> CachedExecutableTarget;
    bool bHasExecutableEnemyNearby = false;
    float ExecutableScanTimer = 0.10f;
    float ExecutionSlowMoRemaining = 0.f;
    float ExecutionAnimRemaining = 0.f;
    float BaseHeroCameraFov = 75.f;
    float ExecutionFovOffset = 0.f;
    void UpdateGuandaoFraming(float DeltaSeconds);
    FRotator GuandaoFraming = FRotator::ZeroRotator;
    float GuandaoFovOffset = 0.f;

    float HeroHitStopRemaining = 0.f;
    float BaseCameraFov = 75.f;
    FVector BaseCameraBoomSocketOffset = FVector(0.f, 0.f, 65.f);
    FRotator BaseFollowCameraRelRot = FRotator::ZeroRotator;
    FVector CameraPunchOffset = FVector::ZeroVector;
    float CameraFovKick = 0.f;
    float CameraRollKick = 0.f;
    bool bHasActiveImpactCamera = false;
};
