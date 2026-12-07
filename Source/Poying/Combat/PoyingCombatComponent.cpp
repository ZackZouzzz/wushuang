#include "Combat/PoyingCombatComponent.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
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
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "Platform/PoyingSaveGame.h"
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
        HeroCamera = Owner->FindComponentByClass<UCameraComponent>();
        if (HeroCamera.IsValid())
        {
            BaseCameraFov = HeroCamera->FieldOfView;
        }
        HeroCameraBoom = Owner->FindComponentByClass<USpringArmComponent>();
        if (HeroCameraBoom.IsValid())
        {
            BaseCameraBoomTargetOffset = HeroCameraBoom->TargetOffset;
        }
        BladeTrace = Owner->FindComponentByClass<UPoyingBladeTraceComponent>();
        BoonComp = Owner->FindComponentByClass<UPoyingBoonComponent>();
        if (BladeTrace.IsValid())
        {
            BladeTrace->OnBladeHitActor.AddDynamic(this, &UPoyingCombatComponent::HandleBladeHitActor);
        }
    }
}

void UPoyingCombatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (JustDodgeSlowMoTimer > 0.f || KillCamRemainingRealSeconds > 0.f)
    {
        JustDodgeSlowMoTimer = 0.f;
        KillCamRemainingRealSeconds = 0.f;
        if (UWorld* World = GetWorld())
        {
            UGameplayStatics::SetGlobalTimeDilation(World, 1.f);
        }
        if (HeroOwner.IsValid())
        {
            HeroOwner->CustomTimeDilation = 1.f;
        }
    }
    Super::EndPlay(EndPlayReason);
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
            UGameplayStatics::SetGlobalTimeDilation(this, (JustDodgeSlowMoTimer > 0.f) ? 0.32f : 1.f);
        }
    }

    if (JustDodgeSlowMoTimer > 0.f)
    {
        UWorld* World = GetWorld();
        const float WorldDilation = World ? UGameplayStatics::GetGlobalTimeDilation(World) : 1.f;
        const float HeroDilation = HeroOwner.IsValid() ? FMath::Max(0.1f, HeroOwner->CustomTimeDilation) : 1.f;
        const float RealTimeStep = DeltaTime / FMath::Max(0.1f, WorldDilation * HeroDilation);
        JustDodgeSlowMoTimer = FMath::Max(0.f, JustDodgeSlowMoTimer - RealTimeStep);
        if (JustDodgeSlowMoTimer <= 0.f)
        {
            if (World && KillCamRemainingRealSeconds <= 0.f)
            {
                UGameplayStatics::SetGlobalTimeDilation(World, 1.f);
            }
            if (HeroOwner.IsValid() && HeroOwner->CustomTimeDilation > 1.f)
            {
                HeroOwner->CustomTimeDilation = 1.f;
            }
        }
        else if (HeroOwner.IsValid() && HeroOwner->CustomTimeDilation >= 0.5f && !FMath::IsNearlyEqual(HeroOwner->CustomTimeDilation, 2.6f))
        {
            HeroOwner->CustomTimeDilation = 2.6f;
        }
    }

    if (HeroCamera.IsValid() && FMath::Abs(CurrentFovKickOffset) > 0.01f)
    {
        CurrentFovKickOffset = FMath::FInterpTo(CurrentFovKickOffset, 0.f, RealDelta, 12.f);
        if (FMath::Abs(CurrentFovKickOffset) <= 0.01f)
        {
            CurrentFovKickOffset = 0.f;
        }
        HeroCamera->SetFieldOfView(BaseCameraFov + CurrentFovKickOffset);
    }

    if (HeroCameraBoom.IsValid() && CameraShakeRemaining > 0.f)
    {
        CameraShakeRemaining = FMath::Max(0.f, CameraShakeRemaining - RealDelta);
        if (CameraShakeRemaining <= 0.f)
        {
            CameraShakeMagnitude = 0.f;
            CameraShakeDuration = 0.f;
            HeroCameraBoom->TargetOffset = BaseCameraBoomTargetOffset;
        }
        else
        {
            const float Alpha = (CameraShakeDuration > KINDA_SMALL_NUMBER)
                ? FMath::Clamp(CameraShakeRemaining / CameraShakeDuration, 0.f, 1.f)
                : 0.f;
            const float CurMag = CameraShakeMagnitude * Alpha;
            const FVector ShakeOffset(
                FMath::FRandRange(-1.f, 1.f) * CurMag,
                FMath::FRandRange(-1.f, 1.f) * CurMag,
                FMath::FRandRange(-0.7f, 0.7f) * CurMag);
            HeroCameraBoom->TargetOffset = BaseCameraBoomTargetOffset + ShakeOffset;
        }
    }

    if (ComboTimerRemaining > 0.f)
    {
        ComboTimerRemaining = FMath::Max(0.f, ComboTimerRemaining - DeltaTime);
        if (ComboTimerRemaining <= 0.f)
        {
            ComboCount = 0;
            UpdateComboFeverState();
        }
    }

    if (JustDodgeSurgeTimer > 0.f)
    {
        JustDodgeSurgeTimer = FMath::Max(0.f, JustDodgeSurgeTimer - DeltaTime);
    }

    if (RiposteBuffTimer > 0.f)
    {
        RiposteBuffTimer = FMath::Max(0.f, RiposteBuffTimer - DeltaTime);
    }

    if (CurrentMove == EPoyingMoveType::Idle && HeroOwner.IsValid())
    {
        const float HorizontalSpeed = static_cast<float>(HeroOwner->GetVelocity().Size2D());
        if (HorizontalSpeed >= 460.f)
        {
            DashAttackWindowTimer = 0.38f;
        }
        else if (DashAttackWindowTimer > 0.f)
        {
            DashAttackWindowTimer = FMath::Max(0.f, DashAttackWindowTimer - DeltaTime);
        }
    }
    else if (DashAttackWindowTimer > 0.f)
    {
        DashAttackWindowTimer = FMath::Max(0.f, DashAttackWindowTimer - DeltaTime);
    }

    if (CurrentMove != EPoyingMoveType::Idle)
    {
        const bool bIsAttackMove = (CurrentMove != EPoyingMoveType::Dodge && CurrentMove != EPoyingMoveType::Guard);
        const float BoonSpeedScale = (bIsAttackMove && BoonComp.IsValid()) ? BoonComp->GetAttackSpeedScale(ComboCount) : 1.f;
        const float FeverSpeedScale = (bIsAttackMove && bComboFeverActive) ? 1.12f : 1.f;
        const float MoveDelta = DeltaTime * BoonSpeedScale * FeverSpeedScale;
        PrevMoveElapsed = MoveElapsedSeconds;
        MoveElapsedSeconds += MoveDelta;
        if (bUsingFallbackMoveTimer)
        {
            TickFallbackMove(MoveDelta);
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
    const bool bEndedDodge = (CurrentMove == EPoyingMoveType::Dodge);
    CurrentMove = EPoyingMoveType::Idle;
    MoveElapsedSeconds = 0.f;
    PrevMoveElapsed = 0.f;
    FallbackMusouPhase = -1;
    bComboWindowOpen = false;
    bSteeringWindowOpen = false;
    bSurgeActive = false;
    bDashAttackActive = false;
    if (bRiposteConsumedThisSwing)
    {
        RiposteBuffTimer = 0.f;
        bRiposteConsumedThisSwing = false;
    }
    bUsingFallbackMoveTimer = false;
    if (bEndedDodge)
    {
        DashAttackWindowTimer = 0.38f;
    }
    FallbackStruckActors.Reset();
    if (BladeTrace.IsValid())
    {
        BladeTrace->EndBladeSweep();
    }
    if (HeroOwner.IsValid())
    {
        HeroOwner->SetWeaponSwingTransform(0.f, 0.f);
    }
}

void UPoyingCombatComponent::ResetComboOnDamage()
{
    ComboCount = 0;
    ComboTimerRemaining = 0.f;
    UpdateComboFeverState();
}

void UPoyingCombatComponent::UpdateComboFeverState()
{
    const bool bShouldBeActive = (ComboCount >= 30);
    if (bShouldBeActive != bComboFeverActive)
    {
        bComboFeverActive = bShouldBeActive;
        if (HeroOwner.IsValid())
        {
            HeroOwner->RefreshMovementSpeed();
        }
    }
}

bool UPoyingCombatComponent::HasSuperArmor() const
{
    if (bDashAttackActive)
    {
        return true;
    }
    if (ActiveWeaponData)
    {
        if (const UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData->FindMove(CurrentMove))
        {
            if (MoveAsset->bHasSuperArmor)
            {
                return true;
            }
        }
    }

    switch (CurrentMove)
    {
    case EPoyingMoveType::Sweep:
    case EPoyingMoveType::Lift:
    case EPoyingMoveType::C3_Rush:
    case EPoyingMoveType::Whirl:
    case EPoyingMoveType::C5_LaunchWave:
    case EPoyingMoveType::C6_Finisher:
    case EPoyingMoveType::AirSlam:
    case EPoyingMoveType::Musou:
        return true;
    default:
        return false;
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
    if (CurrentMove == EPoyingMoveType::Guard)
    {
        return MoveElapsedSeconds >= 0.16f;
    }
    if (CurrentMove != EPoyingMoveType::Dodge && CurrentMove != EPoyingMoveType::Musou)
    {
        const camp::HeroStyle Style = (HeroOwner.IsValid() && HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
            ? camp::HeroStyle::TwinHalberd
            : camp::HeroStyle::Guandao;
        const camp::Swing SwingData = GetSwingDataForMove(CurrentMove, Style);
        const bool bHeavyCommit = IsHeavyCommitMove(CurrentMove);
        const bool bEarlyDodge = (QueuedInput == EPoyingCombatInput::Dodge && CurrentSwingHits > 0 && !bHeavyCommit);
        const float CancelTail = bEarlyDodge ? -0.015f : (bHeavyCommit ? 0.20f : 0.045f);
        return MoveElapsedSeconds >= SwingData.prep + SwingData.active + CancelTail;
    }

    return false;
}

EPoyingMoveType UPoyingCombatComponent::ResolveNextMove(EPoyingMoveType Previous, EPoyingCombatInput InputKey, bool bAirborneNearby) const
{
    if (InputKey == EPoyingCombatInput::Musou)
    {
        return EPoyingMoveType::Musou;
    }
    if (InputKey == EPoyingCombatInput::Dodge)
    {
        return EPoyingMoveType::Dodge;
    }
    if (InputKey == EPoyingCombatInput::Guard)
    {
        return EPoyingMoveType::Guard;
    }

    if (InputKey == EPoyingCombatInput::Heavy)
    {
        switch (Previous)
        {
        case EPoyingMoveType::Lift:
            return EPoyingMoveType::AirSlam;
        case EPoyingMoveType::Idle:
            return bAirborneNearby ? EPoyingMoveType::AirSlam : EPoyingMoveType::Sweep;
        case EPoyingMoveType::Light:
            return EPoyingMoveType::Lift;
        case EPoyingMoveType::Return:
            return EPoyingMoveType::C3_Rush;
        case EPoyingMoveType::Chop:
            return EPoyingMoveType::Whirl;
        case EPoyingMoveType::Light4:
            return EPoyingMoveType::C5_LaunchWave;
        case EPoyingMoveType::Light5:
        case EPoyingMoveType::Light6:
            return EPoyingMoveType::C6_Finisher;
        default:
            return bAirborneNearby ? EPoyingMoveType::AirSlam : EPoyingMoveType::Sweep;
        }
    }

    // Light 6-hit combo string: Idle -> Light -> Return -> Chop -> Light4 -> Light5 -> Light6
    switch (Previous)
    {
    case EPoyingMoveType::Light:  return EPoyingMoveType::Return;
    case EPoyingMoveType::Return: return EPoyingMoveType::Chop;
    case EPoyingMoveType::Chop:   return EPoyingMoveType::Light4;
    case EPoyingMoveType::Light4: return EPoyingMoveType::Light5;
    case EPoyingMoveType::Light5: return EPoyingMoveType::Light6;
    default:                      return EPoyingMoveType::Light;
    }
}

void UPoyingCombatComponent::ExecuteMove(EPoyingCombatInput InputKey)
{
    const EPoyingMoveType PreviousMove = CurrentMove;
    CurrentMove = ResolveNextMove(CurrentMove, InputKey, HasAirborneEnemyNearby());
    MoveElapsedSeconds = 0.f;
    PrevMoveElapsed = 0.f;
    CurrentSwingHits = 0;
    FallbackMusouPhase = -1;
    CurrentSwingHitstopUsedSec = 0.f;
    bFrozenOnceThisSwing = false;
    bComboWindowOpen = false;
    bSteeringWindowOpen = false;
    bSurgeActive = false;
    bDashAttackActive = false;
    if (bRiposteConsumedThisSwing)
    {
        RiposteBuffTimer = 0.f;
        bRiposteConsumedThisSwing = false;
    }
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

    // Dash / Sprint Opening Attack: empower neutral Light or Heavy attack after dodge or while sprinting
    const bool bFromIdle = (PreviousMove == EPoyingMoveType::Idle);
    const bool bIsAttackInput = (InputKey == EPoyingCombatInput::Light || InputKey == EPoyingCombatInput::Heavy);
    const float HeroGroundSpeed = HeroOwner.IsValid() ? static_cast<float>(HeroOwner->GetVelocity().Size2D()) : 0.f;
    if (bFromIdle && bIsAttackInput && (DashAttackWindowTimer > 0.f || HeroGroundSpeed >= 460.f))
    {
        bDashAttackActive = true;
        DashAttackWindowTimer = 0.f;
        TriggerCameraFovKick(3.5f);
        if (HeroOwner.IsValid())
        {
            const FVector LungeDir = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
            if (!LungeDir.IsNearlyZero())
            {
                HeroOwner->LaunchCharacter(LungeDir * 650.f, true, false);
            }
            if (UWorld* World = GetWorld())
            {
                const FVector BurstCenter = HeroOwner->GetActorLocation() + FVector(0.f, 0.f, 20.f);
                DrawDebugCircle(World, BurstCenter, 72.f, 20, FColor(120, 235, 255), false, 0.16f, 0, 3.0f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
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
        HeroOwner->SetWeaponSwingTransform(0.f, 0.f);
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
                    const float BoonSpeedScale = BoonComp.IsValid() ? BoonComp->GetAttackSpeedScale(ComboCount) : 1.f;
                    const float FeverSpeedScale = bComboFeverActive ? 1.12f : 1.f;
                    const float SpeedScale = BoonSpeedScale * FeverSpeedScale;
                    const float PlayedLength = AnimInst->Montage_Play(MoveAsset->Montage, MoveAsset->PlayRate * SpeedScale);
                    bPlayedMontage = (PlayedLength > 0.f);
                }
            }
        }
    }
    bUsingFallbackMoveTimer = !bPlayedMontage;
    OnSwingStarted.Broadcast(CurrentMove);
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
        HeroOwner->SetWeaponSwingTransform(-55.f, 25.f);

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

        if (MoveElapsedSeconds < TotalSwing.prep)
        {
            const float PrepAlpha = (TotalSwing.prep > KINDA_SMALL_NUMBER)
                ? FMath::Clamp(MoveElapsedSeconds / TotalSwing.prep, 0.f, 1.f)
                : 1.f;
            const camp::Swing FirstSlice = camp::musouSlice(0, CoreStyle);
            const float WindupYawDeg = FMath::Lerp(0.f, FMath::RadiansToDegrees(FirstSlice.start), PrepAlpha);
            HeroOwner->SetWeaponSwingTransform(WindupYawDeg, -10.f * PrepAlpha);
        }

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
                const float SpinYawDeg = FMath::Lerp(-180.f, 180.f, AlphaCurr);
                HeroOwner->SetWeaponSwingTransform(SpinYawDeg, 0.f);
                PerformFallbackSweepArc(Slice, -camp::pi - 0.2f, camp::pi + 0.2f, MusouColor, PrevAng, CurrAng);
            }
            else
            {
                const float MusouPitchDeg = (Phase % 2 == 0) ? -8.f : 8.f;
                HeroOwner->SetWeaponSwingTransform(FMath::RadiansToDegrees(CurrAng), MusouPitchDeg);
                const float Lo = FMath::Min(PrevAng, CurrAng) - 0.24f;
                const float Hi = FMath::Max(PrevAng, CurrAng) + 0.24f;
                PerformFallbackSweepArc(Slice, Lo, Hi, MusouColor, PrevAng, CurrAng);
            }
        }

        if (MoveElapsedSeconds > TotalSwing.prep + TotalSwing.active)
        {
            const float RecAlpha = (TotalSwing.recover > KINDA_SMALL_NUMBER)
                ? FMath::Clamp((MoveElapsedSeconds - (TotalSwing.prep + TotalSwing.active)) / TotalSwing.recover, 0.f, 1.f)
                : 1.f;
            const float SmoothRec = FMath::InterpEaseInOut(0.f, 1.f, RecAlpha, 2.f);
            HeroOwner->SetWeaponSwingTransform(FMath::Lerp(180.f, 0.f, SmoothRec), 0.f);
        }

        if (MoveElapsedSeconds >= TotalSwing.prep + TotalSwing.active + TotalSwing.recover)
        {
            OnMoveMontageEnded();
        }
        return;
    }

    // Normal attacks: N1-N6, C1-C6, AirSlam
    const camp::Swing SwingData = GetSwingDataForMove(CurrentMove, CoreStyle);
    const float StepSpeedCm = bSurgeActive
        ? 820.f
        : (CurrentMove == EPoyingMoveType::C3_Rush)
            ? 460.f
            : (CurrentMove == EPoyingMoveType::AirSlam)
                ? 320.f
                : (CurrentMove == EPoyingMoveType::C6_Finisher)
                    ? 210.f
                    : (CurrentMove == EPoyingMoveType::Chop || CurrentMove == EPoyingMoveType::Light6)
                        ? ((CoreStyle == camp::HeroStyle::TwinHalberd) ? 230.f : 155.f)
                        : (CurrentMove == EPoyingMoveType::Whirl || CurrentMove == EPoyingMoveType::C5_LaunchWave)
                            ? 115.f
                            : 63.f;

    if (MoveElapsedSeconds < SwingData.prep + SwingData.active)
    {
        HeroOwner->AddActorWorldOffset(HeroOwner->GetActorForwardVector().GetSafeNormal2D() * (StepSpeedCm * DeltaTime), true);
    }

    float PrepPitchDeg = 0.f;
    float EndPitchDeg = 0.f;
    if (CurrentMove == EPoyingMoveType::Chop || CurrentMove == EPoyingMoveType::AirSlam || CurrentMove == EPoyingMoveType::C6_Finisher)
    {
        PrepPitchDeg = -18.f;
        EndPitchDeg = 20.f;
    }
    else if (CurrentMove == EPoyingMoveType::Lift || CurrentMove == EPoyingMoveType::C5_LaunchWave)
    {
        PrepPitchDeg = 12.f;
        EndPitchDeg = -18.f;
    }
    else if (CurrentMove == EPoyingMoveType::C3_Rush)
    {
        PrepPitchDeg = -6.f;
        EndPitchDeg = 6.f;
    }

    if (MoveElapsedSeconds < SwingData.prep)
    {
        const float PrepAlpha = (SwingData.prep > KINDA_SMALL_NUMBER)
            ? FMath::Clamp(MoveElapsedSeconds / SwingData.prep, 0.f, 1.f)
            : 1.f;
        const float SmoothPrep = FMath::InterpEaseOut(0.f, 1.f, PrepAlpha, 2.f);
        const float WindupYawDeg = FMath::Lerp(0.f, FMath::RadiansToDegrees(SwingData.start), SmoothPrep);
        const float WindupPitchDeg = FMath::Lerp(0.f, PrepPitchDeg, SmoothPrep);
        HeroOwner->SetWeaponSwingTransform(WindupYawDeg, WindupPitchDeg);
    }

    if (MoveElapsedSeconds >= SwingData.prep && PrevMoveElapsed <= SwingData.prep + SwingData.active)
    {
        const float SafeActive = FMath::Max(SwingData.active, 0.001f);
        const float AlphaPrev = FMath::Clamp((PrevMoveElapsed - SwingData.prep) / SafeActive, 0.f, 1.f);
        const float AlphaCurr = FMath::Clamp((MoveElapsedSeconds - SwingData.prep) / SafeActive, 0.f, 1.f);
        const float PrevAng = FMath::Lerp(SwingData.start, SwingData.end, AlphaPrev);
        const float CurrAng = FMath::Lerp(SwingData.start, SwingData.end, AlphaCurr);
        const float ActivePitchDeg = FMath::Lerp(PrepPitchDeg, EndPitchDeg, AlphaCurr);
        const float Lo = FMath::Min(PrevAng, CurrAng) - 0.15f;
        const float Hi = FMath::Max(PrevAng, CurrAng) + 0.15f;

        HeroOwner->SetWeaponSwingTransform(FMath::RadiansToDegrees(CurrAng), ActivePitchDeg);

        FColor TrailColor(255, 210, 65); // Gold for N1-N6
        if (CurrentMove == EPoyingMoveType::C5_LaunchWave || CurrentMove == EPoyingMoveType::C6_Finisher)
        {
            TrailColor = FColor(215, 110, 255); // Purple-gold for C5/C6
            const FVector GroundCenter = HeroOwner->GetActorLocation() + FVector(0.f, 0.f, 18.f);
            const float WaveRadius = SwingData.reach * 100.f * FMath::Clamp(AlphaCurr, 0.25f, 1.f);
            DrawDebugCircle(
                World,
                GroundCenter,
                WaveRadius,
                32,
                (CurrentMove == EPoyingMoveType::C6_Finisher) ? FColor(255, 200, 75) : FColor(200, 90, 255),
                false,
                0.08f,
                0,
                4.5f,
                FVector(1.f, 0.f, 0.f),
                FVector(0.f, 1.f, 0.f),
                false);
        }
        else if (CurrentMove == EPoyingMoveType::Lift ||
                 CurrentMove == EPoyingMoveType::Sweep ||
                 CurrentMove == EPoyingMoveType::C3_Rush ||
                 CurrentMove == EPoyingMoveType::Whirl ||
                 CurrentMove == EPoyingMoveType::AirSlam)
        {
            TrailColor = FColor(255, 75, 25); // Crimson-orange for C1-C4 & AirSlam
        }
        if (bDashAttackActive)
        {
            TrailColor = FColor(120, 235, 255); // Crisp cyan-gold burst for Dash/Sprint Cleave
        }
        if (RiposteBuffTimer > 0.f)
        {
            TrailColor = FColor(255, 240, 120); // Radiant gold-white blade trail for Just-Parry Riposte
        }

        PerformFallbackSweepArc(SwingData, Lo, Hi, TrailColor, PrevAng, CurrAng);
    }

    if (MoveElapsedSeconds > SwingData.prep + SwingData.active)
    {
        const float RecAlpha = (SwingData.recover > KINDA_SMALL_NUMBER)
            ? FMath::Clamp((MoveElapsedSeconds - (SwingData.prep + SwingData.active)) / SwingData.recover, 0.f, 1.f)
            : 1.f;
        const float SmoothRec = FMath::InterpEaseInOut(0.f, 1.f, RecAlpha, 2.f);
        const float RecoverYawDeg = FMath::Lerp(FMath::RadiansToDegrees(SwingData.end), 0.f, SmoothRec);
        const float RecoverPitchDeg = FMath::Lerp(EndPitchDeg, 0.f, SmoothRec);
        HeroOwner->SetWeaponSwingTransform(RecoverYawDeg, RecoverPitchDeg);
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
    const float ReachCm = SwingData.reach * 100.f + (bDashAttackActive ? 60.f : 0.f);
    const double MaxDistSq = FMath::Square(static_cast<double>(ReachCm + 35.f));

    // Draw sleek dual-edge cinematic blade-tip arc ribbon (no radial spoke fan)
    const float AngleDelta = CurrAngleRad - PrevAngleRad;
    if (FMath::Abs(AngleDelta) > KINDA_SMALL_NUMBER)
    {
        const int32 ArcSteps = FMath::Clamp(FMath::CeilToInt(FMath::Abs(AngleDelta) / 0.12f), 1, 6);
        const float InnerReachCm = ReachCm * 0.78f;
        for (int32 Step = 0; Step < ArcSteps; ++Step)
        {
            const float T0 = static_cast<float>(Step) / static_cast<float>(ArcSteps);
            const float T1 = static_cast<float>(Step + 1) / static_cast<float>(ArcSteps);
            const float A0 = FMath::Lerp(PrevAngleRad, CurrAngleRad, T0);
            const float A1 = FMath::Lerp(PrevAngleRad, CurrAngleRad, T1);
            const FVector Dir0 = (Forward * FMath::Cos(A0) + Right * FMath::Sin(A0)).GetSafeNormal2D();
            const FVector Dir1 = (Forward * FMath::Cos(A1) + Right * FMath::Sin(A1)).GetSafeNormal2D();

            const FVector Outer0 = HeroOrigin + Dir0 * ReachCm;
            const FVector Outer1 = HeroOrigin + Dir1 * ReachCm;
            if (!Outer0.Equals(Outer1, 1.f))
            {
                DrawDebugLine(World, Outer0, Outer1, TrailColor, false, 0.14f, 0, 6.0f);
            }

            const FVector Inner0 = HeroOrigin + Dir0 * InnerReachCm;
            const FVector Inner1 = HeroOrigin + Dir1 * InnerReachCm;
            if (!Inner0.Equals(Inner1, 1.f))
            {
                DrawDebugLine(World, Inner0, Inner1, TrailColor, false, 0.14f, 0, 3.0f);
            }
        }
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
            UpdateComboFeverState();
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
    if (MoveAsset && MoveAsset->MaxHitTargets > 0 && CurrentSwingHits >= MoveAsset->MaxHitTargets)
    {
        return;
    }

    const camp::Move CoreMove = ToCoreMove(CurrentMove);
    const camp::HeroStyle CoreStyle = (HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;
    const camp::Swing FallbackSwing = GetSwingDataForMove(CurrentMove, CoreStyle);

    FPoyingHitRequest Req{};
    Req.Attacker = HeroOwner.Get();
    Req.HitLocation = HitResult.ImpactPoint;
    Req.KnockbackDir = (Enemy->GetActorLocation() - HeroOwner->GetActorLocation()).GetSafeNormal2D();
    Req.Damage = MoveAsset ? MoveAsset->BaseDamage : FallbackSwing.damage;
    Req.KnockbackSpeedCm = MoveAsset ? MoveAsset->KnockbackSpeedCm : (FallbackSwing.force * 100.f);

    float FallbackLaunchZ = 0.f;
    if (CurrentMove == EPoyingMoveType::Lift) FallbackLaunchZ = 500.f;
    else if (CurrentMove == EPoyingMoveType::C5_LaunchWave) FallbackLaunchZ = 540.f;
    else if (CurrentMove == EPoyingMoveType::C6_Finisher) FallbackLaunchZ = 380.f;
    else if (CurrentMove == EPoyingMoveType::Sweep || CurrentMove == EPoyingMoveType::Whirl) FallbackLaunchZ = 320.f;
    else if (CurrentMove == EPoyingMoveType::Light6) FallbackLaunchZ = 220.f;
    Req.LaunchVerticalSpeedCm = MoveAsset ? MoveAsset->LaunchVerticalSpeedCm : FallbackLaunchZ;

    const bool bFallbackBreaksShield =
        CurrentMove == EPoyingMoveType::Lift ||
        CurrentMove == EPoyingMoveType::Sweep ||
        CurrentMove == EPoyingMoveType::C3_Rush ||
        CurrentMove == EPoyingMoveType::Whirl ||
        CurrentMove == EPoyingMoveType::C5_LaunchWave ||
        CurrentMove == EPoyingMoveType::C6_Finisher ||
        CurrentMove == EPoyingMoveType::AirSlam ||
        CurrentMove == EPoyingMoveType::Musou;
    Req.bBreaksFrontalShield = MoveAsset ? MoveAsset->bBreaksFrontalShield : bFallbackBreaksShield;

    const bool bFallbackHeavy =
        CurrentMove == EPoyingMoveType::Sweep ||
        CurrentMove == EPoyingMoveType::Lift ||
        CurrentMove == EPoyingMoveType::C3_Rush ||
        CurrentMove == EPoyingMoveType::Whirl ||
        CurrentMove == EPoyingMoveType::C5_LaunchWave ||
        CurrentMove == EPoyingMoveType::C6_Finisher ||
        CurrentMove == EPoyingMoveType::AirSlam ||
        CurrentMove == EPoyingMoveType::Light6;
    Req.bHeavyImpact = MoveAsset ? MoveAsset->bHeavyCommit : bFallbackHeavy;

    if (MoveAsset)
    {
        Req.PoiseDamage = MoveAsset->PoiseDamage;
    }
    else
    {
        switch (CurrentMove)
        {
        case EPoyingMoveType::C3_Rush:       Req.PoiseDamage = 45.f; break;
        case EPoyingMoveType::C6_Finisher:
        case EPoyingMoveType::Musou:         Req.PoiseDamage = 40.f; break;
        case EPoyingMoveType::C5_LaunchWave:
        case EPoyingMoveType::Whirl:
        case EPoyingMoveType::AirSlam:       Req.PoiseDamage = 32.f; break;
        case EPoyingMoveType::Lift:
        case EPoyingMoveType::Sweep:         Req.PoiseDamage = 28.f; break;
        case EPoyingMoveType::Light6:        Req.PoiseDamage = 24.f; break;
        case EPoyingMoveType::Chop:
        case EPoyingMoveType::Light4:
        case EPoyingMoveType::Light5:        Req.PoiseDamage = 16.f; break;
        default:                             Req.PoiseDamage = 12.f; break;
        }
    }

    // Inward crowd pull on normal light hits (N1-N5) so C4/C5/C6 can scoop up the group
    const bool bPullInward = MoveAsset
        ? MoveAsset->bPullsInward
        : (CurrentMove == EPoyingMoveType::Light ||
           CurrentMove == EPoyingMoveType::Return ||
           CurrentMove == EPoyingMoveType::Chop ||
           CurrentMove == EPoyingMoveType::Light4 ||
           CurrentMove == EPoyingMoveType::Light5);
    if (bPullInward)
    {
        const FVector PullPoint = HeroOwner->GetActorLocation() + HeroOwner->GetActorForwardVector().GetSafeNormal2D() * 120.f;
        const FVector ToPullPoint = PullPoint - Enemy->GetActorLocation();
        const float DistToPull = static_cast<float>(ToPullPoint.Size2D());
        if (DistToPull > 20.f)
        {
            Req.KnockbackDir = ToPullPoint.GetSafeNormal2D();
            Req.KnockbackSpeedCm = FMath::Min(Req.KnockbackSpeedCm, DistToPull * 2.2f);
        }
        else
        {
            Req.KnockbackSpeedCm = 0.f;
        }
    }

    if (bDashAttackActive)
    {
        Req.Damage = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Req.Damage) * 1.35f));
    }
    if (Req.bHeavyImpact && BoonComp.IsValid())
    {
        Req.Damage = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Req.Damage) * BoonComp->GetHeavyDamageScale()));
    }
    Req.bIgnoreBossPoise = (CurrentMove == EPoyingMoveType::Musou || CurrentMove == EPoyingMoveType::C6_Finisher);
    Req.bSurgePowered = bSurgeActive;

    const bool bRiposteHit = (RiposteBuffTimer > 0.f);
    if (bRiposteHit)
    {
        Req.Damage = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Req.Damage) * 1.6f));
        Req.bBreaksFrontalShield = true;
        Req.bHeavyImpact = true;
        Req.bIgnoreBossPoise = true;
        Req.PoiseDamage = FMath::Max(Req.PoiseDamage * 1.6f, 65.f);
    }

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

    bool bBroadcastedGuardBreakCallout = false;
    if (Outcome.bGuardBroken)
    {
        TriggerCameraFovKick(6.f);
        OnCalloutTriggered.Broadcast(EPoyingCalloutType::GuardBreak, 1.0f);
        bBroadcastedGuardBreakCallout = true;
        if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
        {
            if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
            {
                Platform->UnlockAchievement(EPoyingAchievementId::ShieldBreaker);
            }
        }
    }
    else if (Req.bHeavyImpact || CurrentMove == EPoyingMoveType::Musou)
    {
        TriggerCameraFovKick(4.5f);
    }

    if (bRiposteHit)
    {
        const bool bFirstRiposteHitThisSwing = !bRiposteConsumedThisSwing;
        bRiposteConsumedThisSwing = true;
        TriggerCameraFovKick(7.0f);
        TriggerCameraShake(14.0f, 0.20f);
        if (bFirstRiposteHitThisSwing && !bBroadcastedGuardBreakCallout)
        {
            OnCalloutTriggered.Broadcast(EPoyingCalloutType::GuardBreak, 1.15f);
        }
        if (UWorld* World = GetWorld())
        {
            const FVector ImpactLoc = Enemy->GetActorLocation() + FVector(0.f, 0.f, 65.f);
            DrawDebugCircle(World, ImpactLoc, 105.f, 24, FColor(255, 235, 95), false, 0.25f, 0, 4.5f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
            DrawDebugString(World, Enemy->GetActorLocation() + FVector(0.f, 0.f, 160.f), TEXT("弹反重击!"), nullptr, FColor(255, 235, 95), 0.95f, true, 1.75f);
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
    UpdateComboFeverState();
    AddMusou(MoveAsset ? MoveAsset->MusouGainPerHit : (Req.bHeavyImpact ? 13.f : 9.f));

    if (CurrentMove == EPoyingMoveType::Musou || CurrentMove == EPoyingMoveType::C6_Finisher)
    {
        TriggerCameraShake(18.0f, 0.24f);
    }
    else if (Req.bHeavyImpact)
    {
        TriggerCameraShake(11.0f, 0.16f);
    }
    else
    {
        TriggerCameraShake(3.5f, 0.09f);
    }

    if (Outcome.bKilled)
    {
        ++TotalKO;
        if (TotalKO > 0 && TotalKO % 50 == 0)
        {
            if (TotalKO % 100 == 0)
            {
                OnCalloutTriggered.Broadcast(EPoyingCalloutType::Milestone100, 1.8f);
            }
            else
            {
                OnCalloutTriggered.Broadcast(EPoyingCalloutType::Milestone50, 1.5f);
            }
        }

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
    JustDodgeSlowMoTimer = 0.38f;
    AddMusou(20.f);
    AddMusou(MaxMusou * 0.18f);
    ++ComboCount;
    ComboTimerRemaining = 3.2f;
    UpdateComboFeverState();
    if (UWorld* World = GetWorld())
    {
        if (KillCamRemainingRealSeconds <= 0.f)
        {
            UGameplayStatics::SetGlobalTimeDilation(World, 0.32f);
        }
        if (HeroOwner.IsValid())
        {
            HeroOwner->CustomTimeDilation = 2.6f;
        }
    }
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
    RiposteBuffTimer = 2.5f;
    bRiposteConsumedThisSwing = false;
    AddMusou(25.f);
    AddMusou(15.f);
    ComboCount += 2;
    ComboTimerRemaining = 3.2f;
    UpdateComboFeverState();
    TriggerCameraFovKick(5.f);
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

void UPoyingCombatComponent::TriggerCameraFovKick(float KickDeltaDeg)
{
    if (HeroCamera.IsValid())
    {
        CurrentFovKickOffset = FMath::Clamp(FMath::Max(CurrentFovKickOffset, KickDeltaDeg), -10.f, 12.f);
        HeroCamera->SetFieldOfView(BaseCameraFov + CurrentFovKickOffset);
    }
}

void UPoyingCombatComponent::TriggerCameraShake(float MagnitudeCm, float DurationSeconds)
{
    if (!HeroCameraBoom.IsValid() || MagnitudeCm <= 0.f || DurationSeconds <= 0.f)
    {
        return;
    }

    float ShakeScale = 1.f;
    if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
    {
        if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
        {
            if (const UPoyingSaveGame* SaveData = Platform->GetSaveData())
            {
                ShakeScale = FMath::Clamp(SaveData->CameraShakeScale, 0.f, 2.f);
            }
        }
    }

    const float ScaledMag = MagnitudeCm * ShakeScale;
    if (ScaledMag <= 0.01f)
    {
        return;
    }

    const float MaxCap = 22.f * ShakeScale;
    CameraShakeMagnitude = FMath::Min(MaxCap, FMath::Max(CameraShakeMagnitude, ScaledMag));
    CameraShakeDuration = FMath::Max(CameraShakeDuration, DurationSeconds);
    CameraShakeRemaining = FMath::Max(CameraShakeRemaining, DurationSeconds);
}

camp::Swing UPoyingCombatComponent::GetSwingDataForMove(EPoyingMoveType InMove, camp::HeroStyle Style)
{
    const bool bTwin = (Style == camp::HeroStyle::TwinHalberd);
    switch (InMove)
    {
    case EPoyingMoveType::Light4:
        return bTwin
            ? camp::Swing{0.052f, 0.095f, 0.14f, -1.40f,  1.40f, 2.45f, 2.0f, 2}
            : camp::Swing{0.070f, 0.115f, 0.18f, -1.50f,  1.50f, 2.65f, 2.2f, 2};
    case EPoyingMoveType::Light5:
        return bTwin
            ? camp::Swing{0.055f, 0.100f, 0.15f,  1.55f, -1.55f, 2.55f, 2.2f, 2}
            : camp::Swing{0.072f, 0.120f, 0.19f,  1.65f, -1.65f, 2.75f, 2.4f, 2};
    case EPoyingMoveType::Light6:
        return bTwin
            ? camp::Swing{0.105f, 0.120f, 0.22f, -2.00f,  2.00f, 2.95f, 5.8f, 3}
            : camp::Swing{0.140f, 0.140f, 0.28f, -2.10f,  2.10f, 3.15f, 6.2f, 3};
    case EPoyingMoveType::C3_Rush:
        return bTwin
            ? camp::Swing{0.105f, 0.130f, 0.23f, -1.10f,  1.10f, 2.95f, 5.2f, 3}
            : camp::Swing{0.135f, 0.150f, 0.28f, -1.05f,  1.05f, 3.10f, 5.6f, 3};
    case EPoyingMoveType::C5_LaunchWave:
        return bTwin
            ? camp::Swing{0.140f, 0.190f, 0.28f, -camp::pi, camp::pi, 3.45f, 7.2f, 4}
            : camp::Swing{0.180f, 0.220f, 0.34f, -camp::pi, camp::pi, 3.65f, 7.6f, 4};
    case EPoyingMoveType::C6_Finisher:
        return bTwin
            ? camp::Swing{0.165f, 0.220f, 0.34f, -camp::pi, camp::pi, 3.85f, 9.8f, 5}
            : camp::Swing{0.210f, 0.260f, 0.40f, -camp::pi, camp::pi, 4.10f, 10.5f, 5};
    default:
        return camp::swing(ToCoreMove(InMove), Style);
    }
}

bool UPoyingCombatComponent::IsHeavyCommitMove(EPoyingMoveType InMove)
{
    switch (InMove)
    {
    case EPoyingMoveType::Sweep:
    case EPoyingMoveType::C3_Rush:
    case EPoyingMoveType::Whirl:
    case EPoyingMoveType::C5_LaunchWave:
    case EPoyingMoveType::C6_Finisher:
    case EPoyingMoveType::AirSlam:
        return true;
    default:
        return false;
    }
}

camp::Move UPoyingCombatComponent::ToCoreMove(EPoyingMoveType InMove)
{
    switch (InMove)
    {
    case EPoyingMoveType::Light:
    case EPoyingMoveType::Light4:        return camp::Move::Light;
    case EPoyingMoveType::Return:
    case EPoyingMoveType::Light5:        return camp::Move::Return;
    case EPoyingMoveType::Chop:
    case EPoyingMoveType::Light6:        return camp::Move::Chop;
    case EPoyingMoveType::Lift:          return camp::Move::Lift;
    case EPoyingMoveType::Sweep:
    case EPoyingMoveType::C3_Rush:       return camp::Move::Sweep;
    case EPoyingMoveType::Whirl:
    case EPoyingMoveType::C5_LaunchWave:
    case EPoyingMoveType::C6_Finisher:   return camp::Move::Whirl;
    case EPoyingMoveType::AirSlam:       return camp::Move::AirSlam;
    case EPoyingMoveType::Guard:         return camp::Move::Guard;
    case EPoyingMoveType::Musou:         return camp::Move::Musou;
    case EPoyingMoveType::Dodge:         return camp::Move::Dodge;
    default:                             return camp::Move::Idle;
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
