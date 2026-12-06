#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Data/PoyingMoveDataAsset.h"
#include "PoyingWeaponDataAsset.generated.h"

class UStaticMesh;

UCLASS(BlueprintType)
class POYING_API UPoyingWeaponDataAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
    FText DisplayName;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
    TObjectPtr<UStaticMesh> PrimaryMesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
    TObjectPtr<UStaticMesh> SecondaryMesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
    FName PrimaryAttachSocket = TEXT("hand_r_weapon");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
    FName SecondaryAttachSocket = TEXT("hand_l_weapon");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|BladeSockets")
    FName BladeRootSocket = TEXT("blade_root");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|BladeSockets")
    FName BladeMidSocket = TEXT("blade_mid");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|BladeSockets")
    FName BladeTipSocket = TEXT("blade_tip");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Tuning", meta = (ClampMin = "100.0"))
    float MoveSpeedCm = 400.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Tuning", meta = (ClampMin = "1"))
    int32 MusouPhaseCount = 5;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Moves")
    TMap<EPoyingMoveType, TObjectPtr<UPoyingMoveDataAsset>> MoveTable;

    UFUNCTION(BlueprintPure, Category = "Weapon")
    UPoyingMoveDataAsset* FindMove(EPoyingMoveType MoveType) const
    {
        if (const TObjectPtr<UPoyingMoveDataAsset>* Found = MoveTable.Find(MoveType))
        {
            return Found->Get();
        }
        return nullptr;
    }
};
