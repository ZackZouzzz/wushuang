#include "World/PoyingStageDirector.h"
#include "AI/PoyingCrowdSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Characters/PoyingAllyCharacter.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingBoonComponent.h"
#include "Combat/PoyingCombatComponent.h"
#include "Core/PoyingRankEvaluator.h"
#include "Data/PoyingBoonDataAsset.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "Platform/PoyingSaveGame.h"
#include "UI/PoyingMenuWidgets.h"
#include "World/PoyingCampGate.h"
#include "World/PoyingDestructibleProp.h"
#include "World/PoyingPickupActor.h"
#include "World/PoyingPoolSubsystem.h"

namespace
{
    void SpawnMilestoneSupplyPair(UWorld* World, const FVector& AnchorLocation, TArray<TWeakObjectPtr<AActor>>& OutTrackedActors)
    {
        if (!World)
        {
            return;
        }

        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

        const FVector BunLocation(AnchorLocation.X - 140.f, AnchorLocation.Y, 55.f);
        const FVector WineLocation(AnchorLocation.X + 140.f, AnchorLocation.Y, 55.f);

        if (APoyingPickupActor* BunPickup = World->SpawnActor<APoyingPickupActor>(
            APoyingPickupActor::StaticClass(), BunLocation, FRotator::ZeroRotator, SpawnParams))
        {
            BunPickup->InitPickupType(EPoyingPickupType::MeatBun);
            OutTrackedActors.Add(BunPickup);
        }

        if (APoyingPickupActor* WinePickup = World->SpawnActor<APoyingPickupActor>(
            APoyingPickupActor::StaticClass(), WineLocation, FRotator::ZeroRotator, SpawnParams))
        {
            WinePickup->InitPickupType(EPoyingPickupType::WarWine);
            OutTrackedActors.Add(WinePickup);
        }
    }
}

APoyingStageDirector::APoyingStageDirector()
{
    PrimaryActorTick.bCanEverTick = true;
}

void APoyingStageDirector::BeginPlay()
{
    Super::BeginPlay();
    MoraleState.Reset();
    bAllyReinforcementsSpawned = false;
    if (const APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        LastObservedHeroHP = Hero->GetCurrentHP();
    }
    else
    {
        LastObservedHeroHP = -1;
    }
    SaveCheckpoint(1, Stage1SpawnPoint);
    SpawnStageUnits(1);
}

void APoyingStageDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (bVictory)
    {
        return;
    }

    CampaignElapsedTime += DeltaSeconds;

    APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (Hero)
    {
        const int32 CurrentHeroHP = Hero->GetCurrentHP();
        if (LastObservedHeroHP >= 0 && CurrentHeroHP < LastObservedHeroHP)
        {
            TotalDamageTaken += (LastObservedHeroHP - CurrentHeroHP);
            MoraleState.OnHeroDamaged();
        }
        LastObservedHeroHP = CurrentHeroHP;

        if (const UPoyingCombatComponent* Combat = Hero->FindComponentByClass<UPoyingCombatComponent>())
        {
            BestCombo = FMath::Max(BestCombo, Combat->GetComboCount());
        }
        if (UPoyingCrowdSubsystem* Crowd = GetWorld() ? GetWorld()->GetSubsystem<UPoyingCrowdSubsystem>() : nullptr)
        {
            Crowd->UpdateCrowdPerformanceBudgets(Hero->GetActorLocation());
        }
        if (CurrentStage == 2 && bBannerCaptured && Hero->GetActorLocation().Y > 2555.f)
        {
            EnterStage3Arena();
            return;
        }
    }

    if (!bAllyReinforcementsSpawned && (MoraleState.AllyMorale >= 75.f || bBannerCaptured))
    {
        SpawnAllyReinforcements();
    }

    if (CurrentStage == 2 && !bBannerCaptured && ReinforceWavesLeft > 0)
    {
        ReinforceTimer -= DeltaSeconds;
        if (ReinforceTimer <= 0.f)
        {
            ReinforceTimer = 9.0f;
            --ReinforceWavesLeft;

            int32 Living = CountLivingEnemiesInStage(2);
            for (int32 i = 0; i < 3 && Living < 24; ++i, ++Living)
            {
                const float Side = (i % 2 == 0) ? -1.f : 1.f;
                const float YawDeg = (Side < 0.f) ? 0.f : 180.f;
                const FVector SpawnLoc(Side * 840.f, 1650.f + static_cast<float>(i) * 110.f, 92.f);
                SpawnStageEnemy(InfantryClass, SpawnLoc, FRotator(0.f, YawDeg, 0.f), 2);
            }

            OnReinforcementWave.Broadcast(ReinforceWavesLeft);
        }
    }
}

void APoyingStageDirector::ClearStageActors()
{
    for (const TWeakObjectPtr<AActor>& WeakActor : SpawnedStageActors)
    {
        if (AActor* Actor = WeakActor.Get())
        {
            Actor->Destroy();
        }
    }
    SpawnedStageActors.Reset();
    TrackedEnemyStages.Reset();
}

void APoyingStageDirector::SpawnStageUnits(int32 StageIndex)
{
    ClearStageActors();

    const FRotator FacingHero(0.f, -90.f, 0.f);
    constexpr float EnemyZ = 92.f;
    constexpr float PropZ = 55.f;

    if (StageIndex == 1)
    {
        // 5 front infantry in arc around (0, -100) matching Training.h
        for (int32 i = 0; i < 5; ++i)
        {
            const float AngleRad = static_cast<float>(i - 2) * 0.43f;
            const FVector ArcPos(FMath::Sin(AngleRad) * 245.f, -100.f + FMath::Cos(AngleRad) * 245.f, EnemyZ);
            SpawnStageEnemy(InfantryClass, ArcPos, FacingHero, 1);
        }

        // 1 shield, 4 flank infantry, 2 archers
        SpawnStageEnemy(ShieldClass, FVector(0.f, 560.f, EnemyZ), FacingHero, 1);
        SpawnStageEnemy(InfantryClass, FVector(-310.f, 500.f, EnemyZ), FacingHero, 1);
        SpawnStageEnemy(InfantryClass, FVector(310.f, 500.f, EnemyZ), FacingHero, 1);
        SpawnStageEnemy(InfantryClass, FVector(-170.f, 670.f, EnemyZ), FacingHero, 1);
        SpawnStageEnemy(InfantryClass, FVector(170.f, 670.f, EnemyZ), FacingHero, 1);
        SpawnStageEnemy(ArcherClass, FVector(-540.f, 640.f, EnemyZ), FacingHero, 1);
        SpawnStageEnemy(ArcherClass, FVector(540.f, 640.f, EnemyZ), FacingHero, 1);

        // 1 oil jar, 2 supply crates (Bun west, Wine east)
        SpawnStageProp(OilJarClass, FVector(135.f, 550.f, PropZ));
        SpawnStageProp(SupplyCrateBunClass, FVector(-650.f, 260.f, PropZ));
        SpawnStageProp(SupplyCrateWineClass, FVector(650.f, 260.f, PropZ));
    }
    else if (StageIndex == 2)
    {
        // 3 shields
        SpawnStageEnemy(ShieldClass, FVector(-155.f, 1430.f, EnemyZ), FacingHero, 2);
        SpawnStageEnemy(ShieldClass, FVector(0.f, 1400.f, EnemyZ), FacingHero, 2);
        SpawnStageEnemy(ShieldClass, FVector(155.f, 1430.f, EnemyZ), FacingHero, 2);

        // 6 infantry
        SpawnStageEnemy(InfantryClass, FVector(-420.f, 1500.f, EnemyZ), FacingHero, 2);
        SpawnStageEnemy(InfantryClass, FVector(-290.f, 1640.f, EnemyZ), FacingHero, 2);
        SpawnStageEnemy(InfantryClass, FVector(290.f, 1640.f, EnemyZ), FacingHero, 2);
        SpawnStageEnemy(InfantryClass, FVector(420.f, 1500.f, EnemyZ), FacingHero, 2);
        SpawnStageEnemy(InfantryClass, FVector(-180.f, 1780.f, EnemyZ), FacingHero, 2);
        SpawnStageEnemy(InfantryClass, FVector(180.f, 1780.f, EnemyZ), FacingHero, 2);

        // 2 archers, 1 Captain
        SpawnStageEnemy(ArcherClass, FVector(-520.f, 2050.f, EnemyZ), FacingHero, 2);
        SpawnStageEnemy(ArcherClass, FVector(520.f, 2050.f, EnemyZ), FacingHero, 2);
        SpawnStageEnemy(CaptainClass, FVector(0.f, 1720.f, EnemyZ), FacingHero, 2);

        // 2 oil jars, 2 supply crates
        SpawnStageProp(OilJarClass, FVector(-275.f, 1450.f, PropZ));
        SpawnStageProp(OilJarClass, FVector(275.f, 1450.f, PropZ));
        SpawnStageProp(SupplyCrateBunClass, FVector(-780.f, 1820.f, PropZ));
        SpawnStageProp(SupplyCrateWineClass, FVector(780.f, 1820.f, PropZ));
    }
    else if (StageIndex == 3)
    {
        // Camp General, 2 shields, 4 infantry, 2 archers
        SpawnStageEnemy(GeneralClass, FVector(0.f, 3520.f, EnemyZ), FacingHero, 3);
        SpawnStageEnemy(ShieldClass, FVector(-230.f, 3200.f, EnemyZ), FacingHero, 3);
        SpawnStageEnemy(ShieldClass, FVector(230.f, 3200.f, EnemyZ), FacingHero, 3);
        SpawnStageEnemy(InfantryClass, FVector(-420.f, 3130.f, EnemyZ), FacingHero, 3);
        SpawnStageEnemy(InfantryClass, FVector(-130.f, 3080.f, EnemyZ), FacingHero, 3);
        SpawnStageEnemy(InfantryClass, FVector(130.f, 3080.f, EnemyZ), FacingHero, 3);
        SpawnStageEnemy(InfantryClass, FVector(420.f, 3130.f, EnemyZ), FacingHero, 3);
        SpawnStageEnemy(ArcherClass, FVector(-640.f, 3680.f, EnemyZ), FacingHero, 3);
        SpawnStageEnemy(ArcherClass, FVector(640.f, 3680.f, EnemyZ), FacingHero, 3);

        // 2 oil jars, 2 supply crates
        SpawnStageProp(OilJarClass, FVector(-480.f, 3360.f, PropZ));
        SpawnStageProp(OilJarClass, FVector(480.f, 3360.f, PropZ));
        SpawnStageProp(SupplyCrateBunClass, FVector(-820.f, 2940.f, PropZ));
        SpawnStageProp(SupplyCrateWineClass, FVector(820.f, 2940.f, PropZ));
    }
}

APoyingEnemyCharacter* APoyingStageDirector::SpawnStageEnemy(TSubclassOf<APoyingEnemyCharacter> EnemyClass, const FVector& Location, const FRotator& Rotation, int32 StageTag)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    UClass* SpawnCls = EnemyClass ? EnemyClass.Get() : APoyingEnemyCharacter::StaticClass();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    APoyingEnemyCharacter* Spawned = World->SpawnActor<APoyingEnemyCharacter>(SpawnCls, Location, Rotation, Params);
    if (Spawned)
    {
        if (!Spawned->GetController())
        {
            Spawned->SpawnDefaultController();
        }
        SpawnedStageActors.Add(Spawned);
        RegisterStageEnemy(Spawned, StageTag);
    }
    return Spawned;
}

APoyingDestructibleProp* APoyingStageDirector::SpawnStageProp(TSubclassOf<APoyingDestructibleProp> PropClass, const FVector& Location)
{
    UWorld* World = GetWorld();
    if (!World || !PropClass)
    {
        return nullptr;
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    APoyingDestructibleProp* Spawned = World->SpawnActor<APoyingDestructibleProp>(PropClass, Location, FRotator::ZeroRotator, Params);
    if (Spawned)
    {
        SpawnedStageActors.Add(Spawned);
    }
    return Spawned;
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

    const EPoyingEnemyKind DefeatedKind = DefeatedEnemy->GetEnemyKind();
    const bool bIsGeneral = (DefeatedKind == EPoyingEnemyKind::General);
    const bool bIsElite = (DefeatedKind == EPoyingEnemyKind::Captain);
    MoraleState.OnEnemyDefeated(bIsElite, bIsGeneral);
    CheckEnemyMoraleCollapse();
    if (!bAllyReinforcementsSpawned && MoraleState.AllyMorale >= 75.f)
    {
        SpawnAllyReinforcements();
    }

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
        SpawnStageUnits(2);
        {
            FVector SupplyAnchor = Stage2SpawnPoint;
            if (OuterCampGate)
            {
                SupplyAnchor = OuterCampGate->GetActorLocation();
            }
            else if (const APoyingHeroCharacter* HeroForDrop = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
            {
                SupplyAnchor = HeroForDrop->GetActorLocation();
            }
            SpawnMilestoneSupplyPair(GetWorld(), SupplyAnchor, SpawnedStageActors);
        }
        SaveCheckpoint(2, Stage2SpawnPoint);
        OnStageChanged.Broadcast(2);
        UE_LOG(LogTemp, Log, TEXT("外营已破！直取中军营旗！"));
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(
                -1,
                4.5f,
                FColor(255, 220, 90),
                TEXT("外营已破！直取中军营旗！"));
        }
        PresentBoonChoicesToHero();
    }
    else if (CurrentStage == 2 && DefeatedEnemy->GetEnemyKind() == EPoyingEnemyKind::Captain && !bBannerCaptured)
    {
        bBannerCaptured = true;
        MoraleState.OnBannerCaptured();
        CheckEnemyMoraleCollapse();
        if (!bAllyReinforcementsSpawned)
        {
            SpawnAllyReinforcements();
        }
        ReinforceWavesLeft = 0;
        ReinforceTimer = 0.f;
        if (InnerCampGate)
        {
            InnerCampGate->SetGateOpen(true);
        }
        {
            FVector BannerSupplyAnchor = Stage3SpawnPoint;
            if (InnerCampGate)
            {
                BannerSupplyAnchor = InnerCampGate->GetActorLocation() + FVector(0.f, -150.f, 0.f);
            }
            else if (const APoyingHeroCharacter* HeroForDrop = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
            {
                BannerSupplyAnchor = HeroForDrop->GetActorLocation();
            }
            SpawnMilestoneSupplyPair(GetWorld(), BannerSupplyAnchor, SpawnedStageActors);
        }
        if (UPoyingCrowdSubsystem* Crowd = GetWorld() ? GetWorld()->GetSubsystem<UPoyingCrowdSubsystem>() : nullptr)
        {
            Crowd->RoutAllRegularEnemies();
        }
        if (UGameInstance* GI = GetGameInstance())
        {
            if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
            {
                Platform->UnlockAchievement(EPoyingAchievementId::BannerTaken);
            }
        }
        OnBannerCaptured.Broadcast();
        PresentBoonChoicesToHero();
    }
    else if (CurrentStage == 3 && DefeatedEnemy->GetEnemyKind() == EPoyingEnemyKind::General)
    {
        bVictory = true;
        if (UPoyingCrowdSubsystem* Crowd = GetWorld() ? GetWorld()->GetSubsystem<UPoyingCrowdSubsystem>() : nullptr)
        {
            Crowd->RoutAllRegularEnemies();
        }
        const int32 Grade = camp::evaluateRankGrade({camp::GameMode::Campaign, CampaignElapsedTime, TotalDamageTaken, BestCombo});
        const FString Letter = FString::Printf(TEXT("%c"), camp::rankGradeLetter(Grade));
        LastRankLetter = Letter;
        if (UGameInstance* GI = GetGameInstance())
        {
            if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
            {
                Platform->RecordCampaignResult(Grade, CampaignElapsedTime, BestCombo, TotalKills);
            }
        }
        const FString CleanMapName = UGameplayStatics::GetCurrentLevelName(this, true);
        UPoyingSaveGame::RecordCampaignVictory(CleanMapName, TotalKills, BestCombo, CampaignElapsedTime, LastRankLetter);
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
    if (UPoyingPoolSubsystem* Pool = GetWorld() ? GetWorld()->GetSubsystem<UPoyingPoolSubsystem>() : nullptr)
    {
        Pool->ClearAllActiveProjectiles();
    }
    SpawnStageUnits(3);
    SaveCheckpoint(3, Stage3SpawnPoint);
    OnStageChanged.Broadcast(3);
    UE_LOG(LogTemp, Log, TEXT("中军守将亲临阵前！决一死战！"));
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            5.0f,
            FColor(255, 85, 65),
            TEXT("中军守将亲临阵前！决一死战！"));
    }
}

void APoyingStageDirector::RetryCurrentStage()
{
    CurrentStage = ActiveCheckpoint.StageIndex;
    TotalKills = ActiveCheckpoint.Kills;
    TotalDamageTaken = ActiveCheckpoint.DamageTaken;
    BestCombo = ActiveCheckpoint.MaxCombo;
    CampaignElapsedTime = ActiveCheckpoint.ElapsedTime;
    LastRankLetter = TEXT("-");
    bVictory = false;
    bBannerCaptured = (CurrentStage >= 3);
    ReinforceWavesLeft = (CurrentStage == 2) ? 2 : 0;
    ReinforceTimer = 8.5f;
    MoraleState.Reset();
    bAllyReinforcementsSpawned = false;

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
        LastObservedHeroHP = Hero->GetCurrentHP();
    }
    else
    {
        LastObservedHeroHP = -1;
    }

    if (UPoyingPoolSubsystem* Pool = GetWorld() ? GetWorld()->GetSubsystem<UPoyingPoolSubsystem>() : nullptr)
    {
        Pool->ClearAllActiveProjectiles();
    }

    ClearStageActors();
    SpawnStageUnits(CurrentStage);

    OnStageChanged.Broadcast(CurrentStage);
}

FText APoyingStageDirector::GetStageObjectiveText() const
{
    if (bVictory)
    {
        return FText::Format(NSLOCTEXT("PoyingStage", "ObjVictory", "破营大胜！评级：{0}"), FText::FromString(LastRankLetter));
    }
    if (CurrentStage == 1)
    {
        return FText::Format(NSLOCTEXT("PoyingStage", "ObjStage1", "第一关：肃清外营敌军（剩余 {0}）"), FText::AsNumber(CountLivingEnemiesInStage(1)));
    }
    if (CurrentStage == 2)
    {
        if (!bBannerCaptured)
        {
            return NSLOCTEXT("PoyingStage", "ObjStage2Captain", "第二关：斩杀百夫长，夺取营旗");
        }
        return NSLOCTEXT("PoyingStage", "ObjStage2Advance", "营旗已夺！穿过内门直取主将");
    }
    return NSLOCTEXT("PoyingStage", "ObjStage3", "第三关：击败营地主将");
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

void APoyingStageDirector::CheckEnemyMoraleCollapse()
{
    if (!MoraleState.ShouldTriggerEnemyCollapse())
    {
        return;
    }

    MoraleState.bEnemyRoutTriggered = true;

    for (const TPair<TWeakObjectPtr<APoyingEnemyCharacter>, int32>& Pair : TrackedEnemyStages)
    {
        APoyingEnemyCharacter* Enemy = Pair.Key.Get();
        if (Enemy && Enemy->IsAlive() && Enemy->GetEnemyKind() != EPoyingEnemyKind::General)
        {
            Enemy->TriggerMoraleRout();
        }
    }

    UE_LOG(LogTemp, Log, TEXT("敌军士气崩溃！全军溃逃！"));
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            4.5f,
            FColor(255, 200, 50),
            TEXT("敌军士气崩溃！全军溃逃！"));
    }
}

void APoyingStageDirector::SpawnAllyReinforcements()
{
    if (bAllyReinforcementsSpawned)
    {
        return;
    }

    UWorld* World = GetWorld();
    APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (!World || !Hero)
    {
        return;
    }

    bAllyReinforcementsSpawned = true;

    const FVector HeroLoc = Hero->GetActorLocation();
    const FRotator HeroRot = Hero->GetActorRotation();
    const FVector Forward = HeroRot.Vector().GetSafeNormal2D();
    const FVector SafeForward = Forward.IsNearlyZero() ? FVector(0.f, 1.f, 0.f) : Forward;
    const FVector SafeRight(-SafeForward.Y, SafeForward.X, 0.f);

    // 4 allied vanguard soldiers in a V-formation flanking behind the Hero
    const FVector Offsets[4] = {
        SafeRight * -180.f - SafeForward * 140.f,
        SafeRight * 180.f - SafeForward * 140.f,
        SafeRight * -320.f - SafeForward * 280.f,
        SafeRight * 320.f - SafeForward * 280.f
    };

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    for (const FVector& Offset : Offsets)
    {
        const FVector SpawnLoc = HeroLoc + Offset + FVector(0.f, 0.f, 10.f);
        APoyingAllyCharacter* Ally = World->SpawnActor<APoyingAllyCharacter>(
            APoyingAllyCharacter::StaticClass(),
            SpawnLoc,
            HeroRot,
            Params);
        if (Ally)
        {
            if (!Ally->GetController())
            {
                Ally->SpawnDefaultController();
            }
            SpawnedStageActors.Add(Ally);
        }
    }

    UE_LOG(LogTemp, Log, TEXT("我军先锋援军赶到！随我破阵！"));
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            4.5f,
            FColor(80, 220, 255),
            TEXT("我军先锋援军赶到！随我破阵！"));
    }
}

void APoyingStageDirector::PresentBoonChoicesToHero()
{
    if (BoonPool.Num() <= 0)
    {
        return;
    }

    APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (!Hero)
    {
        return;
    }

    UPoyingBoonComponent* BoonComp = Hero->FindComponentByClass<UPoyingBoonComponent>();
    if (!BoonComp)
    {
        return;
    }

    TArray<UPoyingBoonDataAsset*> RawPool;
    RawPool.Reserve(BoonPool.Num());
    for (const TObjectPtr<UPoyingBoonDataAsset>& Boon : BoonPool)
    {
        if (Boon)
        {
            RawPool.Add(Boon.Get());
        }
    }

    const TArray<UPoyingBoonDataAsset*> Choices = BoonComp->RollThreeChoices(RawPool);
    if (Choices.Num() == 0)
    {
        return;
    }

    APlayerController* PC = Cast<APlayerController>(Hero->GetController());
    if (!PC)
    {
        PC = UGameplayStatics::GetPlayerController(this, 0);
    }
    if (!PC)
    {
        return;
    }

    UClass* WidgetClass = BoonSelectWidgetClass ? BoonSelectWidgetClass.Get() : UPoyingBoonSelectWidget::StaticClass();
    if (!WidgetClass || WidgetClass->HasAnyClassFlags(CLASS_Abstract))
    {
        return;
    }

    UPoyingBoonSelectWidget* BoonWidget = CreateWidget<UPoyingBoonSelectWidget>(PC, WidgetClass);
    if (!BoonWidget)
    {
        return;
    }

    ActiveBoonWidget = BoonWidget;
    BoonWidget->OnBoonSelected.AddDynamic(this, &APoyingStageDirector::HandleBoonChosen);
    BoonWidget->AddToViewport(110);
    BoonWidget->PresentChoices(Choices);

    UGameplayStatics::SetGamePaused(this, true);
    PC->SetShowMouseCursor(true);
    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(BoonWidget->TakeWidget());
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(InputMode);
}

void APoyingStageDirector::HandleBoonChosen(UPoyingBoonDataAsset* ChosenBoon)
{
    if (ChosenBoon)
    {
        if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
        {
            if (UPoyingBoonComponent* BoonComp = Hero->FindComponentByClass<UPoyingBoonComponent>())
            {
                BoonComp->AddBoon(ChosenBoon);
            }
        }
    }

    ActiveBoonWidget.Reset();
    UGameplayStatics::SetGamePaused(this, false);

    if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
    {
        PC->SetShowMouseCursor(false);
        const FInputModeGameOnly InputMode;
        PC->SetInputMode(InputMode);
    }
}
