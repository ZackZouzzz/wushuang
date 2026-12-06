#include "AI/PoyingCrowdSubsystem.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Controller.h"

void UPoyingCrowdSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    SetDifficultyTier(EPoyingDifficultyTier::Normal);
}

void UPoyingCrowdSubsystem::Deinitialize()
{
    RegisteredEnemies.Reset();
    ActiveTokenHolders.Reset();
    Super::Deinitialize();
}

void UPoyingCrowdSubsystem::RegisterEnemy(APoyingEnemyCharacter* Enemy)
{
    if (!Enemy)
    {
        return;
    }
    PruneInvalidEntries();
    RegisteredEnemies.AddUnique(Enemy);
}

void UPoyingCrowdSubsystem::UnregisterEnemy(APoyingEnemyCharacter* Enemy)
{
    if (!Enemy)
    {
        return;
    }
    ReleaseAttackToken(Enemy);
    RegisteredEnemies.Remove(Enemy);
}

bool UPoyingCrowdSubsystem::TryClaimAttackToken(APoyingEnemyCharacter* Enemy)
{
    if (!Enemy || !Enemy->IsAlive())
    {
        return false;
    }
    PruneInvalidEntries();

    if (ActiveTokenHolders.Contains(Enemy))
    {
        return true;
    }

    // Camp Generals (Bosses) operate independently of the regular crowd token cap.
    if (Enemy->GetEnemyKind() == EPoyingEnemyKind::General)
    {
        return true;
    }

    if (!camp::crowd::canClaimAttackToken(0.f, ActiveTokenHolders.Num(), MaxActiveAttackers))
    {
        return false;
    }

    ActiveTokenHolders.Add(Enemy);
    return true;
}

void UPoyingCrowdSubsystem::ReleaseAttackToken(APoyingEnemyCharacter* Enemy)
{
    if (!Enemy)
    {
        return;
    }
    ActiveTokenHolders.Remove(Enemy);
}

bool UPoyingCrowdSubsystem::HasAttackToken(const APoyingEnemyCharacter* Enemy) const
{
    if (!Enemy)
    {
        return false;
    }
    if (Enemy->GetEnemyKind() == EPoyingEnemyKind::General)
    {
        return true;
    }
    for (const TWeakObjectPtr<APoyingEnemyCharacter>& Holder : ActiveTokenHolders)
    {
        if (Holder.Get() == Enemy)
        {
            return true;
        }
    }
    return false;
}

int32 UPoyingCrowdSubsystem::GetActiveAttackerCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<APoyingEnemyCharacter>& Holder : ActiveTokenHolders)
    {
        if (Holder.IsValid() && Holder->IsAlive())
        {
            ++Count;
        }
    }
    return Count;
}

int32 UPoyingCrowdSubsystem::GetOrbitSlotIndex(const APoyingEnemyCharacter* Enemy) const
{
    for (int32 Idx = 0; Idx < RegisteredEnemies.Num(); ++Idx)
    {
        if (RegisteredEnemies[Idx].Get() == Enemy)
        {
            return Idx;
        }
    }
    return 0;
}

FVector UPoyingCrowdSubsystem::ComputeOrbitMoveTarget(const APoyingEnemyCharacter* Enemy, const FVector& HeroLocation, float OrbitRadiusCm) const
{
    if (!Enemy)
    {
        return HeroLocation;
    }

    const int32 Slot = GetOrbitSlotIndex(Enemy);
    const FVector ToHero = HeroLocation - Enemy->GetActorLocation();
    const float DistMeters = FMath::Max(0.1f, ToHero.Size2D() * 0.01f);

    const camp::Vec StepMeters = camp::crowd::computeOrbitStep(
        camp::Vec{static_cast<float>(ToHero.X * 0.01), static_cast<float>(ToHero.Y * 0.01)},
        DistMeters,
        Slot,
        0.5f);

    FVector Target = Enemy->GetActorLocation() + FVector(StepMeters.x * 100.f, StepMeters.y * 100.f, 0.f);
    const FVector FromHero = (Target - HeroLocation).GetSafeNormal2D();
    if (!FromHero.IsNearlyZero())
    {
        Target = HeroLocation + FromHero * FMath::Clamp(OrbitRadiusCm, 185.f, 380.f);
        Target.Z = Enemy->GetActorLocation().Z;
    }
    return Target;
}

void UPoyingCrowdSubsystem::UpdateCrowdPerformanceBudgets(const FVector& HeroLocation)
{
    constexpr double NearRadiusSq = 1500.0 * 1500.0;
    constexpr double MidRadiusSq = 4000.0 * 4000.0;

    for (const TWeakObjectPtr<APoyingEnemyCharacter>& Ptr : RegisteredEnemies)
    {
        APoyingEnemyCharacter* Enemy = Ptr.Get();
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }

        AController* AIController = Enemy->GetController();
        USkeletalMeshComponent* SkelMesh = Enemy->GetMesh();

        const double DistSq = FVector::DistSquared2D(HeroLocation, Enemy->GetActorLocation());
        const bool bIsBoss = (Enemy->GetEnemyKind() == EPoyingEnemyKind::General || Enemy->GetEnemyKind() == EPoyingEnemyKind::Captain);

        if (bIsBoss || DistSq <= NearRadiusSq)
        {
            if (AIController)
            {
                AIController->SetActorTickInterval(0.f);
            }
            Enemy->SetActorTickInterval(0.f);
            if (SkelMesh)
            {
                SkelMesh->SetComponentTickInterval(0.f);
                SkelMesh->SetCastShadow(true);
            }
        }
        else if (DistSq <= MidRadiusSq)
        {
            if (AIController)
            {
                AIController->SetActorTickInterval(0.066f); // 15 Hz AI tick (15m~40m)
            }
            Enemy->SetActorTickInterval(0.05f); // 20 Hz actor tick
            if (SkelMesh)
            {
                SkelMesh->SetComponentTickInterval(0.05f);
                SkelMesh->SetCastShadow(false);
            }
        }
        else
        {
            if (AIController)
            {
                AIController->SetActorTickInterval(0.25f); // 4 Hz AI tick (>40m)
            }
            Enemy->SetActorTickInterval(0.15f);
            if (SkelMesh)
            {
                SkelMesh->SetComponentTickInterval(0.15f);
                SkelMesh->SetCastShadow(false);
            }
        }
    }
}

void UPoyingCrowdSubsystem::RoutAllRegularEnemies()
{
    PruneInvalidEntries();
    for (const TWeakObjectPtr<APoyingEnemyCharacter>& Ptr : RegisteredEnemies)
    {
        if (APoyingEnemyCharacter* Enemy = Ptr.Get())
        {
            if (Enemy->IsAlive())
            {
                Enemy->TriggerMoraleRout();
            }
        }
    }
}

void UPoyingCrowdSubsystem::SetDifficultyTier(EPoyingDifficultyTier NewTier)
{
    DifficultyTier = NewTier;
    switch (DifficultyTier)
    {
    case EPoyingDifficultyTier::Easy:
        MaxActiveAttackers = 2;
        break;
    case EPoyingDifficultyTier::Normal:
        MaxActiveAttackers = 3;
        break;
    case EPoyingDifficultyTier::Hard:
        MaxActiveAttackers = 5;
        break;
    case EPoyingDifficultyTier::Shura:
        MaxActiveAttackers = 8;
        break;
    default:
        DifficultyTier = EPoyingDifficultyTier::Normal;
        MaxActiveAttackers = 3;
        break;
    }
}

EPoyingDifficultyTier UPoyingCrowdSubsystem::CycleDifficultyTier()
{
    switch (DifficultyTier)
    {
    case EPoyingDifficultyTier::Easy:
        SetDifficultyTier(EPoyingDifficultyTier::Normal);
        break;
    case EPoyingDifficultyTier::Normal:
        SetDifficultyTier(EPoyingDifficultyTier::Hard);
        break;
    case EPoyingDifficultyTier::Hard:
        SetDifficultyTier(EPoyingDifficultyTier::Shura);
        break;
    case EPoyingDifficultyTier::Shura:
    default:
        SetDifficultyTier(EPoyingDifficultyTier::Easy);
        break;
    }
    return DifficultyTier;
}

EPoyingDifficultyTier UPoyingCrowdSubsystem::GetDifficultyTier() const
{
    return DifficultyTier;
}

FText UPoyingCrowdSubsystem::GetDifficultyDisplayText() const
{
    switch (DifficultyTier)
    {
    case EPoyingDifficultyTier::Easy:
        return NSLOCTEXT("PoyingCrowd", "DifficultyEasy", "难度：简单（2 并发）");
    case EPoyingDifficultyTier::Normal:
        return NSLOCTEXT("PoyingCrowd", "DifficultyNormal", "难度：普通（3 并发）");
    case EPoyingDifficultyTier::Hard:
        return NSLOCTEXT("PoyingCrowd", "DifficultyHard", "难度：困难（5 并发）");
    case EPoyingDifficultyTier::Shura:
        return NSLOCTEXT("PoyingCrowd", "DifficultyShura", "难度：修罗（8 并发）");
    default:
        return NSLOCTEXT("PoyingCrowd", "DifficultyNormal", "难度：普通（3 并发）");
    }
}

void UPoyingCrowdSubsystem::PruneInvalidEntries()
{
    RegisteredEnemies.RemoveAll([](const TWeakObjectPtr<APoyingEnemyCharacter>& Ptr) {
        return !Ptr.IsValid() || !Ptr->IsAlive();
    });
    ActiveTokenHolders.RemoveAll([](const TWeakObjectPtr<APoyingEnemyCharacter>& Ptr) {
        return !Ptr.IsValid() || !Ptr->IsAlive();
    });
}
