#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PoyingBattleObjectiveComponent.generated.h"

UCLASS(ClassGroup = (Poying), meta = (BlueprintSpawnableComponent))
class POYING_API UPoyingBattleObjectiveComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPoyingBattleObjectiveComponent();

    UFUNCTION(BlueprintCallable, Category = "Poying|Objective")
    void SetObjective(int32 Phase, const FText& Title, const FVector& Location);

    UFUNCTION(BlueprintPure, Category = "Poying|Objective")
    FText GetObjectiveTitle() const { return ObjectiveTitle; }

    UFUNCTION(BlueprintPure, Category = "Poying|Objective")
    FVector GetObjectiveLocation() const { return ObjectiveLocation; }

    UFUNCTION(BlueprintPure, Category = "Poying|Objective")
    int32 GetCurrentPhase() const { return CurrentPhase; }

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Objective")
    FText ObjectiveTitle;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Objective")
    FVector ObjectiveLocation = FVector::ZeroVector;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Poying|Objective")
    int32 CurrentPhase = 1;
};
