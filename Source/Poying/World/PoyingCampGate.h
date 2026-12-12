#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingCampGate.generated.h"

class UBoxComponent;
class UNavigationInvokerComponent;
class UStaticMeshComponent;

UCLASS()
class POYING_API APoyingCampGate : public AActor
{
    GENERATED_BODY()

public:
    APoyingCampGate();

    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Gate")
    void SetGateOpen(bool bOpen, bool bInstant = false);

    UFUNCTION(BlueprintPure, Category = "Poying|Gate")
    bool IsGateOpen() const { return bIsOpen; }

protected:
    void ApplyDoorVisualAndCollision();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Gate")
    TObjectPtr<USceneComponent> Root;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Gate")
    TObjectPtr<UBoxComponent> GateBlocker;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Gate")
    TObjectPtr<UStaticMeshComponent> LeftDoorMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Gate")
    TObjectPtr<UStaticMeshComponent> RightDoorMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Gate")
    TObjectPtr<UNavigationInvokerComponent> GateNavInvoker;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Poying|Gate")
    float OpenAngleDeg = 95.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Poying|Gate")
    float OpenSpeed = 2.4f;

private:
    bool bIsOpen = false;
    float OpenAlpha = 0.f;
};
