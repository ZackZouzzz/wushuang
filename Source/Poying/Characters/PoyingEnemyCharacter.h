#pragma once

#include "CoreMinimal.h"
#include "Characters/PoyingCharacterBase.h"
#include "Data/PoyingEnemyDataAsset.h"
#include "PoyingEnemyCharacter.generated.h"

class UAnimSequence;

USTRUCT(BlueprintType)
struct FPoyingHitRequest
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    TObjectPtr<AActor> Attacker = nullptr;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    FVector HitLocation = FVector::ZeroVector;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    FVector KnockbackDir = FVector::ForwardVector;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    int32 Damage = 1;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    float KnockbackSpeedCm = 190.f;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    float LaunchVerticalSpeedCm = 0.f;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    bool bBreaksFrontalShield = false;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    bool bHeavyImpact = false;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    bool bIgnoreBossPoise = false;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    bool bSurgePowered = false;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    float PoiseDamage = 15.f;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    float HitStopSec = 0.f;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    float MicroShakeCm = 3.5f;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    float TorsoSnapDeg = 20.f;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    bool bDelayLaunch = true;

    UPROPERTY(BlueprintReadWrite, Category = "Poying|Combat")
    FVector SlashTangentDir = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct FPoyingHitResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Combat")
    bool bBlockedByShield = false;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Combat")
    bool bGuardBroken = false;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Combat")
    bool bBossPoiseAbsorbed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Combat")
    bool bKilled = false;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Combat")
    int32 FinalDamage = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingEnemyDefeated, APoyingEnemyCharacter*, DefeatedEnemy);

UCLASS()
class POYING_API APoyingEnemyCharacter : public APoyingCharacterBase
{
    GENERATED_BODY()

public:
    APoyingEnemyCharacter();

    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    FPoyingHitResult ReceiveBladeHit(const FPoyingHitRequest& Request);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void ApplyParryStagger(const FVector& PushDirection, float StunDuration = 1.15f);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void ReceiveExecutionFinisher(AActor* Attacker, int32 ExecutionDamage, const FVector& LaunchImpulse);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void SetAttackTelegraphActive(bool bActive);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void ExecuteTelegraphedAttack();

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void StartTelegraphedAttack(float FallbackWindupSeconds = 0.65f);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void StartBossChargeRush(const FVector& TargetLocation);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void StartBossJumpSlam(const FVector& TargetLocation);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void SetVulnerableWindow(float DurationSeconds) { VulnerableRemaining = FMath::Max(VulnerableRemaining, DurationSeconds); }

    UFUNCTION(BlueprintCallable, Category = "Poying|AI")
    void TriggerMoraleRout();

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsGuardBroken() const { return GuardBrokenRemaining > 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsVulnerable() const { return VulnerableRemaining > 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsStunned() const { return StunRemaining > 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsKnockedDown() const { return KnockdownRemaining > 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|AI")
    bool IsRouting() const { return bIsRouting; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsAttackTelegraphActive() const { return bAttackTelegraphActive; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsBossCharging() const { return bBossChargingWindup || BossChargeActiveRemaining > 0.f || bBossJumpSlamActive; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsBossJumpSlamming() const { return bBossJumpSlamActive; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    EPoyingEnemyKind GetEnemyKind() const { return EnemyData ? EnemyData->EnemyKind : EPoyingEnemyKind::Infantry; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    float GetPoisePercent() const { return MaxPoise > KINDA_SMALL_NUMBER ? FMath::Clamp(CurrentPoise / MaxPoise, 0.f, 1.f) : 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    float GetHealthRatio() const { return MaxHP > 0 ? static_cast<float>(CurrentHP) / static_cast<float>(MaxHP) : 0.f; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsExecutable() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Pool")
    bool IsManagedByPool() const { return bManagedByPool; }

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    void SetManagedByPool(bool bManaged) { bManagedByPool = bManaged; }

    UFUNCTION(BlueprintPure, Category = "Poying|Pool")
    bool IsDormantInPool() const { return bDormantInPool; }

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    void ActivateFromPool(const FVector& Location, const FRotator& Rotation);

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    void DeactivateToPool();

    UPROPERTY(BlueprintAssignable, Category = "Poying|Events")
    FOnPoyingEnemyDefeated OnEnemyDefeated;

protected:
    virtual void BeginPlay() override;
    void ApplyEnemyDataAsset();
    void InitPoiseForRole();
    void ApplyRoleVisuals();
    void PlayMontageSafe(UAnimMontage* Montage);
    void UpdateEnemyAnimation();

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> IdleAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> WalkAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> RunAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> AttackAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> HitAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    TObjectPtr<UPoyingEnemyDataAsset> EnemyData;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    bool bHasFrontalShield = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    bool bHasAttackPoise = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    float KnockbackResistance = 1.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Enemy", meta = (ClampMin = "1.0"))
    float MaxPoise = 15.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Enemy", meta = (ClampMin = "1.0"))
    float BossJumpSlamCooldown = 9.5f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    float CurrentPoise = 15.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    float GuardBrokenRemaining = 0.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    float VulnerableRemaining = 0.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    float StunRemaining = 0.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    float KnockdownRemaining = 0.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|AI")
    bool bIsRouting = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    bool bAttackTelegraphActive = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Enemy")
    TSubclassOf<class APoyingProjectile> ArcherProjectileClass;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ShieldVisualMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ForgedIronWeaponMID;

private:
    void HandleEnemyDeath();
    void HandlePoolReturnTimerExpired();

    bool bManagedByPool = false;
    bool bDormantInPool = false;
    FTimerHandle PoolReturnTimerHandle;
    float FallbackTelegraphRemaining = 0.f;
    bool bBossChargingWindup = false;
    float BossChargeWindupRemaining = 0.f;
    float BossChargeActiveRemaining = 0.f;
    FVector BossChargeDir = FVector::ForwardVector;
    bool bBossChargeHitHero = false;
    bool bBossJumpSlamActive = false;
    float BossJumpSlamWindupTimer = 0.f;
    float BossJumpSlamCooldownRemaining = 0.f;
    FVector BossJumpSlamTargetLoc = FVector::ZeroVector;
    bool bBossNextPhase2SpecialIsJumpSlam = true;
    float TimeSinceLastHit = 0.f;
    float AirJuggleFloatTimer = 0.f;
    bool bChainKnockedThisFlight = false;
    TWeakObjectPtr<UAnimSequence> ActiveEnemyAnim;

    FVector CachedBaseMeshRelLoc = FVector::ZeroVector;
    FRotator CachedBaseMeshRelRot = FRotator::ZeroRotator;
    float EnemyHitStopRemaining = 0.f;
    float EnemyMicroShakeElapsed = 0.f;
    float EnemyMicroShakeAmpCm = 0.f;
    FVector EnemyMicroShakeDir = FVector::RightVector;
    bool bHasPendingDelayedLaunch = false;
    FVector PendingLaunchVelocity = FVector::ZeroVector;
    FRotator HitTorsoLeanOffset = FRotator::ZeroRotator;
    bool bHasActiveHitTorsoLean = false;
    float CurrentKnockdownPitchDeg = 0.f;
};
