#include "World/PoyingHulaoBattlefieldManager.h"
#include "AI/PoyingCrowdSubsystem.h"
#include "Characters/PoyingAllyCharacter.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "Core/PoyingRankEvaluator.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "Platform/PoyingSaveGame.h"
#include "World/PoyingArmySpawner.h"
#include "World/PoyingBattleObjectiveComponent.h"
#include "World/PoyingBattleOutpost.h"
#include "World/PoyingCampGate.h"
#include "World/PoyingPoolSubsystem.h"

APoyingHulaoBattlefieldManager::APoyingHulaoBattlefieldManager()
{
    PrimaryActorTick.bCanEverTick = true;

    ObjectiveComponent = CreateDefaultSubobject<UPoyingBattleObjectiveComponent>(TEXT("ObjectiveComponent"));
    LuBuDisplayName = NSLOCTEXT("PoyingHulao", "LuBuDisplayName", "鬼神 · 吕布");
}

void APoyingHulaoBattlefieldManager::BeginPlay()
{
    Super::BeginPlay();

    MoraleState.Reset();
    CurrentPhase = 1;
    TotalKills = 0;
    CentralKills = 0;
    BestCombo = 0;
    TotalDamageTaken = 0;
    CampaignElapsedTime = 0.f;
    bVictory = false;
    bCentralWaveQueued = false;
    bCentralReinforcementQueued = false;
    bLuBuSpawned = false;
    bDongZhuoWaveQueued = false;
    bHeroEnteredDongZhuoCamp = false;
    LastRankLetter = TEXT("-");
    TrackedEnemiesByPhase.Reset();
    ActiveLuBuBoss.Reset();

    if (const APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        LastObservedHeroHP = Hero->GetCurrentHP();
    }
    else
    {
        LastObservedHeroHP = -1;
    }

    if (HulaoMainGate)
    {
        HulaoMainGate->SetGateOpen(false, true);
    }

    if (CentralEnemySpawner)
    {
        CentralEnemySpawner->OnUnitSpawned.AddUniqueDynamic(this, &APoyingHulaoBattlefieldManager::HandleCentralUnitSpawned);
    }
    if (WestOutpostSpawner)
    {
        WestOutpostSpawner->OnUnitSpawned.AddUniqueDynamic(this, &APoyingHulaoBattlefieldManager::HandleOutpostUnitSpawned);
    }
    if (EastOutpostSpawner)
    {
        EastOutpostSpawner->OnUnitSpawned.AddUniqueDynamic(this, &APoyingHulaoBattlefieldManager::HandleOutpostUnitSpawned);
    }
    if (DongZhuoCampSpawner)
    {
        DongZhuoCampSpawner->OnUnitSpawned.AddUniqueDynamic(this, &APoyingHulaoBattlefieldManager::HandleDongZhuoUnitSpawned);
    }

    if (WestOutpost)
    {
        WestOutpost->OnOutpostCaptured.AddUniqueDynamic(this, &APoyingHulaoBattlefieldManager::HandleOutpostCaptured);
    }
    if (EastOutpost)
    {
        EastOutpost->OnOutpostCaptured.AddUniqueDynamic(this, &APoyingHulaoBattlefieldManager::HandleOutpostCaptured);
    }

    if (UPoyingPoolSubsystem* Pool = GetWorld() ? GetWorld()->GetSubsystem<UPoyingPoolSubsystem>() : nullptr)
    {
        TSubclassOf<APoyingEnemyCharacter> PrewarmClass = (CentralEnemySpawner && CentralEnemySpawner->InfantryClass)
            ? CentralEnemySpawner->InfantryClass
            : TSubclassOf<APoyingEnemyCharacter>(LoadClass<APoyingEnemyCharacter>(nullptr, TEXT("/Game/Poying/Blueprints/BP_Enemy_Infantry.BP_Enemy_Infantry_C")));
        if (!PrewarmClass)
        {
            PrewarmClass = APoyingEnemyCharacter::StaticClass();
        }
        Pool->PrewarmEnemies(PrewarmClass, 100);
    }

    StartPhase1();
}

void APoyingHulaoBattlefieldManager::Tick(float DeltaSeconds)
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
    }

    if (CurrentPhase == 1)
    {
        if (Hero && Hero->GetActorLocation().Y >= -14000.f)
        {
            AdvanceToPhase2();
        }
    }
    else if (CurrentPhase == 2)
    {
        EvaluatePhase2State();
    }
    else if (CurrentPhase == 3)
    {
        RefreshObjectiveState();

        const bool bWestDone = (!WestOutpost || WestOutpost->IsCaptured());
        const bool bEastDone = (!EastOutpost || EastOutpost->IsCaptured());
        if (bWestDone && bEastDone)
        {
            AdvanceToPhase4();
        }
    }
    else if (CurrentPhase == 4)
    {
        if (bLuBuSpawned && (!ActiveLuBuBoss.IsValid() || !ActiveLuBuBoss->IsAlive()))
        {
            AdvanceToPhase5And6();
        }
    }
    else if (CurrentPhase == 6)
    {
        if (Hero && Hero->GetActorLocation().Y >= 31000.f)
        {
            bHeroEnteredDongZhuoCamp = true;
        }

        const int32 PendingCamp = DongZhuoCampSpawner ? DongZhuoCampSpawner->GetPendingSpawnCount() : 0;
        const int32 LivingCamp = CountLivingEnemiesInGroup(6);
        if (bHeroEnteredDongZhuoCamp && bDongZhuoWaveQueued && PendingCamp == 0 && LivingCamp == 0)
        {
            CompleteCampaignVictory();
        }
    }
}

FText APoyingHulaoBattlefieldManager::GetStageObjectiveText() const
{
    if (ObjectiveComponent)
    {
        return ObjectiveComponent->GetObjectiveTitle();
    }
    return FText::GetEmpty();
}

FVector APoyingHulaoBattlefieldManager::GetCurrentObjectiveLocation() const
{
    if (ObjectiveComponent)
    {
        return ObjectiveComponent->GetObjectiveLocation();
    }
    return CentralBattlePoint;
}

void APoyingHulaoBattlefieldManager::HandleCentralUnitSpawned(AActor* SpawnedUnit)
{
    if (APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(SpawnedUnit))
    {
        RegisterTrackedEnemy(Enemy, 2);
        if (CurrentPhase == 2)
        {
            RefreshObjectiveState();
        }
    }
}

void APoyingHulaoBattlefieldManager::HandleOutpostUnitSpawned(AActor* SpawnedUnit)
{
    if (APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(SpawnedUnit))
    {
        RegisterTrackedEnemy(Enemy, 3);
    }
}

void APoyingHulaoBattlefieldManager::HandleDongZhuoUnitSpawned(AActor* SpawnedUnit)
{
    if (APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(SpawnedUnit))
    {
        RegisterTrackedEnemy(Enemy, 6);
    }
}

void APoyingHulaoBattlefieldManager::RegisterTrackedEnemy(APoyingEnemyCharacter* Enemy, int32 PhaseTag)
{
    if (!Enemy)
    {
        return;
    }

    TrackedEnemiesByPhase.Add(Enemy, PhaseTag);
    Enemy->OnEnemyDefeated.AddUniqueDynamic(this, &APoyingHulaoBattlefieldManager::HandleEnemyDefeated);
}

void APoyingHulaoBattlefieldManager::HandleEnemyDefeated(APoyingEnemyCharacter* DefeatedEnemy)
{
    if (!DefeatedEnemy || bVictory)
    {
        return;
    }

    ++TotalKills;

    const int32* FoundPhaseTag = TrackedEnemiesByPhase.Find(DefeatedEnemy);
    if (FoundPhaseTag && *FoundPhaseTag == 2)
    {
        ++CentralKills;
    }

    const EPoyingEnemyKind DefeatedKind = DefeatedEnemy->GetEnemyKind();
    const bool bIsLuBu = (ActiveLuBuBoss.IsValid() && DefeatedEnemy == ActiveLuBuBoss.Get());
    const bool bIsGeneral = bIsLuBu || (DefeatedKind == EPoyingEnemyKind::General);
    const bool bIsElite = (DefeatedKind == EPoyingEnemyKind::Captain);
    MoraleState.OnEnemyDefeated(bIsElite, bIsGeneral);
    CheckEnemyMoraleCollapse();

    if (CurrentPhase == 2)
    {
        EvaluatePhase2State();
    }
    else if (CurrentPhase == 4 && bIsLuBu)
    {
        AdvanceToPhase5And6();
    }
    else if (CurrentPhase == 6)
    {
        const int32 PendingCamp = DongZhuoCampSpawner ? DongZhuoCampSpawner->GetPendingSpawnCount() : 0;
        if (bHeroEnteredDongZhuoCamp && bDongZhuoWaveQueued && PendingCamp == 0 && CountLivingEnemiesInGroup(6) == 0)
        {
            CompleteCampaignVictory();
        }
    }
}

void APoyingHulaoBattlefieldManager::HandleOutpostCaptured(APoyingBattleOutpost* CapturedOutpost)
{
    if (!CapturedOutpost || bVictory)
    {
        return;
    }

    MoraleState.OnBannerCaptured();
    CheckEnemyMoraleCollapse();

    SpawnAllyReinforcementsAt(CapturedOutpost->GetActorLocation(), 8);

    const FString OutpostMsg = FString::Printf(
        TEXT("%s 已占领！我军士气大振，蓝军援军赶到！"),
        *CapturedOutpost->GetOutpostName().ToString());
    BroadcastBannerMessage(OutpostMsg, FColor(80, 220, 255), 4.5f);

    if (CurrentPhase == 3)
    {
        RefreshObjectiveState();
        const bool bWestDone = (!WestOutpost || WestOutpost->IsCaptured());
        const bool bEastDone = (!EastOutpost || EastOutpost->IsCaptured());
        if (bWestDone && bEastDone)
        {
            AdvanceToPhase4();
        }
    }
}

int32 APoyingHulaoBattlefieldManager::CountLivingEnemiesInGroup(int32 PhaseTag) const
{
    int32 LivingCount = 0;
    for (const TPair<TWeakObjectPtr<APoyingEnemyCharacter>, int32>& Pair : TrackedEnemiesByPhase)
    {
        if (Pair.Value == PhaseTag)
        {
            if (const APoyingEnemyCharacter* Enemy = Pair.Key.Get())
            {
                if (Enemy->IsAlive())
                {
                    ++LivingCount;
                }
            }
        }
    }
    return LivingCount;
}

int32 APoyingHulaoBattlefieldManager::GetCapturedOutpostCount() const
{
    int32 CapturedCount = 0;
    if (WestOutpost && WestOutpost->IsCaptured())
    {
        ++CapturedCount;
    }
    if (EastOutpost && EastOutpost->IsCaptured())
    {
        ++CapturedCount;
    }
    return CapturedCount;
}

FVector APoyingHulaoBattlefieldManager::ResolvePhase3ObjectiveLocation() const
{
    if (WestOutpost && !WestOutpost->IsCaptured())
    {
        return WestOutpost->GetActorLocation();
    }
    if (EastOutpost && !EastOutpost->IsCaptured())
    {
        return EastOutpost->GetActorLocation();
    }
    return LuBuArenaCenter;
}

void APoyingHulaoBattlefieldManager::RefreshObjectiveState()
{
    if (!ObjectiveComponent)
    {
        return;
    }

    if (bVictory)
    {
        const FText VictoryTitle = FText::Format(
            NSLOCTEXT("PoyingHulao", "ObjVictory", "虎牢关大捷！破董卓大营 · 评级：{0}"),
            FText::FromString(LastRankLetter));
        ObjectiveComponent->SetObjective(6, VictoryTitle, DongZhuoCampCenter);
        return;
    }

    switch (CurrentPhase)
    {
    case 1:
        ObjectiveComponent->SetObjective(
            1,
            NSLOCTEXT("PoyingHulao", "ObjPhase1", "第一阶段 · 联军南营出征，策马奔赴中央战场 (按M唤马)"),
            CentralBattlePoint);
        break;

    case 2:
    {
        const int32 PendingCentral = CentralEnemySpawner ? CentralEnemySpawner->GetPendingSpawnCount() : 0;
        const int32 RemainingCentral = CountLivingEnemiesInGroup(2) + PendingCentral;
        const FText Phase2Text = FText::FromString(
            FString::Printf(TEXT("第二阶段 · 中央会战击敌 %d / 45 (%d 敌军)"), CentralKills, RemainingCentral));
        ObjectiveComponent->SetObjective(2, Phase2Text, CentralBattlePoint);
        break;
    }

    case 3:
    {
        const int32 CapturedCount = GetCapturedOutpostCount();
        const FText Phase3Text = FText::FromString(
            FString::Printf(TEXT("第三阶段 · 斩杀东西据点伍长，占领双翼据点 (%d/2)"), CapturedCount));
        ObjectiveComponent->SetObjective(3, Phase3Text, ResolvePhase3ObjectiveLocation());
        break;
    }

    case 4:
        ObjectiveComponent->SetObjective(
            4,
            NSLOCTEXT("PoyingHulao", "ObjPhase4", "第四阶段 · 虎牢关前战吕布！击败鬼神吕布开启城门"),
            LuBuArenaCenter);
        break;

    case 5:
    case 6:
    default:
        ObjectiveComponent->SetObjective(
            6,
            NSLOCTEXT("PoyingHulao", "ObjPhase6", "第六阶段 · 虎牢关门大开！突入董卓大营清敌破寨"),
            DongZhuoCampCenter);
        break;
    }
}

void APoyingHulaoBattlefieldManager::EvaluatePhase2State()
{
    if (CurrentPhase != 2 || bVictory)
    {
        return;
    }

    if (CentralKills >= 24 && !bCentralReinforcementQueued)
    {
        bCentralReinforcementQueued = true;

        if (CentralEnemySpawner)
        {
            CentralEnemySpawner->QueueWaveSpawn(24, 6, 4, 2, nullptr);
        }

        const APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
        const FVector ReinforceAnchor = Hero ? Hero->GetActorLocation() : CentralBattlePoint;
        SpawnAllyReinforcementsAt(ReinforceAnchor, 6);

        BroadcastBannerMessage(TEXT("敌军援军压境！联军先登营同步驰援！"), FColor(255, 165, 60), 4.5f);
    }

    RefreshObjectiveState();

    const int32 PendingCentral = CentralEnemySpawner ? CentralEnemySpawner->GetPendingSpawnCount() : 0;
    const int32 LivingCentral = CountLivingEnemiesInGroup(2);
    if (CentralKills >= 45 || (bCentralWaveQueued && bCentralReinforcementQueued && PendingCentral == 0 && LivingCentral == 0))
    {
        AdvanceToPhase3();
    }
}

void APoyingHulaoBattlefieldManager::StartPhase1()
{
    CurrentPhase = 1;

    if (AllySouthSpawner)
    {
        AllySouthSpawner->bSpawnAllies = true;
        AllySouthSpawner->QueueAllyWaveSpawn(16);
    }

    if (CentralEnemySpawner)
    {
        CentralEnemySpawner->QueueWaveSpawn(18, 4, 2, 0, nullptr);
    }

    RefreshObjectiveState();
    OnPhaseChanged.Broadcast(1);
    BroadcastBannerMessage(TEXT("虎牢关会战开启！联军南营出征，直扑中央战场！"), FColor(255, 220, 90), 5.0f);
}

void APoyingHulaoBattlefieldManager::AdvanceToPhase2()
{
    if (CurrentPhase >= 2)
    {
        return;
    }

    CurrentPhase = 2;

    if (CentralEnemySpawner)
    {
        CentralEnemySpawner->QueueWaveSpawn(56, 14, 12, 2, nullptr);
        bCentralWaveQueued = true;
    }

    RefreshObjectiveState();
    OnPhaseChanged.Broadcast(2);
    BroadcastBannerMessage(TEXT("第二阶段 · 虎牢中军大会战：击破董卓先锋军团（百人混战）！"), FColor(255, 195, 70), 5.0f);
}

void APoyingHulaoBattlefieldManager::AdvanceToPhase3()
{
    if (CurrentPhase >= 3)
    {
        return;
    }

    CurrentPhase = 3;

    if (WestOutpostSpawner)
    {
        WestOutpostSpawner->QueueWaveSpawn(30, 8, 6, 2, WestOutpost.Get());
    }
    if (EastOutpostSpawner)
    {
        EastOutpostSpawner->QueueWaveSpawn(30, 8, 6, 2, EastOutpost.Get());
    }

    RefreshObjectiveState();
    OnPhaseChanged.Broadcast(3);
    BroadcastBannerMessage(TEXT("中央先锋已溃！速取东西双翼据点！"), FColor(255, 210, 80), 4.5f);
}

void APoyingHulaoBattlefieldManager::AdvanceToPhase4()
{
    if (CurrentPhase >= 4)
    {
        return;
    }

    CurrentPhase = 4;

    if (UWorld* World = GetWorld())
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

        UClass* BossCls = LuBuBossClass ? LuBuBossClass.Get() : APoyingEnemyCharacter::StaticClass();
        const FVector BossSpawnLoc = LuBuArenaCenter + FVector(0.f, 0.f, 92.f);
        const FRotator FacingSouth(0.f, -90.f, 0.f);

        if (APoyingEnemyCharacter* LuBu = World->SpawnActor<APoyingEnemyCharacter>(BossCls, BossSpawnLoc, FacingSouth, SpawnParams))
        {
            if (!LuBu->GetController())
            {
                LuBu->SpawnDefaultController();
            }
            LuBu->SetActorScale3D(FVector(1.10f, 1.10f, 1.10f));
            LuBu->Tags.AddUnique(FName(TEXT("LuBuBoss")));
            ActiveLuBuBoss = LuBu;
            bLuBuSpawned = true;
            RegisterTrackedEnemy(LuBu, 4);
        }

        // Spawn 36 Xiliang Royal Guard (22 Infantry, 8 Shield, 6 Archer) in a wide ring around LuBuArenaCenter.
        TSubclassOf<APoyingEnemyCharacter> GuardInfantryCls = (CentralEnemySpawner && CentralEnemySpawner->InfantryClass)
            ? CentralEnemySpawner->InfantryClass
            : TSubclassOf<APoyingEnemyCharacter>(APoyingEnemyCharacter::StaticClass());
        TSubclassOf<APoyingEnemyCharacter> GuardShieldCls = (CentralEnemySpawner && CentralEnemySpawner->ShieldClass)
            ? CentralEnemySpawner->ShieldClass
            : GuardInfantryCls;
        TSubclassOf<APoyingEnemyCharacter> GuardArcherCls = (CentralEnemySpawner && CentralEnemySpawner->ArcherClass)
            ? CentralEnemySpawner->ArcherClass
            : GuardInfantryCls;

        UPoyingPoolSubsystem* Pool = World->GetSubsystem<UPoyingPoolSubsystem>();

        auto SpawnGuardRing = [this, World, Pool, &SpawnParams, &FacingSouth](
            TSubclassOf<APoyingEnemyCharacter> GuardClass,
            int32 Count,
            float BaseRadiusCm,
            float RadiusJitterCm,
            float AngleOffsetRad)
        {
            if (!GuardClass || Count <= 0)
            {
                return;
            }

            for (int32 Idx = 0; Idx < Count; ++Idx)
            {
                const float AngleRad = AngleOffsetRad + (static_cast<float>(Idx) / static_cast<float>(Count)) * 2.f * PI;
                const float RingDist = BaseRadiusCm + ((Idx % 2 == 0) ? 0.f : RadiusJitterCm);
                const FVector GuardLoc(
                    LuBuArenaCenter.X + FMath::Cos(AngleRad) * RingDist,
                    LuBuArenaCenter.Y + FMath::Sin(AngleRad) * RingDist,
                    LuBuArenaCenter.Z + 92.f);

                APoyingEnemyCharacter* Guard = Pool
                    ? Pool->SpawnPooledEnemy(GuardClass, GuardLoc, FacingSouth)
                    : World->SpawnActor<APoyingEnemyCharacter>(GuardClass.Get(), GuardLoc, FacingSouth, SpawnParams);
                if (Guard)
                {
                    if (!Guard->GetController())
                    {
                        Guard->SpawnDefaultController();
                    }
                    RegisterTrackedEnemy(Guard, 4);
                }
            }
        };

        SpawnGuardRing(GuardShieldCls, 8, 900.f, 150.f, -PI * 0.5f);
        SpawnGuardRing(GuardInfantryCls, 22, 1450.f, 350.f, 0.f);
        SpawnGuardRing(GuardArcherCls, 6, 2200.f, 150.f, PI * 0.16f);
    }

    RefreshObjectiveState();
    OnPhaseChanged.Broadcast(4);
    BroadcastBannerMessage(
        FString::Printf(TEXT("%s 策马出关！无人可挡！"), *LuBuDisplayName.ToString()),
        FColor(255, 75, 55),
        5.5f);
}

void APoyingHulaoBattlefieldManager::AdvanceToPhase5And6()
{
    if (CurrentPhase >= 5)
    {
        return;
    }

    CurrentPhase = 5;
    OnPhaseChanged.Broadcast(5);

    if (HulaoMainGate)
    {
        HulaoMainGate->SetGateOpen(true);
    }

    const FVector GateAnchor = HulaoMainGate ? HulaoMainGate->GetActorLocation() : LuBuArenaCenter;
    SpawnAllyReinforcementsAt(GateAnchor, 10);

    if (DongZhuoCampSpawner)
    {
        DongZhuoCampSpawner->QueueWaveSpawn(44, 14, 10, 4, nullptr);
        bDongZhuoWaveQueued = true;
    }

    CurrentPhase = 6;
    RefreshObjectiveState();
    OnPhaseChanged.Broadcast(6);
    BroadcastBannerMessage(TEXT("吕布败退！虎牢关城门大开！直捣董卓大营！"), FColor(255, 215, 70), 5.5f);
}

void APoyingHulaoBattlefieldManager::CompleteCampaignVictory()
{
    if (bVictory)
    {
        return;
    }

    bVictory = true;

    if (UPoyingCrowdSubsystem* Crowd = GetWorld() ? GetWorld()->GetSubsystem<UPoyingCrowdSubsystem>() : nullptr)
    {
        Crowd->RoutAllRegularEnemies();
    }

    const int32 RankGrade = camp::evaluateRankGrade({camp::GameMode::Campaign, CampaignElapsedTime, TotalDamageTaken, BestCombo});
    const FString RankLetter = FString::Printf(TEXT("%c"), camp::rankGradeLetter(RankGrade));
    LastRankLetter = RankLetter;

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
        {
            Platform->RecordCampaignResult(RankGrade, CampaignElapsedTime, BestCombo, TotalKills);
        }
    }

    UPoyingSaveGame::RecordCampaignVictory(TEXT("L_HulaoPass"), TotalKills, BestCombo, CampaignElapsedTime, LastRankLetter);

    RefreshObjectiveState();
    BroadcastBannerMessage(
        FString::Printf(TEXT("虎牢关大捷！董卓大营已破！战功评级：%s"), *LastRankLetter),
        FColor(255, 230, 90),
        6.0f);

    OnCampaignVictory.Broadcast(RankGrade, RankLetter);
}

void APoyingHulaoBattlefieldManager::SpawnAllyReinforcementsAt(const FVector& AnchorLocation, int32 Count)
{
    UWorld* World = GetWorld();
    if (!World || Count <= 0)
    {
        return;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    const FRotator FacingNorth(0.f, 90.f, 0.f);
    for (int32 Idx = 0; Idx < Count; ++Idx)
    {
        const float AngleRad = (static_cast<float>(Idx) / static_cast<float>(Count)) * 2.f * PI;
        const FVector Offset(FMath::Cos(AngleRad) * 280.f, FMath::Sin(AngleRad) * 280.f, 92.f);
        if (APoyingAllyCharacter* Ally = World->SpawnActor<APoyingAllyCharacter>(
            APoyingAllyCharacter::StaticClass(),
            AnchorLocation + Offset,
            FacingNorth,
            SpawnParams))
        {
            if (!Ally->GetController())
            {
                Ally->SpawnDefaultController();
            }
        }
    }
}

void APoyingHulaoBattlefieldManager::CheckEnemyMoraleCollapse()
{
    if (!MoraleState.ShouldTriggerEnemyCollapse())
    {
        return;
    }

    MoraleState.bEnemyRoutTriggered = true;

    for (const TPair<TWeakObjectPtr<APoyingEnemyCharacter>, int32>& Pair : TrackedEnemiesByPhase)
    {
        APoyingEnemyCharacter* Enemy = Pair.Key.Get();
        if (Enemy && Enemy->IsAlive() && Enemy->GetEnemyKind() != EPoyingEnemyKind::General)
        {
            Enemy->TriggerMoraleRout();
        }
    }

    BroadcastBannerMessage(TEXT("董卓军士气崩溃！敌卒四散溃逃！"), FColor(255, 200, 50), 4.5f);
}

void APoyingHulaoBattlefieldManager::BroadcastBannerMessage(const FString& Message, const FColor& Color, float DurationSeconds) const
{
    UE_LOG(LogTemp, Log, TEXT("[HulaoPass] %s"), *Message);
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, DurationSeconds, Color, Message);
    }
}
