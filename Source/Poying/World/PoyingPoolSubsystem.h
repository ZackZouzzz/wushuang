#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PoyingPoolSubsystem.generated.h"

class AActor;
class APoyingBladeWaveProjectile;
class APoyingProjectile;

UCLASS()
class POYING_API UPoyingPoolSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    APoyingProjectile* SpawnPooledArrow(TSubclassOf<APoyingProjectile> ArrowClass, const FVector& SpawnLocation, const FVector& Direction, float SpeedCm = 1150.f, float LifetimeSec = 1.55f);

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    APoyingBladeWaveProjectile* SpawnPooledBladeWave(
        AActor* InstigatorActor,
        const FVector& SpawnLocation,
        const FVector& Direction,
        float MaxRangeCm = 1000.f,
        int32 Damage = 22,
        int32 AuraTier = 3,
        bool bIsExBurst = false);

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    void ClearAllActiveProjectiles();

private:
    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingProjectile>> ArrowPool;

    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingBladeWaveProjectile>> BladeWavePool;
};
