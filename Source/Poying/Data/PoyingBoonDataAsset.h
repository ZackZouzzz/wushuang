#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "PoyingBoonDataAsset.generated.h"

class UTexture2D;
class UNiagaraSystem;

UCLASS(BlueprintType)
class POYING_API UPoyingBoonDataAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boon")
    FGameplayTag BoonTag;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boon")
    FText Title;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boon", meta = (MultiLine = true))
    FText Description;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boon")
    TObjectPtr<UTexture2D> Icon;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boon", meta = (ClampMin = "1"))
    int32 MaxStacks = 1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boon|Effects")
    float AttackSpeedBonus = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boon|Effects")
    float MusouGainBonus = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boon|Effects")
    float HeavyDamageBonus = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boon|Effects")
    TObjectPtr<UNiagaraSystem> TriggerFX;
};
