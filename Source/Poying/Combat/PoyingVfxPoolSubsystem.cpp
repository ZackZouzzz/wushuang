#include "Combat/PoyingVfxPoolSubsystem.h"
#include "Combat/PoyingSlashArcActor.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void UPoyingVfxPoolSubsystem::Deinitialize()
{
    for (const TObjectPtr<APoyingSlashArcActor>& Actor : Pool)
    {
        if (IsValid(Actor))
        {
            Actor->DeactivateImmediate();
        }
    }
    Pool.Reset();
    LastHitSparkActor.Reset();
    Super::Deinitialize();
}

bool UPoyingVfxPoolSubsystem::IsWithinDistanceBudget(const FVector& WorldLocation, EPoyingVfxQualityTier QualityTier) const
{
    if (QualityTier == EPoyingVfxQualityTier::Hero)
    {
        return true;
    }

    const UWorld* World = GetWorld();
    if (!World)
    {
        return false;
    }

    const APlayerController* PC = World->GetFirstPlayerController();
    if (!PC)
    {
        return true;
    }

    FVector ReferenceLocation = FVector::ZeroVector;
    if (const APawn* PlayerPawn = PC->GetPawn())
    {
        ReferenceLocation = PlayerPawn->GetActorLocation();
    }
    else
    {
        FRotator ViewRot;
        PC->GetPlayerViewPoint(ReferenceLocation, ViewRot);
    }

    const float MaxDistSq = MaxNonHeroDistanceCm * MaxNonHeroDistanceCm;
    return FVector::DistSquared(ReferenceLocation, WorldLocation) <= MaxDistSq;
}

APoyingSlashArcActor* UPoyingVfxPoolSubsystem::AcquireActor(EPoyingVfxQualityTier QualityTier)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    // Prune any invalid pointers defensively and look for an inactive pooled instance
    for (int32 i = Pool.Num() - 1; i >= 0; --i)
    {
        APoyingSlashArcActor* Candidate = Pool[i].Get();
        if (!IsValid(Candidate))
        {
            Pool.RemoveAtSwap(i);
            continue;
        }
        if (!Candidate->IsActive())
        {
            Candidate->SetQualityTierValue(static_cast<uint8>(QualityTier));
            return Candidate;
        }
    }

    // Spawn a new actor if we are below the hard cap of 32 concurrent VFX actors
    if (Pool.Num() < MaxPoolSize)
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        SpawnParams.ObjectFlags |= RF_Transient;

        if (APoyingSlashArcActor* NewActor = World->SpawnActor<APoyingSlashArcActor>(
                APoyingSlashArcActor::StaticClass(),
                FTransform::Identity,
                SpawnParams))
        {
            NewActor->SetQualityTierValue(static_cast<uint8>(QualityTier));
            Pool.Add(NewActor);
            return NewActor;
        }
        return nullptr;
    }

    // Pool is at full capacity (32): allow higher-priority tiers to recycle oldest lower-or-equal priority actor
    const uint8 RequestedTierVal = static_cast<uint8>(QualityTier);
    APoyingSlashArcActor* BestRecycle = nullptr;
    uint8 BestTierVal = 0;
    double OldestTime = TNumericLimits<double>::Max();

    for (const TObjectPtr<APoyingSlashArcActor>& Entry : Pool)
    {
        APoyingSlashArcActor* Candidate = Entry.Get();
        if (!IsValid(Candidate))
        {
            continue;
        }

        const uint8 CandidateTier = Candidate->GetQualityTierValue();
        // Never let RegularSoldier preempt Hero or EliteBoss
        if (CandidateTier < RequestedTierVal)
        {
            continue;
        }

        const double CandidateTime = Candidate->GetActivationTimeSeconds();
        if (!BestRecycle || CandidateTier > BestTierVal || (CandidateTier == BestTierVal && CandidateTime < OldestTime))
        {
            BestRecycle = Candidate;
            BestTierVal = CandidateTier;
            OldestTime = CandidateTime;
        }
    }

    if (BestRecycle)
    {
        BestRecycle->DeactivateImmediate();
        BestRecycle->SetQualityTierValue(RequestedTierVal);
    }
    return BestRecycle;
}

APoyingSlashArcActor* UPoyingVfxPoolSubsystem::SpawnPooledSlashArc(
    AActor* OwnerActor,
    const FTransform& SpawnTransform,
    const FPoyingSlashArcSpec& Spec,
    const FPoyingVfxDebugOverrides& DebugOverrides,
    UMaterialInterface* MasterMaterial,
    EPoyingVfxQualityTier QualityTier)
{
    if (!IsWithinDistanceBudget(SpawnTransform.GetLocation(), QualityTier))
    {
        return nullptr;
    }

    APoyingSlashArcActor* Actor = AcquireActor(QualityTier);
    if (!Actor)
    {
        return nullptr;
    }

    Actor->ActivateSlashArc(OwnerActor, SpawnTransform, Spec, DebugOverrides, MasterMaterial);
    return Actor;
}

APoyingSlashArcActor* UPoyingVfxPoolSubsystem::SpawnPooledShockwave(
    AActor* OwnerActor,
    const FVector& WorldLocation,
    float MaxRadiusCm,
    float LifetimeSec,
    const FLinearColor& RingColor,
    float EmissiveIntensity,
    UMaterialInterface* MasterMaterial,
    EPoyingVfxQualityTier QualityTier)
{
    if (!IsWithinDistanceBudget(WorldLocation, QualityTier))
    {
        return nullptr;
    }

    APoyingSlashArcActor* Actor = AcquireActor(QualityTier);
    if (!Actor)
    {
        return nullptr;
    }

    Actor->ActivateShockwave(OwnerActor, WorldLocation, MaxRadiusCm, LifetimeSec, RingColor, EmissiveIntensity, MasterMaterial);
    return Actor;
}

APoyingSlashArcActor* UPoyingVfxPoolSubsystem::SpawnPooledHitSpark(
    AActor* OwnerActor,
    const FVector& WorldLocation,
    const FVector& ImpactNormal,
    const FVector& SwingDirection,
    const FLinearColor& PrimaryColor,
    const FLinearColor& CoreColor,
    float ScaleMultiplier,
    UMaterialInterface* MasterMaterial,
    EPoyingVfxQualityTier QualityTier)
{
    if (!IsWithinDistanceBudget(WorldLocation, QualityTier))
    {
        return nullptr;
    }

    const UWorld* World = GetWorld();
    const double NowSeconds = World ? World->GetTimeSeconds() : 0.0;

    // Simultaneous Multi-Hit Coalescing: merge rapid nearby hits into ONE crisp enhanced burst
    const float CoalesceRadiusSq = HitSparkCoalesceRadiusCm * HitSparkCoalesceRadiusCm;
    if ((NowSeconds - LastHitSparkWorldTime) <= HitSparkCoalesceWindowSec &&
        FVector::DistSquared(LastHitSparkLocation, WorldLocation) <= CoalesceRadiusSq)
    {
        if (APoyingSlashArcActor* ExistingSpark = LastHitSparkActor.Get())
        {
            if (ExistingSpark->IsActive() && ExistingSpark->GetMode() == EPoyingVfxActorMode::HitSpark)
            {
                ExistingSpark->BoostHitSpark(0.18f);
                LastHitSparkWorldTime = NowSeconds;
                return ExistingSpark;
            }
        }
    }

    APoyingSlashArcActor* Actor = AcquireActor(QualityTier);
    if (!Actor)
    {
        return nullptr;
    }

    Actor->ActivateHitSpark(
        OwnerActor,
        WorldLocation,
        ImpactNormal,
        SwingDirection,
        PrimaryColor,
        CoreColor,
        ScaleMultiplier,
        MasterMaterial);

    LastHitSparkWorldTime = NowSeconds;
    LastHitSparkLocation = WorldLocation;
    LastHitSparkActor = Actor;
    return Actor;
}

APoyingSlashArcActor* UPoyingVfxPoolSubsystem::SpawnPooledGroundImpact(
    AActor* OwnerActor,
    const FVector& GroundOrigin,
    const FVector& ForwardDir,
    float RadiusCm,
    float DurationSec,
    UMaterialInterface* MasterMaterial,
    EPoyingVfxQualityTier QualityTier)
{
    if (!IsWithinDistanceBudget(GroundOrigin, QualityTier))
    {
        return nullptr;
    }

    APoyingSlashArcActor* Actor = AcquireActor(QualityTier);
    if (!Actor)
    {
        return nullptr;
    }

    Actor->ActivateGroundImpact(OwnerActor, GroundOrigin, ForwardDir, RadiusCm, DurationSec, MasterMaterial);
    return Actor;
}

APoyingSlashArcActor* UPoyingVfxPoolSubsystem::SpawnPooledDragonSpiral(
    AActor* FollowOwner,
    float RadiusCm,
    float DurationSec,
    const FPoyingVfxDebugOverrides& DebugOverrides,
    UMaterialInterface* MasterMaterial,
    EPoyingVfxQualityTier QualityTier)
{
    const FVector RefLocation = FollowOwner ? FollowOwner->GetActorLocation() : FVector::ZeroVector;
    if (!IsWithinDistanceBudget(RefLocation, QualityTier))
    {
        return nullptr;
    }

    APoyingSlashArcActor* Actor = AcquireActor(QualityTier);
    if (!Actor)
    {
        return nullptr;
    }

    Actor->ActivateDragonSpiral(FollowOwner, RadiusCm, DurationSec, MasterMaterial, DebugOverrides);
    return Actor;
}

void UPoyingVfxPoolSubsystem::CancelActiveVfxForOwner(AActor* OwnerActor)
{
    if (!OwnerActor)
    {
        return;
    }

    for (const TObjectPtr<APoyingSlashArcActor>& Entry : Pool)
    {
        APoyingSlashArcActor* Actor = Entry.Get();
        if (IsValid(Actor) && Actor->IsActive() && Actor->GetVfxOwner() == OwnerActor)
        {
            Actor->DeactivateImmediate();
        }
    }
}

int32 UPoyingVfxPoolSubsystem::GetActiveVfxCount() const
{
    int32 Count = 0;
    for (const TObjectPtr<APoyingSlashArcActor>& Entry : Pool)
    {
        if (IsValid(Entry) && Entry->IsActive())
        {
            ++Count;
        }
    }
    return Count;
}
