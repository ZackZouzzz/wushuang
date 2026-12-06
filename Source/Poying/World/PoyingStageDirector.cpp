#include "World/PoyingStageDirector.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "Core/PoyingRankEvaluator.h"
#include "Kismet/GameplayStatics.h"
#include "World/PoyingCampGate.h"

APoyingStageDirector::APoyingStageDirector()
{
    PrimaryActorTick.bCanEverTick = true;
}

void APoyingStageDirector::BeginPlay()
{
    Super::BeginPlay();
    SaveCheckpoint(1, Stage1SpawnPoint);
}

void APoyingStageDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (bVictory)
    {
        return;
    }

    CampaignElapsedTime += DeltaSeconds;

    if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        if (const UPoyingCombatComponent* Combat = Hero->FindComponentByClass<UPoyingCombatComponent>())
        {
            BestCombo = FMath::Max(BestCombo, Combat->GetComboCount());
        }
    }

    if (CurrentStage == 2 && !bBannerCaptured && ReinforceWavesLeft > 0)
    {
        ReinforceTimer -= DeltaSeconds;
        if (ReinforceTimer <= 0.f)
        {
            ReinforceTimer = 9.0f;
            --ReinforceWavesLeft;
            OnReinforcementWave.Broadcast(ReinforceWavesLeft);
        }
    }
}

void APoyingStageDirector::RegisterStageEnemy(APoyingEnemyCharacter* Enemy, int32 StageTag)
{
    if (!Enemy)
    {
        return;
    }
    TrackedEnemyStages.Add(Enemy, StageTag);
    Enemy->OnEnemyDefeated.AddUniqueDynamic(this, &APoyingStageDirector::HandleEnemyDefeated);
}

void APoyingStageDirector::HandleEnemyDefeated(APoyingEnemyCharacter* DefeatedEnemy)
{
    if (!DefeatedEnemy || bVictory)
    {
        return;
    }

    ++TotalKills;

    if (CurrentStage == 1 && CountLivingEnemiesInStage(1) == 0)
    {
        if (OuterCampGate)
        {
            OuterCampGate->SetGateOpen(true);
        }
        if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
        {
            Hero->Heal(2);
        }
        CurrentStage = 2;
        ReinforceWavesLeft = 2;
        ReinforceTimer = 8.5f;
        SaveCheckpoint(2, Stage2SpawnPoint);
        OnStageChanged.Broadcast(2);
    }
    else if (CurrentStage == 2 && DefeatedEnemy->GetEnemyKind() == EPoyingEnemyKind::Captain && !bBannerCaptured)
    {
        bBannerCaptured = true;
        ReinforceWavesLeft = 0;
        ReinforceTimer = 0.f;
        if (InnerCampGate)
        {
            InnerCampGate->SetGateOpen(true);
        }
        OnBannerCaptured.Broadcast();
    }
    else if (CurrentStage == 3 && DefeatedEnemy->GetEnemyKind() == EPoyingEnemyKind::General)
    {
        bVictory = true;
        const int32 Grade = camp::evaluateRankGrade({camp::GameMode::Campaign, CampaignElapsedTime, TotalDamageTaken, BestCombo});
        const FString Letter = FString::Printf(TEXT("%c"), camp::rankGradeLetter(Grade));
        OnCampaignVictory.Broadcast(Grade, Letter);
    }
}

void APoyingStageDirector::EnterStage3Arena()
{
    if (CurrentStage >= 3 || !bBannerCaptured)
    {
        return;
    }

    CurrentStage = 3;
    if (InnerCampGate)
    {
        InnerCampGate->SetGateOpen(false);
    }
    if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        Hero->Heal(3);
    }
    SaveCheckpoint(3, Stage3SpawnPoint);
    OnStageChanged.Broadcast(3);
}

void APoyingStageDirector::RetryCurrentStage()
{
    CurrentStage = ActiveCheckpoint.StageIndex;
    TotalKills = ActiveCheckpoint.Kills;
    TotalDamageTaken = ActiveCheckpoint.DamageTaken;
    BestCombo = ActiveCheckpoint.MaxCombo;
    CampaignElapsedTime = ActiveCheckpoint.ElapsedTime;
    bVictory = false;
    bBannerCaptured = (CurrentStage >= 3);
    ReinforceWavesLeft = (CurrentStage == 2) ? 2 : 0;
    ReinforceTimer = 8.5f;

    if (OuterCampGate)
    {
        OuterCampGate->SetGateOpen(CurrentStage >= 2, true);
    }
    if (InnerCampGate)
    {
        InnerCampGate->SetGateOpen(false, true);
    }

    if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        Hero->SetActorLocation(ActiveCheckpoint.SpawnLocation);
        Hero->SetCurrentHP(ActiveCheckpoint.HeroHP);
        Hero->ClearHardLockOn();
    }

    OnStageChanged.Broadcast(CurrentStage);
}

void APoyingStageDirector::SaveCheckpoint(int32 StageIdx, const FVector& SpawnLoc)
{
    int32 HeroHP = 10;
    if (const APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        HeroHP = Hero->GetCurrentHP();
    }

    ActiveCheckpoint.StageIndex = StageIdx;
    ActiveCheckpoint.HeroHP = HeroHP;
    ActiveCheckpoint.Kills = TotalKills;
    ActiveCheckpoint.DamageTaken = TotalDamageTaken;
    ActiveCheckpoint.MaxCombo = BestCombo;
    ActiveCheckpoint.ElapsedTime = CampaignElapsedTime;
    ActiveCheckpoint.SpawnLocation = SpawnLoc;
}

int32 APoyingStageDirector::CountLivingEnemiesInStage(int32 StageTag) const
{
    int32 Living = 0;
    for (const TPair<TWeakObjectPtr<APoyingEnemyCharacter>, int32>& Pair : TrackedEnemyStages)
    {
        if (Pair.Value == StageTag && Pair.Key.IsValid() && Pair.Key->IsAlive())
        {
            ++Living;
        }
    }
    return Living;
}
