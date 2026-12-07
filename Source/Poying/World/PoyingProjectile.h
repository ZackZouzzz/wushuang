#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingProjectile.generated.h"

class UMaterialInstanceDynamic;
class USphereComponent;
class UStaticMeshComponent;

UCLASS()
class POYING_API APoyingProjectile : public AActor
{
    GENERATED_BODY()

public:
    APoyingProjectile();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Projectile")
    void LaunchInDirection(const FVector& Direction, float SpeedCm = 1150.f, float LifetimeSec = 1.55f);

    // Called by UPoyingCombatComponent when hero blade sweeps through this arrow mid-air.
    UFUNCTION(BlueprintCallable, Category = "Poying|Projectile")
    bool DeflectByBlade();

    UFUNCTION(BlueprintCallable, Category = "Poying|Projectile")
    void DeactivateToPool();

    UFUNCTION(BlueprintPure, Category = "Poying|Projectile")
    bool IsActiveProjectile() const { return bActive; }

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Projectile")
    TObjectPtr<USphereComponent> CollisionSphere;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Projectile")
    TObjectPtr<UStaticMeshComponent> ArrowMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Projectile")
    TObjectPtr<UStaticMeshComponent> ArrowTipMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Projectile")
    TObjectPtr<UStaticMeshComponent> ArrowFletchingMesh;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ShaftMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> TipMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> FletchingMID;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Projectile")
    int32 Damage = 1;

private:
    void InitializeArrowVisuals();

    FVector Velocity = FVector::ZeroVector;
    float TimeToLive = 1.55f;
    bool bActive = false;
};
