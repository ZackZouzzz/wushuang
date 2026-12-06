#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Data/PoyingBoonDataAsset.h"
#include "PoyingMenuWidgets.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingBoonSelected, UPoyingBoonDataAsset*, ChosenBoon);

UCLASS(Abstract)
class POYING_API UPoyingTitleWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void LaunchMapByName(FName LevelName);

    UFUNCTION(BlueprintCallable, Category = "Poying|Menu")
    void QuitToDesktop();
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
    void QuitToDesktop();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    void BuildDefaultLayout();
};

UCLASS(Abstract)
class POYING_API UPoyingResultWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintImplementableEvent, BlueprintCallable, Category = "Poying|Menu")
    void BP_PopulateResult(const FString& RankLetter, float ClearTimeSeconds, int32 Kills, int32 MaxCombo, int32 DamageTaken);
};

UCLASS(Abstract)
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
};
