#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/PoyingHitFeelConfig.h"
#include "PoyingHitFeelDebugWidget.generated.h"

class UButton;
class UTextBlock;
class UPoyingCombatComponent;

UCLASS()
class POYING_API UPoyingHitFeelDebugWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Poying|HitFeel")
    void BindTargetCombatComponent(UPoyingCombatComponent* InCombatComponent);

    UFUNCTION(BlueprintCallable, Category = "Poying|HitFeel")
    void RefreshDisplay();

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;

    void BuildDefaultLayout();
    UPoyingCombatComponent* ResolveTargetCombatComponent();
    const FPoyingHitFeelTuning& GetDisplayTuning();
    void ApplyPreset(const FPoyingHitFeelTuning& Preset, const FText& PresetFeedback);
    void SetStatusFeedback(const FText& Message, const FLinearColor& Color);

    // Preset handlers
    UFUNCTION()
    void OnPresetHeavyGuandaoClicked();

    UFUNCTION()
    void OnPresetSwiftSlashClicked();

    UFUNCTION()
    void OnPresetCinematicBrutalClicked();

    // 1. LightWindupRate
    UFUNCTION()
    void OnLightWindupDecClicked();

    UFUNCTION()
    void OnLightWindupIncClicked();

    // 2. LightActiveRate
    UFUNCTION()
    void OnLightActiveDecClicked();

    UFUNCTION()
    void OnLightActiveIncClicked();

    // 3. LightRecoveryRate
    UFUNCTION()
    void OnLightRecoveryDecClicked();

    UFUNCTION()
    void OnLightRecoveryIncClicked();

    // 4. HeavyActiveRate
    UFUNCTION()
    void OnHeavyActiveDecClicked();

    UFUNCTION()
    void OnHeavyActiveIncClicked();

    // 5. LightHitStopMs
    UFUNCTION()
    void OnLightHitStopDecClicked();

    UFUNCTION()
    void OnLightHitStopIncClicked();

    // 6. HeavyHitStopMs
    UFUNCTION()
    void OnHeavyHitStopDecClicked();

    UFUNCTION()
    void OnHeavyHitStopIncClicked();

    // 7. EnemyMicroShakeCm
    UFUNCTION()
    void OnEnemyMicroShakeDecClicked();

    UFUNCTION()
    void OnEnemyMicroShakeIncClicked();

    // 8. HeavyFovPunchDeg
    UFUNCTION()
    void OnHeavyFovPunchDecClicked();

    UFUNCTION()
    void OnHeavyFovPunchIncClicked();

    // 9. bEnableDelayedLaunch toggle
    UFUNCTION()
    void OnToggleDelayedLaunchClicked();

    // Bottom action row
    UFUNCTION()
    void OnExportLogClicked();

    UFUNCTION()
    void OnClosePanelClicked();

private:
    TWeakObjectPtr<UPoyingCombatComponent> TargetCombatComponent;
    FPoyingHitFeelTuning FallbackTuning;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> LightWindupValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> LightActiveValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> LightRecoveryValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> HeavyActiveValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> LightHitStopValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> HeavyHitStopValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> EnemyMicroShakeValueText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> HeavyFovPunchValueText;

    UPROPERTY(Transient)
    TObjectPtr<UButton> DelayedLaunchToggleButton;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> DelayedLaunchToggleText;

    UPROPERTY(Transient)
    TObjectPtr<UTextBlock> StatusFeedbackText;
};
