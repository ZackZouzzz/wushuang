#include "World/PoyingBattleObjectiveComponent.h"

UPoyingBattleObjectiveComponent::UPoyingBattleObjectiveComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UPoyingBattleObjectiveComponent::SetObjective(int32 Phase, const FText& Title, const FVector& Location)
{
    CurrentPhase = FMath::Clamp(Phase, 1, 6);
    ObjectiveTitle = Title;
    ObjectiveLocation = Location;
}
