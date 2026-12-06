#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/PoyingBoonRules.h"
#include "Data/PoyingBoonDataAsset.h"
#include "PoyingBoonComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoyingBoonAdded, UPoyingBoonDataAsset*, AddedBoon);

UCLASS(ClassGroup = (Poying), meta = (BlueprintSpawnableComponent))
class POYING_API UPoyingBoonComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPoyingBoonComponent();

    UFUNCTION(BlueprintCallable, Category = "Poying|Boons")
    bool AddBoon(UPoyingBoonDataAsset* BoonAsset);

    UFUNCTION(BlueprintCallable, Category = "Poying|Boons")
    void ClearAllBoons();

    UFUNCTION(BlueprintCallable, Category = "Poying|Boons")
    TArray<UPoyingBoonDataAsset*> RollThreeChoices(const TArray<UPoyingBoonDataAsset*>& BoonPool) const;

    UFUNCTION(BlueprintPure, Category = "Poying|Boons")
    int32 GetBoonStackCount(const UPoyingBoonDataAsset* BoonAsset) const;

    UFUNCTION(BlueprintPure, Category = "Poying|Boons")
    float GetAttackSpeedScale(int32 CurrentCombo = 0) const;

    UFUNCTION(BlueprintPure, Category = "Poying|Boons")
    float GetMusouGainScale(int32 CurrentCombo = 0) const;

    UFUNCTION(BlueprintPure, Category = "Poying|Boons")
    float GetHeavyDamageScale() const;

    UFUNCTION(BlueprintPure, Category = "Poying|Boons")
    float GetParryRadiusBonusCm() const;

    UPROPERTY(BlueprintAssignable, Category = "Poying|Boons")
    FOnPoyingBoonAdded OnBoonAdded;

protected:
    static camp::BoonId MapTagToCoreBoon(const FGameplayTag& Tag);
    camp::BoonModifiers ComputeCoreModifiers(int32 CurrentCombo) const;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Boons")
    TArray<TObjectPtr<UPoyingBoonDataAsset>> ActiveBoons;
};
