#include "Combat/PoyingSlashArcActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
    constexpr const TCHAR* DefaultSlashArcMatPath = TEXT("/Game/Poying/VFX/Materials/M_Poying_SlashArc_Master.M_Poying_SlashArc_Master");
    constexpr const TCHAR* DefaultShockwaveMatPath = TEXT("/Game/Poying/VFX/Materials/M_Poying_Shockwave_Master.M_Poying_Shockwave_Master");
    constexpr const TCHAR* EngineFallbackMatPath = TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial");

    static const FName ParamArcSweepHead(TEXT("ArcSweepHeadParam"));
    static const FName ParamArcSweepTail(TEXT("ArcSweepTailParam"));
    static const FName ParamDissolveProgress(TEXT("DissolveProgressParam"));
    static const FName ParamOpacity(TEXT("OpacityParam"));
    static const FName ParamBodyColor(TEXT("BodyColorParam"));
    static const FName ParamEdgeColor(TEXT("EdgeColorParam"));
    static const FName ParamHighlightColor(TEXT("HighlightColorParam"));
    static const FName ParamEmissiveIntensity(TEXT("EmissiveIntensityParam"));
    static const FName ParamEnableBody(TEXT("EnableBodyLayer"));
    static const FName ParamEnableEdge(TEXT("EnableEdgeLayer"));
    static const FName ParamEnableHighlight(TEXT("EnableHighlightLayer"));
    static const FName ParamEnableNoise(TEXT("EnableNoiseLayer"));

    static const FName ParamProgress(TEXT("ProgressParam"));
    static const FName ParamRingColor(TEXT("RingColorParam"));
}

APoyingSlashArcActor::APoyingSlashArcActor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    SlashMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SlashMesh"));
    SlashMesh->SetupAttachment(SceneRoot);
    SlashMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SlashMesh->SetGenerateOverlapEvents(false);
    SlashMesh->SetCastShadow(false);
    SlashMesh->bCastDynamicShadow = false;
    SlashMesh->bReceivesDecals = false;
    SlashMesh->bUseAsyncCooking = false;

    SetActorEnableCollision(false);
    SetActorHiddenInGame(true);
}

void APoyingSlashArcActor::EnsureDynamicMaterial(UMaterialInterface* RequestedMaster, const TCHAR* DefaultAssetPath)
{
    UMaterialInterface* TargetBase = RequestedMaster;
    if (!TargetBase && DefaultAssetPath)
    {
        TargetBase = LoadObject<UMaterialInterface>(nullptr, DefaultAssetPath);
    }
    if (!TargetBase)
    {
        TargetBase = LoadObject<UMaterialInterface>(nullptr, EngineFallbackMatPath);
    }

    if (!TargetBase)
    {
        return;
    }

    if (!DynamicMaterial || CachedBaseMaterial.Get() != TargetBase)
    {
        CachedBaseMaterial = TargetBase;
        DynamicMaterial = UMaterialInstanceDynamic::Create(TargetBase, this);
    }

    if (SlashMesh && DynamicMaterial)
    {
        SlashMesh->SetMaterial(0, DynamicMaterial);
    }
}

void APoyingSlashArcActor::ActivateSlashArc(
    AActor* InOwner,
    const FTransform& SpawnTransform,
    const FPoyingSlashArcSpec& Spec,
    const FPoyingVfxDebugOverrides& DebugOverrides,
    UMaterialInterface* MasterMaterial)
{
    ActiveSpec = Spec;
    ActiveOverrides = DebugOverrides;

    if (ActiveOverrides.bOverrideEnabled)
    {
        ActiveSpec.RadiusCm = FMath::Clamp(ActiveSpec.RadiusCm * ActiveOverrides.RadiusScale, 40.f, 900.f);
        if (ActiveOverrides.AngleOverrideDeg > KINDA_SMALL_NUMBER)
        {
            ActiveSpec.ArcAngleDeg = FMath::Clamp(ActiveOverrides.AngleOverrideDeg, 15.f, 360.f);
        }
        if (ActiveOverrides.WidthOverrideCm > KINDA_SMALL_NUMBER)
        {
            ActiveSpec.WidthCm = FMath::Clamp(ActiveOverrides.WidthOverrideCm, 10.f, 320.f);
        }
        if (ActiveOverrides.EmissiveOverride > KINDA_SMALL_NUMBER)
        {
            ActiveSpec.EmissiveIntensity = FMath::Clamp(ActiveOverrides.EmissiveOverride, 0.1f, 20.f);
        }
        if (ActiveOverrides.LifetimeOverrideSec > KINDA_SMALL_NUMBER)
        {
            ActiveSpec.LifetimeSec = FMath::Clamp(ActiveOverrides.LifetimeOverrideSec, 0.05f, 2.0f);
        }
    }

    VfxOwner = InOwner;
    CurrentMode = EPoyingVfxActorMode::SlashArc;
    ElapsedTime = 0.f;
    TotalLifetime = FMath::Max(ActiveSpec.LifetimeSec, 0.05f);
    ActivationWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

    // Apply pitch/roll tilt in local actor space on top of spawn orientation
    const FQuat BaseRot = SpawnTransform.GetRotation();
    const FQuat LocalTilt = FRotator(ActiveSpec.PitchTiltDeg, 0.f, ActiveSpec.RollTiltDeg).Quaternion();
    SetActorLocationAndRotation(SpawnTransform.GetLocation(), BaseRot * LocalTilt);
    SetActorScale3D(FVector::OneVector);

    if (InOwner)
    {
        OwnerFollowOffset = SpawnTransform.GetLocation() - InOwner->GetActorLocation();
        bFollowOwnerEarly = true;
    }
    else
    {
        OwnerFollowOffset = FVector::ZeroVector;
        bFollowOwnerEarly = false;
    }

    EnsureDynamicMaterial(MasterMaterial, DefaultSlashArcMatPath);
    BuildCurvedSlashArcMesh(ActiveSpec);

    if (DynamicMaterial)
    {
        DynamicMaterial->SetVectorParameterValue(ParamBodyColor, ActiveSpec.BodyColor);
        DynamicMaterial->SetVectorParameterValue(ParamEdgeColor, ActiveSpec.EdgeColor);
        DynamicMaterial->SetVectorParameterValue(ParamHighlightColor, ActiveSpec.HighlightColor);
        DynamicMaterial->SetScalarParameterValue(ParamEmissiveIntensity, ActiveSpec.EmissiveIntensity);

        const bool bUseLayerToggles = ActiveOverrides.bOverrideEnabled;
        DynamicMaterial->SetScalarParameterValue(ParamEnableBody, (!bUseLayerToggles || ActiveOverrides.bShowBodyLayer) ? 1.f : 0.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableEdge, (!bUseLayerToggles || ActiveOverrides.bShowEdgeLayer) ? 1.f : 0.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableHighlight, (!bUseLayerToggles || ActiveOverrides.bShowHighlightLayer) ? 1.f : 0.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableNoise, (!bUseLayerToggles || ActiveOverrides.bShowNoiseLayer) ? 1.f : 0.f);
    }

    SetActorHiddenInGame(false);
    SetActorTickEnabled(true);
    TickSlashArc(0.f);
}

void APoyingSlashArcActor::ActivateShockwave(
    AActor* InOwner,
    const FVector& WorldLocation,
    float MaxRadiusCm,
    float LifetimeSec,
    const FLinearColor& RingColor,
    float EmissiveIntensity,
    UMaterialInterface* MasterMaterial)
{
    VfxOwner = InOwner;
    CurrentMode = EPoyingVfxActorMode::Shockwave;
    ElapsedTime = 0.f;
    TotalLifetime = FMath::Max(LifetimeSec, 0.08f);
    ActivationWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    bFollowOwnerEarly = false;

    ShockwaveMaxRadius = FMath::Clamp(MaxRadiusCm, 60.f, 900.f);
    ShockwaveColor = RingColor;
    ShockwaveEmissive = FMath::Clamp(EmissiveIntensity, 0.5f, 20.f);

    SetActorLocationAndRotation(WorldLocation + FVector(0.f, 0.f, 6.f), FQuat::Identity);
    SetActorScale3D(FVector(0.2f, 0.2f, 1.f));

    EnsureDynamicMaterial(MasterMaterial, DefaultShockwaveMatPath);
    BuildShockwaveRingMesh(ShockwaveMaxRadius);

    if (DynamicMaterial)
    {
        DynamicMaterial->SetVectorParameterValue(ParamRingColor, ShockwaveColor);
        DynamicMaterial->SetScalarParameterValue(ParamEmissiveIntensity, ShockwaveEmissive);
        DynamicMaterial->SetScalarParameterValue(ParamProgress, 0.f);
        DynamicMaterial->SetScalarParameterValue(ParamOpacity, 1.f);
    }

    SetActorHiddenInGame(false);
    SetActorTickEnabled(true);
    TickShockwave(0.f);
}

void APoyingSlashArcActor::ActivateHitSpark(
    AActor* InOwner,
    const FVector& WorldLocation,
    const FVector& ImpactNormal,
    const FVector& SwingDirection,
    const FLinearColor& PrimaryColor,
    const FLinearColor& CoreColor,
    float ScaleMultiplier,
    UMaterialInterface* MasterMaterial)
{
    VfxOwner = InOwner;
    CurrentMode = EPoyingVfxActorMode::HitSpark;
    ElapsedTime = 0.f;
    TotalLifetime = 0.18f;
    ActivationWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    bFollowOwnerEarly = false;

    HitSparkScale = FMath::Clamp(ScaleMultiplier, 0.5f, 2.5f);
    HitSparkEmissive = 4.6f * FMath::Clamp(ScaleMultiplier, 0.8f, 1.8f);

    SetActorLocationAndRotation(WorldLocation, FQuat::Identity);
    SetActorScale3D(FVector::OneVector);

    const FVector SafeNormal = ImpactNormal.GetSafeNormal(KINDA_SMALL_NUMBER, FVector::UpVector);
    const FVector SafeSwing = SwingDirection.GetSafeNormal(KINDA_SMALL_NUMBER, FVector::ForwardVector);
    const FVector BaseDir = (SafeNormal * 0.55f + SafeSwing * 0.45f).GetSafeNormal(KINDA_SMALL_NUMBER, FVector::ForwardVector);
    const FVector RefUp = FMath::Abs(BaseDir.Z) > 0.92f ? FVector::RightVector : FVector::UpVector;
    const FVector BasisRight = FVector::CrossProduct(RefUp, BaseDir).GetSafeNormal();
    const FVector BasisUp = FVector::CrossProduct(BaseDir, BasisRight).GetSafeNormal();

    constexpr int32 ShardCount = 5;
    SparkShards.Reset(ShardCount);

    // 5 directional fan shards along impact normal + weapon swing plane
    const float FanYawOffsetsDeg[ShardCount] = { -46.f, -20.f, 0.f, 22.f, 48.f };
    const float FanPitchOffsetsDeg[ShardCount] = { 12.f, -14.f, 4.f, 18.f, -10.f };
    const float SpeedMultipliers[ShardCount] = { 0.88f, 1.06f, 1.24f, 1.02f, 0.84f };
    const float LengthMultipliers[ShardCount] = { 0.82f, 1.05f, 1.25f, 1.00f, 0.78f };

    for (int32 i = 0; i < ShardCount; ++i)
    {
        const float YawRad = FMath::DegreesToRadians(FanYawOffsetsDeg[i] + FMath::FRandRange(-6.f, 6.f));
        const float PitchRad = FMath::DegreesToRadians(FanPitchOffsetsDeg[i] + FMath::FRandRange(-8.f, 8.f));

        FVector Dir = (BaseDir * FMath::Cos(YawRad) + BasisRight * FMath::Sin(YawRad)) * FMath::Cos(PitchRad)
            + BasisUp * FMath::Sin(PitchRad);
        Dir = Dir.GetSafeNormal(KINDA_SMALL_NUMBER, BaseDir);

        const FVector ShardRefUp = FMath::Abs(Dir.Z) > 0.92f ? FVector::ForwardVector : FVector::UpVector;
        const FVector ShardSide = FVector::CrossProduct(ShardRefUp, Dir).GetSafeNormal();
        const FVector ShardUp = FVector::CrossProduct(Dir, ShardSide).GetSafeNormal();

        FSparkShardData Shard;
        Shard.Direction = Dir;
        Shard.SideAxis = ShardSide;
        Shard.UpAxis = ShardUp;
        Shard.SpeedCmPerSec = 520.f * SpeedMultipliers[i] * HitSparkScale;
        Shard.LengthCm = 46.f * LengthMultipliers[i] * HitSparkScale;
        Shard.WidthCm = 6.5f * HitSparkScale;
        SparkShards.Add(Shard);
    }

    EnsureDynamicMaterial(MasterMaterial, DefaultSlashArcMatPath);

    if (DynamicMaterial)
    {
        DynamicMaterial->SetVectorParameterValue(ParamBodyColor, PrimaryColor);
        DynamicMaterial->SetVectorParameterValue(ParamEdgeColor, CoreColor);
        DynamicMaterial->SetVectorParameterValue(ParamHighlightColor, FLinearColor::White);
        DynamicMaterial->SetScalarParameterValue(ParamEmissiveIntensity, HitSparkEmissive);
        DynamicMaterial->SetScalarParameterValue(ParamArcSweepHead, 1.2f);
        DynamicMaterial->SetScalarParameterValue(ParamArcSweepTail, -0.2f);
        DynamicMaterial->SetScalarParameterValue(ParamDissolveProgress, 0.f);
        DynamicMaterial->SetScalarParameterValue(ParamOpacity, 1.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableBody, 1.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableEdge, 1.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableHighlight, 1.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableNoise, 0.f);
    }

    RebuildHitSparkMesh(0.f);

    SetActorHiddenInGame(false);
    SetActorTickEnabled(true);
    TickHitSpark(0.f);
}

void APoyingSlashArcActor::ActivateGroundImpact(
    AActor* InOwner,
    const FVector& GroundOrigin,
    const FVector& ForwardDir,
    float RadiusCm,
    float DurationSec,
    UMaterialInterface* MasterMat)
{
    VfxOwner = InOwner;
    CurrentMode = EPoyingVfxActorMode::GroundImpact;
    ElapsedTime = 0.f;
    TotalLifetime = FMath::Clamp(DurationSec, 0.15f, 2.0f);
    ActivationWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    bFollowOwnerEarly = false;

    const float SafeRadius = FMath::Clamp(RadiusCm, 80.f, 700.f);
    GroundImpactEmissive = 4.2f;

    SetActorLocationAndRotation(GroundOrigin, FQuat::Identity);
    SetActorScale3D(FVector::OneVector);

    const FVector FlatForward = FVector(ForwardDir.X, ForwardDir.Y, 0.f).GetSafeNormal(KINDA_SMALL_NUMBER, FVector::ForwardVector);
    const float BaseYawRad = FMath::Atan2(FlatForward.Y, FlatForward.X);

    // 6 radial jagged ground crack ribbons biased around the strike direction
    constexpr int32 CrackCount = 6;
    const float CrackAngleOffsetsDeg[CrackCount] = { -52.f, -16.f, 18.f, 56.f, 134.f, -136.f };
    const float CrackLengthMults[CrackCount] = { 0.92f, 1.08f, 1.05f, 0.90f, 0.78f, 0.80f };

    GroundCracks.Reset(CrackCount);
    for (int32 i = 0; i < CrackCount; ++i)
    {
        const float AngleRad = BaseYawRad + FMath::DegreesToRadians(CrackAngleOffsetsDeg[i] + FMath::FRandRange(-9.f, 9.f));
        const float CosA = FMath::Cos(AngleRad);
        const float SinA = FMath::Sin(AngleRad);

        FGroundCrackRibbonData Crack;
        Crack.BaseDir = FVector2D(CosA, SinA);
        Crack.SideDir = FVector2D(-SinA, CosA);
        Crack.LengthCm = SafeRadius * CrackLengthMults[i] * FMath::FRandRange(0.92f, 1.08f);
        Crack.BaseHalfWidthCm = FMath::FRandRange(10.5f, 16.0f);

        Crack.ZigZagOffsets[0] = 0.f;
        float Sign = (i % 2 == 0) ? 1.f : -1.f;
        for (int32 s = 1; s < FGroundCrackRibbonData::NumStations; ++s)
        {
            const float StationFrac = static_cast<float>(s) / static_cast<float>(FGroundCrackRibbonData::NumStations - 1);
            const float Amp = FMath::Lerp(14.f, 22.f, StationFrac) * (1.f - 0.35f * StationFrac);
            Crack.ZigZagOffsets[s] = Sign * FMath::FRandRange(Amp * 0.55f, Amp);
            Sign = -Sign;
        }
        GroundCracks.Add(Crack);
    }

    // 10 compact 3D rock/debris shards launched upward & outward on parabolic gravity arcs
    constexpr int32 DebrisCount = 10;
    const float RadiusVelScale = FMath::Clamp(SafeRadius / 240.f, 0.75f, 1.55f);
    DebrisShards.Reset(DebrisCount);
    for (int32 i = 0; i < DebrisCount; ++i)
    {
        const float SectorAngle = BaseYawRad + (static_cast<float>(i) / static_cast<float>(DebrisCount)) * TWO_PI
            + FMath::FRandRange(-0.24f, 0.24f);
        const FVector RadialDir(FMath::Cos(SectorAngle), FMath::Sin(SectorAngle), 0.f);
        const float OutwardSpeed = FMath::FRandRange(145.f, 340.f) * RadiusVelScale;
        const float VerticalSpeed = FMath::FRandRange(360.f, 620.f);

        FVector RandAxis(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f));
        RandAxis = RandAxis.GetSafeNormal(KINDA_SMALL_NUMBER, FVector::UpVector);

        FParabolicDebrisShardData Debris;
        Debris.InitialOffset = RadialDir * FMath::FRandRange(16.f, SafeRadius * 0.28f) + FVector(0.f, 0.f, 6.f);
        Debris.InitialVelocity = RadialDir * OutwardSpeed + FVector(0.f, 0.f, VerticalSpeed);
        Debris.SpinAxis = RandAxis;
        Debris.SpinSpeedRad = FMath::FRandRange(6.5f, 14.5f);
        Debris.HalfExtentCm = FMath::FRandRange(7.5f, 13.5f);
        Debris.Elongation = FMath::FRandRange(1.25f, 1.75f);
        DebrisShards.Add(Debris);
    }

    EnsureDynamicMaterial(MasterMat, DefaultSlashArcMatPath);

    if (DynamicMaterial)
    {
        DynamicMaterial->SetVectorParameterValue(ParamBodyColor, FLinearColor(0.08f, 0.84f, 0.76f, 1.f));
        DynamicMaterial->SetVectorParameterValue(ParamEdgeColor, FLinearColor(1.0f, 0.78f, 0.24f, 1.f));
        DynamicMaterial->SetVectorParameterValue(ParamHighlightColor, FLinearColor(1.0f, 0.96f, 0.86f, 1.f));
        DynamicMaterial->SetScalarParameterValue(ParamEmissiveIntensity, GroundImpactEmissive);
        DynamicMaterial->SetScalarParameterValue(ParamArcSweepHead, 1.25f);
        DynamicMaterial->SetScalarParameterValue(ParamArcSweepTail, -0.25f);
        DynamicMaterial->SetScalarParameterValue(ParamDissolveProgress, 0.f);
        DynamicMaterial->SetScalarParameterValue(ParamOpacity, 1.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableBody, 1.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableEdge, 1.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableHighlight, 1.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableNoise, 1.f);
    }

    RebuildGroundImpactMesh(0.f);

    SetActorHiddenInGame(false);
    SetActorTickEnabled(true);
    TickGroundImpact(0.f);
}

void APoyingSlashArcActor::ActivateDragonSpiral(
    AActor* InFollowOwner,
    float RadiusCm,
    float DurationSec,
    UMaterialInterface* MasterMat,
    const FPoyingVfxDebugOverrides& Overrides)
{
    ActiveOverrides = Overrides;

    float EffectiveRadius = FMath::Clamp(RadiusCm, 60.f, 500.f);
    float EffectiveDuration = FMath::Clamp(DurationSec, 0.2f, 2.5f);
    DragonSpiralEmissive = 5.4f;

    if (ActiveOverrides.bOverrideEnabled)
    {
        EffectiveRadius = FMath::Clamp(EffectiveRadius * ActiveOverrides.RadiusScale, 60.f, 700.f);
        if (ActiveOverrides.EmissiveOverride > KINDA_SMALL_NUMBER)
        {
            DragonSpiralEmissive = FMath::Clamp(ActiveOverrides.EmissiveOverride, 0.1f, 20.f);
        }
        if (ActiveOverrides.LifetimeOverrideSec > KINDA_SMALL_NUMBER)
        {
            EffectiveDuration = FMath::Clamp(ActiveOverrides.LifetimeOverrideSec, 0.15f, 2.5f);
        }
    }

    VfxOwner = InFollowOwner;
    CurrentMode = EPoyingVfxActorMode::DragonSpiral;
    ElapsedTime = 0.f;
    TotalLifetime = EffectiveDuration;
    ActivationWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    bFollowOwnerEarly = false;

    DragonSpiralFollowOffset = FVector::ZeroVector;
    DragonSpiralBaseYawDeg = 0.f;

    if (InFollowOwner)
    {
        DragonSpiralBaseYawDeg = static_cast<float>(InFollowOwner->GetActorRotation().Yaw);
        if (const ACharacter* CharOwner = Cast<ACharacter>(InFollowOwner))
        {
            if (const UCapsuleComponent* Capsule = CharOwner->GetCapsuleComponent())
            {
                DragonSpiralFollowOffset = FVector(0.f, 0.f, -(Capsule->GetScaledCapsuleHalfHeight() - 4.f));
            }
        }
        SetActorLocationAndRotation(
            InFollowOwner->GetActorLocation() + DragonSpiralFollowOffset,
            FRotator(0.f, DragonSpiralBaseYawDeg, 0.f));
    }
    SetActorScale3D(FVector(0.68f, 0.68f, 0.60f));

    EnsureDynamicMaterial(MasterMat, DefaultSlashArcMatPath);
    BuildDragonSpiralMesh(EffectiveRadius);

    if (DynamicMaterial)
    {
        // Azure-Cyan body + Golden edge + White highlight (无双奥义·青龙震天下)
        DynamicMaterial->SetVectorParameterValue(ParamBodyColor, FLinearColor(0.06f, 0.92f, 0.84f, 1.f));
        DynamicMaterial->SetVectorParameterValue(ParamEdgeColor, FLinearColor(1.0f, 0.84f, 0.28f, 1.f));
        DynamicMaterial->SetVectorParameterValue(ParamHighlightColor, FLinearColor(1.0f, 1.0f, 1.0f, 1.f));
        DynamicMaterial->SetScalarParameterValue(ParamEmissiveIntensity, DragonSpiralEmissive);

        const bool bUseLayerToggles = ActiveOverrides.bOverrideEnabled;
        DynamicMaterial->SetScalarParameterValue(ParamEnableBody, (!bUseLayerToggles || ActiveOverrides.bShowBodyLayer) ? 1.f : 0.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableEdge, (!bUseLayerToggles || ActiveOverrides.bShowEdgeLayer) ? 1.f : 0.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableHighlight, (!bUseLayerToggles || ActiveOverrides.bShowHighlightLayer) ? 1.f : 0.f);
        DynamicMaterial->SetScalarParameterValue(ParamEnableNoise, (!bUseLayerToggles || ActiveOverrides.bShowNoiseLayer) ? 1.f : 0.f);
    }

    SetActorHiddenInGame(false);
    SetActorTickEnabled(true);
    TickDragonSpiral(0.f);
}

void APoyingSlashArcActor::BoostHitSpark(float ExtraScale)
{
    if (CurrentMode != EPoyingVfxActorMode::HitSpark)
    {
        return;
    }

    HitSparkScale = FMath::Clamp(HitSparkScale + ExtraScale, 0.5f, 2.2f);
    HitSparkEmissive = FMath::Min(HitSparkEmissive + 0.8f, 8.0f);
    ElapsedTime = FMath::Min(ElapsedTime, 0.02f);

    if (DynamicMaterial)
    {
        DynamicMaterial->SetScalarParameterValue(ParamEmissiveIntensity, HitSparkEmissive);
    }
}

void APoyingSlashArcActor::DeactivateImmediate()
{
    CurrentMode = EPoyingVfxActorMode::Inactive;
    VfxOwner.Reset();
    ElapsedTime = 0.f;
    bFollowOwnerEarly = false;
    GroundCracks.Reset();
    DebrisShards.Reset();
    DragonSpiralBaseYawDeg = 0.f;
    DragonSpiralFollowOffset = FVector::ZeroVector;

    if (SlashMesh)
    {
        SlashMesh->ClearAllMeshSections();
    }

    SetActorHiddenInGame(true);
    SetActorTickEnabled(false);
}

void APoyingSlashArcActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (CurrentMode == EPoyingVfxActorMode::Inactive)
    {
        SetActorTickEnabled(false);
        return;
    }

    ElapsedTime += DeltaTime;
    const float Alpha = TotalLifetime > KINDA_SMALL_NUMBER
        ? FMath::Clamp(ElapsedTime / TotalLifetime, 0.f, 1.f)
        : 1.f;

    switch (CurrentMode)
    {
    case EPoyingVfxActorMode::SlashArc:
        TickSlashArc(Alpha);
        break;
    case EPoyingVfxActorMode::Shockwave:
        TickShockwave(Alpha);
        break;
    case EPoyingVfxActorMode::HitSpark:
        TickHitSpark(Alpha);
        break;
    case EPoyingVfxActorMode::GroundImpact:
        TickGroundImpact(Alpha);
        break;
    case EPoyingVfxActorMode::DragonSpiral:
        TickDragonSpiral(Alpha);
        break;
    default:
        break;
    }

    if (ElapsedTime >= TotalLifetime)
    {
        DeactivateImmediate();
    }
}

void APoyingSlashArcActor::BuildCurvedSlashArcMesh(const FPoyingSlashArcSpec& Spec)
{
    if (!SlashMesh)
    {
        return;
    }

    constexpr int32 NumSegments = 24;
    constexpr int32 NumRings = NumSegments + 1;
    constexpr int32 VertsPerRing = 3; // Inner root (V=0), Mid camber (V=0.5), Outer razor edge (V=1)

    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> VertexColors;
    TArray<FProcMeshTangent> Tangents;

    Vertices.Reserve(NumRings * VertsPerRing);
    Normals.Reserve(NumRings * VertsPerRing);
    UVs.Reserve(NumRings * VertsPerRing);
    VertexColors.Reserve(NumRings * VertsPerRing);
    Tangents.Reserve(NumRings * VertsPerRing);
    Triangles.Reserve(NumSegments * 12);

    const float HalfArcRad = FMath::DegreesToRadians(FMath::Clamp(Spec.ArcAngleDeg, 15.f, 360.f) * 0.5f);
    const float OuterRadiusBase = FMath::Max(Spec.RadiusCm, 40.f);
    const float MaxWidth = FMath::Clamp(Spec.WidthCm, 12.f, OuterRadiusBase * 0.88f);
    const float CamberLiftCm = FMath::Clamp(MaxWidth * 0.22f, 8.f, 28.f);

    for (int32 Seg = 0; Seg <= NumSegments; ++Seg)
    {
        const float U = static_cast<float>(Seg) / static_cast<float>(NumSegments);

        // Sweep from -HalfArc to +HalfArc (or reversed for N2 / backhand slashes)
        const float AngleRad = Spec.bReverseDirection
            ? FMath::Lerp(HalfArcRad, -HalfArcRad, U)
            : FMath::Lerp(-HalfArcRad, HalfArcRad, U);

        const float CosA = FMath::Cos(AngleRad);
        const float SinA = FMath::Sin(AngleRad);

        // Tapered crescent blade profile: wide body in middle, razor-sharp tips at both ends
        const float SineProfile = FMath::Sin(PI * U);
        const float WidthFactor = FMath::Pow(FMath::Max(SineProfile, 0.f), 0.52f);
        const float LocalWidth = FMath::Max(MaxWidth * WidthFactor, 2.5f);

        // Slight radial expansion toward the leading head (U -> 0.72) for dynamic crescent momentum
        const float RadiusPunch = 1.0f + 0.06f * FMath::Sin(PI * FMath::Clamp(U * 1.15f, 0.f, 1.f));
        const float OuterR = OuterRadiusBase * RadiusPunch;
        const float InnerR = FMath::Max(OuterR - LocalWidth, 18.f);
        const float MidR = FMath::Lerp(InnerR, OuterR, 0.54f);

        // 3D curved cup/camber height so the slash reads as a sculptural 3D ribbon from any camera angle
        const float MidCamberZ = CamberLiftCm * WidthFactor;
        const float OuterTwistZ = (U - 0.5f) * CamberLiftCm * 0.75f;
        const float InnerZ = -CamberLiftCm * 0.18f * WidthFactor;

        const FVector RadialDir(CosA, SinA, 0.f);
        const FVector TangentDir = Spec.bReverseDirection
            ? FVector(SinA, -CosA, 0.f)
            : FVector(-SinA, CosA, 0.f);

        const FVector PosInner = RadialDir * InnerR + FVector(0.f, 0.f, InnerZ);
        const FVector PosMid = RadialDir * MidR + FVector(0.f, 0.f, MidCamberZ);
        const FVector PosOuter = RadialDir * OuterR + FVector(0.f, 0.f, OuterTwistZ);

        const FVector NormInner = FVector(-CosA * 0.25f, -SinA * 0.25f, 0.96f).GetSafeNormal();
        const FVector NormMid = FVector(0.f, 0.f, 1.f);
        const FVector NormOuter = FVector(CosA * 0.32f, SinA * 0.32f, 0.94f).GetSafeNormal();

        const FProcMeshTangent ProcTangent(TangentDir, false);

        Vertices.Add(PosInner);
        Vertices.Add(PosMid);
        Vertices.Add(PosOuter);

        Normals.Add(NormInner);
        Normals.Add(NormMid);
        Normals.Add(NormOuter);

        UVs.Add(FVector2D(U, 0.0f));
        UVs.Add(FVector2D(U, 0.5f));
        UVs.Add(FVector2D(U, 1.0f));

        // Vertex alpha tapers softly at root and tips; RGB encodes subtle radial gradient
        const float TipAlpha = FMath::Clamp(WidthFactor * 1.15f, 0.f, 1.f);
        VertexColors.Add(FLinearColor(0.25f, 0.85f, 0.80f, TipAlpha * 0.45f));
        VertexColors.Add(FLinearColor(0.65f, 0.95f, 0.90f, TipAlpha));
        VertexColors.Add(FLinearColor(1.00f, 0.92f, 0.65f, TipAlpha));

        Tangents.Add(ProcTangent);
        Tangents.Add(ProcTangent);
        Tangents.Add(ProcTangent);

        if (Seg < NumSegments)
        {
            const int32 Base0 = Seg * VertsPerRing;
            const int32 Base1 = (Seg + 1) * VertsPerRing;

            // Inner-to-Mid quad
            Triangles.Add(Base0 + 0);
            Triangles.Add(Base1 + 0);
            Triangles.Add(Base1 + 1);

            Triangles.Add(Base0 + 0);
            Triangles.Add(Base1 + 1);
            Triangles.Add(Base0 + 1);

            // Mid-to-Outer quad
            Triangles.Add(Base0 + 1);
            Triangles.Add(Base1 + 1);
            Triangles.Add(Base1 + 2);

            Triangles.Add(Base0 + 1);
            Triangles.Add(Base1 + 2);
            Triangles.Add(Base0 + 2);
        }
    }

    SlashMesh->ClearAllMeshSections();
    SlashMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, VertexColors, Tangents, false);
}

void APoyingSlashArcActor::BuildShockwaveRingMesh(float MaxRadiusCm)
{
    if (!SlashMesh)
    {
        return;
    }

    constexpr int32 NumSegments = 28;
    constexpr int32 NumRings = NumSegments + 1;

    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> VertexColors;
    TArray<FProcMeshTangent> Tangents;

    Vertices.Reserve(NumRings * 2);
    Normals.Reserve(NumRings * 2);
    UVs.Reserve(NumRings * 2);
    VertexColors.Reserve(NumRings * 2);
    Tangents.Reserve(NumRings * 2);
    Triangles.Reserve(NumSegments * 6);

    const float OuterR = FMath::Max(MaxRadiusCm, 60.f);
    const float InnerR = OuterR * 0.42f;

    for (int32 Seg = 0; Seg <= NumSegments; ++Seg)
    {
        const float U = static_cast<float>(Seg) / static_cast<float>(NumSegments);
        const float AngleRad = U * TWO_PI;
        const float CosA = FMath::Cos(AngleRad);
        const float SinA = FMath::Sin(AngleRad);

        const FVector RadialDir(CosA, SinA, 0.f);
        const FVector TangentDir(-SinA, CosA, 0.f);
        const FProcMeshTangent ProcTangent(TangentDir, false);

        // Subtle beveled outer lip so the shockwave ring reads with 3D depth on uneven ground
        Vertices.Add(RadialDir * InnerR);
        Vertices.Add(RadialDir * OuterR + FVector(0.f, 0.f, 5.f));

        Normals.Add(FVector::UpVector);
        Normals.Add(FVector(CosA * 0.18f, SinA * 0.18f, 0.98f).GetSafeNormal());

        UVs.Add(FVector2D(U, 0.f));
        UVs.Add(FVector2D(U, 1.f));

        VertexColors.Add(FLinearColor(1.f, 1.f, 1.f, 0.25f));
        VertexColors.Add(FLinearColor(1.f, 1.f, 1.f, 1.f));

        Tangents.Add(ProcTangent);
        Tangents.Add(ProcTangent);

        if (Seg < NumSegments)
        {
            const int32 Base0 = Seg * 2;
            const int32 Base1 = (Seg + 1) * 2;

            Triangles.Add(Base0 + 0);
            Triangles.Add(Base1 + 0);
            Triangles.Add(Base1 + 1);

            Triangles.Add(Base0 + 0);
            Triangles.Add(Base1 + 1);
            Triangles.Add(Base0 + 1);
        }
    }

    SlashMesh->ClearAllMeshSections();
    SlashMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, VertexColors, Tangents, false);
}

void APoyingSlashArcActor::RebuildHitSparkMesh(float Alpha)
{
    if (!SlashMesh || SparkShards.IsEmpty())
    {
        return;
    }

    const int32 ShardCount = SparkShards.Num();
    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> VertexColors;
    TArray<FProcMeshTangent> Tangents;

    Vertices.Reserve(ShardCount * 6);
    Normals.Reserve(ShardCount * 6);
    UVs.Reserve(ShardCount * 6);
    VertexColors.Reserve(ShardCount * 6);
    Tangents.Reserve(ShardCount * 6);
    Triangles.Reserve(ShardCount * 24);

    // Fast punch outward, elongate slightly mid-flight, then taper cleanly to zero
    const float TravelEase = FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.4f);
    const float SizeEnvelope = FMath::Sin(PI * FMath::Clamp(Alpha * 0.92f + 0.08f, 0.f, 1.f));
    const float WidthScale = FMath::Max(SizeEnvelope, 0.05f);
    const float LengthScale = FMath::Lerp(0.65f, 1.25f, TravelEase) * FMath::Lerp(1.0f, 0.2f, Alpha * Alpha);

    for (int32 i = 0; i < ShardCount; ++i)
    {
        const FSparkShardData& Shard = SparkShards[i];
        const float TravelDist = Shard.SpeedCmPerSec * TotalLifetime * TravelEase;
        const float HalfLen = Shard.LengthCm * 0.5f * LengthScale;
        const float HalfWidth = Shard.WidthCm * 0.5f * WidthScale;

        const FVector Center = Shard.Direction * (10.f + TravelDist);
        const FVector Tip = Center + Shard.Direction * (HalfLen * 1.35f);
        const FVector Tail = Center - Shard.Direction * (HalfLen * 0.85f);
        const FVector RightPt = Center + Shard.SideAxis * HalfWidth;
        const FVector LeftPt = Center - Shard.SideAxis * HalfWidth;
        const FVector TopPt = Center + Shard.UpAxis * HalfWidth;
        const FVector BotPt = Center - Shard.UpAxis * HalfWidth;

        const int32 BaseIdx = Vertices.Num();
        Vertices.Add(Tip);     // 0
        Vertices.Add(RightPt); // 1
        Vertices.Add(TopPt);   // 2
        Vertices.Add(LeftPt);  // 3
        Vertices.Add(BotPt);   // 4
        Vertices.Add(Tail);    // 5

        Normals.Add(Shard.Direction);
        Normals.Add(Shard.SideAxis);
        Normals.Add(Shard.UpAxis);
        Normals.Add(-Shard.SideAxis);
        Normals.Add(-Shard.UpAxis);
        Normals.Add(-Shard.Direction);

        UVs.Add(FVector2D(1.0f, 1.0f));
        UVs.Add(FVector2D(0.5f, 0.85f));
        UVs.Add(FVector2D(0.5f, 0.95f));
        UVs.Add(FVector2D(0.5f, 0.85f));
        UVs.Add(FVector2D(0.5f, 0.75f));
        UVs.Add(FVector2D(0.0f, 0.25f));

        const FLinearColor TipCol(1.f, 0.96f, 0.82f, 1.f);
        const FLinearColor MidCol(1.f, 0.84f, 0.32f, 0.95f);
        const FLinearColor TailCol(0.18f, 0.92f, 0.86f, 0.45f);
        VertexColors.Add(TipCol);
        VertexColors.Add(MidCol);
        VertexColors.Add(TipCol);
        VertexColors.Add(MidCol);
        VertexColors.Add(MidCol);
        VertexColors.Add(TailCol);

        const FProcMeshTangent ProcTan(Shard.Direction, false);
        for (int32 v = 0; v < 6; ++v)
        {
            Tangents.Add(ProcTan);
        }

        // Front 4 pyramid faces (Tip -> Ring)
        Triangles.Add(BaseIdx + 0); Triangles.Add(BaseIdx + 1); Triangles.Add(BaseIdx + 2);
        Triangles.Add(BaseIdx + 0); Triangles.Add(BaseIdx + 2); Triangles.Add(BaseIdx + 3);
        Triangles.Add(BaseIdx + 0); Triangles.Add(BaseIdx + 3); Triangles.Add(BaseIdx + 4);
        Triangles.Add(BaseIdx + 0); Triangles.Add(BaseIdx + 4); Triangles.Add(BaseIdx + 1);

        // Rear 4 pyramid faces (Tail -> Ring)
        Triangles.Add(BaseIdx + 5); Triangles.Add(BaseIdx + 2); Triangles.Add(BaseIdx + 1);
        Triangles.Add(BaseIdx + 5); Triangles.Add(BaseIdx + 3); Triangles.Add(BaseIdx + 2);
        Triangles.Add(BaseIdx + 5); Triangles.Add(BaseIdx + 4); Triangles.Add(BaseIdx + 3);
        Triangles.Add(BaseIdx + 5); Triangles.Add(BaseIdx + 1); Triangles.Add(BaseIdx + 4);
    }

    if (Alpha <= KINDA_SMALL_NUMBER || SlashMesh->GetNumSections() == 0)
    {
        SlashMesh->ClearAllMeshSections();
        SlashMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, VertexColors, Tangents, false);
    }
    else
    {
        SlashMesh->UpdateMeshSection_LinearColor(0, Vertices, Normals, UVs, VertexColors, Tangents);
    }
}

void APoyingSlashArcActor::TickSlashArc(float Alpha)
{
    if (bFollowOwnerEarly && Alpha < 0.35f)
    {
        if (const AActor* OwnerActor = VfxOwner.Get())
        {
            SetActorLocation(OwnerActor->GetActorLocation() + OwnerFollowOffset);
        }
    }

    if (!DynamicMaterial)
    {
        return;
    }

    // Fast crescent wipe-in of the leading edge, followed by smooth trailing sweep & dissolve
    const float HeadProgress = FMath::InterpEaseOut(0.14f, 1.18f, FMath::Clamp(Alpha / 0.44f, 0.f, 1.f), 2.2f);
    const float TailAlpha = FMath::Clamp((Alpha - 0.22f) / 0.78f, 0.f, 1.f);
    const float TailProgress = FMath::InterpEaseInOut(-0.08f, 1.06f, TailAlpha, 1.8f);
    const float DissolveProgress = FMath::SmoothStep(0.32f, 1.0f, Alpha);

    const float FadeIn = FMath::Clamp(Alpha / 0.08f, 0.f, 1.f);
    const float FadeOut = 1.f - FMath::SmoothStep(0.55f, 1.0f, Alpha);
    const float Opacity = FMath::Clamp(FadeIn * FadeOut, 0.f, 1.f);

    DynamicMaterial->SetScalarParameterValue(ParamArcSweepHead, HeadProgress);
    DynamicMaterial->SetScalarParameterValue(ParamArcSweepTail, TailProgress);
    DynamicMaterial->SetScalarParameterValue(ParamDissolveProgress, DissolveProgress);
    DynamicMaterial->SetScalarParameterValue(ParamOpacity, Opacity);
}

void APoyingSlashArcActor::TickShockwave(float Alpha)
{
    const float EasedExpand = FMath::InterpEaseOut(0.18f, 1.0f, Alpha, 2.3f);
    SetActorScale3D(FVector(EasedExpand, EasedExpand, 1.f));

    if (DynamicMaterial)
    {
        const float Opacity = 1.f - FMath::SmoothStep(0.45f, 1.0f, Alpha);
        DynamicMaterial->SetScalarParameterValue(ParamProgress, Alpha);
        DynamicMaterial->SetScalarParameterValue(ParamOpacity, Opacity);
        DynamicMaterial->SetScalarParameterValue(ParamEmissiveIntensity, ShockwaveEmissive * FMath::Lerp(1.15f, 0.35f, Alpha));
    }
}

void APoyingSlashArcActor::TickHitSpark(float Alpha)
{
    RebuildHitSparkMesh(Alpha);

    if (DynamicMaterial)
    {
        const float Opacity = 1.f - FMath::SmoothStep(0.45f, 1.0f, Alpha);
        DynamicMaterial->SetScalarParameterValue(ParamOpacity, Opacity);
        DynamicMaterial->SetScalarParameterValue(ParamDissolveProgress, FMath::SmoothStep(0.55f, 1.0f, Alpha));
    }
}

void APoyingSlashArcActor::RebuildGroundImpactMesh(float Alpha)
{
    if (!SlashMesh)
    {
        return;
    }

    constexpr float CrackFloorZ = 3.0f;
    constexpr float GravityCmPerSecSq = -1450.f;

    const int32 CrackCount = GroundCracks.Num();
    const int32 DebrisCount = DebrisShards.Num();
    const int32 CrackVertCount = CrackCount * FGroundCrackRibbonData::NumStations * 2;
    const int32 DebrisVertCount = DebrisCount * 6;
    const int32 TotalVerts = CrackVertCount + DebrisVertCount;

    if (TotalVerts <= 0)
    {
        return;
    }

    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> VertexColors;
    TArray<FProcMeshTangent> Tangents;

    Vertices.Reserve(TotalVerts);
    Normals.Reserve(TotalVerts);
    UVs.Reserve(TotalVerts);
    VertexColors.Reserve(TotalVerts);
    Tangents.Reserve(TotalVerts);
    Triangles.Reserve(CrackCount * (FGroundCrackRibbonData::NumStations - 1) * 6 + DebrisCount * 24);

    // 1) 6 radial jagged ground crack ribbons hugging the floor (Z = +3cm)
    const float CrackExtend = FMath::InterpEaseOut(0.18f, 1.0f, FMath::Clamp(Alpha / 0.16f, 0.f, 1.f), 2.5f);
    const float CrackFade = 1.f - FMath::SmoothStep(0.42f, 1.0f, Alpha);

    for (int32 c = 0; c < CrackCount; ++c)
    {
        const FGroundCrackRibbonData& Crack = GroundCracks[c];
        const int32 RibbonBaseIdx = Vertices.Num();
        const FProcMeshTangent CrackTan(FVector(Crack.BaseDir.X, Crack.BaseDir.Y, 0.f), false);

        for (int32 s = 0; s < FGroundCrackRibbonData::NumStations; ++s)
        {
            const float U = static_cast<float>(s) / static_cast<float>(FGroundCrackRibbonData::NumStations - 1);
            const float DistAlong = (10.f + Crack.LengthCm * U) * CrackExtend;
            const float Lateral = Crack.ZigZagOffsets[s] * CrackExtend;
            const float HalfWidth = FMath::Max(Crack.BaseHalfWidthCm * FMath::Pow(1.f - U * 0.86f, 0.85f), 1.6f);

            const FVector2D Center2D = Crack.BaseDir * DistAlong + Crack.SideDir * Lateral;
            const FVector2D Left2D = Center2D - Crack.SideDir * HalfWidth;
            const FVector2D Right2D = Center2D + Crack.SideDir * HalfWidth;

            Vertices.Add(FVector(Left2D.X, Left2D.Y, CrackFloorZ));
            Vertices.Add(FVector(Right2D.X, Right2D.Y, CrackFloorZ));

            Normals.Add(FVector::UpVector);
            Normals.Add(FVector::UpVector);

            UVs.Add(FVector2D(U, 0.15f));
            UVs.Add(FVector2D(U, 0.92f));

            const float TipAlpha = (1.f - U * 0.65f) * CrackFade;
            VertexColors.Add(FLinearColor(1.0f, 0.84f, 0.30f, TipAlpha));
            VertexColors.Add(FLinearColor(0.12f, 0.88f, 0.80f, TipAlpha));

            Tangents.Add(CrackTan);
            Tangents.Add(CrackTan);

            if (s + 1 < FGroundCrackRibbonData::NumStations)
            {
                const int32 Row0 = RibbonBaseIdx + s * 2;
                const int32 Row1 = RibbonBaseIdx + (s + 1) * 2;

                Triangles.Add(Row0 + 0);
                Triangles.Add(Row1 + 0);
                Triangles.Add(Row1 + 1);

                Triangles.Add(Row0 + 0);
                Triangles.Add(Row1 + 1);
                Triangles.Add(Row0 + 1);
            }
        }
    }

    // 2) 10 compact 3D rock/debris shards on parabolic gravity arcs (Z_vel = 360..620, Gravity = -1450)
    const float SimTime = ElapsedTime;
    const float ShardScaleEnvelope = 1.f - FMath::SmoothStep(0.60f, 1.0f, Alpha);
    const float ShardFade = 1.f - FMath::SmoothStep(0.55f, 1.0f, Alpha);

    for (int32 d = 0; d < DebrisCount; ++d)
    {
        const FParabolicDebrisShardData& Debris = DebrisShards[d];

        FVector Center = Debris.InitialOffset
            + Debris.InitialVelocity * SimTime
            + FVector(0.f, 0.f, 0.5f * GravityCmPerSecSq * SimTime * SimTime);

        if (Center.Z < CrackFloorZ)
        {
            Center.Z = CrackFloorZ;
        }

        const FQuat SpinQuat(Debris.SpinAxis, Debris.SpinSpeedRad * SimTime);
        const FVector AxisX = SpinQuat.RotateVector(FVector::ForwardVector);
        const FVector AxisY = SpinQuat.RotateVector(FVector::RightVector);
        const FVector AxisZ = SpinQuat.RotateVector(FVector::UpVector);

        const float Extent = FMath::Max(Debris.HalfExtentCm * FMath::Max(ShardScaleEnvelope, 0.08f), 0.8f);
        const float LongExtent = Extent * Debris.Elongation;

        const int32 BaseIdx = Vertices.Num();
        Vertices.Add(Center + AxisX * LongExtent);  // 0: Tip
        Vertices.Add(Center + AxisY * Extent);      // 1: Right
        Vertices.Add(Center + AxisZ * Extent);      // 2: Top
        Vertices.Add(Center - AxisY * Extent);      // 3: Left
        Vertices.Add(Center - AxisZ * Extent);      // 4: Bottom
        Vertices.Add(Center - AxisX * LongExtent);  // 5: Tail

        Normals.Add(AxisX);
        Normals.Add(AxisY);
        Normals.Add(AxisZ);
        Normals.Add(-AxisY);
        Normals.Add(-AxisZ);
        Normals.Add(-AxisX);

        UVs.Add(FVector2D(0.95f, 0.95f));
        UVs.Add(FVector2D(0.55f, 0.72f));
        UVs.Add(FVector2D(0.65f, 0.88f));
        UVs.Add(FVector2D(0.45f, 0.68f));
        UVs.Add(FVector2D(0.35f, 0.55f));
        UVs.Add(FVector2D(0.10f, 0.30f));

        const FLinearColor BrightEdge(1.0f, 0.86f, 0.36f, ShardFade);
        const FLinearColor StoneCore(0.38f, 0.62f, 0.58f, ShardFade * 0.9f);
        VertexColors.Add(BrightEdge);
        VertexColors.Add(StoneCore);
        VertexColors.Add(BrightEdge);
        VertexColors.Add(StoneCore);
        VertexColors.Add(StoneCore);
        VertexColors.Add(StoneCore);

        const FProcMeshTangent ShardTan(AxisX, false);
        for (int32 v = 0; v < 6; ++v)
        {
            Tangents.Add(ShardTan);
        }

        // Front 4 faces
        Triangles.Add(BaseIdx + 0); Triangles.Add(BaseIdx + 1); Triangles.Add(BaseIdx + 2);
        Triangles.Add(BaseIdx + 0); Triangles.Add(BaseIdx + 2); Triangles.Add(BaseIdx + 3);
        Triangles.Add(BaseIdx + 0); Triangles.Add(BaseIdx + 3); Triangles.Add(BaseIdx + 4);
        Triangles.Add(BaseIdx + 0); Triangles.Add(BaseIdx + 4); Triangles.Add(BaseIdx + 1);

        // Rear 4 faces
        Triangles.Add(BaseIdx + 5); Triangles.Add(BaseIdx + 2); Triangles.Add(BaseIdx + 1);
        Triangles.Add(BaseIdx + 5); Triangles.Add(BaseIdx + 3); Triangles.Add(BaseIdx + 2);
        Triangles.Add(BaseIdx + 5); Triangles.Add(BaseIdx + 4); Triangles.Add(BaseIdx + 3);
        Triangles.Add(BaseIdx + 5); Triangles.Add(BaseIdx + 1); Triangles.Add(BaseIdx + 4);
    }

    if (Alpha <= KINDA_SMALL_NUMBER || SlashMesh->GetNumSections() == 0)
    {
        SlashMesh->ClearAllMeshSections();
        SlashMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, VertexColors, Tangents, false);
    }
    else
    {
        SlashMesh->UpdateMeshSection_LinearColor(0, Vertices, Normals, UVs, VertexColors, Tangents);
    }
}

void APoyingSlashArcActor::BuildDragonSpiralMesh(float RadiusCm)
{
    if (!SlashMesh)
    {
        return;
    }

    // Twin intertwined 3D rising helical ribbons: 24 segments each, spiraling 360 deg from Z=15cm to Z=310cm
    constexpr int32 RibbonCount = 2;
    constexpr int32 NumSegments = 24;
    constexpr int32 NumRings = NumSegments + 1;
    constexpr int32 VertsPerRing = 3;
    constexpr float StartZCm = 15.f;
    constexpr float EndZCm = 310.f;

    const float BaseRadius = FMath::Max(RadiusCm, 60.f);
    const float MaxRibbonWidth = ActiveOverrides.bOverrideEnabled && ActiveOverrides.WidthOverrideCm > KINDA_SMALL_NUMBER
        ? FMath::Clamp(ActiveOverrides.WidthOverrideCm, 5.f, 64.f)
        : FMath::Clamp(BaseRadius * 0.34f, 28.f, 64.f);

    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> VertexColors;
    TArray<FProcMeshTangent> Tangents;

    Vertices.Reserve(RibbonCount * NumRings * VertsPerRing);
    Normals.Reserve(RibbonCount * NumRings * VertsPerRing);
    UVs.Reserve(RibbonCount * NumRings * VertsPerRing);
    VertexColors.Reserve(RibbonCount * NumRings * VertsPerRing);
    Tangents.Reserve(RibbonCount * NumRings * VertsPerRing);
    Triangles.Reserve(RibbonCount * NumSegments * 12);

    for (int32 RibbonIdx = 0; RibbonIdx < RibbonCount; ++RibbonIdx)
    {
        const float PhaseOffsetRad = static_cast<float>(RibbonIdx) * PI;
        const int32 RibbonVertBase = Vertices.Num();

        for (int32 Seg = 0; Seg <= NumSegments; ++Seg)
        {
            const float U = static_cast<float>(Seg) / static_cast<float>(NumSegments);
            const float AngleRad = PhaseOffsetRad + U * TWO_PI;
            const float CosA = FMath::Cos(AngleRad);
            const float SinA = FMath::Sin(AngleRad);

            // Subtle upward conical flare as the twin dragon soul ribbons ascend
            const float RingRadius = BaseRadius * FMath::Lerp(0.86f, 1.18f, U);
            const float HeightZ = FMath::Lerp(StartZCm, EndZCm, U);

            // Tapered dragon ribbon profile: pointed tail & fierce dragon-head tip
            const float WidthFactor = FMath::Pow(FMath::Max(FMath::Sin(PI * U), 0.f), 0.52f);
            const float HalfRibbonHeight = FMath::Max(MaxRibbonWidth * 0.5f * WidthFactor, 2.5f);
            const float RadialFlare = HalfRibbonHeight * 0.55f;

            const FVector RadialDir(CosA, SinA, 0.f);
            const FVector HelixTangent = FVector(-SinA * RingRadius, CosA * RingRadius, (EndZCm - StartZCm) / TWO_PI).GetSafeNormal();
            const FProcMeshTangent ProcTan(HelixTangent, false);

            const FVector CenterPos = RadialDir * RingRadius + FVector(0.f, 0.f, HeightZ);
            const FVector PosInner = CenterPos - RadialDir * (RadialFlare * 0.45f) - FVector(0.f, 0.f, HalfRibbonHeight);
            const FVector PosMid = CenterPos + RadialDir * (RadialFlare * 0.35f);
            const FVector PosOuter = CenterPos + RadialDir * RadialFlare + FVector(0.f, 0.f, HalfRibbonHeight);

            const FVector NormInner = (RadialDir * 0.85f - FVector(0.f, 0.f, 0.52f)).GetSafeNormal();
            const FVector NormMid = RadialDir;
            const FVector NormOuter = (RadialDir * 0.85f + FVector(0.f, 0.f, 0.52f)).GetSafeNormal();

            Vertices.Add(PosInner);
            Vertices.Add(PosMid);
            Vertices.Add(PosOuter);

            Normals.Add(NormInner);
            Normals.Add(NormMid);
            Normals.Add(NormOuter);

            UVs.Add(FVector2D(U, 0.0f));
            UVs.Add(FVector2D(U, 0.5f));
            UVs.Add(FVector2D(U, 1.0f));

            const float TipAlpha = FMath::Clamp(WidthFactor * 1.15f, 0.f, 1.f);
            VertexColors.Add(FLinearColor(0.08f, 0.86f, 0.80f, TipAlpha * 0.50f));
            VertexColors.Add(FLinearColor(0.45f, 0.96f, 0.92f, TipAlpha));
            VertexColors.Add(FLinearColor(1.00f, 0.88f, 0.34f, TipAlpha));

            Tangents.Add(ProcTan);
            Tangents.Add(ProcTan);
            Tangents.Add(ProcTan);

            if (Seg < NumSegments)
            {
                const int32 Base0 = RibbonVertBase + Seg * VertsPerRing;
                const int32 Base1 = RibbonVertBase + (Seg + 1) * VertsPerRing;

                // Inner-to-Mid quad
                Triangles.Add(Base0 + 0);
                Triangles.Add(Base1 + 0);
                Triangles.Add(Base1 + 1);

                Triangles.Add(Base0 + 0);
                Triangles.Add(Base1 + 1);
                Triangles.Add(Base0 + 1);

                // Mid-to-Outer quad
                Triangles.Add(Base0 + 1);
                Triangles.Add(Base1 + 1);
                Triangles.Add(Base1 + 2);

                Triangles.Add(Base0 + 1);
                Triangles.Add(Base1 + 2);
                Triangles.Add(Base0 + 2);
            }
        }
    }

    SlashMesh->ClearAllMeshSections();
    SlashMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, VertexColors, Tangents, false);
}

void APoyingSlashArcActor::TickGroundImpact(float Alpha)
{
    RebuildGroundImpactMesh(Alpha);

    if (DynamicMaterial)
    {
        const float Opacity = 1.f - FMath::SmoothStep(0.48f, 1.0f, Alpha);
        const float Dissolve = FMath::SmoothStep(0.38f, 1.0f, Alpha);
        DynamicMaterial->SetScalarParameterValue(ParamOpacity, Opacity);
        DynamicMaterial->SetScalarParameterValue(ParamDissolveProgress, Dissolve);
        DynamicMaterial->SetScalarParameterValue(ParamEmissiveIntensity, GroundImpactEmissive * FMath::Lerp(1.15f, 0.25f, Alpha));
    }
}

void APoyingSlashArcActor::TickDragonSpiral(float Alpha)
{
    if (const AActor* OwnerActor = VfxOwner.Get())
    {
        SetActorLocation(OwnerActor->GetActorLocation() + DragonSpiralFollowOffset);
    }

    // Rotate rapidly around the Hero (420 deg/s) and expand smoothly
    constexpr float SpiralAngularSpeedDegPerSec = 420.f;
    const float CurrentYawDeg = DragonSpiralBaseYawDeg + ElapsedTime * SpiralAngularSpeedDegPerSec;
    SetActorRotation(FRotator(0.f, CurrentYawDeg, 0.f));

    const float ScaleXY = FMath::InterpEaseOut(0.68f, 1.28f, Alpha, 2.0f);
    const float ScaleZ = FMath::InterpEaseOut(0.62f, 1.14f, Alpha, 1.8f);
    SetActorScale3D(FVector(ScaleXY, ScaleXY, ScaleZ));

    if (!DynamicMaterial)
    {
        return;
    }

    const float HeadProgress = FMath::InterpEaseOut(0.18f, 1.25f, FMath::Clamp(Alpha / 0.35f, 0.f, 1.f), 2.1f);
    const float TailAlpha = FMath::Clamp((Alpha - 0.32f) / 0.68f, 0.f, 1.f);
    const float TailProgress = FMath::InterpEaseInOut(-0.10f, 1.08f, TailAlpha, 1.7f);
    const float DissolveProgress = FMath::SmoothStep(0.42f, 1.0f, Alpha);

    const float FadeIn = FMath::Clamp(Alpha / 0.10f, 0.f, 1.f);
    const float FadeOut = 1.f - FMath::SmoothStep(0.58f, 1.0f, Alpha);
    const float Opacity = FMath::Clamp(FadeIn * FadeOut, 0.f, 1.f);

    DynamicMaterial->SetScalarParameterValue(ParamArcSweepHead, HeadProgress);
    DynamicMaterial->SetScalarParameterValue(ParamArcSweepTail, TailProgress);
    DynamicMaterial->SetScalarParameterValue(ParamDissolveProgress, DissolveProgress);
    DynamicMaterial->SetScalarParameterValue(ParamOpacity, Opacity);
    DynamicMaterial->SetScalarParameterValue(ParamEmissiveIntensity, DragonSpiralEmissive * FMath::Lerp(1.2f, 0.45f, Alpha));
}
