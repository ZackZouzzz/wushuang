#include "UI/PoyingMenuWidgets.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "Platform/PoyingSaveGame.h"
#include "Styling/SlateTypes.h"
#include "World/PoyingDrillArenaDirector.h"
#include "World/PoyingStageDirector.h"

namespace
{
    void StylePauseText(UTextBlock* TextWidget, int32 FontSize, bool bBold, const FLinearColor& Color)
    {
        if (!TextWidget)
        {
            return;
        }

        FSlateFontInfo FontInfo = TextWidget->GetFont();
        FontInfo.Size = FontSize;
        FontInfo.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
        TextWidget->SetFont(FontInfo);
        TextWidget->SetColorAndOpacity(FSlateColor(Color));
        TextWidget->SetShadowOffset(FVector2D(1.5f, 1.5f));
        TextWidget->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
        TextWidget->SetJustification(ETextJustify::Center);
        TextWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
    }

    UButton* CreatePauseMenuButton(
        UWidgetTree* WidgetTree,
        UVerticalBox* ParentBox,
        const FName& ButtonName,
        const FText& LabelText,
        float BottomPadding,
        bool bDangerAccent)
    {
        if (!WidgetTree || !ParentBox)
        {
            return nullptr;
        }

        UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
        if (!Button)
        {
            return nullptr;
        }

        FButtonStyle ButtonStyle = Button->GetStyle();
        ButtonStyle.Normal.DrawAs = ESlateBrushDrawType::Box;
        ButtonStyle.Normal.TintColor = FSlateColor(bDangerAccent
            ? FLinearColor(0.18f, 0.08f, 0.09f, 0.96f)
            : FLinearColor(0.12f, 0.11f, 0.14f, 0.96f));
        ButtonStyle.Hovered.DrawAs = ESlateBrushDrawType::Box;
        ButtonStyle.Hovered.TintColor = FSlateColor(bDangerAccent
            ? FLinearColor(0.36f, 0.12f, 0.13f, 0.98f)
            : FLinearColor(0.26f, 0.20f, 0.11f, 0.98f));
        ButtonStyle.Pressed.DrawAs = ESlateBrushDrawType::Box;
        ButtonStyle.Pressed.TintColor = FSlateColor(bDangerAccent
            ? FLinearColor(0.46f, 0.14f, 0.14f, 1.0f)
            : FLinearColor(0.38f, 0.28f, 0.12f, 1.0f));
        ButtonStyle.NormalPadding = FMargin(16.f, 12.f);
        ButtonStyle.PressedPadding = FMargin(16.f, 13.f, 16.f, 11.f);
        Button->SetStyle(ButtonStyle);
        Button->SetBackgroundColor(FLinearColor::White);

        const FName LabelName(*FString::Printf(TEXT("%s_Label"), *ButtonName.ToString()));
        if (UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), LabelName))
        {
            StylePauseText(
                Label,
                18,
                true,
                bDangerAccent ? FLinearColor(0.98f, 0.84f, 0.80f, 1.f) : FLinearColor(0.96f, 0.92f, 0.82f, 1.f));
            Label->SetText(LabelText);
            Button->SetContent(Label);
        }

        if (UVerticalBoxSlot* ButtonSlot = ParentBox->AddChildToVerticalBox(Button))
        {
            ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
            ButtonSlot->SetPadding(FMargin(0.f, 0.f, 0.f, BottomPadding));
        }

        return Button;
    }
}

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

TSharedRef<SWidget> UPoyingPauseSettingsWidget::RebuildWidget()
{
    if (WidgetTree && WidgetTree->RootWidget == nullptr)
    {
        BuildDefaultLayout();
    }
    return Super::RebuildWidget();
}

void UPoyingPauseSettingsWidget::BuildDefaultLayout()
{
    UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PauseRootCanvas"));
    if (!RootCanvas)
    {
        return;
    }
    WidgetTree->RootWidget = RootCanvas;

    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseBackdrop"));
    if (!Backdrop)
    {
        return;
    }
    Backdrop->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.65f));
    Backdrop->SetHorizontalAlignment(HAlign_Center);
    Backdrop->SetVerticalAlignment(VAlign_Center);

    if (UCanvasPanelSlot* BackdropSlot = RootCanvas->AddChildToCanvas(Backdrop))
    {
        BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
        BackdropSlot->SetOffsets(FMargin(0.f));
    }

    USizeBox* CardSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PauseCardSizeBox"));
    if (!CardSizeBox)
    {
        return;
    }
    CardSizeBox->SetWidthOverride(420.f);
    Backdrop->SetContent(CardSizeBox);

    UBorder* CardGoldFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseCardGoldFrame"));
    if (!CardGoldFrame)
    {
        return;
    }
    CardGoldFrame->SetBrushColor(FLinearColor(0.76f, 0.60f, 0.24f, 0.92f));
    CardGoldFrame->SetPadding(FMargin(2.f));
    CardSizeBox->SetContent(CardGoldFrame);

    UBorder* CardSurface = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseCardSurface"));
    if (!CardSurface)
    {
        return;
    }
    CardSurface->SetBrushColor(FLinearColor(0.06f, 0.06f, 0.08f, 0.96f));
    CardSurface->SetPadding(FMargin(28.f, 26.f));
    CardGoldFrame->SetContent(CardSurface);

    UVerticalBox* MenuList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PauseMenuList"));
    if (!MenuList)
    {
        return;
    }
    CardSurface->SetContent(MenuList);

    if (UTextBlock* TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PauseTitleText")))
    {
        StylePauseText(TitleText, 26, true, FLinearColor(0.95f, 0.80f, 0.36f, 1.f));
        TitleText->SetText(NSLOCTEXT("PoyingMenu", "PauseTitle", "暂停 · 军帐整备"));
        if (UVerticalBoxSlot* TitleSlot = MenuList->AddChildToVerticalBox(TitleText))
        {
            TitleSlot->SetHorizontalAlignment(HAlign_Center);
            TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
        }
    }

    if (USizeBox* DividerSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PauseDividerSizeBox")))
    {
        DividerSizeBox->SetHeightOverride(2.f);
        if (UBorder* DividerLine = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseDividerLine")))
        {
            DividerLine->SetBrushColor(FLinearColor(0.76f, 0.60f, 0.24f, 0.55f));
            DividerSizeBox->SetContent(DividerLine);
        }
        if (UVerticalBoxSlot* DividerSlot = MenuList->AddChildToVerticalBox(DividerSizeBox))
        {
            DividerSlot->SetHorizontalAlignment(HAlign_Fill);
            DividerSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 20.f));
        }
    }

    if (UButton* ResumeBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuList,
        TEXT("ResumeButton"),
        NSLOCTEXT("PoyingMenu", "ResumeBtn", "继续战斗 (Resume)"),
        12.f,
        false))
    {
        ResumeBtn->OnClicked.AddDynamic(this, &UPoyingPauseSettingsWidget::ResumeGameplay);
    }

    if (UButton* RetryBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuList,
        TEXT("RetryButton"),
        NSLOCTEXT("PoyingMenu", "RetryBtn", "重试当前战段 (Retry)"),
        12.f,
        false))
    {
        RetryBtn->OnClicked.AddDynamic(this, &UPoyingPauseSettingsWidget::RetryActiveStage);
    }

    if (UButton* LanguageBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuList,
        TEXT("LanguageButton"),
        NSLOCTEXT("PoyingMenu", "LanguageBtn", "切换语言 (中 / EN)"),
        12.f,
        false))
    {
        LanguageBtn->OnClicked.AddDynamic(this, &UPoyingPauseSettingsWidget::ToggleLanguage);
    }

    if (UButton* QuitBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuList,
        TEXT("QuitButton"),
        NSLOCTEXT("PoyingMenu", "QuitBtn", "退出桌面 (Quit)"),
        0.f,
        true))
    {
        QuitBtn->OnClicked.AddDynamic(this, &UPoyingPauseSettingsWidget::QuitToDesktop);
    }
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

void UPoyingPauseSettingsWidget::RetryActiveStage()
{
    UGameplayStatics::SetGamePaused(this, false);
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->SetShowMouseCursor(false);
        PC->SetInputMode(FInputModeGameOnly());
    }

    if (AActor* DrillActor = UGameplayStatics::GetActorOfClass(this, APoyingDrillArenaDirector::StaticClass()))
    {
        if (APoyingDrillArenaDirector* DrillDirector = Cast<APoyingDrillArenaDirector>(DrillActor))
        {
            DrillDirector->ResetArena();
        }
    }
    else if (AActor* StageActor = UGameplayStatics::GetActorOfClass(this, APoyingStageDirector::StaticClass()))
    {
        if (APoyingStageDirector* StageDirector = Cast<APoyingStageDirector>(StageActor))
        {
            StageDirector->RetryCurrentStage();
        }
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
