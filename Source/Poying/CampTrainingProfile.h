#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CampTrainingProfile.generated.h"

/** Timing in milliseconds. Reset the drill after editing to compare the same swing. */
UCLASS(BlueprintType)
class POYING_API UCampTrainingProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Input", meta=(ClampMin="0", ClampMax="500", Units="ms"))
    float InputBufferMs = 220;
    UPROPERTY(EditAnywhere, Category="Hit Stop", meta=(ClampMin="0", ClampMax="150", Units="ms"))
    float LightStopMs = 26;
    UPROPERTY(EditAnywhere, Category="Hit Stop", meta=(ClampMin="0", ClampMax="150", Units="ms"))
    float SweepStopMs = 45;
    UPROPERTY(EditAnywhere, Category="Hit Stop", meta=(ClampMin="0", ClampMax="150", Units="ms"))
    float GuardStopMs = 35;
    UPROPERTY(EditAnywhere, Category="Hit Stop", meta=(ClampMin="0", ClampMax="200", Units="ms"))
    float MaxSweepStopMs = 68;
    UPROPERTY(EditAnywhere, Category="Camera", meta=(ClampMin="0", ClampMax="2"))
    float ShakeScale = 1;
};
