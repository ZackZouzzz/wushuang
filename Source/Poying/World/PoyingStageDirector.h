#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingStageDirector.generated.h"

class APoyingCampGate;
class APoyingEnemyCharacter;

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
    void EnterStage3Arena();

    UFUNCTION(BlueprintCallable, Category = "Poying|Stage")
    void RetryCurrentStage();

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    int32 GetCurrentStage() const { return CurrentStage; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    bool IsBannerCaptured() const { return bBannerCaptured; }

    UFUNCTION(BlueprintPure, Category = "Poying|Stage")
    bool IsVictory() const { return bVictory; }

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

    void SaveCheckpoint(int32 StageIdx, const FVector& SpawnLoc);
    int32 CountLivingEnemiesInStage(int32 StageTag) const;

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

    bool bBannerCaptured = false;
    bool bVictory = false;
    int32 ReinforceWavesLeft = 2;
    float ReinforceTimer = 8.5f;
};
