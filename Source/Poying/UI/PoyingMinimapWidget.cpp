#include "UI/PoyingMinimapWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Characters/PoyingAllyCharacter.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Components/SizeBox.h"
#include "Components/SlateWrapperTypes.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "World/PoyingBattleOutpost.h"
#include "World/PoyingBattlePickup.h"
#include "World/PoyingCampGate.h"
#include "World/PoyingDestructibleProp.h"
#include "World/PoyingHulaoBattlefieldManager.h"

namespace
{
    constexpr float MinimapScanIntervalSeconds = 0.066f; // ~15Hz
    constexpr int32 RadarRingSegments = 36;

    void DrawRadarRing(FPaintContext& Context, const FVector2D& Center, float Radius, const FLinearColor& Color, float Thickness)
    {
        if (Radius <= 1.f)
        {
            return;
        }

        const float Step = (2.f * UE_PI) / static_cast<float>(RadarRingSegments);
        FVector2D PrevPoint(Center.X + Radius, Center.Y);
        for (int32 i = 1; i <= RadarRingSegments; ++i)
        {
            const float Angle = Step * static_cast<float>(i);
            const FVector2D NextPoint(
                Center.X + FMath::Cos(Angle) * Radius,
                Center.Y + FMath::Sin(Angle) * Radius);
            UWidgetBlueprintLibrary::DrawLine(Context, PrevPoint, NextPoint, Color, true, Thickness);
            PrevPoint = NextPoint;
        }
    }

    void DrawFilledBox(
        FSlateWindowElementList& OutDrawElements,
        int32 Layer,
        const FGeometry& AllottedGeometry,
        const FSlateBrush* WhiteBrush,
        const FVector2D& TopLeft,
        const FVector2D& Size,
        const FLinearColor& Color)
    {
        FSlateDrawElement::MakeBox(
            OutDrawElements,
            Layer,
            AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)),
            WhiteBrush,
            ESlateDrawEffect::None,
            Color);
    }
}

void UPoyingMinimapWidget::SetTrackedHero(APoyingHeroCharacter* InHero)
{
    TrackedHero = InHero;
    ScanAccumulator = MinimapScanIntervalSeconds;
}

TSharedRef<SWidget> UPoyingMinimapWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
    {
        if (USizeBox* RootBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MinimapSizeBox")))
        {
            RootBox->SetWidthOverride(MinimapSizePx);
            RootBox->SetHeightOverride(MinimapSizePx);
            RootBox->SetVisibility(ESlateVisibility::HitTestInvisible);
            WidgetTree->RootWidget = RootBox;
        }
    }

    SetVisibility(ESlateVisibility::HitTestInvisible);
    return Super::RebuildWidget();
}

void UPoyingMinimapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    PulseElapsed += InDeltaTime;

    if (!TrackedHero.IsValid())
    {
        if (APlayerController* PC = GetOwningPlayer())
        {
            TrackedHero = Cast<APoyingHeroCharacter>(PC->GetPawn());
        }
    }

    if (TrackedHero.IsValid())
    {
        const FVector Forward = TrackedHero->GetActorForwardVector();
        const FVector2D Forward2D(Forward.X, Forward.Y);
        if (!Forward2D.IsNearlyZero())
        {
            CachedHeroForward2D = Forward2D.GetSafeNormal();
        }
    }

    ScanAccumulator += InDeltaTime;
    if (ScanAccumulator >= MinimapScanIntervalSeconds)
    {
        ScanAccumulator = 0.f;
        RefreshRadarBlips();
    }
}

void UPoyingMinimapWidget::RefreshRadarBlips()
{
    if (CachedBlips.Max() < 128)
    {
        CachedBlips.Reserve(128);
    }
    CachedBlips.Reset();

    UWorld* World = GetWorld();
    if (!World || !TrackedHero.IsValid())
    {
        return;
    }

    const FVector HeroLoc = TrackedHero->GetActorLocation();

    APoyingHulaoBattlefieldManager* HulaoManager = nullptr;
    for (TActorIterator<APoyingHulaoBattlefieldManager> It(World); It; ++It)
    {
        HulaoManager = *It;
        break;
    }

    const float ActiveRadarRangeCm = HulaoManager ? 9000.f : RadarRangeCm;
    const float SafeRange = FMath::Max(ActiveRadarRangeCm, 100.f);
    const float InvRange = 1.f / SafeRange;

    // 1. Living enemies (supports 100+ enemies at zero frame cost)
    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Enemy = *It;
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }

        const FVector Delta = Enemy->GetActorLocation() - HeroLoc;
        FVector2D Ratio(Delta.X * InvRange, Delta.Y * InvRange);

        const EPoyingEnemyKind Kind = Enemy->GetEnemyKind();
        EPoyingMinimapBlipType BlipType = EPoyingMinimapBlipType::Infantry;
        bool bIsBoss = false;

        switch (Kind)
        {
        case EPoyingEnemyKind::General:
            BlipType = EPoyingMinimapBlipType::Boss;
            bIsBoss = true;
            break;
        case EPoyingEnemyKind::Shield:
        case EPoyingEnemyKind::Captain:
            BlipType = EPoyingMinimapBlipType::Elite;
            break;
        case EPoyingEnemyKind::Infantry:
        case EPoyingEnemyKind::Archer:
        default:
            BlipType = EPoyingMinimapBlipType::Infantry;
            break;
        }

        const float DistSq = Ratio.SizeSquared();
        if (DistSq > 1.f)
        {
            if (bIsBoss)
            {
                // Clamp Boss blip to rim so player never loses sight of the General
                Ratio = Ratio.GetSafeNormal() * 0.93f;
            }
            else
            {
                continue;
            }
        }

        CachedBlips.Add({ Ratio, BlipType, bIsBoss });
    }

    // 2. Intact / closed Camp Gates
    for (TActorIterator<APoyingCampGate> It(World); It; ++It)
    {
        APoyingCampGate* Gate = *It;
        if (!Gate || Gate->IsGateOpen())
        {
            continue;
        }

        const FVector Delta = Gate->GetActorLocation() - HeroLoc;
        const FVector2D Ratio(Delta.X * InvRange, Delta.Y * InvRange);
        if (Ratio.SizeSquared() <= 1.f)
        {
            CachedBlips.Add({ Ratio, EPoyingMinimapBlipType::CampGate, false });
        }
    }

    // 3. Intact Destructible Props (Oil Jars)
    for (TActorIterator<APoyingDestructibleProp> It(World); It; ++It)
    {
        APoyingDestructibleProp* Prop = *It;
        if (!Prop || !Prop->IsIntact())
        {
            continue;
        }

        const FVector Delta = Prop->GetActorLocation() - HeroLoc;
        const FVector2D Ratio(Delta.X * InvRange, Delta.Y * InvRange);
        if (Ratio.SizeSquared() <= 1.f)
        {
            CachedBlips.Add({ Ratio, EPoyingMinimapBlipType::OilJar, false });
        }
    }

    // 4. Living Allied Vanguard soldiers
    for (TActorIterator<APoyingAllyCharacter> It(World); It; ++It)
    {
        APoyingAllyCharacter* Ally = *It;
        if (!Ally || Ally->IsDead())
        {
            continue;
        }

        const FVector Delta = Ally->GetActorLocation() - HeroLoc;
        const FVector2D Ratio(Delta.X * InvRange, Delta.Y * InvRange);
        if (Ratio.SizeSquared() <= 1.f)
        {
            CachedBlips.Add({ Ratio, EPoyingMinimapBlipType::Ally, false });
        }
    }

    // 5. Battlefield Pickups (MeatBuns / WarWines / ValorJades)
    for (TActorIterator<APoyingBattlePickup> It(World); It; ++It)
    {
        APoyingBattlePickup* Pickup = *It;
        if (!IsValid(Pickup) || Pickup->IsHidden())
        {
            continue;
        }

        const FVector Delta = Pickup->GetActorLocation() - HeroLoc;
        const FVector2D Ratio(Delta.X * InvRange, Delta.Y * InvRange);
        if (Ratio.SizeSquared() <= 1.f)
        {
            CachedBlips.Add({ Ratio, EPoyingMinimapBlipType::Pickup, false });
        }
    }

    // 6. Battlefield Outposts (clamped to radar rim if beyond range so outposts are always locatable)
    for (TActorIterator<APoyingBattleOutpost> It(World); It; ++It)
    {
        APoyingBattleOutpost* Outpost = *It;
        if (!IsValid(Outpost))
        {
            continue;
        }

        const FVector Delta = Outpost->GetActorLocation() - HeroLoc;
        FVector2D Ratio(Delta.X * InvRange, Delta.Y * InvRange);
        if (Ratio.SizeSquared() > 1.f)
        {
            Ratio = Ratio.GetSafeNormal() * 0.92f;
        }

        const EPoyingMinimapBlipType OutpostType = Outpost->IsCaptured()
            ? EPoyingMinimapBlipType::OutpostAlly
            : EPoyingMinimapBlipType::OutpostEnemy;
        CachedBlips.Add({ Ratio, OutpostType, false });
    }

    // 7. Hulao Pass Objective Waypoint (rim-clamped so the player always knows which direction to ride)
    if (HulaoManager && !HulaoManager->IsVictory())
    {
        const FVector ObjectiveDelta = HulaoManager->GetCurrentObjectiveLocation() - HeroLoc;
        FVector2D ObjectiveRatio(ObjectiveDelta.X * InvRange, ObjectiveDelta.Y * InvRange);
        if (ObjectiveRatio.SizeSquared() > 1.f)
        {
            ObjectiveRatio = ObjectiveRatio.GetSafeNormal() * 0.94f;
        }
        CachedBlips.Add({ ObjectiveRatio, EPoyingMinimapBlipType::ObjectiveWaypoint, false });
    }
}

int32 UPoyingMinimapWidget::NativePaint(
    const FPaintArgs& Args,
    const FGeometry& AllottedGeometry,
    const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements,
    int32 LayerId,
    const FWidgetStyle& InWidgetStyle,
    bool bParentEnabled) const
{
    int32 OutLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

    const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    if (!WhiteBrush)
    {
        return OutLayer;
    }

    const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
    if (LocalSize.X <= 4.f || LocalSize.Y <= 4.f)
    {
        return OutLayer;
    }

    const FVector2D Center = LocalSize * 0.5f;
    const float HalfMin = FMath::Min(LocalSize.X, LocalSize.Y) * 0.5f;
    const float RadarRadius = FMath::Max(16.f, HalfMin - 6.f);

    // Layer 0: Dark slate-ink square tactical backdrop
    const int32 BgLayer = OutLayer + 1;
    DrawFilledBox(
        OutDrawElements,
        BgLayer,
        AllottedGeometry,
        WhiteBrush,
        FVector2D::ZeroVector,
        LocalSize,
        FLinearColor(0.03f, 0.04f, 0.06f, 0.78f));

    // Layer 1: Outer bronze-gold frame + subtle concentric range rings + crosshairs
    const int32 GridLayer = BgLayer + 1;
    FPaintContext PaintCtx(AllottedGeometry, MyCullingRect, OutDrawElements, GridLayer, InWidgetStyle, bParentEnabled);

    const FLinearColor FrameColor(0.78f, 0.64f, 0.30f, 0.84f);
    const FVector2D TL(1.f, 1.f);
    const FVector2D TR(LocalSize.X - 1.f, 1.f);
    const FVector2D BR(LocalSize.X - 1.f, LocalSize.Y - 1.f);
    const FVector2D BL(1.f, LocalSize.Y - 1.f);
    UWidgetBlueprintLibrary::DrawLine(PaintCtx, TL, TR, FrameColor, true, 1.5f);
    UWidgetBlueprintLibrary::DrawLine(PaintCtx, TR, BR, FrameColor, true, 1.5f);
    UWidgetBlueprintLibrary::DrawLine(PaintCtx, BR, BL, FrameColor, true, 1.5f);
    UWidgetBlueprintLibrary::DrawLine(PaintCtx, BL, TL, FrameColor, true, 1.5f);

    const FLinearColor RingColor(0.72f, 0.64f, 0.42f, 0.24f);
    DrawRadarRing(PaintCtx, Center, RadarRadius, FLinearColor(0.78f, 0.68f, 0.42f, 0.36f), 1.1f);
    DrawRadarRing(PaintCtx, Center, RadarRadius * 0.66f, RingColor, 1.0f);
    DrawRadarRing(PaintCtx, Center, RadarRadius * 0.33f, RingColor, 1.0f);

    const FLinearColor CrosshairColor(0.72f, 0.64f, 0.42f, 0.18f);
    UWidgetBlueprintLibrary::DrawLine(
        PaintCtx,
        FVector2D(Center.X - RadarRadius, Center.Y),
        FVector2D(Center.X + RadarRadius, Center.Y),
        CrosshairColor,
        true,
        1.0f);
    UWidgetBlueprintLibrary::DrawLine(
        PaintCtx,
        FVector2D(Center.X, Center.Y - RadarRadius),
        FVector2D(Center.X, Center.Y + RadarRadius),
        CrosshairColor,
        true,
        1.0f);

    // Layer 2: World blips (North-up: +Y = up on minimap, +X = right)
    const int32 BlipLayer = GridLayer + 1;
    const int32 BossLayer = BlipLayer + 1;
    FPaintContext BossCtx(AllottedGeometry, MyCullingRect, OutDrawElements, BossLayer, InWidgetStyle, bParentEnabled);
    const float BossPulse = 0.5f + 0.5f * FMath::Sin(PulseElapsed * 6.5f);

    for (const FPoyingMinimapBlip& Blip : CachedBlips)
    {
        const FVector2D ScreenPos(
            Center.X + Blip.OffsetRatio.X * RadarRadius,
            Center.Y - Blip.OffsetRatio.Y * RadarRadius);

        switch (Blip.Type)
        {
        case EPoyingMinimapBlipType::OilJar:
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(1.5f, 1.5f),
                FVector2D(3.f, 3.f),
                FLinearColor(1.0f, 0.78f, 0.16f, 0.92f));
            break;

        case EPoyingMinimapBlipType::CampGate:
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(5.f, 1.5f),
                FVector2D(10.f, 3.f),
                FLinearColor(0.42f, 0.74f, 0.98f, 0.96f));
            break;

        case EPoyingMinimapBlipType::Infantry:
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(1.5f, 1.5f),
                FVector2D(3.f, 3.f),
                FLinearColor(0.96f, 0.18f, 0.18f, 0.95f));
            break;

        case EPoyingMinimapBlipType::Elite:
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(2.5f, 2.5f),
                FVector2D(5.f, 5.f),
                FLinearColor(1.0f, 0.62f, 0.10f, 1.0f));
            break;

        case EPoyingMinimapBlipType::Ally:
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(2.f, 2.f),
                FVector2D(4.f, 4.f),
                FLinearColor(0.22f, 0.78f, 1.0f, 1.0f));
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(0.5f, 0.5f),
                FVector2D(1.f, 1.f),
                FLinearColor(1.0f, 1.0f, 1.0f, 0.85f));
            break;

        case EPoyingMinimapBlipType::Pickup:
        {
            const FLinearColor PickupColor(0.35f, 1.0f, 0.55f, 1.0f);
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(2.f, 0.75f),
                FVector2D(4.f, 1.5f),
                PickupColor);
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(0.75f, 2.f),
                FVector2D(1.5f, 4.f),
                PickupColor);
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(0.75f, 0.75f),
                FVector2D(1.5f, 1.5f),
                FLinearColor(1.0f, 0.94f, 0.52f, 1.0f));
            break;
        }

        case EPoyingMinimapBlipType::OutpostEnemy:
            // Dark border (9x9) + bold 7x7 crimson-amber square
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(4.5f, 4.5f),
                FVector2D(9.f, 9.f),
                FLinearColor(0.06f, 0.02f, 0.02f, 0.95f));
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(3.5f, 3.5f),
                FVector2D(7.f, 7.f),
                FLinearColor(0.96f, 0.28f, 0.14f, 1.0f));
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(1.5f, 1.5f),
                FVector2D(3.f, 3.f),
                FLinearColor(1.0f, 0.72f, 0.20f, 0.95f));
            break;

        case EPoyingMinimapBlipType::OutpostAlly:
            // Gold border (9x9) + bold 7x7 sky-blue square + white center
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(4.5f, 4.5f),
                FVector2D(9.f, 9.f),
                FLinearColor(0.96f, 0.80f, 0.28f, 0.96f));
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(3.5f, 3.5f),
                FVector2D(7.f, 7.f),
                FLinearColor(0.24f, 0.78f, 1.0f, 1.0f));
            DrawFilledBox(
                OutDrawElements,
                BlipLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(1.5f, 1.5f),
                FVector2D(3.f, 3.f),
                FLinearColor(1.0f, 1.0f, 1.0f, 0.98f));
            break;

        case EPoyingMinimapBlipType::ObjectiveWaypoint:
        {
            // Vivid pulsing gold diamond/star (9x9 px) on the radar or rim
            const float WaypointR = 4.5f + BossPulse * 1.5f;
            const FLinearColor WaypointGold(1.0f, 0.90f, 0.22f, 0.85f + BossPulse * 0.15f);
            const FVector2D WTop(ScreenPos.X, ScreenPos.Y - WaypointR);
            const FVector2D WRight(ScreenPos.X + WaypointR, ScreenPos.Y);
            const FVector2D WBottom(ScreenPos.X, ScreenPos.Y + WaypointR);
            const FVector2D WLeft(ScreenPos.X - WaypointR, ScreenPos.Y);
            UWidgetBlueprintLibrary::DrawLine(BossCtx, WTop, WRight, WaypointGold, true, 1.8f);
            UWidgetBlueprintLibrary::DrawLine(BossCtx, WRight, WBottom, WaypointGold, true, 1.8f);
            UWidgetBlueprintLibrary::DrawLine(BossCtx, WBottom, WLeft, WaypointGold, true, 1.8f);
            UWidgetBlueprintLibrary::DrawLine(BossCtx, WLeft, WTop, WaypointGold, true, 1.8f);

            // Inner 9x9 star cross + bright white-gold core
            DrawFilledBox(
                OutDrawElements,
                BossLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(4.5f, 1.f),
                FVector2D(9.f, 2.f),
                WaypointGold);
            DrawFilledBox(
                OutDrawElements,
                BossLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(1.f, 4.5f),
                FVector2D(2.f, 9.f),
                WaypointGold);
            DrawFilledBox(
                OutDrawElements,
                BossLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(1.5f, 1.5f),
                FVector2D(3.f, 3.f),
                FLinearColor(1.0f, 0.98f, 0.82f, 1.0f));
            break;
        }

        case EPoyingMinimapBlipType::Boss:
        {
            const FLinearColor BossCoreColor = FMath::Lerp(
                FLinearColor(0.96f, 0.18f, 0.64f, 1.0f),
                FLinearColor(1.0f, 0.84f, 0.24f, 1.0f),
                BossPulse * 0.55f);

            // 8x8 pulsing magenta-gold core box
            DrawFilledBox(
                OutDrawElements,
                BossLayer,
                AllottedGeometry,
                WhiteBrush,
                ScreenPos - FVector2D(4.f, 4.f),
                FVector2D(8.f, 8.f),
                BossCoreColor);

            // Pulsing gold diamond frame around the Boss
            const float DiamondR = 6.5f + BossPulse * 2.0f;
            const FLinearColor DiamondColor(1.0f, 0.88f, 0.30f, 0.72f + BossPulse * 0.28f);
            const FVector2D DTop(ScreenPos.X, ScreenPos.Y - DiamondR);
            const FVector2D DRight(ScreenPos.X + DiamondR, ScreenPos.Y);
            const FVector2D DBottom(ScreenPos.X, ScreenPos.Y + DiamondR);
            const FVector2D DLeft(ScreenPos.X - DiamondR, ScreenPos.Y);
            UWidgetBlueprintLibrary::DrawLine(BossCtx, DTop, DRight, DiamondColor, true, 1.6f);
            UWidgetBlueprintLibrary::DrawLine(BossCtx, DRight, DBottom, DiamondColor, true, 1.6f);
            UWidgetBlueprintLibrary::DrawLine(BossCtx, DBottom, DLeft, DiamondColor, true, 1.6f);
            UWidgetBlueprintLibrary::DrawLine(BossCtx, DLeft, DTop, DiamondColor, true, 1.6f);
            break;
        }
        }
    }

    // Layer 4: Hero directional chevron at center
    const int32 HeroLayer = BossLayer + 1;
    FPaintContext HeroCtx(AllottedGeometry, MyCullingRect, OutDrawElements, HeroLayer, InWidgetStyle, bParentEnabled);
    const FVector2D ScreenFwd = FVector2D(CachedHeroForward2D.X, -CachedHeroForward2D.Y).GetSafeNormal();
    const FVector2D ScreenRight(-ScreenFwd.Y, ScreenFwd.X);

    const FVector2D Tip = Center + ScreenFwd * 8.0f;
    const FVector2D LeftWing = Center - ScreenFwd * 5.0f + ScreenRight * 5.2f;
    const FVector2D RightWing = Center - ScreenFwd * 5.0f - ScreenRight * 5.2f;
    const FVector2D BackNotch = Center - ScreenFwd * 2.0f;

    const FLinearColor EmeraldGold(0.32f, 0.98f, 0.64f, 1.0f);
    const FLinearColor GoldCore(1.0f, 0.90f, 0.36f, 1.0f);

    UWidgetBlueprintLibrary::DrawLine(HeroCtx, Tip, LeftWing, EmeraldGold, true, 2.0f);
    UWidgetBlueprintLibrary::DrawLine(HeroCtx, Tip, RightWing, EmeraldGold, true, 2.0f);
    UWidgetBlueprintLibrary::DrawLine(HeroCtx, LeftWing, BackNotch, GoldCore, true, 1.6f);
    UWidgetBlueprintLibrary::DrawLine(HeroCtx, RightWing, BackNotch, GoldCore, true, 1.6f);
    DrawFilledBox(
        OutDrawElements,
        HeroLayer,
        AllottedGeometry,
        WhiteBrush,
        Center - FVector2D(1.5f, 1.5f),
        FVector2D(3.f, 3.f),
        GoldCore);

    // Layer 5: Crisp gold 'N' indicator at top rim
    const int32 NorthLayer = HeroLayer + 1;
    DrawFilledBox(
        OutDrawElements,
        NorthLayer,
        AllottedGeometry,
        WhiteBrush,
        FVector2D(Center.X - 7.f, 2.f),
        FVector2D(14.f, 13.f),
        FLinearColor(0.03f, 0.04f, 0.06f, 0.88f));

    FSlateDrawElement::MakeText(
        OutDrawElements,
        NorthLayer + 1,
        AllottedGeometry.ToPaintGeometry(FVector2D(14.f, 14.f), FSlateLayoutTransform(FVector2D(Center.X - 4.5f, 1.5f))),
        FText::FromString(TEXT("N")),
        FCoreStyle::GetDefaultFontStyle("Bold", 9),
        ESlateDrawEffect::None,
        FLinearColor(1.0f, 0.86f, 0.30f, 1.0f));

    return NorthLayer + 1;
}
