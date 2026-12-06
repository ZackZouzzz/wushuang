#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/PoyingBattlefieldMorale.h"
#include "PoyingStageDirector.generated.h"

class APoyingCampGate;
class APoyingDestructibleProp;
class APoyingEnemyCharacter;
class UPoyingBoonDataAsset;
class UPoyingBoonSelectWidget;

USTRUCT(BlueprintType)
struct FPoyingCheckpointData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Stage")
    int32 StageIndex = 1;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Stage")
    int32 HeroHP = 10;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Stage")
    int32 Kills = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Stage")
    int32 DamageTaken = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Stage")
    int32 MaxCombo = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Stage")
    float ElapsedTime = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Stage")
    FVector SpawnLocation = FVector::ZeroVector;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingStageChanged, int32, NewStageIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPoyingBannerCaptured);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPoyingCampaignVictory, int32, RankGrade, FString, RankLetter);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingReinforcementWave, int32, WavesRemaining);

UCLASS()
class POYING_API APoyingStageDirector : public AActor
{
    GENERATED_BODY()

public:
    APoyingStageDirector();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Stage")
    void RegisterStageEnemy(APoyingEnemyCharacter* Enemy, int32 StageTag);

    UFUNCTION(BlueprintCallable, Category = "Poying|Stage")
    void SpawnStageUnits(int32 StageIndex);

    UFUNCTION(BlueprintCallable, Category = "Poying|Stage")
    void ClearStageActors();

    UFUNCTION(BlueprintCallable, Category = "Poying|Stage")
    void EnterStage3Arena();

    UFUNCTION(BlueprintCallable, Category = "Poying|Stage")
    void RetryCurrentStage();

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    int32 GetCurrentStage() const { return CurrentStage; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    bool IsBannerCaptured() const { return bBannerCaptured; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    bool IsVictory() const { return bVictory; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    FString GetLastRankLetter() const { return LastRankLetter; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    FText GetStageObjectiveText() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    int32 GetTotalKills() const { return TotalKills; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    int32 GetBestCombo() const { return BestCombo; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    int32 GetTotalDamageTaken() const { return TotalDamageTaken; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    float GetCampaignElapsedTime() const { return CampaignElapsedTime; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    float GetAllyMorale() const { return MoraleState.AllyMorale; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    float GetEnemyMorale() const { return MoraleState.EnemyMorale; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    float GetMoraleDamageMultiplier() const { return MoraleState.GetMoraleDamageMultiplier(); }

    UPROPERTY(BlueprintAssignable, Category = "Poying|Stage")
    FOnPoyingStageChanged OnStageChanged;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Stage")
    FOnPoyingBannerCaptured OnBannerCaptured;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Stage")
    FOnPoyingCampaignVictory OnCampaignVictory;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Stage")
    FOnPoyingReinforcementWave OnReinforcementWave;

protected:
    UFUNCTION()
    void HandleEnemyDefeated(APoyingEnemyCharacter* DefeatedEnemy);

    UFUNCTION()
    void HandleBoonChosen(UPoyingBoonDataAsset* ChosenBoon);

    void PresentBoonChoicesToHero();
    void SaveCheckpoint(int32 StageIdx, const FVector& SpawnLoc);
    void CheckEnemyMoraleCollapse();
    void SpawnAllyReinforcements();
    int32 CountLivingEnemiesInStage(int32 StageTag) const;
    APoyingEnemyCharacter* SpawnStageEnemy(TSubclassOf<APoyingEnemyCharacter> EnemyClass, const FVector& Location, const FRotator& Rotation, int32 StageTag);
    APoyingDestructibleProp* SpawnStageProp(TSubclassOf<APoyingDestructibleProp> PropClass, const FVector& Location);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Spawning")
    TSubclassOf<APoyingEnemyCharacter> InfantryClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Spawning")
    TSubclassOf<APoyingEnemyCharacter> ShieldClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Spawning")
    TSubclassOf<APoyingEnemyCharacter> ArcherClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Spawning")
    TSubclassOf<APoyingEnemyCharacter> CaptainClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Spawning")
    TSubclassOf<APoyingEnemyCharacter> GeneralClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Spawning")
    TSubclassOf<APoyingDestructibleProp> OilJarClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Spawning")
    TSubclassOf<APoyingDestructibleProp> SupplyCrateBunClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Spawning")
    TSubclassOf<APoyingDestructibleProp> SupplyCrateWineClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Boons")
    TArray<TObjectPtr<UPoyingBoonDataAsset>> BoonPool;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Boons")
    TSubclassOf<UPoyingBoonSelectWidget> BoonSelectWidgetClass;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    TObjectPtr<APoyingCampGate> OuterCampGate;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    TObjectPtr<APoyingCampGate> InnerCampGate;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    FVector Stage1SpawnPoint = FVector(0.f, -100.f, 0.f);

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    FVector Stage2SpawnPoint = FVector(0.f, 1020.f, 0.f);

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    FVector Stage3SpawnPoint = FVector(0.f, 2660.f, 0.f);

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    int32 CurrentStage = 1;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    int32 TotalKills = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    int32 TotalDamageTaken = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    int32 BestCombo = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    float CampaignElapsedTime = 0.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Stage")
    FPoyingCheckpointData ActiveCheckpoint;

private:
    TMap<TWeakObjectPtr<APoyingEnemyCharacter>, int32> TrackedEnemyStages;
    TArray<TWeakObjectPtr<AActor>> SpawnedStageActors;
    TWeakObjectPtr<UPoyingBoonSelectWidget> ActiveBoonWidget;

    FString LastRankLetter = TEXT("-");
    bool bBannerCaptured = false;
    bool bVictory = false;
    bool bAllyReinforcementsSpawned = false;
    int32 ReinforceWavesLeft = 2;
    float ReinforceTimer = 8.5f;
    int32 LastObservedHeroHP = -1;
    FPoyingBattlefieldMorale MoraleState;
};
