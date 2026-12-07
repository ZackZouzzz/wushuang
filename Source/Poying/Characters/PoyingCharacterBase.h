#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "PoyingCharacterBase.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS(Abstract)
class POYING_API APoyingCharacterBase : public ACharacter
{
    GENERATED_BODY()

public:
    APoyingCharacterBase();

    virtual void Tick(float DeltaSeconds) override;

    // Applies local hitstop (CustomTimeDilation) without affecting global time or camera responsiveness.
    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void ApplyLocalHitstop(float DurationSeconds, float Dilation = 0.02f);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void TriggerHitFlash(float DurationSeconds = 0.15f);

    UFUNCTION(BlueprintCallable, Category = "Poying|Visuals")
    void SetSilhouetteColor(FLinearColor NewColor);

    UFUNCTION(BlueprintCallable, Category = "Poying|Visuals")
    void SetWeaponSwingTransform(float YawOffsetDeg, float PitchOffsetDeg = 0.f);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void Heal(int32 Amount);

    UFUNCTION(BlueprintCallable, Category = "Poying|Combat")
    void SetCurrentHP(int32 NewHP);

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    bool IsAlive() const { return CurrentHP > 0; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    int32 GetCurrentHP() const { return CurrentHP; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    int32 GetMaxHP() const { return MaxHP; }

    UFUNCTION(BlueprintPure, Category = "Poying|Combat")
    FName GetWeaponSocketName() const { return PrimaryWeaponSocketName; }

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Combat")
    int32 MaxHP = 10;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Combat")
    int32 CurrentHP = 10;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Sockets")
    FName PrimaryWeaponSocketName = TEXT("hand_r_weapon");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Sockets")
    FName SecondaryWeaponSocketName = TEXT("hand_l_weapon");

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Poying|Weapons")
    FVector WeaponHandLocationOffset = FVector::ZeroVector;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Poying|Weapons")
    FRotator WeaponHandRotationOffset = FRotator(-36.f, 0.f, 0.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Poying|Weapons")
    float WeaponHandleGripShiftCm = 52.f;

    void ApplyWeaponHandleGripOffset(UStaticMeshComponent* WeaponComp, float ShiftTowardsBladeCm);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Components")
    TObjectPtr<UStaticMeshComponent> BodyVisualMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Components")
    TObjectPtr<UStaticMeshComponent> HeadVisualMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Components")
    TObjectPtr<UStaticMeshComponent> ShouldersVisualMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Components")
    TObjectPtr<UStaticMeshComponent> HelmetCrestMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Components")
    TObjectPtr<USceneComponent> WeaponPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Components")
    TObjectPtr<UStaticMeshComponent> PrimaryWeaponMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Components")
    TObjectPtr<UStaticMeshComponent> SecondaryWeaponMesh;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> SilhouetteBaseMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> BodyVisualMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> WeaponVisualMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> CrestVisualMID;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> DefaultCubeMesh;

    FLinearColor BaseSilhouetteColor = FLinearColor(0.78f, 0.14f, 0.10f, 1.f);

private:
    float HitstopRemainingRealSeconds = 0.f;
    float HitFlashRemainingSeconds = 0.f;
};
