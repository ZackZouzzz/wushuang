#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/PoyingBattlefieldMorale.h"
#include "PoyingHulaoBattlefieldManager.generated.h"

class APoyingArmySpawner;
class APoyingBattleOutpost;
class APoyingCampGate;
class APoyingEnemyCharacter;
class UPoyingBattleObjectiveComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPoyingHulaoVictory, int32, RankGrade, FString, RankLetter);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingHulaoPhaseChanged, int32, NewPhase);

UCLASS()
class POYING_API APoyingHulaoBattlefieldManager : public AActor
{
    GENERATED_BODY()

public:
    APoyingHulaoBattlefieldManager();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Hulao")
    FOnPoyingHulaoVictory OnCampaignVictory;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Hulao")
    FOnPoyingHulaoPhaseChanged OnPhaseChanged;

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    int32 GetCurrentPhase() const { return CurrentPhase; }

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    FText GetStageObjectiveText() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    FVector GetCurrentObjectiveLocation() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    float GetAllyMorale() const { return MoraleState.AllyMorale; }

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    float GetEnemyMorale() const { return MoraleState.EnemyMorale; }

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    int32 GetTotalKills() const { return TotalKills; }

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    int32 GetBestCombo() const { return BestCombo; }

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    int32 GetTotalDamageTaken() const { return TotalDamageTaken; }

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    float GetCampaignElapsedTime() const { return CampaignElapsedTime; }

    UFUNCTION(BlueprintPure, Category = "Poying|Hulao")
    bool IsVictory() const { return bVictory; }

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    TObjectPtr<APoyingBattleOutpost> WestOutpost;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    TObjectPtr<APoyingBattleOutpost> EastOutpost;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    TObjectPtr<APoyingCampGate> HulaoMainGate;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    TObjectPtr<APoyingArmySpawner> AllySouthSpawner;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    TObjectPtr<APoyingArmySpawner> CentralEnemySpawner;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    TObjectPtr<APoyingArmySpawner> WestOutpostSpawner;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    TObjectPtr<APoyingArmySpawner> EastOutpostSpawner;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    TObjectPtr<APoyingArmySpawner> DongZhuoCampSpawner;

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    FVector CentralBattlePoint = FVector(0.f, 0.f, 0.f);

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    FVector LuBuArenaCenter = FVector(0.f, 23000.f, 0.f);

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    FVector DongZhuoCampCenter = FVector(0.f, 35000.f, 0.f);

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Poying|Hulao")
    TSubclassOf<APoyingEnemyCharacter> LuBuBossClass;

protected:
    UFUNCTION()
    void HandleCentralUnitSpawned(AActor* SpawnedUnit);

    UFUNCTION()
    void HandleOutpostUnitSpawned(AActor* SpawnedUnit);

    UFUNCTION()
    void HandleDongZhuoUnitSpawned(AActor* SpawnedUnit);

    UFUNCTION()
    void HandleEnemyDefeated(APoyingEnemyCharacter* DefeatedEnemy);

    UFUNCTION()
    void HandleOutpostCaptured(APoyingBattleOutpost* CapturedOutpost);

    void RegisterTrackedEnemy(APoyingEnemyCharacter* Enemy, int32 PhaseTag);
    int32 CountLivingEnemiesInGroup(int32 PhaseTag) const;
    int32 GetCapturedOutpostCount() const;
    FVector ResolvePhase3ObjectiveLocation() const;
    void RefreshObjectiveState();
    void EvaluatePhase2State();

    void StartPhase1();
    void AdvanceToPhase2();
    void AdvanceToPhase3();
    void AdvanceToPhase4();
    void AdvanceToPhase5And6();
    void CompleteCampaignVictory();

    void SpawnAllyReinforcementsAt(const FVector& AnchorLocation, int32 Count);
    void CheckEnemyMoraleCollapse();
    void BroadcastBannerMessage(const FString& Message, const FColor& Color, float DurationSeconds = 4.5f) const;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Hulao")
    TObjectPtr<UPoyingBattleObjectiveComponent> ObjectiveComponent;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Hulao")
    int32 CurrentPhase = 1;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Hulao")
    int32 TotalKills = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Hulao")
    int32 CentralKills = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Hulao")
    int32 BestCombo = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Hulao")
    int32 TotalDamageTaken = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Hulao")
    float CampaignElapsedTime = 0.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Hulao")
    bool bVictory = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Hulao")
    FText LuBuDisplayName;

private:
    TMap<TWeakObjectPtr<APoyingEnemyCharacter>, int32> TrackedEnemiesByPhase;
    TWeakObjectPtr<APoyingEnemyCharacter> ActiveLuBuBoss;

    FPoyingBattlefieldMorale MoraleState;
    FString LastRankLetter = TEXT("-");
    int32 LastObservedHeroHP = -1;
    bool bCentralWaveQueued = false;
    bool bCentralReinforcementQueued = false;
    bool bLuBuSpawned = false;
    bool bDongZhuoWaveQueued = false;
    bool bHeroEnteredDongZhuoCamp = false;
};
