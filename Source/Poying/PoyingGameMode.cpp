#include "PoyingGameMode.h"
#include "Blueprint/UserWidget.h"
#include "Characters/PoyingHeroCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UI/PoyingHUDWidget.h"

APoyingGameMode::APoyingGameMode()
{
    DefaultPawnClass = APoyingHeroCharacter::StaticClass();
    HUDWidgetClass = UPoyingHUDWidget::StaticClass();
}

void APoyingGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (HUDWidgetClass)
    {
        if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
        {
            ActiveHUD = CreateWidget<UPoyingHUDWidget>(PC, HUDWidgetClass);
            if (ActiveHUD)
            {
                ActiveHUD->AddToViewport();
                if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(PC->GetPawn()))
                {
                    ActiveHUD->BindToHero(Hero);
                }
            }
        }
    }
}
