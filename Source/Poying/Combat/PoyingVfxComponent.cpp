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
        const float CurrentThickness = FMath::Lerp(Ring.Thickness, FMath::Max(1.2f, Ring.Thickness * 0.45f), Alpha);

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
            const FColor BrightCyan(35, 235, 255);
            const FColor IceWhite(190, 252, 255);
            SpawnSparkBurst(ImpactLoc, 8, 50.f, 95.f, 0.14f, BrightCyan, IceWhite, 22.f);
            DrawDebugCircle(
                World,
                ImpactLoc,
                42.f,
                20,
                BrightCyan,
                false,
                0.14f,
                0,
                3.0f,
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

        const int32 RayCount = bIsHeavyHit ? 10 : 7;
        const float MinRayLen = bIsHeavyHit ? 65.f : 48.f;
        const float MaxRayLen = bIsHeavyHit ? 120.f : 88.f;
        const float CoreRadius = bIsHeavyHit ? 26.f : 18.f;
        const FColor GoldSpark(255, 215, 55);
        const FColor OrangeSpark(255, 110, 20);

        SpawnSparkBurst(ImpactLoc, RayCount, MinRayLen, MaxRayLen, 0.14f, GoldSpark, OrangeSpark, CoreRadius);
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
            const FColor BrightGold(255, 212, 48);
            const FColor WarmAmber(255, 165, 30);
            QueueExpandingRing(Center, 40.f, 280.f, 0.25f, BrightGold, 4.8f, 36);
            QueueExpandingRing(Center + FVector(0.f, 0.f, 14.f), 25.f, 195.f, 0.20f, WarmAmber, 3.0f, 28);
            SpawnGroundSparkRays(Center, 8, 130.f, 0.18f, BrightGold, WarmAmber);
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
            const FColor FieryOrangeRed(255, 72, 18);
            const FColor MoltenGold(255, 190, 35);
            const FColor DeepCrimson(235, 32, 16);

            // Vivid fiery flash sphere + bright inner core.
            DrawDebugSphere(World, BlastCenter, 135.f, 18, FieryOrangeRed, false, 0.35f, 0, 3.5f);
            DrawDebugSphere(World, BlastCenter, 68.f, 14, MoltenGold, false, 0.22f, 0, 3.0f);

            // Dual expanding shockwave rings (325cm radius, 0.35s duration).
            QueueExpandingRing(BlastCenter, 55.f, 325.f, 0.35f, FieryOrangeRed, 5.5f, 40);
            QueueExpandingRing(BlastCenter + FVector(0.f, 0.f, 24.f), 40.f, 275.f, 0.35f, MoltenGold, 4.0f, 36);

            // Radial ember rays bursting from the blast.
            SpawnSparkBurst(BlastCenter, 10, 120.f, 240.f, 0.30f, FieryOrangeRed, DeepCrimson, 0.f);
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

        const FColor Crimson(225, 32, 42);
        const FColor ImperialGold(255, 205, 52);

        QueueExpandingRing(FeetLoc, 45.f, OuterRadius, RingDuration, Crimson, 5.2f, 38);
        QueueExpandingRing(FeetLoc + FVector(0.f, 0.f, 8.f), 30.f, InnerRadius, RingDuration * 0.85f, ImperialGold, 3.6f, 32);
        SpawnGroundSparkRays(FeetLoc, bIsMusou ? 10 : 8, bIsMusou ? 190.f : 145.f, 0.20f, Crimson, ImperialGold);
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
        DrawDebugSphere(World, Origin, CoreRadius, 10, PrimaryColor, false, FMath::Min(Duration, 0.11f), 0, 2.4f);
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
        const FVector Start = Origin + Dir * 8.f;
        const FVector End = Origin + Dir * RayLen;
        const FColor& RayColor = (i % 2 == 0) ? PrimaryColor : SecondaryColor;
        const float Thickness = (i % 2 == 0) ? 3.2f : 2.3f;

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

        DrawDebugLine(World, Start, End, Color, false, Duration, 0, 3.0f);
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
