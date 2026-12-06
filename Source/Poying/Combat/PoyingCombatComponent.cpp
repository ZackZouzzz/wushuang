#include "Combat/PoyingCombatComponent.h"
#include "Animation/AnimInstance.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingBladeTraceComponent.h"
#include "Combat/PoyingBoonComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/PoyingMoveRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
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
        MoveElapsedSeconds += DeltaTime;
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
    bComboWindowOpen = false;
    bSteeringWindowOpen = false;
    bSurgeActive = false;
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
    CurrentSwingHits = 0;
    CurrentSwingHitstopUsedSec = 0.f;
    bFrozenOnceThisSwing = false;
    bComboWindowOpen = false;
    bSteeringWindowOpen = false;
    bSurgeActive = false;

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

    if (BladeTrace.IsValid())
    {
        BladeTrace->ResetHitDeduplication();
    }

    // Play configured Animation Montage if present
    if (ActiveWeaponData && HeroOwner.IsValid() && HeroOwner->GetMesh())
    {
        if (UPoyingMoveDataAsset* MoveAsset = ActiveWeaponData->FindMove(CurrentMove))
        {
            if (MoveAsset->Montage)
            {
                if (UAnimInstance* AnimInst = HeroOwner->GetMesh()->GetAnimInstance())
                {
                    const float SpeedScale = BoonComp.IsValid() ? BoonComp->GetAttackSpeedScale(ComboCount) : 1.f;
                    AnimInst->Montage_Play(MoveAsset->Montage, MoveAsset->PlayRate * SpeedScale);
                }
            }
        }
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
        }
        return;
    }

    // 2. Destructible battlefield props (Explosive Oil Jars & Supply Crates)
    if (APoyingDestructibleProp* Prop = Cast<APoyingDestructibleProp>(HitActor))
    {
        if (Prop->TriggerDestroy(HeroOwner.Get()))
        {
            OnCalloutTriggered.Broadcast(EPoyingCalloutType::Explosion, 1.25f);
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
    }

    ++CurrentSwingHits;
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
