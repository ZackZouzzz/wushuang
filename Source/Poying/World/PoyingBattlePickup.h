#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/PoyingPickupActor.h"
#include "PoyingBattlePickup.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class POYING_API APoyingBattlePickup : public AActor
{
    GENERATED_BODY()

public:
    APoyingBattlePickup();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    static APoyingBattlePickup* SpawnPickup(UWorld* World, const FVector& Location, EPoyingPickupType Type);

    UFUNCTION(BlueprintCallable, Category = "Poying|Pickup")
    void ConfigurePickup(EPoyingPickupType NewType);

    UFUNCTION(BlueprintPure, Category = "Poying|Pickup")
    EPoyingPickupType GetPickupType() const { return PickupType; }

protected:
    void ApplyPickupVisuals();
    void ApplyRewardToHero(class APoyingHeroCharacter* Hero);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Pickup")
    TObjectPtr<USceneComponent> RootScene;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Pickup")
    TObjectPtr<UStaticMeshComponent> VisualMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Poying|Pickup")
    EPoyingPickupType PickupType = EPoyingPickupType::MeatBun;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Pickup")
    float MagnetRangeCm = 260.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Pickup")
    float CollectRangeCm = 75.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Pickup")
    float MaxPullSpeedCm = 850.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Pickup")
    float LifetimeSeconds = 28.f;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> SphereMeshAsset;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> CylinderMeshAsset;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> CubeMeshAsset;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> BaseMaterialAsset;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> VisualMID;

private:
    FVector BaseLocation = FVector::ZeroVector;
    float ElapsedSeconds = 0.f;
    float CurrentPullSpeedCm = 0.f;
    bool bIsMagnetizing = false;
    bool bCollected = false;
};
