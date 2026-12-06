#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PoyingGameMode.generated.h"

class UPoyingHUDWidget;

UCLASS()
class POYING_API APoyingGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    APoyingGameMode();

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|UI")
    TSubclassOf<UPoyingHUDWidget> HUDWidgetClass;

    UPROPERTY(Transient, BlueprintReadOnly, Category = "Poying|UI")
    TObjectPtr<UPoyingHUDWidget> ActiveHUD;
};
