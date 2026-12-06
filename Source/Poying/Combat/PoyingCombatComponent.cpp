#include "Combat/PoyingCombatComponent.h"
#include "Animation/AnimInstance.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingBladeTraceComponent.h"
#include "Combat/PoyingBoonComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/PoyingMoveRules.h"
#include "DrawDebugHelpers.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "World/PoyingDestructibleProp.h"
#include "World/PoyingProjectile.h"

UPoyingCombatComponent::UPoyingCombatComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

void UPoyingCombatComponent::BeginPlay()
{
    Super::BeginPlay();

    HeroOwner = Cast<APoyingHeroCharacter>(GetOwner());
    if (AActor* Owner = GetOwner())
    {
        BladeTrace = Owner->FindComponentByClass<UPoyingBladeTraceComponent>();
        BoonComp = Owner->FindComponentByClass<UPoyingBoonComponent>();
        if (BladeTrace.IsValid())
        {
            BladeTrace->OnBladeHitActor.AddDynamic(this, &UPoyingCombatComponent::HandleBladeHitActor);
        }
    }
}

void UPoyingCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    const float RealDelta = static_cast<float>(FApp::GetDeltaTime());
    if (KillCamRemainingRealSeconds > 0.f)
    {
        KillCamRemainingRealSeconds -= RealDelta;
        if (KillCamRemainingRealSeconds <= 0.f)
        {
            KillCamRemainingRealSeconds = 0.f;
            UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
        }
    }

    if (ComboTimerRemaining > 0.f)
    {
        ComboTimerRemaining = FMath::Max(0.f, ComboTimerRemaining - DeltaTime);
        if (ComboTimerRemaining <= 0.f)
        {
            ComboCount = 0;
        }
    }

    if (JustDodgeSurgeTimer > 0.f)
    {
        JustDodgeSurgeTimer = FMath::Max(0.f, JustDodgeSurgeTimer - DeltaTime);
    }

    if (CurrentMove != EPoyingMoveType::Idle)
    {
        PrevMoveElapsed = MoveElapsedSeconds;
        MoveElapsedSeconds += DeltaTime;
        if (bUsingFallbackMoveTimer)
        {
            TickFallbackMove(DeltaTime);
        }
    }

    if (QueuedInput != EPoyingCombatInput::None)
    {
        if (CanConsumeQueuedInputNow())
        {
            const EPoyingCombatInput NextInput = QueuedInput;
            QueuedInput = EPoyingCombatInput::None;
            InputBufferRemaining = 0.f;
            ExecuteMove(NextInput);
        }
        else
        {
            InputBufferRemaining -= DeltaTime;
            if (InputBufferRemaining <= 0.f)
            {
                QueuedInput = EPoyingCombatInput::None;
                InputBufferRemaining = 0.f;
            }
        }
    }
}

void UPoyingCombatComponent::SetActiveWeaponData(UPoyingWeaponDataAsset* NewWeaponData)
{
    ActiveWeaponData = NewWeaponData;
}

void UPoyingCombatComponent::QueueCombatInput(EPoyingCombatInput InputKey)
{
    if (InputKey == EPoyingCombatInput::None)
    {
        return;
    }
    if (InputKey == EPoyingCombatInput::Musou && MusouGauge < MaxMusou)
    {
        return;
    }

    QueuedInput = InputKey;
    InputBufferRemaining = InputBufferDuration;

    if (CanConsumeQueuedInputNow())
    {
        QueuedInput = EPoyingCombatInput::None;
        InputBufferRemaining = 0.f;
        ExecuteMove(InputKey);
    }
}

void UPoyingCombatComponent::SetComboWindowOpen(bool bOpen)
{
    bComboWindowOpen = bOpen;
    if (bComboWindowOpen && QueuedInput != EPoyingCombatInput::None && CanConsumeQueuedInputNow())
    {
        const EPoyingCombatInput NextInput = QueuedInput;
        QueuedInput = EPoyingCombatInput::None;
        InputBufferRemaining = 0.f;
        ExecuteMove(NextInput);
    }
}

void UPoyingCombatComponent::OnMoveMontageEnded()
{
    CurrentMove = EPoyingMoveType::Idle;
    MoveElapsedSeconds = 0.f;
    PrevMoveElapsed = 0.f;
    FallbackMusouPhase = -1;
    bComboWindowOpen = false;
    bSteeringWindowOpen = false;
    bSurgeActive = false;
    bUsingFallbackMoveTimer = false;
    FallbackStruckActors.Reset();
    if (BladeTrace.IsValid())
    {
        BladeTrace->EndBladeSweep();
    }
}

bool UPoyingCombatComponent::CanConsumeQueuedInputNow() const
{
    if (CurrentMove == EPoyingMoveType::Idle)
    {
        return true;
    }
    if (QueuedInput == EPoyingCombatInput::Musou && MusouGauge >= MaxMusou && CurrentMove != EPoyingMoveType::Musou)
    {
        return true;
    }
    if (QueuedInput == EPoyingCombatInput::Guard && CurrentMove != EPoyingMoveType::Musou && CurrentMove != EPoyingMoveType::Dodge)
    {
        return true;
    }
    if (bComboWindowOpen)
    {
        return true;
    }

    const camp::HeroStyle Style = (HeroOwner.IsValid() && HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;

    return camp::canConsumeQueuedInput(
        ToCoreMove(CurrentMove),
        ToCoreKey(QueuedInput),
        MoveElapsedSeconds,
        CurrentSwingHits,
        MusouGauge,
        MaxMusou,
        Style);
}

void UPoyingCombatComponent::ExecuteMove(EPoyingCombatInput InputKey)
{
    const camp::Move NextCoreMove = camp::resolveComboMove(ToCoreMove(CurrentMove), ToCoreKey(InputKey), HasAirborneEnemyNearby());
    CurrentMove = FromCoreMove(NextCoreMove);
    MoveElapsedSeconds = 0.f;
    PrevMoveElapsed = 0.f;
    CurrentSwingHits = 0;
    FallbackMusouPhase = -1;
    CurrentSwingHitstopUsedSec = 0.f;
    bFrozenOnceThisSwing = false;
    bComboWindowOpen = false;
    bSteeringWindowOpen = false;
    bSurgeActive = false;
    bUsingFallbackMoveTimer = false;
    FallbackStruckActors.Reset();

    if (CurrentMove == EPoyingMoveType::Musou)
    {
        MusouGauge = 0.f;
    }
    else if (CurrentMove == EPoyingMoveType::AirSlam)
    {
        OnCalloutTriggered.Broadcast(EPoyingCalloutType::AirSlam, 0.95f);
        if (JustDodgeSurgeTimer > 0.f)
        {
            bSurgeActive = true;
            JustDodgeSurgeTimer = 0.f;
        }
    }
    else if (CurrentMove != EPoyingMoveType::Dodge && CurrentMove != EPoyingMoveType::Guard)
    {
        if (JustDodgeSurgeTimer > 0.f)
        {
            bSurgeActive = true;
            JustDodgeSurgeTimer = 0.f;
        }
    }

    // Soft-lock or hard-lock snap on attack startup (never snap on dodge or guard)
    if (HeroOwner.IsValid() && CurrentMove != EPoyingMoveType::Dodge && CurrentMove != EPoyingMoveType::Guard)
    {
        AActor* SnapTarget = HeroOwner->GetHardLockTarget();
        if (!SnapTarget)
        {
            SnapTarget = HeroOwner->FindSoftLockTarget(420.f, 55.f);
        }
        if (SnapTarget)
        {
            const FVector ToTarget = (SnapTarget->GetActorLocation() - HeroOwner->GetActorLocation()).GetSafeNormal2D();
            if (!ToTarget.IsNearlyZero())
            {
                HeroOwner->SetActorRotation(ToTarget.Rotation());
            }
        }
    }

    if (HeroOwner.IsValid() && CurrentMove == EPoyingMoveType::Dodge)
    {
        FVector DodgeInput = HeroOwner->GetPendingMovementInputVector().GetSafeNormal2D();
        if (DodgeInput.IsNearlyZero())
        {
            DodgeInput = HeroOwner->GetLastMovementInputVector().GetSafeNormal2D();
        }
        if (DodgeInput.IsNearlyZero())
        {
            DodgeInput = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
        }
        FallbackDodgeDir = DodgeInput.IsNearlyZero() ? FVector::ForwardVector : DodgeInput;
        HeroOwner->SetActorRotation(FallbackDodgeDir.Rotation());
    }

    if (BladeTrace.IsValid())
    {
        BladeTrace->ResetHitDeduplication();
    }

    // Play configured Animation Montage if present; otherwise activate Montage-less fallback timer
    bool bPlayedMontage = false;
    if (ActiveWeaponData && HeroOwner.IsValid() && HeroOwner->GetMesh())
    {
        if (UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData->FindMove(CurrentMove))
        {
            if (MoveAsset->Montage)
            {
                if (UAnimInstance* AnimInst = HeroOwner->GetMesh()->GetAnimInstance())
                {
                    const float SpeedScale = BoonComp.IsValid() ? BoonComp->GetAttackSpeedScale(ComboCount) : 1.f;
                    const float PlayedLength = AnimInst->Montage_Play(MoveAsset->Montage, MoveAsset->PlayRate * SpeedScale);
                    bPlayedMontage = (PlayedLength > 0.f);
                }
            }
        }
    }
    bUsingFallbackMoveTimer = !bPlayedMontage;
}

void UPoyingCombatComponent::TickFallbackMove(float DeltaTime)
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid() || CurrentMove == EPoyingMoveType::Idle)
    {
        return;
    }

    const camp::Move CoreMove = ToCoreMove(CurrentMove);
    const camp::HeroStyle CoreStyle = (HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;

    if (CurrentMove == EPoyingMoveType::Dodge)
    {
        const FVector MoveDir = FallbackDodgeDir.IsNearlyZero()
            ? HeroOwner->GetActorForwardVector().GetSafeNormal2D()
            : FallbackDodgeDir;
        HeroOwner->AddActorWorldOffset(MoveDir * (880.f * DeltaTime), true);
        if (MoveElapsedSeconds >= 0.24f)
        {
            OnMoveMontageEnded();
        }
        return;
    }

    if (CurrentMove == EPoyingMoveType::Guard)
    {
        const FVector HeroOrigin = HeroOwner->GetActorLocation() + FVector(0.f, 0.f, 55.f);
        const FVector Forward = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
        const FVector Right = HeroOwner->GetActorRightVector().GetSafeNormal2D();
        constexpr int32 ArcSegments = 8;
        constexpr float HalfArcRad = 0.96f;
        constexpr float ShieldRadiusCm = 95.f;
        const FColor ShieldColor(70, 225, 255);

        for (int32 i = 0; i < ArcSegments; ++i)
        {
            const float A0 = FMath::Lerp(-HalfArcRad, HalfArcRad, static_cast<float>(i) / static_cast<float>(ArcSegments));
            const float A1 = FMath::Lerp(-HalfArcRad, HalfArcRad, static_cast<float>(i + 1) / static_cast<float>(ArcSegments));
            const FVector P0 = HeroOrigin + (Forward * FMath::Cos(A0) + Right * FMath::Sin(A0)) * ShieldRadiusCm;
            const FVector P1 = HeroOrigin + (Forward * FMath::Cos(A1) + Right * FMath::Sin(A1)) * ShieldRadiusCm;
            DrawDebugLine(World, P0, P1, ShieldColor, false, 0.04f, 0, 3.0f);
        }

        if (MoveElapsedSeconds >= 0.42f)
        {
            OnMoveMontageEnded();
        }
        return;
    }

    if (CurrentMove == EPoyingMoveType::Musou)
    {
        const camp::Swing TotalSwing = camp::swing(camp::Move::Musou, CoreStyle);
        const int32 TotalPhases = camp::musouPhaseCount(CoreStyle);
        const float PhaseLen = camp::musouPhaseLen(CoreStyle);
        const float RushEnd = TotalSwing.prep + TotalSwing.active - PhaseLen;

        if (MoveElapsedSeconds >= TotalSwing.prep && MoveElapsedSeconds < RushEnd)
        {
            const float RushSpeedCm = (CoreStyle == camp::HeroStyle::TwinHalberd) ? 470.f : 410.f;
            HeroOwner->AddActorWorldOffset(HeroOwner->GetActorForwardVector().GetSafeNormal2D() * (RushSpeedCm * DeltaTime), true);
        }

        if (MoveElapsedSeconds >= TotalSwing.prep && PrevMoveElapsed <= TotalSwing.prep + TotalSwing.active)
        {
            const int32 Phase = FMath::Clamp(FMath::FloorToInt((MoveElapsedSeconds - TotalSwing.prep) / PhaseLen), 0, TotalPhases - 1);
            if (Phase != FallbackMusouPhase)
            {
                FallbackMusouPhase = Phase;
                bFrozenOnceThisSwing = false;
                FallbackStruckActors.Reset();
            }

            const float SliceStart = TotalSwing.prep + static_cast<float>(Phase) * PhaseLen;
            const camp::Swing Slice = camp::musouSlice(Phase, CoreStyle);
            const float SafeSliceActive = FMath::Max(Slice.active, 0.001f);
            const float AlphaPrev = FMath::Clamp((PrevMoveElapsed - SliceStart) / SafeSliceActive, 0.f, 1.f);
            const float AlphaCurr = FMath::Clamp((MoveElapsedSeconds - SliceStart) / SafeSliceActive, 0.f, 1.f);
            const float PrevAng = FMath::Lerp(Slice.start, Slice.end, AlphaPrev);
            const float CurrAng = FMath::Lerp(Slice.start, Slice.end, AlphaCurr);
            const FColor MusouColor(255, 245, 190);

            if (Phase == TotalPhases - 1)
            {
                PerformFallbackSweepArc(Slice, -camp::pi - 0.2f, camp::pi + 0.2f, MusouColor, PrevAng, CurrAng);
            }
            else
            {
                const float Lo = FMath::Min(PrevAng, CurrAng) - 0.24f;
                const float Hi = FMath::Max(PrevAng, CurrAng) + 0.24f;
                PerformFallbackSweepArc(Slice, Lo, Hi, MusouColor, PrevAng, CurrAng);
            }
        }

        if (MoveElapsedSeconds >= TotalSwing.prep + TotalSwing.active + TotalSwing.recover)
        {
            OnMoveMontageEnded();
        }
        return;
    }

    // Normal attacks: Light, Return, Chop, Lift, Sweep, Whirl, AirSlam
    const camp::Swing SwingData = camp::swing(CoreMove, CoreStyle);
    const float StepSpeedCm = bSurgeActive
        ? 820.f
        : (CurrentMove == EPoyingMoveType::AirSlam)
            ? 320.f
            : (CurrentMove == EPoyingMoveType::Chop)
                ? ((CoreStyle == camp::HeroStyle::TwinHalberd) ? 230.f : 155.f)
                : (CurrentMove == EPoyingMoveType::Whirl)
                    ? 115.f
                    : 63.f;

    if (MoveElapsedSeconds < SwingData.prep + SwingData.active)
    {
        HeroOwner->AddActorWorldOffset(HeroOwner->GetActorForwardVector().GetSafeNormal2D() * (StepSpeedCm * DeltaTime), true);
    }

    if (MoveElapsedSeconds >= SwingData.prep && PrevMoveElapsed <= SwingData.prep + SwingData.active)
    {
        const float SafeActive = FMath::Max(SwingData.active, 0.001f);
        const float AlphaPrev = FMath::Clamp((PrevMoveElapsed - SwingData.prep) / SafeActive, 0.f, 1.f);
        const float AlphaCurr = FMath::Clamp((MoveElapsedSeconds - SwingData.prep) / SafeActive, 0.f, 1.f);
        const float PrevAng = FMath::Lerp(SwingData.start, SwingData.end, AlphaPrev);
        const float CurrAng = FMath::Lerp(SwingData.start, SwingData.end, AlphaCurr);
        const float Lo = FMath::Min(PrevAng, CurrAng) - 0.15f;
        const float Hi = FMath::Max(PrevAng, CurrAng) + 0.15f;

        const bool bIsHeavyStyle =
            CurrentMove == EPoyingMoveType::Lift ||
            CurrentMove == EPoyingMoveType::Sweep ||
            CurrentMove == EPoyingMoveType::Whirl ||
            CurrentMove == EPoyingMoveType::AirSlam;
        const FColor TrailColor = bIsHeavyStyle
            ? FColor(255, 75, 25)
            : FColor(255, 210, 65);

        PerformFallbackSweepArc(SwingData, Lo, Hi, TrailColor, PrevAng, CurrAng);
    }

    if (MoveElapsedSeconds >= SwingData.prep + SwingData.active + SwingData.recover)
    {
        OnMoveMontageEnded();
    }
}

void UPoyingCombatComponent::PerformFallbackSweepArc(
    const camp::Swing& SwingData,
    float LoRad,
    float HiRad,
    const FColor& TrailColor,
    float PrevAngleRad,
    float CurrAngleRad)
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid())
    {
        return;
    }

    const FVector HeroLoc = HeroOwner->GetActorLocation();
    const FVector HeroOrigin = HeroLoc + FVector(0.f, 0.f, 45.f);
    const FVector Forward = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
    const FVector Right = HeroOwner->GetActorRightVector().GetSafeNormal2D();
    const float ReachCm = SwingData.reach * 100.f;
    const double MaxDistSq = FMath::Square(static_cast<double>(ReachCm + 35.f));

    // Draw vivid 3D blade slash trail
    const FVector PrevDir = (Forward * FMath::Cos(PrevAngleRad) + Right * FMath::Sin(PrevAngleRad)).GetSafeNormal2D();
    const FVector CurrDir = (Forward * FMath::Cos(CurrAngleRad) + Right * FMath::Sin(CurrAngleRad)).GetSafeNormal2D();
    const FVector PrevTip = HeroOrigin + PrevDir * ReachCm;
    const FVector BladeTip = HeroOrigin + CurrDir * ReachCm;

    DrawDebugLine(World, HeroOrigin, BladeTip, TrailColor, false, 0.16f, 0, 4.0f);
    if (!PrevTip.Equals(BladeTip, 1.f))
    {
        DrawDebugLine(World, PrevTip, BladeTip, TrailColor, false, 0.16f, 0, 4.0f);
    }

    auto IsWithinArc = [](float RelAngle, float MinRad, float MaxRad) -> bool
    {
        constexpr float TwoPi = 2.f * camp::pi;
        return (RelAngle >= MinRad && RelAngle <= MaxRad) ||
               (RelAngle + TwoPi >= MinRad && RelAngle + TwoPi <= MaxRad) ||
               (RelAngle - TwoPi >= MinRad && RelAngle - TwoPi <= MaxRad);
    };

    auto TestAndStrike = [&](AActor* Target, float ExtraArcRad)
    {
        if (!Target || FallbackStruckActors.Contains(Target))
        {
            return;
        }

        const FVector TargetLoc = Target->GetActorLocation();
        const FVector Delta = TargetLoc - HeroLoc;
        const double DistSq2D = Delta.SizeSquared2D();
        if (DistSq2D > MaxDistSq)
        {
            return;
        }

        if (DistSq2D > 1.0)
        {
            const FVector DeltaDir = Delta.GetSafeNormal2D();
            const float RelAngle = static_cast<float>(FMath::Atan2(
                FVector::DotProduct(DeltaDir, Right),
                FVector::DotProduct(DeltaDir, Forward)));
            if (!IsWithinArc(RelAngle, LoRad - ExtraArcRad, HiRad + ExtraArcRad))
            {
                return;
            }
        }

        FHitResult WallHit;
        FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PoyingFallbackSweepWallCheck), false, HeroOwner.Get());
        QueryParams.AddIgnoredActor(Target);
        const FVector TraceStart = HeroLoc + FVector(0.f, 0.f, 50.f);
        const FVector TraceEnd = TargetLoc + FVector(0.f, 0.f, 50.f);
        if (World->LineTraceSingleByChannel(WallHit, TraceStart, TraceEnd, ECC_Visibility, QueryParams))
        {
            return;
        }

        FallbackStruckActors.Add(Target);

        FHitResult DummyHit;
        DummyHit.ImpactPoint = TargetLoc + FVector(0.f, 0.f, 45.f);
        DummyHit.Location = DummyHit.ImpactPoint;
        DummyHit.ImpactNormal = (HeroLoc - TargetLoc).GetSafeNormal2D();
        HandleBladeHitActor(Target, DummyHit);
    };

    TArray<AActor*> Candidates;

    for (TActorIterator<APoyingProjectile> It(World); It; ++It)
    {
        if (APoyingProjectile* Arrow = *It; Arrow && Arrow->IsActiveProjectile())
        {
            Candidates.Add(Arrow);
        }
    }
    for (AActor* Candidate : Candidates)
    {
        TestAndStrike(Candidate, 0.28f);
    }

    Candidates.Reset();
    for (TActorIterator<APoyingDestructibleProp> It(World); It; ++It)
    {
        if (APoyingDestructibleProp* Prop = *It; Prop && Prop->IsIntact())
        {
            Candidates.Add(Prop);
        }
    }
    for (AActor* Candidate : Candidates)
    {
        TestAndStrike(Candidate, 0.f);
    }

    Candidates.Reset();
    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        if (APoyingEnemyCharacter* Enemy = *It; Enemy && Enemy->IsAlive())
        {
            Candidates.Add(Enemy);
        }
    }
    for (AActor* Candidate : Candidates)
    {
        TestAndStrike(Candidate, 0.f);
    }
}

void UPoyingCombatComponent::HandleBladeHitActor(AActor* HitActor, const FHitResult& HitResult)
{
    if (!HitActor || !HeroOwner.IsValid())
    {
        return;
    }

    // 1. Mid-air enemy arrow deflection
    if (APoyingProjectile* Arrow = Cast<APoyingProjectile>(HitActor))
    {
        if (Arrow->DeflectByBlade())
        {
            AddMusou(10.f);
            ++ComboCount;
            ComboTimerRemaining = 3.2f;
            OnCalloutTriggered.Broadcast(EPoyingCalloutType::Deflect, 1.1f);
            if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
            {
                if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
                {
                    Platform->UnlockAchievement(EPoyingAchievementId::ArrowSplitter);
                }
            }
        }
        return;
    }

    // 2. Destructible battlefield props (Explosive Oil Jars & Supply Crates)
    if (APoyingDestructibleProp* Prop = Cast<APoyingDestructibleProp>(HitActor))
    {
        if (Prop->TriggerDestroy(HeroOwner.Get()))
        {
            OnCalloutTriggered.Broadcast(EPoyingCalloutType::Explosion, 1.25f);
            if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
            {
                if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
                {
                    Platform->UnlockAchievement(EPoyingAchievementId::OilBlast);
                }
            }
        }
        return;
    }

    // 3. Enemy soldiers
    APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(HitActor);
    if (!Enemy)
    {
        return;
    }

    const UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData ? ActiveWeaponData->FindMove(CurrentMove) : nullptr;
    const camp::Move CoreMove = ToCoreMove(CurrentMove);
    const camp::HeroStyle CoreStyle = (HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;
    const camp::Swing FallbackSwing = camp::swing(CoreMove, CoreStyle);

    FPoyingHitRequest Req{};
    Req.Attacker = HeroOwner.Get();
    Req.HitLocation = HitResult.ImpactPoint;
    Req.KnockbackDir = (Enemy->GetActorLocation() - HeroOwner->GetActorLocation()).GetSafeNormal2D();
    Req.Damage = MoveAsset ? MoveAsset->BaseDamage : FallbackSwing.damage;
    Req.KnockbackSpeedCm = MoveAsset ? MoveAsset->KnockbackSpeedCm : (FallbackSwing.force * 100.f);
    Req.LaunchVerticalSpeedCm = MoveAsset ? MoveAsset->LaunchVerticalSpeedCm : ((CurrentMove == EPoyingMoveType::Lift) ? 500.f : (CurrentMove == EPoyingMoveType::Sweep || CurrentMove == EPoyingMoveType::Whirl) ? 320.f : 0.f);
    Req.bBreaksFrontalShield = MoveAsset ? MoveAsset->bBreaksFrontalShield : (CurrentMove == EPoyingMoveType::Lift || CurrentMove == EPoyingMoveType::Sweep || CurrentMove == EPoyingMoveType::Whirl || CurrentMove == EPoyingMoveType::AirSlam || CurrentMove == EPoyingMoveType::Musou);
    Req.bHeavyImpact = MoveAsset ? MoveAsset->bHeavyCommit : (CurrentMove == EPoyingMoveType::Sweep || CurrentMove == EPoyingMoveType::Whirl || CurrentMove == EPoyingMoveType::Lift || CurrentMove == EPoyingMoveType::AirSlam);
    if (Req.bHeavyImpact && BoonComp.IsValid())
    {
        Req.Damage = FMath::Max(1, FMath::RoundToInt(Req.Damage * BoonComp->GetHeavyDamageScale()));
    }
    Req.bIgnoreBossPoise = (CurrentMove == EPoyingMoveType::Musou);
    Req.bSurgePowered = bSurgeActive;

    const FPoyingHitResult Outcome = Enemy->ReceiveBladeHit(Req);
    OnHitConfirmed.Broadcast(Enemy, Outcome.FinalDamage, Outcome.bBlockedByShield);

    if (Outcome.bBlockedByShield)
    {
        AddMusou(5.f);
        if (!bFrozenOnceThisSwing)
        {
            bFrozenOnceThisSwing = true;
            CurrentSwingHitstopUsedSec = CoreTiming.guardStop;
            HeroOwner->ApplyLocalHitstop(CoreTiming.guardStop, 0.02f);
            Enemy->ApplyLocalHitstop(CoreTiming.guardStop, 0.02f);
        }
        return;
    }

    if (Outcome.bGuardBroken)
    {
        OnCalloutTriggered.Broadcast(EPoyingCalloutType::GuardBreak, 1.0f);
        if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
        {
            if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
            {
                Platform->UnlockAchievement(EPoyingAchievementId::ShieldBreaker);
            }
        }
    }

    ++CurrentSwingHits;
    if (CurrentSwingHits >= 5)
    {
        if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
        {
            if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
            {
                Platform->UnlockAchievement(EPoyingAchievementId::FirstSweep);
            }
        }
    }
    ++ComboCount;
    ComboTimerRemaining = 3.2f;
    AddMusou(MoveAsset ? MoveAsset->MusouGainPerHit : (Req.bHeavyImpact ? 13.f : 9.f));

    if (Outcome.bKilled)
    {
        AddMusou(12.f);
        const EPoyingEnemyKind Kind = Enemy->GetEnemyKind();
        if (Kind == EPoyingEnemyKind::Captain || Kind == EPoyingEnemyKind::General)
        {
            StartBossKillCam(0.45f, 0.2f);
            OnCalloutTriggered.Broadcast(EPoyingCalloutType::BossSlain, 1.5f);
        }
    }

    // Apply local hitstop capped per swing (never global time dilation for normal hits)
    if (CurrentMove != EPoyingMoveType::Musou)
    {
        const float AddStopSec = camp::computeAdditionalHitstop(CoreMove, CoreTiming, bFrozenOnceThisSwing, CurrentSwingHitstopUsedSec);
        if (AddStopSec > 0.f)
        {
            bFrozenOnceThisSwing = true;
            CurrentSwingHitstopUsedSec += AddStopSec;
            HeroOwner->ApplyLocalHitstop(AddStopSec, 0.02f);
            Enemy->ApplyLocalHitstop(AddStopSec, 0.02f);
        }
    }
}

void UPoyingCombatComponent::TriggerJustDodge()
{
    JustDodgeSurgeTimer = 1.4f;
    AddMusou(20.f);
    ++ComboCount;
    ComboTimerRemaining = 3.2f;
    OnCalloutTriggered.Broadcast(EPoyingCalloutType::JustDodge, 1.3f);
    if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
    {
        if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
        {
            Platform->UnlockAchievement(EPoyingAchievementId::JustDodge);
        }
    }
}

void UPoyingCombatComponent::TriggerPerfectParry(const FVector& AttackerLocation)
{
    JustDodgeSurgeTimer = 1.2f;
    AddMusou(25.f);
    ComboCount += 2;
    ComboTimerRemaining = 3.2f;
    OnCalloutTriggered.Broadcast(EPoyingCalloutType::Parry, 1.35f);

    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid())
    {
        return;
    }

    const FVector HeroLoc = HeroOwner->GetActorLocation();
    const float EffectiveRadius = ParryShockRadiusCm + (BoonComp.IsValid() ? BoonComp->GetParryRadiusBonusCm() : 0.f);
    const float RadiusSq = FMath::Square(EffectiveRadius);
    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Enemy = *It;
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }
        const FVector Offset = Enemy->GetActorLocation() - HeroLoc;
        if (Offset.SizeSquared2D() <= RadiusSq)
        {
            Enemy->ApplyParryStagger(Offset.GetSafeNormal2D(), 1.15f);
        }
    }
}

void UPoyingCombatComponent::AddMusou(float Amount)
{
    if (CurrentMove != EPoyingMoveType::Musou)
    {
        const float GainScale = BoonComp.IsValid() ? BoonComp->GetMusouGainScale(ComboCount) : 1.f;
        MusouGauge = FMath::Clamp(MusouGauge + Amount * GainScale, 0.f, MaxMusou);
    }
}

bool UPoyingCombatComponent::HasAirborneEnemyNearby() const
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid())
    {
        return false;
    }

    const FVector HeroLoc = HeroOwner->GetActorLocation();
    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        const APoyingEnemyCharacter* Enemy = *It;
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }
        if (FVector::DistSquared2D(HeroLoc, Enemy->GetActorLocation()) <= FMath::Square(360.f))
        {
            if (const UCharacterMovementComponent* MoveComp = Enemy->GetCharacterMovement())
            {
                if (MoveComp->IsFalling())
                {
                    return true;
                }
            }
        }
    }
    return false;
}

void UPoyingCombatComponent::StartBossKillCam(float RealDurationSeconds, float GlobalDilation)
{
    KillCamRemainingRealSeconds = FMath::Max(KillCamRemainingRealSeconds, RealDurationSeconds);
    UGameplayStatics::SetGlobalTimeDilation(this, FMath::Clamp(GlobalDilation, 0.05f, 1.f));
}

camp::Move UPoyingCombatComponent::ToCoreMove(EPoyingMoveType InMove)
{
    switch (InMove)
    {
    case EPoyingMoveType::Light:   return camp::Move::Light;
    case EPoyingMoveType::Return:  return camp::Move::Return;
    case EPoyingMoveType::Chop:    return camp::Move::Chop;
    case EPoyingMoveType::Lift:    return camp::Move::Lift;
    case EPoyingMoveType::Sweep:   return camp::Move::Sweep;
    case EPoyingMoveType::Whirl:   return camp::Move::Whirl;
    case EPoyingMoveType::AirSlam: return camp::Move::AirSlam;
    case EPoyingMoveType::Guard:   return camp::Move::Guard;
    case EPoyingMoveType::Musou:   return camp::Move::Musou;
    case EPoyingMoveType::Dodge:   return camp::Move::Dodge;
    default:                       return camp::Move::Idle;
    }
}

EPoyingMoveType UPoyingCombatComponent::FromCoreMove(camp::Move InMove)
{
    switch (InMove)
    {
    case camp::Move::Light:   return EPoyingMoveType::Light;
    case camp::Move::Return:  return EPoyingMoveType::Return;
    case camp::Move::Chop:    return EPoyingMoveType::Chop;
    case camp::Move::Lift:    return EPoyingMoveType::Lift;
    case camp::Move::Sweep:   return EPoyingMoveType::Sweep;
    case camp::Move::Whirl:   return EPoyingMoveType::Whirl;
    case camp::Move::AirSlam: return EPoyingMoveType::AirSlam;
    case camp::Move::Guard:   return EPoyingMoveType::Guard;
    case camp::Move::Musou:   return EPoyingMoveType::Musou;
    case camp::Move::Dodge:   return EPoyingMoveType::Dodge;
    default:                  return EPoyingMoveType::Idle;
    }
}

camp::Key UPoyingCombatComponent::ToCoreKey(EPoyingCombatInput InKey)
{
    switch (InKey)
    {
    case EPoyingCombatInput::Light: return camp::Key::Light;
    case EPoyingCombatInput::Heavy: return camp::Key::Heavy;
    case EPoyingCombatInput::Dodge: return camp::Key::Dodge;
    case EPoyingCombatInput::Musou: return camp::Key::Musou;
    case EPoyingCombatInput::Guard: return camp::Key::Guard;
    default:                        return camp::Key::None;
    }
}
