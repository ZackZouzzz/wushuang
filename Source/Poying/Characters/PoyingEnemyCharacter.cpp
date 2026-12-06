#include "Characters/PoyingEnemyCharacter.h"
#include "AI/PoyingCrowdSubsystem.h"
#include "Animation/AnimInstance.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "World/PoyingDestructibleProp.h"
#include "World/PoyingPoolSubsystem.h"
#include "World/PoyingProjectile.h"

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
    InitPoiseForRole();
    Super::BeginPlay();
    ApplyRoleVisuals();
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

    InitPoiseForRole();
    ApplyRoleVisuals();
}

void APoyingEnemyCharacter::InitPoiseForRole()
{
    switch (GetEnemyKind())
    {
    case EPoyingEnemyKind::General:
        MaxPoise = 100.f;
        break;
    case EPoyingEnemyKind::Captain:
        MaxPoise = 60.f;
        break;
    case EPoyingEnemyKind::Shield:
        MaxPoise = 40.f;
        break;
    case EPoyingEnemyKind::Infantry:
    case EPoyingEnemyKind::Archer:
    default:
        MaxPoise = 15.f;
        break;
    }
    CurrentPoise = MaxPoise;
    TimeSinceLastHit = 0.f;
}

void APoyingEnemyCharacter::ApplyRoleVisuals()
{
    const EPoyingEnemyKind Kind = GetEnemyKind();
    FLinearColor RoleColor(0.22f, 0.34f, 0.52f, 1.f);
    FVector BodyScale(0.58f, 0.58f, 1.65f);

    switch (Kind)
    {
    case EPoyingEnemyKind::Infantry:
        RoleColor = FLinearColor(0.22f, 0.34f, 0.52f, 1.f);
        break;
    case EPoyingEnemyKind::Shield:
        RoleColor = FLinearColor(0.58f, 0.42f, 0.18f, 1.f);
        break;
    case EPoyingEnemyKind::Archer:
        RoleColor = FLinearColor(0.18f, 0.48f, 0.24f, 1.f);
        break;
    case EPoyingEnemyKind::Captain:
        RoleColor = FLinearColor(0.52f, 0.16f, 0.58f, 1.f);
        break;
    case EPoyingEnemyKind::General:
        RoleColor = FLinearColor(0.85f, 0.55f, 0.08f, 1.f);
        BodyScale = FVector(0.75f, 0.75f, 2.0f);
        break;
    default:
        break;
    }

    if (BodyVisualMesh)
    {
        BodyVisualMesh->SetRelativeScale3D(BodyScale);
    }

    SetSilhouetteColor(RoleColor);

    const bool bHasSkeletalMesh = (GetMesh() != nullptr && GetMesh()->GetSkeletalMeshAsset() != nullptr);
    if (SecondaryWeaponMesh && !bHasSkeletalMesh)
    {
        if (Kind == EPoyingEnemyKind::Shield || bHasFrontalShield)
        {
            if (!SecondaryWeaponMesh->GetStaticMesh() && DefaultCubeMesh)
            {
                SecondaryWeaponMesh->SetStaticMesh(DefaultCubeMesh);
            }
            SecondaryWeaponMesh->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
            SecondaryWeaponMesh->SetRelativeLocation(FVector(52.f, -20.f, 5.f));
            SecondaryWeaponMesh->SetRelativeRotation(FRotator::ZeroRotator);
            SecondaryWeaponMesh->SetRelativeScale3D(FVector(0.12f, 0.85f, 1.25f));
            SecondaryWeaponMesh->SetVisibility(true);

            UMaterialInterface* BaseMat = SilhouetteBaseMaterial.Get();
            if (BaseMat)
            {
                if (!ShieldVisualMID)
                {
                    ShieldVisualMID = UMaterialInstanceDynamic::Create(BaseMat, this);
                }
                if (ShieldVisualMID)
                {
                    const FLinearColor ShieldColor(0.45f, 0.32f, 0.14f, 1.f);
                    ShieldVisualMID->SetVectorParameterValue(TEXT("Color"), ShieldColor);
                    ShieldVisualMID->SetVectorParameterValue(TEXT("BaseColor"), ShieldColor);
                    SecondaryWeaponMesh->SetMaterial(0, ShieldVisualMID);
                }
            }
        }
        else
        {
            SecondaryWeaponMesh->SetVisibility(false);
        }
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
    if (KnockdownRemaining > 0.f)
    {
        KnockdownRemaining = FMath::Max(0.f, KnockdownRemaining - DeltaSeconds);
    }

    // Visual knockdown pitch tilt (-75 deg while knocked down, smoothly recover to 0 deg)
    {
        const float TargetPitch = (KnockdownRemaining > 0.f) ? -75.f : 0.f;
        const float InterpSpeed = (KnockdownRemaining > 0.f) ? 14.f : 8.f;
        if (BodyVisualMesh)
        {
            FRotator BodyRot = BodyVisualMesh->GetRelativeRotation();
            if (!FMath::IsNearlyEqual(BodyRot.Pitch, TargetPitch, 0.1f))
            {
                BodyRot.Pitch = FMath::FInterpTo(BodyRot.Pitch, TargetPitch, DeltaSeconds, InterpSpeed);
                BodyVisualMesh->SetRelativeRotation(BodyRot);
            }
        }
        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            if (SkelMesh->GetSkeletalMeshAsset() != nullptr)
            {
                FRotator MeshRot = SkelMesh->GetRelativeRotation();
                if (!FMath::IsNearlyEqual(MeshRot.Pitch, TargetPitch, 0.1f))
                {
                    MeshRot.Pitch = FMath::FInterpTo(MeshRot.Pitch, TargetPitch, DeltaSeconds, InterpSpeed);
                    SkelMesh->SetRelativeRotation(MeshRot);
                }
            }
        }
    }

    // Passive poise regen after 3s without taking a hit
    TimeSinceLastHit += DeltaSeconds;
    if (IsAlive() && TimeSinceLastHit >= 3.f && CurrentPoise < MaxPoise)
    {
        CurrentPoise = FMath::Min(MaxPoise, CurrentPoise + (MaxPoise * 0.25f) * DeltaSeconds);
    }

    // Bowling chain knockback when launched at high velocity
    const FVector CurrentVel = GetVelocity();
    const float Speed2D = static_cast<float>(CurrentVel.Size2D());
    if (Speed2D < 150.f)
    {
        bChainKnockedThisFlight = false;
    }
    else if (IsAlive() && IsStunned() && Speed2D >= 380.f)
    {
        if (UWorld* World = GetWorld())
        {
            const FVector MyLoc = GetActorLocation();
            constexpr double ChainRadiusSq = 85.0 * 85.0;
            for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
            {
                APoyingEnemyCharacter* Other = *It;
                if (!Other || Other == this || !Other->IsAlive() || Other->bChainKnockedThisFlight)
                {
                    continue;
                }
                if (FVector::DistSquared2D(MyLoc, Other->GetActorLocation()) <= ChainRadiusSq)
                {
                    Other->bChainKnockedThisFlight = true;
                    Other->StunRemaining = FMath::Max(Other->StunRemaining, 0.55f);
                    Other->bAttackTelegraphActive = false;
                    Other->LaunchCharacter(FVector(CurrentVel.X * 0.72, CurrentVel.Y * 0.72, 120.0), true, false);
                    Other->TriggerHitFlash(0.10f);
                }
            }
        }
    }

    if (FallbackTelegraphRemaining > 0.f)
    {
        FallbackTelegraphRemaining -= DeltaSeconds;
        if (FallbackTelegraphRemaining <= 0.f)
        {
            FallbackTelegraphRemaining = 0.f;
            if (bAttackTelegraphActive && IsAlive() && !IsStunned() && !IsKnockedDown())
            {
                ExecuteTelegraphedAttack();
            }
        }
    }

    if (!IsAlive() || IsStunned())
    {
        bBossChargingWindup = false;
        BossChargeWindupRemaining = 0.f;
        BossChargeActiveRemaining = 0.f;
    }
    else if (bBossChargingWindup)
    {
        BossChargeWindupRemaining -= DeltaSeconds;
        if (UWorld* World = GetWorld())
        {
            const FVector LineStart = GetActorLocation() + FVector(0.f, 0.f, 40.f);
            const FVector LineEnd = LineStart + BossChargeDir * 800.f;
            DrawDebugLine(World, LineStart, LineEnd, FColor(255, 20, 20), false, -1.f, 0, 6.0f);
        }
        if (BossChargeWindupRemaining <= 0.f)
        {
            bBossChargingWindup = false;
            BossChargeWindupRemaining = 0.f;
            BossChargeActiveRemaining = 0.35f;
            bBossChargeHitHero = false;
        }
    }
    else if (BossChargeActiveRemaining > 0.f)
    {
        BossChargeActiveRemaining -= DeltaSeconds;
        AddActorWorldOffset(BossChargeDir * 1400.f * DeltaSeconds, true);

        if (UWorld* World = GetWorld())
        {
            const FVector MyLoc = GetActorLocation();
            if (!bBossChargeHitHero)
            {
                if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
                {
                    if (Hero->IsAlive() && FVector::Dist2D(MyLoc, Hero->GetActorLocation()) <= 125.f)
                    {
                        Hero->ReceiveEnemyHit(2, MyLoc);
                        bBossChargeHitHero = true;
                    }
                }
            }

            for (TActorIterator<APoyingDestructibleProp> It(World); It; ++It)
            {
                APoyingDestructibleProp* Prop = *It;
                if (Prop && Prop->IsIntact() && FVector::Dist2D(MyLoc, Prop->GetActorLocation()) <= 110.f)
                {
                    Prop->TriggerDestroy(this);
                }
            }
        }

        if (BossChargeActiveRemaining <= 0.f)
        {
            BossChargeActiveRemaining = 0.f;
            SetVulnerableWindow(1.25f);
        }
    }

    if (IsAlive())
    {
        if (UWorld* World = GetWorld())
        {
            const FVector Loc = GetActorLocation();
            const FVector GroundCenter(Loc.X, Loc.Y, Loc.Z - 75.f);

            if (bAttackTelegraphActive)
            {
                const EPoyingEnemyKind Kind = GetEnemyKind();
                if (Kind == EPoyingEnemyKind::Archer)
                {
                    if (const APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
                    {
                        if (Hero->IsAlive())
                        {
                            const FVector Start = Loc + FVector(0.f, 0.f, 60.f);
                            const FVector End = Hero->GetActorLocation() + FVector(0.f, 0.f, 60.f);
                            DrawDebugLine(World, Start, End, FColor(235, 28, 36), false, -1.f, 0, 3.0f);
                        }
                    }
                }
                else
                {
                    const float HitRangeCm = (Kind == EPoyingEnemyKind::General) ? 350.f : (Kind == EPoyingEnemyKind::Captain ? 205.f : 170.f);
                    DrawDebugCircle(
                        World,
                        GroundCenter,
                        HitRangeCm,
                        24,
                        FColor(245, 32, 32),
                        false,
                        -1.f,
                        0,
                        3.5f,
                        FVector(1.f, 0.f, 0.f),
                        FVector(0.f, 1.f, 0.f),
                        false);
                }
            }
            else if (VulnerableRemaining > 0.f)
            {
                DrawDebugCircle(
                    World,
                    GroundCenter,
                    120.f,
                    24,
                    FColor(255, 215, 0),
                    false,
                    -1.f,
                    0,
                    4.0f,
                    FVector(1.f, 0.f, 0.f),
                    FVector(0.f, 1.f, 0.f),
                    false);
            }
            else if (GuardBrokenRemaining > 0.f)
            {
                DrawDebugCircle(
                    World,
                    GroundCenter,
                    90.f,
                    24,
                    FColor(255, 140, 0),
                    false,
                    -1.f,
                    0,
                    3.0f,
                    FVector(1.f, 0.f, 0.f),
                    FVector(0.f, 1.f, 0.f),
                    false);
            }
        }
    }
}

void APoyingEnemyCharacter::SetAttackTelegraphActive(bool bActive)
{
    bAttackTelegraphActive = bActive;
    if (!bActive)
    {
        FallbackTelegraphRemaining = 0.f;
    }
}

void APoyingEnemyCharacter::StartTelegraphedAttack(float FallbackWindupSeconds)
{
    if (!IsAlive() || IsStunned() || IsKnockedDown() || bAttackTelegraphActive)
    {
        return;
    }

    bAttackTelegraphActive = true;
    if (EnemyData && EnemyData->PrimaryAttackMontage && GetMesh() && GetMesh()->GetAnimInstance())
    {
        PlayMontageSafe(EnemyData->PrimaryAttackMontage);
        FallbackTelegraphRemaining = 0.f;
    }
    else
    {
        // Allows immediate playtesting in L_DrillArena before Animation Montages are imported.
        FallbackTelegraphRemaining = FMath::Max(0.25f, FallbackWindupSeconds);
    }
}

void APoyingEnemyCharacter::StartBossChargeRush(const FVector& TargetLocation)
{
    if (!IsAlive() || IsStunned() || IsKnockedDown() || IsBossCharging())
    {
        return;
    }

    bAttackTelegraphActive = false;
    FallbackTelegraphRemaining = 0.f;

    FVector Dir = (TargetLocation - GetActorLocation()).GetSafeNormal2D();
    if (Dir.IsNearlyZero())
    {
        Dir = GetActorForwardVector().GetSafeNormal2D();
    }
    BossChargeDir = Dir;
    SetActorRotation(FRotator(0.f, BossChargeDir.Rotation().Yaw, 0.f));

    bBossChargingWindup = true;
    BossChargeWindupRemaining = 0.85f;
    BossChargeActiveRemaining = 0.f;
    bBossChargeHitHero = false;
}

void APoyingEnemyCharacter::ExecuteTelegraphedAttack()
{
    bAttackTelegraphActive = false;
    FallbackTelegraphRemaining = 0.f;

    UWorld* World = GetWorld();
    if (!World || !IsAlive())
    {
        return;
    }

    if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
    {
        Crowd->ReleaseAttackToken(this);
    }

    APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (!Hero || !Hero->IsAlive())
    {
        return;
    }

    const FVector MyLoc = GetActorLocation();
    const FVector HeroLoc = Hero->GetActorLocation();

    // Respect wall/closed-gate line of sight
    FHitResult WallHit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(PoyingEnemyStrikeLOS), false, this);
    Params.AddIgnoredActor(Hero);
    const bool bWallBlocked = World->LineTraceSingleByChannel(WallHit, MyLoc + FVector(0.f, 0.f, 50.f), HeroLoc + FVector(0.f, 0.f, 50.f), ECC_Visibility, Params);
    if (bWallBlocked)
    {
        return;
    }

    const EPoyingEnemyKind Kind = GetEnemyKind();
    if (Kind == EPoyingEnemyKind::Archer)
    {
        if (UPoyingPoolSubsystem* Pool = World->GetSubsystem<UPoyingPoolSubsystem>())
        {
            const FVector AimDir = (HeroLoc - MyLoc).GetSafeNormal2D();
            Pool->SpawnPooledArrow(ArcherProjectileClass, MyLoc + AimDir * 55.f + FVector(0.f, 0.f, 60.f), AimDir, 1150.f, 1.55f);
        }
        return;
    }

    const float DistCm = FVector::Dist2D(MyLoc, HeroLoc);
    const float HitRangeCm = (Kind == EPoyingEnemyKind::General) ? 350.f : (Kind == EPoyingEnemyKind::Captain ? 205.f : 170.f);
    const int32 StrikeDmg = (Kind == EPoyingEnemyKind::General) ? 2 : 1;

    if (DistCm <= HitRangeCm)
    {
        Hero->ReceiveEnemyHit(StrikeDmg, MyLoc);
    }

    if (Kind == EPoyingEnemyKind::General)
    {
        SetVulnerableWindow(1.05f);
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
        if (UWorld* World = GetWorld())
        {
            DrawDebugString(World, GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("弹刀!"), nullptr, FColor::Cyan, 0.7f, true, 1.4f);
        }
        return Result;
    }

    if (bHasFrontalShield && bFrontalHit && (Request.bBreaksFrontalShield || Request.bSurgePowered))
    {
        GuardBrokenRemaining = 1.8f;
        Result.bGuardBroken = true;
    }

    TimeSinceLastHit = 0.f;

    int32 Damage = Request.Damage + (Request.bSurgePowered ? 2 : 0);
    if (VulnerableRemaining > 0.f && Request.bHeavyImpact)
    {
        Damage += 1;
        VulnerableRemaining = 0.f;
    }

    const float EffectivePoiseDamage = FMath::Max(0.f, Request.PoiseDamage) * (Request.bSurgePowered ? 1.35f : 1.f);
    CurrentPoise = FMath::Max(0.f, CurrentPoise - EffectivePoiseDamage);

    Result.FinalDamage = FMath::Max(1, Damage);
    CurrentHP = FMath::Max(0, CurrentHP - Result.FinalDamage);
    Result.bKilled = (CurrentHP <= 0);

    const EPoyingEnemyKind Kind = GetEnemyKind();
    const bool bHasPoiseBreakRole = (Kind == EPoyingEnemyKind::Captain || Kind == EPoyingEnemyKind::General || Kind == EPoyingEnemyKind::Shield);
    bool bPoiseBrokenNow = false;
    if (bHasPoiseBreakRole && CurrentPoise <= 0.f && !Result.bKilled)
    {
        bPoiseBrokenNow = true;
        CurrentPoise = MaxPoise;
        StunRemaining = FMath::Max(StunRemaining, 1.6f);
        VulnerableRemaining = FMath::Max(VulnerableRemaining, 1.8f);
        GuardBrokenRemaining = FMath::Max(GuardBrokenRemaining, 2.0f);
        bAttackTelegraphActive = false;
        bBossChargingWindup = false;
        BossChargeWindupRemaining = 0.f;
        BossChargeActiveRemaining = 0.f;
        if (UWorld* World = GetWorld())
        {
            DrawDebugString(World, GetActorLocation() + FVector(0.f, 0.f, 155.f), TEXT("破韧!"), nullptr, FColor(255, 215, 0), 1.1f, true, 1.8f);
        }
    }

    const bool bPoiseActive = !bPoiseBrokenNow && bHasAttackPoise && (bAttackTelegraphActive || IsBossCharging()) && !Request.bIgnoreBossPoise && !Request.bSurgePowered;
    Result.bBossPoiseAbsorbed = bPoiseActive;

    if (UWorld* World = GetWorld())
    {
        const FString PopupText = FString::Printf(TEXT("-%d%s"), Result.FinalDamage, Result.bGuardBroken ? TEXT(" 破盾!") : TEXT(""));
        const FColor PopupColor = (Request.bHeavyImpact || Request.bSurgePowered || Result.bGuardBroken) ? FColor(255, 215, 0) : FColor::White;
        DrawDebugString(World, GetActorLocation() + FVector(0.f, 0.f, 120.f), PopupText, nullptr, PopupColor, 0.75f, true, 1.5f);
    }

    if (!bPoiseActive)
    {
        StunRemaining = FMath::Max(StunRemaining, Request.bHeavyImpact ? 0.72f : 0.42f);
        bAttackTelegraphActive = false;

        if (Request.bHeavyImpact && Request.LaunchVerticalSpeedCm >= 250.f && !Result.bKilled)
        {
            KnockdownRemaining = 1.15f;
        }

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
    bBossChargingWindup = false;
    BossChargeWindupRemaining = 0.f;
    BossChargeActiveRemaining = 0.f;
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

void APoyingEnemyCharacter::TriggerMoraleRout()
{
    if (!IsAlive() || bIsRouting)
    {
        return;
    }

    const EPoyingEnemyKind Kind = GetEnemyKind();
    if (Kind == EPoyingEnemyKind::General || Kind == EPoyingEnemyKind::Captain)
    {
        return;
    }

    bIsRouting = true;
    SetAttackTelegraphActive(false);

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->MaxWalkSpeed *= 1.35f;
    }

    if (UWorld* World = GetWorld())
    {
        DrawDebugString(World, GetActorLocation() + FVector(0.f, 0.f, 140.f), TEXT("溃逃!"), nullptr, FColor::Yellow, 2.0f, true, 1.6f);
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
