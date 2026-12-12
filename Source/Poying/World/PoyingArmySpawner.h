#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingArmySpawner.generated.h"

class APoyingAllyCharacter;
class APoyingBattleOutpost;
class APoyingEnemyCharacter;
class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingArmyUnitSpawned, AActor*, SpawnedUnit);

UCLASS()
class POYING_API APoyingArmySpawner : public AActor
{
    GENERATED_BODY()

public:
    APoyingArmySpawner();

    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Spawner")
    void QueueWaveSpawn(
        int32 InfantryCount,
        int32 ShieldCount,
        int32 ArcherCount,
        int32 CaptainCount,
        APoyingBattleOutpost* OptionalOutpost = nullptr);

    UFUNCTION(BlueprintCallable, Category = "Poying|Spawner")
    void QueueAllyWaveSpawn(int32 AllyCount);

    UFUNCTION(BlueprintCallable, Category = "Poying|Spawner")
    void CancelPendingSpawns();

    UFUNCTION(BlueprintPure, Category = "Poying|Spawner")
    int32 GetPendingSpawnCount() const { return FMath::Max(0, PendingQueue.Num() - QueueHeadIndex); }

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Spawner")
    bool bSpawnAllies = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Spawner", meta = (ClampMin = "1", ClampMax = "20"))
    int32 MaxSpawnsPerFrame = 4;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Spawner", meta = (ClampMin = "100.0"))
    float SpawnRadiusCm = 1100.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Spawner")
    TSubclassOf<APoyingEnemyCharacter> InfantryClass;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Spawner")
    TSubclassOf<APoyingEnemyCharacter> ShieldClass;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Spawner")
    TSubclassOf<APoyingEnemyCharacter> ArcherClass;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Spawner")
    TSubclassOf<APoyingEnemyCharacter> CaptainClass;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Spawner")
    TSubclassOf<APoyingAllyCharacter> AllyClass;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Spawner")
    FOnPoyingArmyUnitSpawned OnUnitSpawned;

protected:
    struct FPendingSpawnEntry
    {
        TSubclassOf<AActor> UnitClass;
        bool bIsAlly = false;
        TWeakObjectPtr<APoyingBattleOutpost> TargetOutpost;
    };

    FVector ComputeSpawnLocation() const;
    AActor* ExecuteSingleSpawn(const FPendingSpawnEntry& Entry);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Spawner")
    TObjectPtr<USceneComponent> SpawnerRoot;

private:
    TArray<FPendingSpawnEntry> PendingQueue;
    int32 QueueHeadIndex = 0;
};
