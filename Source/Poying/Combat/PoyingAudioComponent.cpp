#include "Combat/PoyingAudioComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "Platform/PoyingSaveGame.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

UPoyingAudioComponent::UPoyingAudioComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UPoyingAudioComponent::BeginPlay()
{
    Super::BeginPlay();

    if (AActor* Owner = GetOwner())
    {
        CombatComp = Owner->FindComponentByClass<UPoyingCombatComponent>();
        if (CombatComp.IsValid())
        {
            CombatComp->OnSwingStarted.AddDynamic(this, &UPoyingAudioComponent::HandleSwingStarted);
            CombatComp->OnHitConfirmed.AddDynamic(this, &UPoyingAudioComponent::HandleHitConfirmed);
            CombatComp->OnCalloutTriggered.AddDynamic(this, &UPoyingAudioComponent::HandleCalloutTriggered);
            CombatComp->OnBladePulseWindowChanged.AddDynamic(this, &UPoyingAudioComponent::HandleBladePulseWindowChanged);
        }
    }

    if (BattleBgmSound)
    {
        const float BgmVolume = GetEffectiveBgmVolume();
        BgmAudioComp = UGameplayStatics::SpawnSound2D(this, BattleBgmSound.Get(), BgmVolume);
    }
}

void UPoyingAudioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(DelayedImpactEchoHandle);
    }

    if (CombatComp.IsValid())
    {
        CombatComp->OnSwingStarted.RemoveDynamic(this, &UPoyingAudioComponent::HandleSwingStarted);
        CombatComp->OnHitConfirmed.RemoveDynamic(this, &UPoyingAudioComponent::HandleHitConfirmed);
        CombatComp->OnCalloutTriggered.RemoveDynamic(this, &UPoyingAudioComponent::HandleCalloutTriggered);
        CombatComp->OnBladePulseWindowChanged.RemoveDynamic(this, &UPoyingAudioComponent::HandleBladePulseWindowChanged);
    }

    Super::EndPlay(EndPlayReason);
}

void UPoyingAudioComponent::HandleSwingStarted(EPoyingMoveType MoveType)
{
    const AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    const FVector SoundLoc = Owner->GetActorLocation();
    if (MoveType == EPoyingMoveType::Musou)
    {
        PlayCombatSound(MusouRoarSound.Get(), SoundLoc);
        return;
    }

    if (MoveType != EPoyingMoveType::Idle &&
        MoveType != EPoyingMoveType::Dodge &&
        MoveType != EPoyingMoveType::Guard)
    {
        PlayCombatSound(BladeSwingSound.Get(), SoundLoc, FMath::FRandRange(0.92f, 1.08f));
    }
}

void UPoyingAudioComponent::HandleHitConfirmed(AActor* Target, int32 Damage, bool bBlocked)
{
    const FVector SoundLoc = Target
        ? Target->GetActorLocation()
        : (GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector);

    if (bBlocked)
    {
        PlayCombatSound(ShieldClangSound.Get(), SoundLoc, FMath::FRandRange(0.93f, 1.07f));
        return;
    }

    const bool bIsHighDamageHeavyHit = (Damage >= 30);
    bool bIsHeavyHit = (Damage >= 2);
    if (CombatComp.IsValid())
    {
        const EPoyingMoveType CurrentMove = CombatComp->GetCurrentMove();
        if (CurrentMove == EPoyingMoveType::Lift ||
            CurrentMove == EPoyingMoveType::Sweep ||
            CurrentMove == EPoyingMoveType::Whirl ||
            CurrentMove == EPoyingMoveType::AirSlam ||
            CurrentMove == EPoyingMoveType::Musou)
        {
            bIsHeavyHit = true;
        }
    }

    USoundBase* ChosenSound = bIsHeavyHit
        ? (HeavyHitSound ? HeavyHitSound.Get() : LightHitSound.Get())
        : LightHitSound.Get();

    if (bIsHighDamageHeavyHit)
    {
        PlayCombatSound(ChosenSound, SoundLoc, FMath::FRandRange(0.86f, 0.96f));

        if (UWorld* World = GetWorld())
        {
            TWeakObjectPtr<UPoyingAudioComponent> WeakThis(this);
            const FVector EchoLocation = SoundLoc;
            World->GetTimerManager().SetTimer(
                DelayedImpactEchoHandle,
                FTimerDelegate::CreateLambda([WeakThis, EchoLocation]()
                {
                    if (!WeakThis.IsValid())
                    {
                        return;
                    }

                    UPoyingAudioComponent* AudioComp = WeakThis.Get();
                    USoundBase* TransientSound = AudioComp->ParryRingSound
                        ? AudioComp->ParryRingSound.Get()
                        : AudioComp->ShieldClangSound.Get();
                    if (TransientSound)
                    {
                        AudioComp->PlayCombatSound(
                            TransientSound,
                            EchoLocation,
                            FMath::FRandRange(1.16f, 1.28f),
                            0.32f);
                    }
                }),
                0.016f,
                false);
        }
        return;
    }

    const int32 ComboCount = CombatComp.IsValid() ? CombatComp->GetComboCount() : 0;
    const float ComboPitchLift = 0.004f * static_cast<float>(FMath::Min(ComboCount, 20));
    const float HitPitch = FMath::FRandRange(0.93f, 1.07f) + ComboPitchLift;
    PlayCombatSound(ChosenSound, SoundLoc, HitPitch);
}

void UPoyingAudioComponent::HandleCalloutTriggered(EPoyingCalloutType Callout, float Duration)
{
    const FVector SoundLoc = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
    switch (Callout)
    {
    case EPoyingCalloutType::GuardBreak:
        PlayCombatSound(GuardBreakSound.Get(), SoundLoc);
        break;
    case EPoyingCalloutType::Parry:
    case EPoyingCalloutType::Deflect:
        PlayCombatSound(ParryRingSound.Get(), SoundLoc);
        break;
    case EPoyingCalloutType::Explosion:
        PlayCombatSound(OilExplosionSound.Get(), SoundLoc);
        break;
    default:
        break;
    }
}

void UPoyingAudioComponent::HandleBladePulseWindowChanged(bool bWindowOpen)
{
    if (!bWindowOpen)
    {
        return;
    }

    const AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    USoundBase* ChimeSound = ParryRingSound
        ? ParryRingSound.Get()
        : (BladeSwingSound ? BladeSwingSound.Get() : LightHitSound.Get());
    if (ChimeSound)
    {
        PlayCombatSound(ChimeSound, Owner->GetActorLocation(), 1.62f, 0.40f);
    }
}

void UPoyingAudioComponent::PlayExecutionSound()
{
    const AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    const FVector SoundLoc = Owner->GetActorLocation();
    USoundBase* ImpactSound = HeavyHitSound
        ? HeavyHitSound.Get()
        : (GuardBreakSound ? GuardBreakSound.Get() : LightHitSound.Get());
    if (ImpactSound)
    {
        PlayCombatSound(ImpactSound, SoundLoc, FMath::RandRange(0.72f, 0.78f), 1.25f);
    }

    USoundBase* BurstSound = MusouRoarSound
        ? MusouRoarSound.Get()
        : (OilExplosionSound ? OilExplosionSound.Get() : HeavyHitSound.Get());
    if (BurstSound && BurstSound != ImpactSound)
    {
        PlayCombatSound(BurstSound, SoundLoc, FMath::RandRange(0.84f, 0.92f), 1.15f);
    }
}

void UPoyingAudioComponent::PlayCavalryTrampleSound()
{
    const AActor* Owner = GetOwner();
    const UWorld* World = GetWorld();
    if (!Owner || !World)
    {
        return;
    }

    const double Now = World->GetTimeSeconds();
    if ((Now - LastCavalryTrampleTime) < 0.18)
    {
        return;
    }
    LastCavalryTrampleTime = Now;

    USoundBase* TrampleSound = HeavyHitSound
        ? HeavyHitSound.Get()
        : (LightHitSound ? LightHitSound.Get() : GuardBreakSound.Get());
    if (TrampleSound)
    {
        PlayCombatSound(TrampleSound, Owner->GetActorLocation(), FMath::RandRange(0.66f, 0.76f), 1.1f);
    }
}

void UPoyingAudioComponent::PlayCombatSound(USoundBase* Sound, const FVector& Location, float PitchOverride, float VolumeScale) const
{
    if (!Sound)
    {
        return;
    }

    const float VolumeMultiplier = GetEffectiveSfxVolume() * FMath::Max(VolumeScale, 0.f);
    if (VolumeMultiplier <= KINDA_SMALL_NUMBER)
    {
        return;
    }

    const float PitchMultiplier = (PitchOverride > 0.f)
        ? PitchOverride
        : FMath::RandRange(0.92f, 1.08f);
    UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, VolumeMultiplier, PitchMultiplier);
}

float UPoyingAudioComponent::GetEffectiveSfxVolume() const
{
    if (const UWorld* World = GetWorld())
    {
        if (const UGameInstance* GI = World->GetGameInstance())
        {
            if (const UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
            {
                if (const UPoyingSaveGame* SaveData = Platform->GetSaveData())
                {
                    return FMath::Clamp(SaveData->MasterVolume * SaveData->SfxVolume, 0.f, 2.f);
                }
            }
        }
    }
    return 1.f;
}

float UPoyingAudioComponent::GetEffectiveBgmVolume() const
{
    if (const UWorld* World = GetWorld())
    {
        if (const UGameInstance* GI = World->GetGameInstance())
        {
            if (const UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
            {
                if (const UPoyingSaveGame* SaveData = Platform->GetSaveData())
                {
                    return FMath::Clamp(SaveData->MasterVolume * SaveData->BgmVolume * 0.45f, 0.f, 2.f);
                }
            }
        }
    }
    return 0.8f * 0.45f;
}
