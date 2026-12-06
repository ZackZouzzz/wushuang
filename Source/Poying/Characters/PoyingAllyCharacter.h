#pragma once

#include "CoreMinimal.h"
#include "Characters/PoyingCharacterBase.h"
#include "PoyingAllyCharacter.generated.h"

class APoyingEnemyCharacter;
class UMaterialInstanceDynamic;

UCLASS()
class POYING_API APoyingAllyCharacter : public APoyingCharacterBase
{
    GENERATED_BODY()

public:
    APoyingAllyCharacter();

    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintPure, Category = "Poying|Ally")
    bool IsDead() const { return !IsAlive(); }

    UFUNCTION(BlueprintPure, Category = "Poying|Ally")
    bool IsAllyAlive() const { return !IsDead(); }

    UFUNCTION(BlueprintCallable, Category = "Poying|Ally")
    bool ReceiveEnemyHit(int32 Damage);

protected:
    virtual void BeginPlay() override;

    void ApplyAllyVisuals();
    void RefreshTargetEnemy();
    void PerformMeleeSlash(APoyingEnemyCharacter* TargetEnemy);
    void MoveAndFaceDirection(const FVector& Direction2D, float DeltaSeconds);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Ally", meta = (ClampMin = "10.0"))
    float MoveSpeedCm = 430.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Ally", meta = (ClampMin = "1"))
    int32 AttackDamage = 14;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Ally", meta = (ClampMin = "50.0"))
    float AttackRangeCm = 175.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Ally", meta = (ClampMin = "0.1"))
    float AttackCooldownSeconds = 1.15f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Ally", meta = (ClampMin = "100.0"))
    float EnemySearchRadiusCm = 2600.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Ally", meta = (ClampMin = "50.0"))
    float HeroRallyRadiusCm = 380.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Ally", meta = (ClampMin = "0.05"))
    float TargetSearchIntervalSeconds = 0.45f;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> AllyGoldArmorMID;

private:
    TWeakObjectPtr<APoyingEnemyCharacter> CurrentTargetEnemy;
    float TargetSearchCooldownRemaining = 0.f;
    float AttackCooldownRemaining = 0.f;
    float WeaponSwingRemaining = 0.f;
    float WeaponSwingDuration = 0.24f;
};
