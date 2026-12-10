#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Data/PoyingMoveDataAsset.h"
#include "Data/PoyingVfxDataAsset.h"
#include "PoyingVfxDebugWidget.generated.h"

class UButton;
class UTextBlock;
class UPoyingVfxComponent;

UCLASS()
class POYING_API UPoyingVfxDebugWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    void BindTargetVfxComponent(UPoyingVfxComponent* InVfxComponent);

    UFUNCTION(BlueprintCallable, Category = "Poying|VFX")
    void RefreshDisplay();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    void BuildDefaultLayout();
    void UpdateVfxPoolTelemetry(bool bForceRefresh = false);
    void ApplyLightingPreset(int32 PresetIndex);

    UPoyingVfxComponent* ResolveTargetVfxComponent();
    void SyncFromTargetOrDefaults();
    void ApplyCurrentOverrides();
    void AdjustRadiusScale(float Delta);
    void AdjustAngleDeg(float Delta);
    void AdjustWidthCm(float Delta);
    void AdjustEmissive(float Delta);
    void AdjustLifetimeSec(float Delta);
    void TriggerPreviewMove(EPoyingMoveType MoveType);

    UFUNCTION()
    void OnRadiusDecClicked();

    UFUNCTION()
    void OnRadiusIncClicked();

    UFUNCTION()
    void OnAngleDecClicked();

    UFUNCTION()
    void OnAngleIncClicked();

    UFUNCTION()
    void OnWidthDecClicked();

    UFUNCTION()
    void OnWidthIncClicked();

    UFUNCTION()
    void OnEmissiveDecClicked();

    UFUNCTION()
    void OnEmissiveIncClicked();

    UFUNCTION()
    void OnLifetimeDecClicked();

    UFUNCTION()
    void OnLifetimeIncClicked();

    UFUNCTION()
    void OnToggleBodyLayerClicked();

    UFUNCTION()
    void OnToggleEdgeLayerClicked();

    UFUNCTION()
    void OnToggleHighlightLayerClicked();

    UFUNCTION()
    void OnToggleNoiseLayerClicked();

    UFUNCTION()
    void OnPreviewLightClicked();

    UFUNCTION()
    void OnPreviewReturnClicked();

    UFUNCTION()
    void OnPreviewWhirlClicked();

    UFUNCTION()
    void OnPreviewSweepClicked();

    UFUNCTION()
    void OnPreviewLiftClicked();

    UFUNCTION()
    void OnPreviewMusouClicked();

    UFUNCTION()
    void OnCycleLightingPresetClicked();

    UFUNCTION()
    void OnResetDefaultsClicked();

    UFUNCTION()
    void OnClosePanelClicked();

private:
    static FPoyingVfxDebugOverrides MakeDefaultOverrides();

    TWeakObjectPtr<UPoyingVfxComponent> TargetVfxComponent;
    FPoyingVfxDebugOverrides CurrentOverrides;
    bool bInitializedOverrides = false;
    int32 CurrentLightingPresetIndex = -1;
    int32 LastDisplayedActiveVfxCount = -1;
    int32 LastDisplayedPoolCapacity = -1;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StatusBadgeText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> PoolTelemetryText;

    UPROPERTY(Transient)
    TObjectPtr<UButton> LightingPresetButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> LightingPresetText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> RadiusValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> AngleValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> WidthValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> EmissiveValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> LifetimeValueText;

    UPROPERTY(Transient)
    TObjectPtr<UButton> BodyLayerButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> BodyLayerText;

    UPROPERTY(Transient)
    TObjectPtr<UButton> EdgeLayerButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> EdgeLayerText;

    UPROPERTY(Transient)
    TObjectPtr<UButton> HighlightLayerButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> HighlightLayerText;

    UPROPERTY(Transient)
    TObjectPtr<UButton> NoiseLayerButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> NoiseLayerText;
};
