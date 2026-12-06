#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PoyingEnemyDataAsset.generated.h"

class UAnimMontage;
class USkeletalMesh;
class UStaticMesh;

UENUM(BlueprintType)
enum class EPoyingEnemyKind : uint8
{
    Infantry UMETA(DisplayName = "Infantry (步兵)"),
    Shield   UMETA(DisplayName = "Shieldman (持盾兵)"),
    Archer   UMETA(DisplayName = "Archer (弓手)"),
    Captain  UMETA(DisplayName = "Banner Captain (营旗队长)"),
    General  UMETA(DisplayName = "Camp General (中军守将)")
};

UCLASS(BlueprintType)
class POYING_API UPoyingEnemyDataAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    EPoyingEnemyKind EnemyKind = EPoyingEnemyKind::Infantry;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
    int32 MaxHP = 3;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats")
    bool bHasFrontalShield = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats")
    bool bHasAttackPoise = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.1", ClampMax = "1.0"))
    float KnockbackResistance = 1.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "50.0"))
    float MoveSpeedCm = 108.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "50.0"))
    float EngageDistanceCm = 125.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<USkeletalMesh> SkeletalMesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UStaticMesh> WeaponMesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UStaticMesh> ShieldMesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
    TObjectPtr<UAnimMontage> LightHitReactMontage;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
    TObjectPtr<UAnimMontage> HeavyKnockbackMontage;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
    TObjectPtr<UAnimMontage> GuardBreakMontage;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
    TObjectPtr<UAnimMontage> PrimaryAttackMontage;
};
