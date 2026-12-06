#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/PoyingPickupActor.h"
#include "PoyingDestructibleProp.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UNiagaraSystem;

UENUM(BlueprintType)
enum class EPoyingPropType : uint8
{
    OilJar      UMETA(DisplayName = "Explosive Oil Jar (火油瓮)"),
    SupplyCrate UMETA(DisplayName = "Supply Crate (补给木箱)")
};

UCLASS()
class POYING_API APoyingDestructibleProp : public AActor
{
    GENERATED_BODY()

public:
    APoyingDestructibleProp();

    UFUNCTION(BlueprintCallable, Category = "Poying|Prop")
    bool TriggerDestroy(AActor* InstigatorActor);

    UFUNCTION(BlueprintPure, Category = "Poying|Prop")
    bool IsIntact() const { return bIntact; }

protected:
    virtual void BeginPlay() override;

    UFUNCTION()
    void OnImpactOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    void DetonateOilJar(AActor* InstigatorActor);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Prop")
    TObjectPtr<USphereComponent> HitBounds;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Prop")
    TObjectPtr<UStaticMeshComponent> PropMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Poying|Prop")
    EPoyingPropType PropType = EPoyingPropType::OilJar;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Poying|Prop")
    EPoyingPickupType CrateDropType = EPoyingPickupType::MeatBun;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Prop")
    TSubclassOf<APoyingPickupActor> PickupClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|OilJar")
    float ExplosionRadiusCm = 325.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|OilJar")
    int32 ExplosionDamage = 4;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|OilJar")
    float KnockedEnemyTriggerSpeedCm = 320.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|FX")
    TObjectPtr<UNiagaraSystem> DestroyFX;

private:
    bool bIntact = true;
};
