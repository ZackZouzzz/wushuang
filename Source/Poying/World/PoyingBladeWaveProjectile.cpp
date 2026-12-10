#include "World/PoyingBladeWaveProjectile.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "World/PoyingDestructibleProp.h"
#include "World/PoyingProjectile.h"

APoyingBladeWaveProjectile::APoyingBladeWaveProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    WaveRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WaveRoot"));
    SetRootComponent(WaveRoot);

    CrescentCoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrescentCoreMesh"));
    CrescentCoreMesh->SetupAttachment(WaveRoot);
    CrescentCoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CrescentCoreMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    CrescentCoreMesh->SetGenerateOverlapEvents(false);
    CrescentCoreMesh->SetCastShadow(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderFinder.Succeeded())
    {
        CylinderMeshAsset = CylinderFinder.Object;
        CrescentCoreMesh->SetStaticMesh(CylinderMeshAsset);
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (BaseMatFinder.Succeeded())
    {
        WaveMaterialAsset = BaseMatFinder.Object;
    }

    CrescentCoreMesh->SetRelativeLocation(FVector(12.f, 0.f, 0.f));
    CrescentCoreMesh->SetRelativeRotation(FRotator::ZeroRotator);
    CrescentCoreMesh->SetRelativeScale3D(FVector(0.85f, 2.4f, 0.03f));
    CrescentCoreMesh->SetVisibility(false, true);

    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
}

void APoyingBladeWaveProjectile::BeginPlay()
{
    Super::BeginPlay();
    InitializeWaveVisuals();
}

void APoyingBladeWaveProjectile::InitializeWaveVisuals()
{
    if (!CylinderMeshAsset)
    {
        CylinderMeshAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    }
    if (!WaveMaterialAsset)
    {
        WaveMaterialAsset = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    }

    if (CrescentCoreMesh)
    {
        if (CylinderMeshAsset)
        {
            CrescentCoreMesh->SetStaticMesh(CylinderMeshAsset);
        }
        CrescentCoreMesh->SetRelativeLocation(FVector(12.f, 0.f, 0.f));
        CrescentCoreMesh->SetRelativeRotation(FRotator::ZeroRotator);
        CrescentCoreMesh->SetRelativeScale3D(FVector(0.85f, 2.4f, 0.03f));

        if (WaveMaterialAsset && !CrescentCoreMID)
        {
            CrescentCoreMID = UMaterialInstanceDynamic::Create(WaveMaterialAsset, this);
        }
        if (CrescentCoreMID)
        {
            CrescentCoreMesh->SetMaterial(0, CrescentCoreMID);
        }
    }
}

void APoyingBladeWaveProjectile::ApplyTierVisuals()
{
    InitializeWaveVisuals();

    FLinearColor CoreTint(0.28f, 1.65f, 2.10f, 0.82f);
    if (WaveAuraTier >= 4)
    {
        // Royal violet-gold lightning dragon crescent
        CoreTint = FLinearColor(1.45f, 0.32f, 2.35f, 0.88f);
    }
    else if (WaveAuraTier == 3 || bWaveIsExBurst)
    {
        // Blazing crimson-gold flame crescent
        CoreTint = FLinearColor(2.35f, 0.38f, 0.12f, 0.88f);
    }
    else
    {
        // Radiant cyan-gold wind arc
        CoreTint = FLinearColor(0.28f, 1.65f, 2.10f, 0.82f);
    }

    if (CrescentCoreMID)
    {
        CrescentCoreMID->SetVectorParameterValue(TEXT("Color"), CoreTint);
        CrescentCoreMID->SetVectorParameterValue(TEXT("BaseColor"), CoreTint);
        CrescentCoreMID->SetVectorParameterValue(TEXT("EmissiveColor"), CoreTint);
        CrescentCoreMID->SetScalarParameterValue(TEXT("Metallic"), 0.18f);
        CrescentCoreMID->SetScalarParameterValue(TEXT("Roughness"), 0.06f);
        CrescentCoreMID->SetScalarParameterValue(TEXT("Opacity"), CoreTint.A);
    }

    if (CrescentCoreMesh)
    {
        const float WidthScale = bWaveIsExBurst ? 2.55f : 2.4f;
        CrescentCoreMesh->SetRelativeScale3D(FVector(0.85f, WidthScale, 0.03f));
    }
}

void APoyingBladeWaveProjectile::ActivateWave(
    AActor* InInstigator,
    const FVector& StartLoc,
    const FVector& ForwardDir,
    float MaxRangeCm,
    int32 BaseDamage,
    int32 AuraTier,
    bool bIsExBurst)
{
    WaveInstigator = InInstigator;

    FVector SafeDir = ForwardDir.GetSafeNormal();
    if (SafeDir.IsNearlyZero() && InInstigator)
    {
        SafeDir = InInstigator->GetActorForwardVector().GetSafeNormal();
    }
    if (SafeDir.IsNearlyZero())
    {
        SafeDir = FVector::ForwardVector;
    }
    WaveDir = SafeDir;

    WaveMaxRangeCm = (MaxRangeCm > 50.f) ? MaxRangeCm : DefaultMaxRangeCm;
    TraveledDistanceCm = 0.f;
    WaveBaseDamage = FMath::Max(1, BaseDamage);
    WaveAuraTier = AuraTier;
    bWaveIsExBurst = bIsExBurst;

    HitActorsThisFlight.Reset();
    CachedSweepHits.Reset();

    FRotator WaveRot = WaveDir.Rotation();
    WaveRot.Roll = bWaveIsExBurst ? 0.f : 10.f;
    SetActorLocationAndRotation(StartLoc, WaveRot, false);

    ApplyTierVisuals();

    bWaveActive = true;
    SetActorHiddenInGame(false);
    if (CrescentCoreMesh)
    {
        CrescentCoreMesh->SetVisibility(true, true);
    }
    SetActorEnableCollision(false);
    SetActorTickEnabled(true);
}

void APoyingBladeWaveProjectile::DeactivateWave()
{
    bWaveActive = false;
    TraveledDistanceCm = 0.f;
    HitActorsThisFlight.Reset();
    CachedSweepHits.Reset();
    WaveInstigator.Reset();

    if (CrescentCoreMesh)
    {
        CrescentCoreMesh->SetVisibility(false, true);
    }
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    SetActorTickEnabled(false);
}

bool APoyingBladeWaveProjectile::HasClearLineToTarget(UWorld* World, const FVector& WaveCenter, const AActor* TargetActor) const
{
    if (!World || !TargetActor)
    {
        return false;
    }

    FHitResult WallHit;
    FCollisionQueryParams LosParams(SCENE_QUERY_STAT(PoyingBladeWaveWingLOS), false, this);
    LosParams.AddIgnoredActor(TargetActor);
    if (WaveInstigator.IsValid())
    {
        LosParams.AddIgnoredActor(WaveInstigator.Get());
    }

    const FVector TargetChest = TargetActor->GetActorLocation() + FVector(0.f, 0.f, 45.f);
    const FVector TraceStart(WaveCenter.X, WaveCenter.Y, FMath::Max(WaveCenter.Z, TargetChest.Z));
    return !World->LineTraceSingleByChannel(WallHit, TraceStart, TargetChest, ECC_WorldStatic, LosParams);
}

void APoyingBladeWaveProjectile::DrawCrescentRibbon(UWorld* World, const FVector& CenterLoc) const
{
    if (!World)
    {
        return;
    }

    FColor CoreColor(145, 248, 255);
    FColor OuterGlowColor(255, 220, 125);
    FColor TrailingColor(95, 215, 245);

    if (WaveAuraTier >= 4)
    {
        // Royal violet-gold lightning dragon crescent
        CoreColor = FColor(255, 228, 128);
        OuterGlowColor = FColor(188, 78, 255);
        TrailingColor = FColor(225, 135, 255);
    }
    else if (WaveAuraTier == 3 || bWaveIsExBurst)
    {
        // Blazing crimson-gold flame crescent
        CoreColor = FColor(255, 218, 108);
        OuterGlowColor = FColor(255, 58, 28);
        TrailingColor = FColor(235, 92, 32);
    }

    constexpr int32 NumSegments = 8;
    FVector LeadPts[NumSegments + 1];
    FVector GlowPts[NumSegments + 1];
    FVector TrailPts[NumSegments + 1];

    const FVector Fwd = GetActorForwardVector();
    const FVector Right = GetActorRightVector();
    const FVector Up = GetActorUpVector();

    const float HalfArcAngleRad = FMath::DegreesToRadians(68.f);
    const float CosEdge = FMath::Cos(HalfArcAngleRad);
    const float ArcBowForwardCm = 68.f;
    const float ArcHalfSpanCm = bWaveIsExBurst ? 165.f : 148.f;
    const float MidCrescentDepthCm = bWaveIsExBurst ? 40.f : 32.f;

    for (int32 Idx = 0; Idx <= NumSegments; ++Idx)
    {
        const float NormT = -1.f + 2.f * (static_cast<float>(Idx) / static_cast<float>(NumSegments));
        const float Theta = NormT * HalfArcAngleRad;
        const float ForwardBow = (FMath::Cos(Theta) - CosEdge) * ArcBowForwardCm;
        const float LateralOffset = FMath::Sin(Theta) * ArcHalfSpanCm;
        const float Taper = FMath::Max(0.f, 1.f - NormT * NormT);

        LeadPts[Idx] = CenterLoc + Fwd * (ForwardBow + 18.f) + Right * LateralOffset;
        GlowPts[Idx] = LeadPts[Idx] + Fwd * (5.f + 4.f * Taper);
        TrailPts[Idx] = LeadPts[Idx] - Fwd * (MidCrescentDepthCm * Taper);
    }

    constexpr float RibbonLifetimeSec = 0.035f;
    for (int32 Seg = 0; Seg < NumSegments; ++Seg)
    {
        DrawDebugLine(World, LeadPts[Seg], LeadPts[Seg + 1], CoreColor, false, RibbonLifetimeSec, 0, 2.4f);
        DrawDebugLine(World, GlowPts[Seg], GlowPts[Seg + 1], OuterGlowColor, false, RibbonLifetimeSec, 0, 1.4f);
        DrawDebugLine(World, TrailPts[Seg], TrailPts[Seg + 1], TrailingColor, false, RibbonLifetimeSec, 0, 1.4f);
    }

    // Dragon lightning crackle filaments along Tier 4+ crescent
    if (WaveAuraTier >= 4)
    {
        for (int32 BoltIdx = 1; BoltIdx < NumSegments; BoltIdx += 2)
        {
            const float FlipSign = ((BoltIdx & 2) != 0) ? 1.f : -1.f;
            const FVector MidBolt = (LeadPts[BoltIdx] + TrailPts[BoltIdx + 1]) * 0.5f + Up * (7.f * FlipSign);
            DrawDebugLine(World, LeadPts[BoltIdx], MidBolt, FColor(255, 236, 150), false, RibbonLifetimeSec, 0, 1.4f);
            DrawDebugLine(World, MidBolt, TrailPts[BoltIdx + 1], OuterGlowColor, false, RibbonLifetimeSec, 0, 1.4f);
        }
    }
}

void APoyingBladeWaveProjectile::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (!bWaveActive || DeltaSeconds <= 0.f)
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const float RemainingRangeCm = FMath::Max(0.f, WaveMaxRangeCm - TraveledDistanceCm);
    const float DesiredStepCm = WaveSpeedCm * DeltaSeconds;
    const float ActualStepCm = FMath::Min(DesiredStepCm, RemainingRangeCm);

    const FVector StartLoc = GetActorLocation();
    FVector EndLoc = StartLoc + WaveDir * ActualStepCm;

    // 1. World static geometry line trace check
    FHitResult StaticHit;
    FCollisionQueryParams WallParams(SCENE_QUERY_STAT(PoyingBladeWaveWorldStatic), false, this);
    if (WaveInstigator.IsValid())
    {
        WallParams.AddIgnoredActor(WaveInstigator.Get());
    }
    const bool bHitWorldStatic = World->LineTraceSingleByChannel(StaticHit, StartLoc, EndLoc, ECC_WorldStatic, WallParams);
    if (bHitWorldStatic)
    {
        EndLoc = StaticHit.ImpactPoint;
    }

    // 2. Piercing crescent sweep against enemies, destructible props, and enemy projectiles
    CachedSweepHits.Reset();
    FCollisionQueryParams SweepParams(SCENE_QUERY_STAT(PoyingBladeWaveSweep), false, this);
    AActor* InstigatorPtr = WaveInstigator.Get();
    if (InstigatorPtr)
    {
        SweepParams.AddIgnoredActor(InstigatorPtr);
    }

    const FVector SweepStart = StartLoc - WaveDir * 8.f;
    const FCollisionShape CrescentBox = FCollisionShape::MakeBox(FVector(72.f, SweepWidthCm, 85.f));
    World->SweepMultiByChannel(
        CachedSweepHits,
        SweepStart,
        EndLoc,
        GetActorQuat(),
        ECC_GameTraceChannel1, // WeaponTrace: overlapped by enemies, destructible props, and arrows
        CrescentBox,
        SweepParams);

    AActor* EffectiveAttacker = InstigatorPtr ? InstigatorPtr : static_cast<AActor*>(this);
    FVector KnockDir2D = WaveDir.GetSafeNormal2D();
    if (KnockDir2D.IsNearlyZero())
    {
        KnockDir2D = GetActorForwardVector().GetSafeNormal2D();
    }

    for (const FHitResult& Hit : CachedSweepHits)
    {
        AActor* HitActor = Hit.GetActor();
        if (!HitActor || HitActor == this || HitActor == InstigatorPtr)
        {
            continue;
        }

        const TWeakObjectPtr<AActor> WeakHitActor(HitActor);
        if (HitActorsThisFlight.Contains(WeakHitActor))
        {
            continue;
        }

        if (APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(HitActor))
        {
            if (!Enemy->IsAlive() || !HasClearLineToTarget(World, EndLoc, Enemy))
            {
                continue;
            }

            HitActorsThisFlight.Add(WeakHitActor);

            FPoyingHitRequest HitReq{};
            HitReq.Attacker = EffectiveAttacker;
            HitReq.HitLocation = Enemy->GetActorLocation();
            HitReq.KnockbackDir = KnockDir2D;
            HitReq.Damage = WaveBaseDamage;
            HitReq.KnockbackSpeedCm = 520.f;
            HitReq.LaunchVerticalSpeedCm = 140.f;
            HitReq.bBreaksFrontalShield = bWaveIsExBurst;
            HitReq.bHeavyImpact = bWaveIsExBurst || (WaveAuraTier >= 3);
            HitReq.bIgnoreBossPoise = bWaveIsExBurst;
            HitReq.bSurgePowered = false;
            HitReq.PoiseDamage = 28.f;

            Enemy->ReceiveBladeHit(HitReq);

            const FVector SparkCenter = Enemy->GetActorLocation() + FVector(0.f, 0.f, 45.f);
            const FVector RightVec = GetActorRightVector();
            const FColor SparkColor = (WaveAuraTier >= 4) ? FColor(235, 155, 255) : ((WaveAuraTier == 3 || bWaveIsExBurst) ? FColor(255, 165, 65) : FColor(165, 248, 255));
            DrawDebugLine(World, SparkCenter - RightVec * 38.f - FVector(0.f, 0.f, 14.f), SparkCenter + RightVec * 38.f + FVector(0.f, 0.f, 14.f), SparkColor, false, 0.08f, 0, 2.0f);
        }
        else if (APoyingDestructibleProp* Prop = Cast<APoyingDestructibleProp>(HitActor))
        {
            if (!Prop->IsIntact() || !HasClearLineToTarget(World, EndLoc, Prop))
            {
                continue;
            }

            HitActorsThisFlight.Add(WeakHitActor);
            Prop->TriggerDestroy(EffectiveAttacker);
        }
        else if (APoyingProjectile* EnemyArrow = Cast<APoyingProjectile>(HitActor))
        {
            if (EnemyArrow->IsActiveProjectile())
            {
                HitActorsThisFlight.Add(WeakHitActor);
                EnemyArrow->DeflectByBlade();
            }
        }
    }

    // 3. Advance location, taper core disc smoothly near max range, and draw curved crescent ribbon
    SetActorLocation(EndLoc, false);
    TraveledDistanceCm += FVector::Dist(StartLoc, EndLoc);

    if (CrescentCoreMesh && WaveMaxRangeCm > KINDA_SMALL_NUMBER)
    {
        const float Progress = FMath::Clamp(TraveledDistanceCm / WaveMaxRangeCm, 0.f, 1.f);
        if (Progress > 0.80f)
        {
            const float FadeScale = FMath::Clamp(1.f - ((Progress - 0.80f) / 0.20f), 0.15f, 1.f);
            const float BaseWidthScale = bWaveIsExBurst ? 2.55f : 2.4f;
            CrescentCoreMesh->SetRelativeScale3D(FVector(0.85f * FadeScale, BaseWidthScale * FadeScale, 0.03f));
        }
    }

    DrawCrescentRibbon(World, EndLoc);

    if (bHitWorldStatic || TraveledDistanceCm >= (WaveMaxRangeCm - KINDA_SMALL_NUMBER))
    {
        DeactivateWave();
    }
}
