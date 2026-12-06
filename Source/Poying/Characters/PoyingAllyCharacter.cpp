#include "Characters/PoyingAllyCharacter.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
    const FLinearColor PoyingAllyCobaltArmorColor(0.09f, 0.30f, 0.86f, 1.f);
    const FLinearColor PoyingAllyGoldTrimColor(0.96f, 0.78f, 0.18f, 1.f);
}

APoyingAllyCharacter::APoyingAllyCharacter()
{
    MaxHP = 120;
    CurrentHP = MaxHP;
    BaseSilhouetteColor = PoyingAllyCobaltArmorColor;

    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->bRunPhysicsWithNoController = true;
        MoveComp->bOrientRotationToMovement = true;
        MoveComp->RotationRate = FRotator(0.f, 540.f, 0.f);
        MoveComp->MaxWalkSpeed = MoveSpeedCm;
        MoveComp->BrakingDecelerationWalking = 2000.f;
    }
}

void APoyingAllyCharacter::BeginPlay()
{
    Super::BeginPlay();

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->MaxWalkSpeed = MoveSpeedCm;
    }

    ApplyAllyVisuals();

    // Small staggered initial search delay so squads do not all scan on the exact same frame
    TargetSearchCooldownRemaining = FMath::FRandRange(0.05f, TargetSearchIntervalSeconds);
}

void APoyingAllyCharacter::ApplyAllyVisuals()
{
    SetSilhouetteColor(PoyingAllyCobaltArmorColor);

    UMaterialInterface* BaseMat = SilhouetteBaseMaterial.Get();
    if (!BaseMat)
    {
        BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        SilhouetteBaseMaterial = BaseMat;
    }

    if (BaseMat)
    {
        if (!AllyGoldArmorMID)
        {
            AllyGoldArmorMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (AllyGoldArmorMID)
        {
            AllyGoldArmorMID->SetVectorParameterValue(TEXT("Color"), PoyingAllyGoldTrimColor);
            AllyGoldArmorMID->SetVectorParameterValue(TEXT("BaseColor"), PoyingAllyGoldTrimColor);

            if (ShouldersVisualMesh)
            {
                ShouldersVisualMesh->SetMaterial(0, AllyGoldArmorMID);
            }
            if (HelmetCrestMesh)
            {
                HelmetCrestMesh->SetMaterial(0, AllyGoldArmorMID);
            }
            if (PrimaryWeaponMesh)
            {
                PrimaryWeaponMesh->SetMaterial(0, AllyGoldArmorMID);
            }
        }
    }
}

void APoyingAllyCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (!IsAllyAlive())
    {
        return;
    }

    if (AttackCooldownRemaining > 0.f)
    {
        AttackCooldownRemaining = FMath::Max(0.f, AttackCooldownRemaining - DeltaSeconds);
    }

    if (WeaponSwingRemaining > 0.f)
    {
        WeaponSwingRemaining = FMath::Max(0.f, WeaponSwingRemaining - DeltaSeconds);
        const float Alpha = (WeaponSwingDuration > KINDA_SMALL_NUMBER)
            ? FMath::Clamp(1.f - (WeaponSwingRemaining / WeaponSwingDuration), 0.f, 1.f)
            : 1.f;
        const float SwingYaw = FMath::Lerp(-65.f, 70.f, Alpha);
        SetWeaponSwingTransform(WeaponSwingRemaining > 0.f ? SwingYaw : 0.f, 0.f);
    }

    // Throttled target search every 0.45s for 60+ FPS crowd safety
    TargetSearchCooldownRemaining -= DeltaSeconds;
    const bool bTargetInvalid = !CurrentTargetEnemy.IsValid()
        || !CurrentTargetEnemy->IsAlive()
        || FVector::DistSquared2D(GetActorLocation(), CurrentTargetEnemy->GetActorLocation()) > static_cast<double>(FMath::Square(EnemySearchRadiusCm));

    if (TargetSearchCooldownRemaining <= 0.f || bTargetInvalid)
    {
        if (TargetSearchCooldownRemaining <= 0.f)
        {
            TargetSearchCooldownRemaining = TargetSearchIntervalSeconds;
            RefreshTargetEnemy();
        }
        else if (bTargetInvalid)
        {
            CurrentTargetEnemy.Reset();
        }
    }

    const FVector MyLoc = GetActorLocation();

    if (APoyingEnemyCharacter* TargetEnemy = CurrentTargetEnemy.Get())
    {
        if (TargetEnemy->IsAlive())
        {
            const FVector ToEnemy = TargetEnemy->GetActorLocation() - MyLoc;
            const float Dist2D = static_cast<float>(ToEnemy.Size2D());
            const FVector Dir2D = ToEnemy.GetSafeNormal2D();

            if (Dist2D > AttackRangeCm * 0.85f)
            {
                MoveAndFaceDirection(Dir2D, DeltaSeconds);
            }
            else if (!Dir2D.IsNearlyZero())
            {
                const FRotator DesiredRot(0.f, Dir2D.Rotation().Yaw, 0.f);
                SetActorRotation(FMath::RInterpTo(GetActorRotation(), DesiredRot, DeltaSeconds, 12.f));
            }

            if (Dist2D <= AttackRangeCm && AttackCooldownRemaining <= 0.f)
            {
                PerformMeleeSlash(TargetEnemy);
            }
            return;
        }
    }

    // No living enemy within range: rally toward the Hero within HeroRallyRadiusCm
    if (const APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        const FVector ToHero = Hero->GetActorLocation() - MyLoc;
        const float DistToHero2D = static_cast<float>(ToHero.Size2D());
        if (DistToHero2D > HeroRallyRadiusCm)
        {
            MoveAndFaceDirection(ToHero.GetSafeNormal2D(), DeltaSeconds);
        }
    }
}

void APoyingAllyCharacter::RefreshTargetEnemy()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        CurrentTargetEnemy.Reset();
        return;
    }

    const FVector MyLoc = GetActorLocation();
    double BestDistSq = static_cast<double>(FMath::Square(EnemySearchRadiusCm));
    APoyingEnemyCharacter* BestEnemy = nullptr;

    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Candidate = *It;
        if (!Candidate || !Candidate->IsAlive())
        {
            continue;
        }

        const double DistSq = FVector::DistSquared2D(MyLoc, Candidate->GetActorLocation());
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            BestEnemy = Candidate;
        }
    }

    CurrentTargetEnemy = BestEnemy;
}

void APoyingAllyCharacter::MoveAndFaceDirection(const FVector& Direction2D, float DeltaSeconds)
{
    if (Direction2D.IsNearlyZero())
    {
        return;
    }

    const FRotator DesiredRot(0.f, Direction2D.Rotation().Yaw, 0.f);
    SetActorRotation(FMath::RInterpTo(GetActorRotation(), DesiredRot, DeltaSeconds, 10.f));
    AddMovementInput(Direction2D, 1.f);
}

void APoyingAllyCharacter::PerformMeleeSlash(APoyingEnemyCharacter* TargetEnemy)
{
    if (!TargetEnemy || !TargetEnemy->IsAlive())
    {
        return;
    }

    AttackCooldownRemaining = AttackCooldownSeconds;
    WeaponSwingRemaining = WeaponSwingDuration;

    FVector Forward = (TargetEnemy->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
    if (Forward.IsNearlyZero())
    {
        Forward = GetActorForwardVector().GetSafeNormal2D();
    }
    if (Forward.IsNearlyZero())
    {
        Forward = FVector::ForwardVector;
    }

    SetActorRotation(FRotator(0.f, Forward.Rotation().Yaw, 0.f));

    // Brief forward melee lunge
    AddActorWorldOffset(Forward * 24.f, true);

    // Crisp blue-gold slash arc via DrawDebugLine
    if (UWorld* World = GetWorld())
    {
        const FVector ArcCenter = GetActorLocation() + FVector(0.f, 0.f, 26.f);
        constexpr int32 ArcSegments = 8;
        constexpr float StartAngleDeg = -65.f;
        constexpr float EndAngleDeg = 65.f;
        constexpr float ArcRadiusCm = 135.f;

        FVector PrevPoint = FVector::ZeroVector;
        for (int32 SegIdx = 0; SegIdx <= ArcSegments; ++SegIdx)
        {
            const float Alpha = static_cast<float>(SegIdx) / static_cast<float>(ArcSegments);
            const float AngleDeg = FMath::Lerp(StartAngleDeg, EndAngleDeg, Alpha);
            const FVector RotDir = Forward.RotateAngleAxis(AngleDeg, FVector::UpVector);
            const FVector CurPoint = ArcCenter + RotDir * ArcRadiusCm;

            if (SegIdx > 0)
            {
                const FColor SegmentColor = (SegIdx % 2 == 0) ? FColor(255, 210, 55) : FColor(45, 130, 255);
                DrawDebugLine(World, PrevPoint, CurPoint, SegmentColor, false, 0.22f, 0, 4.0f);
                DrawDebugLine(World, PrevPoint + FVector(0.f, 0.f, 8.f), CurPoint + FVector(0.f, 0.f, 8.f), FColor(110, 185, 255), false, 0.18f, 0, 2.2f);
            }
            PrevPoint = CurPoint;
        }
    }

    FPoyingHitRequest HitReq;
    HitReq.Attacker = this;
    HitReq.HitLocation = TargetEnemy->GetActorLocation();
    HitReq.KnockbackDir = Forward;
    HitReq.Damage = AttackDamage;
    HitReq.KnockbackSpeedCm = 220.f;
    HitReq.LaunchVerticalSpeedCm = 0.f;
    HitReq.bBreaksFrontalShield = false;
    HitReq.bHeavyImpact = false;
    HitReq.PoiseDamage = 12.f;

    TargetEnemy->ReceiveBladeHit(HitReq);
}

bool APoyingAllyCharacter::ReceiveEnemyHit(int32 Damage)
{
    if (!IsAllyAlive() || Damage <= 0)
    {
        return false;
    }

    SetCurrentHP(CurrentHP - Damage);
    TriggerHitFlash(0.15f);

    if (!IsAllyAlive())
    {
        if (UCapsuleComponent* Capsule = GetCapsuleComponent())
        {
            Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
    }
    return true;
}
