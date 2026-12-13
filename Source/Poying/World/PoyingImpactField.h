#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingImpactField.generated.h"

enum class EPoyingRupture { Sweep, Finisher, Jar, Crate };

// Short-lived, non-colliding presentation left at the world-space point of impact.
UCLASS(NotBlueprintable, Transient)
class APoyingImpactField : public AActor
{
    GENERATED_BODY()

public:
    APoyingImpactField();
    static void Spawn(AActor& Source, const FVector& Position, const FVector& Direction, EPoyingRupture Kind);
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY()
    TObjectPtr<class UProceduralMeshComponent> Mesh;
    UPROPERTY()
    TObjectPtr<class UPointLightComponent> Bounce;
    EPoyingRupture Kind = EPoyingRupture::Sweep;
    float Age = 0;
    int32 Seed = 0;
    float Duration() const { return Kind==EPoyingRupture::Finisher ? 3.25f : 2.35f; }
    void Render();
};
