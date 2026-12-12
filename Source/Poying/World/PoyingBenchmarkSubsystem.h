#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PoyingBenchmarkSubsystem.generated.h"

class APoyingCampGate;
class APoyingEnemyCharacter;
class IConsoleObject;

USTRUCT(BlueprintType)
struct FPoyingBenchmarkTierResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    int32 TargetSoldierCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    float AvgFps = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    float MinFps = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    float P95FrameMs = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    float AvgGameThreadMs = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    float AvgRenderThreadMs = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    float AvgGpuMs = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    int32 ActiveEnemies = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    int32 DormantPool = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    int32 ActiveVfx = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Poying|Benchmark")
    int32 SampledFrames = 0;
};

UCLASS()
class POYING_API UPoyingBenchmarkSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickable() const override;
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Benchmark")
    void StartCrowdBenchmark(int32 SoldierCount);

    UFUNCTION(BlueprintCallable, Category = "Poying|Benchmark")
    void RunFullBenchmark();

    UFUNCTION(BlueprintCallable, Category = "Poying|Benchmark")
    void VerifyGateNavMesh();

    UFUNCTION(BlueprintCallable, Category = "Poying|Benchmark")
    void ClearBenchmarkCrowd();

    UFUNCTION(BlueprintPure, Category = "Poying|Benchmark")
    bool IsBenchmarkRunning() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Benchmark")
    FString GetBenchmarkStatusText() const { return StatusText; }

    UFUNCTION(BlueprintPure, Category = "Poying|Benchmark")
    float GetLiveGameThreadMs() const { return LiveGameThreadMs; }

    UFUNCTION(BlueprintPure, Category = "Poying|Benchmark")
    float GetLiveRenderThreadMs() const { return LiveRenderThreadMs; }

    UFUNCTION(BlueprintPure, Category = "Poying|Benchmark")
    float GetLiveGpuMs() const { return LiveGpuMs; }

    UFUNCTION(BlueprintPure, Category = "Poying|Benchmark")
    float GetLiveFps() const { return LiveFps; }

private:
    enum class EBenchPhase : uint8
    {
        Idle,
        AutoBenchDelay,
        Warmup,
        Sampling
    };

    enum class ENavCheckPhase : uint8
    {
        Idle,
        WaitClosedRebuild,
        WaitOpenRebuild
    };

    TSubclassOf<APoyingEnemyCharacter> ResolveBenchmarkEnemyClass() const;
    void SpawnCrowdRing(int32 Count);
    void BeginCurrentTier();
    void FinalizeCurrentTier();
    void WriteCrowdBenchmarkReport() const;

    void TickNavMeshCheck(float DeltaTime);
    void EvaluateGatePath(bool bExpectOpen, bool& bOutSuccess, bool& bOutPartial, int32& OutPathPoints) const;
    void WriteNavMeshCheckReport() const;
    void RefreshGateNavArea(APoyingCampGate* Gate) const;
    void HandleAutoBenchCompletion();

    TArray<IConsoleObject*> RegisteredConsoleCommands;

    EBenchPhase BenchPhase = EBenchPhase::Idle;
    TArray<int32> PendingTiers;
    int32 CurrentTierIndex = INDEX_NONE;
    float PhaseTimer = 0.f;
    bool bWriteFullReportOnComplete = false;
    bool bAutoBenchMode = false;
    bool bAutoBenchExitPending = false;

    TArray<float> FrameMsSamples;
    TArray<float> GameThreadMsSamples;
    TArray<float> RenderThreadMsSamples;
    TArray<float> GpuMsSamples;
    TArray<FPoyingBenchmarkTierResult> CompletedResults;

    ENavCheckPhase NavCheckPhase = ENavCheckPhase::Idle;
    float NavCheckTimer = 0.f;
    TWeakObjectPtr<APoyingCampGate> CheckedGate;
    FString CheckedGateName;
    bool bClosedBlocked = false;
    bool bOpenPassable = false;
    int32 ClosedPathPoints = 0;
    int32 OpenPathPoints = 0;

    float LiveFps = 0.f;
    float LiveGameThreadMs = 0.f;
    float LiveRenderThreadMs = 0.f;
    float LiveGpuMs = 0.f;
    FString StatusText = TEXT("Benchmark Idle");

    static constexpr float AutoBenchDelaySec = 2.0f;
    static constexpr float WarmupDurationSec = 1.5f;
    static constexpr float SampleDurationSec = 4.0f;
    static constexpr float NavRebuildWaitSec = 0.6f;
    static constexpr float NavRebuildMaxWaitSec = 2.5f;
};
