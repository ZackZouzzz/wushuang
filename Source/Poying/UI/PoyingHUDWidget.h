#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "PoyingHUDWidget.generated.h"

class APoyingDrillArenaDirector;
class APoyingHulaoBattlefieldManager;
class APoyingStageDirector;
class UBorder;
class UPoyingMinimapWidget;
class UProgressBar;
class UTextBlock;
class UVerticalBox;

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

    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void PushBattleFeedMessage(const FString& Message, FLinearColor Color = FLinearColor(1.0f, 0.92f, 0.72f, 1.0f));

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
    TObjectPtr<UTextBlock> ComboRankText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ComboText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> ComboHeatBarContainer;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> ComboHeatBar;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> BladePulsePromptText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> BattleFeedBackdrop;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UVerticalBox> BattleFeedBox;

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
    TObjectPtr<UTextBlock> ActiveBuffsText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ControlHintsText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> PerfTelemetryBackdrop;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> PerfTelemetryText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> BenchmarkBannerContainer;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> BenchmarkBannerText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UBorder> VictoryStampOverlay;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> VictoryTitleText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> VictoryRankStampText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> VictoryHintText;

private:
    struct FBattleFeedEntry
    {
        FString Message;
        FLinearColor Color = FLinearColor(1.0f, 0.92f, 0.72f, 1.0f);
        float RemainingSeconds = 5.5f;
    };

    void PushBattleFeedMessageThrottled(const FString& Message, const FLinearColor& Color, float ThrottleSeconds = 1.5f);
    void RefreshBattleFeedDisplay();

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTextBlock>> BattleFeedLines;

    TArray<FBattleFeedEntry> ActiveBattleFeedEntries;
    TMap<FString, float> BattleFeedLastPushedTime;

    TWeakObjectPtr<APoyingHeroCharacter> BoundHero;
    TWeakObjectPtr<UPoyingCombatComponent> BoundCombat;
    TWeakObjectPtr<APoyingStageDirector> CachedStageDirector;
    TWeakObjectPtr<APoyingHulaoBattlefieldManager> CachedHulaoManager;
    TWeakObjectPtr<APoyingDrillArenaDirector> CachedDrillDirector;

    float CalloutRemainingSeconds = 0.f;
    float DisplayedHealthPercent = 1.f;
    float DisplayedMusouPercent = 0.f;
    float DisplayedMoraleRatio = 0.5f;
    float BossScanAccumulator = 0.15f;
    float DirectorScanAccumulator = 0.25f;
    float PerfTelemetryAccumulator = 0.10f;
    float ComboRankBounceTimer = 0.f;
    float BladePulsePopTimer = 0.f;
    float BattleFeedClock = 0.f;
    bool bVitalsInitialized = false;
    bool bActiveBuffsInitialized = false;
    bool bVictoryBannerShown = false;
    bool bObservedBannerCaptured = false;
    bool bWasMusouActive = false;
    bool bWasBladePulseWindowOpen = false;
    int32 LastDisplayedKO = -1;
    int32 LastKOMilestone = 0;
    int32 LastComboCount = 0;
    int32 LastComboRankTier = 0;
    int32 LastObservedStage = INDEX_NONE;
    int32 LastObservedHulaoPhase = 0;
    FString CachedVictoryRankLetter;
    FString LastActiveBuffsString;
    FString LastPerfTelemetryString;
    FString LastBenchmarkStatusString;
};
