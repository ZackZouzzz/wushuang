#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "PoyingHUDWidget.generated.h"

class UProgressBar;
class UTextBlock;

UCLASS(Abstract)
class POYING_API UPoyingHUDWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void BindToHero(APoyingHeroCharacter* Hero);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void UpdateHeroVitals(int32 CurrentHP, int32 MaxHP, float MusouPercent);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void UpdateCombo(int32 ComboCount);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void UpdateBossBar(bool bVisible, const FText& BossName, float HealthPercent);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void UpdateStageObjective(const FText& ObjectiveText);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void UpdateWeaponStyle(EPoyingWeaponStyle Style);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void ShowCallout(EPoyingCalloutType CalloutType, float DurationSeconds);

    UFUNCTION(BlueprintImplementableEvent, Category = "Poying|HUD")
    void BP_OnCalloutShown(EPoyingCalloutType CalloutType, const FText& DisplayText, float DurationSeconds);

protected:
    UFUNCTION()
    void HandleCombatCallout(EPoyingCalloutType Callout, float Duration);

    UFUNCTION()
    void HandleCombatHit(AActor* Target, int32 Damage, bool bBlocked);

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> HealthBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> MusouBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> BossHealthBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> BossNameText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ComboText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> CalloutText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> StageObjectiveText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> WeaponStyleText;

private:
    TWeakObjectPtr<APoyingHeroCharacter> BoundHero;
    TWeakObjectPtr<UPoyingCombatComponent> BoundCombat;
};
