#include "Characters/PoyingEnemyCharacter.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

APoyingEnemyCharacter::APoyingEnemyCharacter()
{
    MaxHP = 3;
    CurrentHP = MaxHP;

    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetCollisionProfileName(TEXT("PoyingEnemyCapsule"));
        Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
        Capsule->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);
    }
}

void APoyingEnemyCharacter::BeginPlay()
{
    ApplyEnemyDataAsset();
    Super::BeginPlay();
}

void APoyingEnemyCharacter::ApplyEnemyDataAsset()
{
    if (!EnemyData)
    {
        return;
    }

    MaxHP = FMath::Max(1, EnemyData->MaxHP);
    CurrentHP = MaxHP;
    bHasFrontalShield = EnemyData->bHasFrontalShield;
    bHasAttackPoise = EnemyData->bHasAttackPoise;
    KnockbackResistance = FMath::Clamp(EnemyData->KnockbackResistance, 0.1f, 1.f);

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->MaxWalkSpeed = EnemyData->MoveSpeedCm;
    }
    if (EnemyData->SkeletalMesh && GetMesh())
    {
        GetMesh()->SetSkeletalMeshAsset(EnemyData->SkeletalMesh);
    }
    if (EnemyData->WeaponMesh && PrimaryWeaponMesh)
    {
        PrimaryWeaponMesh->SetStaticMesh(EnemyData->WeaponMesh);
    }
    if (EnemyData->ShieldMesh && SecondaryWeaponMesh)
    {
        SecondaryWeaponMesh->SetStaticMesh(EnemyData->ShieldMesh);
    }
}

void APoyingEnemyCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (GuardBrokenRemaining > 0.f)
    {
        GuardBrokenRemaining = FMath::Max(0.f, GuardBrokenRemaining - DeltaSeconds);
    }
    if (VulnerableRemaining > 0.f)
    {
        VulnerableRemaining = FMath::Max(0.f, VulnerableRemaining - DeltaSeconds);
    }
    if (StunRemaining > 0.f)
    {
        StunRemaining = FMath::Max(0.f, StunRemaining - DeltaSeconds);
    }
}

FPoyingHitResult APoyingEnemyCharacter::ReceiveBladeHit(const FPoyingHitRequest& Request)
{
    FPoyingHitResult Result{};
    if (!IsAlive())
    {
        return Result;
    }

    TriggerHitFlash(0.15f);

    // Check frontal shield arc (1.25 rad ~= 71.6 deg, matching Core/Training.h rule)
    bool bFrontalHit = false;
    if (Request.Attacker)
    {
        const FVector ToAttacker = (Request.Attacker->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
        const float ForwardDot = FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), ToAttacker);
        bFrontalHit = ForwardDot >= FMath::Cos(1.25f);
    }

    if (bHasFrontalShield && GuardBrokenRemaining <= 0.f && bFrontalHit && !Request.bBreaksFrontalShield && !Request.bSurgePowered)
    {
        Result.bBlockedByShield = true;
        return Result;
    }

    if (bHasFrontalShield && bFrontalHit && (Request.bBreaksFrontalShield || Request.bSurgePowered))
    {
        GuardBrokenRemaining = 1.8f;
        Result.bGuardBroken = true;
    }

    int32 Damage = Request.Damage + (Request.bSurgePowered ? 2 : 0);
    if (VulnerableRemaining > 0.f && Request.bHeavyImpact)
    {
        Damage += 1;
        VulnerableRemaining = 0.f;
    }

    const bool bPoiseActive = bHasAttackPoise && bAttackTelegraphActive && !Request.bIgnoreBossPoise && !Request.bSurgePowered;
    Result.bBossPoiseAbsorbed = bPoiseActive;
    Result.FinalDamage = FMath::Max(1, Damage);

    CurrentHP = FMath::Max(0, CurrentHP - Result.FinalDamage);
    Result.bKilled = (CurrentHP <= 0);

    if (!bPoiseActive)
    {
        StunRemaining = Request.bHeavyImpact ? 0.72f : 0.42f;
        bAttackTelegraphActive = false;

        const FVector LaunchDir = Request.KnockbackDir.GetSafeNormal2D();
        FVector LaunchVel = LaunchDir * (Request.KnockbackSpeedCm * KnockbackResistance);
        LaunchVel.Z = Request.LaunchVerticalSpeedCm * KnockbackResistance;
        if (!LaunchVel.IsNearlyZero())
        {
            LaunchCharacter(LaunchVel, true, LaunchVel.Z > 1.f);
        }

        if (EnemyData)
        {
            if (Result.bGuardBroken && EnemyData->GuardBreakMontage)
            {
                PlayMontageSafe(EnemyData->GuardBreakMontage);
            }
            else if (Request.bHeavyImpact && EnemyData->HeavyKnockbackMontage)
            {
                PlayMontageSafe(EnemyData->HeavyKnockbackMontage);
            }
            else if (EnemyData->LightHitReactMontage)
            {
                PlayMontageSafe(EnemyData->LightHitReactMontage);
            }
        }
    }

    if (Result.bKilled)
    {
        if (UCapsuleComponent* Capsule = GetCapsuleComponent())
        {
            Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        OnEnemyDefeated.Broadcast(this);
    }

    return Result;
}

void APoyingEnemyCharacter::ApplyParryStagger(const FVector& PushDirection, float StunDuration)
{
    if (!IsAlive())
    {
        return;
    }

    StunRemaining = FMath::Max(StunRemaining, StunDuration);
    bAttackTelegraphActive = false;
    if (bHasAttackPoise)
    {
        VulnerableRemaining = FMath::Max(VulnerableRemaining, 1.25f);
    }
    if (bHasFrontalShield)
    {
        GuardBrokenRemaining = FMath::Max(GuardBrokenRemaining, 1.8f);
    }

    const FVector LaunchVel = PushDirection.GetSafeNormal2D() * (620.f * KnockbackResistance);
    LaunchCharacter(LaunchVel, true, false);
    if (EnemyData && EnemyData->GuardBreakMontage)
    {
        PlayMontageSafe(EnemyData->GuardBreakMontage);
    }
}

void APoyingEnemyCharacter::PlayMontageSafe(UAnimMontage* Montage)
{
    if (!Montage || !GetMesh())
    {
        return;
    }
    if (UAnimInstance* AnimInst = GetMesh()->GetAnimInstance())
    {
        AnimInst->Montage_Play(Montage, 1.f);
    }
}
