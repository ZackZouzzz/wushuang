#include "UI/PoyingMenuWidgets.h"
#include "AI/PoyingCrowdSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/CameraActor.h"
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
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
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
        bool bDangerAccent,
        UTextBlock** OutLabel = nullptr)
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
            if (OutLabel)
            {
                *OutLabel = Label;
            }
        }

        if (UVerticalBoxSlot* ButtonSlot = ParentBox->AddChildToVerticalBox(Button))
        {
            ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
            ButtonSlot->SetPadding(FMargin(0.f, 0.f, 0.f, BottomPadding));
        }

        return Button;
    }
}

TSharedRef<SWidget> UPoyingTitleWidget::RebuildWidget()
{
    if (WidgetTree && WidgetTree->RootWidget == nullptr)
    {
        BuildDefaultLayout();
    }
    return Super::RebuildWidget();
}

void UPoyingTitleWidget::BuildDefaultLayout()
{
    UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TitleRootCanvas"));
    if (!RootCanvas)
    {
        return;
    }
    WidgetTree->RootWidget = RootCanvas;

    // Left-aligned Chinese ink-and-gold vertical overlay strip (leaves right 65% open for the campfire camp scene)
    UBorder* LeftInkPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TitleLeftInkPanel"));
    if (!LeftInkPanel)
    {
        return;
    }
    LeftInkPanel->SetBrushColor(FLinearColor(0.03f, 0.03f, 0.05f, 0.80f));
    LeftInkPanel->SetHorizontalAlignment(HAlign_Fill);
    LeftInkPanel->SetVerticalAlignment(VAlign_Center);
    LeftInkPanel->SetPadding(FMargin(64.f, 72.f, 56.f, 72.f));

    if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(LeftInkPanel))
    {
        PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
        PanelSlot->SetOffsets(FMargin(0.f, 0.f, 540.f, 0.f));
    }

    // Thin vertical imperial gold accent line along the right edge of the ink panel
    if (UBorder* RightGoldEdge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TitleRightGoldEdge")))
    {
        RightGoldEdge->SetBrushColor(FLinearColor(0.80f, 0.63f, 0.25f, 0.78f));
        if (UCanvasPanelSlot* EdgeSlot = RootCanvas->AddChildToCanvas(RightGoldEdge))
        {
            EdgeSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
            EdgeSlot->SetOffsets(FMargin(540.f, 0.f, 2.f, 0.f));
        }
    }

    UVerticalBox* MenuColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TitleMenuColumn"));
    if (!MenuColumn)
    {
        return;
    }
    LeftInkPanel->SetContent(MenuColumn);

    if (UTextBlock* EyebrowText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleEyebrowText")))
    {
        StylePauseText(EyebrowText, 14, true, FLinearColor(0.82f, 0.68f, 0.34f, 0.90f));
        EyebrowText->SetJustification(ETextJustify::Left);
        EyebrowText->SetText(NSLOCTEXT("PoyingTitle", "Eyebrow", "建安年间 · 营门夜袭"));
        if (UVerticalBoxSlot* EyebrowSlot = MenuColumn->AddChildToVerticalBox(EyebrowText))
        {
            EyebrowSlot->SetHorizontalAlignment(HAlign_Left);
            EyebrowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
        }
    }

    if (UTextBlock* MainTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleMainHeading")))
    {
        StylePauseText(MainTitle, 64, true, FLinearColor(0.96f, 0.80f, 0.34f, 1.f));
        MainTitle->SetJustification(ETextJustify::Left);
        MainTitle->SetShadowOffset(FVector2D(2.5f, 2.5f));
        MainTitle->SetText(NSLOCTEXT("PoyingTitle", "MainTitle", "破  营"));
        if (UVerticalBoxSlot* TitleSlot = MenuColumn->AddChildToVerticalBox(MainTitle))
        {
            TitleSlot->SetHorizontalAlignment(HAlign_Left);
            TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
        }
    }

    if (UTextBlock* SubtitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleSubtitle")))
    {
        StylePauseText(SubtitleText, 18, false, FLinearColor(0.90f, 0.85f, 0.74f, 0.95f));
        SubtitleText->SetJustification(ETextJustify::Left);
        SubtitleText->SetText(NSLOCTEXT("PoyingTitle", "Subtitle", "三国无双动作试玩版 · UE 5.8"));
        if (UVerticalBoxSlot* SubSlot = MenuColumn->AddChildToVerticalBox(SubtitleText))
        {
            SubSlot->SetHorizontalAlignment(HAlign_Left);
            SubSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
        }
    }

    int32 LifetimeKOs = 0;
    int32 LifetimeBestCombo = 0;
    FString Ch1Rank = TEXT("-");
    FString Ch2Rank = TEXT("-");
    FString Ch3Rank = TEXT("-");
    if (const UPoyingSaveGame* CareerSave = UPoyingSaveGame::LoadOrCreate())
    {
        LifetimeKOs = CareerSave->TotalLifetimeKOs;
        LifetimeBestCombo = CareerSave->BestLifetimeCombo;
        Ch1Rank = CareerSave->GetRankForMap(TEXT("L_Ch1_Poying"));
        Ch2Rank = CareerSave->GetRankForMap(TEXT("L_Ch2_NightRaid"));
        Ch3Rank = CareerSave->GetRankForMap(TEXT("L_Ch3_HulaoPass"));
    }

    if (UBorder* CareerBannerBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TitleCareerBannerBorder")))
    {
        CareerBannerBorder->SetBrushColor(FLinearColor(0.14f, 0.11f, 0.05f, 0.86f));
        CareerBannerBorder->SetPadding(FMargin(12.f, 8.f));

        if (UTextBlock* CareerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleCareerRecordText")))
        {
            StylePauseText(CareerText, 14, true, FLinearColor(0.96f, 0.82f, 0.38f, 1.f));
            CareerText->SetJustification(ETextJustify::Left);
            CareerText->SetAutoWrapText(true);
            const FString CareerLine = FString::Printf(
                TEXT("生涯战功：总击破 %d 斩  |  最高连斩 %d  |  破营[%s]  乌巢[%s]  虎牢关[%s]"),
                LifetimeKOs,
                LifetimeBestCombo,
                *Ch1Rank,
                *Ch2Rank,
                *Ch3Rank);
            CareerText->SetText(FText::FromString(CareerLine));
            CareerBannerBorder->SetContent(CareerText);
        }

        if (UVerticalBoxSlot* CareerSlot = MenuColumn->AddChildToVerticalBox(CareerBannerBorder))
        {
            CareerSlot->SetHorizontalAlignment(HAlign_Fill);
            CareerSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
        }
    }

    if (USizeBox* DividerSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TitleDividerBox")))
    {
        DividerSizeBox->SetHeightOverride(2.f);
        if (UBorder* DividerLine = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TitleDividerLine")))
        {
            DividerLine->SetBrushColor(FLinearColor(0.80f, 0.63f, 0.25f, 0.72f));
            DividerSizeBox->SetContent(DividerLine);
        }
        if (UVerticalBoxSlot* DivSlot = MenuColumn->AddChildToVerticalBox(DividerSizeBox))
        {
            DivSlot->SetHorizontalAlignment(HAlign_Fill);
            DivSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 24.f));
        }
    }

    if (UBorder* GrandHulaoGoldFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StartGrandHulaoPassGoldFrame")))
    {
        GrandHulaoGoldFrame->SetBrushColor(FLinearColor(0.95f, 0.78f, 0.28f, 0.96f));
        GrandHulaoGoldFrame->SetPadding(FMargin(2.f));

        if (UButton* GrandHulaoBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("StartGrandHulaoPassButton")))
        {
            FButtonStyle GrandStyle = GrandHulaoBtn->GetStyle();
            GrandStyle.Normal.DrawAs = ESlateBrushDrawType::Box;
            GrandStyle.Normal.TintColor = FSlateColor(FLinearColor(0.42f, 0.09f, 0.07f, 0.98f));
            GrandStyle.Hovered.DrawAs = ESlateBrushDrawType::Box;
            GrandStyle.Hovered.TintColor = FSlateColor(FLinearColor(0.64f, 0.16f, 0.09f, 1.0f));
            GrandStyle.Pressed.DrawAs = ESlateBrushDrawType::Box;
            GrandStyle.Pressed.TintColor = FSlateColor(FLinearColor(0.76f, 0.24f, 0.10f, 1.0f));
            GrandStyle.NormalPadding = FMargin(16.f, 14.f);
            GrandStyle.PressedPadding = FMargin(16.f, 15.f, 16.f, 13.f);
            GrandHulaoBtn->SetStyle(GrandStyle);
            GrandHulaoBtn->SetBackgroundColor(FLinearColor::White);

            if (UTextBlock* GrandLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StartGrandHulaoPassButton_Label")))
            {
                StylePauseText(GrandLabel, 20, true, FLinearColor(1.0f, 0.92f, 0.64f, 1.0f));
                GrandLabel->SetText(NSLOCTEXT("PoyingTitle", "StartGrandHulaoPass", "史诗大战役 · 虎牢关之战 (600×800m)"));
                GrandHulaoBtn->SetContent(GrandLabel);
            }

            GrandHulaoBtn->OnClicked.AddDynamic(this, &UPoyingTitleWidget::OnStartGrandHulaoPassClicked);
            GrandHulaoGoldFrame->SetContent(GrandHulaoBtn);
        }

        if (UVerticalBoxSlot* GrandSlot = MenuColumn->AddChildToVerticalBox(GrandHulaoGoldFrame))
        {
            GrandSlot->SetHorizontalAlignment(HAlign_Fill);
            GrandSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
        }
    }

    if (UButton* CampaignBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuColumn,
        TEXT("StartCampaignButton"),
        NSLOCTEXT("PoyingTitle", "StartCampaign", "开始战役 · 第一章《破营》"),
        16.f,
        false))
    {
        CampaignBtn->OnClicked.AddDynamic(this, &UPoyingTitleWidget::OnStartCampaignClicked);
    }

    if (UButton* Ch2NightRaidBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuColumn,
        TEXT("StartCh2NightRaidButton"),
        NSLOCTEXT("PoyingTitle", "StartCh2NightRaid", "第二章 · 夜袭乌巢（月夜突袭）"),
        16.f,
        false))
    {
        Ch2NightRaidBtn->OnClicked.AddDynamic(this, &UPoyingTitleWidget::OnStartCh2NightRaidClicked);
    }

    if (UButton* Ch3HulaoPassBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuColumn,
        TEXT("StartCh3HulaoPassButton"),
        NSLOCTEXT("PoyingTitle", "StartCh3HulaoPass", "第三章 · 虎牢关死斗（雄关血战）"),
        16.f,
        false))
    {
        Ch3HulaoPassBtn->OnClicked.AddDynamic(this, &UPoyingTitleWidget::OnStartCh3HulaoPassClicked);
    }

    if (UButton* DrillBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuColumn,
        TEXT("StartDrillButton"),
        NSLOCTEXT("PoyingTitle", "StartDrill", "营门练刀场 / 30人围攻"),
        16.f,
        false))
    {
        DrillBtn->OnClicked.AddDynamic(this, &UPoyingTitleWidget::OnStartDrillClicked);
    }

    if (UButton* VfxTestLabBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuColumn,
        TEXT("StartVfxTestLabButton"),
        NSLOCTEXT("PoyingTitle", "StartVfxTestLab", "特效调试场 · 青龙偃月刀 VFX Lab (F8)"),
        16.f,
        false))
    {
        VfxTestLabBtn->OnClicked.AddDynamic(this, &UPoyingTitleWidget::OnStartVfxTestLabClicked);
    }

    if (UButton* QuitBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuColumn,
        TEXT("TitleQuitButton"),
        NSLOCTEXT("PoyingTitle", "QuitDesktop", "退出桌面 (Quit)"),
        28.f,
        true))
    {
        QuitBtn->OnClicked.AddDynamic(this, &UPoyingTitleWidget::OnQuitClicked);
    }

    if (UTextBlock* HintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleControlHint")))
    {
        StylePauseText(HintText, 13, false, FLinearColor(0.72f, 0.68f, 0.58f, 0.85f));
        HintText->SetJustification(ETextJustify::Left);
        HintText->SetAutoWrapText(true);
        HintText->SetText(NSLOCTEXT("PoyingTitle", "ControlHint", "WASD 行走 | 按住Shift/Caps 奔跑 | 短按Shift 闪避 | Space 跳跃 | C 挑飞 | J/左键 轻击连斩 | K/右键 重击/瞬华/跳劈 | Q 易武斩 | E 弹反 | F 处决 | M 唤马"));
        if (UVerticalBoxSlot* HintSlot = MenuColumn->AddChildToVerticalBox(HintText))
        {
            HintSlot->SetHorizontalAlignment(HAlign_Fill);
        }
    }
}

void UPoyingTitleWidget::OnStartGrandHulaoPassClicked()
{
    LaunchMapByName(TEXT("L_HulaoPass"));
}

void UPoyingTitleWidget::OnStartCampaignClicked()
{
    LaunchMapByName(TEXT("L_Ch1_Poying"));
}

void UPoyingTitleWidget::OnStartCh2NightRaidClicked()
{
    LaunchMapByName(TEXT("L_Ch2_NightRaid"));
}

void UPoyingTitleWidget::OnStartCh3HulaoPassClicked()
{
    LaunchMapByName(TEXT("L_Ch3_HulaoPass"));
}

void UPoyingTitleWidget::OnStartDrillClicked()
{
    LaunchMapByName(TEXT("L_DrillArena"));
}

void UPoyingTitleWidget::OnStartVfxTestLabClicked()
{
    LaunchMapByName(TEXT("L_CombatVFX_Test"));
}

void UPoyingTitleWidget::OnQuitClicked()
{
    QuitToDesktop();
}

void UPoyingTitleWidget::LaunchMapByName(FName LevelName)
{
    if (!LevelName.IsNone())
    {
        if (APlayerController* PC = GetOwningPlayer())
        {
            PC->SetShowMouseCursor(false);
            PC->SetInputMode(FInputModeGameOnly());
        }
        UGameplayStatics::OpenLevel(this, LevelName);
    }
}

void UPoyingTitleWidget::QuitToDesktop()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

APoyingTitleGameMode::APoyingTitleGameMode()
{
    DefaultPawnClass = nullptr;
}

void APoyingTitleGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
    {
        if (AActor* TitleCam = UGameplayStatics::GetActorOfClass(this, ACameraActor::StaticClass()))
        {
            PC->SetViewTarget(TitleCam);
        }

        if (UPoyingTitleWidget* TitleWidget = CreateWidget<UPoyingTitleWidget>(PC, UPoyingTitleWidget::StaticClass()))
        {
            ActiveTitleWidget = TitleWidget;
            TitleWidget->AddToViewport(10);

            PC->SetShowMouseCursor(true);
            PC->bEnableClickEvents = true;
            PC->bEnableMouseOverEvents = true;

            FInputModeUIOnly InputMode;
            InputMode.SetWidgetToFocus(TitleWidget->TakeWidget());
            InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(InputMode);
        }
    }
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
    CardSizeBox->SetWidthOverride(460.f);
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

    FText InitialDifficultyText = NSLOCTEXT("PoyingCrowd", "DifficultyNormal", "难度：普通（3 并发）");
    if (UWorld* World = GetWorld())
    {
        if (const UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
        {
            InitialDifficultyText = Crowd->GetDifficultyDisplayText();
        }
    }

    UTextBlock* DiffLabel = nullptr;
    if (UButton* DiffBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuList,
        TEXT("DifficultyButton"),
        InitialDifficultyText,
        12.f,
        false,
        &DiffLabel))
    {
        DifficultyButton = DiffBtn;
        DifficultyButtonText = DiffLabel;
        DiffBtn->OnClicked.AddDynamic(this, &UPoyingPauseSettingsWidget::CycleDifficulty);
    }

    bool bInitialWideCamera = false;
    APlayerController* InitialPC = GetOwningPlayer();
    if (!InitialPC)
    {
        InitialPC = UGameplayStatics::GetPlayerController(this, 0);
    }
    if (APawn* InitialPawn = InitialPC ? InitialPC->GetPawn() : nullptr)
    {
        if (const USpringArmComponent* InitialSpringArm = InitialPawn->FindComponentByClass<USpringArmComponent>())
        {
            bInitialWideCamera = (InitialSpringArm->TargetArmLength >= 640.f);
        }
    }

    const FText InitialCameraText = bInitialWideCamera
        ? NSLOCTEXT("PoyingMenu", "CameraModeWide", "视角：战场广角 (740cm)")
        : NSLOCTEXT("PoyingMenu", "CameraModeClose", "视角：英雄近景 (540cm)");

    UTextBlock* CamLabel = nullptr;
    if (UButton* CamBtn = CreatePauseMenuButton(
        WidgetTree,
        MenuList,
        TEXT("CameraModeButton"),
        InitialCameraText,
        12.f,
        false,
        &CamLabel))
    {
        CameraModeButton = CamBtn;
        CameraModeButtonText = CamLabel;
        CamBtn->OnClicked.AddDynamic(this, &UPoyingPauseSettingsWidget::OnToggleCameraModeClicked);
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
        16.f,
        true))
    {
        QuitBtn->OnClicked.AddDynamic(this, &UPoyingPauseSettingsWidget::QuitToDesktop);
    }

    if (UBorder* ControlsBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PauseControlsBorder")))
    {
        ControlsBorder->SetBrushColor(FLinearColor(0.10f, 0.09f, 0.07f, 0.85f));
        ControlsBorder->SetPadding(FMargin(12.f, 10.f));

        if (UTextBlock* ControlsText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PauseControlsSummary")))
        {
            StylePauseText(ControlsText, 13, false, FLinearColor(0.84f, 0.78f, 0.64f, 0.95f));
            ControlsText->SetAutoWrapText(true);
            ControlsText->SetText(NSLOCTEXT(
                "PoyingMenu",
                "ControlsSummary",
                "操练键位：WASD 行走 | 按住Shift/Caps 奔跑 | 短按Shift 闪避 | Space 跳跃 | C 挑飞 | J/左键 轻击连斩 | K/右键 重击/瞬华/跳劈 | Q 易武斩 | E 弹反 | F 处决 | M 唤马"));
            ControlsBorder->SetContent(ControlsText);
        }

        if (UVerticalBoxSlot* ControlsSlot = MenuList->AddChildToVerticalBox(ControlsBorder))
        {
            ControlsSlot->SetHorizontalAlignment(HAlign_Fill);
        }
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

void UPoyingPauseSettingsWidget::CycleDifficulty()
{
    if (UWorld* World = GetWorld())
    {
        if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
        {
            Crowd->CycleDifficultyTier();
            if (DifficultyButtonText)
            {
                DifficultyButtonText->SetText(Crowd->GetDifficultyDisplayText());
            }
        }
    }
}

void UPoyingPauseSettingsWidget::OnToggleCameraModeClicked()
{
    APlayerController* PC = GetOwningPlayer();
    if (!PC)
    {
        PC = UGameplayStatics::GetPlayerController(this, 0);
    }
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    USpringArmComponent* SpringArm = Pawn ? Pawn->FindComponentByClass<USpringArmComponent>() : nullptr;
    if (!SpringArm)
    {
        return;
    }

    const bool bCurrentlyWide = (SpringArm->TargetArmLength >= 640.f);
    if (bCurrentlyWide)
    {
        SpringArm->TargetArmLength = 540.f;
        SpringArm->SocketOffset.Z = 65.f;
        if (CameraModeButtonText)
        {
            CameraModeButtonText->SetText(NSLOCTEXT("PoyingMenu", "CameraModeClose", "视角：英雄近景 (540cm)"));
        }
    }
    else
    {
        SpringArm->TargetArmLength = 740.f;
        SpringArm->SocketOffset.Z = 105.f;
        if (CameraModeButtonText)
        {
            CameraModeButtonText->SetText(NSLOCTEXT("PoyingMenu", "CameraModeWide", "视角：战场广角 (740cm)"));
        }
    }
}

void UPoyingPauseSettingsWidget::QuitToDesktop()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

TSharedRef<SWidget> UPoyingBoonSelectWidget::RebuildWidget()
{
    if (WidgetTree && WidgetTree->RootWidget == nullptr)
    {
        BuildDefaultLayout();
    }
    return Super::RebuildWidget();
}

void UPoyingBoonSelectWidget::BuildDefaultLayout()
{
    UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("BoonRootCanvas"));
    if (!RootCanvas)
    {
        return;
    }
    WidgetTree->RootWidget = RootCanvas;

    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoonBackdrop"));
    if (!Backdrop)
    {
        return;
    }
    Backdrop->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.72f));
    Backdrop->SetHorizontalAlignment(HAlign_Center);
    Backdrop->SetVerticalAlignment(VAlign_Center);

    if (UCanvasPanelSlot* BackdropSlot = RootCanvas->AddChildToCanvas(Backdrop))
    {
        BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
        BackdropSlot->SetOffsets(FMargin(0.f));
    }

    UVerticalBox* MainColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BoonMainColumn"));
    if (!MainColumn)
    {
        return;
    }
    Backdrop->SetContent(MainColumn);

    if (UTextBlock* HeaderTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BoonHeaderTitle")))
    {
        StylePauseText(HeaderTitle, 30, true, FLinearColor(0.95f, 0.80f, 0.36f, 1.f));
        HeaderTitle->SetText(NSLOCTEXT("PoyingBoon", "SelectTitle", "战策三选一 · 择一领悟"));
        if (UVerticalBoxSlot* TitleSlot = MainColumn->AddChildToVerticalBox(HeaderTitle))
        {
            TitleSlot->SetHorizontalAlignment(HAlign_Center);
            TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
        }
    }

    if (USizeBox* HeaderDividerBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BoonHeaderDividerBox")))
    {
        HeaderDividerBox->SetWidthOverride(420.f);
        HeaderDividerBox->SetHeightOverride(2.f);
        if (UBorder* HeaderDivider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BoonHeaderDivider")))
        {
            HeaderDivider->SetBrushColor(FLinearColor(0.76f, 0.60f, 0.24f, 0.60f));
            HeaderDividerBox->SetContent(HeaderDivider);
        }
        if (UVerticalBoxSlot* DividerSlot = MainColumn->AddChildToVerticalBox(HeaderDividerBox))
        {
            DividerSlot->SetHorizontalAlignment(HAlign_Center);
            DividerSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 28.f));
        }
    }

    UHorizontalBox* CardRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BoonCardRow"));
    if (!CardRow)
    {
        return;
    }
    if (UVerticalBoxSlot* RowSlot = MainColumn->AddChildToVerticalBox(CardRow))
    {
        RowSlot->SetHorizontalAlignment(HAlign_Center);
    }

    const FText SlipLabels[3] = {
        NSLOCTEXT("PoyingBoon", "SlipOne", "竹简 · 壹"),
        NSLOCTEXT("PoyingBoon", "SlipTwo", "竹简 · 贰"),
        NSLOCTEXT("PoyingBoon", "SlipThree", "竹简 · 叁")
    };

    TObjectPtr<USizeBox>* CardRefs[3] = { &ChoiceCard0, &ChoiceCard1, &ChoiceCard2 };
    TObjectPtr<UButton>* ButtonRefs[3] = { &ChoiceButton0, &ChoiceButton1, &ChoiceButton2 };
    TObjectPtr<UTextBlock>* TitleRefs[3] = { &ChoiceTitle0, &ChoiceTitle1, &ChoiceTitle2 };
    TObjectPtr<UTextBlock>* DescRefs[3] = { &ChoiceDesc0, &ChoiceDesc1, &ChoiceDesc2 };

    for (int32 Idx = 0; Idx < 3; ++Idx)
    {
        const FName CardBoxName(*FString::Printf(TEXT("ChoiceCard%d"), Idx));
        USizeBox* CardBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), CardBoxName);
        if (!CardBox)
        {
            continue;
        }
        CardBox->SetWidthOverride(300.f);
        CardBox->SetHeightOverride(360.f);
        *CardRefs[Idx] = CardBox;

        if (UHorizontalBoxSlot* CardSlot = CardRow->AddChildToHorizontalBox(CardBox))
        {
            CardSlot->SetHorizontalAlignment(HAlign_Center);
            CardSlot->SetVerticalAlignment(VAlign_Center);
            CardSlot->SetPadding(FMargin(14.f, 0.f));
        }

        const FName FrameName(*FString::Printf(TEXT("ChoiceFrame%d"), Idx));
        UBorder* GoldFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FrameName);
        if (!GoldFrame)
        {
            continue;
        }
        GoldFrame->SetBrushColor(FLinearColor(0.76f, 0.60f, 0.24f, 0.92f));
        GoldFrame->SetPadding(FMargin(2.5f));
        CardBox->SetContent(GoldFrame);

        const FName ButtonName(*FString::Printf(TEXT("ChoiceButton%d"), Idx));
        UButton* ChoiceBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
        if (!ChoiceBtn)
        {
            continue;
        }

        FButtonStyle CardStyle = ChoiceBtn->GetStyle();
        CardStyle.Normal.DrawAs = ESlateBrushDrawType::Box;
        CardStyle.Normal.TintColor = FSlateColor(FLinearColor(0.08f, 0.08f, 0.10f, 0.96f));
        CardStyle.Hovered.DrawAs = ESlateBrushDrawType::Box;
        CardStyle.Hovered.TintColor = FSlateColor(FLinearColor(0.22f, 0.17f, 0.09f, 0.98f));
        CardStyle.Pressed.DrawAs = ESlateBrushDrawType::Box;
        CardStyle.Pressed.TintColor = FSlateColor(FLinearColor(0.34f, 0.25f, 0.11f, 1.0f));
        CardStyle.NormalPadding = FMargin(22.f, 22.f);
        CardStyle.PressedPadding = FMargin(22.f, 23.f, 22.f, 21.f);
        ChoiceBtn->SetStyle(CardStyle);
        ChoiceBtn->SetBackgroundColor(FLinearColor::White);
        GoldFrame->SetContent(ChoiceBtn);
        *ButtonRefs[Idx] = ChoiceBtn;

        const FName ContentName(*FString::Printf(TEXT("ChoiceContent%d"), Idx));
        UVerticalBox* CardContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), ContentName);
        if (!CardContent)
        {
            continue;
        }
        ChoiceBtn->SetContent(CardContent);

        const FName SlipTagName(*FString::Printf(TEXT("ChoiceSlipTag%d"), Idx));
        if (UTextBlock* SlipTag = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), SlipTagName))
        {
            StylePauseText(SlipTag, 13, false, FLinearColor(0.78f, 0.66f, 0.36f, 0.85f));
            SlipTag->SetText(SlipLabels[Idx]);
            if (UVerticalBoxSlot* TagSlot = CardContent->AddChildToVerticalBox(SlipTag))
            {
                TagSlot->SetHorizontalAlignment(HAlign_Center);
                TagSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
            }
        }

        const FName TitleName(*FString::Printf(TEXT("ChoiceTitle%d"), Idx));
        if (UTextBlock* TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TitleName))
        {
            StylePauseText(TitleText, 22, true, FLinearColor(0.96f, 0.84f, 0.44f, 1.f));
            TitleText->SetAutoWrapText(true);
            *TitleRefs[Idx] = TitleText;
            if (UVerticalBoxSlot* CardTitleSlot = CardContent->AddChildToVerticalBox(TitleText))
            {
                CardTitleSlot->SetHorizontalAlignment(HAlign_Fill);
                CardTitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
            }
        }

        const FName CardDivBoxName(*FString::Printf(TEXT("ChoiceDividerBox%d"), Idx));
        if (USizeBox* CardDivBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), CardDivBoxName))
        {
            CardDivBox->SetHeightOverride(2.f);
            const FName CardDivName(*FString::Printf(TEXT("ChoiceDivider%d"), Idx));
            if (UBorder* CardDiv = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), CardDivName))
            {
                CardDiv->SetBrushColor(FLinearColor(0.76f, 0.60f, 0.24f, 0.50f));
                CardDivBox->SetContent(CardDiv);
            }
            if (UVerticalBoxSlot* CardDivSlot = CardContent->AddChildToVerticalBox(CardDivBox))
            {
                CardDivSlot->SetHorizontalAlignment(HAlign_Fill);
                CardDivSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
            }
        }

        const FName DescName(*FString::Printf(TEXT("ChoiceDesc%d"), Idx));
        if (UTextBlock* DescText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), DescName))
        {
            StylePauseText(DescText, 16, false, FLinearColor(0.92f, 0.89f, 0.80f, 1.f));
            DescText->SetAutoWrapText(true);
            *DescRefs[Idx] = DescText;
            if (UVerticalBoxSlot* CardDescSlot = CardContent->AddChildToVerticalBox(DescText))
            {
                CardDescSlot->SetHorizontalAlignment(HAlign_Fill);
                CardDescSlot->SetVerticalAlignment(VAlign_Top);
                CardDescSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                CardDescSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
            }
        }

        const FName PromptName(*FString::Printf(TEXT("ChoicePrompt%d"), Idx));
        if (UTextBlock* PromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), PromptName))
        {
            StylePauseText(PromptText, 14, true, FLinearColor(0.86f, 0.72f, 0.34f, 0.92f));
            PromptText->SetText(NSLOCTEXT("PoyingBoon", "ClickPrompt", "点击领悟"));
            if (UVerticalBoxSlot* PromptSlot = CardContent->AddChildToVerticalBox(PromptText))
            {
                PromptSlot->SetHorizontalAlignment(HAlign_Center);
            }
        }
    }

    if (ChoiceButton0)
    {
        ChoiceButton0->OnClicked.AddDynamic(this, &UPoyingBoonSelectWidget::OnChoice0Clicked);
    }
    if (ChoiceButton1)
    {
        ChoiceButton1->OnClicked.AddDynamic(this, &UPoyingBoonSelectWidget::OnChoice1Clicked);
    }
    if (ChoiceButton2)
    {
        ChoiceButton2->OnClicked.AddDynamic(this, &UPoyingBoonSelectWidget::OnChoice2Clicked);
    }

    RefreshChoiceCards();
}

void UPoyingBoonSelectWidget::RefreshChoiceCards()
{
    USizeBox* Cards[3] = { ChoiceCard0.Get(), ChoiceCard1.Get(), ChoiceCard2.Get() };
    UButton* Buttons[3] = { ChoiceButton0.Get(), ChoiceButton1.Get(), ChoiceButton2.Get() };
    UTextBlock* Titles[3] = { ChoiceTitle0.Get(), ChoiceTitle1.Get(), ChoiceTitle2.Get() };
    UTextBlock* Descs[3] = { ChoiceDesc0.Get(), ChoiceDesc1.Get(), ChoiceDesc2.Get() };

    for (int32 Idx = 0; Idx < 3; ++Idx)
    {
        UPoyingBoonDataAsset* Boon = CurrentChoices.IsValidIndex(Idx) ? CurrentChoices[Idx].Get() : nullptr;
        const bool bValid = (Boon != nullptr);

        if (Cards[Idx])
        {
            Cards[Idx]->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        }
        if (Buttons[Idx])
        {
            Buttons[Idx]->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        }

        if (bValid)
        {
            if (Titles[Idx])
            {
                Titles[Idx]->SetText(!Boon->Title.IsEmpty() ? Boon->Title : FText::FromString(Boon->GetName()));
            }
            if (Descs[Idx])
            {
                Descs[Idx]->SetText(Boon->Description);
            }
        }
    }
}

void UPoyingBoonSelectWidget::PresentChoices(const TArray<UPoyingBoonDataAsset*>& InChoices)
{
    CurrentChoices.Reset(InChoices.Num());
    for (UPoyingBoonDataAsset* Boon : InChoices)
    {
        CurrentChoices.Add(Boon);
    }

    RefreshChoiceCards();
    BP_OnChoicesPresented(InChoices);
}

void UPoyingBoonSelectWidget::OnChoice0Clicked()
{
    if (CurrentChoices.IsValidIndex(0) && CurrentChoices[0])
    {
        ConfirmChoice(CurrentChoices[0]);
    }
}

void UPoyingBoonSelectWidget::OnChoice1Clicked()
{
    if (CurrentChoices.IsValidIndex(1) && CurrentChoices[1])
    {
        ConfirmChoice(CurrentChoices[1]);
    }
}

void UPoyingBoonSelectWidget::OnChoice2Clicked()
{
    if (CurrentChoices.IsValidIndex(2) && CurrentChoices[2])
    {
        ConfirmChoice(CurrentChoices[2]);
    }
}

void UPoyingBoonSelectWidget::ConfirmChoice(UPoyingBoonDataAsset* ChosenBoon)
{
    OnBoonSelected.Broadcast(ChosenBoon);
    RemoveFromParent();
}
