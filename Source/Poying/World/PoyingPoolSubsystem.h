#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PoyingPoolSubsystem.generated.h"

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
    void ClearAllActiveProjectiles();

private:
    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingProjectile>> ArrowPool;
};
