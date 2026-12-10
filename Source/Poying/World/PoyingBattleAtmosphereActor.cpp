#include "World/PoyingBattleAtmosphereActor.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace
{
    constexpr float EmberCylinderRadiusCm = 2200.0f;
    constexpr float EmberMinHeightOffsetCm = -180.0f;
    constexpr float EmberMaxHeightOffsetCm = 680.0f;
    constexpr float EmberMinStreakLengthCm = 14.0f;
    constexpr float EmberMaxStreakLengthCm = 24.0f;
    constexpr float EmberLineThickness = 1.6f;
    constexpr float EmberLineLifetimeSec = 0.025f;
}

APoyingBattleAtmosphereActor::APoyingBattleAtmosphereActor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
}

void APoyingBattleAtmosphereActor::BeginPlay()
{
    Super::BeginPlay();

    ElapsedTime = 0.0f;

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    DiscoverFireLights(World);
    DiscoverWindBanners(World);
    InitializeEmbers(World);
}

void APoyingBattleAtmosphereActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (DeltaSeconds <= 0.0f)
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    ElapsedTime += DeltaSeconds;

    if (bEnableFireFlicker)
    {
        for (const FFlickerLightEntry& LightEntry : CachedFireLights)
        {
            if (UPointLightComponent* LightComp = LightEntry.LightComponent.Get())
            {
                const float FlickerMultiplier = 0.86f
                    + 0.14f * FMath::Sin(ElapsedTime * 7.3f + LightEntry.PhaseOffset)
                    + 0.08f * FMath::Sin(ElapsedTime * 13.7f + LightEntry.PhaseOffset * 1.9f);
                LightComp->SetIntensity(LightEntry.BaseIntensity * FlickerMultiplier);
            }
        }
    }

    if (bEnableBannerWind)
    {
        for (const FWindBannerEntry& BannerEntry : CachedBanners)
        {
            if (AActor* BannerActor = BannerEntry.BannerActor.Get())
            {
                const float RollSwayDeg = 3.5f * FMath::Sin(ElapsedTime * 2.2f + BannerEntry.PhaseOffset)
                    + 1.0f * FMath::Sin(ElapsedTime * 4.9f + BannerEntry.PhaseOffset * 1.7f);
                const float YawSwayDeg = 2.0f * FMath::Sin(ElapsedTime * 1.6f + BannerEntry.PhaseOffset * 1.3f)
                    + 0.5f * FMath::Sin(ElapsedTime * 3.7f + BannerEntry.PhaseOffset * 0.8f);

                FRotator SwayedRotation = BannerEntry.BaseRotation;
                SwayedRotation.Roll += static_cast<double>(RollSwayDeg);
                SwayedRotation.Yaw += static_cast<double>(YawSwayDeg);
                BannerActor->SetActorRotation(SwayedRotation);
            }
        }
    }

    if (bEnableFloatingEmbers && Embers.Num() > 0)
    {
        const FVector AnchorPos = GetPlayerAnchorLocation(World);
        const FVector SafeWindDir = WindDirection.GetSafeNormal(UE_SMALL_NUMBER, FVector(0.65f, 0.45f, 0.35f).GetSafeNormal());
        const float CylinderRadiusSq = EmberCylinderRadiusCm * EmberCylinderRadiusCm;

        for (FEmberParticle& Ember : Embers)
        {
            Ember.Life += DeltaSeconds;

            const float SwirlAngle = ElapsedTime * 2.4f + Ember.Phase;
            const FVector Turbulence(
                static_cast<double>(FMath::Cos(SwirlAngle) * 42.0f),
                static_cast<double>(FMath::Sin(SwirlAngle * 1.15f) * 42.0f),
                static_cast<double>(FMath::Sin(SwirlAngle * 0.7f + Ember.Phase) * 18.0f));

            const FVector FrameVelocity = Ember.Velocity + SafeWindDir * 115.0 + Turbulence;
            Ember.WorldPos += FrameVelocity * static_cast<double>(DeltaSeconds);

            const FVector OffsetFromAnchor = Ember.WorldPos - AnchorPos;
            const float HorizDistSq = static_cast<float>(
                OffsetFromAnchor.X * OffsetFromAnchor.X + OffsetFromAnchor.Y * OffsetFromAnchor.Y);

            if (Ember.Life >= Ember.MaxLife
                || HorizDistSq > CylinderRadiusSq
                || static_cast<float>(OffsetFromAnchor.Z) > EmberMaxHeightOffsetCm
                || static_cast<float>(OffsetFromAnchor.Z) < EmberMinHeightOffsetCm)
            {
                RespawnEmber(Ember, AnchorPos, false);
            }

            const FVector StreakDir = FrameVelocity.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
            const float LifeRatio = Ember.MaxLife > KINDA_SMALL_NUMBER
                ? FMath::Clamp(Ember.Life / Ember.MaxLife, 0.0f, 1.0f)
                : 0.5f;
            const float FadeEnvelope = FMath::Sin(LifeRatio * UE_PI);
            const float LengthAlpha = 0.5f + 0.5f * FMath::Sin(ElapsedTime * 6.0f + Ember.Phase);
            const float StreakLength = FMath::Lerp(EmberMinStreakLengthCm, EmberMaxStreakLengthCm, LengthAlpha);
            const FVector LineEnd = Ember.WorldPos + StreakDir * static_cast<double>(StreakLength);

            const float Brightness = FMath::Lerp(0.55f, 1.0f, FadeEnvelope);
            const FLinearColor ModulatedColor(
                EmberColor.R * Brightness,
                EmberColor.G * Brightness,
                EmberColor.B * Brightness,
                EmberColor.A);

            DrawDebugLine(
                World,
                Ember.WorldPos,
                LineEnd,
                ModulatedColor.ToFColor(true),
                false,
                EmberLineLifetimeSec,
                0,
                EmberLineThickness);
        }
    }
}

void APoyingBattleAtmosphereActor::DiscoverFireLights(UWorld* World)
{
    CachedFireLights.Reset();
    if (!World)
    {
        return;
    }

    for (TActorIterator<APointLight> It(World); It; ++It)
    {
        APointLight* PointLightActor = *It;
        if (!PointLightActor)
        {
            continue;
        }

        UPointLightComponent* LightComp = Cast<UPointLightComponent>(PointLightActor->GetLightComponent());
        if (!LightComp || LightComp->Mobility != EComponentMobility::Movable)
        {
            continue;
        }

        const FLinearColor Color = LightComp->GetLightColor();
        if (Color.R > Color.B * 1.3f)
        {
            FFlickerLightEntry Entry;
            Entry.LightComponent = LightComp;
            Entry.BaseIntensity = LightComp->Intensity;
            Entry.PhaseOffset = FMath::FRandRange(0.0f, UE_TWO_PI);
            CachedFireLights.Add(Entry);
        }
    }
}

void APoyingBattleAtmosphereActor::DiscoverWindBanners(UWorld* World)
{
    CachedBanners.Reset();
    if (!World)
    {
        return;
    }

    for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
    {
        AStaticMeshActor* StaticMeshActor = *It;
        if (!StaticMeshActor)
        {
            continue;
        }

        UStaticMeshComponent* MeshComp = StaticMeshActor->GetStaticMeshComponent();
        if (!MeshComp || MeshComp->Mobility != EComponentMobility::Movable)
        {
            continue;
        }

        const FString ActorName = StaticMeshActor->GetName();
        bool bIsBannerOrFlag = ActorName.Contains(TEXT("Banner"), ESearchCase::IgnoreCase)
            || ActorName.Contains(TEXT("Flag"), ESearchCase::IgnoreCase);

#if WITH_EDITOR
        if (!bIsBannerOrFlag)
        {
            const FString MeshActorLabel = StaticMeshActor->GetActorLabel();
            bIsBannerOrFlag = MeshActorLabel.Contains(TEXT("Banner"), ESearchCase::IgnoreCase)
                || MeshActorLabel.Contains(TEXT("Flag"), ESearchCase::IgnoreCase);
        }
#endif

        if (bIsBannerOrFlag)
        {
            FWindBannerEntry Entry;
            Entry.BannerActor = StaticMeshActor;
            Entry.BaseRotation = StaticMeshActor->GetActorRotation();
            Entry.PhaseOffset = FMath::FRandRange(0.0f, UE_TWO_PI);
            CachedBanners.Add(Entry);
        }
    }
}

void APoyingBattleAtmosphereActor::InitializeEmbers(UWorld* World)
{
    const int32 ClampedCount = FMath::Max(0, EmberCount);
    Embers.SetNum(ClampedCount);

    if (ClampedCount == 0 || !World)
    {
        return;
    }

    const FVector AnchorPos = GetPlayerAnchorLocation(World);
    for (FEmberParticle& Ember : Embers)
    {
        RespawnEmber(Ember, AnchorPos, true);
    }
}

void APoyingBattleAtmosphereActor::RespawnEmber(FEmberParticle& Ember, const FVector& AnchorPos, bool bInitialSeed) const
{
    const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
    const float Radius = FMath::Sqrt(FMath::FRand()) * EmberCylinderRadiusCm;
    const float HeightOffset = bInitialSeed
        ? FMath::FRandRange(-80.0f, 520.0f)
        : FMath::FRandRange(-120.0f, 180.0f);

    Ember.WorldPos = AnchorPos + FVector(
        static_cast<double>(FMath::Cos(Angle) * Radius),
        static_cast<double>(FMath::Sin(Angle) * Radius),
        static_cast<double>(HeightOffset));

    Ember.Velocity = FVector(
        static_cast<double>(FMath::FRandRange(-35.0f, 35.0f)),
        static_cast<double>(FMath::FRandRange(-35.0f, 35.0f)),
        static_cast<double>(FMath::FRandRange(55.0f, 125.0f)));

    Ember.MaxLife = FMath::FRandRange(3.2f, 6.8f);
    Ember.Life = bInitialSeed ? FMath::FRandRange(0.0f, Ember.MaxLife) : 0.0f;
    Ember.Phase = FMath::FRandRange(0.0f, UE_TWO_PI);
}

FVector APoyingBattleAtmosphereActor::GetPlayerAnchorLocation(const UWorld* World) const
{
    if (World)
    {
        if (const APlayerController* PC = World->GetFirstPlayerController())
        {
            if (const APawn* PlayerPawn = PC->GetPawn())
            {
                return PlayerPawn->GetActorLocation();
            }
        }
    }

    return GetActorLocation();
}
