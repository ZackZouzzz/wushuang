#include "World/PoyingBenchmarkSubsystem.h"

#include "AI/NavigationSystemBase.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Combat/PoyingVfxPoolSubsystem.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "RHI.h"
#include "UnrealClient.h"
#include "World/PoyingCampGate.h"
#include "World/PoyingPoolSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogPoyingBenchmark, Log, All);

namespace
{
    FString FormatResolutionString()
    {
        if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
        {
            const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
            return FString::Printf(TEXT("%dx%d"), Size.X, Size.Y);
        }
        return TEXT("Unknown");
    }

    float ComputeAverage(const TArray<float>& Values)
    {
        if (Values.IsEmpty())
        {
            return 0.f;
        }
        double Sum = 0.0;
        for (const float V : Values)
        {
            Sum += static_cast<double>(V);
        }
        return static_cast<float>(Sum / static_cast<double>(Values.Num()));
    }

    float ComputePercentile(TArray<float> Values, float Percentile01)
    {
        if (Values.IsEmpty())
        {
            return 0.f;
        }
        Values.Sort();
        const int32 Index = FMath::Clamp(
            FMath::CeilToInt(static_cast<float>(Values.Num()) * Percentile01) - 1,
            0,
            Values.Num() - 1);
        return Values[Index];
    }
}

bool UPoyingBenchmarkSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UPoyingBenchmarkSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    IConsoleManager& Console = IConsoleManager::Get();

    if (IConsoleObject* CmdCrowd = Console.RegisterConsoleCommand(
            TEXT("Poying.BenchmarkCrowd"),
            TEXT("Spawn <Count> (0..600) pooled soldiers around hero/arena and measure frame timings. 0 clears crowd."),
            FConsoleCommandWithArgsDelegate::CreateWeakLambda(this, [this](const TArray<FString>& Args)
            {
                const int32 Count = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 100;
                if (Count <= 0)
                {
                    ClearBenchmarkCrowd();
                }
                else
                {
                    StartCrowdBenchmark(FMath::Clamp(Count, 1, 600));
                }
            }),
            ECVF_Default))
    {
        RegisteredConsoleCommands.Add(CmdCrowd);
    }

    if (IConsoleObject* CmdFull = Console.RegisterConsoleCommand(
            TEXT("Poying.RunFullBenchmark"),
            TEXT("Run automated 100 -> 200 -> 500 soldier hardware benchmark and save report to Saved/Benchmarks/HulaoCrowdBenchmark.txt."),
            FConsoleCommandDelegate::CreateWeakLambda(this, [this]()
            {
                RunFullBenchmark();
            }),
            ECVF_Default))
    {
        RegisteredConsoleCommands.Add(CmdFull);
    }

    if (IConsoleObject* CmdNav = Console.RegisterConsoleCommand(
            TEXT("Poying.VerifyGateNavMesh"),
            TEXT("Verify closed vs open NavMesh pathfinding across HulaoMainGate and write Saved/Benchmarks/HulaoNavMeshCheck.txt."),
            FConsoleCommandDelegate::CreateWeakLambda(this, [this]()
            {
                VerifyGateNavMesh();
            }),
            ECVF_Default))
    {
        RegisteredConsoleCommands.Add(CmdNav);
    }
}

void UPoyingBenchmarkSubsystem::Deinitialize()
{
    IConsoleManager& Console = IConsoleManager::Get();
    for (IConsoleObject* Cmd : RegisteredConsoleCommands)
    {
        if (Cmd)
        {
            Console.UnregisterConsoleObject(Cmd, false);
        }
    }
    RegisteredConsoleCommands.Reset();

    Super::Deinitialize();
}

void UPoyingBenchmarkSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    if (FParse::Param(FCommandLine::Get(), TEXT("PoyingAutoBench")))
    {
        bAutoBenchMode = true;
        BenchPhase = EBenchPhase::AutoBenchDelay;
        PhaseTimer = 0.f;
        StatusText = TEXT("AutoBench: waiting 2.0s before 100/200/500 benchmark...");
        UE_LOG(LogPoyingBenchmark, Log, TEXT("[POYING_BENCHMARK] -PoyingAutoBench detected. Starting full benchmark in %.1fs."), AutoBenchDelaySec);
    }
}

TStatId UPoyingBenchmarkSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UPoyingBenchmarkSubsystem, STATGROUP_Tickables);
}

bool UPoyingBenchmarkSubsystem::IsTickable() const
{
    const UWorld* World = GetWorld();
    return World != nullptr && World->IsGameWorld();
}

bool UPoyingBenchmarkSubsystem::IsBenchmarkRunning() const
{
    return BenchPhase != EBenchPhase::Idle || NavCheckPhase != ENavCheckPhase::Idle;
}

void UPoyingBenchmarkSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    const float ClampedDelta = FMath::Max(DeltaTime, 0.0001f);
    const float InstantFps = 1.f / ClampedDelta;
    const float InstantGtMs = static_cast<float>(FPlatformTime::ToMilliseconds(GGameThreadTime));
    const float InstantRtMs = static_cast<float>(FPlatformTime::ToMilliseconds(GRenderThreadTime));
    const float InstantGpuMs = static_cast<float>(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));

    constexpr float Alpha = 0.15f;
    LiveFps = (LiveFps <= 0.f) ? InstantFps : FMath::Lerp(LiveFps, InstantFps, Alpha);
    LiveGameThreadMs = (LiveGameThreadMs <= 0.f) ? InstantGtMs : FMath::Lerp(LiveGameThreadMs, InstantGtMs, Alpha);
    LiveRenderThreadMs = (LiveRenderThreadMs <= 0.f) ? InstantRtMs : FMath::Lerp(LiveRenderThreadMs, InstantRtMs, Alpha);
    LiveGpuMs = (LiveGpuMs <= 0.f) ? InstantGpuMs : FMath::Lerp(LiveGpuMs, InstantGpuMs, Alpha);

    if (NavCheckPhase != ENavCheckPhase::Idle)
    {
        TickNavMeshCheck(DeltaTime);
    }

    if (BenchPhase == EBenchPhase::Idle)
    {
        return;
    }

    PhaseTimer += DeltaTime;

    if (BenchPhase == EBenchPhase::AutoBenchDelay)
    {
        if (PhaseTimer >= AutoBenchDelaySec)
        {
            RunFullBenchmark();
        }
        return;
    }

    if (BenchPhase == EBenchPhase::Warmup)
    {
        const int32 TargetCount = PendingTiers.IsValidIndex(CurrentTierIndex) ? PendingTiers[CurrentTierIndex] : 0;
        StatusText = FString::Printf(
            TEXT("Bench %d soldiers: Warmup %.1f/%.1fs (%.1f FPS)"),
            TargetCount,
            FMath::Min(PhaseTimer, WarmupDurationSec),
            WarmupDurationSec,
            LiveFps);

        if (PhaseTimer >= WarmupDurationSec)
        {
            BenchPhase = EBenchPhase::Sampling;
            PhaseTimer = 0.f;
            FrameMsSamples.Reset();
            GameThreadMsSamples.Reset();
            RenderThreadMsSamples.Reset();
            GpuMsSamples.Reset();
        }
        return;
    }

    if (BenchPhase == EBenchPhase::Sampling)
    {
        FrameMsSamples.Add(ClampedDelta * 1000.f);
        GameThreadMsSamples.Add(InstantGtMs);
        RenderThreadMsSamples.Add(InstantRtMs);
        GpuMsSamples.Add(InstantGpuMs);

        const int32 TargetCount = PendingTiers.IsValidIndex(CurrentTierIndex) ? PendingTiers[CurrentTierIndex] : 0;
        StatusText = FString::Printf(
            TEXT("Bench %d soldiers: Sampling %.1f/%.1fs (%.1f FPS | GT %.1fms RT %.1fms GPU %.1fms)"),
            TargetCount,
            FMath::Min(PhaseTimer, SampleDurationSec),
            SampleDurationSec,
            LiveFps,
            LiveGameThreadMs,
            LiveRenderThreadMs,
            LiveGpuMs);

        if (PhaseTimer >= SampleDurationSec)
        {
            FinalizeCurrentTier();
            ++CurrentTierIndex;

            if (PendingTiers.IsValidIndex(CurrentTierIndex))
            {
                BeginCurrentTier();
            }
            else
            {
                BenchPhase = EBenchPhase::Idle;
                if (bWriteFullReportOnComplete)
                {
                    WriteCrowdBenchmarkReport();
                }

                if (bAutoBenchMode)
                {
                    bAutoBenchExitPending = true;
                    VerifyGateNavMesh();
                }
                else
                {
                    StatusText = TEXT("Benchmark Complete");
                }
            }
        }
    }
}

void UPoyingBenchmarkSubsystem::StartCrowdBenchmark(int32 SoldierCount)
{
    const int32 ClampedCount = FMath::Clamp(SoldierCount, 1, 600);
    PendingTiers = { ClampedCount };
    CurrentTierIndex = 0;
    CompletedResults.Reset();
    bWriteFullReportOnComplete = false;
    BeginCurrentTier();
}

void UPoyingBenchmarkSubsystem::RunFullBenchmark()
{
    PendingTiers = { 100, 200, 500 };
    CurrentTierIndex = 0;
    CompletedResults.Reset();
    bWriteFullReportOnComplete = true;
    BeginCurrentTier();
}

void UPoyingBenchmarkSubsystem::ClearBenchmarkCrowd()
{
    BenchPhase = EBenchPhase::Idle;
    PendingTiers.Reset();
    CurrentTierIndex = INDEX_NONE;
    PhaseTimer = 0.f;

    if (UWorld* World = GetWorld())
    {
        if (UPoyingPoolSubsystem* Pool = World->GetSubsystem<UPoyingPoolSubsystem>())
        {
            Pool->ReleaseAllActivePooledEnemies();
        }
    }

    StatusText = TEXT("Benchmark Cleared");
    UE_LOG(LogPoyingBenchmark, Log, TEXT("[POYING_BENCHMARK] Cleared all active pooled enemies."));
}

TSubclassOf<APoyingEnemyCharacter> UPoyingBenchmarkSubsystem::ResolveBenchmarkEnemyClass() const
{
    static const TCHAR* CandidatePaths[] =
    {
        TEXT("/Game/Poying/Blueprints/BP_Enemy_Infantry.BP_Enemy_Infantry_C"),
        TEXT("/Game/Poying/Blueprints/BP_EnemyInfantry.BP_EnemyInfantry_C")
    };

    for (const TCHAR* Path : CandidatePaths)
    {
        if (UClass* LoadedClass = LoadClass<APoyingEnemyCharacter>(nullptr, Path))
        {
            return LoadedClass;
        }
    }

    return APoyingEnemyCharacter::StaticClass();
}

void UPoyingBenchmarkSubsystem::SpawnCrowdRing(int32 Count)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    UPoyingPoolSubsystem* Pool = World->GetSubsystem<UPoyingPoolSubsystem>();
    if (!Pool)
    {
        UE_LOG(LogPoyingBenchmark, Warning, TEXT("[POYING_BENCHMARK] UPoyingPoolSubsystem unavailable."));
        return;
    }

    Pool->ReleaseAllActivePooledEnemies();

    const TSubclassOf<APoyingEnemyCharacter> EnemyClass = ResolveBenchmarkEnemyClass();
    FVector Center(0.f, 2000.f, 100.f);
    if (const APawn* HeroPawn = UGameplayStatics::GetPlayerPawn(World, 0))
    {
        Center = HeroPawn->GetActorLocation();
    }

    int32 Spawned = 0;
    int32 RingIndex = 0;
    constexpr float BaseRadiusCm = 750.f;
    constexpr float RingSpacingCm = 260.f;
    constexpr float ArcSpacingCm = 240.f;

    while (Spawned < Count)
    {
        const float Radius = BaseRadiusCm + static_cast<float>(RingIndex) * RingSpacingCm;
        const float Circumference = 2.f * PI * Radius;
        const int32 RingCapacity = FMath::Max(8, FMath::FloorToInt(Circumference / ArcSpacingCm));
        const int32 CountThisRing = FMath::Min(RingCapacity, Count - Spawned);

        for (int32 Slot = 0; Slot < CountThisRing; ++Slot)
        {
            const float AngleRad = (2.f * PI * static_cast<float>(Slot)) / static_cast<float>(CountThisRing);
            const float X = Center.X + FMath::Cos(AngleRad) * Radius;
            const float Y = Center.Y + FMath::Sin(AngleRad) * Radius;
            float Z = Center.Z;

            FHitResult GroundHit;
            FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(PoyingBenchGround), false);
            if (World->LineTraceSingleByChannel(
                    GroundHit,
                    FVector(X, Y, Center.Z + 500.f),
                    FVector(X, Y, Center.Z - 500.f),
                    ECC_WorldStatic,
                    TraceParams))
            {
                Z = GroundHit.ImpactPoint.Z + 94.f;
            }

            const FVector SpawnLoc(X, Y, Z);
            const FRotator FacingRot = (Center - SpawnLoc).GetSafeNormal2D().Rotation();
            Pool->SpawnPooledEnemy(EnemyClass, SpawnLoc, FacingRot);
            ++Spawned;
        }

        ++RingIndex;
    }

    UE_LOG(
        LogPoyingBenchmark,
        Log,
        TEXT("[POYING_BENCHMARK] Spawned %d pooled soldiers (%s) around (%.0f, %.0f, %.0f). Active=%d Dormant=%d Total=%d"),
        Spawned,
        *GetNameSafe(EnemyClass.Get()),
        Center.X,
        Center.Y,
        Center.Z,
        Pool->GetActivePooledEnemyCount(),
        Pool->GetDormantPooledEnemyCount(),
        Pool->GetTotalPooledEnemyCount());
}

void UPoyingBenchmarkSubsystem::BeginCurrentTier()
{
    if (!PendingTiers.IsValidIndex(CurrentTierIndex))
    {
        BenchPhase = EBenchPhase::Idle;
        return;
    }

    const int32 TargetCount = PendingTiers[CurrentTierIndex];
    SpawnCrowdRing(TargetCount);

    BenchPhase = EBenchPhase::Warmup;
    PhaseTimer = 0.f;
    StatusText = FString::Printf(TEXT("Bench %d soldiers: Warmup 0.0/%.1fs"), TargetCount, WarmupDurationSec);
}

void UPoyingBenchmarkSubsystem::FinalizeCurrentTier()
{
    FPoyingBenchmarkTierResult Result;
    Result.TargetSoldierCount = PendingTiers.IsValidIndex(CurrentTierIndex) ? PendingTiers[CurrentTierIndex] : 0;
    Result.SampledFrames = FrameMsSamples.Num();

    const float AvgFrameMs = ComputeAverage(FrameMsSamples);
    Result.AvgFps = AvgFrameMs > KINDA_SMALL_NUMBER ? (1000.f / AvgFrameMs) : 0.f;

    float MaxFrameMs = 0.f;
    for (const float FrameMs : FrameMsSamples)
    {
        MaxFrameMs = FMath::Max(MaxFrameMs, FrameMs);
    }
    Result.MinFps = MaxFrameMs > KINDA_SMALL_NUMBER ? (1000.f / MaxFrameMs) : 0.f;
    Result.P95FrameMs = ComputePercentile(FrameMsSamples, 0.95f);
    Result.AvgGameThreadMs = ComputeAverage(GameThreadMsSamples);
    Result.AvgRenderThreadMs = ComputeAverage(RenderThreadMsSamples);
    Result.AvgGpuMs = ComputeAverage(GpuMsSamples);

    if (UWorld* World = GetWorld())
    {
        if (const UPoyingPoolSubsystem* Pool = World->GetSubsystem<UPoyingPoolSubsystem>())
        {
            Result.ActiveEnemies = Pool->GetActivePooledEnemyCount();
            Result.DormantPool = Pool->GetDormantPooledEnemyCount();
        }
        if (const UPoyingVfxPoolSubsystem* VfxPool = World->GetSubsystem<UPoyingVfxPoolSubsystem>())
        {
            Result.ActiveVfx = VfxPool->GetActiveVfxCount();
        }
    }

    CompletedResults.Add(Result);

    UE_LOG(
        LogPoyingBenchmark,
        Log,
        TEXT("[POYING_BENCHMARK] Tier=%d Frames=%d AvgFPS=%.1f MinFPS=%.1f P95=%.2fms GT=%.2fms RT=%.2fms GPU=%.2fms ActiveEnemies=%d DormantPool=%d ActiveVfx=%d"),
        Result.TargetSoldierCount,
        Result.SampledFrames,
        Result.AvgFps,
        Result.MinFps,
        Result.P95FrameMs,
        Result.AvgGameThreadMs,
        Result.AvgRenderThreadMs,
        Result.AvgGpuMs,
        Result.ActiveEnemies,
        Result.DormantPool,
        Result.ActiveVfx);
}

void UPoyingBenchmarkSubsystem::WriteCrowdBenchmarkReport() const
{
    const UWorld* World = GetWorld();
    const FString MapName = World ? World->GetMapName() : TEXT("Unknown");
    const FString GpuBrand = FPlatformMisc::GetPrimaryGPUBrand();
    const FString CpuBrand = FPlatformMisc::GetCPUBrand();
    const FString Resolution = FormatResolutionString();
    const FString Timestamp = FDateTime::Now().ToString();

    FString Report;
    Report += TEXT("# Poying Hulao Pass Crowd Hardware Benchmark\n\n");
    Report += FString::Printf(TEXT("- Timestamp: %s\n"), *Timestamp);
    Report += FString::Printf(TEXT("- Map: %s\n"), *MapName);
    Report += FString::Printf(TEXT("- GPU: %s\n"), *GpuBrand);
    Report += FString::Printf(TEXT("- CPU: %s\n"), *CpuBrand);
    Report += FString::Printf(TEXT("- Resolution: %s\n"), *Resolution);
    Report += FString::Printf(TEXT("- Warmup: %.1fs | Sample Window: %.1fs\n\n"), WarmupDurationSec, SampleDurationSec);

    Report += TEXT("| Tier | AvgFPS | MinFPS | P95FrameMs | AvgGTMs | AvgRTMs | AvgGPUMs | ActiveEnemies | DormantPool | ActiveVfx | Frames |\n");
    Report += TEXT("|------|--------|--------|------------|---------|---------|----------|---------------|-------------|-----------|--------|\n");

    for (const FPoyingBenchmarkTierResult& Row : CompletedResults)
    {
        Report += FString::Printf(
            TEXT("| %4d | %6.1f | %6.1f | %10.2f | %7.2f | %7.2f | %8.2f | %13d | %11d | %9d | %6d |\n"),
            Row.TargetSoldierCount,
            Row.AvgFps,
            Row.MinFps,
            Row.P95FrameMs,
            Row.AvgGameThreadMs,
            Row.AvgRenderThreadMs,
            Row.AvgGpuMs,
            Row.ActiveEnemies,
            Row.DormantPool,
            Row.ActiveVfx,
            Row.SampledFrames);
    }

    const FString ReportPath = FPaths::ProjectSavedDir() / TEXT("Benchmarks/HulaoCrowdBenchmark.txt");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath), true);
    if (FFileHelper::SaveStringToFile(Report, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogPoyingBenchmark, Log, TEXT("[POYING_BENCHMARK] Report saved to %s"), *ReportPath);
    }
    else
    {
        UE_LOG(LogPoyingBenchmark, Error, TEXT("[POYING_BENCHMARK] Failed to save report to %s"), *ReportPath);
    }
}

void UPoyingBenchmarkSubsystem::RefreshGateNavArea(APoyingCampGate* Gate) const
{
    UWorld* World = GetWorld();
    if (!World || !Gate)
    {
        return;
    }

    FNavigationSystem::UpdateActorAndComponentData(*Gate);

    TInlineComponentArray<UPrimitiveComponent*> Primitives;
    Gate->GetComponents<UPrimitiveComponent>(Primitives);
    for (UPrimitiveComponent* Prim : Primitives)
    {
        if (Prim)
        {
            FNavigationSystem::UpdateComponentData(*Prim);
        }
    }

    if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
    {
        const FBox DirtyBounds = Gate->GetComponentsBoundingBox(true).ExpandBy(FVector(500.f, 500.f, 300.f));
        NavSys->AddDirtyArea(DirtyBounds, ENavigationDirtyFlag::All);
    }
}

void UPoyingBenchmarkSubsystem::VerifyGateNavMesh()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        HandleAutoBenchCompletion();
        return;
    }

    APoyingCampGate* FoundGate = nullptr;
    for (TActorIterator<APoyingCampGate> It(World); It; ++It)
    {
        APoyingCampGate* Candidate = *It;
        if (IsValid(Candidate))
        {
            FoundGate = Candidate;
            if (Candidate->GetName().Contains(TEXT("HulaoMainGate")))
            {
                break;
            }
        }
    }

    CheckedGate = FoundGate;
    CheckedGateName = FoundGate ? FoundGate->GetName() : TEXT("None");
    bClosedBlocked = false;
    bOpenPassable = false;
    ClosedPathPoints = 0;
    OpenPathPoints = 0;

    if (!FoundGate)
    {
        UE_LOG(LogPoyingBenchmark, Warning, TEXT("[POYING_NAVMESH_CHECK] Gate=None ClosedBlocked=false OpenPassable=false PathPoints=0"));
        WriteNavMeshCheckReport();
        HandleAutoBenchCompletion();
        return;
    }

    FoundGate->SetGateOpen(false, true);
    RefreshGateNavArea(FoundGate);

    NavCheckPhase = ENavCheckPhase::WaitClosedRebuild;
    NavCheckTimer = 0.f;
    StatusText = TEXT("NavMesh Check: Testing closed gate...");
}

void UPoyingBenchmarkSubsystem::TickNavMeshCheck(float DeltaTime)
{
    UWorld* World = GetWorld();
    UNavigationSystemV1* NavSys = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
    APoyingCampGate* Gate = CheckedGate.Get();

    if (!World || !Gate)
    {
        NavCheckPhase = ENavCheckPhase::Idle;
        WriteNavMeshCheckReport();
        HandleAutoBenchCompletion();
        return;
    }

    NavCheckTimer += DeltaTime;
    const bool bNavBusy = NavSys && NavSys->IsNavigationBuildInProgress();
    const bool bReady = (NavCheckTimer >= NavRebuildWaitSec && !bNavBusy) || (NavCheckTimer >= NavRebuildMaxWaitSec);
    if (!bReady)
    {
        return;
    }

    if (NavCheckPhase == ENavCheckPhase::WaitClosedRebuild)
    {
        bool bSuccess = false;
        bool bPartial = false;
        EvaluateGatePath(false, bSuccess, bPartial, ClosedPathPoints);
        bClosedBlocked = (!bSuccess || bPartial);

        Gate->SetGateOpen(true, true);
        RefreshGateNavArea(Gate);

        NavCheckPhase = ENavCheckPhase::WaitOpenRebuild;
        NavCheckTimer = 0.f;
        StatusText = TEXT("NavMesh Check: Testing open gate...");
        return;
    }

    if (NavCheckPhase == ENavCheckPhase::WaitOpenRebuild)
    {
        bool bSuccess = false;
        bool bPartial = false;
        EvaluateGatePath(true, bSuccess, bPartial, OpenPathPoints);
        bOpenPassable = (bSuccess && !bPartial);

        NavCheckPhase = ENavCheckPhase::Idle;
        StatusText = FString::Printf(
            TEXT("NavMesh Check Done: ClosedBlocked=%s OpenPassable=%s"),
            bClosedBlocked ? TEXT("true") : TEXT("false"),
            bOpenPassable ? TEXT("true") : TEXT("false"));

        UE_LOG(
            LogPoyingBenchmark,
            Log,
            TEXT("[POYING_NAVMESH_CHECK] Gate=%s ClosedBlocked=%s OpenPassable=%s PathPoints=%d (ClosedPoints=%d)"),
            *CheckedGateName,
            bClosedBlocked ? TEXT("true") : TEXT("false"),
            bOpenPassable ? TEXT("true") : TEXT("false"),
            OpenPathPoints,
            ClosedPathPoints);

        WriteNavMeshCheckReport();
        HandleAutoBenchCompletion();
    }
}

void UPoyingBenchmarkSubsystem::EvaluateGatePath(bool bExpectOpen, bool& bOutSuccess, bool& bOutPartial, int32& OutPathPoints) const
{
    bOutSuccess = false;
    bOutPartial = false;
    OutPathPoints = 0;

    UWorld* World = GetWorld();
    const APoyingCampGate* Gate = CheckedGate.Get();
    UNavigationSystemV1* NavSys = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
    if (!World || !Gate || !NavSys)
    {
        return;
    }

    const FVector GateLoc = Gate->GetActorLocation();
    // Hulao Pass Main War Road runs South (-Y) to North (+Y) through HulaoMainGate at Y=29000.
    FVector StartLoc = GateLoc + FVector(0.f, -1800.f, 100.f);
    FVector EndLoc = GateLoc + FVector(0.f, 1800.f, 100.f);

    FNavLocation ProjectedStart;
    if (NavSys->ProjectPointToNavigation(StartLoc, ProjectedStart, FVector(400.f, 400.f, 500.f)))
    {
        StartLoc = ProjectedStart.Location;
    }

    FNavLocation ProjectedEnd;
    if (NavSys->ProjectPointToNavigation(EndLoc, ProjectedEnd, FVector(400.f, 400.f, 500.f)))
    {
        EndLoc = ProjectedEnd.Location;
    }

    const ANavigationData* NavData = NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);
    if (!NavData)
    {
        return;
    }

    FPathFindingQuery Query(Gate, *NavData, StartLoc, EndLoc);
    const FPathFindingResult Result = NavSys->FindPathSync(Query, EPathFindingMode::Regular);

    bOutSuccess = Result.IsSuccessful();
    bOutPartial = Result.IsPartial();
    FVector LastPoint = FVector::ZeroVector;
    if (Result.Path.IsValid())
    {
        const TArray<FNavPathPoint>& Pts = Result.Path->GetPathPoints();
        OutPathPoints = Pts.Num();
        if (OutPathPoints > 0)
        {
            LastPoint = Pts.Last().Location;
        }
    }

    UE_LOG(
        LogPoyingBenchmark,
        Log,
        TEXT("[POYING_NAVMESH_CHECK] Step=%s Start=(%.0f,%.0f,%.0f) End=(%.0f,%.0f,%.0f) LastPt=(%.0f,%.0f,%.0f) Success=%s Partial=%s Points=%d"),
        bExpectOpen ? TEXT("Open") : TEXT("Closed"),
        StartLoc.X, StartLoc.Y, StartLoc.Z,
        EndLoc.X, EndLoc.Y, EndLoc.Z,
        LastPoint.X, LastPoint.Y, LastPoint.Z,
        bOutSuccess ? TEXT("true") : TEXT("false"),
        bOutPartial ? TEXT("true") : TEXT("false"),
        OutPathPoints);
}

void UPoyingBenchmarkSubsystem::WriteNavMeshCheckReport() const
{
    const UWorld* World = GetWorld();
    const FString MapName = World ? World->GetMapName() : TEXT("Unknown");
    const FString Timestamp = FDateTime::Now().ToString();

    FString Report;
    Report += TEXT("# Poying Hulao Pass Gate NavMesh Verification\n\n");
    Report += FString::Printf(TEXT("- Timestamp: %s\n"), *Timestamp);
    Report += FString::Printf(TEXT("- Map: %s\n"), *MapName);
    Report += FString::Printf(TEXT("- Gate: %s\n"), *CheckedGateName);
    Report += FString::Printf(TEXT("- ClosedBlocked: %s (ClosedPathPoints=%d)\n"), bClosedBlocked ? TEXT("true") : TEXT("false"), ClosedPathPoints);
    Report += FString::Printf(TEXT("- OpenPassable: %s (OpenPathPoints=%d)\n"), bOpenPassable ? TEXT("true") : TEXT("false"), OpenPathPoints);
    Report += FString::Printf(TEXT("- Overall: %s\n"), (bClosedBlocked && bOpenPassable) ? TEXT("PASS") : TEXT("CHECK_REQUIRED"));

    const FString ReportPath = FPaths::ProjectSavedDir() / TEXT("Benchmarks/HulaoNavMeshCheck.txt");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath), true);
    if (FFileHelper::SaveStringToFile(Report, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogPoyingBenchmark, Log, TEXT("[POYING_NAVMESH_CHECK] Report saved to %s"), *ReportPath);
    }
    else
    {
        UE_LOG(LogPoyingBenchmark, Error, TEXT("[POYING_NAVMESH_CHECK] Failed to save report to %s"), *ReportPath);
    }
}

void UPoyingBenchmarkSubsystem::HandleAutoBenchCompletion()
{
    if (!bAutoBenchExitPending)
    {
        return;
    }

    bAutoBenchExitPending = false;
    ClearBenchmarkCrowd();
    UE_LOG(LogPoyingBenchmark, Log, TEXT("[POYING_BENCHMARK] -PoyingAutoBench finished all benchmarks & NavMesh checks. Requesting clean exit."));
    FPlatformMisc::RequestExit(false);
}
