#include "AI/PoyingCrowdSubsystem.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"

void UPoyingCrowdSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    MaxActiveAttackers = camp::crowd::kMaxActiveAttackers;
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
    for (const TWeakObjectPtr<APoyingEnemyCharacter>& Ptr : RegisteredEnemies)
    {
        APoyingEnemyCharacter* Enemy = Ptr.Get();
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }
        USkeletalMeshComponent* SkelMesh = Enemy->GetMesh();
        if (!SkelMesh)
        {
            continue;
        }

        const float DistSq = FVector::DistSquared2D(HeroLocation, Enemy->GetActorLocation());
        const bool bIsBoss = (Enemy->GetEnemyKind() == EPoyingEnemyKind::General || Enemy->GetEnemyKind() == EPoyingEnemyKind::Captain);

        if (bIsBoss || DistSq <= FMath::Square(1000.f))
        {
            SkelMesh->SetComponentTickInterval(0.f);
            SkelMesh->SetCastShadow(true);
        }
        else if (DistSq <= FMath::Square(1200.f))
        {
            SkelMesh->SetComponentTickInterval(0.033f); // 30 Hz skeletal tick beyond 10m
            SkelMesh->SetCastShadow(true);
        }
        else
        {
            SkelMesh->SetComponentTickInterval(0.05f);  // 20 Hz skeletal tick + no dynamic shadow beyond 12m
            SkelMesh->SetCastShadow(false);
        }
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
