#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/PoyingCrowdRules.h"
#include "PoyingCrowdSubsystem.generated.h"

class APoyingEnemyCharacter;

UCLASS()
class POYING_API UPoyingCrowdSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Crowd")
    void RegisterEnemy(APoyingEnemyCharacter* Enemy);

    UFUNCTION(BlueprintCallable, Category = "Poying|Crowd")
    void UnregisterEnemy(APoyingEnemyCharacter* Enemy);

    // Attempts to claim one of the global active attacker tokens (default max = 2, matching Core/PoyingCrowdRules.h).
    UFUNCTION(BlueprintCallable, Category = "Poying|Crowd")
    bool TryClaimAttackToken(APoyingEnemyCharacter* Enemy);

    UFUNCTION(BlueprintCallable, Category = "Poying|Crowd")
    void ReleaseAttackToken(APoyingEnemyCharacter* Enemy);

    UFUNCTION(BlueprintPure, Category = "Poying|Crowd")
    bool HasAttackToken(const APoyingEnemyCharacter* Enemy) const;

    UFUNCTION(BlueprintPure, Category = "Poying|Crowd")
    int32 GetActiveAttackerCount() const;

    // Returns a deterministic orbit slot index for flanking ring movement when tokens are full.
    UFUNCTION(BlueprintPure, Category = "Poying|Crowd")
    int32 GetOrbitSlotIndex(const APoyingEnemyCharacter* Enemy) const;

    // Computes a world-space orbit/flanking target position around the hero.
    UFUNCTION(BlueprintPure, Category = "Poying|Crowd")
    FVector ComputeOrbitMoveTarget(const APoyingEnemyCharacter* Enemy, const FVector& HeroLocation, float OrbitRadiusCm = 240.f) const;

    // Throttles distant enemy skeletal tick & dynamic shadows (>10m / >12m) to hold 60 FPS in 30-enemy crowds.
    UFUNCTION(BlueprintCallable, Category = "Poying|Performance")
    void UpdateCrowdPerformanceBudgets(const FVector& HeroLocation);

private:
    void PruneInvalidEntries();

    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingEnemyCharacter>> RegisteredEnemies;

    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingEnemyCharacter>> ActiveTokenHolders;

    int32 MaxActiveAttackers = camp::crowd::kMaxActiveAttackers;
};
