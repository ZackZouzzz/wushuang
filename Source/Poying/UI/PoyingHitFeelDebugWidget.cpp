#include "UI/PoyingHitFeelDebugWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Styling/SlateTypes.h"

namespace
{
    constexpr float kPanelWidthPx = 360.f;

    constexpr float kMinLightWindup = 0.30f;
    constexpr float kMaxLightWindup = 1.20f;
    constexpr float kStepLightWindup = 0.05f;

    constexpr float kMinLightActive = 1.00f;
    constexpr float kMaxLightActive = 3.00f;
    constexpr float kStepLightActive = 0.10f;

    constexpr float kMinLightRecovery = 0.25f;
    constexpr float kMaxLightRecovery = 1.20f;
    constexpr float kStepLightRecovery = 0.05f;

    constexpr float kMinHeavyActive = 1.00f;
    constexpr float kMaxHeavyActive = 3.20f;
    constexpr float kStepHeavyActive = 0.10f;

    constexpr float kMinLightHitStop = 0.0f;
    constexpr float kMaxLightHitStop = 100.0f;
    constexpr float kStepLightHitStop = 5.0f;

    constexpr float kMinHeavyHitStop = 0.0f;
    constexpr float kMaxHeavyHitStop = 150.0f;
    constexpr float kStepHeavyHitStop = 8.0f;

    constexpr float kMinMicroShakeCm = 0.0f;
    constexpr float kMaxMicroShakeCm = 8.0f;
    constexpr float kStepMicroShakeCm = 0.5f;

    constexpr float kMinFovPunchDeg = 0.0f;
    constexpr float kMaxFovPunchDeg = 10.0f;
    constexpr float kStepFovPunchDeg = 0.5f;

    void StyleLabText(
        UTextBlock* TextWidget,
        int32 FontSize,
        bool bBold,
        const FLinearColor& Color,
        ETextJustify::Type Justification = ETextJustify::Left)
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
        TextWidget->SetShadowOffset(FVector2D(1.f, 1.f));
        TextWidget->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
        TextWidget->SetJustification(Justification);
        TextWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
    }

    void ApplyFlatButtonColors(
        UButton* Button,
        const FLinearColor& NormalColor,
        const FLinearColor& HoveredColor,
        const FLinearColor& PressedColor,
        const FMargin& Padding)
    {
        if (!Button)
        {
            return;
        }

        FButtonStyle Style = Button->GetStyle();
        Style.Normal.DrawAs = ESlateBrushDrawType::Box;
        Style.Normal.TintColor = FSlateColor(NormalColor);
        Style.Hovered.DrawAs = ESlateBrushDrawType::Box;
        Style.Hovered.TintColor = FSlateColor(HoveredColor);
        Style.Pressed.DrawAs = ESlateBrushDrawType::Box;
        Style.Pressed.TintColor = FSlateColor(PressedColor);
        Style.NormalPadding = Padding;
        Style.PressedPadding = FMargin(Padding.Left, Padding.Top + 1.f, Padding.Right, FMath::Max(0.f, Padding.Bottom - 1.f));
        Button->SetStyle(Style);
        Button->SetBackgroundColor(FLinearColor::White);
    }

    void AddThinDivider(UWidgetTree* WidgetTree, UVerticalBox* ParentBox, const FName& BaseName)
    {
        if (!WidgetTree || !ParentBox)
        {
            return;
        }

        if (USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), BaseName))
        {
            Box->SetHeightOverride(1.f);
            const FName LineName(*FString::Printf(TEXT("%s_Line"), *BaseName.ToString()));
            if (UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), LineName))
            {
                Line->SetBrushColor(FLinearColor(0.72f, 0.56f, 0.22f, 0.42f));
                Box->SetContent(Line);
            }
            if (UVerticalBoxSlot* Slot = ParentBox->AddChildToVerticalBox(Box))
            {
                Slot->SetHorizontalAlignment(HAlign_Fill);
                Slot->SetPadding(FMargin(0.f, 6.f, 0.f, 6.f));
            }
        }
    }

    void AddSectionHeading(UWidgetTree* WidgetTree, UVerticalBox* ParentBox, const FName& Name, const FText& Title)
    {
        if (!WidgetTree || !ParentBox)
        {
            return;
        }

        if (UTextBlock* Heading = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name))
        {
            StyleLabText(Heading, 11, true, FLinearColor(0.88f, 0.74f, 0.36f, 0.96f), ETextJustify::Left);
            Heading->SetText(Title);
            if (UVerticalBoxSlot* Slot = ParentBox->AddChildToVerticalBox(Heading))
            {
                Slot->SetHorizontalAlignment(HAlign_Fill);
                Slot->SetPadding(FMargin(0.f, 4.f, 0.f, 4.f));
            }
        }
    }

    UButton* CreateLabeledButton(
        UWidgetTree* WidgetTree,
        const FName& ButtonName,
        const FText& LabelText,
        int32 FontSize,
        const FLinearColor& NormalColor,
        const FLinearColor& HoveredColor,
        const FLinearColor& PressedColor,
        const FLinearColor& TextColor,
        const FMargin& Padding,
        UTextBlock** OutLabelText = nullptr)
    {
        if (!WidgetTree)
        {
            return nullptr;
        }

        UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
        if (!Button)
        {
            return nullptr;
        }

        ApplyFlatButtonColors(Button, NormalColor, HoveredColor, PressedColor, Padding);

        const FName LabelName(*FString::Printf(TEXT("%s_Label"), *ButtonName.ToString()));
        if (UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), LabelName))
        {
            StyleLabText(Label, FontSize, true, TextColor, ETextJustify::Center);
            Label->SetText(LabelText);
            Button->SetContent(Label);
            if (OutLabelText)
            {
                *OutLabelText = Label;
            }
        }

        return Button;
    }

    struct FStepperRowWidgets
    {
        UButton* DecButton = nullptr;
        UButton* IncButton = nullptr;
        UTextBlock* ValueText = nullptr;
    };

    FStepperRowWidgets CreateStepperRow(
        UWidgetTree* WidgetTree,
        UVerticalBox* ParentBox,
        const FName& RowBaseName,
        const FText& LabelText)
    {
        FStepperRowWidgets Result;
        if (!WidgetTree || !ParentBox)
        {
            return Result;
        }

        UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), RowBaseName);
        if (!Row)
        {
            return Result;
        }

        const FName TitleName(*FString::Printf(TEXT("%s_Title"), *RowBaseName.ToString()));
        if (UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TitleName))
        {
            StyleLabText(Title, 12, false, FLinearColor(0.88f, 0.89f, 0.92f, 0.96f), ETextJustify::Left);
            Title->SetText(LabelText);
            if (UHorizontalBoxSlot* TitleSlot = Row->AddChildToHorizontalBox(Title))
            {
                TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                TitleSlot->SetVerticalAlignment(VAlign_Center);
                TitleSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
            }
        }

        const FName DecName(*FString::Printf(TEXT("%s_Dec"), *RowBaseName.ToString()));
        Result.DecButton = CreateLabeledButton(
            WidgetTree,
            DecName,
            FText::FromString(TEXT("−")),
            13,
            FLinearColor(0.14f, 0.14f, 0.18f, 0.96f),
            FLinearColor(0.28f, 0.24f, 0.14f, 0.98f),
            FLinearColor(0.42f, 0.34f, 0.16f, 1.0f),
            FLinearColor(0.95f, 0.94f, 0.92f, 1.0f),
            FMargin(6.f, 2.f));

        if (Result.DecButton)
        {
            const FName DecBoxName(*FString::Printf(TEXT("%s_DecBox"), *RowBaseName.ToString()));
            if (USizeBox* DecBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), DecBoxName))
            {
                DecBox->SetWidthOverride(28.f);
                DecBox->SetContent(Result.DecButton);
                if (UHorizontalBoxSlot* DecSlot = Row->AddChildToHorizontalBox(DecBox))
                {
                    DecSlot->SetVerticalAlignment(VAlign_Center);
                    DecSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
                }
            }
        }

        const FName ValueBoxName(*FString::Printf(TEXT("%s_ValueBox"), *RowBaseName.ToString()));
        if (USizeBox* ValueBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), ValueBoxName))
        {
            ValueBox->SetWidthOverride(72.f);
            const FName ValueName(*FString::Printf(TEXT("%s_Value"), *RowBaseName.ToString()));
            Result.ValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), ValueName);
            if (Result.ValueText)
            {
                StyleLabText(Result.ValueText, 12, true, FLinearColor(0.98f, 0.85f, 0.42f, 1.f), ETextJustify::Center);
                ValueBox->SetContent(Result.ValueText);
            }
            if (UHorizontalBoxSlot* ValSlot = Row->AddChildToHorizontalBox(ValueBox))
            {
                ValSlot->SetVerticalAlignment(VAlign_Center);
                ValSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
            }
        }

        const FName IncName(*FString::Printf(TEXT("%s_Inc"), *RowBaseName.ToString()));
        Result.IncButton = CreateLabeledButton(
            WidgetTree,
            IncName,
            FText::FromString(TEXT("+")),
            13,
            FLinearColor(0.14f, 0.14f, 0.18f, 0.96f),
            FLinearColor(0.28f, 0.24f, 0.14f, 0.98f),
            FLinearColor(0.42f, 0.34f, 0.16f, 1.0f),
            FLinearColor(0.95f, 0.94f, 0.92f, 1.0f),
            FMargin(6.f, 2.f));

        if (Result.IncButton)
        {
            const FName IncBoxName(*FString::Printf(TEXT("%s_IncBox"), *RowBaseName.ToString()));
            if (USizeBox* IncBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), IncBoxName))
            {
                IncBox->SetWidthOverride(28.f);
                IncBox->SetContent(Result.IncButton);
                if (UHorizontalBoxSlot* IncSlot = Row->AddChildToHorizontalBox(IncBox))
                {
                    IncSlot->SetVerticalAlignment(VAlign_Center);
                }
            }
        }

        if (UVerticalBoxSlot* RowSlot = ParentBox->AddChildToVerticalBox(Row))
        {
            RowSlot->SetHorizontalAlignment(HAlign_Fill);
            RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
        }

        return Result;
    }
}

void UPoyingHitFeelDebugWidget::BindTargetCombatComponent(UPoyingCombatComponent* InCombatComponent)
{
    TargetCombatComponent = InCombatComponent;
    RefreshDisplay();
}

TSharedRef<SWidget> UPoyingHitFeelDebugWidget::RebuildWidget()
{
    if (WidgetTree && WidgetTree->RootWidget == nullptr)
    {
        BuildDefaultLayout();
    }
    return Super::RebuildWidget();
}

void UPoyingHitFeelDebugWidget::NativeConstruct()
{
    Super::NativeConstruct();
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::BuildDefaultLayout()
{
    UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HitFeelRootCanvas"));
    if (!RootCanvas)
    {
        return;
    }
    WidgetTree->RootWidget = RootCanvas;

    USizeBox* PanelSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HitFeelPanelSizeBox"));
    if (!PanelSizeBox)
    {
        return;
    }
    PanelSizeBox->SetWidthOverride(kPanelWidthPx);

    // Dock cleanly on the right side of the viewport
    if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(PanelSizeBox))
    {
        PanelSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
        PanelSlot->SetAlignment(FVector2D(1.f, 0.f));
        PanelSlot->SetPosition(FVector2D(-20.f, 24.f));
        PanelSlot->SetAutoSize(true);
    }

    UBorder* OuterFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HitFeelOuterFrame"));
    if (!OuterFrame)
    {
        return;
    }
    OuterFrame->SetBrushColor(FLinearColor(0.76f, 0.60f, 0.24f, 0.85f));
    OuterFrame->SetPadding(FMargin(1.5f));
    PanelSizeBox->SetContent(OuterFrame);

    UBorder* PanelSurface = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HitFeelPanelSurface"));
    if (!PanelSurface)
    {
        return;
    }
    // Dark iron translucent backdrop RGBA(0.05, 0.05, 0.07, 0.86)
    PanelSurface->SetBrushColor(FLinearColor(0.05f, 0.05f, 0.07f, 0.86f));
    PanelSurface->SetPadding(FMargin(14.f, 12.f));
    OuterFrame->SetContent(PanelSurface);

    UVerticalBox* MainColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("HitFeelMainColumn"));
    if (!MainColumn)
    {
        return;
    }
    PanelSurface->SetContent(MainColumn);

    // Title header
    if (UTextBlock* TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HitFeelTitleText")))
    {
        StyleLabText(TitleText, 15, true, FLinearColor(0.96f, 0.82f, 0.36f, 1.0f), ETextJustify::Left);
        TitleText->SetText(FText::FromString(TEXT("打击感实时调参台 [F7]")));
        if (UVerticalBoxSlot* TitleSlot = MainColumn->AddChildToVerticalBox(TitleText))
        {
            TitleSlot->SetHorizontalAlignment(HAlign_Fill);
            TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
        }
    }

    AddThinDivider(WidgetTree, MainColumn, TEXT("HitFeelHeaderDivider"));

    // Preset row
    AddSectionHeading(WidgetTree, MainColumn, TEXT("HitFeelPresetHeading"), FText::FromString(TEXT("手感预设 (Presets)")));

    if (UHorizontalBox* PresetRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HitFeelPresetRow")))
    {
        if (UButton* HeavyBtn = CreateLabeledButton(
            WidgetTree,
            TEXT("PresetHeavyGuandaoBtn"),
            FText::FromString(TEXT("写实重刀")),
            12,
            FLinearColor(0.18f, 0.14f, 0.09f, 0.96f),
            FLinearColor(0.32f, 0.24f, 0.12f, 0.98f),
            FLinearColor(0.45f, 0.34f, 0.15f, 1.0f),
            FLinearColor(0.98f, 0.88f, 0.56f, 1.0f),
            FMargin(6.f, 5.f)))
        {
            HeavyBtn->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnPresetHeavyGuandaoClicked);
            if (UHorizontalBoxSlot* BtnSlot = PresetRow->AddChildToHorizontalBox(HeavyBtn))
            {
                BtnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                BtnSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
            }
        }

        if (UButton* SwiftBtn = CreateLabeledButton(
            WidgetTree,
            TEXT("PresetSwiftSlashBtn"),
            FText::FromString(TEXT("疾风快斩")),
            12,
            FLinearColor(0.09f, 0.16f, 0.20f, 0.96f),
            FLinearColor(0.14f, 0.28f, 0.34f, 0.98f),
            FLinearColor(0.20f, 0.40f, 0.46f, 1.0f),
            FLinearColor(0.76f, 0.94f, 1.0f, 1.0f),
            FMargin(6.f, 5.f)))
        {
            SwiftBtn->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnPresetSwiftSlashClicked);
            if (UHorizontalBoxSlot* BtnSlot = PresetRow->AddChildToHorizontalBox(SwiftBtn))
            {
                BtnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                BtnSlot->SetPadding(FMargin(2.f, 0.f, 2.f, 0.f));
            }
        }

        if (UButton* BrutalBtn = CreateLabeledButton(
            WidgetTree,
            TEXT("PresetCinematicBrutalBtn"),
            FText::FromString(TEXT("极致重击")),
            12,
            FLinearColor(0.22f, 0.09f, 0.09f, 0.96f),
            FLinearColor(0.38f, 0.14f, 0.14f, 0.98f),
            FLinearColor(0.52f, 0.18f, 0.18f, 1.0f),
            FLinearColor(1.0f, 0.80f, 0.72f, 1.0f),
            FMargin(6.f, 5.f)))
        {
            BrutalBtn->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnPresetCinematicBrutalClicked);
            if (UHorizontalBoxSlot* BtnSlot = PresetRow->AddChildToHorizontalBox(BrutalBtn))
            {
                BtnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                BtnSlot->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
            }
        }

        if (UVerticalBoxSlot* RowSlot = MainColumn->AddChildToVerticalBox(PresetRow))
        {
            RowSlot->SetHorizontalAlignment(HAlign_Fill);
            RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
        }
    }

    AddThinDivider(WidgetTree, MainColumn, TEXT("HitFeelParamsDivider"));
    AddSectionHeading(WidgetTree, MainColumn, TEXT("HitFeelParamsHeading"), FText::FromString(TEXT("实时调参 (Live Tuning)")));

    // Row 1: LightWindupRate
    {
        const FStepperRowWidgets Row = CreateStepperRow(WidgetTree, MainColumn, TEXT("RowLightWindup"), FText::FromString(TEXT("轻击前摇倍率")));
        LightWindupValueText = Row.ValueText;
        if (Row.DecButton) { Row.DecButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnLightWindupDecClicked); }
        if (Row.IncButton) { Row.IncButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnLightWindupIncClicked); }
    }

    // Row 2: LightActiveRate
    {
        const FStepperRowWidgets Row = CreateStepperRow(WidgetTree, MainColumn, TEXT("RowLightActive"), FText::FromString(TEXT("轻击挥砍爆发")));
        LightActiveValueText = Row.ValueText;
        if (Row.DecButton) { Row.DecButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnLightActiveDecClicked); }
        if (Row.IncButton) { Row.IncButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnLightActiveIncClicked); }
    }

    // Row 3: LightRecoveryRate
    {
        const FStepperRowWidgets Row = CreateStepperRow(WidgetTree, MainColumn, TEXT("RowLightRecovery"), FText::FromString(TEXT("轻击收势重量")));
        LightRecoveryValueText = Row.ValueText;
        if (Row.DecButton) { Row.DecButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnLightRecoveryDecClicked); }
        if (Row.IncButton) { Row.IncButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnLightRecoveryIncClicked); }
    }

    // Row 4: HeavyActiveRate
    {
        const FStepperRowWidgets Row = CreateStepperRow(WidgetTree, MainColumn, TEXT("RowHeavyActive"), FText::FromString(TEXT("重击挥砍爆发")));
        HeavyActiveValueText = Row.ValueText;
        if (Row.DecButton) { Row.DecButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnHeavyActiveDecClicked); }
        if (Row.IncButton) { Row.IncButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnHeavyActiveIncClicked); }
    }

    // Row 5: LightHitStopMs
    {
        const FStepperRowWidgets Row = CreateStepperRow(WidgetTree, MainColumn, TEXT("RowLightHitStop"), FText::FromString(TEXT("轻击顿帧")));
        LightHitStopValueText = Row.ValueText;
        if (Row.DecButton) { Row.DecButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnLightHitStopDecClicked); }
        if (Row.IncButton) { Row.IncButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnLightHitStopIncClicked); }
    }

    // Row 6: HeavyHitStopMs
    {
        const FStepperRowWidgets Row = CreateStepperRow(WidgetTree, MainColumn, TEXT("RowHeavyHitStop"), FText::FromString(TEXT("重击顿帧")));
        HeavyHitStopValueText = Row.ValueText;
        if (Row.DecButton) { Row.DecButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnHeavyHitStopDecClicked); }
        if (Row.IncButton) { Row.IncButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnHeavyHitStopIncClicked); }
    }

    // Row 7: EnemyMicroShakeCm
    {
        const FStepperRowWidgets Row = CreateStepperRow(WidgetTree, MainColumn, TEXT("RowEnemyMicroShake"), FText::FromString(TEXT("受击微颤幅度")));
        EnemyMicroShakeValueText = Row.ValueText;
        if (Row.DecButton) { Row.DecButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnEnemyMicroShakeDecClicked); }
        if (Row.IncButton) { Row.IncButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnEnemyMicroShakeIncClicked); }
    }

    // Row 8: HeavyFovPunchDeg
    {
        const FStepperRowWidgets Row = CreateStepperRow(WidgetTree, MainColumn, TEXT("RowHeavyFovPunch"), FText::FromString(TEXT("镜头FOV脉冲")));
        HeavyFovPunchValueText = Row.ValueText;
        if (Row.DecButton) { Row.DecButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnHeavyFovPunchDecClicked); }
        if (Row.IncButton) { Row.IncButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnHeavyFovPunchIncClicked); }
    }

    // Row 9: bEnableDelayedLaunch toggle
    if (UHorizontalBox* ToggleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RowDelayedLaunch")))
    {
        if (UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RowDelayedLaunch_Title")))
        {
            StyleLabText(Title, 12, false, FLinearColor(0.88f, 0.89f, 0.92f, 0.96f), ETextJustify::Left);
            Title->SetText(FText::FromString(TEXT("延迟切线击飞")));
            if (UHorizontalBoxSlot* TitleSlot = ToggleRow->AddChildToHorizontalBox(Title))
            {
                TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                TitleSlot->SetVerticalAlignment(VAlign_Center);
                TitleSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
            }
        }

        UTextBlock* ToggleLabelPtr = nullptr;
        DelayedLaunchToggleButton = CreateLabeledButton(
            WidgetTree,
            TEXT("DelayedLaunchToggleBtn"),
            FText::FromString(TEXT("开启 (吃重后飞)")),
            11,
            FLinearColor(0.12f, 0.24f, 0.16f, 0.96f),
            FLinearColor(0.18f, 0.36f, 0.22f, 0.98f),
            FLinearColor(0.24f, 0.46f, 0.28f, 1.0f),
            FLinearColor(0.84f, 1.0f, 0.86f, 1.0f),
            FMargin(8.f, 4.f),
            &ToggleLabelPtr);
        DelayedLaunchToggleText = ToggleLabelPtr;

        if (DelayedLaunchToggleButton)
        {
            DelayedLaunchToggleButton->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnToggleDelayedLaunchClicked);
            if (USizeBox* ToggleBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DelayedLaunchToggleBox")))
            {
                ToggleBox->SetWidthOverride(136.f);
                ToggleBox->SetContent(DelayedLaunchToggleButton);
                if (UHorizontalBoxSlot* BtnSlot = ToggleRow->AddChildToHorizontalBox(ToggleBox))
                {
                    BtnSlot->SetVerticalAlignment(VAlign_Center);
                }
            }
        }

        if (UVerticalBoxSlot* RowSlot = MainColumn->AddChildToVerticalBox(ToggleRow))
        {
            RowSlot->SetHorizontalAlignment(HAlign_Fill);
            RowSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 4.f));
        }
    }

    AddThinDivider(WidgetTree, MainColumn, TEXT("HitFeelFooterDivider"));

    // Status feedback line
    StatusFeedbackText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HitFeelStatusFeedback"));
    if (StatusFeedbackText)
    {
        StyleLabText(StatusFeedbackText, 11, false, FLinearColor(0.66f, 0.72f, 0.78f, 0.95f), ETextJustify::Left);
        StatusFeedbackText->SetText(FText::FromString(TEXT("就绪 · 修改立即作用于当前角色")));
        if (UVerticalBoxSlot* StatusSlot = MainColumn->AddChildToVerticalBox(StatusFeedbackText))
        {
            StatusSlot->SetHorizontalAlignment(HAlign_Fill);
            StatusSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
        }
    }

    // Bottom action row
    if (UHorizontalBox* ActionRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HitFeelActionRow")))
    {
        if (UButton* ExportBtn = CreateLabeledButton(
            WidgetTree,
            TEXT("ExportHitFeelLogBtn"),
            FText::FromString(TEXT("导出参数到日志")),
            12,
            FLinearColor(0.18f, 0.16f, 0.10f, 0.96f),
            FLinearColor(0.32f, 0.27f, 0.14f, 0.98f),
            FLinearColor(0.46f, 0.38f, 0.18f, 1.0f),
            FLinearColor(1.0f, 0.90f, 0.56f, 1.0f),
            FMargin(8.f, 6.f)))
        {
            ExportBtn->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnExportLogClicked);
            if (UHorizontalBoxSlot* BtnSlot = ActionRow->AddChildToHorizontalBox(ExportBtn))
            {
                BtnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                BtnSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
            }
        }

        if (UButton* CloseBtn = CreateLabeledButton(
            WidgetTree,
            TEXT("CloseHitFeelPanelBtn"),
            FText::FromString(TEXT("关闭 [F7]")),
            12,
            FLinearColor(0.18f, 0.12f, 0.14f, 0.96f),
            FLinearColor(0.32f, 0.16f, 0.18f, 0.98f),
            FLinearColor(0.46f, 0.20f, 0.22f, 1.0f),
            FLinearColor(0.96f, 0.86f, 0.86f, 1.0f),
            FMargin(10.f, 6.f)))
        {
            CloseBtn->OnClicked.AddDynamic(this, &UPoyingHitFeelDebugWidget::OnClosePanelClicked);
            if (UHorizontalBoxSlot* BtnSlot = ActionRow->AddChildToHorizontalBox(CloseBtn))
            {
                BtnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
            }
        }

        if (UVerticalBoxSlot* ActionSlot = MainColumn->AddChildToVerticalBox(ActionRow))
        {
            ActionSlot->SetHorizontalAlignment(HAlign_Fill);
        }
    }
}

UPoyingCombatComponent* UPoyingHitFeelDebugWidget::ResolveTargetCombatComponent()
{
    if (TargetCombatComponent.IsValid())
    {
        return TargetCombatComponent.Get();
    }

    if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(GetOwningPlayerPawn()))
    {
        if (UPoyingCombatComponent* CombatComp = Hero->GetCombatComponent())
        {
            TargetCombatComponent = CombatComp;
            return CombatComp;
        }
    }

    return nullptr;
}

const FPoyingHitFeelTuning& UPoyingHitFeelDebugWidget::GetDisplayTuning()
{
    if (UPoyingCombatComponent* CombatComp = ResolveTargetCombatComponent())
    {
        return CombatComp->GetHitFeelTuning();
    }
    return FallbackTuning;
}

void UPoyingHitFeelDebugWidget::RefreshDisplay()
{
    const FPoyingHitFeelTuning& Tuning = GetDisplayTuning();

    if (LightWindupValueText)
    {
        LightWindupValueText->SetText(FText::FromString(FString::Printf(TEXT("%.2fx"), Tuning.LightWindupRate)));
    }
    if (LightActiveValueText)
    {
        LightActiveValueText->SetText(FText::FromString(FString::Printf(TEXT("%.2fx"), Tuning.LightActiveRate)));
    }
    if (LightRecoveryValueText)
    {
        LightRecoveryValueText->SetText(FText::FromString(FString::Printf(TEXT("%.2fx"), Tuning.LightRecoveryRate)));
    }
    if (HeavyActiveValueText)
    {
        HeavyActiveValueText->SetText(FText::FromString(FString::Printf(TEXT("%.2fx"), Tuning.HeavyActiveRate)));
    }
    if (LightHitStopValueText)
    {
        LightHitStopValueText->SetText(FText::FromString(FString::Printf(TEXT("%.0f ms"), Tuning.LightHitStopMs)));
    }
    if (HeavyHitStopValueText)
    {
        HeavyHitStopValueText->SetText(FText::FromString(FString::Printf(TEXT("%.0f ms"), Tuning.HeavyHitStopMs)));
    }
    if (EnemyMicroShakeValueText)
    {
        EnemyMicroShakeValueText->SetText(FText::FromString(FString::Printf(TEXT("%.1f cm"), Tuning.EnemyMicroShakeCm)));
    }
    if (HeavyFovPunchValueText)
    {
        HeavyFovPunchValueText->SetText(FText::FromString(FString::Printf(TEXT("%.1f°"), Tuning.HeavyFovPunchDeg)));
    }

    if (DelayedLaunchToggleText)
    {
        DelayedLaunchToggleText->SetText(FText::FromString(
            Tuning.bEnableDelayedLaunch ? TEXT("开启 (吃重后飞)") : TEXT("关闭 (立即飞)")));
    }

    if (DelayedLaunchToggleButton)
    {
        if (Tuning.bEnableDelayedLaunch)
        {
            ApplyFlatButtonColors(
                DelayedLaunchToggleButton,
                FLinearColor(0.12f, 0.24f, 0.16f, 0.96f),
                FLinearColor(0.18f, 0.36f, 0.22f, 0.98f),
                FLinearColor(0.24f, 0.46f, 0.28f, 1.0f),
                FMargin(8.f, 4.f));
        }
        else
        {
            ApplyFlatButtonColors(
                DelayedLaunchToggleButton,
                FLinearColor(0.22f, 0.14f, 0.14f, 0.96f),
                FLinearColor(0.34f, 0.20f, 0.20f, 0.98f),
                FLinearColor(0.46f, 0.26f, 0.26f, 1.0f),
                FMargin(8.f, 4.f));
        }
    }
}

void UPoyingHitFeelDebugWidget::ApplyPreset(const FPoyingHitFeelTuning& Preset, const FText& PresetFeedback)
{
    if (UPoyingCombatComponent* CombatComp = ResolveTargetCombatComponent())
    {
        CombatComp->SetHitFeelTuning(Preset);
    }
    else
    {
        FallbackTuning = Preset;
    }
    RefreshDisplay();
    SetStatusFeedback(PresetFeedback, FLinearColor(0.96f, 0.84f, 0.44f, 1.0f));
}

void UPoyingHitFeelDebugWidget::SetStatusFeedback(const FText& Message, const FLinearColor& Color)
{
    if (StatusFeedbackText)
    {
        StatusFeedbackText->SetText(Message);
        StatusFeedbackText->SetColorAndOpacity(FSlateColor(Color));
    }
}

void UPoyingHitFeelDebugWidget::OnPresetHeavyGuandaoClicked()
{
    ApplyPreset(FPoyingHitFeelTuning::MakeHeavyGuandaoPreset(), FText::FromString(TEXT("已切换预设：写实重刀")));
}

void UPoyingHitFeelDebugWidget::OnPresetSwiftSlashClicked()
{
    ApplyPreset(FPoyingHitFeelTuning::MakeSwiftSlashPreset(), FText::FromString(TEXT("已切换预设：疾风快斩")));
}

void UPoyingHitFeelDebugWidget::OnPresetCinematicBrutalClicked()
{
    ApplyPreset(FPoyingHitFeelTuning::MakeCinematicBrutalPreset(), FText::FromString(TEXT("已切换预设：极致重击")));
}

void UPoyingHitFeelDebugWidget::OnLightWindupDecClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.LightWindupRate = FMath::Clamp(Tuning.LightWindupRate - kStepLightWindup, kMinLightWindup, kMaxLightWindup);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnLightWindupIncClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.LightWindupRate = FMath::Clamp(Tuning.LightWindupRate + kStepLightWindup, kMinLightWindup, kMaxLightWindup);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnLightActiveDecClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.LightActiveRate = FMath::Clamp(Tuning.LightActiveRate - kStepLightActive, kMinLightActive, kMaxLightActive);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnLightActiveIncClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.LightActiveRate = FMath::Clamp(Tuning.LightActiveRate + kStepLightActive, kMinLightActive, kMaxLightActive);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnLightRecoveryDecClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.LightRecoveryRate = FMath::Clamp(Tuning.LightRecoveryRate - kStepLightRecovery, kMinLightRecovery, kMaxLightRecovery);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnLightRecoveryIncClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.LightRecoveryRate = FMath::Clamp(Tuning.LightRecoveryRate + kStepLightRecovery, kMinLightRecovery, kMaxLightRecovery);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnHeavyActiveDecClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.HeavyActiveRate = FMath::Clamp(Tuning.HeavyActiveRate - kStepHeavyActive, kMinHeavyActive, kMaxHeavyActive);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnHeavyActiveIncClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.HeavyActiveRate = FMath::Clamp(Tuning.HeavyActiveRate + kStepHeavyActive, kMinHeavyActive, kMaxHeavyActive);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnLightHitStopDecClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.LightHitStopMs = FMath::Clamp(Tuning.LightHitStopMs - kStepLightHitStop, kMinLightHitStop, kMaxLightHitStop);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnLightHitStopIncClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.LightHitStopMs = FMath::Clamp(Tuning.LightHitStopMs + kStepLightHitStop, kMinLightHitStop, kMaxLightHitStop);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnHeavyHitStopDecClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.HeavyHitStopMs = FMath::Clamp(Tuning.HeavyHitStopMs - kStepHeavyHitStop, kMinHeavyHitStop, kMaxHeavyHitStop);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnHeavyHitStopIncClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.HeavyHitStopMs = FMath::Clamp(Tuning.HeavyHitStopMs + kStepHeavyHitStop, kMinHeavyHitStop, kMaxHeavyHitStop);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnEnemyMicroShakeDecClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.EnemyMicroShakeCm = FMath::Clamp(Tuning.EnemyMicroShakeCm - kStepMicroShakeCm, kMinMicroShakeCm, kMaxMicroShakeCm);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnEnemyMicroShakeIncClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.EnemyMicroShakeCm = FMath::Clamp(Tuning.EnemyMicroShakeCm + kStepMicroShakeCm, kMinMicroShakeCm, kMaxMicroShakeCm);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnHeavyFovPunchDecClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.HeavyFovPunchDeg = FMath::Clamp(Tuning.HeavyFovPunchDeg - kStepFovPunchDeg, kMinFovPunchDeg, kMaxFovPunchDeg);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnHeavyFovPunchIncClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.HeavyFovPunchDeg = FMath::Clamp(Tuning.HeavyFovPunchDeg + kStepFovPunchDeg, kMinFovPunchDeg, kMaxFovPunchDeg);
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnToggleDelayedLaunchClicked()
{
    FPoyingHitFeelTuning& Tuning = ResolveTargetCombatComponent() ? ResolveTargetCombatComponent()->GetMutableHitFeelTuning() : FallbackTuning;
    Tuning.bEnableDelayedLaunch = !Tuning.bEnableDelayedLaunch;
    RefreshDisplay();
}

void UPoyingHitFeelDebugWidget::OnExportLogClicked()
{
    const FPoyingHitFeelTuning& T = GetDisplayTuning();
    UE_LOG(
        LogTemp,
        Display,
        TEXT("[POYING_HITFEEL_EXPORT] Light=(W=%.2f A=%.2f R=%.2f) Heavy=(W=%.2f A=%.2f R=%.2f) HitStop=(L=%.0fms H=%.0fms M=%.0fms) Shake=%.1fcm FOV=%.1fdeg DelayedLaunch=%d"),
        T.LightWindupRate,
        T.LightActiveRate,
        T.LightRecoveryRate,
        T.HeavyWindupRate,
        T.HeavyActiveRate,
        T.HeavyRecoveryRate,
        T.LightHitStopMs,
        T.HeavyHitStopMs,
        T.MusouHitStopMs,
        T.EnemyMicroShakeCm,
        T.HeavyFovPunchDeg,
        T.bEnableDelayedLaunch ? 1 : 0);

    SetStatusFeedback(FText::FromString(TEXT("已导出到 Saved/Logs/Poying.log")), FLinearColor(0.54f, 0.96f, 0.62f, 1.0f));
}

void UPoyingHitFeelDebugWidget::OnClosePanelClicked()
{
    SetVisibility(ESlateVisibility::Collapsed);

    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->SetShowMouseCursor(false);
        const FInputModeGameOnly InputMode;
        PC->SetInputMode(InputMode);
    }
}
