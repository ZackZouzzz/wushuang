#include "UI/PoyingVfxDebugWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingVfxComponent.h"
#include "Combat/PoyingVfxPoolSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SlateWrapperTypes.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Styling/SlateTypes.h"

namespace
{
    constexpr float kPanelWidthPx = 340.f;
    constexpr float kMinRadiusScale = 0.5f;
    constexpr float kMaxRadiusScale = 2.0f;
    constexpr float kStepRadiusScale = 0.1f;

    constexpr float kMinAngleDeg = 60.f;
    constexpr float kMaxAngleDeg = 360.f;
    constexpr float kStepAngleDeg = 20.f;

    constexpr float kMinWidthCm = 40.f;
    constexpr float kMaxWidthCm = 180.f;
    constexpr float kStepWidthCm = 15.f;

    constexpr float kMinEmissive = 1.0f;
    constexpr float kMaxEmissive = 8.0f;
    constexpr float kStepEmissive = 0.5f;

    constexpr float kMinLifetimeSec = 0.12f;
    constexpr float kMaxLifetimeSec = 0.60f;
    constexpr float kStepLifetimeSec = 0.04f;

    struct FVfxLightingPreset
    {
        const TCHAR* DisplayName;
        float Intensity;
        FLinearColor LightColor;
        FLinearColor ButtonNormalColor;
        FLinearColor ButtonHoveredColor;
        FLinearColor ButtonPressedColor;
        FLinearColor ButtonTextColor;
    };

    constexpr int32 kLightingPresetCount = 3;
    const FVfxLightingPreset kLightingPresets[kLightingPresetCount] =
    {
        {
            TEXT("冷月暗棚"),
            1.2f,
            FLinearColor(0.55f, 0.68f, 0.95f, 1.0f),
            FLinearColor(0.09f, 0.14f, 0.24f, 0.96f),
            FLinearColor(0.14f, 0.22f, 0.36f, 0.98f),
            FLinearColor(0.18f, 0.30f, 0.48f, 1.0f),
            FLinearColor(0.76f, 0.88f, 1.0f, 1.0f)
        },
        {
            TEXT("黄昏逆光"),
            2.6f,
            FLinearColor(1.0f, 0.62f, 0.34f, 1.0f),
            FLinearColor(0.28f, 0.16f, 0.08f, 0.96f),
            FLinearColor(0.42f, 0.24f, 0.10f, 0.98f),
            FLinearColor(0.54f, 0.30f, 0.12f, 1.0f),
            FLinearColor(1.0f, 0.86f, 0.66f, 1.0f)
        },
        {
            TEXT("正午强光"),
            4.0f,
            FLinearColor(1.0f, 0.97f, 0.90f, 1.0f),
            FLinearColor(0.24f, 0.22f, 0.16f, 0.96f),
            FLinearColor(0.36f, 0.33f, 0.22f, 0.98f),
            FLinearColor(0.46f, 0.42f, 0.28f, 1.0f),
            FLinearColor(1.0f, 0.98f, 0.88f, 1.0f)
        }
    };

    void StyleInspectorText(UTextBlock* TextWidget, int32 FontSize, bool bBold, const FLinearColor& Color, ETextJustify::Type Justification = ETextJustify::Left)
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

    void AddSectionHeading(UWidgetTree* WidgetTree, UVerticalBox* ParentBox, const FName& Name, const FText& Title)
    {
        if (!WidgetTree || !ParentBox)
        {
            return;
        }

        if (UTextBlock* Heading = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name))
        {
            StyleInspectorText(Heading, 12, true, FLinearColor(0.42f, 0.88f, 0.86f, 0.98f), ETextJustify::Left);
            Heading->SetText(Title);
            if (UVerticalBoxSlot* Slot = ParentBox->AddChildToVerticalBox(Heading))
            {
                Slot->SetHorizontalAlignment(HAlign_Fill);
                Slot->SetPadding(FMargin(0.f, 8.f, 0.f, 4.f));
            }
        }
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
                Line->SetBrushColor(FLinearColor(0.24f, 0.56f, 0.58f, 0.55f));
                Box->SetContent(Line);
            }
            if (UVerticalBoxSlot* Slot = ParentBox->AddChildToVerticalBox(Box))
            {
                Slot->SetHorizontalAlignment(HAlign_Fill);
                Slot->SetPadding(FMargin(0.f, 4.f, 0.f, 4.f));
            }
        }
    }

    UButton* CreateSmallStepButton(UWidgetTree* WidgetTree, const FName& ButtonName, const FText& SymbolText)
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

        ApplyFlatButtonColors(
            Button,
            FLinearColor(0.12f, 0.16f, 0.21f, 0.96f),
            FLinearColor(0.18f, 0.34f, 0.38f, 0.98f),
            FLinearColor(0.24f, 0.48f, 0.50f, 1.0f),
            FMargin(8.f, 2.f));

        const FName LabelName(*FString::Printf(TEXT("%s_Label"), *ButtonName.ToString()));
        if (UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), LabelName))
        {
            StyleInspectorText(Label, 13, true, FLinearColor(0.92f, 0.96f, 0.98f, 1.f), ETextJustify::Center);
            Label->SetText(SymbolText);
            Button->SetContent(Label);
        }

        return Button;
    }

    struct FParamRowWidgets
    {
        UButton* DecButton = nullptr;
        UButton* IncButton = nullptr;
        UTextBlock* ValueText = nullptr;
    };

    FParamRowWidgets CreateParameterRow(
        UWidgetTree* WidgetTree,
        UVerticalBox* ParentBox,
        const FName& RowBaseName,
        const FText& LabelText)
    {
        FParamRowWidgets Result;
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
            StyleInspectorText(Title, 12, false, FLinearColor(0.86f, 0.90f, 0.92f, 0.96f), ETextJustify::Left);
            Title->SetText(LabelText);
            if (UHorizontalBoxSlot* TitleSlot = Row->AddChildToHorizontalBox(Title))
            {
                TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                TitleSlot->SetVerticalAlignment(VAlign_Center);
                TitleSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
            }
        }

        const FName DecName(*FString::Printf(TEXT("%s_Dec"), *RowBaseName.ToString()));
        Result.DecButton = CreateSmallStepButton(WidgetTree, DecName, NSLOCTEXT("PoyingVfxDebug", "Minus", "-"));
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
            ValueBox->SetWidthOverride(68.f);
            const FName ValueName(*FString::Printf(TEXT("%s_Value"), *RowBaseName.ToString()));
            Result.ValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), ValueName);
            if (Result.ValueText)
            {
                StyleInspectorText(Result.ValueText, 12, true, FLinearColor(0.98f, 0.86f, 0.44f, 1.f), ETextJustify::Center);
                ValueBox->SetContent(Result.ValueText);
            }
            if (UHorizontalBoxSlot* ValSlot = Row->AddChildToHorizontalBox(ValueBox))
            {
                ValSlot->SetVerticalAlignment(VAlign_Center);
                ValSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
            }
        }

        const FName IncName(*FString::Printf(TEXT("%s_Inc"), *RowBaseName.ToString()));
        Result.IncButton = CreateSmallStepButton(WidgetTree, IncName, NSLOCTEXT("PoyingVfxDebug", "Plus", "+"));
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
            RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
        }

        return Result;
    }

    UButton* CreateLayerToggleButton(
        UWidgetTree* WidgetTree,
        UVerticalBox* ParentBox,
        const FName& ButtonName,
        UTextBlock** OutLabel)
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

        const FName LabelName(*FString::Printf(TEXT("%s_Label"), *ButtonName.ToString()));
        if (UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), LabelName))
        {
            StyleInspectorText(Label, 12, true, FLinearColor(0.92f, 0.96f, 0.94f, 1.f), ETextJustify::Left);
            Button->SetContent(Label);
            if (OutLabel)
            {
                *OutLabel = Label;
            }
        }

        if (UVerticalBoxSlot* Slot = ParentBox->AddChildToVerticalBox(Button))
        {
            Slot->SetHorizontalAlignment(HAlign_Fill);
            Slot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
        }

        return Button;
    }

    UButton* CreateActionButton(
        UWidgetTree* WidgetTree,
        const FName& ButtonName,
        const FText& LabelText,
        const FLinearColor& NormalColor,
        const FLinearColor& HoveredColor,
        const FLinearColor& PressedColor,
        const FLinearColor& TextColor)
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

        ApplyFlatButtonColors(Button, NormalColor, HoveredColor, PressedColor, FMargin(8.f, 6.f));

        const FName LabelName(*FString::Printf(TEXT("%s_Label"), *ButtonName.ToString()));
        if (UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), LabelName))
        {
            StyleInspectorText(Label, 12, true, TextColor, ETextJustify::Center);
            Label->SetText(LabelText);
            Button->SetContent(Label);
        }

        return Button;
    }

    void UpdateLayerButtonVisual(UButton* Button, UTextBlock* Label, bool bEnabled, const TCHAR* LayerTitle)
    {
        if (Button)
        {
            if (bEnabled)
            {
                ApplyFlatButtonColors(
                    Button,
                    FLinearColor(0.08f, 0.24f, 0.25f, 0.95f),
                    FLinearColor(0.12f, 0.34f, 0.35f, 0.98f),
                    FLinearColor(0.16f, 0.42f, 0.42f, 1.0f),
                    FMargin(10.f, 5.f));
            }
            else
            {
                ApplyFlatButtonColors(
                    Button,
                    FLinearColor(0.13f, 0.13f, 0.16f, 0.90f),
                    FLinearColor(0.20f, 0.18f, 0.22f, 0.95f),
                    FLinearColor(0.26f, 0.22f, 0.26f, 1.0f),
                    FMargin(10.f, 5.f));
            }
        }

        if (Label)
        {
            const FString TextStr = FString::Printf(TEXT("[%s] %s"), bEnabled ? TEXT("开") : TEXT("关"), LayerTitle);
            Label->SetText(FText::FromString(TextStr));
            Label->SetColorAndOpacity(FSlateColor(bEnabled
                ? FLinearColor(0.76f, 0.98f, 0.94f, 1.f)
                : FLinearColor(0.58f, 0.60f, 0.64f, 0.95f)));
        }
    }
}

FPoyingVfxDebugOverrides UPoyingVfxDebugWidget::MakeDefaultOverrides()
{
    FPoyingVfxDebugOverrides Defaults;
    Defaults.bOverrideEnabled = false;
    Defaults.RadiusScale = 1.0f;
    Defaults.AngleOverrideDeg = 140.f;
    Defaults.WidthOverrideCm = 90.f;
    Defaults.EmissiveOverride = 3.0f;
    Defaults.LifetimeOverrideSec = 0.28f;
    Defaults.bShowBodyLayer = true;
    Defaults.bShowEdgeLayer = true;
    Defaults.bShowHighlightLayer = true;
    Defaults.bShowNoiseLayer = true;
    return Defaults;
}

void UPoyingVfxDebugWidget::BindTargetVfxComponent(UPoyingVfxComponent* InVfxComponent)
{
    TargetVfxComponent = InVfxComponent;
    bInitializedOverrides = false;
    SyncFromTargetOrDefaults();
    RefreshDisplay();
}

TSharedRef<SWidget> UPoyingVfxDebugWidget::RebuildWidget()
{
    if (WidgetTree && WidgetTree->RootWidget == nullptr)
    {
        BuildDefaultLayout();
    }
    SyncFromTargetOrDefaults();
    RefreshDisplay();
    return Super::RebuildWidget();
}

void UPoyingVfxDebugWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    UpdateVfxPoolTelemetry(false);
}

void UPoyingVfxDebugWidget::BuildDefaultLayout()
{
    UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("VfxDebugRootCanvas"));
    if (!RootCanvas)
    {
        return;
    }
    WidgetTree->RootWidget = RootCanvas;

    USizeBox* PanelSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("VfxDebugPanelSizeBox"));
    if (!PanelSizeBox)
    {
        return;
    }
    PanelSizeBox->SetWidthOverride(kPanelWidthPx);

    if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(PanelSizeBox))
    {
        PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
        PanelSlot->SetAlignment(FVector2D(0.f, 0.f));
        PanelSlot->SetPosition(FVector2D(18.f, 24.f));
        PanelSlot->SetAutoSize(true);
    }

    UBorder* OuterFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VfxDebugOuterFrame"));
    if (!OuterFrame)
    {
        return;
    }
    OuterFrame->SetBrushColor(FLinearColor(0.24f, 0.64f, 0.66f, 0.85f));
    OuterFrame->SetPadding(FMargin(1.5f));
    PanelSizeBox->SetContent(OuterFrame);

    UBorder* PanelSurface = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VfxDebugPanelSurface"));
    if (!PanelSurface)
    {
        return;
    }
    PanelSurface->SetBrushColor(FLinearColor(0.05f, 0.07f, 0.10f, 0.88f));
    PanelSurface->SetPadding(FMargin(14.f, 12.f));
    OuterFrame->SetContent(PanelSurface);

    UVerticalBox* MainColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("VfxDebugMainColumn"));
    if (!MainColumn)
    {
        return;
    }
    PanelSurface->SetContent(MainColumn);

    // Header row
    if (UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("VfxDebugHeaderRow")))
    {
        if (UTextBlock* HeaderTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VfxDebugHeaderTitle")))
        {
            StyleInspectorText(HeaderTitle, 15, true, FLinearColor(0.96f, 0.84f, 0.42f, 1.f), ETextJustify::Left);
            HeaderTitle->SetText(NSLOCTEXT("PoyingVfxDebug", "Title", "青龙刀光 · VFX 调试器 (F8)"));
            if (UHorizontalBoxSlot* TitleSlot = HeaderRow->AddChildToHorizontalBox(HeaderTitle))
            {
                TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                TitleSlot->SetVerticalAlignment(VAlign_Center);
            }
        }

        StatusBadgeText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VfxDebugStatusBadge"));
        if (StatusBadgeText)
        {
            StyleInspectorText(StatusBadgeText, 11, true, FLinearColor(0.60f, 0.72f, 0.76f, 0.95f), ETextJustify::Right);
            if (UHorizontalBoxSlot* BadgeSlot = HeaderRow->AddChildToHorizontalBox(StatusBadgeText))
            {
                BadgeSlot->SetVerticalAlignment(VAlign_Center);
            }
        }

        if (UVerticalBoxSlot* HeaderSlot = MainColumn->AddChildToVerticalBox(HeaderRow))
        {
            HeaderSlot->SetHorizontalAlignment(HAlign_Fill);
            HeaderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
        }
    }

    // Live VFX pool telemetry row
    PoolTelemetryText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VfxDebugPoolTelemetry"));
    if (PoolTelemetryText)
    {
        StyleInspectorText(PoolTelemetryText, 11, true, FLinearColor(0.56f, 0.92f, 0.88f, 0.96f), ETextJustify::Left);
        PoolTelemetryText->SetText(FText::FromString(TEXT("活跃特效池: 0 / 0")));
        if (UVerticalBoxSlot* TelemetrySlot = MainColumn->AddChildToVerticalBox(PoolTelemetryText))
        {
            TelemetrySlot->SetHorizontalAlignment(HAlign_Fill);
            TelemetrySlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
        }
    }

    AddThinDivider(WidgetTree, MainColumn, TEXT("VfxDebugDividerTop"));

    // Section 1: Live parameter controls
    AddSectionHeading(WidgetTree, MainColumn, TEXT("VfxDebugParamsHeading"), NSLOCTEXT("PoyingVfxDebug", "ParamsHeading", "实时参数覆盖"));

    {
        const FParamRowWidgets Row = CreateParameterRow(WidgetTree, MainColumn, TEXT("VfxRowRadius"), NSLOCTEXT("PoyingVfxDebug", "RadiusLabel", "刀光半径缩放"));
        RadiusValueText = Row.ValueText;
        if (Row.DecButton) Row.DecButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnRadiusDecClicked);
        if (Row.IncButton) Row.IncButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnRadiusIncClicked);
    }
    {
        const FParamRowWidgets Row = CreateParameterRow(WidgetTree, MainColumn, TEXT("VfxRowAngle"), NSLOCTEXT("PoyingVfxDebug", "AngleLabel", "扇形角度"));
        AngleValueText = Row.ValueText;
        if (Row.DecButton) Row.DecButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnAngleDecClicked);
        if (Row.IncButton) Row.IncButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnAngleIncClicked);
    }
    {
        const FParamRowWidgets Row = CreateParameterRow(WidgetTree, MainColumn, TEXT("VfxRowWidth"), NSLOCTEXT("PoyingVfxDebug", "WidthLabel", "刀光宽度"));
        WidthValueText = Row.ValueText;
        if (Row.DecButton) Row.DecButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnWidthDecClicked);
        if (Row.IncButton) Row.IncButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnWidthIncClicked);
    }
    {
        const FParamRowWidgets Row = CreateParameterRow(WidgetTree, MainColumn, TEXT("VfxRowEmissive"), NSLOCTEXT("PoyingVfxDebug", "EmissiveLabel", "自发光亮度"));
        EmissiveValueText = Row.ValueText;
        if (Row.DecButton) Row.DecButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnEmissiveDecClicked);
        if (Row.IncButton) Row.IncButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnEmissiveIncClicked);
    }
    {
        const FParamRowWidgets Row = CreateParameterRow(WidgetTree, MainColumn, TEXT("VfxRowLifetime"), NSLOCTEXT("PoyingVfxDebug", "LifetimeLabel", "生命周期"));
        LifetimeValueText = Row.ValueText;
        if (Row.DecButton) Row.DecButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnLifetimeDecClicked);
        if (Row.IncButton) Row.IncButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnLifetimeIncClicked);
    }

    AddThinDivider(WidgetTree, MainColumn, TEXT("VfxDebugDividerMid1"));

    // Section 2: 4 Material Layer Toggles
    AddSectionHeading(WidgetTree, MainColumn, TEXT("VfxDebugLayersHeading"), NSLOCTEXT("PoyingVfxDebug", "LayersHeading", "材质分层开关"));

    UTextBlock* TempLabel = nullptr;
    BodyLayerButton = CreateLayerToggleButton(WidgetTree, MainColumn, TEXT("VfxLayerBodyBtn"), &TempLabel);
    BodyLayerText = TempLabel;
    if (BodyLayerButton) BodyLayerButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnToggleBodyLayerClicked);

    TempLabel = nullptr;
    EdgeLayerButton = CreateLayerToggleButton(WidgetTree, MainColumn, TEXT("VfxLayerEdgeBtn"), &TempLabel);
    EdgeLayerText = TempLabel;
    if (EdgeLayerButton) EdgeLayerButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnToggleEdgeLayerClicked);

    TempLabel = nullptr;
    HighlightLayerButton = CreateLayerToggleButton(WidgetTree, MainColumn, TEXT("VfxLayerHighlightBtn"), &TempLabel);
    HighlightLayerText = TempLabel;
    if (HighlightLayerButton) HighlightLayerButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnToggleHighlightLayerClicked);

    TempLabel = nullptr;
    NoiseLayerButton = CreateLayerToggleButton(WidgetTree, MainColumn, TEXT("VfxLayerNoiseBtn"), &TempLabel);
    NoiseLayerText = TempLabel;
    if (NoiseLayerButton) NoiseLayerButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnToggleNoiseLayerClicked);

    AddThinDivider(WidgetTree, MainColumn, TEXT("VfxDebugDividerMid2"));

    // Section 3: 6 One-Click Guan Yu Skill Preview Buttons (3 rows x 2 columns)
    AddSectionHeading(WidgetTree, MainColumn, TEXT("VfxDebugPreviewHeading"), NSLOCTEXT("PoyingVfxDebug", "PreviewHeading", "关羽招式一键预览"));

    auto AddSkillPairRow = [this, MainColumn](
        const FName& RowName,
        const FName& LeftBtnName,
        const FText& LeftText,
        const FName& RightBtnName,
        const FText& RightText,
        bool bRightMusouAccent,
        UButton*& OutLeftBtn,
        UButton*& OutRightBtn)
    {
        OutLeftBtn = nullptr;
        OutRightBtn = nullptr;

        UHorizontalBox* PairRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), RowName);
        if (!PairRow)
        {
            return;
        }

        OutLeftBtn = CreateActionButton(
            WidgetTree,
            LeftBtnName,
            LeftText,
            FLinearColor(0.11f, 0.16f, 0.21f, 0.96f),
            FLinearColor(0.16f, 0.30f, 0.36f, 0.98f),
            FLinearColor(0.22f, 0.44f, 0.48f, 1.0f),
            FLinearColor(0.92f, 0.95f, 0.96f, 1.f));
        if (OutLeftBtn)
        {
            if (UHorizontalBoxSlot* LeftSlot = PairRow->AddChildToHorizontalBox(OutLeftBtn))
            {
                LeftSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                LeftSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
            }
        }

        const FLinearColor RightNormal = bRightMusouAccent
            ? FLinearColor(0.32f, 0.14f, 0.08f, 0.98f)
            : FLinearColor(0.11f, 0.16f, 0.21f, 0.96f);
        const FLinearColor RightHover = bRightMusouAccent
            ? FLinearColor(0.50f, 0.24f, 0.10f, 1.0f)
            : FLinearColor(0.16f, 0.30f, 0.36f, 0.98f);
        const FLinearColor RightPress = bRightMusouAccent
            ? FLinearColor(0.64f, 0.32f, 0.12f, 1.0f)
            : FLinearColor(0.22f, 0.44f, 0.48f, 1.0f);
        const FLinearColor RightTextColor = bRightMusouAccent
            ? FLinearColor(1.0f, 0.92f, 0.64f, 1.f)
            : FLinearColor(0.92f, 0.95f, 0.96f, 1.f);

        OutRightBtn = CreateActionButton(
            WidgetTree,
            RightBtnName,
            RightText,
            RightNormal,
            RightHover,
            RightPress,
            RightTextColor);
        if (OutRightBtn)
        {
            if (UHorizontalBoxSlot* RightSlot = PairRow->AddChildToHorizontalBox(OutRightBtn))
            {
                RightSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                RightSlot->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
            }
        }

        if (UVerticalBoxSlot* PairSlot = MainColumn->AddChildToVerticalBox(PairRow))
        {
            PairSlot->SetHorizontalAlignment(HAlign_Fill);
            PairSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
        }
    };

    UButton* PreviewLightBtn = nullptr;
    UButton* PreviewReturnBtn = nullptr;
    AddSkillPairRow(
        TEXT("VfxSkillRow1"),
        TEXT("VfxPreviewLightBtn"),
        NSLOCTEXT("PoyingVfxDebug", "PreviewN1", "N1 横扫"),
        TEXT("VfxPreviewReturnBtn"),
        NSLOCTEXT("PoyingVfxDebug", "PreviewN2", "N2 反手斜斩"),
        false,
        PreviewLightBtn,
        PreviewReturnBtn);
    if (PreviewLightBtn) PreviewLightBtn->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnPreviewLightClicked);
    if (PreviewReturnBtn) PreviewReturnBtn->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnPreviewReturnClicked);

    UButton* PreviewWhirlBtn = nullptr;
    UButton* PreviewSweepBtn = nullptr;
    AddSkillPairRow(
        TEXT("VfxSkillRow2"),
        TEXT("VfxPreviewWhirlBtn"),
        NSLOCTEXT("PoyingVfxDebug", "PreviewN3", "N3 回旋斩"),
        TEXT("VfxPreviewSweepBtn"),
        NSLOCTEXT("PoyingVfxDebug", "PreviewC1", "C1 青龙破地"),
        false,
        PreviewWhirlBtn,
        PreviewSweepBtn);
    if (PreviewWhirlBtn) PreviewWhirlBtn->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnPreviewWhirlClicked);
    if (PreviewSweepBtn) PreviewSweepBtn->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnPreviewSweepClicked);

    UButton* PreviewLiftBtn = nullptr;
    UButton* PreviewMusouBtn = nullptr;
    AddSkillPairRow(
        TEXT("VfxSkillRow3"),
        TEXT("VfxPreviewLiftBtn"),
        NSLOCTEXT("PoyingVfxDebug", "PreviewC2", "C2 青龙断空"),
        TEXT("VfxPreviewMusouBtn"),
        NSLOCTEXT("PoyingVfxDebug", "PreviewMusou", "无双 · 青龙震天下"),
        true,
        PreviewLiftBtn,
        PreviewMusouBtn);
    if (PreviewLiftBtn) PreviewLiftBtn->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnPreviewLiftClicked);
    if (PreviewMusouBtn) PreviewMusouBtn->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnPreviewMusouClicked);

    // Lighting environment preset switcher
    LightingPresetButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("VfxLightingPresetBtn"));
    if (LightingPresetButton)
    {
        ApplyFlatButtonColors(
            LightingPresetButton,
            FLinearColor(0.11f, 0.16f, 0.22f, 0.96f),
            FLinearColor(0.18f, 0.28f, 0.38f, 0.98f),
            FLinearColor(0.24f, 0.36f, 0.48f, 1.0f),
            FMargin(10.f, 6.f));

        LightingPresetText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VfxLightingPresetBtn_Label"));
        if (LightingPresetText)
        {
            StyleInspectorText(LightingPresetText, 12, true, FLinearColor(0.90f, 0.95f, 1.0f, 1.f), ETextJustify::Center);
            LightingPresetText->SetText(NSLOCTEXT("PoyingVfxDebug", "LightingPresetDefault", "光照环境切换"));
            LightingPresetButton->SetContent(LightingPresetText);
        }

        LightingPresetButton->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnCycleLightingPresetClicked);
        if (UVerticalBoxSlot* LightSlot = MainColumn->AddChildToVerticalBox(LightingPresetButton))
        {
            LightSlot->SetHorizontalAlignment(HAlign_Fill);
            LightSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 2.f));
        }
    }

    AddThinDivider(WidgetTree, MainColumn, TEXT("VfxDebugDividerBottom"));

    // Footer buttons: Reset + Close
    if (UHorizontalBox* FooterRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("VfxDebugFooterRow")))
    {
        if (UButton* ResetBtn = CreateActionButton(
            WidgetTree,
            TEXT("VfxResetDefaultsBtn"),
            NSLOCTEXT("PoyingVfxDebug", "ResetDefaults", "重置默认"),
            FLinearColor(0.16f, 0.15f, 0.12f, 0.96f),
            FLinearColor(0.30f, 0.26f, 0.14f, 0.98f),
            FLinearColor(0.40f, 0.34f, 0.16f, 1.0f),
            FLinearColor(0.96f, 0.90f, 0.72f, 1.f)))
        {
            ResetBtn->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnResetDefaultsClicked);
            if (UHorizontalBoxSlot* ResetSlot = FooterRow->AddChildToHorizontalBox(ResetBtn))
            {
                ResetSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                ResetSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
            }
        }

        if (UButton* CloseBtn = CreateActionButton(
            WidgetTree,
            TEXT("VfxClosePanelBtn"),
            NSLOCTEXT("PoyingVfxDebug", "ClosePanel", "关闭 (F8)"),
            FLinearColor(0.24f, 0.10f, 0.11f, 0.96f),
            FLinearColor(0.40f, 0.14f, 0.15f, 0.98f),
            FLinearColor(0.52f, 0.18f, 0.18f, 1.0f),
            FLinearColor(0.98f, 0.86f, 0.84f, 1.f)))
        {
            CloseBtn->OnClicked.AddDynamic(this, &UPoyingVfxDebugWidget::OnClosePanelClicked);
            if (UHorizontalBoxSlot* CloseSlot = FooterRow->AddChildToHorizontalBox(CloseBtn))
            {
                CloseSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                CloseSlot->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
            }
        }

        if (UVerticalBoxSlot* FooterSlot = MainColumn->AddChildToVerticalBox(FooterRow))
        {
            FooterSlot->SetHorizontalAlignment(HAlign_Fill);
            FooterSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
        }
    }
}

UPoyingVfxComponent* UPoyingVfxDebugWidget::ResolveTargetVfxComponent()
{
    if (TargetVfxComponent.IsValid())
    {
        return TargetVfxComponent.Get();
    }

    if (APawn* OwningPawn = GetOwningPlayerPawn())
    {
        if (UPoyingVfxComponent* FoundComp = OwningPawn->FindComponentByClass<UPoyingVfxComponent>())
        {
            TargetVfxComponent = FoundComp;
            return FoundComp;
        }
    }

    return nullptr;
}

void UPoyingVfxDebugWidget::SyncFromTargetOrDefaults()
{
    if (bInitializedOverrides)
    {
        return;
    }

    CurrentOverrides = MakeDefaultOverrides();
    if (const UPoyingVfxComponent* VfxComp = ResolveTargetVfxComponent())
    {
        const FPoyingVfxDebugOverrides& Existing = VfxComp->GetDebugOverrides();
        CurrentOverrides.bOverrideEnabled = Existing.bOverrideEnabled;
        CurrentOverrides.bShowBodyLayer = Existing.bShowBodyLayer;
        CurrentOverrides.bShowEdgeLayer = Existing.bShowEdgeLayer;
        CurrentOverrides.bShowHighlightLayer = Existing.bShowHighlightLayer;
        CurrentOverrides.bShowNoiseLayer = Existing.bShowNoiseLayer;

        if (Existing.RadiusScale >= kMinRadiusScale)
        {
            CurrentOverrides.RadiusScale = FMath::Clamp(Existing.RadiusScale, kMinRadiusScale, kMaxRadiusScale);
        }
        if (Existing.AngleOverrideDeg >= kMinAngleDeg)
        {
            CurrentOverrides.AngleOverrideDeg = FMath::Clamp(Existing.AngleOverrideDeg, kMinAngleDeg, kMaxAngleDeg);
        }
        if (Existing.WidthOverrideCm >= kMinWidthCm)
        {
            CurrentOverrides.WidthOverrideCm = FMath::Clamp(Existing.WidthOverrideCm, kMinWidthCm, kMaxWidthCm);
        }
        if (Existing.EmissiveOverride >= kMinEmissive)
        {
            CurrentOverrides.EmissiveOverride = FMath::Clamp(Existing.EmissiveOverride, kMinEmissive, kMaxEmissive);
        }
        if (Existing.LifetimeOverrideSec >= kMinLifetimeSec)
        {
            CurrentOverrides.LifetimeOverrideSec = FMath::Clamp(Existing.LifetimeOverrideSec, kMinLifetimeSec, kMaxLifetimeSec);
        }
    }

    bInitializedOverrides = true;
}

void UPoyingVfxDebugWidget::ApplyCurrentOverrides()
{
    if (UPoyingVfxComponent* VfxComp = ResolveTargetVfxComponent())
    {
        VfxComp->SetDebugOverrides(CurrentOverrides);
    }
    RefreshDisplay();
}

void UPoyingVfxDebugWidget::RefreshDisplay()
{
    if (StatusBadgeText)
    {
        StatusBadgeText->SetText(CurrentOverrides.bOverrideEnabled
            ? NSLOCTEXT("PoyingVfxDebug", "OverrideActive", "覆盖中")
            : NSLOCTEXT("PoyingVfxDebug", "OverrideDefault", "默认"));
        StatusBadgeText->SetColorAndOpacity(FSlateColor(CurrentOverrides.bOverrideEnabled
            ? FLinearColor(0.38f, 0.96f, 0.78f, 1.f)
            : FLinearColor(0.60f, 0.68f, 0.72f, 0.92f)));
    }

    if (RadiusValueText)
    {
        RadiusValueText->SetText(FText::FromString(FString::Printf(TEXT("%.1fx"), CurrentOverrides.RadiusScale)));
    }
    if (AngleValueText)
    {
        AngleValueText->SetText(FText::FromString(FString::Printf(TEXT("%.0f°"), CurrentOverrides.AngleOverrideDeg)));
    }
    if (WidthValueText)
    {
        WidthValueText->SetText(FText::FromString(FString::Printf(TEXT("%.0f cm"), CurrentOverrides.WidthOverrideCm)));
    }
    if (EmissiveValueText)
    {
        EmissiveValueText->SetText(FText::FromString(FString::Printf(TEXT("%.1f"), CurrentOverrides.EmissiveOverride)));
    }
    if (LifetimeValueText)
    {
        LifetimeValueText->SetText(FText::FromString(FString::Printf(TEXT("%.2f s"), CurrentOverrides.LifetimeOverrideSec)));
    }

    UpdateLayerButtonVisual(BodyLayerButton.Get(), BodyLayerText.Get(), CurrentOverrides.bShowBodyLayer, TEXT("苍青能量主体 (Body)"));
    UpdateLayerButtonVisual(EdgeLayerButton.Get(), EdgeLayerText.Get(), CurrentOverrides.bShowEdgeLayer, TEXT("金色锋刃 (Edge)"));
    UpdateLayerButtonVisual(HighlightLayerButton.Get(), HighlightLayerText.Get(), CurrentOverrides.bShowHighlightLayer, TEXT("白色高光 (Highlight)"));
    UpdateLayerButtonVisual(NoiseLayerButton.Get(), NoiseLayerText.Get(), CurrentOverrides.bShowNoiseLayer, TEXT("流动噪声纹理 (Noise)"));

    if (LightingPresetButton && LightingPresetText)
    {
        if (CurrentLightingPresetIndex >= 0 && CurrentLightingPresetIndex < kLightingPresetCount)
        {
            const FVfxLightingPreset& Preset = kLightingPresets[CurrentLightingPresetIndex];
            ApplyFlatButtonColors(
                LightingPresetButton.Get(),
                Preset.ButtonNormalColor,
                Preset.ButtonHoveredColor,
                Preset.ButtonPressedColor,
                FMargin(10.f, 6.f));
            LightingPresetText->SetText(FText::FromString(FString::Printf(TEXT("光照环境切换 · %s"), Preset.DisplayName)));
            LightingPresetText->SetColorAndOpacity(FSlateColor(Preset.ButtonTextColor));
        }
        else
        {
            ApplyFlatButtonColors(
                LightingPresetButton.Get(),
                FLinearColor(0.11f, 0.16f, 0.22f, 0.96f),
                FLinearColor(0.18f, 0.28f, 0.38f, 0.98f),
                FLinearColor(0.24f, 0.36f, 0.48f, 1.0f),
                FMargin(10.f, 6.f));
            LightingPresetText->SetText(NSLOCTEXT("PoyingVfxDebug", "LightingPresetDefault", "光照环境切换"));
            LightingPresetText->SetColorAndOpacity(FSlateColor(FLinearColor(0.90f, 0.95f, 1.0f, 1.f)));
        }
    }

    UpdateVfxPoolTelemetry(true);
}

void UPoyingVfxDebugWidget::UpdateVfxPoolTelemetry(bool bForceRefresh)
{
    if (!PoolTelemetryText)
    {
        return;
    }

    int32 ActiveCount = 0;
    int32 PoolCapacity = 0;
    if (UWorld* World = GetWorld())
    {
        if (const UPoyingVfxPoolSubsystem* Pool = World->GetSubsystem<UPoyingVfxPoolSubsystem>())
        {
            ActiveCount = Pool->GetActiveVfxCount();
            PoolCapacity = Pool->GetPoolCapacity();
        }
    }

    if (!bForceRefresh && ActiveCount == LastDisplayedActiveVfxCount && PoolCapacity == LastDisplayedPoolCapacity)
    {
        return;
    }

    LastDisplayedActiveVfxCount = ActiveCount;
    LastDisplayedPoolCapacity = PoolCapacity;

    PoolTelemetryText->SetText(FText::FromString(FString::Printf(TEXT("活跃特效池: %d / %d"), ActiveCount, PoolCapacity)));

    const bool bNearCapacity = (PoolCapacity > 0 && ActiveCount >= (PoolCapacity * 3) / 4);
    PoolTelemetryText->SetColorAndOpacity(FSlateColor(bNearCapacity
        ? FLinearColor(1.0f, 0.72f, 0.32f, 1.f)
        : FLinearColor(0.56f, 0.92f, 0.88f, 0.96f)));
}

void UPoyingVfxDebugWidget::ApplyLightingPreset(int32 PresetIndex)
{
    const int32 ClampedIndex = ((PresetIndex % kLightingPresetCount) + kLightingPresetCount) % kLightingPresetCount;
    CurrentLightingPresetIndex = ClampedIndex;
    const FVfxLightingPreset& Preset = kLightingPresets[ClampedIndex];

    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<ADirectionalLight> It(World); It; ++It)
        {
            ADirectionalLight* DirLight = *It;
            if (!IsValid(DirLight))
            {
                continue;
            }

            if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>(DirLight->GetLightComponent()))
            {
                if (LightComp->Mobility != EComponentMobility::Movable)
                {
                    LightComp->SetMobility(EComponentMobility::Movable);
                }
                LightComp->SetIntensity(Preset.Intensity);
                LightComp->SetLightColor(Preset.LightColor);
            }
        }
    }

    RefreshDisplay();
}

void UPoyingVfxDebugWidget::AdjustRadiusScale(float Delta)
{
    SyncFromTargetOrDefaults();
    CurrentOverrides.bOverrideEnabled = true;
    CurrentOverrides.RadiusScale = FMath::Clamp(CurrentOverrides.RadiusScale + Delta, kMinRadiusScale, kMaxRadiusScale);
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::AdjustAngleDeg(float Delta)
{
    SyncFromTargetOrDefaults();
    CurrentOverrides.bOverrideEnabled = true;
    CurrentOverrides.AngleOverrideDeg = FMath::Clamp(CurrentOverrides.AngleOverrideDeg + Delta, kMinAngleDeg, kMaxAngleDeg);
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::AdjustWidthCm(float Delta)
{
    SyncFromTargetOrDefaults();
    CurrentOverrides.bOverrideEnabled = true;
    CurrentOverrides.WidthOverrideCm = FMath::Clamp(CurrentOverrides.WidthOverrideCm + Delta, kMinWidthCm, kMaxWidthCm);
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::AdjustEmissive(float Delta)
{
    SyncFromTargetOrDefaults();
    CurrentOverrides.bOverrideEnabled = true;
    CurrentOverrides.EmissiveOverride = FMath::Clamp(CurrentOverrides.EmissiveOverride + Delta, kMinEmissive, kMaxEmissive);
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::AdjustLifetimeSec(float Delta)
{
    SyncFromTargetOrDefaults();
    CurrentOverrides.bOverrideEnabled = true;
    CurrentOverrides.LifetimeOverrideSec = FMath::Clamp(CurrentOverrides.LifetimeOverrideSec + Delta, kMinLifetimeSec, kMaxLifetimeSec);
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::TriggerPreviewMove(EPoyingMoveType MoveType)
{
    if (UPoyingVfxComponent* VfxComp = ResolveTargetVfxComponent())
    {
        VfxComp->PreviewMoveVfx(MoveType);
    }
}

void UPoyingVfxDebugWidget::OnRadiusDecClicked()
{
    AdjustRadiusScale(-kStepRadiusScale);
}

void UPoyingVfxDebugWidget::OnRadiusIncClicked()
{
    AdjustRadiusScale(kStepRadiusScale);
}

void UPoyingVfxDebugWidget::OnAngleDecClicked()
{
    AdjustAngleDeg(-kStepAngleDeg);
}

void UPoyingVfxDebugWidget::OnAngleIncClicked()
{
    AdjustAngleDeg(kStepAngleDeg);
}

void UPoyingVfxDebugWidget::OnWidthDecClicked()
{
    AdjustWidthCm(-kStepWidthCm);
}

void UPoyingVfxDebugWidget::OnWidthIncClicked()
{
    AdjustWidthCm(kStepWidthCm);
}

void UPoyingVfxDebugWidget::OnEmissiveDecClicked()
{
    AdjustEmissive(-kStepEmissive);
}

void UPoyingVfxDebugWidget::OnEmissiveIncClicked()
{
    AdjustEmissive(kStepEmissive);
}

void UPoyingVfxDebugWidget::OnLifetimeDecClicked()
{
    AdjustLifetimeSec(-kStepLifetimeSec);
}

void UPoyingVfxDebugWidget::OnLifetimeIncClicked()
{
    AdjustLifetimeSec(kStepLifetimeSec);
}

void UPoyingVfxDebugWidget::OnToggleBodyLayerClicked()
{
    SyncFromTargetOrDefaults();
    CurrentOverrides.bOverrideEnabled = true;
    CurrentOverrides.bShowBodyLayer = !CurrentOverrides.bShowBodyLayer;
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::OnToggleEdgeLayerClicked()
{
    SyncFromTargetOrDefaults();
    CurrentOverrides.bOverrideEnabled = true;
    CurrentOverrides.bShowEdgeLayer = !CurrentOverrides.bShowEdgeLayer;
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::OnToggleHighlightLayerClicked()
{
    SyncFromTargetOrDefaults();
    CurrentOverrides.bOverrideEnabled = true;
    CurrentOverrides.bShowHighlightLayer = !CurrentOverrides.bShowHighlightLayer;
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::OnToggleNoiseLayerClicked()
{
    SyncFromTargetOrDefaults();
    CurrentOverrides.bOverrideEnabled = true;
    CurrentOverrides.bShowNoiseLayer = !CurrentOverrides.bShowNoiseLayer;
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::OnPreviewLightClicked()
{
    TriggerPreviewMove(EPoyingMoveType::Light);
}

void UPoyingVfxDebugWidget::OnPreviewReturnClicked()
{
    TriggerPreviewMove(EPoyingMoveType::Return);
}

void UPoyingVfxDebugWidget::OnPreviewWhirlClicked()
{
    TriggerPreviewMove(EPoyingMoveType::Whirl);
}

void UPoyingVfxDebugWidget::OnPreviewSweepClicked()
{
    TriggerPreviewMove(EPoyingMoveType::Sweep);
}

void UPoyingVfxDebugWidget::OnPreviewLiftClicked()
{
    TriggerPreviewMove(EPoyingMoveType::Lift);
}

void UPoyingVfxDebugWidget::OnPreviewMusouClicked()
{
    TriggerPreviewMove(EPoyingMoveType::Musou);
}

void UPoyingVfxDebugWidget::OnCycleLightingPresetClicked()
{
    const int32 NextPresetIndex = (CurrentLightingPresetIndex + 1) % kLightingPresetCount;
    ApplyLightingPreset(NextPresetIndex);
}

void UPoyingVfxDebugWidget::OnResetDefaultsClicked()
{
    CurrentOverrides = MakeDefaultOverrides();
    bInitializedOverrides = true;
    ApplyCurrentOverrides();
}

void UPoyingVfxDebugWidget::OnClosePanelClicked()
{
    if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(GetOwningPlayerPawn()))
    {
        Hero->ToggleVfxDebugPanel();
        return;
    }

    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->SetShowMouseCursor(false);
        const FInputModeGameOnly InputMode;
        PC->SetInputMode(InputMode);
    }
    RemoveFromParent();
}
