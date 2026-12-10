#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingBattleOutpost.generated.h"

class APoyingEnemyCharacter;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingOutpostCaptured, APoyingBattleOutpost*, CapturedOutpost);

UCLASS()
class POYING_API APoyingBattleOutpost : public AActor
{
    GENERATED_BODY()

public:
    APoyingBattleOutpost();

    virtual void BeginPlay() override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Outpost")
    void RegisterGarrisonEnemy(APoyingEnemyCharacter* Enemy);

    UFUNCTION(BlueprintPure, Category = "Poying|Outpost")
    bool IsCaptured() const { return bIsCaptured; }

    UFUNCTION(BlueprintPure, Category = "Poying|Outpost")
    FText GetOutpostName() const { return OutpostDisplayName; }

    UFUNCTION(BlueprintPure, Category = "Poying|Outpost")
    int32 GetRemainingGarrisonCount() const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Outpost")
    FText OutpostDisplayName;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Outpost")
    bool bIsCaptured = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Outpost", meta = (ClampMin = "200.0"))
    float OutpostRadiusCm = 1600.f;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Outpost")
    FOnPoyingOutpostCaptured OnOutpostCaptured;

protected:
    UFUNCTION()
    void HandleGarrisonEnemyDefeated(APoyingEnemyCharacter* DefeatedEnemy);

    void UpdateBannerVisuals();
    void CompleteCapture();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Outpost")
    TObjectPtr<USceneComponent> OutpostRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Outpost")
    TObjectPtr<UStaticMeshComponent> PlinthMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Outpost")
    TObjectPtr<UStaticMeshComponent> BannerPoleMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Outpost")
    TObjectPtr<UStaticMeshComponent> BannerFlagMesh;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> CubeMeshAsset;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> CylinderMeshAsset;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> BaseMaterialAsset;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> PlinthMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> PoleMID;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> BannerFlagMID;

private:
    TWeakObjectPtr<APoyingEnemyCharacter> GarrisonCaptain;
    TArray<TWeakObjectPtr<APoyingEnemyCharacter>> GarrisonCaptains;
    TArray<TWeakObjectPtr<APoyingEnemyCharacter>> GarrisonEnemies;
};
