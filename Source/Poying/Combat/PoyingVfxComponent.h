#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/PoyingCombatComponent.h"
#include "Combat/PoyingVfxPoolSubsystem.h"
#include "Data/PoyingMoveDataAsset.h"
#include "Data/PoyingVfxDataAsset.h"
#include "PoyingVfxComponent.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraSystem;
class UPrimitiveComponent;
class UProceduralMeshComponent;

UCLASS(ClassGroup = (Poying), meta = (BlueprintSpawnableComponent))
class POYING_API UPoyingVfxComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPoyingVfxComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    void StartWeaponTrail(EPoyingMoveType MoveType);

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    void StopWeaponTrail();

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    void SpawnMoveSlashArc(EPoyingMoveType MoveType);

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    void PreviewMoveVfx(EPoyingMoveType MoveType);

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    void CancelAllOwnerVfx();

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX|Debug")
    void SetDebugOverrides(const FPoyingVfxDebugOverrides& NewOverrides);

    UFUNCTION(BlueprintPure, Category = "Poying|VFX|Debug")
    FPoyingVfxDebugOverrides GetDebugOverrides() const { return DebugOverrides; }

    UFUNCTION(BlueprintPure, Category = "Poying|VFX")
    FPoyingSlashArcSpec ResolveMoveSpec(EPoyingMoveType MoveType) const;

protected:
    UFUNCTION()
    void HandleHitConfirmed(AActor* Target, int32 Damage, bool bBlocked);

    UFUNCTION()
    void HandleCalloutTriggered(EPoyingCalloutType Callout, float Duration);

    UFUNCTION()
    void HandleSwingStarted(EPoyingMoveType MoveType);

    UFUNCTION()
    void HandleBladePulseWindowChanged(bool bWindowOpen);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UPoyingVfxDataAsset> VfxDataAsset;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UNiagaraSystem> HitSparkFX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UNiagaraSystem> ShieldSparkFX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UNiagaraSystem> ShockwaveFX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UNiagaraSystem> ExplosionFX;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    EPoyingVfxQualityTier QualityTier = EPoyingVfxQualityTier::Hero;

    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> WeaponTrailMesh;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> WeaponTrailMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> CachedSlashArcMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> CachedShockwaveMaterial;

private:
    struct FWeaponTrailSample
    {
        FVector RootPos = FVector::ZeroVector;
        FVector TipPos = FVector::ZeroVector;
    };

    static constexpr int32 MaxTrailSamples = 12;

    void InitializeWeaponTrailMesh();
    void ResolveVfxAssets();
    UPrimitiveComponent* ResolveWeaponMeshComponent();
    bool SampleWeaponBladeSockets(FVector& OutRoot, FVector& OutTip);
    void PushTrailSample(const FVector& RootPos, const FVector& TipPos);
    void RebuildWeaponTrailMesh();
    void ClearWeaponTrailImmediate();
    void UpdateTrailMaterialParams(float OpacityAlpha);
    FVector GetOwnerFeetLocation() const;
    EPoyingVfxQualityTier ResolveOwnerQualityTier() const;

    TWeakObjectPtr<UPoyingCombatComponent> CombatComp;
    TWeakObjectPtr<UPrimitiveComponent> CachedWeaponMesh;

    FPoyingVfxDebugOverrides DebugOverrides;
    FPoyingSlashArcSpec ActiveTrailSpec;

    FWeaponTrailSample TrailRingBuffer[MaxTrailSamples];
    int32 TrailHeadIndex = 0;
    int32 TrailSampleCount = 0;

    bool bWeaponTrailActive = false;
    bool bWeaponTrailFadingOut = false;
    float TrailActiveRemainingSec = 0.f;
    float TrailFadeAlpha = 0.f;

    FVector LastImpactLocation = FVector::ZeroVector;
    double LastImpactTimeSeconds = -10.0;

    FTimerHandle PendingVfxTimerHandle;
};
