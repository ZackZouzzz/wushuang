#pragma once

#include "CoreMinimal.h"
#include "Characters/PoyingCharacterBase.h"
#include "Data/PoyingMoveDataAsset.h"
#include "InputActionValue.h"
#include "PoyingHeroCharacter.generated.h"

class UAnimSequence;
class USpringArmComponent;
class UCameraComponent;
class UInputMappingContext;
class UInputAction;
class UPoyingCombatComponent;
class UPoyingBladeTraceComponent;
class UPoyingBoonComponent;
class UPoyingAudioComponent;
class UPoyingWeaponDataAsset;
class UPoyingPauseSettingsWidget;

UENUM(BlueprintType)
enum class EPoyingWeaponStyle : uint8
{
    Guandao     UMETA(DisplayName = "Guandao (青龙长刀)"),
    TwinHalberd UMETA(DisplayName = "Twin Halberd (烈风双戟)")
};

UCLASS()
class POYING_API APoyingHeroCharacter : public APoyingCharacterBase
{
    GENERATED_BODY()

public:
    APoyingHeroCharacter();

    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void ToggleWeaponStyle();

    UFUNCTION(BlueprintCallable, Category = "Poying|LockOn")
    void ToggleHardLockOn();

    UFUNCTION(BlueprintCallable, Category = "Poying|LockOn")
    void ClearHardLockOn();

    UFUNCTION(BlueprintPure, Category = "Poying|LockOn")
    AActor* GetHardLockTarget() const { return HardLockTarget.Get(); }

    UFUNCTION(BlueprintPure, Category = "Poying|LockOn")
    AActor* FindSoftLockTarget(float SearchRadiusCm = 420.f, float HalfConeDeg = 55.f) const;

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    EPoyingWeaponStyle GetWeaponStyle() const { return WeaponStyle; }

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    bool ReceiveEnemyHit(int32 Damage, const FVector& AttackerLocation);

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsHurtInvulnerable() const { return HurtInvulnRemaining > 0.f; }

protected:
    virtual void BeginPlay() override;

    void HandleMove(const FInputActionValue& Value);
    void HandleLook(const FInputActionValue& Value);
    void HandleLightAttack();
    void HandleHeavyAttack();
    void HandleDodge();
    void HandleGuard();
    void HandleMusou();
    void HandleToggleDebugBlade();
    void HandleResetDrill();
    void HandleToggleDrillPreset();
    void HandleTogglePause();
    void UpdateHardLockCamera(float DeltaSeconds);
    void UpdateCharacterAnimation();
    bool HasClearLineOfSight(const AActor* Target) const;
    void ApplyActiveWeaponSetup();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Camera")
    TObjectPtr<USpringArmComponent> CameraBoom;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Camera")
    TObjectPtr<UCameraComponent> FollowCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Combat")
    TObjectPtr<UPoyingCombatComponent> CombatComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Combat")
    TObjectPtr<UPoyingBladeTraceComponent> BladeTraceComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Combat")
    TObjectPtr<UPoyingBoonComponent> BoonComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Audio")
    TObjectPtr<UPoyingAudioComponent> AudioComponent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Weapons")
    TObjectPtr<UPoyingWeaponDataAsset> GuandaoWeaponData;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Weapons")
    TObjectPtr<UPoyingWeaponDataAsset> TwinHalberdWeaponData;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> IdleAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> RunAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> LightAttackAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> HeavyAttackAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> DodgeAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Animations")
    TObjectPtr<UAnimSequence> MusouAnim;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputMappingContext> CombatMappingContext;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> MoveAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> LookAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> LightAttackAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> HeavyAttackAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> DodgeAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> GuardAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> MusouAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ToggleLockAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ToggleWeaponStyleAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ToggleDebugBladeAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ResetDrillAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> ToggleDrillPresetAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Input")
    TObjectPtr<UInputAction> PauseAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Movement")
    float GuandaoMoveSpeedCm = 400.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Movement")
    float TwinHalberdMoveSpeedCm = 445.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Camera")
    float MinCameraPitchDeg = -35.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Camera")
    float MaxCameraPitchDeg = 55.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|LockOn")
    float HardLockMaxRangeCm = 1600.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|LockOn")
    float HardLockCameraInterpSpeed = 8.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Combat")
    EPoyingWeaponStyle WeaponStyle = EPoyingWeaponStyle::Guandao;

private:
    TWeakObjectPtr<AActor> HardLockTarget;
    TWeakObjectPtr<UPoyingPauseSettingsWidget> ActivePauseWidget;
    TWeakObjectPtr<UAnimSequence> ActivePlayedAnim;
    EPoyingMoveType LastAnimMove = EPoyingMoveType::Idle;
    float HurtInvulnRemaining = 0.f;
};
