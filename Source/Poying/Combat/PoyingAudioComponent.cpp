#include "Combat/PoyingAudioComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "Platform/PoyingSaveGame.h"
#include "Sound/SoundBase.h"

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
        }
    }

    if (BattleBgmSound)
    {
        const float BgmVolume = GetEffectiveBgmVolume();
        BgmAudioComp = UGameplayStatics::SpawnSound2D(this, BattleBgmSound.Get(), BgmVolume);
    }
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
        PlayCombatSound(BladeSwingSound.Get(), SoundLoc);
    }
}

void UPoyingAudioComponent::HandleHitConfirmed(AActor* Target, int32 Damage, bool bBlocked)
{
    const FVector SoundLoc = Target
        ? Target->GetActorLocation()
        : (GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector);

    if (bBlocked)
    {
        PlayCombatSound(ShieldClangSound.Get(), SoundLoc);
        return;
    }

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
    PlayCombatSound(ChosenSound, SoundLoc);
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

void UPoyingAudioComponent::PlayCombatSound(USoundBase* Sound, const FVector& Location) const
{
    if (!Sound)
    {
        return;
    }

    const float VolumeMultiplier = GetEffectiveSfxVolume();
    if (VolumeMultiplier <= KINDA_SMALL_NUMBER)
    {
        return;
    }

    const float PitchMultiplier = FMath::RandRange(0.92f, 1.08f);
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
