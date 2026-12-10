#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Data/PoyingVfxDataAsset.h"
#include "PoyingVfxPoolSubsystem.generated.h"

class APoyingSlashArcActor;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EPoyingVfxQualityTier : uint8
{
    Hero           = 0 UMETA(DisplayName = "Hero"),
    EliteBoss      = 1 UMETA(DisplayName = "Elite / Boss"),
    RegularSoldier = 2 UMETA(DisplayName = "Regular Soldier")
};

UCLASS()
class POYING_API UPoyingVfxPoolSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    APoyingSlashArcActor* SpawnPooledSlashArc(
        AActor* OwnerActor,
        const FTransform& SpawnTransform,
        const FPoyingSlashArcSpec& Spec,
        const FPoyingVfxDebugOverrides& DebugOverrides,
        UMaterialInterface* MasterMaterial = nullptr,
        EPoyingVfxQualityTier QualityTier = EPoyingVfxQualityTier::Hero);

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    APoyingSlashArcActor* SpawnPooledShockwave(
        AActor* OwnerActor,
        const FVector& WorldLocation,
        float MaxRadiusCm,
        float LifetimeSec,
        const FLinearColor& RingColor,
        float EmissiveIntensity = 3.6f,
        UMaterialInterface* MasterMaterial = nullptr,
        EPoyingVfxQualityTier QualityTier = EPoyingVfxQualityTier::Hero);

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    APoyingSlashArcActor* SpawnPooledHitSpark(
        AActor* OwnerActor,
        const FVector& WorldLocation,
        const FVector& ImpactNormal,
        const FVector& SwingDirection,
        const FLinearColor& PrimaryColor,
        const FLinearColor& CoreColor,
        float ScaleMultiplier = 1.0f,
        UMaterialInterface* MasterMaterial = nullptr,
        EPoyingVfxQualityTier QualityTier = EPoyingVfxQualityTier::Hero);

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    APoyingSlashArcActor* SpawnPooledGroundImpact(
        AActor* OwnerActor,
        const FVector& GroundOrigin,
        const FVector& ForwardDir,
        float RadiusCm = 240.f,
        float DurationSec = 0.55f,
        UMaterialInterface* MasterMaterial = nullptr,
        EPoyingVfxQualityTier QualityTier = EPoyingVfxQualityTier::Hero);

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    APoyingSlashArcActor* SpawnPooledDragonSpiral(
        AActor* FollowOwner,
        float RadiusCm,
        float DurationSec,
        const FPoyingVfxDebugOverrides& DebugOverrides,
        UMaterialInterface* MasterMaterial = nullptr,
        EPoyingVfxQualityTier QualityTier = EPoyingVfxQualityTier::Hero);

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    void CancelActiveVfxForOwner(AActor* OwnerActor);

    UFUNCTION(BlueprintPure, Category = "Poying|VFX")
    int32 GetActiveVfxCount() const;

    UFUNCTION(BlueprintPure, Category = "Poying|VFX")
    int32 GetPoolCapacity() const { return MaxPoolSize; }

    static constexpr int32 MaxPoolSize = 32;
    static constexpr float MaxNonHeroDistanceCm = 3500.f;
    static constexpr double HitSparkCoalesceWindowSec = 0.04;
    static constexpr float HitSparkCoalesceRadiusCm = 220.f;

private:
    APoyingSlashArcActor* AcquireActor(EPoyingVfxQualityTier QualityTier);
    bool IsWithinDistanceBudget(const FVector& WorldLocation, EPoyingVfxQualityTier QualityTier) const;

    UPROPERTY(Transient)
    TArray<TObjectPtr<APoyingSlashArcActor>> Pool;

    double LastHitSparkWorldTime = -10.0;
    FVector LastHitSparkLocation = FVector::ZeroVector;
    TWeakObjectPtr<APoyingSlashArcActor> LastHitSparkActor;
};
