#include "World/PoyingArmySpawner.h"
#include "Characters/PoyingAllyCharacter.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "World/PoyingBattleOutpost.h"
#include "World/PoyingPoolSubsystem.h"

APoyingArmySpawner::APoyingArmySpawner()
{
    PrimaryActorTick.bCanEverTick = true;

    SpawnerRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SpawnerRoot"));
    SetRootComponent(SpawnerRoot);
}

void APoyingArmySpawner::QueueWaveSpawn(
    int32 InfantryCount,
    int32 ShieldCount,
    int32 ArcherCount,
    int32 CaptainCount,
    APoyingBattleOutpost* OptionalOutpost)
{
    if (bSpawnAllies)
    {
        const int32 TotalAllies =
            FMath::Max(0, InfantryCount) +
            FMath::Max(0, ShieldCount) +
            FMath::Max(0, ArcherCount) +
            FMath::Max(0, CaptainCount);
        QueueAllyWaveSpawn(TotalAllies);
        return;
    }

    auto EnqueueClass = [this, OptionalOutpost](TSubclassOf<APoyingEnemyCharacter> EnemyCls, int32 Count)
    {
        if (Count <= 0)
        {
            return;
        }
        UClass* ResolvedCls = EnemyCls ? EnemyCls.Get() : APoyingEnemyCharacter::StaticClass();
        for (int32 Idx = 0; Idx < Count; ++Idx)
        {
            FPendingSpawnEntry Entry;
            Entry.UnitClass = ResolvedCls;
            Entry.bIsAlly = false;
            Entry.TargetOutpost = OptionalOutpost;
            PendingQueue.Add(Entry);
        }
    };

    EnqueueClass(InfantryClass, InfantryCount);
    EnqueueClass(ShieldClass, ShieldCount);
    EnqueueClass(ArcherClass, ArcherCount);
    EnqueueClass(CaptainClass, CaptainCount);
}

void APoyingArmySpawner::QueueAllyWaveSpawn(int32 AllyCount)
{
    if (AllyCount <= 0)
    {
        return;
    }

    UClass* ResolvedAllyCls = AllyClass ? AllyClass.Get() : APoyingAllyCharacter::StaticClass();
    for (int32 Idx = 0; Idx < AllyCount; ++Idx)
    {
        FPendingSpawnEntry Entry;
        Entry.UnitClass = ResolvedAllyCls;
        Entry.bIsAlly = true;
        Entry.TargetOutpost.Reset();
        PendingQueue.Add(Entry);
    }
}

void APoyingArmySpawner::CancelPendingSpawns()
{
    PendingQueue.Reset();
    QueueHeadIndex = 0;
}

void APoyingArmySpawner::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (QueueHeadIndex >= PendingQueue.Num())
    {
        if (PendingQueue.Num() > 0)
        {
            PendingQueue.Reset();
            QueueHeadIndex = 0;
        }
        return;
    }

    const int32 BatchLimit = FMath::Max(1, MaxSpawnsPerFrame);
    int32 SpawnedThisFrame = 0;

    while (QueueHeadIndex < PendingQueue.Num() && SpawnedThisFrame < BatchLimit)
    {
        const FPendingSpawnEntry Entry = PendingQueue[QueueHeadIndex++];
        if (AActor* Spawned = ExecuteSingleSpawn(Entry))
        {
            OnUnitSpawned.Broadcast(Spawned);
        }
        ++SpawnedThisFrame;
    }

    if (QueueHeadIndex >= PendingQueue.Num())
    {
        PendingQueue.Reset();
        QueueHeadIndex = 0;
    }
}

FVector APoyingArmySpawner::ComputeSpawnLocation() const
{
    const FVector Origin = GetActorLocation();
    const float Radius = FMath::Max(100.f, SpawnRadiusCm);
    const float AngleRad = FMath::FRandRange(0.f, 2.f * PI);
    const float Dist = FMath::Sqrt(FMath::FRandRange(0.f, 1.f)) * Radius;

    FVector Candidate(
        Origin.X + FMath::Cos(AngleRad) * Dist,
        Origin.Y + FMath::Sin(AngleRad) * Dist,
        Origin.Z + 92.f);

    if (const UWorld* World = GetWorld())
    {
        FHitResult GroundHit;
        const FVector TraceStart(Candidate.X, Candidate.Y, Origin.Z + 1200.f);
        const FVector TraceEnd(Candidate.X, Candidate.Y, Origin.Z - 1200.f);
        FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PoyingArmySpawnerGround), false, this);
        if (World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, ECC_WorldStatic, QueryParams))
        {
            Candidate.Z = GroundHit.ImpactPoint.Z + 92.f;
        }
    }

    return Candidate;
}

AActor* APoyingArmySpawner::ExecuteSingleSpawn(const FPendingSpawnEntry& Entry)
{
    UWorld* World = GetWorld();
    if (!World || !Entry.UnitClass)
    {
        return nullptr;
    }

    const FVector SpawnLoc = ComputeSpawnLocation();
    const FRotator SpawnRot = Entry.bIsAlly
        ? FRotator(0.f, 90.f, 0.f)
        : FRotator(0.f, -90.f, 0.f);

    AActor* SpawnedActor = nullptr;
    if (!Entry.bIsAlly && Entry.UnitClass->IsChildOf(APoyingEnemyCharacter::StaticClass()))
    {
        if (UPoyingPoolSubsystem* Pool = World->GetSubsystem<UPoyingPoolSubsystem>())
        {
            TSubclassOf<APoyingEnemyCharacter> EnemySubClass(Entry.UnitClass.Get());
            SpawnedActor = Pool->SpawnPooledEnemy(EnemySubClass, SpawnLoc, SpawnRot);
        }
    }

    if (!SpawnedActor)
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
        SpawnedActor = World->SpawnActor<AActor>(Entry.UnitClass.Get(), SpawnLoc, SpawnRot, SpawnParams);
    }

    if (!SpawnedActor)
    {
        return nullptr;
    }

    if (APawn* SpawnedPawn = Cast<APawn>(SpawnedActor))
    {
        if (!SpawnedPawn->GetController())
        {
            SpawnedPawn->SpawnDefaultController();
        }
    }

    if (!Entry.bIsAlly)
    {
        if (APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(SpawnedActor))
        {
            if (APoyingBattleOutpost* Outpost = Entry.TargetOutpost.Get())
            {
                Outpost->RegisterGarrisonEnemy(Enemy);
            }
        }
    }

    return SpawnedActor;
}
