#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Data/PoyingBoonDataAsset.h"
#include "GameFramework/GameModeBase.h"
#include "PoyingMenuWidgets.generated.h"

class UButton;
class USizeBox;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingBoonSelected, UPoyingBoonDataAsset*, ChosenBoon);

UCLASS()
class POYING_API UPoyingTitleWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void LaunchMapByName(FName LevelName);

    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void QuitToDesktop();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    void BuildDefaultLayout();

    UFUNCTION()
    void OnStartGrandHulaoPassClicked();

    UFUNCTION()
    void OnStartCampaignClicked();

    UFUNCTION()
    void OnStartCh2NightRaidClicked();

    UFUNCTION()
    void OnStartCh3HulaoPassClicked();

    UFUNCTION()
    void OnStartDrillClicked();

    UFUNCTION()
    void OnStartVfxTestLabClicked();

    UFUNCTION()
    void OnQuitClicked();
};

UCLASS()
class POYING_API APoyingTitleGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    APoyingTitleGameMode();

protected:
    virtual void BeginPlay() override;

    UPROPERTY(Transient)
    TObjectPtr<UPoyingTitleWidget> ActiveTitleWidget;
};

UCLASS()
class POYING_API UPoyingPauseSettingsWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void ResumeGameplay();

    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void RetryActiveStage();

    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void ApplyDisplayPreset(EWindowMode::Type WindowMode, FIntPoint Resolution, float FrameRateLimit, bool bVSync, int32 QualityTier);

    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void ToggleLanguage();

    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void CycleDifficulty();

    UFUNCTION()
    void OnToggleCameraModeClicked();

    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void QuitToDesktop();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    void BuildDefaultLayout();

    UPROPERTY(Transient)
    TObjectPtr<UButton> DifficultyButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> DifficultyButtonText;

    UPROPERTY(Transient)
    TObjectPtr<UButton> CameraModeButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> CameraModeButtonText;
};

UCLASS(Abstract)
class POYING_API UPoyingResultWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintImplementableEvent, BlueprintCallable, Category = "Poying|Menu")
    void BP_PopulateResult(const FString& RankLetter, float ClearTimeSeconds, int32 Kills, int32 MaxCombo, int32 DamageTaken);
};

UCLASS()
class POYING_API UPoyingBoonSelectWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Poying|Boon")
    void PresentChoices(const TArray<UPoyingBoonDataAsset*>& InChoices);

    UFUNCTION(BlueprintCallable, Category = "Poying|Boon")
    void ConfirmChoice(UPoyingBoonDataAsset* ChosenBoon);

    UFUNCTION(BlueprintImplementableEvent, Category = "Poying|Boon")
    void BP_OnChoicesPresented(const TArray<UPoyingBoonDataAsset*>& Choices);

    UPROPERTY(BlueprintAssignable, Category = "Poying|Boon")
    FOnPoyingBoonSelected OnBoonSelected;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    void BuildDefaultLayout();
    void RefreshChoiceCards();

    UFUNCTION()
    void OnChoice0Clicked();

    UFUNCTION()
    void OnChoice1Clicked();

    UFUNCTION()
    void OnChoice2Clicked();

    UPROPERTY(Transient)
    TArray<TObjectPtr<UPoyingBoonDataAsset>> CurrentChoices;

    UPROPERTY(Transient)
    TObjectPtr<USizeBox> ChoiceCard0;

    UPROPERTY(Transient)
    TObjectPtr<USizeBox> ChoiceCard1;

    UPROPERTY(Transient)
    TObjectPtr<USizeBox> ChoiceCard2;

    UPROPERTY(Transient)
    TObjectPtr<UButton> ChoiceButton0;

    UPROPERTY(Transient)
    TObjectPtr<UButton> ChoiceButton1;

    UPROPERTY(Transient)
    TObjectPtr<UButton> ChoiceButton2;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ChoiceTitle0;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ChoiceTitle1;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ChoiceTitle2;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ChoiceDesc0;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ChoiceDesc1;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> ChoiceDesc2;
};
