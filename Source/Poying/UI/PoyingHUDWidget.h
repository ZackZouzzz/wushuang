#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "PoyingHUDWidget.generated.h"

class APoyingDrillArenaDirector;
class APoyingStageDirector;
class UBorder;
class UPoyingMinimapWidget;
class UProgressBar;
class UTextBlock;

UCLASS()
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
    void UpdateKOCount(int32 TotalKO);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void UpdateBossBar(bool bVisible, const FText& BossName, float HealthPercent, float PoisePercent = 1.f);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void UpdateStageObjective(const FText& ObjectiveText);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void UpdateWeaponStyle(EPoyingWeaponStyle Style);

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void ShowCallout(EPoyingCalloutType CalloutType, float DurationSeconds);

    UFUNCTION(BlueprintImplementableEvent, Category = "Poying|HUD")
    void BP_OnCalloutShown(EPoyingCalloutType CalloutType, const FText& DisplayText, float DurationSeconds);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    void BuildDefaultLayout();

    UFUNCTION()
    void HandleCombatCallout(EPoyingCalloutType Callout, float Duration);

    UFUNCTION()
    void HandleCombatHit(AActor* Target, int32 Damage, bool bBlocked);

    UFUNCTION()
    void HandleCampaignVictory(int32 RankGrade, FString RankLetter);

    void ShowVictoryOverlay(const FString& RankLetter);

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> HealthBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> MusouBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> MoraleBarContainer;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> MoraleBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UPoyingMinimapWidget> MinimapWidget;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> BossBarContainer;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> BossHealthBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> BossPoiseBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> BossNameText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> KOCounterText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ComboText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> CalloutText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> ExecutionPromptContainer;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ExecutionPromptText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> StageObjectiveText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> WeaponStyleText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ControlHintsText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> VictoryStampOverlay;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> VictoryTitleText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> VictoryRankStampText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> VictoryHintText;

private:
    TWeakObjectPtr<APoyingHeroCharacter> BoundHero;
    TWeakObjectPtr<UPoyingCombatComponent> BoundCombat;
    TWeakObjectPtr<APoyingStageDirector> CachedStageDirector;
    TWeakObjectPtr<APoyingDrillArenaDirector> CachedDrillDirector;

    float CalloutRemainingSeconds = 0.f;
    float DisplayedHealthPercent = 1.f;
    float DisplayedMusouPercent = 0.f;
    float DisplayedMoraleRatio = 0.5f;
    float BossScanAccumulator = 0.15f;
    float DirectorScanAccumulator = 0.25f;
    bool bVitalsInitialized = false;
    bool bVictoryBannerShown = false;
    int32 LastDisplayedKO = -1;
    FString CachedVictoryRankLetter;
};
