#include "UI/PoyingMenuWidgets.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "Platform/PoyingSaveGame.h"

void UPoyingTitleWidget::LaunchMapByName(FName LevelName)
{
    if (!LevelName.IsNone())
    {
        UGameplayStatics::OpenLevel(this, LevelName);
    }
}

void UPoyingTitleWidget::QuitToDesktop()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UPoyingPauseSettingsWidget::ResumeGameplay()
{
    UGameplayStatics::SetGamePaused(this, false);
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->SetShowMouseCursor(false);
        PC->SetInputMode(FInputModeGameOnly());
    }
    RemoveFromParent();
}

void UPoyingPauseSettingsWidget::ApplyDisplayPreset(EWindowMode::Type WindowMode, FIntPoint Resolution, float FrameRateLimit, bool bVSync, int32 QualityTier)
{
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
        {
            Platform->ApplyDisplaySettings(WindowMode, Resolution, FrameRateLimit, bVSync, QualityTier);
        }
    }
}

void UPoyingPauseSettingsWidget::ToggleLanguage()
{
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
        {
            const bool bNextEnglish = Platform->GetSaveData() ? !Platform->GetSaveData()->bEnglishLanguage : true;
            Platform->SetLanguageEnglish(bNextEnglish);
            Platform->SaveProfile();
        }
    }
}

void UPoyingPauseSettingsWidget::QuitToDesktop()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UPoyingBoonSelectWidget::PresentChoices(const TArray<UPoyingBoonDataAsset*>& InChoices)
{
    BP_OnChoicesPresented(InChoices);
}

void UPoyingBoonSelectWidget::ConfirmChoice(UPoyingBoonDataAsset* ChosenBoon)
{
    OnBoonSelected.Broadcast(ChosenBoon);
    RemoveFromParent();
}
