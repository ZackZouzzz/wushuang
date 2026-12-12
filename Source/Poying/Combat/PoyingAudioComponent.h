#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/PoyingCombatComponent.h"
#include "Data/PoyingMoveDataAsset.h"
#include "Engine/TimerHandle.h"
#include "PoyingAudioComponent.generated.h"

class UAudioComponent;
class USoundBase;

UCLASS(ClassGroup = (Poying), meta = (BlueprintSpawnableComponent))
class POYING_API UPoyingAudioComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPoyingAudioComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Audio")
    void PlayExecutionSound();

    UFUNCTION(BlueprintCallable, Category = "Poying|Audio")
    void PlayCavalryTrampleSound();

protected:
    UFUNCTION()
    void HandleSwingStarted(EPoyingMoveType MoveType);

    UFUNCTION()
    void HandleHitConfirmed(AActor* Target, int32 Damage, bool bBlocked);

    UFUNCTION()
    void HandleCalloutTriggered(EPoyingCalloutType Callout, float Duration);

    UFUNCTION()
    void HandleBladePulseWindowChanged(bool bWindowOpen);

    void PlayCombatSound(USoundBase* Sound, const FVector& Location, float PitchOverride = -1.f, float VolumeScale = 1.f) const;
    float GetEffectiveSfxVolume() const;
    float GetEffectiveBgmVolume() const;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<USoundBase> BattleBgmSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<USoundBase> BladeSwingSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<USoundBase> LightHitSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<USoundBase> HeavyHitSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<USoundBase> ShieldClangSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<USoundBase> GuardBreakSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<USoundBase> ParryRingSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<USoundBase> OilExplosionSound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<USoundBase> MusouRoarSound;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> BgmAudioComp;

private:
    TWeakObjectPtr<UPoyingCombatComponent> CombatComp;
    FTimerHandle DelayedImpactEchoHandle;
    double LastCavalryTrampleTime = -10.0;
};
