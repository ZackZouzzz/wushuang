#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Data/PoyingVfxDataAsset.h"
#include "PoyingSlashArcActor.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;

UENUM()
enum class EPoyingVfxActorMode : uint8
{
    Inactive,
    SlashArc,
    Shockwave,
    HitSpark,
    GroundImpact,
    DragonSpiral
};

UCLASS()
class POYING_API APoyingSlashArcActor : public AActor
{
    GENERATED_BODY()

public:
    APoyingSlashArcActor();

    virtual void Tick(float DeltaTime) override;

    void ActivateSlashArc(
        AActor* InOwner,
        const FTransform& SpawnTransform,
        const FPoyingSlashArcSpec& Spec,
        const FPoyingVfxDebugOverrides& DebugOverrides,
        UMaterialInterface* MasterMaterial);

    void ActivateShockwave(
        AActor* InOwner,
        const FVector& WorldLocation,
        float MaxRadiusCm,
        float LifetimeSec,
        const FLinearColor& RingColor,
        float EmissiveIntensity,
        UMaterialInterface* MasterMaterial);

    void ActivateHitSpark(
        AActor* InOwner,
        const FVector& WorldLocation,
        const FVector& ImpactNormal,
        const FVector& SwingDirection,
        const FLinearColor& PrimaryColor,
        const FLinearColor& CoreColor,
        float ScaleMultiplier,
        UMaterialInterface* MasterMaterial);

    void ActivateGroundImpact(
        AActor* InOwner,
        const FVector& GroundOrigin,
        const FVector& ForwardDir,
        float RadiusCm,
        float DurationSec,
        UMaterialInterface* MasterMat);

    void ActivateDragonSpiral(
        AActor* InFollowOwner,
        float RadiusCm,
        float DurationSec,
        UMaterialInterface* MasterMat,
        const FPoyingVfxDebugOverrides& Overrides);

    // Coalesce additional simultaneous hits into an already-active HitSpark burst
    void BoostHitSpark(float ExtraScale = 0.22f);

    void DeactivateImmediate();

    bool IsActive() const { return CurrentMode != EPoyingVfxActorMode::Inactive; }
    EPoyingVfxActorMode GetMode() const { return CurrentMode; }
    AActor* GetVfxOwner() const { return VfxOwner.Get(); }
    double GetActivationTimeSeconds() const { return ActivationWorldTime; }
    uint8 GetQualityTierValue() const { return QualityTierValue; }
    void SetQualityTierValue(uint8 InTier) { QualityTierValue = InTier; }

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UProceduralMeshComponent> SlashMesh;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> CachedBaseMaterial;

private:
    struct FSparkShardData
    {
        FVector Direction = FVector::ForwardVector;
        FVector SideAxis = FVector::RightVector;
        FVector UpAxis = FVector::UpVector;
        float SpeedCmPerSec = 520.f;
        float LengthCm = 44.f;
        float WidthCm = 7.f;
    };

    struct FGroundCrackRibbonData
    {
        static constexpr int32 NumStations = 6;
        FVector2D BaseDir = FVector2D(1.f, 0.f);
        FVector2D SideDir = FVector2D(0.f, 1.f);
        float LengthCm = 220.f;
        float BaseHalfWidthCm = 14.f;
        float ZigZagOffsets[NumStations] = { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
    };

    struct FParabolicDebrisShardData
    {
        FVector InitialOffset = FVector::ZeroVector;
        FVector InitialVelocity = FVector::ZeroVector;
        FVector SpinAxis = FVector::UpVector;
        float SpinSpeedRad = 8.f;
        float HalfExtentCm = 11.f;
        float Elongation = 1.45f;
    };

    void EnsureDynamicMaterial(UMaterialInterface* RequestedMaster, const TCHAR* DefaultAssetPath);
    void BuildCurvedSlashArcMesh(const FPoyingSlashArcSpec& Spec);
    void BuildShockwaveRingMesh(float MaxRadiusCm);
    void RebuildHitSparkMesh(float Alpha);
    void RebuildGroundImpactMesh(float Alpha);
    void BuildDragonSpiralMesh(float RadiusCm);

    void TickSlashArc(float Alpha);
    void TickShockwave(float Alpha);
    void TickHitSpark(float Alpha);
    void TickGroundImpact(float Alpha);
    void TickDragonSpiral(float Alpha);

    EPoyingVfxActorMode CurrentMode = EPoyingVfxActorMode::Inactive;
    TWeakObjectPtr<AActor> VfxOwner;
    double ActivationWorldTime = 0.0;
    uint8 QualityTierValue = 0;

    float ElapsedTime = 0.f;
    float TotalLifetime = 0.24f;

    // Slash arc runtime state
    FPoyingSlashArcSpec ActiveSpec;
    FPoyingVfxDebugOverrides ActiveOverrides;
    FVector OwnerFollowOffset = FVector::ZeroVector;
    bool bFollowOwnerEarly = false;

    // Shockwave runtime state
    float ShockwaveMaxRadius = 280.f;
    float ShockwaveEmissive = 3.5f;
    FLinearColor ShockwaveColor = FLinearColor(0.08f, 0.86f, 0.78f, 1.f);

    // HitSpark runtime state
    TArray<FSparkShardData> SparkShards;
    float HitSparkScale = 1.0f;
    float HitSparkEmissive = 4.2f;

    // GroundImpact runtime state (6 radial cracks + 10 parabolic debris shards)
    TArray<FGroundCrackRibbonData> GroundCracks;
    TArray<FParabolicDebrisShardData> DebrisShards;
    float GroundImpactEmissive = 4.0f;

    // DragonSpiral runtime state (twin intertwined 3D rising helical ribbons)
    float DragonSpiralEmissive = 5.4f;
    float DragonSpiralBaseYawDeg = 0.f;
    FVector DragonSpiralFollowOffset = FVector::ZeroVector;
};
