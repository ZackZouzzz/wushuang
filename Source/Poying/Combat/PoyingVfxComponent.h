#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/PoyingCombatComponent.h"
#include "Data/PoyingMoveDataAsset.h"
#include "PoyingVfxComponent.generated.h"

class UNiagaraSystem;

UCLASS(ClassGroup = (Poying), meta = (BlueprintSpawnableComponent))
class POYING_API UPoyingVfxComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPoyingVfxComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
    UFUNCTION()
    void HandleHitConfirmed(AActor* Target, int32 Damage, bool bBlocked);

    UFUNCTION()
    void HandleCalloutTriggered(EPoyingCalloutType Callout, float Duration);

    UFUNCTION()
    void HandleSwingStarted(EPoyingMoveType MoveType);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UNiagaraSystem> HitSparkFX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UNiagaraSystem> ShieldSparkFX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UNiagaraSystem> ShockwaveFX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TObjectPtr<UNiagaraSystem> ExplosionFX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    bool bEnableDebugFallbackVfx = true;

private:
    struct FExpandingRing
    {
        FVector Center = FVector::ZeroVector;
        float StartRadius = 30.f;
        float EndRadius = 280.f;
        float Elapsed = 0.f;
        float Duration = 0.25f;
        float Thickness = 4.f;
        int32 Segments = 32;
        FColor Color = FColor::Yellow;
    };

    void SpawnSparkBurst(const FVector& Origin, int32 RayCount, float MinLength, float MaxLength, float Duration, const FColor& PrimaryColor, const FColor& SecondaryColor, float CoreRadius) const;
    void SpawnGroundSparkRays(const FVector& FeetOrigin, int32 RayCount, float Length, float Duration, const FColor& PrimaryColor, const FColor& SecondaryColor) const;
    void QueueExpandingRing(const FVector& Center, float StartRadius, float EndRadius, float Duration, const FColor& Color, float Thickness, int32 Segments = 32);
    FVector GetOwnerFeetLocation() const;

    TWeakObjectPtr<UPoyingCombatComponent> CombatComp;
    TArray<FExpandingRing> ActiveRings;
    FVector LastImpactLocation = FVector::ZeroVector;
    double LastImpactTimeSeconds = -10.0;
};
