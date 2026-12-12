#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/PoyingCrowdRules.h"
#include "PoyingCrowdSubsystem.generated.h"

class APoyingEnemyCharacter;

UENUM(BlueprintType)
enum class EPoyingDifficultyTier : uint8
{
    Easy,
    Normal,
    Hard,
    Shura
};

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

    // 4-tier distance-layered AI/Actor/SkeletalMesh tick & shadow budgeting for 600m x 800m grand battlefields (200-500 soldiers).
    UFUNCTION(BlueprintCallable, Category = "Poying|Performance")
    void UpdateCrowdPerformanceBudgets(const FVector& HeroLocation);

    // Triggers morale rout on all alive regular (non-Captain, non-General) enemies.
    UFUNCTION(BlueprintCallable, Category = "Poying|Crowd")
    void RoutAllRegularEnemies();

    UFUNCTION(BlueprintCallable, Category = "Poying|Crowd")
    void SetDifficultyTier(EPoyingDifficultyTier NewTier);

    UFUNCTION(BlueprintCallable, Category = "Poying|Crowd")
    EPoyingDifficultyTier CycleDifficultyTier();

    UFUNCTION(BlueprintPure, Category = "Poying|Crowd")
    EPoyingDifficultyTier GetDifficultyTier() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Crowd")
    FText GetDifficultyDisplayText() const;

private:
    void PruneInvalidEntries();

    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingEnemyCharacter>> RegisteredEnemies;

    UPROPERTY()
    TArray<TWeakObjectPtr<APoyingEnemyCharacter>> ActiveTokenHolders;

    EPoyingDifficultyTier DifficultyTier = EPoyingDifficultyTier::Normal;
    int32 MaxActiveAttackers = 3;
    double LastBudgetUpdateTime = -1.0;
};
