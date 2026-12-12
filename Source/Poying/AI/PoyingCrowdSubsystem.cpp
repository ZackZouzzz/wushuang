#include "AI/PoyingCrowdSubsystem.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

void UPoyingCrowdSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    LastBudgetUpdateTime = -1.0;
    SetDifficultyTier(EPoyingDifficultyTier::Normal);
}

void UPoyingCrowdSubsystem::Deinitialize()
{
    RegisteredEnemies.Reset();
    ActiveTokenHolders.Reset();
    LastBudgetUpdateTime = -1.0;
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
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const double Now = World->GetTimeSeconds();
    if (LastBudgetUpdateTime >= 0.0 && Now >= LastBudgetUpdateTime && (Now - LastBudgetUpdateTime) < 0.20)
    {
        return;
    }
    LastBudgetUpdateTime = Now;

    // 4-tier 800m grand battlefield crowd budgeting (600m x 800m Hulao Pass, 200-500 soldiers)
    constexpr double Tier0RadiusSq = 2800.0 * 2800.0;   // 0..28m
    constexpr double Tier1RadiusSq = 6500.0 * 6500.0;   // 28..65m
    constexpr double Tier2RadiusSq = 13000.0 * 13000.0; // 65..130m (130m+ = Tier 3 ultra-dormant)

    for (const TWeakObjectPtr<APoyingEnemyCharacter>& Ptr : RegisteredEnemies)
    {
        APoyingEnemyCharacter* Enemy = Ptr.Get();
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }

        AController* AIController = Enemy->GetController();
        USkeletalMeshComponent* SkelMesh = Enemy->GetMesh();
        UCharacterMovementComponent* MoveComp = Enemy->GetCharacterMovement();
        UCapsuleComponent* Capsule = Enemy->GetCapsuleComponent();

        const double DistSq = FVector::DistSquared2D(HeroLocation, Enemy->GetActorLocation());
        const bool bIsBoss = (Enemy->GetEnemyKind() == EPoyingEnemyKind::General || Enemy->GetEnemyKind() == EPoyingEnemyKind::Captain);

        if (bIsBoss || DistSq <= Tier0RadiusSq)
        {
            // Tier 0 (0..28m or Boss/Captain): Full tick (0.0f), dynamic shadows ON, full skeletal animation & physics
            if (AIController)
            {
                AIController->SetActorTickInterval(0.0f);
            }
            Enemy->SetActorTickInterval(0.0f);
            if (MoveComp)
            {
                MoveComp->SetComponentTickEnabled(true);
                MoveComp->SetComponentTickInterval(0.0f);
                MoveComp->bEnablePhysicsInteraction = true;
            }
            if (SkelMesh)
            {
                SkelMesh->SetComponentTickInterval(0.0f);
                SkelMesh->bPauseAnims = false;
                SkelMesh->SetCastShadow(true);
                SkelMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            }
            if (Capsule)
            {
                Capsule->SetGenerateOverlapEvents(true);
            }
        }
        else if (DistSq <= Tier1RadiusSq)
        {
            // Tier 1 (28..65m): Throttled AI/actor/move/mesh tick (0.06f = ~16Hz), cast dynamic shadows OFF
            if (AIController)
            {
                AIController->SetActorTickInterval(0.06f);
            }
            Enemy->SetActorTickInterval(0.06f);
            if (MoveComp)
            {
                MoveComp->SetComponentTickEnabled(true);
                MoveComp->SetComponentTickInterval(0.06f);
                MoveComp->bEnablePhysicsInteraction = false;
            }
            if (SkelMesh)
            {
                SkelMesh->SetComponentTickInterval(0.06f);
                SkelMesh->bPauseAnims = false;
                SkelMesh->SetCastShadow(false);
                SkelMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
            }
            if (Capsule)
            {
                Capsule->SetGenerateOverlapEvents(true);
            }
        }
        else if (DistSq <= Tier2RadiusSq)
        {
            // Tier 2 (65..130m): Low-frequency AI/actor/move/mesh tick (0.16f = ~6Hz), OnlyTickPoseWhenRendered, overlaps OFF
            if (AIController)
            {
                AIController->SetActorTickInterval(0.16f);
            }
            Enemy->SetActorTickInterval(0.16f);
            if (MoveComp)
            {
                MoveComp->SetComponentTickEnabled(true);
                MoveComp->SetComponentTickInterval(0.16f);
                MoveComp->bEnablePhysicsInteraction = false;
            }
            if (SkelMesh)
            {
                SkelMesh->SetComponentTickInterval(0.16f);
                SkelMesh->bPauseAnims = false;
                SkelMesh->SetCastShadow(false);
                SkelMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
            }
            if (Capsule)
            {
                Capsule->SetGenerateOverlapEvents(false);
            }
        }
        else
        {
            // Tier 3 (130m+): Ultra-dormant distant tick (0.40f = 2.5Hz), movement disabled, anims paused, instant wake-up within 130m
            if (AIController)
            {
                AIController->SetActorTickInterval(0.40f);
            }
            Enemy->SetActorTickInterval(0.40f);
            if (MoveComp)
            {
                MoveComp->SetComponentTickEnabled(false);
                MoveComp->bEnablePhysicsInteraction = false;
            }
            if (SkelMesh)
            {
                SkelMesh->SetComponentTickInterval(0.40f);
                SkelMesh->bPauseAnims = true;
                SkelMesh->SetCastShadow(false);
                SkelMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
            }
            if (Capsule)
            {
                Capsule->SetGenerateOverlapEvents(false);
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
