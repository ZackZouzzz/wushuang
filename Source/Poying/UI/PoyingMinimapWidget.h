#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PoyingMinimapWidget.generated.h"

class APoyingHeroCharacter;

UENUM(BlueprintType)
enum class EPoyingMinimapBlipType : uint8
{
    Infantry,
    Elite,
    Boss,
    CampGate,
    OilJar,
    Ally,
    Pickup,
    OutpostEnemy,
    OutpostAlly,
    ObjectiveWaypoint
};

struct FPoyingMinimapBlip
{
    FVector2D OffsetRatio = FVector2D::ZeroVector;
    EPoyingMinimapBlipType Type = EPoyingMinimapBlipType::Infantry;
    bool bIsBoss = false;
};

UCLASS()
class POYING_API UPoyingMinimapWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Poying|HUD")
    void SetTrackedHero(APoyingHeroCharacter* InHero);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Minimap", meta = (ClampMin = "500.0"))
    float RadarRangeCm = 3200.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Minimap", meta = (ClampMin = "96.0"))
    float MinimapSizePx = 168.f;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual int32 NativePaint(
        const FPaintArgs& Args,
        const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements,
        int32 LayerId,
        const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override;

private:
    void RefreshRadarBlips();

    TWeakObjectPtr<APoyingHeroCharacter> TrackedHero;
    TArray<FPoyingMinimapBlip> CachedBlips;
    FVector2D CachedHeroForward2D = FVector2D(0.f, 1.f);
    float ScanAccumulator = 0.066f;
    float PulseElapsed = 0.f;
};
