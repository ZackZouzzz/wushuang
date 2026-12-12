#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PoyingPoolSubsystem.generated.h"

class AActor;
class APoyingBladeWaveProjectile;
class APoyingEnemyCharacter;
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

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    APoyingEnemyCharacter* SpawnPooledEnemy(TSubclassOf<APoyingEnemyCharacter> EnemyClass, const FVector& SpawnLocation, const FRotator& SpawnRotation);

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    void ReturnPooledEnemy(APoyingEnemyCharacter* Enemy);

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    void PrewarmEnemies(TSubclassOf<APoyingEnemyCharacter> EnemyClass, int32 Count);

    UFUNCTION(BlueprintCallable, Category = "Poying|Pool")
    void ReleaseAllActivePooledEnemies();

    UFUNCTION(BlueprintPure, Category = "Poying|Pool")
    int32 GetActivePooledEnemyCount() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Pool")
    int32 GetDormantPooledEnemyCount() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Pool")
    int32 GetTotalPooledEnemyCount() const;

private:
    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingProjectile>> ArrowPool;

    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingBladeWaveProjectile>> BladeWavePool;

    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingEnemyCharacter>> EnemyPool;
};
