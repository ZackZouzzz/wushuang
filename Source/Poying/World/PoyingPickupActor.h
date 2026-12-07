#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingPickupActor.generated.h"

class USphereComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EPoyingPickupType : uint8
{
    MeatBun UMETA(DisplayName = "Meat Bun (+3 HP)"),
    WarWine UMETA(DisplayName = "War Wine (+35 Musou)"),
    ValorJade UMETA(DisplayName = "Valor Jade (+25% ATK 12s)")
};

UCLASS()
class POYING_API APoyingPickupActor : public AActor
{
    GENERATED_BODY()

public:
    APoyingPickupActor();

    UFUNCTION(BlueprintCallable, Category = "Poying|Pickup")
    void InitPickupType(EPoyingPickupType InType) { PickupType = InType; }

protected:
    virtual void BeginPlay() override;

    UFUNCTION()
    void OnPickupOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Pickup")
    TObjectPtr<USphereComponent> TriggerSphere;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Pickup")
    TObjectPtr<UStaticMeshComponent> PickupMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Poying|Pickup")
    EPoyingPickupType PickupType = EPoyingPickupType::MeatBun;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Pickup")
    int32 HealAmount = 3;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Pickup")
    float MusouAmount = 35.f;
};
