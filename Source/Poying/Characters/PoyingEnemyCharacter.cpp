#include "Characters/PoyingEnemyCharacter.h"
#include "AI/PoyingCrowdSubsystem.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PoyingHitFeelConfig.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "World/PoyingBattlePickup.h"
#include "World/PoyingDestructibleProp.h"
#include "World/PoyingPoolSubsystem.h"
#include "World/PoyingProjectile.h"

namespace
{
void TrySpawnDeathLoot(APoyingEnemyCharacter* Enemy)
{
    if (!Enemy)
    {
        return;
    }
    UWorld* World = Enemy->GetWorld();
    if (!World)
    {
        return;
    }

    const EPoyingEnemyKind Kind = Enemy->GetEnemyKind();
    bool bShouldSpawn = false;
    EPoyingPickupType PickupType = EPoyingPickupType::MeatBun;

    switch (Kind)
    {
    case EPoyingEnemyKind::General:
        bShouldSpawn = true;
        PickupType = EPoyingPickupType::ValorJade;
        break;
    case EPoyingEnemyKind::Captain:
    case EPoyingEnemyKind::Shield:
        if (FMath::FRand() < 0.65f)
        {
            bShouldSpawn = true;
            PickupType = (FMath::FRand() < 0.50f) ? EPoyingPickupType::WarWine : EPoyingPickupType::ValorJade;
        }
        break;
    case EPoyingEnemyKind::Infantry:
    case EPoyingEnemyKind::Archer:
    default:
        if (FMath::FRand() < 0.12f)
        {
            bShouldSpawn = true;
            PickupType = (FMath::FRand() < 0.60f) ? EPoyingPickupType::MeatBun : EPoyingPickupType::WarWine;
        }
        break;
    }

    if (bShouldSpawn)
    {
        const FVector SpawnLoc = Enemy->GetActorLocation() + FVector(0.f, 0.f, -35.f);
        APoyingBattlePickup::SpawnPickup(World, SpawnLoc, PickupType);
    }
}
}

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

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->MaxWalkSpeed = 255.f;
    }
}

void APoyingEnemyCharacter::BeginPlay()
{
    ApplyEnemyDataAsset();
    InitPoiseForRole();
    Super::BeginPlay();
    ApplyRoleVisuals();

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        const EPoyingEnemyKind Kind = GetEnemyKind();
        if (!bIsRouting && (Kind == EPoyingEnemyKind::Infantry || Kind == EPoyingEnemyKind::Shield || Kind == EPoyingEnemyKind::Archer) && MoveComp->MaxWalkSpeed > 310.f)
        {
            MoveComp->MaxWalkSpeed = (Kind == EPoyingEnemyKind::Shield) ? 240.f : ((Kind == EPoyingEnemyKind::Archer) ? 250.f : 260.f);
        }
    }

    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        CachedBaseMeshRelLoc = SkelMesh->GetRelativeLocation();
        CachedBaseMeshRelRot = SkelMesh->GetRelativeRotation();
        if (SkelMesh->GetSkeletalMeshAsset() != nullptr && (IdleAnim != nullptr || WalkAnim != nullptr || RunAnim != nullptr))
        {
            SkelMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
            UAnimSequence* StartAnim = IdleAnim ? IdleAnim.Get() : (WalkAnim ? WalkAnim.Get() : RunAnim.Get());
            SkelMesh->PlayAnimation(StartAnim, true);
            ActiveEnemyAnim = StartAnim;
        }
    }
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
        float BaseSpeed = EnemyData->MoveSpeedCm;
        const EPoyingEnemyKind Kind = EnemyData->EnemyKind;
        if (!bIsRouting && (Kind == EPoyingEnemyKind::Infantry || Kind == EPoyingEnemyKind::Shield || Kind == EPoyingEnemyKind::Archer) && BaseSpeed > 310.f)
        {
            BaseSpeed = (Kind == EPoyingEnemyKind::Shield) ? 240.f : ((Kind == EPoyingEnemyKind::Archer) ? 250.f : 260.f);
        }
        MoveComp->MaxWalkSpeed = BaseSpeed;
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

    USkeletalMeshComponent* SkelMesh = GetMesh();
    const bool bHasSkeletalMesh = (SkelMesh != nullptr && SkelMesh->GetSkeletalMeshAsset() != nullptr);

    UMaterialInterface* BaseMat = SilhouetteBaseMaterial.Get();
    if (!BaseMat)
    {
        BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        SilhouetteBaseMaterial = BaseMat;
    }

    auto EnsureForgedMID = [this, BaseMat](TObjectPtr<UMaterialInstanceDynamic>& TargetMID, const FLinearColor& TintColor, float MetallicVal, float RoughnessVal) -> UMaterialInstanceDynamic*
    {
        if (!BaseMat)
        {
            return nullptr;
        }
        if (!TargetMID)
        {
            TargetMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (TargetMID)
        {
            TargetMID->SetVectorParameterValue(TEXT("Color"), TintColor);
            TargetMID->SetVectorParameterValue(TEXT("BaseColor"), TintColor);
            TargetMID->SetScalarParameterValue(TEXT("Metallic"), MetallicVal);
            TargetMID->SetScalarParameterValue(TEXT("Roughness"), RoughnessVal);
        }
        return TargetMID.Get();
    };

    auto ApplyMaterialToAllSlots = [](UStaticMeshComponent* MeshComp, UMaterialInterface* Mat)
    {
        if (!MeshComp || !Mat)
        {
            return;
        }
        const int32 NumMats = FMath::Max(1, MeshComp->GetNumMaterials());
        for (int32 SlotIdx = 0; SlotIdx < NumMats; ++SlotIdx)
        {
            MeshComp->SetMaterial(SlotIdx, Mat);
        }
    };

    auto IsPlaceholderPrimitive = [this](const UStaticMesh* MeshAsset) -> bool
    {
        if (!MeshAsset)
        {
            return false;
        }
        if (MeshAsset == DefaultCubeMesh.Get())
        {
            return true;
        }
        const FString MeshPath = MeshAsset->GetPathName();
        return MeshPath.Contains(TEXT("/Engine/BasicShapes/Cube"))
            || MeshPath.Contains(TEXT("/Engine/BasicShapes/Cylinder"))
            || MeshPath.Contains(TEXT("/Engine/BasicShapes/Sphere"))
            || MeshPath.Contains(TEXT("/Engine/BasicShapes/Cone"));
    };

    const bool bShouldCarryShield = (Kind == EPoyingEnemyKind::Shield || bHasFrontalShield);

    if (bHasSkeletalMesh)
    {
        auto ResolveHandSocket = [SkelMesh](const TArray<FName>& Candidates) -> FName
        {
            for (const FName Candidate : Candidates)
            {
                if (!Candidate.IsNone() && SkelMesh->DoesSocketExist(Candidate))
                {
                    return Candidate;
                }
            }
            return NAME_None;
        };

        const FName RightHandSocket = ResolveHandSocket({
            TEXT("mixamorig:RightHand"),
            PrimaryWeaponSocketName,
            TEXT("RightHand"),
            TEXT("hand_r")
        });
        const FName LeftHandSocket = ResolveHandSocket({
            TEXT("mixamorig:LeftHand"),
            SecondaryWeaponSocketName,
            TEXT("LeftHand"),
            TEXT("hand_l")
        });

        // Hide placeholder primitives on PrimaryWeaponMesh; keep real custom weapons attached cleanly to RightHandSocket
        if (PrimaryWeaponMesh)
        {
            const UStaticMesh* PrimaryStatic = PrimaryWeaponMesh->GetStaticMesh();
            if (PrimaryStatic == nullptr || IsPlaceholderPrimitive(PrimaryStatic))
            {
                PrimaryWeaponMesh->SetVisibility(false);
                PrimaryWeaponMesh->SetHiddenInGame(true);
            }
            else
            {
                if (!RightHandSocket.IsNone())
                {
                    PrimaryWeaponMesh->AttachToComponent(SkelMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, RightHandSocket);
                }
                PrimaryWeaponMesh->SetRelativeLocation(FVector::ZeroVector);
                PrimaryWeaponMesh->SetRelativeRotation(WeaponHandRotationOffset);
                const FVector CurScale = PrimaryWeaponMesh->GetRelativeScale3D();
                if (CurScale.Equals(FVector(0.08f, 1.9f, 0.14f), 0.01f) || CurScale.Equals(FVector(2.1f, 0.08f, 0.14f), 0.01f))
                {
                    PrimaryWeaponMesh->SetRelativeScale3D(FVector::OneVector);
                }
                PrimaryWeaponMesh->SetVisibility(true);
                PrimaryWeaponMesh->SetHiddenInGame(false);
            }
        }

        // Never attach BasicShapes/Cube shields to skeletal hands; only show real custom shield meshes
        if (SecondaryWeaponMesh)
        {
            const UStaticMesh* SecondaryStatic = SecondaryWeaponMesh->GetStaticMesh();
            if (SecondaryStatic == nullptr || IsPlaceholderPrimitive(SecondaryStatic) || !bShouldCarryShield)
            {
                SecondaryWeaponMesh->SetVisibility(false);
                SecondaryWeaponMesh->SetHiddenInGame(true);
            }
            else
            {
                if (!LeftHandSocket.IsNone())
                {
                    SecondaryWeaponMesh->AttachToComponent(SkelMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, LeftHandSocket);
                }
                SecondaryWeaponMesh->SetRelativeLocation(FVector::ZeroVector);
                SecondaryWeaponMesh->SetVisibility(true);
                SecondaryWeaponMesh->SetHiddenInGame(false);
            }
        }

        // Hide all placeholder primitive meshes on any other child UStaticMeshComponent (e.g., legacy Blueprint ShieldVisualMesh)
        TArray<UStaticMeshComponent*> AllStaticComps;
        GetComponents<UStaticMeshComponent>(AllStaticComps);
        for (UStaticMeshComponent* StaticComp : AllStaticComps)
        {
            if (!StaticComp
                || StaticComp == BodyVisualMesh
                || StaticComp == HeadVisualMesh
                || StaticComp == ShouldersVisualMesh
                || StaticComp == HelmetCrestMesh
                || StaticComp == PrimaryWeaponMesh
                || StaticComp == SecondaryWeaponMesh)
            {
                continue;
            }

            const UStaticMesh* CompStatic = StaticComp->GetStaticMesh();
            const bool bIsPlaceholderComp = (CompStatic == nullptr) || IsPlaceholderPrimitive(CompStatic);
            if (bIsPlaceholderComp)
            {
                StaticComp->SetVisibility(false);
                StaticComp->SetHiddenInGame(true);
            }
            else if (StaticComp->GetName().Contains(TEXT("Shield")) && !bShouldCarryShield)
            {
                StaticComp->SetVisibility(false);
                StaticComp->SetHiddenInGame(true);
            }
        }
    }
    else if (SecondaryWeaponMesh)
    {
        if (bShouldCarryShield)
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

            const FLinearColor ShieldColor(0.45f, 0.32f, 0.14f, 1.f);
            UMaterialInstanceDynamic* BronzeMID = EnsureForgedMID(ShieldVisualMID, ShieldColor, 0.65f, 0.45f);
            ApplyMaterialToAllSlots(SecondaryWeaponMesh, BronzeMID);
        }
        else
        {
            SecondaryWeaponMesh->SetVisibility(false);
        }
    }
}

void APoyingEnemyCharacter::Tick(float DeltaSeconds)
{
    if (bDormantInPool)
    {
        return;
    }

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

    // Airborne juggle float gravity: keep launched enemies suspended briefly, then restore 1.0f gravity
    if (AirJuggleFloatTimer > 0.f)
    {
        AirJuggleFloatTimer = FMath::Max(0.f, AirJuggleFloatTimer - DeltaSeconds);
    }
    if (UCharacterMovementComponent* EnemyMoveComp = GetCharacterMovement())
    {
        const bool bTakingOffFromLaunch = (AirJuggleFloatTimer > 0.72f);
        if (!IsAlive() || AirJuggleFloatTimer <= 0.f || (!EnemyMoveComp->IsFalling() && !bTakingOffFromLaunch))
        {
            if (!FMath::IsNearlyEqual(EnemyMoveComp->GravityScale, 1.0f))
            {
                EnemyMoveComp->GravityScale = 1.0f;
            }
            if (!IsAlive() || (!EnemyMoveComp->IsFalling() && !bTakingOffFromLaunch))
            {
                AirJuggleFloatTimer = 0.f;
            }
        }
    }

    // Selective Enemy HitStop micro-shake & delayed tangential launch
    if (EnemyHitStopRemaining > 0.f)
    {
        EnemyMicroShakeElapsed += DeltaSeconds;
        EnemyHitStopRemaining = FMath::Max(0.f, EnemyHitStopRemaining - DeltaSeconds);
        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            if (EnemyHitStopRemaining > 0.f)
            {
                const float ShakeOffset = PoyingEvaluateMicroShakeOffset(
                    EnemyMicroShakeElapsed,
                    EnemyHitStopRemaining,
                    EnemyMicroShakeAmpCm,
                    62.f);
                FVector LocalShakeDir = GetActorTransform().InverseTransformVectorNoScale(EnemyMicroShakeDir).GetSafeNormal();
                if (LocalShakeDir.IsNearlyZero())
                {
                    LocalShakeDir = FVector::RightVector;
                }
                SkelMesh->SetRelativeLocation(CachedBaseMeshRelLoc + LocalShakeDir * ShakeOffset);
                SkelMesh->GlobalAnimRateScale = 0.02f;
            }
            else
            {
                SkelMesh->SetRelativeLocation(CachedBaseMeshRelLoc);
                SkelMesh->GlobalAnimRateScale = 1.0f;
            }
        }

        if (EnemyHitStopRemaining <= 0.f && bHasPendingDelayedLaunch)
        {
            const FVector LaunchVel = PendingLaunchVelocity;
            bHasPendingDelayedLaunch = false;
            PendingLaunchVelocity = FVector::ZeroVector;
            if (!LaunchVel.IsNearlyZero())
            {
                LaunchCharacter(LaunchVel, true, true);
                if (IsAlive() && LaunchVel.Z >= 340.f)
                {
                    if (UCharacterMovementComponent* EnemyMoveComp = GetCharacterMovement())
                    {
                        AirJuggleFloatTimer = FMath::Max(AirJuggleFloatTimer, 0.85f);
                        EnemyMoveComp->GravityScale = 0.42f;
                    }
                }
            }
        }
    }

    // Visual knockdown pitch tilt (-75 deg while knocked down, smoothly recover to 0 deg) + directional hit torso snap
    {
        const float TargetPitch = (KnockdownRemaining > 0.f) ? -75.f : 0.f;
        const float InterpSpeed = (KnockdownRemaining > 0.f) ? 14.f : 8.f;
        const bool bKnockdownPitchChanged = !FMath::IsNearlyEqual(CurrentKnockdownPitchDeg, TargetPitch, 0.1f);
        if (bKnockdownPitchChanged)
        {
            CurrentKnockdownPitchDeg = FMath::FInterpTo(CurrentKnockdownPitchDeg, TargetPitch, DeltaSeconds, InterpSpeed);
            if (FMath::IsNearlyEqual(CurrentKnockdownPitchDeg, TargetPitch, 0.1f))
            {
                CurrentKnockdownPitchDeg = TargetPitch;
            }
        }

        if (BodyVisualMesh && bKnockdownPitchChanged)
        {
            FRotator BodyRot = BodyVisualMesh->GetRelativeRotation();
            BodyRot.Pitch = CurrentKnockdownPitchDeg;
            BodyVisualMesh->SetRelativeRotation(BodyRot);
        }

        bool bTorsoLeanChanged = false;
        if (bHasActiveHitTorsoLean)
        {
            HitTorsoLeanOffset = FMath::RInterpTo(HitTorsoLeanOffset, FRotator::ZeroRotator, DeltaSeconds, 14.f);
            if (HitTorsoLeanOffset.IsNearlyZero(0.15f))
            {
                HitTorsoLeanOffset = FRotator::ZeroRotator;
                bHasActiveHitTorsoLean = false;
            }
            bTorsoLeanChanged = true;
        }

        if ((bKnockdownPitchChanged || bTorsoLeanChanged) && GetMesh() != nullptr)
        {
            USkeletalMeshComponent* SkelMesh = GetMesh();
            if (SkelMesh->GetSkeletalMeshAsset() != nullptr)
            {
                FRotator TargetMeshRot = CachedBaseMeshRelRot + HitTorsoLeanOffset;
                TargetMeshRot.Pitch += CurrentKnockdownPitchDeg;
                SkelMesh->SetRelativeRotation(TargetMeshRot);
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

    if (BossJumpSlamCooldownRemaining > 0.f)
    {
        BossJumpSlamCooldownRemaining = FMath::Max(0.f, BossJumpSlamCooldownRemaining - DeltaSeconds);
    }

    if (!IsAlive() || IsStunned() || IsKnockedDown())
    {
        bBossChargingWindup = false;
        BossChargeWindupRemaining = 0.f;
        BossChargeActiveRemaining = 0.f;
        bBossJumpSlamActive = false;
        BossJumpSlamWindupTimer = 0.f;
    }
    else if (bBossJumpSlamActive)
    {
        BossJumpSlamWindupTimer -= DeltaSeconds;
        if (UWorld* World = GetWorld())
        {
            const float Progress = 1.f - FMath::Clamp(BossJumpSlamWindupTimer / 0.65f, 0.f, 1.f);
            const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(World->GetTimeSeconds()) * 24.f);
            const FColor OuterRingColor(235, static_cast<uint8>(FMath::Lerp(58.f, 148.f, Pulse)), 38);
            const FColor InnerGoldColor(245, 200, 72);

            // Sleek pulsing crimson-gold double ground warning ring around Boss's target impact point (290cm)
            DrawDebugCircle(
                World,
                BossJumpSlamTargetLoc,
                290.f,
                36,
                OuterRingColor,
                false,
                -1.f,
                0,
                2.0f,
                FVector(1.f, 0.f, 0.f),
                FVector(0.f, 1.f, 0.f),
                false);
            DrawDebugCircle(
                World,
                BossJumpSlamTargetLoc + FVector(0.f, 0.f, 4.f),
                FMath::Lerp(80.f, 290.f, Progress),
                32,
                InnerGoldColor,
                false,
                -1.f,
                0,
                1.2f,
                FVector(1.f, 0.f, 0.f),
                FVector(0.f, 1.f, 0.f),
                false);
        }

        if (BossJumpSlamWindupTimer <= 0.f)
        {
            bBossJumpSlamActive = false;
            BossJumpSlamWindupTimer = 0.f;

            if (UWorld* World = GetWorld())
            {
                const FVector MyLoc = GetActorLocation();
                const FVector ImpactGround(MyLoc.X, MyLoc.Y, MyLoc.Z - 75.f);
                const FColor CrimsonColor(255, 36, 28);
                const FColor GoldColor(255, 215, 45);

                // Dramatic 360-degree crimson-gold shockwave ring (radius 310cm)
                DrawDebugCircle(World, ImpactGround, 310.f, 36, CrimsonColor, false, 0.45f, 0, 6.5f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
                DrawDebugCircle(World, ImpactGround + FVector(0.f, 0.f, 8.f), 220.f, 32, GoldColor, false, 0.38f, 0, 4.5f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
                constexpr int32 ShockRayCount = 12;
                for (int32 RayIdx = 0; RayIdx < ShockRayCount; ++RayIdx)
                {
                    const float AngleRad = (static_cast<float>(RayIdx) / static_cast<float>(ShockRayCount)) * TWO_PI;
                    const FVector RayDir(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.f);
                    const FColor& RayCol = (RayIdx % 2 == 0) ? CrimsonColor : GoldColor;
                    DrawDebugLine(World, ImpactGround + RayDir * 60.f, ImpactGround + RayDir * 310.f + FVector(0.f, 0.f, 22.f), RayCol, false, 0.36f, 0, 4.0f);
                }

                if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
                {
                    if (Hero->IsAlive() && FVector::Dist2D(MyLoc, Hero->GetActorLocation()) <= 310.f)
                    {
                        Hero->ReceiveEnemyHit(2, MyLoc);
                    }
                }

                for (TActorIterator<APoyingDestructibleProp> It(World); It; ++It)
                {
                    APoyingDestructibleProp* Prop = *It;
                    if (Prop && Prop->IsIntact() && FVector::Dist2D(MyLoc, Prop->GetActorLocation()) <= 310.f)
                    {
                        Prop->TriggerDestroy(this);
                    }
                }
            }

            SetVulnerableWindow(1.20f);
        }
    }
    else if (bBossChargingWindup)
    {
        BossChargeWindupRemaining -= DeltaSeconds;
        if (UWorld* World = GetWorld())
        {
            const FVector MyLoc = GetActorLocation();
            const FVector GroundCenter(MyLoc.X, MyLoc.Y, MyLoc.Z - 75.f);
            const FVector LineStart = MyLoc + FVector(0.f, 0.f, 40.f);
            const FVector LineEnd = LineStart + BossChargeDir * 800.f;
            const FColor OuterCrimsonGold(235, 85, 45);
            const FColor InnerGold(245, 200, 72);

            DrawDebugLine(World, LineStart, LineEnd, OuterCrimsonGold, false, -1.f, 0, 2.0f);
            DrawDebugCircle(World, GroundCenter, 135.f, 32, OuterCrimsonGold, false, -1.f, 0, 2.0f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
            DrawDebugCircle(World, GroundCenter + FVector(0.f, 0.f, 3.f), 108.f, 28, InnerGold, false, -1.f, 0, 1.2f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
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
    else if (GetEnemyKind() == EPoyingEnemyKind::General
        && GetHealthRatio() <= 0.60f
        && BossJumpSlamCooldownRemaining <= 0.f
        && !bAttackTelegraphActive
        && !IsVulnerable())
    {
        if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
        {
            const FVector HeroLoc = Hero->GetActorLocation();
            if (Hero->IsAlive() && FVector::Dist2D(GetActorLocation(), HeroLoc) <= 650.f)
            {
                StartBossJumpSlam(HeroLoc);
            }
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
                            DrawDebugLine(World, Start, End, FColor(235, 175, 70), false, -1.f, 0, 1.4f);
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
                        32,
                        FColor(230, 82, 46),
                        false,
                        -1.f,
                        0,
                        2.0f,
                        FVector(1.f, 0.f, 0.f),
                        FVector(0.f, 1.f, 0.f),
                        false);
                    DrawDebugCircle(
                        World,
                        GroundCenter + FVector(0.f, 0.f, 3.f),
                        HitRangeCm * 0.88f,
                        28,
                        FColor(245, 198, 72),
                        false,
                        -1.f,
                        0,
                        1.2f,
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

    UpdateEnemyAnimation();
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

    if (GetEnemyKind() == EPoyingEnemyKind::General
        && GetHealthRatio() <= 0.60f
        && bBossNextPhase2SpecialIsJumpSlam
        && BossJumpSlamCooldownRemaining <= 0.f
        && FVector::Dist2D(GetActorLocation(), TargetLocation) <= 650.f)
    {
        StartBossJumpSlam(TargetLocation);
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
    bBossNextPhase2SpecialIsJumpSlam = true;
}

void APoyingEnemyCharacter::StartBossJumpSlam(const FVector& TargetLocation)
{
    if (!IsAlive() || IsStunned() || IsKnockedDown() || IsBossCharging())
    {
        return;
    }

    bAttackTelegraphActive = false;
    FallbackTelegraphRemaining = 0.f;

    const FVector StartLoc = GetActorLocation();
    FVector DirToHero = (TargetLocation - StartLoc).GetSafeNormal2D();
    if (DirToHero.IsNearlyZero())
    {
        DirToHero = GetActorForwardVector().GetSafeNormal2D();
    }
    SetActorRotation(FRotator(0.f, DirToHero.Rotation().Yaw, 0.f));

    const float LeapAdvanceCm = FMath::Min(185.f, FVector::Dist2D(StartLoc, TargetLocation));
    BossJumpSlamTargetLoc = FVector(
        StartLoc.X + DirToHero.X * LeapAdvanceCm,
        StartLoc.Y + DirToHero.Y * LeapAdvanceCm,
        StartLoc.Z - 75.f);

    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        if (SkelMesh->GetSkeletalMeshAsset() != nullptr && SkelMesh->GetAnimationMode() == EAnimationMode::AnimationSingleNode && AttackAnim)
        {
            SkelMesh->PlayAnimation(AttackAnim, false);
            ActiveEnemyAnim = AttackAnim;
        }
        else if (EnemyData && EnemyData->PrimaryAttackMontage)
        {
            PlayMontageSafe(EnemyData->PrimaryAttackMontage);
        }
    }

    LaunchCharacter(DirToHero * 280.f + FVector(0.f, 0.f, 380.f), true, true);

    bBossJumpSlamActive = true;
    BossJumpSlamWindupTimer = 0.65f;
    BossJumpSlamCooldownRemaining = BossJumpSlamCooldown;
    bBossNextPhase2SpecialIsJumpSlam = false;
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
        bBossJumpSlamActive = false;
        BossJumpSlamWindupTimer = 0.f;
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

    if (Request.HitStopSec > 0.f)
    {
        EnemyHitStopRemaining = FMath::Max(EnemyHitStopRemaining, Request.HitStopSec);
        EnemyMicroShakeElapsed = 0.f;
        EnemyMicroShakeAmpCm = FMath::Max(0.f, Request.MicroShakeCm);
        EnemyMicroShakeDir = !Request.SlashTangentDir.IsNearlyZero()
            ? Request.SlashTangentDir.GetSafeNormal()
            : GetActorRightVector();

        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            SkelMesh->GlobalAnimRateScale = 0.02f;

            const FVector LocalSlashDir = GetActorTransform().InverseTransformVectorNoScale(EnemyMicroShakeDir).GetSafeNormal();
            const float SnapDeg = FMath::Clamp(Request.TorsoSnapDeg, 0.f, 45.f);
            HitTorsoLeanOffset = FRotator(
                -LocalSlashDir.X * SnapDeg * 0.75f,
                0.f,
                LocalSlashDir.Y * SnapDeg);
            bHasActiveHitTorsoLean = !HitTorsoLeanOffset.IsNearlyZero(0.05f);
            if (bHasActiveHitTorsoLean && SkelMesh->GetSkeletalMeshAsset() != nullptr)
            {
                FRotator SnapRot = CachedBaseMeshRelRot + HitTorsoLeanOffset;
                SnapRot.Pitch += CurrentKnockdownPitchDeg;
                SkelMesh->SetRelativeRotation(SnapRot);
            }
        }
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
            if (Request.bDelayLaunch && EnemyHitStopRemaining > 0.f)
            {
                PendingLaunchVelocity = LaunchVel;
                bHasPendingDelayedLaunch = true;
            }
            else
            {
                bHasPendingDelayedLaunch = false;
                PendingLaunchVelocity = FVector::ZeroVector;
                LaunchCharacter(LaunchVel, true, LaunchVel.Z > 1.f);
            }
        }

        if (UCharacterMovementComponent* EnemyMoveComp = GetCharacterMovement())
        {
            const bool bAlreadyFalling = EnemyMoveComp->IsFalling();
            if (!Result.bKilled && (Request.LaunchVerticalSpeedCm >= 340.f || bAlreadyFalling))
            {
                AirJuggleFloatTimer = 0.85f;
                EnemyMoveComp->GravityScale = 0.42f;
            }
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
        HandleEnemyDeath();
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
    bBossJumpSlamActive = false;
    BossJumpSlamWindupTimer = 0.f;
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

bool APoyingEnemyCharacter::IsExecutable() const
{
    if (!IsAlive())
    {
        return false;
    }

    const bool bBrokenState = IsStunned() || IsKnockedDown() || (MaxPoise > 0.f && CurrentPoise <= 0.f);
    if (!bBrokenState)
    {
        return false;
    }

    const EPoyingEnemyKind Kind = GetEnemyKind();
    return Kind == EPoyingEnemyKind::General
        || Kind == EPoyingEnemyKind::Captain
        || Kind == EPoyingEnemyKind::Shield
        || GetHealthRatio() <= 0.35f;
}

void APoyingEnemyCharacter::ReceiveExecutionFinisher(AActor* Attacker, int32 ExecutionDamage, const FVector& LaunchImpulse)
{
    (void)Attacker;
    if (!IsAlive())
    {
        return;
    }

    // Bypass frontal shield block and super-armor completely
    bAttackTelegraphActive = false;
    FallbackTelegraphRemaining = 0.f;
    bBossChargingWindup = false;
    BossChargeWindupRemaining = 0.f;
    BossChargeActiveRemaining = 0.f;
    bBossJumpSlamActive = false;
    BossJumpSlamWindupTimer = 0.f;
    TimeSinceLastHit = 0.f;

    UWorld* World = GetWorld();
    if (World)
    {
        if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
        {
            Crowd->ReleaseAttackToken(this);
        }
    }

    TriggerHitFlash(0.28f);

    const int32 FinalDamage = FMath::Max(1, ExecutionDamage);
    CurrentHP = FMath::Max(0, CurrentHP - FinalDamage);
    const bool bKilled = (CurrentHP <= 0);

    if (!bKilled)
    {
        StunRemaining = FMath::Max(StunRemaining, 1.35f);
        KnockdownRemaining = FMath::Max(KnockdownRemaining, 1.25f);
        VulnerableRemaining = FMath::Max(VulnerableRemaining, 1.5f);
        GuardBrokenRemaining = FMath::Max(GuardBrokenRemaining, 2.0f);
    }

    if (!LaunchImpulse.IsNearlyZero())
    {
        LaunchCharacter(LaunchImpulse, true, LaunchImpulse.Z > 1.0);
    }

    if (EnemyData)
    {
        if (EnemyData->HeavyKnockbackMontage)
        {
            PlayMontageSafe(EnemyData->HeavyKnockbackMontage);
        }
        else if (EnemyData->GuardBreakMontage)
        {
            PlayMontageSafe(EnemyData->GuardBreakMontage);
        }
    }

    // Vivid golden-red execution burst & callout
    if (World)
    {
        const FVector Loc = GetActorLocation();
        const FVector BurstCenter = Loc + FVector(0.f, 0.f, 60.f);
        const FColor CrimsonColor(255, 38, 28);
        const FColor GoldColor(255, 215, 45);

        constexpr int32 RayCount = 14;
        for (int32 Idx = 0; Idx < RayCount; ++Idx)
        {
            const float AngleRad = (static_cast<float>(Idx) / static_cast<float>(RayCount)) * TWO_PI;
            const float PitchRad = FMath::Sin(AngleRad * 2.f) * 0.45f;
            const FVector RayDir(
                FMath::Cos(AngleRad) * FMath::Cos(PitchRad),
                FMath::Sin(AngleRad) * FMath::Cos(PitchRad),
                FMath::Sin(PitchRad));
            const float RayLen = (Idx % 2 == 0) ? 185.f : 135.f;
            const FColor& RayColor = (Idx % 2 == 0) ? GoldColor : CrimsonColor;
            DrawDebugLine(World, BurstCenter, BurstCenter + RayDir * RayLen, RayColor, false, 0.48f, 0, 4.0f);
        }

        const FVector GroundCenter(Loc.X, Loc.Y, Loc.Z - 72.0);
        DrawDebugCircle(World, GroundCenter, 130.f, 28, CrimsonColor, false, 0.50f, 0, 5.0f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
        DrawDebugCircle(World, GroundCenter + FVector(0.f, 0.f, 8.f), 195.f, 28, GoldColor, false, 0.45f, 0, 3.5f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
        DrawDebugSphere(World, BurstCenter, 42.f, 12, GoldColor, false, 0.30f, 0, 2.5f);

        const FString CalloutText = FString::Printf(TEXT("无双处决! -%d"), FinalDamage);
        DrawDebugString(World, Loc + FVector(0.f, 0.f, 165.f), CalloutText, nullptr, GoldColor, 1.35f, true, 2.0f);
    }

    if (bKilled)
    {
        HandleEnemyDeath();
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
        MoveComp->MaxWalkSpeed = FMath::Max(MoveComp->MaxWalkSpeed * 1.35f, 360.f);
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

void APoyingEnemyCharacter::UpdateEnemyAnimation()
{
    USkeletalMeshComponent* SkelMesh = GetMesh();
    if (!SkelMesh || SkelMesh->GetSkeletalMeshAsset() == nullptr || SkelMesh->GetAnimationMode() != EAnimationMode::AnimationSingleNode)
    {
        return;
    }

    UAnimSequence* TargetAnim = nullptr;
    bool bLoop = true;
    float TargetPlayRate = 1.f;

    if (IsStunned() || IsKnockedDown())
    {
        bLoop = false;
        TargetAnim = HitAnim ? HitAnim.Get() : IdleAnim.Get();
    }
    else if (IsAttackTelegraphActive() || IsBossCharging())
    {
        bLoop = false;
        TargetAnim = AttackAnim ? AttackAnim.Get() : IdleAnim.Get();
    }
    else
    {
        const float Speed2D = static_cast<float>(GetVelocity().Size2D());
        if (Speed2D < 25.f)
        {
            bLoop = true;
            TargetAnim = IdleAnim ? IdleAnim.Get() : (WalkAnim ? WalkAnim.Get() : RunAnim.Get());
        }
        else if (bIsRouting || Speed2D >= 310.f)
        {
            bLoop = true;
            TargetAnim = RunAnim ? RunAnim.Get() : (WalkAnim ? WalkAnim.Get() : IdleAnim.Get());
        }
        else
        {
            bLoop = true;
            TargetAnim = WalkAnim ? WalkAnim.Get() : (RunAnim ? RunAnim.Get() : IdleAnim.Get());
            TargetPlayRate = FMath::Clamp(Speed2D / 180.f, 0.75f, 1.35f);
        }
    }

    if (TargetAnim)
    {
        if (TargetAnim != ActiveEnemyAnim.Get())
        {
            SkelMesh->PlayAnimation(TargetAnim, bLoop);
            ActiveEnemyAnim = TargetAnim;
        }
        SkelMesh->SetPlayRate(TargetPlayRate);
    }
}

void APoyingEnemyCharacter::ActivateFromPool(const FVector& Location, const FRotator& Rotation)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PoolReturnTimerHandle);
    }

    SetLifeSpan(0.f);
    bDormantInPool = false;

    CurrentHP = MaxHP;
    CurrentPoise = MaxPoise;
    GuardBrokenRemaining = 0.f;
    VulnerableRemaining = 0.f;
    StunRemaining = 0.f;
    KnockdownRemaining = 0.f;
    bIsRouting = false;
    bAttackTelegraphActive = false;
    FallbackTelegraphRemaining = 0.f;
    bBossChargingWindup = false;
    BossChargeWindupRemaining = 0.f;
    BossChargeActiveRemaining = 0.f;
    bBossChargeHitHero = false;
    bBossJumpSlamActive = false;
    BossJumpSlamWindupTimer = 0.f;
    BossJumpSlamCooldownRemaining = 0.f;
    bBossNextPhase2SpecialIsJumpSlam = true;
    TimeSinceLastHit = 0.f;
    AirJuggleFloatTimer = 0.f;
    bChainKnockedThisFlight = false;
    CustomTimeDilation = 1.f;
    ActiveEnemyAnim.Reset();
    EnemyHitStopRemaining = 0.f;
    EnemyMicroShakeElapsed = 0.f;
    EnemyMicroShakeAmpCm = 0.f;
    EnemyMicroShakeDir = FVector::RightVector;
    bHasPendingDelayedLaunch = false;
    PendingLaunchVelocity = FVector::ZeroVector;
    HitTorsoLeanOffset = FRotator::ZeroRotator;
    bHasActiveHitTorsoLean = false;
    CurrentKnockdownPitchDeg = 0.f;

    if (BodyVisualMesh)
    {
        FRotator BodyRot = BodyVisualMesh->GetRelativeRotation();
        BodyRot.Pitch = 0.f;
        BodyVisualMesh->SetRelativeRotation(BodyRot);
    }
    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        SkelMesh->GlobalAnimRateScale = 1.0f;
        SkelMesh->SetRelativeLocation(CachedBaseMeshRelLoc);
        SkelMesh->SetRelativeRotation(CachedBaseMeshRelRot);
        if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
        {
            AnimInst->Montage_Stop(0.f);
        }
    }

    SetActorHiddenInGame(false);
    SetActorEnableCollision(true);
    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    }
    SetActorTickEnabled(true);

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->StopMovementImmediately();
        MoveComp->GravityScale = 1.f;
        MoveComp->SetMovementMode(MOVE_Walking);

        if (EnemyData)
        {
            float BaseSpeed = EnemyData->MoveSpeedCm;
            const EPoyingEnemyKind Kind = EnemyData->EnemyKind;
            if ((Kind == EPoyingEnemyKind::Infantry || Kind == EPoyingEnemyKind::Shield || Kind == EPoyingEnemyKind::Archer) && BaseSpeed > 310.f)
            {
                BaseSpeed = (Kind == EPoyingEnemyKind::Shield) ? 240.f : ((Kind == EPoyingEnemyKind::Archer) ? 250.f : 260.f);
            }
            MoveComp->MaxWalkSpeed = BaseSpeed;
        }
        else
        {
            MoveComp->MaxWalkSpeed = 255.f;
        }
    }

    SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);

    if (!GetController())
    {
        SpawnDefaultController();
    }

    if (UWorld* World = GetWorld())
    {
        if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
        {
            Crowd->RegisterEnemy(this);
        }
    }

    UpdateEnemyAnimation();
}

void APoyingEnemyCharacter::DeactivateToPool()
{
    if (bDormantInPool)
    {
        return;
    }

    bDormantInPool = true;
    SetLifeSpan(0.f);

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PoolReturnTimerHandle);
        if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
        {
            Crowd->ReleaseAttackToken(this);
            Crowd->UnregisterEnemy(this);
        }
    }

    OnEnemyDefeated.Clear();

    bAttackTelegraphActive = false;
    FallbackTelegraphRemaining = 0.f;
    bBossChargingWindup = false;
    BossChargeWindupRemaining = 0.f;
    BossChargeActiveRemaining = 0.f;
    bBossJumpSlamActive = false;
    BossJumpSlamWindupTimer = 0.f;
    AirJuggleFloatTimer = 0.f;
    bIsRouting = false;
    CustomTimeDilation = 1.f;
    EnemyHitStopRemaining = 0.f;
    EnemyMicroShakeElapsed = 0.f;
    EnemyMicroShakeAmpCm = 0.f;
    EnemyMicroShakeDir = FVector::RightVector;
    bHasPendingDelayedLaunch = false;
    PendingLaunchVelocity = FVector::ZeroVector;
    HitTorsoLeanOffset = FRotator::ZeroRotator;
    bHasActiveHitTorsoLean = false;
    CurrentKnockdownPitchDeg = 0.f;

    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        SkelMesh->GlobalAnimRateScale = 1.0f;
        SkelMesh->SetRelativeLocation(CachedBaseMeshRelLoc);
        SkelMesh->SetRelativeRotation(CachedBaseMeshRelRot);
        if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
        {
            AnimInst->Montage_Stop(0.f);
        }
    }

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->StopMovementImmediately();
        MoveComp->DisableMovement();
        MoveComp->GravityScale = 1.f;
    }

    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    SetActorTickEnabled(false);
    SetActorLocation(FVector(0.f, 0.f, -50000.f), false, nullptr, ETeleportType::TeleportPhysics);
}

void APoyingEnemyCharacter::HandleEnemyDeath()
{
    AirJuggleFloatTimer = 0.f;
    bAttackTelegraphActive = false;
    FallbackTelegraphRemaining = 0.f;
    bBossChargingWindup = false;
    BossChargeWindupRemaining = 0.f;
    BossChargeActiveRemaining = 0.f;
    bBossJumpSlamActive = false;
    BossJumpSlamWindupTimer = 0.f;

    if (UCharacterMovementComponent* EnemyMoveComp = GetCharacterMovement())
    {
        EnemyMoveComp->GravityScale = 1.0f;
    }
    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }

    if (UWorld* World = GetWorld())
    {
        if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
        {
            Crowd->ReleaseAttackToken(this);
        }
    }

    TrySpawnDeathLoot(this);
    OnEnemyDefeated.Broadcast(this);

    if (bManagedByPool)
    {
        // Clear LifeSpan (in case an OnEnemyDefeated listener set one) so UE never destroys a pooled actor.
        SetLifeSpan(0.f);
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(PoolReturnTimerHandle);
            World->GetTimerManager().SetTimer(
                PoolReturnTimerHandle,
                this,
                &APoyingEnemyCharacter::HandlePoolReturnTimerExpired,
                2.2f,
                false);
        }
    }
}

void APoyingEnemyCharacter::HandlePoolReturnTimerExpired()
{
    if (!bManagedByPool || bDormantInPool)
    {
        return;
    }

    if (UWorld* World = GetWorld())
    {
        if (UPoyingPoolSubsystem* Pool = World->GetSubsystem<UPoyingPoolSubsystem>())
        {
            Pool->ReturnPooledEnemy(this);
            return;
        }
    }

    DeactivateToPool();
}
