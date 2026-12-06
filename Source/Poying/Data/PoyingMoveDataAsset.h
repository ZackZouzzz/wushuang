#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PoyingMoveDataAsset.generated.h"

class UAnimMontage;
class UNiagaraSystem;
class USoundBase;

UENUM(BlueprintType)
enum class EPoyingMoveType : uint8
{
    Idle    UMETA(DisplayName = "Idle"),
    Light   UMETA(DisplayName = "Light Slash 1 (J)"),
    Return  UMETA(DisplayName = "Light Slash 2 (J-J)"),
    Chop    UMETA(DisplayName = "Light Finisher (J-J-J)"),
    Lift    UMETA(DisplayName = "Guard-Break Lift (J-K)"),
    Sweep   UMETA(DisplayName = "Opening Sweep (K)"),
    Whirl   UMETA(DisplayName = "300-Deg Whirl (J-J-K)"),
    AirSlam UMETA(DisplayName = "Aerial Ground Slam (Lift-K)"),
    Guard   UMETA(DisplayName = "Guard / Parry (E)"),
    Musou         UMETA(DisplayName = "Musou Frenzy (L/U)"),
    Dodge         UMETA(DisplayName = "Dodge / Just Dodge (Space)"),
    Light4        UMETA(DisplayName = "Light Slash 4 (N4)"),
    Light5        UMETA(DisplayName = "Light Slash 5 (N5)"),
    Light6        UMETA(DisplayName = "Light Finisher 6 (N6)"),
    C3_Rush       UMETA(DisplayName = "C3 Rush Strike (J-J-K)"),
    C5_LaunchWave UMETA(DisplayName = "C5 Launch Wave (J-J-J-J-K)"),
    C6_Finisher   UMETA(DisplayName = "C6 Wide Finisher (N5/N6-K)")
};

UCLASS(BlueprintType)
class POYING_API UPoyingMoveDataAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move")
    EPoyingMoveType MoveType = EPoyingMoveType::Light;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
    TObjectPtr<UAnimMontage> Montage;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.1"))
    float PlayRate = 1.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
    int32 BaseDamage = 1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
    float KnockbackSpeedCm = 190.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
    float LaunchVerticalSpeedCm = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
    bool bBreaksFrontalShield = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
    bool bHeavyCommit = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
    bool bCanDeflectProjectiles = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
    float WindupTime = 0.08f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
    float ActiveTime = 0.12f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
    float RecoveryTime = 0.20f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0", ClampMax = "360.0"))
    float AttackAngleDeg = 140.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
    float PoiseDamage = 15.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
    int32 MaxHitTargets = 0;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
    bool bHasSuperArmor = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
    bool bPullsInward = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.0"))
    float BaseHitstopMs = 26.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.0"))
    float MaxSweepHitstopMs = 42.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.0"))
    float MusouGainPerHit = 9.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
    TObjectPtr<UNiagaraSystem> BladeTrailFX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
    TObjectPtr<USoundBase> SwingSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
    TObjectPtr<USoundBase> HitSound;
};
