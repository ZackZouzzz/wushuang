#include "Combat/PoyingVfxComponent.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

UPoyingVfxComponent::UPoyingVfxComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UPoyingVfxComponent::BeginPlay()
{
    Super::BeginPlay();

    if (AActor* Owner = GetOwner())
    {
        CombatComp = Owner->FindComponentByClass<UPoyingCombatComponent>();
        if (CombatComp.IsValid())
        {
            CombatComp->OnHitConfirmed.AddDynamic(this, &UPoyingVfxComponent::HandleHitConfirmed);
            CombatComp->OnCalloutTriggered.AddDynamic(this, &UPoyingVfxComponent::HandleCalloutTriggered);
            CombatComp->OnSwingStarted.AddDynamic(this, &UPoyingVfxComponent::HandleSwingStarted);
        }
    }
}

void UPoyingVfxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (CombatComp.IsValid())
    {
        CombatComp->OnHitConfirmed.RemoveDynamic(this, &UPoyingVfxComponent::HandleHitConfirmed);
        CombatComp->OnCalloutTriggered.RemoveDynamic(this, &UPoyingVfxComponent::HandleCalloutTriggered);
        CombatComp->OnSwingStarted.RemoveDynamic(this, &UPoyingVfxComponent::HandleSwingStarted);
    }

    ActiveRings.Reset();
    Super::EndPlay(EndPlayReason);
}

void UPoyingVfxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    UWorld* World = GetWorld();
    if (!World || ActiveRings.IsEmpty())
    {
        SetComponentTickEnabled(false);
        return;
    }

    const float FrameLifeTime = FMath::Max(DeltaTime * 1.35f, 0.02f);

    for (int32 Index = ActiveRings.Num() - 1; Index >= 0; --Index)
    {
        FExpandingRing& Ring = ActiveRings[Index];
        Ring.Elapsed += DeltaTime;

        const float Alpha = Ring.Duration > KINDA_SMALL_NUMBER
            ? FMath::Clamp(Ring.Elapsed / Ring.Duration, 0.f, 1.f)
            : 1.f;
        const float EasedAlpha = FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.2f);
        const float CurrentRadius = FMath::Lerp(Ring.StartRadius, Ring.EndRadius, EasedAlpha);
        const float CurrentThickness = FMath::Lerp(Ring.Thickness, FMath::Max(0.8f, Ring.Thickness * 0.45f), Alpha);

        DrawDebugCircle(
            World,
            Ring.Center,
            CurrentRadius,
            Ring.Segments,
            Ring.Color,
            false,
            FrameLifeTime,
            0,
            CurrentThickness,
            FVector::ForwardVector,
            FVector::RightVector,
            false);

        if (Ring.Elapsed >= Ring.Duration)
        {
            ActiveRings.RemoveAtSwap(Index);
        }
    }

    if (ActiveRings.IsEmpty())
    {
        SetComponentTickEnabled(false);
    }
}

void UPoyingVfxComponent::HandleHitConfirmed(AActor* Target, int32 Damage, bool bBlocked)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const AActor* Owner = GetOwner();
    FVector ImpactLoc = FVector::ZeroVector;
    if (Target)
    {
        ImpactLoc = Target->GetActorLocation() + FVector(0.f, 0.f, 28.f);
    }
    else if (Owner)
    {
        ImpactLoc = Owner->GetActorLocation() + Owner->GetActorForwardVector() * 90.f + FVector(0.f, 0.f, 28.f);
    }

    LastImpactLocation = ImpactLoc;
    LastImpactTimeSeconds = World->GetTimeSeconds();

    if (bBlocked)
    {
        if (ShieldSparkFX)
        {
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ShieldSparkFX.Get(), ImpactLoc, FRotator::ZeroRotator);
            return;
        }

        if (bEnableDebugFallbackVfx)
        {
            const FColor BrightCyan(64, 238, 255);
            const FColor IceWhite(220, 252, 255);
            SpawnSparkBurst(ImpactLoc, 7, 30.f, 52.f, 0.12f, BrightCyan, IceWhite, 11.f);
            DrawDebugCircle(
                World,
                ImpactLoc,
                34.f,
                20,
                BrightCyan,
                false,
                0.12f,
                0,
                1.8f,
                FVector::ForwardVector,
                FVector::RightVector,
                false);
        }
        return;
    }

    if (HitSparkFX)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, HitSparkFX.Get(), ImpactLoc, FRotator::ZeroRotator);
        return;
    }

    if (bEnableDebugFallbackVfx)
    {
        bool bIsHeavyHit = (Damage >= 2);
        if (CombatComp.IsValid())
        {
            const EPoyingMoveType CurrentMove = CombatComp->GetCurrentMove();
            if (CurrentMove == EPoyingMoveType::Lift ||
                CurrentMove == EPoyingMoveType::Sweep ||
                CurrentMove == EPoyingMoveType::Whirl ||
                CurrentMove == EPoyingMoveType::AirSlam ||
                CurrentMove == EPoyingMoveType::Musou ||
                CurrentMove == EPoyingMoveType::C3_Rush ||
                CurrentMove == EPoyingMoveType::C5_LaunchWave ||
                CurrentMove == EPoyingMoveType::C6_Finisher)
            {
                bIsHeavyHit = true;
            }
        }

        const int32 RayCount = bIsHeavyHit ? 9 : 6;
        const float MinRayLen = bIsHeavyHit ? 40.f : 35.f;
        const float MaxRayLen = bIsHeavyHit ? 65.f : 52.f;
        const float CoreRadius = bIsHeavyHit ? 14.f : 10.f;
        const FColor WhiteGoldSpark(255, 248, 220);
        const FColor SharpGoldSpark(255, 208, 72);

        SpawnSparkBurst(ImpactLoc, RayCount, MinRayLen, MaxRayLen, 0.12f, WhiteGoldSpark, SharpGoldSpark, CoreRadius);
    }
}

void UPoyingVfxComponent::HandleCalloutTriggered(EPoyingCalloutType Callout, float Duration)
{
    UWorld* World = GetWorld();
    const AActor* Owner = GetOwner();
    if (!World || !Owner)
    {
        return;
    }

    switch (Callout)
    {
    case EPoyingCalloutType::GuardBreak:
    case EPoyingCalloutType::Parry:
    {
        const FVector Center = GetOwnerFeetLocation() + FVector(0.f, 0.f, 22.f);
        if (ShockwaveFX)
        {
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ShockwaveFX.Get(), Center, FRotator::ZeroRotator);
            return;
        }

        if (bEnableDebugFallbackVfx)
        {
            const FColor BrightGold(255, 232, 128);
            const FColor WarmAmber(245, 182, 64);
            QueueExpandingRing(Center, 36.f, 245.f, 0.24f, BrightGold, 2.2f, 36);
            QueueExpandingRing(Center + FVector(0.f, 0.f, 10.f), 24.f, 175.f, 0.19f, WarmAmber, 1.8f, 28);
            SpawnGroundSparkRays(Center, 7, 78.f, 0.16f, BrightGold, WarmAmber);
        }
        break;
    }

    case EPoyingCalloutType::Explosion:
    {
        const bool bHasRecentImpact = (World->GetTimeSeconds() - LastImpactTimeSeconds) <= 0.35;
        const FVector BlastCenter = bHasRecentImpact
            ? LastImpactLocation
            : (Owner->GetActorLocation() + Owner->GetActorForwardVector() * 140.f);

        if (ExplosionFX)
        {
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ExplosionFX.Get(), BlastCenter, FRotator::ZeroRotator);
            return;
        }

        if (bEnableDebugFallbackVfx)
        {
            const FColor FieryCrimson(230, 68, 36);
            const FColor MoltenGold(255, 214, 96);
            const FColor DeepCrimson(195, 36, 28);

            // Crisp fiery flash sphere + bright inner core.
            DrawDebugSphere(World, BlastCenter, 105.f, 16, FieryCrimson, false, 0.30f, 0, 2.0f);
            DrawDebugSphere(World, BlastCenter, 52.f, 12, MoltenGold, false, 0.20f, 0, 1.6f);

            // Dual expanding shockwave rings with slim cinematic profile.
            QueueExpandingRing(BlastCenter, 48.f, 295.f, 0.32f, FieryCrimson, 2.4f, 40);
            QueueExpandingRing(BlastCenter + FVector(0.f, 0.f, 18.f), 36.f, 240.f, 0.30f, MoltenGold, 1.9f, 36);

            // Radial ember rays bursting from the blast.
            SpawnSparkBurst(BlastCenter, 9, 68.f, 130.f, 0.26f, MoltenGold, DeepCrimson, 0.f);
        }
        break;
    }

    default:
        break;
    }
}

void UPoyingVfxComponent::HandleSwingStarted(EPoyingMoveType MoveType)
{
    if (MoveType != EPoyingMoveType::C5_LaunchWave &&
        MoveType != EPoyingMoveType::C6_Finisher &&
        MoveType != EPoyingMoveType::AirSlam &&
        MoveType != EPoyingMoveType::Musou)
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const FVector FeetLoc = GetOwnerFeetLocation();
    if (ShockwaveFX)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ShockwaveFX.Get(), FeetLoc, FRotator::ZeroRotator);
        return;
    }

    if (bEnableDebugFallbackVfx)
    {
        const bool bIsMusou = (MoveType == EPoyingMoveType::Musou);
        const float OuterRadius = bIsMusou ? 340.f : 265.f;
        const float InnerRadius = bIsMusou ? 250.f : 190.f;
        const float RingDuration = bIsMusou ? 0.32f : 0.26f;

        const FColor Crimson(218, 46, 54);
        const FColor ImperialGold(255, 222, 98);

        QueueExpandingRing(FeetLoc, 40.f, OuterRadius, RingDuration, Crimson, bIsMusou ? 2.4f : 2.1f, 38);
        QueueExpandingRing(FeetLoc + FVector(0.f, 0.f, 6.f), 28.f, InnerRadius, RingDuration * 0.85f, ImperialGold, 1.8f, 32);
        SpawnGroundSparkRays(FeetLoc, bIsMusou ? 9 : 7, bIsMusou ? 115.f : 86.f, 0.18f, ImperialGold, Crimson);
    }
}

void UPoyingVfxComponent::SpawnSparkBurst(
    const FVector& Origin,
    int32 RayCount,
    float MinLength,
    float MaxLength,
    float Duration,
    const FColor& PrimaryColor,
    const FColor& SecondaryColor,
    float CoreRadius) const
{
    UWorld* World = GetWorld();
    if (!World || RayCount <= 0)
    {
        return;
    }

    if (CoreRadius > KINDA_SMALL_NUMBER)
    {
        DrawDebugSphere(World, Origin, CoreRadius, 10, PrimaryColor, false, FMath::Min(Duration, 0.09f), 0, 1.5f);
    }

    const float BaseAngleOffset = FMath::FRandRange(0.f, TWO_PI);
    const float AngleStep = TWO_PI / static_cast<float>(RayCount);

    for (int32 i = 0; i < RayCount; ++i)
    {
        const float YawRad = BaseAngleOffset + AngleStep * static_cast<float>(i) + FMath::FRandRange(-0.22f, 0.22f);
        const float PitchRad = FMath::FRandRange(-0.55f, 0.75f);
        const float CosPitch = FMath::Cos(PitchRad);

        const FVector Dir(
            FMath::Cos(YawRad) * CosPitch,
            FMath::Sin(YawRad) * CosPitch,
            FMath::Sin(PitchRad));

        const float RayLen = FMath::FRandRange(MinLength, MaxLength);
        const FVector Start = Origin + Dir * 6.f;
        const FVector End = Origin + Dir * RayLen;
        const FColor& RayColor = (i % 2 == 0) ? PrimaryColor : SecondaryColor;
        const float Thickness = (i % 2 == 0) ? 2.2f : 1.5f;

        DrawDebugLine(World, Start, End, RayColor, false, Duration, 0, Thickness);
    }
}

void UPoyingVfxComponent::SpawnGroundSparkRays(
    const FVector& FeetOrigin,
    int32 RayCount,
    float Length,
    float Duration,
    const FColor& PrimaryColor,
    const FColor& SecondaryColor) const
{
    UWorld* World = GetWorld();
    if (!World || RayCount <= 0)
    {
        return;
    }

    const float BaseAngle = FMath::FRandRange(0.f, TWO_PI);
    const float AngleStep = TWO_PI / static_cast<float>(RayCount);

    for (int32 i = 0; i < RayCount; ++i)
    {
        const float Angle = BaseAngle + AngleStep * static_cast<float>(i);
        const FVector RadialDir(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
        const FVector Start = FeetOrigin + RadialDir * 24.f;
        const FVector End = FeetOrigin + RadialDir * FMath::FRandRange(Length * 0.78f, Length * 1.12f) + FVector(0.f, 0.f, FMath::FRandRange(6.f, 24.f));
        const FColor& Color = (i % 2 == 0) ? PrimaryColor : SecondaryColor;
        const float Thickness = (i % 2 == 0) ? 2.0f : 1.5f;

        DrawDebugLine(World, Start, End, Color, false, Duration, 0, Thickness);
    }
}

void UPoyingVfxComponent::QueueExpandingRing(
    const FVector& Center,
    float StartRadius,
    float EndRadius,
    float Duration,
    const FColor& Color,
    float Thickness,
    int32 Segments)
{
    if (UWorld* World = GetWorld())
    {
        // Immediate frame-0 ring so the burst is crisp even on the first impact frame.
        DrawDebugCircle(
            World,
            Center,
            StartRadius,
            Segments,
            Color,
            false,
            0.05f,
            0,
            Thickness,
            FVector::ForwardVector,
            FVector::RightVector,
            false);
    }

    FExpandingRing NewRing;
    NewRing.Center = Center;
    NewRing.StartRadius = StartRadius;
    NewRing.EndRadius = EndRadius;
    NewRing.Elapsed = 0.f;
    NewRing.Duration = FMath::Max(Duration, 0.05f);
    NewRing.Thickness = Thickness;
    NewRing.Segments = Segments;
    NewRing.Color = Color;

    ActiveRings.Add(NewRing);
    SetComponentTickEnabled(true);
}

FVector UPoyingVfxComponent::GetOwnerFeetLocation() const
{
    const AActor* Owner = GetOwner();
    if (!Owner)
    {
        return FVector::ZeroVector;
    }

    float HalfHeight = 88.f;
    if (const ACharacter* CharOwner = Cast<ACharacter>(Owner))
    {
        if (const UCapsuleComponent* Capsule = CharOwner->GetCapsuleComponent())
        {
            HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
        }
    }

    return Owner->GetActorLocation() - FVector(0.f, 0.f, HalfHeight - 6.f);
}
