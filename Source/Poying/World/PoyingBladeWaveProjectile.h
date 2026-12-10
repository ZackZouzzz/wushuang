#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "PoyingBladeWaveProjectile.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class POYING_API APoyingBladeWaveProjectile : public AActor
{
    GENERATED_BODY()

public:
    APoyingBladeWaveProjectile();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|BladeWave")
    void ActivateWave(
        AActor* InInstigator,
        const FVector& StartLoc,
        const FVector& ForwardDir,
        float MaxRangeCm = 1100.f,
        int32 BaseDamage = 22,
        int32 AuraTier = 3,
        bool bIsExBurst = false);

    UFUNCTION(BlueprintCallable, Category = "Poying|BladeWave")
    void DeactivateWave();

    UFUNCTION(BlueprintPure, Category = "Poying|BladeWave")
    bool IsActiveWave() const { return bWaveActive; }

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|BladeWave")
    TObjectPtr<USceneComponent> WaveRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|BladeWave")
    TObjectPtr<UStaticMeshComponent> CrescentCoreMesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|BladeWave")
    TObjectPtr<UStaticMesh> CylinderMeshAsset;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|BladeWave")
    TObjectPtr<UMaterialInterface> WaveMaterialAsset;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> CrescentCoreMID;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|BladeWave", meta = (ClampMin = "200.0"))
    float WaveSpeedCm = 1850.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|BladeWave", meta = (ClampMin = "40.0"))
    float SweepWidthCm = 185.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|BladeWave", meta = (ClampMin = "200.0"))
    float DefaultMaxRangeCm = 1100.f;

private:
    void InitializeWaveVisuals();
    void ApplyTierVisuals();
    void DrawCrescentRibbon(UWorld* World, const FVector& CenterLoc) const;
    bool HasClearLineToTarget(UWorld* World, const FVector& WaveCenter, const AActor* TargetActor) const;

    TWeakObjectPtr<AActor> WaveInstigator;
    TSet<TWeakObjectPtr<AActor>> HitActorsThisFlight;
    TArray<FHitResult> CachedSweepHits;

    FVector WaveDir = FVector::ForwardVector;
    float WaveMaxRangeCm = 1100.f;
    float TraveledDistanceCm = 0.f;
    int32 WaveBaseDamage = 22;
    int32 WaveAuraTier = 3;
    bool bWaveIsExBurst = false;
    bool bWaveActive = false;
};
