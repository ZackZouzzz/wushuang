#include "AI/PoyingAIController.h"
#include "AI/PoyingCrowdSubsystem.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

APoyingAIController::APoyingAIController()
{
    PrimaryActorTick.bCanEverTick = true;
}

void APoyingAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    if (APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(InPawn))
    {
        if (UWorld* World = GetWorld())
        {
            if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
            {
                Crowd->RegisterEnemy(Enemy);
                bHasRegisteredWithCrowd = true;
            }
        }
    }
}

void APoyingAIController::OnUnPossess()
{
    if (bHasRegisteredWithCrowd)
    {
        if (APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(GetPawn()))
        {
            if (UWorld* World = GetWorld())
            {
                if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
                {
                    Crowd->UnregisterEnemy(Enemy);
                }
            }
        }
        bHasRegisteredWithCrowd = false;
    }
    Super::OnUnPossess();
}

void APoyingAIController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(GetPawn());
    if (!Enemy || !Enemy->IsAlive())
    {
        StopMovement();
        return;
    }

    if (Enemy->IsKnockedDown())
    {
        StopMovement();
        if (UWorld* World = GetWorld())
        {
            if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
            {
                Crowd->ReleaseAttackToken(Enemy);
            }
        }
        return;
    }

    if (Enemy->IsStunned() || Enemy->IsVulnerable())
    {
        StopMovement();
        if (UWorld* World = GetWorld())
        {
            if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
            {
                Crowd->ReleaseAttackToken(Enemy);
            }
        }
        return;
    }

    APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (!Hero || !Hero->IsAlive())
    {
        StopMovement();
        return;
    }

    if (Enemy->IsRouting())
    {
        if (UWorld* World = GetWorld())
        {
            if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
            {
                Crowd->ReleaseAttackToken(Enemy);
            }
        }
        const FVector EnemyLoc = Enemy->GetActorLocation();
        const FVector HeroLoc = Hero->GetActorLocation();
        FVector FleeDir = (EnemyLoc - HeroLoc).GetSafeNormal2D();
        if (FleeDir.IsNearlyZero())
        {
            FleeDir = Enemy->GetActorForwardVector().GetSafeNormal2D();
        }
        const FVector FleeTarget = EnemyLoc + FleeDir * 600.f;
        FaceTargetSmooth(Enemy, FleeTarget, DeltaSeconds, 8.f);
        MoveToLocation(FleeTarget, 40.f, false, true, false, false);
        return;
    }

    AttackWaitRemaining = FMath::Max(0.f, AttackWaitRemaining - DeltaSeconds);

    switch (Enemy->GetEnemyKind())
    {
    case EPoyingEnemyKind::Archer:
        TickArcher(Enemy, Hero, DeltaSeconds);
        break;
    case EPoyingEnemyKind::General:
        TickBossGeneral(Enemy, Hero, DeltaSeconds);
        break;
    default:
        TickCrowdUnit(Enemy, Hero, DeltaSeconds);
        break;
    }
}

void APoyingAIController::TickCrowdUnit(APoyingEnemyCharacter* Enemy, APoyingHeroCharacter* Hero, float DeltaSeconds)
{
    const FVector HeroLoc = Hero->GetActorLocation();
    const float DistCm = FVector::Dist2D(Enemy->GetActorLocation(), HeroLoc);
    FaceTargetSmooth(Enemy, HeroLoc, DeltaSeconds);

    if (Enemy->IsAttackTelegraphActive())
    {
        StopMovement();
        return;
    }

    UPoyingCrowdSubsystem* Crowd = GetWorld() ? GetWorld()->GetSubsystem<UPoyingCrowdSubsystem>() : nullptr;
    const float EngageDistCm = (Enemy->GetEnemyKind() == EPoyingEnemyKind::Captain) ? 150.f : 125.f;

    if (DistCm <= EngageDistCm)
    {
        if (AttackWaitRemaining <= 0.f && Crowd && Crowd->TryClaimAttackToken(Enemy))
        {
            StopMovement();
            Enemy->StartTelegraphedAttack(Enemy->GetEnemyKind() == EPoyingEnemyKind::Captain ? 0.68f : 0.62f);
            AttackWaitRemaining = (Enemy->GetEnemyKind() == EPoyingEnemyKind::Captain) ? 1.45f : AttackCooldownSeconds;
        }
        else if (Crowd)
        {
            const FVector OrbitTarget = Crowd->ComputeOrbitMoveTarget(Enemy, HeroLoc, 225.f);
            MoveToLocation(OrbitTarget, 30.f, false, true, false, false);
        }
    }
    else if (DistCm <= 260.f && Crowd && !Crowd->HasAttackToken(Enemy) && Crowd->GetActiveAttackerCount() >= camp::crowd::kMaxActiveAttackers)
    {
        const FVector OrbitTarget = Crowd->ComputeOrbitMoveTarget(Enemy, HeroLoc, 240.f);
        MoveToLocation(OrbitTarget, 30.f, false, true, false, false);
    }
    else
    {
        MoveToActor(Hero, EngageDistCm * 0.85f, true, true, false, nullptr, true);
    }
}

void APoyingAIController::TickArcher(APoyingEnemyCharacter* Enemy, APoyingHeroCharacter* Hero, float DeltaSeconds)
{
    const FVector HeroLoc = Hero->GetActorLocation();
    const FVector EnemyLoc = Enemy->GetActorLocation();
    const float DistCm = FVector::Dist2D(EnemyLoc, HeroLoc);
    FaceTargetSmooth(Enemy, HeroLoc, DeltaSeconds, 8.f);

    if (Enemy->IsAttackTelegraphActive())
    {
        StopMovement();
        return;
    }

    if (DistCm < ArcherMinRangeCm)
    {
        const FVector RetreatDir = (EnemyLoc - HeroLoc).GetSafeNormal2D();
        MoveToLocation(EnemyLoc + RetreatDir * 200.f, 25.f, false, true, false, false);
        return;
    }

    if (DistCm > ArcherMaxRangeCm)
    {
        MoveToActor(Hero, ArcherMaxRangeCm * 0.85f, true, true, false, nullptr, true);
        return;
    }

    UPoyingCrowdSubsystem* Crowd = GetWorld() ? GetWorld()->GetSubsystem<UPoyingCrowdSubsystem>() : nullptr;
    if (AttackWaitRemaining <= 0.f && Crowd && Crowd->TryClaimAttackToken(Enemy))
    {
        StopMovement();
        Enemy->StartTelegraphedAttack(0.92f);
        AttackWaitRemaining = 2.45f;
    }
}

void APoyingAIController::TickBossGeneral(APoyingEnemyCharacter* Enemy, APoyingHeroCharacter* Hero, float DeltaSeconds)
{
    if (Enemy->IsBossCharging())
    {
        StopMovement();
        return;
    }

    const FVector HeroLoc = Hero->GetActorLocation();
    const float DistCm = FVector::Dist2D(Enemy->GetActorLocation(), HeroLoc);
    FaceTargetSmooth(Enemy, HeroLoc, DeltaSeconds, 5.f);

    if (Enemy->IsAttackTelegraphActive())
    {
        StopMovement();
        return;
    }

    const bool bEnraged = Enemy->GetCurrentHP() <= (Enemy->GetMaxHP() * 3 / 5);
    if (bEnraged && DistCm > 310.f && DistCm < 820.f && AttackWaitRemaining <= 0.f)
    {
        StopMovement();
        Enemy->StartBossChargeRush(HeroLoc);
        AttackWaitRemaining = 2.6f;
        return;
    }

    if (AttackWaitRemaining <= 0.f && DistCm <= BossEngageRangeCm)
    {
        StopMovement();
        Enemy->StartTelegraphedAttack(0.82f);
        AttackWaitRemaining = bEnraged ? 1.45f : 1.65f;
        return;
    }

    if (DistCm > 215.f)
    {
        MoveToActor(Hero, 200.f, true, true, false, nullptr, true);
    }
}

void APoyingAIController::FaceTargetSmooth(APoyingEnemyCharacter* Enemy, const FVector& TargetLocation, float DeltaSeconds, float InterpSpeed)
{
    const FVector ToTarget = (TargetLocation - Enemy->GetActorLocation()).GetSafeNormal2D();
    if (!ToTarget.IsNearlyZero())
    {
        const FRotator Current = Enemy->GetActorRotation();
        const FRotator Desired = ToTarget.Rotation();
        Enemy->SetActorRotation(FMath::RInterpTo(Current, FRotator(0.f, Desired.Yaw, 0.f), DeltaSeconds, InterpSpeed));
    }
}
