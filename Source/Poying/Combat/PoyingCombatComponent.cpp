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
#include "World/PoyingBladeWaveProjectile.h"
#include "World/PoyingDestructibleProp.h"
#include "World/PoyingPoolSubsystem.h"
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
    bBladePulseWindowCurrentlyOpen = false;
    PostAttackRecoveryTimer = 0.f;
    GapCloseTimer = 0.f;
    GapCloseVelocity = FVector::ZeroVector;
    LaunchFollowWindowTimer = 0.f;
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

    // Dynamic Combo Heat & Step-Down Decay (Pillar 1)
    const bool bMounted = HeroOwner.IsValid() && HeroOwner->IsMounted();
    const float HeroSpeed2D = HeroOwner.IsValid() ? static_cast<float>(HeroOwner->GetVelocity().Size2D()) : 0.f;
    if (HeroOwner.IsValid() && HeroSpeed2D >= 320.f)
    {
        SprintTowardEnemyScanTimer -= DeltaTime;
        if (SprintTowardEnemyScanTimer <= 0.f)
        {
            SprintTowardEnemyScanTimer = 0.15f;
            bool bFoundEnemyAhead = false;
            if (UWorld* World = GetWorld())
            {
                const FVector MoveDir2D = HeroOwner->GetVelocity().GetSafeNormal2D();
                const FVector HeroLoc = HeroOwner->GetActorLocation();
                constexpr double MaxSprintPreservationDistSq = 2500.0 * 2500.0;
                if (!MoveDir2D.IsNearlyZero())
                {
                    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
                    {
                        const APoyingEnemyCharacter* Enemy = *It;
                        if (!Enemy || !Enemy->IsAlive())
                        {
                            continue;
                        }
                        const FVector ToEnemy = Enemy->GetActorLocation() - HeroLoc;
                        const double DistSq2D = ToEnemy.SizeSquared2D();
                        if (DistSq2D <= 1.0 || DistSq2D > MaxSprintPreservationDistSq)
                        {
                            continue;
                        }
                        const float MoveDot = static_cast<float>(FVector::DotProduct(MoveDir2D, ToEnemy.GetSafeNormal2D()));
                        if (MoveDot >= 0.35f)
                        {
                            bFoundEnemyAhead = true;
                            break;
                        }
                    }
                }
            }
            bCachedMovingTowardEnemy = bFoundEnemyAhead;
        }
    }
    else
    {
        bCachedMovingTowardEnemy = false;
        SprintTowardEnemyScanTimer = 0.f;
    }

    const bool bSprintingTowardEnemy = HeroOwner.IsValid() && (HeroSpeed2D >= 320.f) && bCachedMovingTowardEnemy;
    camp::updateComboHeat(ComboHeat, DeltaTime, bSprintingTowardEnemy, bMounted);
    if (ComboCount != ComboHeat.comboCount)
    {
        ComboCount = ComboHeat.comboCount;
        CurrentAura = camp::computeAuraStats(ComboCount);
        UpdateComboFeverState();
    }
    bComboHeatPreserved = (ComboCount > 0) && (bMounted || bSprintingTowardEnemy);

    if (LaunchFollowWindowTimer > 0.f)
    {
        LaunchFollowWindowTimer = FMath::Max(0.f, LaunchFollowWindowTimer - DeltaTime);
    }

    if (SwitchCancelChainTimer > 0.f)
    {
        SwitchCancelChainTimer = FMath::Max(0.f, SwitchCancelChainTimer - DeltaTime);
        if (SwitchCancelChainTimer <= 0.f)
        {
            bSwitchCancelChainReady = false;
        }
    }

    if (SwitchCancelWeaponPoseTimer > 0.f)
    {
        SwitchCancelWeaponPoseTimer = FMath::Max(0.f, SwitchCancelWeaponPoseTimer - DeltaTime);
        if (CurrentMove == EPoyingMoveType::Idle && HeroOwner.IsValid())
        {
            const float PoseAlpha = FMath::Clamp(SwitchCancelWeaponPoseTimer / 0.18f, 0.f, 1.f);
            HeroOwner->SetWeaponSwingTransform(FMath::Lerp(0.f, 165.f, PoseAlpha), 0.f);
        }
    }

    // Magnetic Gap-Closer glide (Pillar 2)
    if (GapCloseTimer > 0.f)
    {
        if (HeroOwner.IsValid() && CurrentMove != EPoyingMoveType::Idle && CurrentMove != EPoyingMoveType::Dodge && CurrentMove != EPoyingMoveType::Guard)
        {
            const float GlideStepDt = FMath::Min(DeltaTime, GapCloseTimer);
            HeroOwner->AddActorWorldOffset(GapCloseVelocity * GlideStepDt, true);
            GapCloseTimer = FMath::Max(0.f, GapCloseTimer - DeltaTime);
            if (GapCloseTimer <= 0.f)
            {
                GapCloseVelocity = FVector::ZeroVector;
            }
        }
        else
        {
            GapCloseTimer = 0.f;
            GapCloseVelocity = FVector::ZeroVector;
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

    if (PostAttackRecoveryTimer > 0.f)
    {
        PostAttackRecoveryTimer = FMath::Max(0.f, PostAttackRecoveryTimer - DeltaTime);
    }

    if (CurrentMove == EPoyingMoveType::Idle && HeroOwner.IsValid())
    {
        if (HeroSpeed2D >= 460.f)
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
        const float AuraSpeedScale = bIsAttackMove ? CurrentAura.attackSpeedMult : 1.f;
        const float ExSpeedScale = (bIsAttackMove && bExFinisherActive) ? 1.22f : 1.f;
        const float MoveDelta = DeltaTime * BoonSpeedScale * AuraSpeedScale * ExSpeedScale;
        PrevMoveElapsed = MoveElapsedSeconds;
        MoveElapsedSeconds += MoveDelta;

        if (!bHeavyWaveSpawnedThisSwing &&
            CurrentAura.spawnHeavyBladeWave &&
            IsGroundedHeavyWaveMove(CurrentMove) &&
            MoveElapsedSeconds >= GetActivePhaseStartSeconds())
        {
            bHeavyWaveSpawnedThisSwing = true;
            SpawnHeavyAuraBladeWave();
        }

        if (bUsingFallbackMoveTimer)
        {
            TickFallbackMove(MoveDelta);
        }
    }

    RefreshBladePulseWindowState();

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
    const EPoyingMoveType EndedMove = CurrentMove;
    const bool bEndedDodge = (EndedMove == EPoyingMoveType::Dodge);
    const bool bEndedLightAttack =
        (EndedMove == EPoyingMoveType::Light ||
         EndedMove == EPoyingMoveType::Return ||
         EndedMove == EPoyingMoveType::Chop ||
         EndedMove == EPoyingMoveType::Light4 ||
         EndedMove == EPoyingMoveType::Light5 ||
         EndedMove == EPoyingMoveType::Light6);
    CurrentMove = EPoyingMoveType::Idle;
    MoveElapsedSeconds = 0.f;
    PrevMoveElapsed = 0.f;
    FallbackMusouPhase = -1;
    bComboWindowOpen = false;
    bSteeringWindowOpen = false;
    bSurgeActive = false;
    bDashAttackActive = false;
    bExFinisherActive = false;
    bExBurstUsedThisChain = false;
    bHeavyWaveSpawnedThisSwing = false;
    GapCloseTimer = 0.f;
    GapCloseVelocity = FVector::ZeroVector;
    SetBladePulseWindowState(false);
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
    if (bEndedLightAttack)
    {
        PostAttackRecoveryTimer = 0.08f;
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
    camp::resetComboImmediately(ComboHeat);
    ComboCount = 0;
    bComboHeatPreserved = false;
    bSwitchCancelChainReady = false;
    SwitchCancelChainTimer = 0.f;
    CurrentAura = camp::computeAuraStats(0);
    UpdateComboFeverState();
}

float UPoyingCombatComponent::GetComboHeatPercent() const
{
    return FMath::Clamp(ComboHeat.heatNormalized, 0.f, 1.f);
}

bool UPoyingCombatComponent::IsComboHeatPreserved() const
{
    return bComboHeatPreserved;
}

bool UPoyingCombatComponent::IsBladePulseWindowOpen() const
{
    return bBladePulseWindowCurrentlyOpen;
}

int32 UPoyingCombatComponent::GetCurrentAuraTier() const
{
    return static_cast<int32>(CurrentAura.tier);
}

bool UPoyingCombatComponent::IsTimedGuandaoAttack() const
{
    return bUsingFallbackMoveTimer && CurrentMove != EPoyingMoveType::Idle
        && CurrentMove != EPoyingMoveType::Dodge && CurrentMove != EPoyingMoveType::Guard
        && CurrentMove != EPoyingMoveType::Musou
        && HeroOwner.IsValid() && HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::Guandao;
}

bool UPoyingCombatComponent::IsTimedGuandaoMusou() const
{
    return bUsingFallbackMoveTimer && CurrentMove == EPoyingMoveType::Musou
        && HeroOwner.IsValid() && HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::Guandao;
}

float UPoyingCombatComponent::GetGuandaoClipProgress() const
{
    if (IsTimedGuandaoMusou())
    {
        return camp::warlordMusouClipProgress(MoveElapsedSeconds);
    }
    if (CurrentMove == EPoyingMoveType::Guard || CurrentMove == EPoyingMoveType::Dodge)
    {
        const float Duration = CurrentMove == EPoyingMoveType::Guard ? .42f : .24f;
        return FMath::Clamp(MoveElapsedSeconds / Duration, 0.f, 1.f);
    }
    if (IsTimedGuandaoAttack())
    {
        return CurrentMove == EPoyingMoveType::Sweep
            ? camp::warlordSweepClipProgress(MoveElapsedSeconds)
            : camp::warlordBranchProgress(MoveElapsedSeconds, GetSwingDataForMove(CurrentMove, camp::HeroStyle::Guandao));
    }
    float Progress = 0.f;
    bool bHeavy = false;
    GetCurrentAttackCurveProgress(Progress, bHeavy);
    return Progress;
}

bool UPoyingCombatComponent::GetCurrentAttackCurveProgress(float& OutAlpha, bool& bOutHeavyOrCharge) const
{
    if (CurrentMove == EPoyingMoveType::Idle ||
        CurrentMove == EPoyingMoveType::Dodge ||
        CurrentMove == EPoyingMoveType::Guard)
    {
        OutAlpha = 0.f;
        bOutHeavyOrCharge = false;
        return false;
    }

    float TotalDuration = 0.f;
    if (!bUsingFallbackMoveTimer && ActiveWeaponData)
    {
        if (const UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData->FindMove(CurrentMove))
        {
            TotalDuration = MoveAsset->WindupTime + MoveAsset->ActiveTime + MoveAsset->RecoveryTime;
        }
    }
    if (TotalDuration <= KINDA_SMALL_NUMBER)
    {
        const camp::HeroStyle CoreStyle = (HeroOwner.IsValid() && HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
            ? camp::HeroStyle::TwinHalberd
            : camp::HeroStyle::Guandao;
        const camp::Swing SwingData = GetSwingDataForMove(CurrentMove, CoreStyle);
        TotalDuration = SwingData.prep + SwingData.active + SwingData.recover;
    }

    OutAlpha = (TotalDuration > KINDA_SMALL_NUMBER)
        ? FMath::Clamp(MoveElapsedSeconds / TotalDuration, 0.f, 1.f)
        : 0.f;
    bOutHeavyOrCharge = IsHeavyOrChargeMove(CurrentMove)
        || (CurrentMove == EPoyingMoveType::Musou)
        || (CurrentMove == EPoyingMoveType::Light6);
    return true;
}

void UPoyingCombatComponent::RegisterComboHits(int32 AddedHits)
{
    camp::onComboHitRegistered(ComboHeat, AddedHits);
    ComboCount = ComboHeat.comboCount;
    CurrentAura = camp::computeAuraStats(ComboCount);
    UpdateComboFeverState();
}

void UPoyingCombatComponent::SetBladePulseWindowState(bool bNewOpen)
{
    if (bBladePulseWindowCurrentlyOpen != bNewOpen)
    {
        bBladePulseWindowCurrentlyOpen = bNewOpen;
        OnBladePulseWindowChanged.Broadcast(bBladePulseWindowCurrentlyOpen);
    }
}

void UPoyingCombatComponent::RefreshBladePulseWindowState()
{
    if (CurrentMove == EPoyingMoveType::Idle || bExBurstUsedThisChain || bExFinisherActive)
    {
        SetBladePulseWindowState(false);
        return;
    }

    const bool bIsHeavyOrCMove = IsHeavyOrChargeMove(CurrentMove);
    const float ActivePhaseEndSeconds = GetActivePhaseEndSeconds();
    const bool bShouldOpen = camp::isBladePulseWindowOpen(
        bIsHeavyOrCMove,
        CurrentSwingHits,
        MoveElapsedSeconds,
        ActivePhaseEndSeconds,
        0.22f);
    SetBladePulseWindowState(bShouldOpen);
}

float UPoyingCombatComponent::GetActivePhaseStartSeconds() const
{
    if (!bUsingFallbackMoveTimer && ActiveWeaponData)
    {
        if (const UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData->FindMove(CurrentMove))
        {
            return MoveAsset->WindupTime;
        }
    }
    const camp::HeroStyle CoreStyle = (HeroOwner.IsValid() && HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;
    return GetSwingDataForMove(CurrentMove, CoreStyle).prep;
}

float UPoyingCombatComponent::GetActivePhaseEndSeconds() const
{
    if (!bUsingFallbackMoveTimer && ActiveWeaponData)
    {
        if (const UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData->FindMove(CurrentMove))
        {
            return MoveAsset->WindupTime + MoveAsset->ActiveTime;
        }
    }
    const camp::HeroStyle CoreStyle = (HeroOwner.IsValid() && HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;
    const camp::Swing SwingData = GetSwingDataForMove(CurrentMove, CoreStyle);
    return SwingData.prep + SwingData.active;
}

void UPoyingCombatComponent::SpawnHeavyAuraBladeWave()
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid() || CurrentAura.bladeWaveRangeCm <= 0.f)
    {
        return;
    }

    UPoyingPoolSubsystem* Pool = World->GetSubsystem<UPoyingPoolSubsystem>();
    if (!Pool)
    {
        return;
    }

    FVector ForwardDir = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
    if (ForwardDir.IsNearlyZero())
    {
        ForwardDir = FVector::ForwardVector;
    }
    const FVector SpawnLoc = HeroOwner->GetActorLocation() + ForwardDir * 90.f + FVector(0.f, 0.f, 46.f);

    const UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData ? ActiveWeaponData->FindMove(CurrentMove) : nullptr;
    const camp::HeroStyle CoreStyle = (HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;
    const int32 BaseDmg = MoveAsset ? MoveAsset->BaseDamage : GetSwingDataForMove(CurrentMove, CoreStyle).damage;
    const int32 WaveDmg = FMath::Max(1, BaseDmg);

    Pool->SpawnPooledBladeWave(
        HeroOwner.Get(),
        SpawnLoc,
        ForwardDir,
        CurrentAura.bladeWaveRangeCm,
        WaveDmg,
        GetCurrentAuraTier(),
        false);
}

void UPoyingCombatComponent::SpawnExBurstBladeWave()
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid())
    {
        return;
    }

    UPoyingPoolSubsystem* Pool = World->GetSubsystem<UPoyingPoolSubsystem>();
    if (!Pool)
    {
        return;
    }

    FVector ForwardDir = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
    if (ForwardDir.IsNearlyZero())
    {
        ForwardDir = FVector::ForwardVector;
    }
    const FVector SpawnLoc = HeroOwner->GetActorLocation() + ForwardDir * 95.f + FVector(0.f, 0.f, 48.f);

    const UPoyingMoveDataAsset* FinisherAsset = ActiveWeaponData ? ActiveWeaponData->FindMove(EPoyingMoveType::C6_Finisher) : nullptr;
    const camp::HeroStyle CoreStyle = (HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;
    const int32 BaseFinisherDmg = FinisherAsset ? FinisherAsset->BaseDamage : GetSwingDataForMove(EPoyingMoveType::C6_Finisher, CoreStyle).damage;
    const int32 ExWaveDmg = FMath::Max(1, FMath::RoundToInt(static_cast<float>(BaseFinisherDmg) * 1.45f));

    Pool->SpawnPooledBladeWave(
        HeroOwner.Get(),
        SpawnLoc,
        ForwardDir,
        1200.f,
        ExWaveDmg,
        FMath::Max(3, GetCurrentAuraTier()),
        true);
}

bool UPoyingCombatComponent::TriggerSwitchCancelAttack()
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid() || !HeroOwner->IsAlive() || CurrentMove == EPoyingMoveType::Musou)
    {
        return false;
    }

    const bool bTriggeredDuringPulse = IsBladePulseWindowOpen();
    SetBladePulseWindowState(false);

    if (USkeletalMeshComponent* SkelMesh = HeroOwner->GetMesh())
    {
        if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
        {
            AnimInst->Montage_Stop(0.05f);
        }
    }
    if (BladeTrace.IsValid())
    {
        BladeTrace->EndBladeSweep();
        BladeTrace->ResetHitDeduplication();
    }

    // Zero-recovery cancel: clear move lock immediately while priming N2 (Return) continuation
    CurrentMove = EPoyingMoveType::Idle;
    PostAttackRecoveryTimer = 0.f;
    MoveElapsedSeconds = 0.f;
    PrevMoveElapsed = 0.f;
    QueuedInput = EPoyingCombatInput::None;
    InputBufferRemaining = 0.f;
    CurrentSwingHits = 0;
    FallbackMusouPhase = -1;
    bComboWindowOpen = true;
    bSteeringWindowOpen = false;
    bSurgeActive = false;
    bDashAttackActive = false;
    bExFinisherActive = false;
    bExBurstUsedThisChain = false;
    bHeavyWaveSpawnedThisSwing = false;
    bUsingFallbackMoveTimer = false;
    GapCloseTimer = 0.f;
    GapCloseVelocity = FVector::ZeroVector;
    FallbackStruckActors.Reset();

    bSwitchCancelChainReady = true;
    SwitchCancelChainTimer = 0.85f;
    SwitchCancelWeaponPoseTimer = 0.18f;

    AddMusou(bTriggeredDuringPulse ? 14.f : 8.f);

    const FVector HeroLoc = HeroOwner->GetActorLocation();
    FVector HeroForward = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
    if (HeroForward.IsNearlyZero())
    {
        HeroForward = FVector::ForwardVector;
    }
    const FVector ClusterPoint = HeroLoc + HeroForward * 155.f;
    const float WhirlRadiusCm = 340.f + CurrentAura.extraReachCm;
    const double WhirlRadiusSq = FMath::Square(static_cast<double>(WhirlRadiusCm));

    HeroOwner->SetWeaponSwingTransform(165.f, 0.f);

    // Deflect nearby enemy projectiles & shatter props within whirlwind
    for (TActorIterator<APoyingProjectile> ArrowIt(World); ArrowIt; ++ArrowIt)
    {
        APoyingProjectile* Arrow = *ArrowIt;
        if (Arrow && Arrow->IsActiveProjectile() && FVector::DistSquared2D(HeroLoc, Arrow->GetActorLocation()) <= WhirlRadiusSq)
        {
            if (Arrow->DeflectByBlade())
            {
                AddMusou(10.f);
                RegisterComboHits(1);
                OnCalloutTriggered.Broadcast(EPoyingCalloutType::Deflect, 1.1f);
            }
        }
    }

    for (TActorIterator<APoyingDestructibleProp> PropIt(World); PropIt; ++PropIt)
    {
        APoyingDestructibleProp* Prop = *PropIt;
        if (Prop && Prop->IsIntact() && FVector::DistSquared2D(HeroLoc, Prop->GetActorLocation()) <= WhirlRadiusSq)
        {
            if (Prop->TriggerDestroy(HeroOwner.Get()))
            {
                OnCalloutTriggered.Broadcast(EPoyingCalloutType::Explosion, 1.25f);
            }
        }
    }

    const UPoyingMoveDataAsset* ChopAsset = ActiveWeaponData ? ActiveWeaponData->FindMove(EPoyingMoveType::Chop) : nullptr;
    const camp::HeroStyle CoreStyle = (HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;
    const int32 SwitchDamage = FMath::Max(2, ChopAsset ? ChopAsset->BaseDamage : GetSwingDataForMove(EPoyingMoveType::Chop, CoreStyle).damage);

    int32 StruckEnemies = 0;
    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Enemy = *It;
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }

        const FVector EnemyLoc = Enemy->GetActorLocation();
        if (FMath::Abs(EnemyLoc.Z - HeroLoc.Z) > 220.0)
        {
            continue;
        }
        if (FVector::DistSquared2D(HeroLoc, EnemyLoc) > WhirlRadiusSq)
        {
            continue;
        }

        FHitResult WallHit;
        FCollisionQueryParams WallParams(SCENE_QUERY_STAT(PoyingSwitchCancelLOS), false, HeroOwner.Get());
        WallParams.AddIgnoredActor(Enemy);
        if (World->LineTraceSingleByChannel(WallHit, HeroLoc + FVector(0.f, 0.f, 50.f), EnemyLoc + FVector(0.f, 0.f, 50.f), ECC_Visibility, WallParams))
        {
            continue;
        }

        const EPoyingEnemyKind Kind = Enemy->GetEnemyKind();
        const bool bRegularEnemy = (Kind != EPoyingEnemyKind::General && Kind != EPoyingEnemyKind::Captain);
        const FVector ToCluster = ClusterPoint - EnemyLoc;
        const float DistToCluster = static_cast<float>(ToCluster.Size2D());

        const float SwitchHitStopSec = HitFeelTuning.LightHitStopMs * 0.001f;
        const FVector SwitchSlashDir = HeroOwner->GetActorRightVector().GetSafeNormal2D();

        FPoyingHitRequest Req{};
        Req.Attacker = HeroOwner.Get();
        Req.HitLocation = EnemyLoc + FVector(0.f, 0.f, 45.f);
        Req.Damage = SwitchDamage;
        Req.bBreaksFrontalShield = true;
        Req.bHeavyImpact = false;
        Req.PoiseDamage = 24.f * CurrentAura.poiseDamageMult;
        Req.HitStopSec = SwitchHitStopSec;
        Req.MicroShakeCm = HitFeelTuning.EnemyMicroShakeCm;
        Req.TorsoSnapDeg = HitFeelTuning.EnemyTorsoSnapDeg;
        Req.bDelayLaunch = HitFeelTuning.bEnableDelayedLaunch;
        Req.SlashTangentDir = !SwitchSlashDir.IsNearlyZero() ? SwitchSlashDir : FVector::RightVector;

        if (bRegularEnemy && DistToCluster > 18.f)
        {
            Req.KnockbackDir = ToCluster.GetSafeNormal2D();
            Req.KnockbackSpeedCm = FMath::Clamp(DistToCluster * 3.1f * CurrentAura.gatherPullMult, 95.f, 760.f);
            Req.LaunchVerticalSpeedCm = 95.f;
        }
        else
        {
            Req.KnockbackDir = (EnemyLoc - HeroLoc).GetSafeNormal2D();
            Req.KnockbackSpeedCm = bRegularEnemy ? 40.f : 140.f;
            Req.LaunchVerticalSpeedCm = 0.f;
        }

        const FPoyingHitResult Outcome = Enemy->ReceiveBladeHit(Req);
        OnHitConfirmed.Broadcast(Enemy, Outcome.FinalDamage, Outcome.bBlockedByShield);

        if (!Outcome.bBlockedByShield)
        {
            ++StruckEnemies;
            RegisterComboHits(1);

            if (Outcome.bKilled)
            {
                ++TotalKO;
                if (TotalKO > 0 && TotalKO % 50 == 0)
                {
                    OnCalloutTriggered.Broadcast((TotalKO % 100 == 0) ? EPoyingCalloutType::Milestone100 : EPoyingCalloutType::Milestone50, (TotalKO % 100 == 0) ? 1.8f : 1.5f);
                }
                AddMusou(12.f);
                if (Kind == EPoyingEnemyKind::Captain || Kind == EPoyingEnemyKind::General)
                {
                    StartBossKillCam(0.45f, 0.2f);
                    OnCalloutTriggered.Broadcast(EPoyingCalloutType::BossSlain, 1.5f);
                }
            }
        }
    }

    if (StruckEnemies > 0)
    {
        const FVector SwitchSlashDir = HeroOwner->GetActorRightVector().GetSafeNormal2D();
        HeroOwner->TriggerSelectiveHitStop(HitFeelTuning.LightHitStopMs * 0.001f);
        HeroOwner->TriggerDirectionalImpactCamera(
            !SwitchSlashDir.IsNearlyZero() ? SwitchSlashDir : FVector::RightVector,
            bTriggeredDuringPulse,
            false,
            1.f);
    }
    OnSwingStarted.Broadcast(EPoyingMoveType::Whirl);
    return true;
}

bool UPoyingCombatComponent::TriggerLauncherUppercut()
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid() || !HeroOwner->IsAlive() || CurrentMove == EPoyingMoveType::Musou)
    {
        return false;
    }

    const UCharacterMovementComponent* HeroMoveComp = HeroOwner->GetCharacterMovement();
    if (HeroMoveComp && HeroMoveComp->IsFalling())
    {
        return false;
    }

    SetBladePulseWindowState(false);

    if (USkeletalMeshComponent* SkelMesh = HeroOwner->GetMesh())
    {
        if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
        {
            AnimInst->Montage_Stop(0.05f);
        }
    }
    if (BladeTrace.IsValid())
    {
        BladeTrace->EndBladeSweep();
        BladeTrace->ResetHitDeduplication();
    }

    CurrentMove = EPoyingMoveType::Lift;
    MoveElapsedSeconds = 0.f;
    PrevMoveElapsed = 0.f;
    QueuedInput = EPoyingCombatInput::None;
    InputBufferRemaining = 0.f;
    CurrentSwingHits = 0;
    FallbackMusouPhase = -1;
    CurrentSwingHitstopUsedSec = 0.f;
    bFrozenOnceThisSwing = false;
    bComboWindowOpen = false;
    bSteeringWindowOpen = false;
    bSurgeActive = false;
    bDashAttackActive = false;
    bExFinisherActive = false;
    bHeavyWaveSpawnedThisSwing = false;
    bSwitchCancelChainReady = false;
    SwitchCancelChainTimer = 0.f;
    SwitchCancelWeaponPoseTimer = 0.f;
    GapCloseTimer = 0.f;
    GapCloseVelocity = FVector::ZeroVector;
    bUsingFallbackMoveTimer = false;
    FallbackStruckActors.Reset();

    if (bRiposteConsumedThisSwing)
    {
        RiposteBuffTimer = 0.f;
        bRiposteConsumedThisSwing = false;
    }
    if (JustDodgeSurgeTimer > 0.f)
    {
        bSurgeActive = true;
        JustDodgeSurgeTimer = 0.f;
    }

    // Snap toward locked or nearest frontal target so the uppercut connects cleanly
    AActor* SnapTarget = HeroOwner->GetHardLockTarget();
    if (!SnapTarget)
    {
        SnapTarget = HeroOwner->FindSoftLockTarget(420.f, 65.f);
    }
    if (SnapTarget)
    {
        const FVector DirToTarget2D = (SnapTarget->GetActorLocation() - HeroOwner->GetActorLocation()).GetSafeNormal2D();
        if (!DirToTarget2D.IsNearlyZero())
        {
            HeroOwner->SetActorRotation(DirToTarget2D.Rotation());
        }
    }

    // Open follow-up leap window immediately so Space right after C launches into air-juggle
    LaunchFollowWindowTimer = 0.70f;

    bool bPlayedMontage = false;
    if (ActiveWeaponData && HeroOwner->GetMesh())
    {
        if (UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData->FindMove(EPoyingMoveType::Lift))
        {
            if (MoveAsset->Montage)
            {
                if (UAnimInstance* AnimInst = HeroOwner->GetMesh()->GetAnimInstance())
                {
                    const float BoonSpeedScale = BoonComp.IsValid() ? BoonComp->GetAttackSpeedScale(ComboCount) : 1.f;
                    const float AuraSpeedScale = CurrentAura.attackSpeedMult;
                    const float PlayedLength = AnimInst->Montage_Play(MoveAsset->Montage, MoveAsset->PlayRate * BoonSpeedScale * AuraSpeedScale);
                    bPlayedMontage = (PlayedLength > 0.f);
                }
            }
        }
    }
    bUsingFallbackMoveTimer = !bPlayedMontage;

    TriggerCameraFovKick(3.2f);
    if (!IsTimedGuandaoAttack())
    {
        OnSwingStarted.Broadcast(EPoyingMoveType::Lift);
    }
    return true;
}

bool UPoyingCombatComponent::TryTriggerLaunchChaseJump()
{
    if (LaunchFollowWindowTimer <= 0.f || !HeroOwner.IsValid() || !HeroOwner->IsAlive() || HeroOwner->IsMounted())
    {
        return false;
    }

    UCharacterMovementComponent* HeroMoveComp = HeroOwner->GetCharacterMovement();
    if (!HeroMoveComp || HeroMoveComp->IsFalling())
    {
        return false;
    }

    LaunchFollowWindowTimer = 0.f;
    QueuedInput = EPoyingCombatInput::None;
    InputBufferRemaining = 0.f;
    SetBladePulseWindowState(false);

    if (USkeletalMeshComponent* SkelMesh = HeroOwner->GetMesh())
    {
        if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
        {
            AnimInst->Montage_Stop(0.05f);
        }
    }
    OnMoveMontageEnded();

    FVector HeroForward = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
    if (HeroForward.IsNearlyZero())
    {
        HeroForward = FVector::ForwardVector;
    }

    HeroOwner->LaunchCharacter(HeroForward * 180.f + FVector(0.f, 0.f, 660.f), true, true);
    TriggerCameraFovKick(3.2f);

    return true;
}

int32 UPoyingCombatComponent::ExecuteMidAirHoverSlashSweep(int32 AirStep, float SweepRadiusCm)
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid() || !HeroOwner->IsAlive())
    {
        return 0;
    }

    const FVector HeroLoc = HeroOwner->GetActorLocation();
    FVector HeroForward = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
    if (HeroForward.IsNearlyZero())
    {
        HeroForward = FVector::ForwardVector;
    }
    const float EffectiveRadiusCm = FMath::Max(100.f, SweepRadiusCm) + CurrentAura.extraReachCm * 0.4f;
    const double MaxDistSq = FMath::Square(static_cast<double>(EffectiveRadiusCm));

    const EPoyingMoveType StepMove = (AirStep == 1)
        ? EPoyingMoveType::Light
        : ((AirStep == 2) ? EPoyingMoveType::Return : EPoyingMoveType::Chop);
    const UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData ? ActiveWeaponData->FindMove(StepMove) : nullptr;
    const camp::HeroStyle CoreStyle = (HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;
    const int32 SlashDamage = FMath::Max(1, MoveAsset ? MoveAsset->BaseDamage : GetSwingDataForMove(StepMove, CoreStyle).damage);

    const FVector JuggleSuspendPoint = HeroLoc + HeroForward * 135.f;
    int32 HitEnemies = 0;

    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Enemy = *It;
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }

        const FVector EnemyLoc = Enemy->GetActorLocation();
        if (FMath::Abs(EnemyLoc.Z - HeroLoc.Z) > 235.0)
        {
            continue;
        }
        if (FVector::DistSquared2D(HeroLoc, EnemyLoc) > MaxDistSq)
        {
            continue;
        }

        FHitResult WallHit;
        FCollisionQueryParams WallParams(SCENE_QUERY_STAT(PoyingAirJuggleLOS), false, HeroOwner.Get());
        WallParams.AddIgnoredActor(Enemy);
        if (World->LineTraceSingleByChannel(WallHit, HeroLoc + FVector(0.f, 0.f, 40.f), EnemyLoc + FVector(0.f, 0.f, 40.f), ECC_Visibility, WallParams))
        {
            continue;
        }

        const UCharacterMovementComponent* EnemyMove = Enemy->GetCharacterMovement();
        const bool bEnemyAirborne = (EnemyMove != nullptr && EnemyMove->IsFalling());
        const FVector ToSuspend = JuggleSuspendPoint - EnemyLoc;
        const float DistToSuspend = static_cast<float>(ToSuspend.Size2D());

        const float AirComboSign = ((AirStep % 2) == 0) ? -1.f : 1.f;
        const FVector AirRight = HeroOwner->GetActorRightVector().GetSafeNormal2D();
        const FVector AirSlashDir = (!AirRight.IsNearlyZero() ? AirRight : FVector::RightVector) * AirComboSign;

        FPoyingHitRequest Req{};
        Req.Attacker = HeroOwner.Get();
        Req.HitLocation = EnemyLoc + FVector(0.f, 0.f, 45.f);
        Req.Damage = SlashDamage;
        Req.bBreaksFrontalShield = (AirStep >= 3);
        Req.bHeavyImpact = false;
        Req.PoiseDamage = ((AirStep >= 3) ? 20.f : 14.f) * CurrentAura.poiseDamageMult;
        Req.HitStopSec = HitFeelTuning.LightHitStopMs * 0.001f;
        Req.MicroShakeCm = HitFeelTuning.EnemyMicroShakeCm;
        Req.TorsoSnapDeg = HitFeelTuning.EnemyTorsoSnapDeg;
        Req.bDelayLaunch = false;
        Req.SlashTangentDir = AirSlashDir;

        if (bEnemyAirborne)
        {
            Req.KnockbackDir = (DistToSuspend > 15.f) ? ToSuspend.GetSafeNormal2D() : HeroForward;
            Req.KnockbackSpeedCm = (DistToSuspend > 15.f) ? FMath::Min(DistToSuspend * 2.4f, 240.f) : 25.f;
            Req.LaunchVerticalSpeedCm = 160.f;
        }
        else
        {
            Req.KnockbackDir = (EnemyLoc - HeroLoc).GetSafeNormal2D();
            Req.KnockbackSpeedCm = 120.f;
            Req.LaunchVerticalSpeedCm = 0.f;
        }

        const FPoyingHitResult Outcome = Enemy->ReceiveBladeHit(Req);
        OnHitConfirmed.Broadcast(Enemy, Outcome.FinalDamage, Outcome.bBlockedByShield);

        if (!Outcome.bBlockedByShield)
        {
            ++HitEnemies;
            if (bEnemyAirborne && Enemy->IsAlive() && !Outcome.bBossPoiseAbsorbed)
            {
                const FVector KeepSuspendedVel(
                    Req.KnockbackDir.X * static_cast<double>(Req.KnockbackSpeedCm),
                    Req.KnockbackDir.Y * static_cast<double>(Req.KnockbackSpeedCm),
                    160.0);
                Enemy->LaunchCharacter(KeepSuspendedVel, true, true);
            }

            RegisterComboHits(1);
            AddMusou(9.f);

            if (Outcome.bKilled)
            {
                ++TotalKO;
                if (TotalKO > 0 && TotalKO % 50 == 0)
                {
                    OnCalloutTriggered.Broadcast((TotalKO % 100 == 0) ? EPoyingCalloutType::Milestone100 : EPoyingCalloutType::Milestone50, (TotalKO % 100 == 0) ? 1.8f : 1.5f);
                }
                AddMusou(12.f);
                const EPoyingEnemyKind Kind = Enemy->GetEnemyKind();
                if (Kind == EPoyingEnemyKind::Captain || Kind == EPoyingEnemyKind::General)
                {
                    StartBossKillCam(0.45f, 0.2f);
                    OnCalloutTriggered.Broadcast(EPoyingCalloutType::BossSlain, 1.5f);
                }
            }
        }
    }

    if (HitEnemies > 0)
    {
        const float AirComboSign = ((AirStep % 2) == 0) ? -1.f : 1.f;
        const FVector AirRight = HeroOwner->GetActorRightVector().GetSafeNormal2D();
        const FVector AirSlashDir = (!AirRight.IsNearlyZero() ? AirRight : FVector::RightVector) * AirComboSign;
        HeroOwner->TriggerSelectiveHitStop(HitFeelTuning.LightHitStopMs * 0.001f);
        HeroOwner->TriggerDirectionalImpactCamera(AirSlashDir, AirStep >= 3, false, AirComboSign);
    }
    OnSwingStarted.Broadcast(StepMove);
    return HitEnemies;
}

int32 UPoyingCombatComponent::ExecuteAirPlungeLandingImpact(float SlamRadiusCm)
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid() || !HeroOwner->IsAlive())
    {
        return 0;
    }

    const FVector HeroLoc = HeroOwner->GetActorLocation();
    const float EffectiveRadiusCm = FMath::Max(160.f, SlamRadiusCm) + CurrentAura.extraReachCm * 0.35f;
    const double MaxDistSq = FMath::Square(static_cast<double>(EffectiveRadiusCm));

    // Shatter nearby destructible props
    for (TActorIterator<APoyingDestructibleProp> PropIt(World); PropIt; ++PropIt)
    {
        APoyingDestructibleProp* Prop = *PropIt;
        if (Prop && Prop->IsIntact() && FVector::DistSquared2D(HeroLoc, Prop->GetActorLocation()) <= MaxDistSq)
        {
            if (Prop->TriggerDestroy(HeroOwner.Get()))
            {
                OnCalloutTriggered.Broadcast(EPoyingCalloutType::Explosion, 1.25f);
            }
        }
    }

    const UPoyingMoveDataAsset* SlamAsset = ActiveWeaponData ? ActiveWeaponData->FindMove(EPoyingMoveType::AirSlam) : nullptr;
    const camp::HeroStyle CoreStyle = (HeroOwner->GetWeaponStyle() == EPoyingWeaponStyle::TwinHalberd)
        ? camp::HeroStyle::TwinHalberd
        : camp::HeroStyle::Guandao;
    int32 SlamDamage = FMath::Max(2, SlamAsset ? SlamAsset->BaseDamage : GetSwingDataForMove(EPoyingMoveType::AirSlam, CoreStyle).damage);
    if (BoonComp.IsValid())
    {
        SlamDamage = FMath::Max(1, FMath::RoundToInt(static_cast<float>(SlamDamage) * BoonComp->GetHeavyDamageScale()));
    }

    int32 StruckEnemies = 0;
    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Enemy = *It;
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }
        // Skip enemies already struck by the mid-air AirSlam sweep during this plunge
        if (CurrentMove == EPoyingMoveType::AirSlam && FallbackStruckActors.Contains(Enemy))
        {
            continue;
        }

        const FVector EnemyLoc = Enemy->GetActorLocation();
        if (FMath::Abs(EnemyLoc.Z - HeroLoc.Z) > 220.0)
        {
            continue;
        }
        if (FVector::DistSquared2D(HeroLoc, EnemyLoc) > MaxDistSq)
        {
            continue;
        }

        FHitResult WallHit;
        FCollisionQueryParams WallParams(SCENE_QUERY_STAT(PoyingAirPlungeSlamLOS), false, HeroOwner.Get());
        WallParams.AddIgnoredActor(Enemy);
        if (World->LineTraceSingleByChannel(WallHit, HeroLoc + FVector(0.f, 0.f, 45.f), EnemyLoc + FVector(0.f, 0.f, 45.f), ECC_Visibility, WallParams))
        {
            continue;
        }

        FPoyingHitRequest Req{};
        Req.Attacker = HeroOwner.Get();
        Req.HitLocation = EnemyLoc + FVector(0.f, 0.f, 45.f);
        Req.KnockbackDir = (EnemyLoc - HeroLoc).GetSafeNormal2D();
        if (Req.KnockbackDir.IsNearlyZero())
        {
            Req.KnockbackDir = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
        }
        Req.Damage = SlamDamage;
        Req.KnockbackSpeedCm = 460.f * CurrentAura.bowlingKnockbackMult;
        Req.LaunchVerticalSpeedCm = 280.f;
        Req.bBreaksFrontalShield = true;
        Req.bHeavyImpact = true;
        Req.PoiseDamage = 36.f * CurrentAura.poiseDamageMult;
        Req.HitStopSec = HitFeelTuning.HeavyHitStopMs * 0.001f;
        Req.MicroShakeCm = HitFeelTuning.EnemyMicroShakeCm;
        Req.TorsoSnapDeg = HitFeelTuning.EnemyTorsoSnapDeg;
        Req.bDelayLaunch = HitFeelTuning.bEnableDelayedLaunch;
        Req.SlashTangentDir = HeroOwner->GetActorForwardVector().GetSafeNormal2D();

        const FPoyingHitResult Outcome = Enemy->ReceiveBladeHit(Req);
        OnHitConfirmed.Broadcast(Enemy, Outcome.FinalDamage, Outcome.bBlockedByShield);

        if (!Outcome.bBlockedByShield)
        {
            ++StruckEnemies;
            if (CurrentMove == EPoyingMoveType::AirSlam)
            {
                FallbackStruckActors.Add(Enemy);
            }
            RegisterComboHits(1);
            AddMusou(12.f);

            if (Outcome.bKilled)
            {
                ++TotalKO;
                if (TotalKO > 0 && TotalKO % 50 == 0)
                {
                    OnCalloutTriggered.Broadcast((TotalKO % 100 == 0) ? EPoyingCalloutType::Milestone100 : EPoyingCalloutType::Milestone50, (TotalKO % 100 == 0) ? 1.8f : 1.5f);
                }
                AddMusou(12.f);
                const EPoyingEnemyKind Kind = Enemy->GetEnemyKind();
                if (Kind == EPoyingEnemyKind::Captain || Kind == EPoyingEnemyKind::General)
                {
                    StartBossKillCam(0.45f, 0.2f);
                    OnCalloutTriggered.Broadcast(EPoyingCalloutType::BossSlain, 1.5f);
                }
            }
        }
    }

    if (StruckEnemies > 0)
    {
        const FVector SlamForward = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
        HeroOwner->TriggerSelectiveHitStop(HitFeelTuning.HeavyHitStopMs * 0.001f);
        HeroOwner->TriggerDirectionalImpactCamera(
            !SlamForward.IsNearlyZero() ? SlamForward : FVector::ForwardVector,
            true,
            false,
            1.f);
        OnCalloutTriggered.Broadcast(EPoyingCalloutType::AirSlam, 0.95f);
    }
    else
    {
        TriggerCameraFovKick(3.0f);
    }
    return StruckEnemies;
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
    if (bDashAttackActive || bExFinisherActive)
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
        if (PostAttackRecoveryTimer > 0.f &&
            (QueuedInput == EPoyingCombatInput::Light || QueuedInput == EPoyingCombatInput::Heavy))
        {
            return false;
        }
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
    if (QueuedInput == EPoyingCombatInput::Heavy && bBladePulseWindowCurrentlyOpen && !bExBurstUsedThisChain)
    {
        return true;
    }
    if (QueuedInput == EPoyingCombatInput::Dodge && LaunchFollowWindowTimer > 0.f)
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
        float CancelTail = bEarlyDodge ? -0.015f : (bHeavyCommit ? 0.20f : 0.045f);
        if (!bEarlyDodge && IsTimedGuandaoAttack() && !IsHeavyOrChargeMove(CurrentMove))
        {
            // The next normal starts in the outgoing pose at sample 60/80.
            CancelTail = SwingData.recover / 3.f;
        }
        else if (!bEarlyDodge)
        {
            if (CurrentMove == EPoyingMoveType::Light ||
                CurrentMove == EPoyingMoveType::Return ||
                CurrentMove == EPoyingMoveType::Light4 ||
                CurrentMove == EPoyingMoveType::Light5)
            {
                CancelTail = 0.06f; // Opens at 0.44s (prep 0.16 + active 0.22 + 0.06); buffered clicks in [0.22s .. 0.62s] chain cleanly
            }
            else if (CurrentMove == EPoyingMoveType::Chop || CurrentMove == EPoyingMoveType::Light6)
            {
                CancelTail = 0.08f; // Opens at 0.50s (prep 0.18 + active 0.24 + 0.08); buffered clicks in [0.28s .. 0.70s] chain cleanly
            }
        }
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
        if (Previous == EPoyingMoveType::Idle && bSwitchCancelChainReady && SwitchCancelChainTimer > 0.f)
        {
            return EPoyingMoveType::Lift;
        }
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

    if (Previous == EPoyingMoveType::Idle && bSwitchCancelChainReady && SwitchCancelChainTimer > 0.f)
    {
        return EPoyingMoveType::Return;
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
    const bool bFromSwitchCancel = (bSwitchCancelChainReady && SwitchCancelChainTimer > 0.f);
    const bool bTriggeringExBurst = (InputKey == EPoyingCombatInput::Heavy && bBladePulseWindowCurrentlyOpen && !bExBurstUsedThisChain);

    SetBladePulseWindowState(false);

    if (bTriggeringExBurst)
    {
        bExBurstUsedThisChain = true;
        bExFinisherActive = true;
        CurrentMove = EPoyingMoveType::C6_Finisher;
        AddMusou(12.f);
    }
    else
    {
        bExFinisherActive = false;
        if (InputKey == EPoyingCombatInput::Light || PreviousMove == EPoyingMoveType::Idle)
        {
            bExBurstUsedThisChain = false;
        }
        CurrentMove = ResolveNextMove(CurrentMove, InputKey, HasAirborneEnemyNearby());
    }

    bSwitchCancelChainReady = false;
    SwitchCancelChainTimer = 0.f;
    SwitchCancelWeaponPoseTimer = 0.f;
    GapCloseTimer = 0.f;
    GapCloseVelocity = FVector::ZeroVector;

    MoveElapsedSeconds = 0.f;
    PrevMoveElapsed = 0.f;
    PostAttackRecoveryTimer = 0.f;
    CurrentSwingHits = 0;
    FallbackMusouPhase = -1;
    CurrentSwingHitstopUsedSec = 0.f;
    bFrozenOnceThisSwing = false;
    bComboWindowOpen = false;
    bSteeringWindowOpen = false;
    bSurgeActive = false;
    bDashAttackActive = false;
    bHeavyWaveSpawnedThisSwing = bTriggeringExBurst;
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

    // Soft-lock / hard-lock snap & Magnetic Gap-Closer (Pillar 2)
    const bool bFromIdleOrSwitch = (PreviousMove == EPoyingMoveType::Idle) || bFromSwitchCancel;
    const bool bIsAttackInput = (InputKey == EPoyingCombatInput::Light || InputKey == EPoyingCombatInput::Heavy);
    bool bStartedGapClose = false;

    if (HeroOwner.IsValid() && CurrentMove != EPoyingMoveType::Dodge && CurrentMove != EPoyingMoveType::Guard)
    {
        const UCharacterMovementComponent* HeroMoveComp = HeroOwner->GetCharacterMovement();
        const bool bOnGround = (!HeroMoveComp || !HeroMoveComp->IsFalling());
        const bool bCanGapClose = bOnGround && bFromIdleOrSwitch && bIsAttackInput && (CurrentMove != EPoyingMoveType::Musou);
        const float SoftLockRangeCm = (bCanGapClose || bTriggeringExBurst)
            ? FMath::Max(420.f, CurrentAura.gapCloseMaxRangeCm)
            : 420.f;

        AActor* SnapTarget = HeroOwner->GetHardLockTarget();
        if (!SnapTarget)
        {
            SnapTarget = HeroOwner->FindSoftLockTarget(SoftLockRangeCm, 60.f);
        }
        if (SnapTarget)
        {
            const FVector DeltaToTarget = SnapTarget->GetActorLocation() - HeroOwner->GetActorLocation();
            const FVector DirToTarget2D = DeltaToTarget.GetSafeNormal2D();
            if (!DirToTarget2D.IsNearlyZero())
            {
                HeroOwner->SetActorRotation(DirToTarget2D.Rotation());
            }

            if (bCanGapClose && !DirToTarget2D.IsNearlyZero())
            {
                const float Dist2D = static_cast<float>(DeltaToTarget.Size2D());
                const float SlideCm = camp::computeGapCloserSlideCm(Dist2D, 210.f, CurrentAura.gapCloseMaxRangeCm, 145.f);
                if (SlideCm > 10.f)
                {
                    constexpr float kGapCloseDurationSec = 0.11f;
                    GapCloseTimer = kGapCloseDurationSec;
                    GapCloseVelocity = DirToTarget2D * (SlideCm / kGapCloseDurationSec);
                    bStartedGapClose = true;
                    TriggerCameraFovKick(2.8f);
                }
            }
        }
    }

    // Dash / Sprint Opening Attack: empower neutral Light or Heavy attack after dodge or while sprinting
    const bool bFromIdle = (PreviousMove == EPoyingMoveType::Idle);
    const float HeroGroundSpeed = HeroOwner.IsValid() ? static_cast<float>(HeroOwner->GetVelocity().Size2D()) : 0.f;
    if (bFromIdle && bIsAttackInput && !bTriggeringExBurst && (DashAttackWindowTimer > 0.f || HeroGroundSpeed >= 460.f))
    {
        bDashAttackActive = true;
        DashAttackWindowTimer = 0.f;
        TriggerCameraFovKick(3.5f);
        if (HeroOwner.IsValid())
        {
            if (!bStartedGapClose)
            {
                const FVector LungeDir = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
                if (!LungeDir.IsNearlyZero())
                {
                    HeroOwner->LaunchCharacter(LungeDir * 650.f, true, false);
                }
            }
        }
    }

    if (bTriggeringExBurst)
    {
        SpawnExBurstBladeWave();
        TriggerCameraFovKick(6.5f);
        TriggerCameraShake(13.0f, 0.20f);
        if (UWorld* World = GetWorld())
        {
            if (HeroOwner.IsValid())
            {
                const FVector HeroLoc = HeroOwner->GetActorLocation();
                DrawDebugString(World, HeroLoc + FVector(0.f, 0.f, 175.f), TEXT("瞬华·EX!"), nullptr, FColor(255, 220, 85), 1.15f, true, 1.65f);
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
                    const bool bIsAttackMove = (CurrentMove != EPoyingMoveType::Dodge && CurrentMove != EPoyingMoveType::Guard);
                    const float BoonSpeedScale = (bIsAttackMove && BoonComp.IsValid()) ? BoonComp->GetAttackSpeedScale(ComboCount) : 1.f;
                    const float AuraSpeedScale = bIsAttackMove ? CurrentAura.attackSpeedMult : 1.f;
                    const float ExSpeedScale = (bIsAttackMove && bExFinisherActive) ? 1.22f : 1.f;
                    const float SpeedScale = BoonSpeedScale * AuraSpeedScale * ExSpeedScale;
                    const float PlayedLength = AnimInst->Montage_Play(MoveAsset->Montage, MoveAsset->PlayRate * SpeedScale);
                    bPlayedMontage = (PlayedLength > 0.f);
                }
            }
        }
    }
    bUsingFallbackMoveTimer = !bPlayedMontage;
    if (IsTimedGuandaoMusou() || (CurrentMove == EPoyingMoveType::Sweep && IsTimedGuandaoAttack()))
    {
        OnGuandaoWindup.Broadcast(CurrentMove);
    }
    // Two-handed attacks play sound and trail at release on the combat clock.
    if (!IsTimedGuandaoAttack())
    {
        OnSwingStarted.Broadcast(CurrentMove);
    }
}

void UPoyingCombatComponent::TickFallbackMove(float DeltaTime)
{
    UWorld* World = GetWorld();
    if (!World || !HeroOwner.IsValid() || CurrentMove == EPoyingMoveType::Idle)
    {
        return;
    }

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

        if (MoveElapsedSeconds >= 0.42f)
        {
            OnMoveMontageEnded();
        }
        return;
    }

    if (CurrentMove == EPoyingMoveType::Musou)
    {
        const bool bGuandao = CoreStyle == camp::HeroStyle::Guandao;
        const camp::Swing TotalSwing = GetSwingDataForMove(CurrentMove, CoreStyle);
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

        if (bGuandao)
        {
            const float StepCm = camp::warlordMusouTravelCm(MoveElapsedSeconds) - camp::warlordMusouTravelCm(PrevMoveElapsed);
            if (StepCm > 0.f)
            {
                HeroOwner->AddActorWorldOffset(HeroOwner->GetActorForwardVector().GetSafeNormal2D() * StepCm, true);
            }
        }
        else if (MoveElapsedSeconds >= TotalSwing.prep && MoveElapsedSeconds < RushEnd)
        {
            HeroOwner->AddActorWorldOffset(HeroOwner->GetActorForwardVector().GetSafeNormal2D() * (470.f * DeltaTime), true);
        }

        // Clip each Guandao tick to the beats it overlaps, including reversals.
        // The twin style keeps its single fixed-length slice per frame.
        const int32 FirstPhase = bGuandao ? 0 : FMath::Clamp(
            FMath::FloorToInt((MoveElapsedSeconds - TotalSwing.prep) / PhaseLen), 0, TotalPhases - 1);
        const int32 PhaseLimit = bGuandao ? TotalPhases : FirstPhase + 1;
        for (int32 Phase = FirstPhase; Phase < PhaseLimit; ++Phase)
        {
            const float SliceStart = bGuandao ? camp::warlordMusouBeats[Phase + 1].time
                : TotalSwing.prep + static_cast<float>(Phase) * PhaseLen;
            const float SliceEnd = bGuandao ? camp::warlordMusouBeats[Phase + 2].time
                : TotalSwing.prep + static_cast<float>(Phase + 1) * PhaseLen;
            if (MoveElapsedSeconds <= SliceStart || PrevMoveElapsed >= SliceEnd)
            {
                continue;
            }
            if (Phase != FallbackMusouPhase)
            {
                FallbackMusouPhase = Phase;
                bFrozenOnceThisSwing = false;
                FallbackStruckActors.Reset();
                if (bGuandao)
                {
                    OnGuandaoMusouBeat.Broadcast(Phase);
                }
            }

            camp::Swing Slice = camp::musouSlice(Phase, CoreStyle);
            Slice.active = SliceEnd - SliceStart;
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
                // The full-circle burst lands as the hero comes back around to the front.
                if (!bGuandao || MoveElapsedSeconds >= camp::warlordMusouImpactTime)
                {
                    PerformFallbackSweepArc(Slice, -camp::pi - 0.2f, camp::pi + 0.2f, MusouColor, PrevAng, CurrAng);
                }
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

    if (IsTimedGuandaoAttack())
    {
        if (PrevMoveElapsed < SwingData.prep && MoveElapsedSeconds >= SwingData.prep)
        {
            OnSwingStarted.Broadcast(CurrentMove);
        }

        // Plant first, then step into the swing. Preserve the original travel
        // even when a frame straddles the start or end of the step.
        const camp::Swing Original = GetBaseSwingData(CurrentMove, CoreStyle);
        const float StepEnd = SwingData.prep + SwingData.active;
        const float StepStart = StepEnd - (Original.prep + Original.active);
        const float StepTime = FMath::Min(MoveElapsedSeconds, StepEnd) - FMath::Max(PrevMoveElapsed, StepStart);
        if (StepTime > 0.f)
        {
            HeroOwner->AddActorWorldOffset(HeroOwner->GetActorForwardVector().GetSafeNormal2D() * (StepSpeedCm * StepTime), true);
        }
    }
    else if (MoveElapsedSeconds < SwingData.prep + SwingData.active)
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

        // 4-Tier Blade Aura Evolution tinting (1: silver-gold, 2: cyan-gold, 3: blazing crimson-gold, 4: violet-gold dragon)
        FColor TrailColor(232, 238, 252);
        switch (CurrentAura.tier)
        {
        case camp::AuraTier::Brave:
            TrailColor = FColor(85, 238, 255); // Tier 2: Cyan-Gold Wind
            break;
        case camp::AuraTier::Blazing:
            TrailColor = FColor(255, 58, 28);  // Tier 3: Blazing Crimson-Gold
            break;
        case camp::AuraTier::Musou:
            TrailColor = FColor(195, 75, 255); // Tier 4: Violet-Gold Dragon
            break;
        case camp::AuraTier::Fierce:
        case camp::AuraTier::None:
        default:
            TrailColor = FColor(232, 238, 252); // Tier 1: Silver-Gold
            break;
        }

        if (CurrentMove == EPoyingMoveType::C5_LaunchWave || CurrentMove == EPoyingMoveType::C6_Finisher)
        {
            if (CurrentAura.tier <= camp::AuraTier::Fierce)
            {
                TrailColor = FColor(215, 110, 255);
            }
        }
        else if (CurrentAura.tier <= camp::AuraTier::Fierce &&
                 (CurrentMove == EPoyingMoveType::Lift ||
                  CurrentMove == EPoyingMoveType::Sweep ||
                  CurrentMove == EPoyingMoveType::C3_Rush ||
                  CurrentMove == EPoyingMoveType::Whirl ||
                  CurrentMove == EPoyingMoveType::AirSlam))
        {
            TrailColor = FColor(255, 105, 45);
        }
        if (bDashAttackActive)
        {
            TrailColor = FColor(120, 235, 255); // Crisp cyan-gold burst for Dash/Sprint Cleave
        }
        if (bExFinisherActive)
        {
            TrailColor = (CurrentAura.tier == camp::AuraTier::Musou) ? FColor(225, 115, 255) : FColor(255, 85, 35);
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
    const FVector Forward = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
    const FVector Right = HeroOwner->GetActorRightVector().GetSafeNormal2D();
    const float ReachCm = SwingData.reach * 100.f + CurrentAura.extraReachCm + (bDashAttackActive ? 60.f : 0.f) + (bExFinisherActive ? 55.f : 0.f);
    const double MaxDistSq = FMath::Square(static_cast<double>(ReachCm + 35.f));
    (void)TrailColor;
    (void)PrevAngleRad;
    (void)CurrAngleRad;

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
            RegisterComboHits(1);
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
    if (CurrentMove == EPoyingMoveType::Lift) FallbackLaunchZ = 680.f;
    else if (CurrentMove == EPoyingMoveType::C5_LaunchWave) FallbackLaunchZ = 720.f;
    else if (CurrentMove == EPoyingMoveType::C6_Finisher) FallbackLaunchZ = 380.f;
    else if (CurrentMove == EPoyingMoveType::Sweep || CurrentMove == EPoyingMoveType::Whirl) FallbackLaunchZ = 320.f;
    else if (CurrentMove == EPoyingMoveType::Light6) FallbackLaunchZ = 220.f;
    Req.LaunchVerticalSpeedCm = MoveAsset ? MoveAsset->LaunchVerticalSpeedCm : FallbackLaunchZ;
    if (CurrentMove == EPoyingMoveType::Lift)
    {
        Req.LaunchVerticalSpeedCm = FMath::Max(Req.LaunchVerticalSpeedCm, 680.f);
    }
    else if (CurrentMove == EPoyingMoveType::C5_LaunchWave)
    {
        Req.LaunchVerticalSpeedCm = FMath::Max(Req.LaunchVerticalSpeedCm, 720.f);
    }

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

    Req.PoiseDamage *= CurrentAura.poiseDamageMult;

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
            const float PullScale = CurrentAura.gatherPullMult;
            Req.KnockbackSpeedCm = FMath::Min(Req.KnockbackSpeedCm * PullScale, DistToPull * 2.2f * PullScale);
        }
        else
        {
            Req.KnockbackSpeedCm = 0.f;
        }
    }
    else
    {
        Req.KnockbackSpeedCm *= CurrentAura.bowlingKnockbackMult;
    }

    if (bDashAttackActive)
    {
        Req.Damage = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Req.Damage) * 1.35f));
    }
    if (bExFinisherActive)
    {
        Req.Damage = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Req.Damage) * 1.45f));
        Req.bBreaksFrontalShield = true;
        Req.bHeavyImpact = true;
        Req.bIgnoreBossPoise = true;
        Req.PoiseDamage *= 1.45f;
    }
    if (Req.bHeavyImpact && BoonComp.IsValid())
    {
        Req.Damage = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Req.Damage) * BoonComp->GetHeavyDamageScale()));
    }
    Req.bIgnoreBossPoise = Req.bIgnoreBossPoise || (CurrentMove == EPoyingMoveType::Musou || CurrentMove == EPoyingMoveType::C6_Finisher);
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

    int32 ComboStep = 0;
    switch (CurrentMove)
    {
    case EPoyingMoveType::Light:  ComboStep = 0; break;
    case EPoyingMoveType::Return: ComboStep = 1; break;
    case EPoyingMoveType::Chop:   ComboStep = 2; break;
    case EPoyingMoveType::Light4: ComboStep = 3; break;
    case EPoyingMoveType::Light5: ComboStep = 4; break;
    case EPoyingMoveType::Light6: ComboStep = 5; break;
    default:                      ComboStep = CurrentSwingHits; break;
    }
    const float ComboSign = ((ComboStep % 2) == 0) ? 1.f : -1.f;
    const FVector HeroForward2D = HeroOwner->GetActorForwardVector().GetSafeNormal2D();
    const FVector HeroRight2D = HeroOwner->GetActorRightVector().GetSafeNormal2D();
    const bool bThrustOrHeavySlam =
        (CurrentMove == EPoyingMoveType::C3_Rush ||
         CurrentMove == EPoyingMoveType::AirSlam ||
         CurrentMove == EPoyingMoveType::C6_Finisher ||
         CurrentMove == EPoyingMoveType::Lift);
    const FVector SlashDir = bThrustOrHeavySlam
        ? (!HeroForward2D.IsNearlyZero() ? HeroForward2D : FVector::ForwardVector)
        : ((!HeroRight2D.IsNearlyZero() ? HeroRight2D : FVector::RightVector) * ComboSign);

    const bool bMusouMove = (CurrentMove == EPoyingMoveType::Musou);
    const float HitStopSec = (bMusouMove
        ? HitFeelTuning.MusouHitStopMs
        : (Req.bHeavyImpact ? HitFeelTuning.HeavyHitStopMs : HitFeelTuning.LightHitStopMs)) * 0.001f;

    Req.HitStopSec = HitStopSec;
    Req.MicroShakeCm = HitFeelTuning.EnemyMicroShakeCm;
    Req.TorsoSnapDeg = HitFeelTuning.EnemyTorsoSnapDeg;
    Req.bDelayLaunch = HitFeelTuning.bEnableDelayedLaunch;
    Req.SlashTangentDir = SlashDir;

    const FPoyingHitResult Outcome = Enemy->ReceiveBladeHit(Req);
    OnHitConfirmed.Broadcast(Enemy, Outcome.FinalDamage, Outcome.bBlockedByShield);

    if (Outcome.bBlockedByShield)
    {
        AddMusou(5.f);
        if (!bFrozenOnceThisSwing)
        {
            bFrozenOnceThisSwing = true;
            CurrentSwingHitstopUsedSec = CoreTiming.guardStop;
            HeroOwner->TriggerSelectiveHitStop(CoreTiming.guardStop);
        }
        return;
    }

    bool bBroadcastedGuardBreakCallout = false;
    if (Outcome.bGuardBroken)
    {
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

    if (bRiposteHit)
    {
        const bool bFirstRiposteHitThisSwing = !bRiposteConsumedThisSwing;
        bRiposteConsumedThisSwing = true;
        if (bFirstRiposteHitThisSwing && !bBroadcastedGuardBreakCallout)
        {
            OnCalloutTriggered.Broadcast(EPoyingCalloutType::GuardBreak, 1.15f);
        }
        if (UWorld* World = GetWorld())
        {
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
    if (CurrentMove == EPoyingMoveType::Lift || CurrentMove == EPoyingMoveType::C5_LaunchWave)
    {
        LaunchFollowWindowTimer = 0.70f;
    }
    RegisterComboHits(1);
    AddMusou(MoveAsset ? MoveAsset->MusouGainPerHit : (Req.bHeavyImpact ? 13.f : 9.f));

    // Directional spring-damped camera punch + dynamic FOV snap + micro roll kick
    HeroOwner->TriggerDirectionalImpactCamera(SlashDir, Req.bHeavyImpact || Outcome.bGuardBroken || bRiposteHit, bMusouMove, ComboSign);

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

    // Selective attacker HitStop (freezes ONLY attacker skeletal mesh; world/particles/camera stay smooth)
    if (!bFrozenOnceThisSwing && HitStopSec > 0.f)
    {
        bFrozenOnceThisSwing = true;
        CurrentSwingHitstopUsedSec = HitStopSec;
        HeroOwner->TriggerSelectiveHitStop(HitStopSec);
    }
}

void UPoyingCombatComponent::TriggerJustDodge()
{
    JustDodgeSurgeTimer = 1.4f;
    JustDodgeSlowMoTimer = 0.38f;
    AddMusou(20.f);
    AddMusou(MaxMusou * 0.18f);
    RegisterComboHits(1);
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
    (void)AttackerLocation;
    JustDodgeSurgeTimer = 1.2f;
    RiposteBuffTimer = 2.5f;
    bRiposteConsumedThisSwing = false;
    AddMusou(25.f);
    AddMusou(15.f);
    RegisterComboHits(2);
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

bool UPoyingCombatComponent::IsFramedGuandaoMove() const
{
    return IsTimedGuandaoMusou() || (CurrentMove == EPoyingMoveType::Sweep && IsTimedGuandaoAttack());
}

void UPoyingCombatComponent::TriggerCameraFovKick(float KickDeltaDeg)
{
    if (HeroCamera.IsValid())
    {
        if (IsFramedGuandaoMove()) KickDeltaDeg *= .24f * GetCameraShakeScale();
        CurrentFovKickOffset = FMath::Clamp(FMath::Max(CurrentFovKickOffset, KickDeltaDeg), -10.f, 12.f);
        HeroCamera->SetFieldOfView(BaseCameraFov + CurrentFovKickOffset);
    }
}

float UPoyingCombatComponent::GetCameraShakeScale() const
{
    if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
    {
        if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
        {
            if (const UPoyingSaveGame* SaveData = Platform->GetSaveData())
            {
                return FMath::Clamp(SaveData->CameraShakeScale, 0.f, 2.f);
            }
        }
    }

    return 1.f;
}

void UPoyingCombatComponent::TriggerCameraShake(float MagnitudeCm, float DurationSeconds)
{
    if (!HeroCameraBoom.IsValid() || MagnitudeCm <= 0.f || DurationSeconds <= 0.f)
    {
        return;
    }
    const float ShakeScale = GetCameraShakeScale();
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
    camp::Swing Data = GetBaseSwingData(InMove, Style);
    if (Style != camp::HeroStyle::Guandao)
    {
        return Data;
    }
    switch (InMove)
    {
    case EPoyingMoveType::Light:
    case EPoyingMoveType::Return:      return camp::warlordNormal(Data, .80f);
    case EPoyingMoveType::Chop:        return camp::warlordNormal(Data, .88f);
    case EPoyingMoveType::Light4:
    case EPoyingMoveType::Light5:      return camp::warlordNormal(Data, .84f);
    case EPoyingMoveType::Light6:      return camp::warlordNormal(Data, .98f);
    case EPoyingMoveType::Sweep:       return camp::warlordSweep();
    case EPoyingMoveType::Musou:       return camp::warlordMusou();
    case EPoyingMoveType::Lift:        Data.prep = .20f; Data.active = .21f; Data.recover = .32f; break;
    case EPoyingMoveType::C3_Rush:     Data.prep = .21f; Data.active = .20f; Data.recover = .34f; break;
    case EPoyingMoveType::Whirl:       Data.prep = .29f; Data.active = .30f; Data.recover = .41f; break;
    case EPoyingMoveType::C5_LaunchWave: Data.prep = .33f; Data.active = .30f; Data.recover = .42f; break;
    case EPoyingMoveType::C6_Finisher: Data.prep = .42f; Data.active = .36f; Data.recover = .52f; break;
    case EPoyingMoveType::AirSlam:     Data.prep = .21f; Data.active = .19f; Data.recover = .38f; break;
    default: break;
    }
    return Data;
}

camp::Swing UPoyingCombatComponent::GetBaseSwingData(EPoyingMoveType InMove, camp::HeroStyle Style)
{
    const bool bTwin = (Style == camp::HeroStyle::TwinHalberd);
    switch (InMove)
    {
    case EPoyingMoveType::Light:
    case EPoyingMoveType::Return:
    {
        camp::Swing Swing = camp::swing(ToCoreMove(InMove), Style);
        Swing.prep = 0.16f;
        Swing.active = 0.22f;
        Swing.recover = 0.24f;
        return Swing;
    }
    case EPoyingMoveType::Chop:
    {
        camp::Swing Swing = camp::swing(ToCoreMove(InMove), Style);
        Swing.prep = 0.18f;
        Swing.active = 0.24f;
        Swing.recover = 0.28f;
        return Swing;
    }
    case EPoyingMoveType::Light4:
        return bTwin
            ? camp::Swing{0.16f, 0.22f, 0.24f, -1.40f,  1.40f, 2.45f, 2.0f, 2}
            : camp::Swing{0.16f, 0.22f, 0.24f, -1.50f,  1.50f, 2.65f, 2.2f, 2};
    case EPoyingMoveType::Light5:
        return bTwin
            ? camp::Swing{0.16f, 0.22f, 0.24f,  1.55f, -1.55f, 2.55f, 2.2f, 2}
            : camp::Swing{0.16f, 0.22f, 0.24f,  1.65f, -1.65f, 2.75f, 2.4f, 2};
    case EPoyingMoveType::Light6:
        return bTwin
            ? camp::Swing{0.18f, 0.24f, 0.28f, -2.00f,  2.00f, 2.95f, 5.8f, 3}
            : camp::Swing{0.18f, 0.24f, 0.28f, -2.10f,  2.10f, 3.15f, 6.2f, 3};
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

bool UPoyingCombatComponent::IsHeavyOrChargeMove(EPoyingMoveType InMove)
{
    switch (InMove)
    {
    case EPoyingMoveType::Sweep:
    case EPoyingMoveType::Lift:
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

bool UPoyingCombatComponent::IsGroundedHeavyWaveMove(EPoyingMoveType InMove)
{
    switch (InMove)
    {
    case EPoyingMoveType::Sweep:
    case EPoyingMoveType::Lift:
    case EPoyingMoveType::C3_Rush:
    case EPoyingMoveType::Whirl:
    case EPoyingMoveType::C5_LaunchWave:
    case EPoyingMoveType::C6_Finisher:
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
