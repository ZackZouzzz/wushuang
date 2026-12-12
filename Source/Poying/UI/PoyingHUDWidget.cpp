#include "UI/PoyingHUDWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UI/PoyingMinimapWidget.h"
#include "Combat/PoyingVfxPoolSubsystem.h"
#include "World/PoyingBenchmarkSubsystem.h"
#include "World/PoyingDrillArenaDirector.h"
#include "World/PoyingHulaoBattlefieldManager.h"
#include "World/PoyingPoolSubsystem.h"
#include "World/PoyingStageDirector.h"

namespace
{
    constexpr float ComboRankBounceDuration = 0.28f;
    constexpr float BladePulsePopDuration = 0.14f;
    constexpr int32 MaxBattleFeedLines = 4;
    constexpr float BattleFeedLifetimeSeconds = 5.5f;
    constexpr float BattleFeedFadeOutSeconds = 0.8f;
    constexpr float BattleFeedDefaultThrottleSeconds = 1.5f;

    void StyleHUDText(UTextBlock* TextWidget, int32 FontSize, bool bBold, const FLinearColor& Color, const FVector2D& ShadowOffset)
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
        TextWidget->SetShadowOffset(ShadowOffset);
        TextWidget->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
        TextWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
    }

    int32 ComputeComboRank(int32 ComboCount, FText& OutLabel, FLinearColor& OutColor)
    {
        if (ComboCount <= 0)
        {
            OutLabel = FText::GetEmpty();
            OutColor = FLinearColor::White;
            return 0;
        }
        if (ComboCount < 10)
        {
            OutLabel = NSLOCTEXT("PoyingHUD", "ComboRankTier1", "猛");
            OutColor = FLinearColor(0.92f, 0.94f, 0.98f, 1.f);
            return 1;
        }
        if (ComboCount < 25)
        {
            OutLabel = NSLOCTEXT("PoyingHUD", "ComboRankTier2", "勇");
            OutColor = FLinearColor(0.35f, 0.90f, 1.0f, 1.f);
            return 2;
        }
        if (ComboCount < 50)
        {
            OutLabel = NSLOCTEXT("PoyingHUD", "ComboRankTier3", "烈");
            OutColor = FLinearColor(1.0f, 0.62f, 0.14f, 1.f);
            return 3;
        }
        if (ComboCount < 100)
        {
            OutLabel = NSLOCTEXT("PoyingHUD", "ComboRankTier4", "破军");
            OutColor = FLinearColor(1.0f, 0.28f, 0.22f, 1.f);
            return 4;
        }
        OutLabel = NSLOCTEXT("PoyingHUD", "ComboRankTier5", "无双！");
        OutColor = FLinearColor(1.0f, 0.84f, 0.22f, 1.f);
        return 5;
    }
}

TSharedRef<SWidget> UPoyingHUDWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget && !HealthBar && !MusouBar && !ComboText && !CalloutText && !WeaponStyleText)
    {
        BuildDefaultLayout();
    }
    return Super::RebuildWidget();
}

void UPoyingHUDWidget::BuildDefaultLayout()
{
    UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HUDRootCanvas"));
    if (!RootCanvas)
    {
        return;
    }
    RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    WidgetTree->RootWidget = RootCanvas;

    // Top-left: Weapon Style + HP Bar (crimson) + Musou Bar (gold)
    if (UBorder* VitalsBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VitalsBackdrop")))
    {
        VitalsBackdrop->SetBrushColor(FLinearColor(0.04f, 0.04f, 0.06f, 0.68f));
        VitalsBackdrop->SetPadding(FMargin(14.f, 10.f));
        VitalsBackdrop->SetVisibility(ESlateVisibility::HitTestInvisible);

        if (UVerticalBox* VitalsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("VitalsBox")))
        {
            VitalsBox->SetVisibility(ESlateVisibility::HitTestInvisible);

            WeaponStyleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("WeaponStyleText"));
            if (WeaponStyleText)
            {
                StyleHUDText(WeaponStyleText, 18, true, FLinearColor(0.98f, 0.90f, 0.70f, 1.f), FVector2D(1.5f, 1.5f));
                WeaponStyleText->SetText(NSLOCTEXT("PoyingHUD", "StyleGuandao", "青龙长刀"));
                if (UVerticalBoxSlot* StyleSlot = VitalsBox->AddChildToVerticalBox(WeaponStyleText))
                {
                    StyleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
                    StyleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
                }
            }

            HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("HealthBar"));
            if (HealthBar)
            {
                HealthBar->SetFillColorAndOpacity(FLinearColor(0.84f, 0.13f, 0.13f, 1.f));
                HealthBar->SetPercent(1.f);
                HealthBar->SetVisibility(ESlateVisibility::HitTestInvisible);
                if (UVerticalBoxSlot* HealthSlot = VitalsBox->AddChildToVerticalBox(HealthBar))
                {
                    FSlateChildSize FillSize(ESlateSizeRule::Fill);
                    FillSize.Value = 1.4f;
                    HealthSlot->SetSize(FillSize);
                    HealthSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
                }
            }

            MusouBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("MusouBar"));
            if (MusouBar)
            {
                MusouBar->SetFillColorAndOpacity(FLinearColor(0.96f, 0.76f, 0.16f, 1.f));
                MusouBar->SetPercent(0.f);
                MusouBar->SetVisibility(ESlateVisibility::HitTestInvisible);
                if (UVerticalBoxSlot* MusouSlot = VitalsBox->AddChildToVerticalBox(MusouBar))
                {
                    FSlateChildSize FillSize(ESlateSizeRule::Fill);
                    FillSize.Value = 1.0f;
                    MusouSlot->SetSize(FillSize);
                }
            }

            VitalsBackdrop->SetContent(VitalsBox);
        }

        if (UCanvasPanelSlot* VitalsSlot = RootCanvas->AddChildToCanvas(VitalsBackdrop))
        {
            VitalsSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
            VitalsSlot->SetAlignment(FVector2D(0.f, 0.f));
            VitalsSlot->SetPosition(FVector2D(32.f, 28.f));
            VitalsSlot->SetSize(FVector2D(320.f, 96.f));
        }
    }

    // Top-left (Y = 132, cleanly below VitalsBackdrop Y = 28..124 and well above BattleFeedBox at Anchors 0.42): Real-Time Combat Buff Strip
    ActiveBuffsText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ActiveBuffsText"));
    if (ActiveBuffsText)
    {
        StyleHUDText(ActiveBuffsText, 15, true, FLinearColor(0.65f, 1.0f, 0.72f, 1.f), FVector2D(1.5f, 1.5f));
        ActiveBuffsText->SetJustification(ETextJustify::Left);
        ActiveBuffsText->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* BuffsSlot = RootCanvas->AddChildToCanvas(ActiveBuffsText))
        {
            BuffsSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
            BuffsSlot->SetAlignment(FVector2D(0.f, 0.f));
            BuffsSlot->SetPosition(FVector2D(32.f, 132.f));
            BuffsSlot->SetAutoSize(true);
        }
    }

    // Top-right (Y = 22): Bold KO Counter inside a compact dark-iron badge
    if (UBorder* KOBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("KOCounterBackdrop")))
    {
        KOBackdrop->SetBrushColor(FLinearColor(0.06f, 0.05f, 0.06f, 0.78f));
        KOBackdrop->SetPadding(FMargin(14.f, 5.f));
        KOBackdrop->SetVisibility(ESlateVisibility::HitTestInvisible);

        KOCounterText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("KOCounterText"));
        if (KOCounterText)
        {
            StyleHUDText(KOCounterText, 26, true, FLinearColor(1.0f, 0.82f, 0.32f, 1.0f), FVector2D(2.f, 2.f));
            KOCounterText->SetJustification(ETextJustify::Right);
            KOCounterText->SetText(NSLOCTEXT("PoyingHUD", "KOCounterDefault", "击破 0"));
            KOBackdrop->SetContent(KOCounterText);
        }

        if (UCanvasPanelSlot* KOSlot = RootCanvas->AddChildToCanvas(KOBackdrop))
        {
            KOSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            KOSlot->SetAlignment(FVector2D(1.f, 0.f));
            KOSlot->SetPosition(FVector2D(-36.f, 22.f));
            KOSlot->SetAutoSize(true);
        }
    }

    // Top-right (Y = 68): Compact Real-Time Performance Telemetry Strip (GT / RT / GPU + Enemy Pool + VFX Pool)
    PerfTelemetryBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PerfTelemetryBackdrop"));
    if (PerfTelemetryBackdrop)
    {
        PerfTelemetryBackdrop->SetBrushColor(FLinearColor(0.04f, 0.04f, 0.06f, 0.62f));
        PerfTelemetryBackdrop->SetPadding(FMargin(8.f, 3.f));
        PerfTelemetryBackdrop->SetVisibility(ESlateVisibility::HitTestInvisible);

        PerfTelemetryText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PerfTelemetryText"));
        if (PerfTelemetryText)
        {
            StyleHUDText(PerfTelemetryText, 11, false, FLinearColor(0.88f, 0.84f, 0.74f, 0.92f), FVector2D(1.f, 1.f));
            PerfTelemetryText->SetJustification(ETextJustify::Right);
            PerfTelemetryText->SetText(FText::FromString(TEXT("GT 0.0ms · RT 0.0ms · GPU 0.0ms | 敌军池 0/0 | VFX 0/32")));
            PerfTelemetryBackdrop->SetContent(PerfTelemetryText);
        }

        if (UCanvasPanelSlot* TelemetrySlot = RootCanvas->AddChildToCanvas(PerfTelemetryBackdrop))
        {
            TelemetrySlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            TelemetrySlot->SetAlignment(FVector2D(1.f, 0.f));
            TelemetrySlot->SetPosition(FVector2D(-36.f, 68.f));
            TelemetrySlot->SetAutoSize(true);
        }
    }

    // Top-right (Y = 96): 168x168 Tactical Minimap Radar (neatly below KO counter & telemetry strip)
    MinimapWidget = WidgetTree->ConstructWidget<UPoyingMinimapWidget>(UPoyingMinimapWidget::StaticClass(), TEXT("TacticalMinimap"));
    if (MinimapWidget)
    {
        MinimapWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UCanvasPanelSlot* MinimapSlot = RootCanvas->AddChildToCanvas(MinimapWidget))
        {
            MinimapSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            MinimapSlot->SetAlignment(FVector2D(1.f, 0.f));
            MinimapSlot->SetPosition(FVector2D(-36.f, 96.f));
            MinimapSlot->SetSize(FVector2D(168.f, 168.f));
        }
    }

    // Top-right (Y = 280): Dynamic Combo Style Rank Badge (below tactical minimap, never overlapping)
    ComboRankText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ComboRankText"));
    if (ComboRankText)
    {
        StyleHUDText(ComboRankText, 42, true, FLinearColor(0.92f, 0.94f, 0.98f, 1.f), FVector2D(2.5f, 2.5f));
        FSlateFontInfo RankFontInfo = ComboRankText->GetFont();
        RankFontInfo.OutlineSettings.OutlineSize = 2;
        RankFontInfo.OutlineSettings.OutlineColor = FLinearColor(0.08f, 0.03f, 0.02f, 0.95f);
        ComboRankText->SetFont(RankFontInfo);
        ComboRankText->SetJustification(ETextJustify::Right);
        ComboRankText->SetRenderTransformPivot(FVector2D(1.f, 0.5f));
        ComboRankText->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* ComboRankSlot = RootCanvas->AddChildToCanvas(ComboRankText))
        {
            ComboRankSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            ComboRankSlot->SetAlignment(FVector2D(1.f, 0.f));
            ComboRankSlot->SetPosition(FVector2D(-36.f, 280.f));
            ComboRankSlot->SetAutoSize(true);
        }
    }

    // Top-right (Y = 348): Combo counter (neatly below ComboRankText so they never overlap even during 1.45x bounce)
    ComboText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ComboText"));
    if (ComboText)
    {
        StyleHUDText(ComboText, 36, true, FLinearColor(1.f, 0.82f, 0.18f, 1.f), FVector2D(2.f, 2.f));
        ComboText->SetJustification(ETextJustify::Right);
        ComboText->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* ComboSlot = RootCanvas->AddChildToCanvas(ComboText))
        {
            ComboSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            ComboSlot->SetAlignment(FVector2D(1.f, 0.f));
            ComboSlot->SetPosition(FVector2D(-36.f, 348.f));
            ComboSlot->SetAutoSize(true);
        }
    }

    // Top-right (Y = 384): Combo Heat Decay Bar right beneath ComboText (152 x 7 px)
    ComboHeatBarContainer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ComboHeatBarContainer"));
    if (ComboHeatBarContainer)
    {
        ComboHeatBarContainer->SetBrushColor(FLinearColor(0.04f, 0.03f, 0.04f, 0.78f));
        ComboHeatBarContainer->SetPadding(FMargin(1.f, 1.f));
        ComboHeatBarContainer->SetVisibility(ESlateVisibility::Collapsed);

        ComboHeatBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ComboHeatBar"));
        if (ComboHeatBar)
        {
            FProgressBarStyle HeatBarStyle = ComboHeatBar->GetWidgetStyle();
            HeatBarStyle.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.08f, 0.06f, 0.06f, 0.85f));
            ComboHeatBar->SetWidgetStyle(HeatBarStyle);
            ComboHeatBar->SetFillColorAndOpacity(FLinearColor(1.0f, 0.74f, 0.18f, 1.f));
            ComboHeatBar->SetPercent(1.f);
            ComboHeatBar->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
            ComboHeatBarContainer->SetContent(ComboHeatBar);
        }

        if (UCanvasPanelSlot* HeatSlot = RootCanvas->AddChildToCanvas(ComboHeatBarContainer))
        {
            HeatSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            HeatSlot->SetAlignment(FVector2D(1.f, 0.f));
            HeatSlot->SetPosition(FVector2D(-36.f, 384.f));
            HeatSlot->SetSize(FVector2D(152.f, 7.f));
        }
    }

    // Top-right (Y = 400): EX Blade Pulse rhythm prompt anchored right below ComboHeatBarContainer
    BladePulsePromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BladePulsePromptText"));
    if (BladePulsePromptText)
    {
        StyleHUDText(BladePulsePromptText, 20, true, FLinearColor(1.0f, 0.96f, 0.65f, 1.f), FVector2D(1.5f, 1.5f));
        FSlateFontInfo PulseFontInfo = BladePulsePromptText->GetFont();
        PulseFontInfo.OutlineSettings.OutlineSize = 2;
        PulseFontInfo.OutlineSettings.OutlineColor = FLinearColor(0.06f, 0.03f, 0.02f, 0.95f);
        BladePulsePromptText->SetFont(PulseFontInfo);
        BladePulsePromptText->SetJustification(ETextJustify::Right);
        BladePulsePromptText->SetRenderTransformPivot(FVector2D(1.f, 0.5f));
        BladePulsePromptText->SetText(NSLOCTEXT("PoyingHUD", "BladePulsePrompt", "✦ 瞬华 [K / Q]"));
        BladePulsePromptText->SetVisibility(ESlateVisibility::Collapsed);

        if (UCanvasPanelSlot* PulseSlot = RootCanvas->AddChildToCanvas(BladePulsePromptText))
        {
            PulseSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            PulseSlot->SetAlignment(FVector2D(1.f, 0.f));
            PulseSlot->SetPosition(FVector2D(-36.f, 400.f));
            PulseSlot->SetAutoSize(true);
        }
    }

    // Mid-left (Anchors 0.0, 0.42, X = 28): Three Kingdoms Battlefield Event Ticker (4-line auto-fading feed)
    BattleFeedLines.Reset();
    BattleFeedBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BattleFeedBackdrop"));
    if (BattleFeedBackdrop)
    {
        BattleFeedBackdrop->SetBrushColor(FLinearColor(0.03f, 0.03f, 0.05f, 0.56f));
        BattleFeedBackdrop->SetPadding(FMargin(14.f, 8.f));
        BattleFeedBackdrop->SetVisibility(ESlateVisibility::Collapsed);

        BattleFeedBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BattleFeedBox"));
        if (BattleFeedBox)
        {
            BattleFeedBox->SetVisibility(ESlateVisibility::HitTestInvisible);
            for (int32 LineIdx = 0; LineIdx < MaxBattleFeedLines; ++LineIdx)
            {
                const FName LineWidgetName(*FString::Printf(TEXT("BattleFeedLine_%d"), LineIdx));
                if (UTextBlock* FeedLine = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), LineWidgetName))
                {
                    StyleHUDText(FeedLine, 15, true, FLinearColor(1.0f, 0.92f, 0.72f, 1.0f), FVector2D(1.5f, 1.5f));
                    FeedLine->SetJustification(ETextJustify::Left);
                    FeedLine->SetVisibility(ESlateVisibility::Collapsed);
                    if (UVerticalBoxSlot* FeedLineSlot = BattleFeedBox->AddChildToVerticalBox(FeedLine))
                    {
                        FeedLineSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
                        FeedLineSlot->SetPadding(FMargin(0.f, LineIdx > 0 ? 4.f : 0.f, 0.f, 0.f));
                    }
                    BattleFeedLines.Add(FeedLine);
                }
            }
            BattleFeedBackdrop->SetContent(BattleFeedBox);
        }

        if (UCanvasPanelSlot* FeedSlot = RootCanvas->AddChildToCanvas(BattleFeedBackdrop))
        {
            FeedSlot->SetAnchors(FAnchors(0.f, 0.42f, 0.f, 0.42f));
            FeedSlot->SetAlignment(FVector2D(0.f, 0.5f));
            FeedSlot->SetPosition(FVector2D(28.f, 0.f));
            FeedSlot->SetAutoSize(true);
        }
    }

    // Top-center (Y = 18): Stage Objective banner
    if (UBorder* ObjectiveBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StageObjectiveBackdrop")))
    {
        ObjectiveBackdrop->SetBrushColor(FLinearColor(0.04f, 0.04f, 0.06f, 0.56f));
        ObjectiveBackdrop->SetPadding(FMargin(18.f, 6.f));
        ObjectiveBackdrop->SetVisibility(ESlateVisibility::HitTestInvisible);

        StageObjectiveText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StageObjectiveText"));
        if (StageObjectiveText)
        {
            StyleHUDText(StageObjectiveText, 18, true, FLinearColor(0.96f, 0.88f, 0.68f, 1.f), FVector2D(1.5f, 1.5f));
            StageObjectiveText->SetJustification(ETextJustify::Center);
            StageObjectiveText->SetText(FText::GetEmpty());
            ObjectiveBackdrop->SetContent(StageObjectiveText);
        }

        if (UCanvasPanelSlot* ObjectiveSlot = RootCanvas->AddChildToCanvas(ObjectiveBackdrop))
        {
            ObjectiveSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
            ObjectiveSlot->SetAlignment(FVector2D(0.5f, 0.f));
            ObjectiveSlot->SetPosition(FVector2D(0.f, 18.f));
            ObjectiveSlot->SetAutoSize(true);
        }
    }

    // Top-center (Y = 56): Battlefield Morale tug-of-war bar (visible in Campaign stages)
    MoraleBarContainer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MoraleBarContainer"));
    if (MoraleBarContainer)
    {
        MoraleBarContainer->SetBrushColor(FLinearColor(0.04f, 0.04f, 0.06f, 0.64f));
        MoraleBarContainer->SetPadding(FMargin(10.f, 4.f));
        MoraleBarContainer->SetVisibility(ESlateVisibility::Collapsed);

        if (UHorizontalBox* MoraleBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MoraleBox")))
        {
            MoraleBox->SetVisibility(ESlateVisibility::HitTestInvisible);

            if (UTextBlock* AllyLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AllyMoraleLabel")))
            {
                StyleHUDText(AllyLabel, 12, true, FLinearColor(0.42f, 0.80f, 1.0f, 1.f), FVector2D(1.f, 1.f));
                AllyLabel->SetText(NSLOCTEXT("PoyingHUD", "AllyMorale", "我军"));
                if (UHorizontalBoxSlot* AllySlot = MoraleBox->AddChildToHorizontalBox(AllyLabel))
                {
                    AllySlot->SetVerticalAlignment(VAlign_Center);
                    AllySlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
                }
            }

            if (USizeBox* MoraleSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MoraleBarSizeBox")))
            {
                MoraleSizeBox->SetWidthOverride(240.f);
                MoraleSizeBox->SetHeightOverride(10.f);
                MoraleSizeBox->SetVisibility(ESlateVisibility::HitTestInvisible);

                MoraleBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("MoraleBar"));
                if (MoraleBar)
                {
                    FProgressBarStyle MoraleStyle = MoraleBar->GetWidgetStyle();
                    MoraleStyle.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.84f, 0.16f, 0.16f, 0.96f));
                    MoraleBar->SetWidgetStyle(MoraleStyle);
                    MoraleBar->SetFillColorAndOpacity(FLinearColor(0.28f, 0.72f, 0.98f, 1.f));
                    MoraleBar->SetPercent(0.5f);
                    MoraleBar->SetVisibility(ESlateVisibility::HitTestInvisible);
                    MoraleSizeBox->AddChild(MoraleBar);
                }

                if (UHorizontalBoxSlot* BarSlot = MoraleBox->AddChildToHorizontalBox(MoraleSizeBox))
                {
                    BarSlot->SetVerticalAlignment(VAlign_Center);
                }
            }

            if (UTextBlock* EnemyLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("EnemyMoraleLabel")))
            {
                StyleHUDText(EnemyLabel, 12, true, FLinearColor(0.96f, 0.34f, 0.28f, 1.f), FVector2D(1.f, 1.f));
                EnemyLabel->SetText(NSLOCTEXT("PoyingHUD", "EnemyMorale", "敌军"));
                if (UHorizontalBoxSlot* EnemySlot = MoraleBox->AddChildToHorizontalBox(EnemyLabel))
                {
                    EnemySlot->SetVerticalAlignment(VAlign_Center);
                    EnemySlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
                }
            }

            MoraleBarContainer->SetContent(MoraleBox);
        }

        if (UCanvasPanelSlot* MoraleSlot = RootCanvas->AddChildToCanvas(MoraleBarContainer))
        {
            MoraleSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
            MoraleSlot->SetAlignment(FVector2D(0.5f, 0.f));
            MoraleSlot->SetPosition(FVector2D(0.f, 56.f));
            MoraleSlot->SetAutoSize(true);
        }
    }

    // Top-center (Y = 86): Boss Health Bar panel (collapsed by default)
    BossBarContainer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BossBarContainer"));
    if (BossBarContainer)
    {
        BossBarContainer->SetBrushColor(FLinearColor(0.06f, 0.03f, 0.03f, 0.72f));
        BossBarContainer->SetPadding(FMargin(12.f, 8.f));
        BossBarContainer->SetVisibility(ESlateVisibility::Collapsed);

        if (UVerticalBox* BossBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BossBox")))
        {
            BossBox->SetVisibility(ESlateVisibility::HitTestInvisible);

            BossNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossNameText"));
            if (BossNameText)
            {
                StyleHUDText(BossNameText, 18, true, FLinearColor(0.98f, 0.86f, 0.48f, 1.f), FVector2D(1.5f, 1.5f));
                BossNameText->SetJustification(ETextJustify::Center);
                BossNameText->SetVisibility(ESlateVisibility::Collapsed);
                if (UVerticalBoxSlot* NameSlot = BossBox->AddChildToVerticalBox(BossNameText))
                {
                    NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
                    NameSlot->SetHorizontalAlignment(HAlign_Center);
                    NameSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
                }
            }

            if (USizeBox* BossBarSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BossBarSizeBox")))
            {
                BossBarSizeBox->SetWidthOverride(560.f);
                BossBarSizeBox->SetHeightOverride(20.f);
                BossBarSizeBox->SetVisibility(ESlateVisibility::HitTestInvisible);

                BossHealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BossHealthBar"));
                if (BossHealthBar)
                {
                    BossHealthBar->SetFillColorAndOpacity(FLinearColor(0.88f, 0.22f, 0.12f, 1.f));
                    BossHealthBar->SetPercent(1.f);
                    BossHealthBar->SetVisibility(ESlateVisibility::Collapsed);
                    BossBarSizeBox->AddChild(BossHealthBar);
                }

                if (UVerticalBoxSlot* BarSlot = BossBox->AddChildToVerticalBox(BossBarSizeBox))
                {
                    BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
                    BarSlot->SetHorizontalAlignment(HAlign_Center);
                }
            }

            if (USizeBox* BossPoiseSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BossPoiseSizeBox")))
            {
                BossPoiseSizeBox->SetWidthOverride(560.f);
                BossPoiseSizeBox->SetHeightOverride(8.f);
                BossPoiseSizeBox->SetVisibility(ESlateVisibility::HitTestInvisible);

                BossPoiseBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BossPoiseBar"));
                if (BossPoiseBar)
                {
                    BossPoiseBar->SetFillColorAndOpacity(FLinearColor(0.95f, 0.72f, 0.15f, 1.0f));
                    BossPoiseBar->SetPercent(1.f);
                    BossPoiseBar->SetVisibility(ESlateVisibility::Collapsed);
                    BossPoiseSizeBox->AddChild(BossPoiseBar);
                }

                if (UVerticalBoxSlot* PoiseSlot = BossBox->AddChildToVerticalBox(BossPoiseSizeBox))
                {
                    PoiseSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
                    PoiseSlot->SetHorizontalAlignment(HAlign_Center);
                    PoiseSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
                }
            }

            BossBarContainer->SetContent(BossBox);
        }

        if (UCanvasPanelSlot* BossSlot = RootCanvas->AddChildToCanvas(BossBarContainer))
        {
            BossSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
            BossSlot->SetAlignment(FVector2D(0.5f, 0.f));
            BossSlot->SetPosition(FVector2D(0.f, 86.f));
            BossSlot->SetAutoSize(true);
        }
    }

    // Center-top: Callout banner
    CalloutText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CalloutText"));
    if (CalloutText)
    {
        StyleHUDText(CalloutText, 34, true, FLinearColor(1.f, 0.88f, 0.30f, 1.f), FVector2D(2.f, 2.f));
        CalloutText->SetJustification(ETextJustify::Center);
        CalloutText->SetVisibility(ESlateVisibility::Collapsed);
        if (UCanvasPanelSlot* CalloutSlot = RootCanvas->AddChildToCanvas(CalloutText))
        {
            CalloutSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
            CalloutSlot->SetAlignment(FVector2D(0.5f, 0.f));
            CalloutSlot->SetPosition(FVector2D(0.f, 172.f));
            CalloutSlot->SetAutoSize(true);
        }
    }

    // Center: S/A/B Victory Stamp overlay (collapsed by default)
    VictoryStampOverlay = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VictoryStampOverlay"));
    if (VictoryStampOverlay)
    {
        VictoryStampOverlay->SetBrushColor(FLinearColor(0.06f, 0.04f, 0.02f, 0.82f));
        VictoryStampOverlay->SetPadding(FMargin(40.f, 24.f));
        VictoryStampOverlay->SetVisibility(ESlateVisibility::Collapsed);

        if (UVerticalBox* VictoryBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("VictoryBox")))
        {
            VictoryBox->SetVisibility(ESlateVisibility::HitTestInvisible);

            VictoryTitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VictoryTitleText"));
            if (VictoryTitleText)
            {
                StyleHUDText(VictoryTitleText, 48, true, FLinearColor(1.f, 0.86f, 0.26f, 1.f), FVector2D(3.f, 3.f));
                VictoryTitleText->SetJustification(ETextJustify::Center);
                VictoryTitleText->SetText(NSLOCTEXT("PoyingHUD", "VictoryTitle", "破营大捷！"));
                if (UVerticalBoxSlot* TitleSlot = VictoryBox->AddChildToVerticalBox(VictoryTitleText))
                {
                    TitleSlot->SetHorizontalAlignment(HAlign_Center);
                    TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
                }
            }

            VictoryRankStampText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VictoryRankStampText"));
            if (VictoryRankStampText)
            {
                StyleHUDText(VictoryRankStampText, 36, true, FLinearColor(0.98f, 0.78f, 0.20f, 1.f), FVector2D(2.5f, 2.5f));
                VictoryRankStampText->SetJustification(ETextJustify::Center);
                VictoryRankStampText->SetText(NSLOCTEXT("PoyingHUD", "VictoryRankDefault", "战绩评级 · S"));
                if (UVerticalBoxSlot* RankSlot = VictoryBox->AddChildToVerticalBox(VictoryRankStampText))
                {
                    RankSlot->SetHorizontalAlignment(HAlign_Center);
                    RankSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
                }
            }

            VictoryHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VictoryHintText"));
            if (VictoryHintText)
            {
                StyleHUDText(VictoryHintText, 18, false, FLinearColor(0.96f, 0.90f, 0.76f, 0.98f), FVector2D(1.5f, 1.5f));
                VictoryHintText->SetJustification(ETextJustify::Center);
                VictoryHintText->SetText(NSLOCTEXT("PoyingHUD", "VictoryHint", "[R] 再战本关   |   [ESC] 返回主菜单"));
                if (UVerticalBoxSlot* HintSlot = VictoryBox->AddChildToVerticalBox(VictoryHintText))
                {
                    HintSlot->SetHorizontalAlignment(HAlign_Center);
                }
            }

            VictoryStampOverlay->SetContent(VictoryBox);
        }

        if (UCanvasPanelSlot* VictorySlot = RootCanvas->AddChildToCanvas(VictoryStampOverlay))
        {
            VictorySlot->SetAnchors(FAnchors(0.5f, 0.42f, 0.5f, 0.42f));
            VictorySlot->SetAlignment(FVector2D(0.5f, 0.5f));
            VictorySlot->SetPosition(FVector2D(0.f, 0.f));
            VictorySlot->SetAutoSize(true);
        }
    }

    // Lower-middle center: Execution Finisher prompt (collapsed by default)
    ExecutionPromptContainer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ExecutionPromptContainer"));
    if (ExecutionPromptContainer)
    {
        ExecutionPromptContainer->SetBrushColor(FLinearColor(0.14f, 0.08f, 0.02f, 0.78f));
        ExecutionPromptContainer->SetPadding(FMargin(24.f, 10.f));
        ExecutionPromptContainer->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
        ExecutionPromptContainer->SetVisibility(ESlateVisibility::Collapsed);

        ExecutionPromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ExecutionPromptText"));
        if (ExecutionPromptText)
        {
            StyleHUDText(ExecutionPromptText, 24, true, FLinearColor(1.0f, 0.82f, 0.18f, 1.0f), FVector2D(2.f, 2.f));
            FSlateFontInfo ExecutionFontInfo = ExecutionPromptText->GetFont();
            ExecutionFontInfo.OutlineSettings.OutlineSize = 2;
            ExecutionFontInfo.OutlineSettings.OutlineColor = FLinearColor(0.14f, 0.02f, 0.02f, 0.96f);
            ExecutionPromptText->SetFont(ExecutionFontInfo);
            ExecutionPromptText->SetJustification(ETextJustify::Center);
            ExecutionPromptText->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
            ExecutionPromptText->SetText(NSLOCTEXT("PoyingHUD", "ExecutionPrompt", "【按 F 键 · 无双处决！】"));
            ExecutionPromptText->SetVisibility(ESlateVisibility::Collapsed);
            ExecutionPromptContainer->SetContent(ExecutionPromptText);
        }

        if (UCanvasPanelSlot* ExecutionSlot = RootCanvas->AddChildToCanvas(ExecutionPromptContainer))
        {
            ExecutionSlot->SetAnchors(FAnchors(0.5f, 0.72f, 0.5f, 0.72f));
            ExecutionSlot->SetAlignment(FVector2D(0.5f, 0.5f));
            ExecutionSlot->SetPosition(FVector2D(0.f, 0.f));
            ExecutionSlot->SetAutoSize(true);
        }
    }

    // Bottom-center (above ControlHints): Live Benchmark Status Banner (collapsed unless PoyingBenchmarkSubsystem is running)
    BenchmarkBannerContainer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BenchmarkBannerContainer"));
    if (BenchmarkBannerContainer)
    {
        BenchmarkBannerContainer->SetBrushColor(FLinearColor(0.08f, 0.06f, 0.03f, 0.82f));
        BenchmarkBannerContainer->SetPadding(FMargin(16.f, 6.f));
        BenchmarkBannerContainer->SetVisibility(ESlateVisibility::Collapsed);

        BenchmarkBannerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BenchmarkBannerText"));
        if (BenchmarkBannerText)
        {
            StyleHUDText(BenchmarkBannerText, 16, true, FLinearColor(1.0f, 0.84f, 0.24f, 1.f), FVector2D(1.5f, 1.5f));
            BenchmarkBannerText->SetJustification(ETextJustify::Center);
            BenchmarkBannerText->SetText(FText::GetEmpty());
            BenchmarkBannerContainer->SetContent(BenchmarkBannerText);
        }

        if (UCanvasPanelSlot* BenchSlot = RootCanvas->AddChildToCanvas(BenchmarkBannerContainer))
        {
            BenchSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
            BenchSlot->SetAlignment(FVector2D(0.5f, 1.f));
            BenchSlot->SetPosition(FVector2D(0.f, -68.f));
            BenchSlot->SetAutoSize(true);
        }
    }

    // Bottom-center: Control hints
    if (UBorder* HintsBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HintsBackdrop")))
    {
        HintsBackdrop->SetBrushColor(FLinearColor(0.03f, 0.03f, 0.05f, 0.58f));
        HintsBackdrop->SetPadding(FMargin(18.f, 8.f));
        HintsBackdrop->SetVisibility(ESlateVisibility::HitTestInvisible);

        ControlHintsText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ControlHintsText"));
        if (ControlHintsText)
        {
            StyleHUDText(ControlHintsText, 14, false, FLinearColor(0.93f, 0.93f, 0.93f, 0.95f), FVector2D(1.f, 1.f));
            ControlHintsText->SetJustification(ETextJustify::Center);
            ControlHintsText->SetText(NSLOCTEXT(
                "PoyingHUD",
                "ControlHints",
                "WASD 行走 | 按住Shift/Caps 奔跑 | 短按Shift 闪避 | Space 跳跃 | C 挑飞 | J/左键 轻击连斩 | K/右键 重击/瞬华/跳劈 | Q 易武斩 | E 弹反 | F 处决 | L 无双 | M 唤马 | R/Tab 重置/演武 | F7 手感调参 | F8 特效调试"));
            HintsBackdrop->SetContent(ControlHintsText);
        }

        if (UCanvasPanelSlot* HintsSlot = RootCanvas->AddChildToCanvas(HintsBackdrop))
        {
            HintsSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
            HintsSlot->SetAlignment(FVector2D(0.5f, 1.f));
            HintsSlot->SetPosition(FVector2D(0.f, -24.f));
            HintsSlot->SetAutoSize(true);
        }
    }
}

void UPoyingHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    BattleFeedClock += InDeltaTime;

    if (ComboRankBounceTimer > 0.f)
    {
        ComboRankBounceTimer = FMath::Max(0.f, ComboRankBounceTimer - InDeltaTime);
        if (ComboRankText)
        {
            const float Alpha = FMath::Clamp(ComboRankBounceTimer / ComboRankBounceDuration, 0.f, 1.f);
            const float BounceScale = 1.0f + 0.45f * (Alpha * Alpha);
            ComboRankText->SetRenderScale(FVector2D(BounceScale, BounceScale));
        }
    }

    if (ActiveBattleFeedEntries.Num() > 0)
    {
        for (int32 EntryIdx = ActiveBattleFeedEntries.Num() - 1; EntryIdx >= 0; --EntryIdx)
        {
            ActiveBattleFeedEntries[EntryIdx].RemainingSeconds -= InDeltaTime;
            if (ActiveBattleFeedEntries[EntryIdx].RemainingSeconds <= 0.f)
            {
                ActiveBattleFeedEntries.RemoveAt(EntryIdx);
            }
        }
        RefreshBattleFeedDisplay();
    }

    if (!BoundHero.IsValid())
    {
        if (APlayerController* PC = GetOwningPlayer())
        {
            if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(PC->GetPawn()))
            {
                BindToHero(Hero);
            }
        }
    }

    if (BoundHero.IsValid())
    {
        const int32 MaxHP = BoundHero->GetMaxHP();
        const float TargetHealth = MaxHP > 0
            ? FMath::Clamp(static_cast<float>(BoundHero->GetCurrentHP()) / static_cast<float>(MaxHP), 0.f, 1.f)
            : 0.f;
        const float TargetMusou = BoundCombat.IsValid()
            ? FMath::Clamp(BoundCombat->GetMusouPercent(), 0.f, 1.f)
            : 0.f;

        if (!bVitalsInitialized)
        {
            DisplayedHealthPercent = TargetHealth;
            DisplayedMusouPercent = TargetMusou;
            bVitalsInitialized = true;
        }
        else
        {
            DisplayedHealthPercent = FMath::FInterpTo(DisplayedHealthPercent, TargetHealth, InDeltaTime, 12.f);
            DisplayedMusouPercent = FMath::FInterpTo(DisplayedMusouPercent, TargetMusou, InDeltaTime, 12.f);
        }

        if (HealthBar)
        {
            HealthBar->SetPercent(DisplayedHealthPercent);
        }
        if (MusouBar)
        {
            MusouBar->SetPercent(DisplayedMusouPercent);
        }

        if (BoundHero->IsMounted())
        {
            if (WeaponStyleText)
            {
                WeaponStyleText->SetText(NSLOCTEXT("PoyingHUD", "MountedIndicator", "【铁骑冲阵】 M 下马"));
                WeaponStyleText->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.78f, 0.18f, 1.f)));
            }
        }
        else
        {
            UpdateWeaponStyle(BoundHero->GetWeaponStyle());
        }

        if (BoundCombat.IsValid())
        {
            UpdateCombo(BoundCombat->GetComboCount());
            UpdateKOCount(BoundCombat->GetTotalKO());

            const bool bMusouActiveNow = BoundCombat->GetCurrentMove() == EPoyingMoveType::Musou;
            if (bMusouActiveNow && !bWasMusouActive)
            {
                PushBattleFeedMessageThrottled(
                    TEXT("★ 无双乱舞 · 破阵斩将！"),
                    FLinearColor(1.0f, 0.84f, 0.22f, 1.0f));
            }
            bWasMusouActive = bMusouActiveNow;
        }
    }

    // Update Combo Heat Decay Bar & EX Blade Pulse Prompt
    const bool bHasActiveCombo = BoundCombat.IsValid() && BoundCombat->GetComboCount() > 0;
    if (ComboHeatBarContainer)
    {
        ComboHeatBarContainer->SetVisibility(bHasActiveCombo ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (bHasActiveCombo && ComboHeatBar)
    {
        const float HeatPercent = FMath::Clamp(BoundCombat->GetComboHeatPercent(), 0.f, 1.f);
        ComboHeatBar->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
        ComboHeatBar->SetPercent(HeatPercent);

        if (BoundCombat->IsComboHeatPreserved())
        {
            ComboHeatBar->SetFillColorAndOpacity(FLinearColor(0.32f, 0.92f, 1.0f, 1.f));
            ComboHeatBar->SetRenderOpacity(1.f);
        }
        else if (HeatPercent < 0.25f)
        {
            const float WarningPulse = 0.65f + 0.35f * (0.5f + 0.5f * FMath::Sin(BattleFeedClock * 18.f));
            ComboHeatBar->SetFillColorAndOpacity(FLinearColor(1.0f, 0.28f, 0.16f, 1.f));
            ComboHeatBar->SetRenderOpacity(WarningPulse);
        }
        else
        {
            ComboHeatBar->SetFillColorAndOpacity(FLinearColor(1.0f, 0.74f, 0.18f, 1.f));
            ComboHeatBar->SetRenderOpacity(1.f);
        }
    }
    else if (ComboHeatBar)
    {
        ComboHeatBar->SetRenderOpacity(1.f);
    }

    const bool bBladePulseOpen = BoundCombat.IsValid() && BoundCombat->IsBladePulseWindowOpen();
    if (bBladePulseOpen)
    {
        if (!bWasBladePulseWindowOpen)
        {
            BladePulsePopTimer = BladePulsePopDuration;
        }
        BladePulsePopTimer = FMath::Max(0.f, BladePulsePopTimer - InDeltaTime);

        if (BladePulsePromptText)
        {
            const float PopAlpha = FMath::Clamp(BladePulsePopTimer / BladePulsePopDuration, 0.f, 1.f);
            const float PopScale = 1.0f + 0.22f * (PopAlpha * PopAlpha);
            BladePulsePromptText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
            BladePulsePromptText->SetRenderScale(FVector2D(PopScale, PopScale));
        }
    }
    else
    {
        BladePulsePopTimer = 0.f;
        if (BladePulsePromptText)
        {
            BladePulsePromptText->SetVisibility(ESlateVisibility::Collapsed);
            BladePulsePromptText->SetRenderScale(FVector2D(1.f, 1.f));
        }
    }
    bWasBladePulseWindowOpen = bBladePulseOpen;

    if (CalloutRemainingSeconds > 0.f)
    {
        CalloutRemainingSeconds = FMath::Max(0.f, CalloutRemainingSeconds - InDeltaTime);
        if (CalloutText)
        {
            if (CalloutRemainingSeconds <= 0.f)
            {
                CalloutText->SetVisibility(ESlateVisibility::Collapsed);
                CalloutText->SetRenderOpacity(1.f);
            }
            else if (CalloutRemainingSeconds < 0.35f)
            {
                CalloutText->SetRenderOpacity(FMath::Clamp(CalloutRemainingSeconds / 0.35f, 0.f, 1.f));
            }
        }
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // Auto-discover StageDirector / HulaoBattlefieldManager / DrillArenaDirector (throttled when absent)
    if (!CachedStageDirector.IsValid() && !CachedHulaoManager.IsValid() && !CachedDrillDirector.IsValid())
    {
        DirectorScanAccumulator += InDeltaTime;
        if (DirectorScanAccumulator >= 0.25f)
        {
            DirectorScanAccumulator = 0.f;
            if (APoyingStageDirector* StageDir = Cast<APoyingStageDirector>(UGameplayStatics::GetActorOfClass(World, APoyingStageDirector::StaticClass())))
            {
                CachedStageDirector = StageDir;
                StageDir->OnCampaignVictory.AddUniqueDynamic(this, &UPoyingHUDWidget::HandleCampaignVictory);
            }
            else
            {
                for (TActorIterator<APoyingHulaoBattlefieldManager> It(World); It; ++It)
                {
                    if (APoyingHulaoBattlefieldManager* HulaoMgr = *It)
                    {
                        CachedHulaoManager = HulaoMgr;
                        HulaoMgr->OnCampaignVictory.AddUniqueDynamic(this, &UPoyingHUDWidget::HandleCampaignVictory);
                        LastObservedHulaoPhase = HulaoMgr->GetCurrentPhase();
                        break;
                    }
                }

                if (!CachedHulaoManager.IsValid())
                {
                    if (APoyingDrillArenaDirector* DrillDir = Cast<APoyingDrillArenaDirector>(UGameplayStatics::GetActorOfClass(World, APoyingDrillArenaDirector::StaticClass())))
                    {
                        CachedDrillDirector = DrillDir;
                    }
                }
            }
        }
    }

    // Smoothed live FPS / Frame-Time telemetry badge
    static float SmoothedDelta = 1.f / 60.f;
    if (InDeltaTime > KINDA_SMALL_NUMBER && InDeltaTime < 1.f)
    {
        SmoothedDelta = FMath::Lerp(SmoothedDelta, InDeltaTime, 0.1f);
    }
    const float SafeDelta = FMath::Max(SmoothedDelta, 0.0001f);
    const int32 SmoothedFPS = FMath::RoundToInt(1.f / SafeDelta);
    const float FrameTimeMs = SafeDelta * 1000.f;
    const FString PerfBadge = FString::Printf(TEXT("%d FPS · %.1fms"), SmoothedFPS, FrameTimeMs);

    // Update Real-Time Performance Telemetry Strip & Live Benchmark Banner (throttled at 10 Hz)
    PerfTelemetryAccumulator += InDeltaTime;
    if (PerfTelemetryAccumulator >= 0.10f)
    {
        PerfTelemetryAccumulator = 0.f;

        const UPoyingBenchmarkSubsystem* BenchmarkSub = World->GetSubsystem<UPoyingBenchmarkSubsystem>();
        const UPoyingPoolSubsystem* PoolSub = World->GetSubsystem<UPoyingPoolSubsystem>();
        const UPoyingVfxPoolSubsystem* VfxPoolSub = World->GetSubsystem<UPoyingVfxPoolSubsystem>();

        if (PerfTelemetryText)
        {
            const float GameThreadMs = BenchmarkSub ? FMath::Max(0.f, BenchmarkSub->GetLiveGameThreadMs()) : FrameTimeMs;
            const float RenderThreadMs = BenchmarkSub ? FMath::Max(0.f, BenchmarkSub->GetLiveRenderThreadMs()) : 0.f;
            const float GpuMs = BenchmarkSub ? FMath::Max(0.f, BenchmarkSub->GetLiveGpuMs()) : 0.f;
            const int32 ActivePooledEnemies = PoolSub ? PoolSub->GetActivePooledEnemyCount() : 0;
            const int32 DormantPooledEnemies = PoolSub ? PoolSub->GetDormantPooledEnemyCount() : 0;
            const int32 ActiveVfx = VfxPoolSub ? VfxPoolSub->GetActiveVfxCount() : 0;
            const int32 VfxCapacity = VfxPoolSub ? VfxPoolSub->GetPoolCapacity() : UPoyingVfxPoolSubsystem::MaxPoolSize;

            const FString TelemetryLine = FString::Printf(
                TEXT("GT %.1fms · RT %.1fms · GPU %.1fms | 敌军池 %d/%d | VFX %d/%d"),
                GameThreadMs,
                RenderThreadMs,
                GpuMs,
                ActivePooledEnemies,
                DormantPooledEnemies,
                ActiveVfx,
                VfxCapacity);

            if (TelemetryLine != LastPerfTelemetryString)
            {
                LastPerfTelemetryString = TelemetryLine;
                PerfTelemetryText->SetText(FText::FromString(TelemetryLine));
            }
        }

        const bool bBenchmarkRunning = BenchmarkSub && BenchmarkSub->IsBenchmarkRunning();
        if (BenchmarkBannerContainer)
        {
            BenchmarkBannerContainer->SetVisibility(bBenchmarkRunning ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
        if (bBenchmarkRunning && BenchmarkBannerText)
        {
            const FString StatusText = BenchmarkSub->GetBenchmarkStatusText();
            if (StatusText != LastBenchmarkStatusString)
            {
                LastBenchmarkStatusString = StatusText;
                BenchmarkBannerText->SetText(FText::FromString(StatusText));
            }
        }
        else if (!bBenchmarkRunning && !LastBenchmarkStatusString.IsEmpty())
        {
            LastBenchmarkStatusString.Reset();
            if (BenchmarkBannerText)
            {
                BenchmarkBannerText->SetText(FText::GetEmpty());
            }
        }
    }

    // Update live Stage Objective, Battlefield Morale Bar & Victory overlay
    FText ObjectiveBase;
    if (CachedStageDirector.IsValid())
    {
        if (MoraleBarContainer)
        {
            MoraleBarContainer->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        if (MoraleBar)
        {
            const float AllyMorale = FMath::Max(0.f, CachedStageDirector->GetAllyMorale());
            const float EnemyMorale = FMath::Max(0.f, CachedStageDirector->GetEnemyMorale());
            const float TotalMorale = AllyMorale + EnemyMorale;
            const float TargetMoraleRatio = TotalMorale > KINDA_SMALL_NUMBER
                ? FMath::Clamp(AllyMorale / TotalMorale, 0.f, 1.f)
                : 0.5f;
            DisplayedMoraleRatio = FMath::FInterpTo(DisplayedMoraleRatio, TargetMoraleRatio, InDeltaTime, 8.f);
            MoraleBar->SetPercent(DisplayedMoraleRatio);

            // Shift fill toward radiant gold when Ally morale dominates (>70%)
            const FLinearColor MoraleFillColor = DisplayedMoraleRatio >= 0.70f
                ? FLinearColor(0.96f, 0.78f, 0.24f, 1.f)
                : FLinearColor(0.28f, 0.72f, 0.98f, 1.f);
            MoraleBar->SetFillColorAndOpacity(MoraleFillColor);
        }

        if (CachedStageDirector->IsVictory())
        {
            ObjectiveBase = NSLOCTEXT("PoyingHUD", "ObjVictory", "破营大捷！按 R 重开");
            if (!bVictoryBannerShown)
            {
                bVictoryBannerShown = true;
                ShowVictoryOverlay(CachedVictoryRankLetter);
            }
        }
        else
        {
            if (bVictoryBannerShown)
            {
                bVictoryBannerShown = false;
                CachedVictoryRankLetter.Reset();
                if (VictoryStampOverlay)
                {
                    VictoryStampOverlay->SetVisibility(ESlateVisibility::Collapsed);
                }
            }

            const int32 StageIdx = CachedStageDirector->GetCurrentStage();
            if (LastObservedStage == INDEX_NONE)
            {
                LastObservedStage = StageIdx;
            }
            else if (StageIdx != LastObservedStage)
            {
                const int32 PrevStage = LastObservedStage;
                LastObservedStage = StageIdx;
                if (StageIdx > PrevStage)
                {
                    PushBattleFeedMessageThrottled(
                        FString::Printf(TEXT("★ 战局推进：进入第 %d 战段！"), StageIdx),
                        FLinearColor(1.0f, 0.88f, 0.36f, 1.0f));
                }
                else if (StageIdx <= 1)
                {
                    bObservedBannerCaptured = false;
                }
            }

            const bool bBannerNowCaptured = CachedStageDirector->IsBannerCaptured();
            if (bBannerNowCaptured && !bObservedBannerCaptured)
            {
                bObservedBannerCaptured = true;
                PushBattleFeedMessageThrottled(
                    TEXT("★ 斩断敌军营旗 · 敌援已绝！"),
                    FLinearColor(1.0f, 0.86f, 0.30f, 1.0f));
            }
            else if (!bBannerNowCaptured)
            {
                bObservedBannerCaptured = false;
            }

            if (StageIdx <= 1)
            {
                ObjectiveBase = NSLOCTEXT("PoyingHUD", "ObjStage1", "第一战段 · 营门突破");
            }
            else if (StageIdx == 2)
            {
                if (!CachedStageDirector->IsBannerCaptured())
                {
                    ObjectiveBase = NSLOCTEXT("PoyingHUD", "ObjStage2Banner", "第二战段 · 斩杀营旗队长截断增援");
                }
                else
                {
                    ObjectiveBase = NSLOCTEXT("PoyingHUD", "ObjStage2GateOpen", "内门已开 · 突入中军大帐");
                }
            }
            else
            {
                ObjectiveBase = NSLOCTEXT("PoyingHUD", "ObjStage3", "第三战段 · 中军决战 击败守将");
            }
        }
    }
    else if (CachedHulaoManager.IsValid())
    {
        if (MoraleBarContainer)
        {
            MoraleBarContainer->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        if (MoraleBar)
        {
            const float AllyMorale = FMath::Max(0.f, CachedHulaoManager->GetAllyMorale());
            const float EnemyMorale = FMath::Max(0.f, CachedHulaoManager->GetEnemyMorale());
            const float TotalMorale = AllyMorale + EnemyMorale;
            const float TargetMoraleRatio = TotalMorale > KINDA_SMALL_NUMBER
                ? FMath::Clamp(AllyMorale / TotalMorale, 0.f, 1.f)
                : 0.5f;
            DisplayedMoraleRatio = FMath::FInterpTo(DisplayedMoraleRatio, TargetMoraleRatio, InDeltaTime, 8.f);
            MoraleBar->SetPercent(DisplayedMoraleRatio);

            const FLinearColor MoraleFillColor = DisplayedMoraleRatio >= 0.70f
                ? FLinearColor(0.96f, 0.78f, 0.24f, 1.f)
                : FLinearColor(0.28f, 0.72f, 0.98f, 1.f);
            MoraleBar->SetFillColorAndOpacity(MoraleFillColor);
        }

        ObjectiveBase = CachedHulaoManager->GetStageObjectiveText();

        if (CachedHulaoManager->IsVictory())
        {
            if (ObjectiveBase.IsEmpty())
            {
                ObjectiveBase = NSLOCTEXT("PoyingHUD", "ObjHulaoVictory", "虎牢关大捷！按 R 重开");
            }
            if (!bVictoryBannerShown)
            {
                bVictoryBannerShown = true;
                ShowVictoryOverlay(CachedVictoryRankLetter);
            }
        }
        else
        {
            if (bVictoryBannerShown)
            {
                bVictoryBannerShown = false;
                CachedVictoryRankLetter.Reset();
                if (VictoryStampOverlay)
                {
                    VictoryStampOverlay->SetVisibility(ESlateVisibility::Collapsed);
                }
            }

            const int32 CurrentPhase = CachedHulaoManager->GetCurrentPhase();
            if (LastObservedHulaoPhase <= 0)
            {
                LastObservedHulaoPhase = CurrentPhase;
            }
            else if (CurrentPhase != LastObservedHulaoPhase)
            {
                const int32 PrevPhase = LastObservedHulaoPhase;
                LastObservedHulaoPhase = CurrentPhase;
                if (CurrentPhase > PrevPhase)
                {
                    PushBattleFeedMessageThrottled(
                        FString::Printf(TEXT("★ 虎牢关战局推进：第 %d 阶段！"), CurrentPhase),
                        FLinearColor(1.0f, 0.88f, 0.36f, 1.0f));
                }
            }
        }
    }
    else if (CachedDrillDirector.IsValid())
    {
        if (MoraleBarContainer)
        {
            MoraleBarContainer->SetVisibility(ESlateVisibility::Collapsed);
        }
        switch (CachedDrillDirector->GetActivePreset())
        {
        case EPoyingDrillPreset::Musou100:
            ObjectiveBase = NSLOCTEXT("PoyingHUD", "ObjDrillMusou100", "百人无双演武场（100普兵+5精英+1守将 · Tab切换）");
            break;
        case EPoyingDrillPreset::Siege30:
            ObjectiveBase = NSLOCTEXT("PoyingHUD", "ObjDrillSiege30", "三十人同屏围攻压测场");
            break;
        case EPoyingDrillPreset::GateDrill6:
        default:
            ObjectiveBase = NSLOCTEXT("PoyingHUD", "ObjDrillGate6", "营门练刀场（6人基准）");
            break;
        }
    }

    if (!ObjectiveBase.IsEmpty())
    {
        UpdateStageObjective(FText::FromString(FString::Printf(TEXT("%s  |  %s"), *ObjectiveBase.ToString(), *PerfBadge)));
    }
    else
    {
        UpdateStageObjective(FText::FromString(PerfBadge));
    }

    // Update Real-Time Combat Buff Strip
    if (ActiveBuffsText)
    {
        TArray<FString> ActiveBuffTags;
        ActiveBuffTags.Reserve(4);

        if (BoundCombat.IsValid() && BoundCombat->IsRiposteReady())
        {
            ActiveBuffTags.Add(TEXT("【看破反击 1.6x】"));
        }
        if (BoundHero.IsValid() && BoundHero->IsValorBuffActive())
        {
            ActiveBuffTags.Add(TEXT("【武魂附体 +25%攻】"));
        }
        if (BoundCombat.IsValid() && BoundCombat->IsComboFeverActive())
        {
            ActiveBuffTags.Add(TEXT("【连斩狂热】"));
        }
        const bool bHighAllyMorale =
            (CachedStageDirector.IsValid() && CachedStageDirector->GetAllyMorale() >= 80.f) ||
            (CachedHulaoManager.IsValid() && CachedHulaoManager->GetAllyMorale() >= 80.f);
        if (bHighAllyMorale)
        {
            ActiveBuffTags.Add(TEXT("【气势如虹 +15%攻】"));
        }

        const FString BuffString = ActiveBuffTags.Num() > 0
            ? FString::Join(ActiveBuffTags, TEXT("  "))
            : FString();

        if (!bActiveBuffsInitialized || BuffString != LastActiveBuffsString)
        {
            bActiveBuffsInitialized = true;
            LastActiveBuffsString = BuffString;

            if (!BuffString.IsEmpty())
            {
                ActiveBuffsText->SetText(FText::FromString(BuffString));
                ActiveBuffsText->SetColorAndOpacity(FSlateColor(FLinearColor(0.65f, 1.0f, 0.72f, 1.f)));
                ActiveBuffsText->SetShadowOffset(FVector2D(1.5f, 1.5f));
                ActiveBuffsText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
                ActiveBuffsText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
            }
            else
            {
                ActiveBuffsText->SetText(FText::GetEmpty());
                ActiveBuffsText->SetVisibility(ESlateVisibility::Collapsed);
            }
        }
    }

    // Update Execution Finisher prompt when a poise-broken enemy is within range
    const bool bShowExecutionPrompt = BoundHero.IsValid()
        && BoundHero->IsAlive()
        && !bVictoryBannerShown
        && BoundHero->HasExecutableEnemyNearby();

    if (bShowExecutionPrompt)
    {
        const float PulseTime = static_cast<float>(World->GetTimeSeconds());
        const float PulseWave = FMath::Sin(PulseTime * 9.f);
        const float PulseScale = 1.0f + 0.08f * PulseWave;
        const float PulseOpacity = 0.88f + 0.12f * (0.5f + 0.5f * PulseWave);

        if (ExecutionPromptContainer)
        {
            ExecutionPromptContainer->SetVisibility(ESlateVisibility::HitTestInvisible);
            ExecutionPromptContainer->SetRenderScale(FVector2D(PulseScale, PulseScale));
            ExecutionPromptContainer->SetRenderOpacity(PulseOpacity);
        }
        if (ExecutionPromptText)
        {
            ExecutionPromptText->SetVisibility(ESlateVisibility::HitTestInvisible);
            if (!ExecutionPromptContainer)
            {
                ExecutionPromptText->SetRenderScale(FVector2D(PulseScale, PulseScale));
                ExecutionPromptText->SetRenderOpacity(PulseOpacity);
            }
        }
    }
    else
    {
        if (ExecutionPromptContainer)
        {
            ExecutionPromptContainer->SetVisibility(ESlateVisibility::Collapsed);
            ExecutionPromptContainer->SetRenderScale(FVector2D(1.f, 1.f));
            ExecutionPromptContainer->SetRenderOpacity(1.f);
        }
        if (ExecutionPromptText)
        {
            ExecutionPromptText->SetVisibility(ESlateVisibility::Collapsed);
            ExecutionPromptText->SetRenderScale(FVector2D(1.f, 1.f));
            ExecutionPromptText->SetRenderOpacity(1.f);
        }
    }

    // Periodic scan (every 0.15s) for living Camp General or Banner Captain
    BossScanAccumulator += InDeltaTime;
    if (BossScanAccumulator >= 0.15f)
    {
        BossScanAccumulator = 0.f;

        APoyingEnemyCharacter* ActiveBoss = nullptr;
        for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
        {
            APoyingEnemyCharacter* Enemy = *It;
            if (!Enemy || !Enemy->IsAlive())
            {
                continue;
            }

            const EPoyingEnemyKind Kind = Enemy->GetEnemyKind();
            if (Kind == EPoyingEnemyKind::General)
            {
                ActiveBoss = Enemy;
                break;
            }
            if (Kind == EPoyingEnemyKind::Captain && !ActiveBoss)
            {
                ActiveBoss = Enemy;
            }
        }

        if (ActiveBoss)
        {
            const int32 BossMaxHP = ActiveBoss->GetMaxHP();
            const float BossRatio = BossMaxHP > 0
                ? FMath::Clamp(static_cast<float>(ActiveBoss->GetCurrentHP()) / static_cast<float>(BossMaxHP), 0.f, 1.f)
                : 0.f;
            const float BossPoiseRatio = FMath::Clamp(ActiveBoss->GetPoisePercent(), 0.f, 1.f);
            const FText BossLabel = ActiveBoss->GetEnemyKind() == EPoyingEnemyKind::General
                ? NSLOCTEXT("PoyingHUD", "BossNameGeneral", "中军守将")
                : NSLOCTEXT("PoyingHUD", "BossNameCaptain", "营旗队长");
            UpdateBossBar(true, BossLabel, BossRatio, BossPoiseRatio);
        }
        else
        {
            UpdateBossBar(false, FText::GetEmpty(), 0.f, 0.f);
        }
    }
}

void UPoyingHUDWidget::BindToHero(APoyingHeroCharacter* Hero)
{
    BoundHero = Hero;
    BoundCombat.Reset();
    bVitalsInitialized = false;
    LastDisplayedKO = -1;
    LastKOMilestone = 0;
    LastComboCount = 0;
    LastComboRankTier = 0;
    ComboRankBounceTimer = 0.f;
    BladePulsePopTimer = 0.f;
    bWasMusouActive = false;
    bWasBladePulseWindowOpen = false;
    if (ComboRankText)
    {
        ComboRankText->SetRenderScale(FVector2D(1.f, 1.f));
    }
    if (ComboHeatBarContainer)
    {
        ComboHeatBarContainer->SetVisibility(ESlateVisibility::Collapsed);
    }
    if (BladePulsePromptText)
    {
        BladePulsePromptText->SetVisibility(ESlateVisibility::Collapsed);
        BladePulsePromptText->SetRenderScale(FVector2D(1.f, 1.f));
    }
    if (MinimapWidget)
    {
        MinimapWidget->SetTrackedHero(Hero);
    }
    if (!Hero)
    {
        return;
    }

    UpdateWeaponStyle(Hero->GetWeaponStyle());

    if (UPoyingCombatComponent* Combat = Hero->FindComponentByClass<UPoyingCombatComponent>())
    {
        BoundCombat = Combat;
        Combat->OnCalloutTriggered.AddUniqueDynamic(this, &UPoyingHUDWidget::HandleCombatCallout);
        Combat->OnHitConfirmed.AddUniqueDynamic(this, &UPoyingHUDWidget::HandleCombatHit);
        UpdateHeroVitals(Hero->GetCurrentHP(), Hero->GetMaxHP(), Combat->GetMusouPercent());
        UpdateCombo(Combat->GetComboCount());
        UpdateKOCount(Combat->GetTotalKO());
    }
    else
    {
        UpdateHeroVitals(Hero->GetCurrentHP(), Hero->GetMaxHP(), 0.f);
        UpdateKOCount(0);
    }
}

void UPoyingHUDWidget::UpdateHeroVitals(int32 CurrentHP, int32 MaxHP, float MusouPercent)
{
    const float Ratio = MaxHP > 0 ? FMath::Clamp(static_cast<float>(CurrentHP) / static_cast<float>(MaxHP), 0.f, 1.f) : 0.f;
    const float ClampedMusou = FMath::Clamp(MusouPercent, 0.f, 1.f);
    DisplayedHealthPercent = Ratio;
    DisplayedMusouPercent = ClampedMusou;
    bVitalsInitialized = true;

    if (HealthBar)
    {
        HealthBar->SetPercent(Ratio);
    }
    if (MusouBar)
    {
        MusouBar->SetPercent(ClampedMusou);
    }
}

void UPoyingHUDWidget::UpdateCombo(int32 ComboCount)
{
    const int32 ClampedCombo = FMath::Max(0, ComboCount);

    if (ComboText)
    {
        if (ClampedCombo > 1)
        {
            ComboText->SetVisibility(ESlateVisibility::HitTestInvisible);
            ComboText->SetText(FText::FromString(FString::Printf(TEXT("%d 连击"), ClampedCombo)));
        }
        else
        {
            ComboText->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    FText RankLabel;
    FLinearColor RankColor = FLinearColor::White;
    const int32 RankTier = ComputeComboRank(ClampedCombo, RankLabel, RankColor);

    if (ComboRankText)
    {
        if (RankTier <= 0)
        {
            ComboRankText->SetVisibility(ESlateVisibility::Collapsed);
            ComboRankText->SetRenderScale(FVector2D(1.f, 1.f));
            ComboRankBounceTimer = 0.f;
        }
        else
        {
            ComboRankText->SetVisibility(ESlateVisibility::HitTestInvisible);
            ComboRankText->SetText(RankLabel);
            ComboRankText->SetColorAndOpacity(FSlateColor(RankColor));

            const bool bTierIncreased = RankTier > LastComboRankTier;
            const bool bCrossedTenHitStep = ClampedCombo >= 10 && (ClampedCombo / 10) > (LastComboCount / 10);
            if (ClampedCombo > LastComboCount && (bTierIncreased || bCrossedTenHitStep))
            {
                ComboRankBounceTimer = ComboRankBounceDuration;
                ComboRankText->SetRenderScale(FVector2D(1.45f, 1.45f));
            }
        }
    }

    LastComboCount = ClampedCombo;
    LastComboRankTier = RankTier;
}

void UPoyingHUDWidget::UpdateKOCount(int32 TotalKO)
{
    const int32 ClampedKO = FMath::Max(0, TotalKO);
    if (ClampedKO == LastDisplayedKO)
    {
        return;
    }
    LastDisplayedKO = ClampedKO;

    if (KOCounterText)
    {
        KOCounterText->SetText(FText::FromString(FString::Printf(TEXT("击破 %d"), ClampedKO)));
    }

    if (ClampedKO == 0)
    {
        LastKOMilestone = 0;
    }
    else if (ClampedKO >= LastKOMilestone + 50)
    {
        LastKOMilestone = (ClampedKO / 50) * 50;
        PushBattleFeedMessageThrottled(
            FString::Printf(TEXT("★ 达成 %d 斩 · 威震三军！"), LastKOMilestone),
            FLinearColor(1.0f, 0.84f, 0.24f, 1.0f));
    }
}

void UPoyingHUDWidget::UpdateBossBar(bool bVisible, const FText& BossName, float HealthPercent, float PoisePercent)
{
    const ESlateVisibility Vis = bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
    if (BossBarContainer)
    {
        BossBarContainer->SetVisibility(Vis);
    }
    if (BossHealthBar)
    {
        BossHealthBar->SetVisibility(Vis);
        BossHealthBar->SetPercent(FMath::Clamp(HealthPercent, 0.f, 1.f));
    }
    if (BossPoiseBar)
    {
        BossPoiseBar->SetVisibility(Vis);
        BossPoiseBar->SetPercent(FMath::Clamp(PoisePercent, 0.f, 1.f));
    }
    if (BossNameText)
    {
        BossNameText->SetVisibility(Vis);
        BossNameText->SetText(BossName);
    }
}

void UPoyingHUDWidget::UpdateStageObjective(const FText& ObjectiveText)
{
    if (StageObjectiveText)
    {
        StageObjectiveText->SetText(ObjectiveText);
    }
}

void UPoyingHUDWidget::UpdateWeaponStyle(EPoyingWeaponStyle Style)
{
    if (WeaponStyleText)
    {
        WeaponStyleText->SetText(Style == EPoyingWeaponStyle::TwinHalberd
            ? NSLOCTEXT("PoyingHUD", "StyleHalberd", "烈风双戟")
            : NSLOCTEXT("PoyingHUD", "StyleGuandao", "青龙长刀"));
        WeaponStyleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.98f, 0.90f, 0.70f, 1.f)));
    }
}

void UPoyingHUDWidget::ShowCallout(EPoyingCalloutType CalloutType, float DurationSeconds)
{
    FText Label;
    switch (CalloutType)
    {
    case EPoyingCalloutType::JustDodge:  Label = NSLOCTEXT("PoyingHUD", "CalloutJustDodge", "看破瞬闪！"); break;
    case EPoyingCalloutType::Deflect:    Label = NSLOCTEXT("PoyingHUD", "CalloutDeflect", "挥刀断矢！"); break;
    case EPoyingCalloutType::Explosion:  Label = NSLOCTEXT("PoyingHUD", "CalloutExplosion", "火油破阵！"); break;
    case EPoyingCalloutType::GuardBreak: Label = NSLOCTEXT("PoyingHUD", "CalloutGuardBreak", "破盾硬直！"); break;
    case EPoyingCalloutType::Parry:      Label = NSLOCTEXT("PoyingHUD", "CalloutParry", "铁壁弹反！"); break;
    case EPoyingCalloutType::AirSlam:      Label = NSLOCTEXT("PoyingHUD", "CalloutAirSlam", "裂地重劈！"); break;
    case EPoyingCalloutType::BossSlain:    Label = NSLOCTEXT("PoyingHUD", "CalloutBossSlain", "敌将讨取！"); break;
    case EPoyingCalloutType::Milestone50:  Label = NSLOCTEXT("PoyingHUD", "CalloutMilestone50", "五十人斩！所向披靡！"); break;
    case EPoyingCalloutType::Milestone100: Label = NSLOCTEXT("PoyingHUD", "CalloutMilestone100", "百人斩！一骑当千！"); break;
    default:                               Label = FText::GetEmpty(); break;
    }

    if (CalloutText)
    {
        CalloutText->SetText(Label);
        CalloutText->SetRenderOpacity(1.f);
        CalloutText->SetVisibility(Label.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }

    CalloutRemainingSeconds = Label.IsEmpty() ? 0.f : FMath::Max(DurationSeconds, 0.5f);

    BP_OnCalloutShown(CalloutType, Label, DurationSeconds);
}

void UPoyingHUDWidget::HandleCombatCallout(EPoyingCalloutType Callout, float Duration)
{
    ShowCallout(Callout, Duration);

    FString FeedMessage;
    FLinearColor FeedColor(1.0f, 0.92f, 0.72f, 1.0f);
    switch (Callout)
    {
    case EPoyingCalloutType::JustDodge:
        FeedMessage = TEXT("◆ 看破瞬闪 · 化险为夷！");
        FeedColor = FLinearColor(0.45f, 0.92f, 1.0f, 1.0f);
        break;
    case EPoyingCalloutType::Deflect:
        FeedMessage = TEXT("◆ 挥刀断矢 · 格挡飞箭！");
        FeedColor = FLinearColor(0.84f, 0.94f, 1.0f, 1.0f);
        break;
    case EPoyingCalloutType::Explosion:
        FeedMessage = TEXT("◆ 火油轰鸣 · 烈焰破阵！");
        FeedColor = FLinearColor(1.0f, 0.56f, 0.18f, 1.0f);
        break;
    case EPoyingCalloutType::GuardBreak:
        FeedMessage = TEXT("◆ 破盾崩防 · 敌阵动摇！");
        FeedColor = FLinearColor(1.0f, 0.78f, 0.22f, 1.0f);
        break;
    case EPoyingCalloutType::Parry:
        FeedMessage = TEXT("◆ 铁壁弹反 · 震退敌锋！");
        FeedColor = FLinearColor(1.0f, 0.90f, 0.42f, 1.0f);
        break;
    case EPoyingCalloutType::AirSlam:
        FeedMessage = TEXT("◆ 裂地重劈 · 震慑群敌！");
        FeedColor = FLinearColor(1.0f, 0.68f, 0.24f, 1.0f);
        break;
    case EPoyingCalloutType::BossSlain:
        FeedMessage = TEXT("★ 敌将讨取 · 士气大振！");
        FeedColor = FLinearColor(1.0f, 0.36f, 0.24f, 1.0f);
        break;
    default:
        break;
    }

    if (!FeedMessage.IsEmpty())
    {
        PushBattleFeedMessageThrottled(FeedMessage, FeedColor, BattleFeedDefaultThrottleSeconds);
    }
}

void UPoyingHUDWidget::PushBattleFeedMessage(const FString& Message, FLinearColor Color)
{
    if (Message.IsEmpty())
    {
        return;
    }

    FBattleFeedEntry NewEntry;
    NewEntry.Message = Message;
    NewEntry.Color = Color;
    NewEntry.RemainingSeconds = BattleFeedLifetimeSeconds;

    ActiveBattleFeedEntries.Add(MoveTemp(NewEntry));
    while (ActiveBattleFeedEntries.Num() > MaxBattleFeedLines)
    {
        ActiveBattleFeedEntries.RemoveAt(0);
    }

    RefreshBattleFeedDisplay();
}

void UPoyingHUDWidget::PushBattleFeedMessageThrottled(const FString& Message, const FLinearColor& Color, float ThrottleSeconds)
{
    if (Message.IsEmpty())
    {
        return;
    }

    if (const float* LastTime = BattleFeedLastPushedTime.Find(Message))
    {
        if ((BattleFeedClock - *LastTime) < ThrottleSeconds)
        {
            return;
        }
    }

    BattleFeedLastPushedTime.Add(Message, BattleFeedClock);
    PushBattleFeedMessage(Message, Color);
}

void UPoyingHUDWidget::RefreshBattleFeedDisplay()
{
    if (BattleFeedLines.IsEmpty() && BattleFeedBox && WidgetTree)
    {
        for (int32 LineIdx = 0; LineIdx < MaxBattleFeedLines; ++LineIdx)
        {
            const FName LineWidgetName(*FString::Printf(TEXT("BattleFeedLineAuto_%d"), LineIdx));
            if (UTextBlock* FeedLine = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), LineWidgetName))
            {
                StyleHUDText(FeedLine, 15, true, FLinearColor(1.0f, 0.92f, 0.72f, 1.0f), FVector2D(1.5f, 1.5f));
                FeedLine->SetJustification(ETextJustify::Left);
                FeedLine->SetVisibility(ESlateVisibility::Collapsed);
                if (UVerticalBoxSlot* FeedLineSlot = BattleFeedBox->AddChildToVerticalBox(FeedLine))
                {
                    FeedLineSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
                    FeedLineSlot->SetPadding(FMargin(0.f, LineIdx > 0 ? 4.f : 0.f, 0.f, 0.f));
                }
                BattleFeedLines.Add(FeedLine);
            }
        }
    }

    float MaxEntryOpacity = 0.f;
    for (int32 LineIdx = 0; LineIdx < BattleFeedLines.Num(); ++LineIdx)
    {
        UTextBlock* LineWidget = BattleFeedLines[LineIdx];
        if (!LineWidget)
        {
            continue;
        }

        if (ActiveBattleFeedEntries.IsValidIndex(LineIdx))
        {
            const FBattleFeedEntry& Entry = ActiveBattleFeedEntries[LineIdx];
            const float EntryOpacity = Entry.RemainingSeconds < BattleFeedFadeOutSeconds
                ? FMath::Clamp(Entry.RemainingSeconds / BattleFeedFadeOutSeconds, 0.f, 1.f)
                : 1.f;
            MaxEntryOpacity = FMath::Max(MaxEntryOpacity, EntryOpacity);

            LineWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
            LineWidget->SetText(FText::FromString(Entry.Message));
            LineWidget->SetColorAndOpacity(FSlateColor(Entry.Color));
            LineWidget->SetRenderOpacity(EntryOpacity);
        }
        else
        {
            LineWidget->SetVisibility(ESlateVisibility::Collapsed);
            LineWidget->SetRenderOpacity(1.f);
        }
    }

    if (BattleFeedBackdrop)
    {
        if (ActiveBattleFeedEntries.Num() > 0)
        {
            BattleFeedBackdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
            BattleFeedBackdrop->SetRenderOpacity(MaxEntryOpacity);
        }
        else
        {
            BattleFeedBackdrop->SetVisibility(ESlateVisibility::Collapsed);
            BattleFeedBackdrop->SetRenderOpacity(1.f);
        }
    }
}

void UPoyingHUDWidget::HandleCombatHit(AActor* Target, int32 Damage, bool bBlocked)
{
    if (BoundHero.IsValid() && BoundCombat.IsValid())
    {
        UpdateHeroVitals(BoundHero->GetCurrentHP(), BoundHero->GetMaxHP(), BoundCombat->GetMusouPercent());
        UpdateCombo(BoundCombat->GetComboCount());
        UpdateKOCount(BoundCombat->GetTotalKO());
    }
}

void UPoyingHUDWidget::HandleCampaignVictory(int32 RankGrade, FString RankLetter)
{
    CachedVictoryRankLetter = RankLetter;
    bVictoryBannerShown = true;
    ShowVictoryOverlay(RankLetter);
}

void UPoyingHUDWidget::ShowVictoryOverlay(const FString& RankLetter)
{
    const FText VictoryCallout = NSLOCTEXT("PoyingHUD", "CalloutVictory", "破营大捷！");
    if (CalloutText)
    {
        CalloutText->SetText(VictoryCallout);
        CalloutText->SetRenderOpacity(1.f);
        CalloutText->SetVisibility(ESlateVisibility::HitTestInvisible);
        CalloutRemainingSeconds = 4.0f;
    }

    if (VictoryStampOverlay)
    {
        VictoryStampOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
    }

    if (VictoryRankStampText)
    {
        const FString DisplayLetter = RankLetter.IsEmpty() ? TEXT("S") : RankLetter.ToUpper();
        VictoryRankStampText->SetText(FText::FromString(FString::Printf(TEXT("战绩评级 · %s"), *DisplayLetter)));

        FLinearColor StampColor(1.0f, 0.84f, 0.20f, 1.f);
        if (DisplayLetter == TEXT("A"))
        {
            StampColor = FLinearColor(0.96f, 0.34f, 0.18f, 1.f);
        }
        else if (DisplayLetter == TEXT("B"))
        {
            StampColor = FLinearColor(0.76f, 0.84f, 0.90f, 1.f);
        }
        VictoryRankStampText->SetColorAndOpacity(FSlateColor(StampColor));
    }

    if (VictoryHintText)
    {
        if (CachedStageDirector.IsValid())
        {
            const int32 TotalKills = CachedStageDirector->GetTotalKills();
            const int32 BestCombo = CachedStageDirector->GetBestCombo();
            const int32 DamageTaken = CachedStageDirector->GetTotalDamageTaken();
            const int32 ElapsedTotalSec = FMath::Max(0, FMath::RoundToInt(CachedStageDirector->GetCampaignElapsedTime()));
            const int32 ElapsedMinutes = ElapsedTotalSec / 60;
            const int32 ElapsedSeconds = ElapsedTotalSec % 60;

            const FString BattleReport = FString::Printf(
                TEXT("击破敌军: %d   |   最高连斩: %d\n通关耗时: %02d:%02d   |   受击次数: %d\n[R] 再战本关   |   [ESC] 返回主菜单"),
                TotalKills,
                BestCombo,
                ElapsedMinutes,
                ElapsedSeconds,
                DamageTaken);
            VictoryHintText->SetText(FText::FromString(BattleReport));
        }
        else if (CachedHulaoManager.IsValid())
        {
            const int32 TotalKills = CachedHulaoManager->GetTotalKills();
            const int32 BestCombo = CachedHulaoManager->GetBestCombo();
            const int32 DamageTaken = CachedHulaoManager->GetTotalDamageTaken();
            const int32 ElapsedTotalSec = FMath::Max(0, FMath::RoundToInt(CachedHulaoManager->GetCampaignElapsedTime()));
            const int32 ElapsedMinutes = ElapsedTotalSec / 60;
            const int32 ElapsedSeconds = ElapsedTotalSec % 60;

            const FString BattleReport = FString::Printf(
                TEXT("击破敌军: %d   |   最高连斩: %d\n通关耗时: %02d:%02d   |   受击次数: %d\n[R] 再战本关   |   [ESC] 返回主菜单"),
                TotalKills,
                BestCombo,
                ElapsedMinutes,
                ElapsedSeconds,
                DamageTaken);
            VictoryHintText->SetText(FText::FromString(BattleReport));
        }
        else
        {
            VictoryHintText->SetText(NSLOCTEXT("PoyingHUD", "VictoryHintFallback", "[R] 再战本关   |   [ESC] 返回主菜单"));
        }
    }
}
