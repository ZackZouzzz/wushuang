#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingInstancedPropBatchActor.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

UCLASS()
class POYING_API APoyingInstancedPropBatchActor : public AActor
{
    GENERATED_BODY()

public:
    APoyingInstancedPropBatchActor();

    virtual void OnConstruction(const FTransform& Transform) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|ISM")
    void ConfigureBatch(
        UStaticMesh* InMesh,
        UMaterialInterface* InMaterial,
        bool bInEnableCollision = true,
        bool bInCastShadow = true,
        int32 InEndCullDistanceCm = 0);

    UFUNCTION(BlueprintCallable, Category = "Poying|ISM")
    void ClearInstances();

    UFUNCTION(BlueprintCallable, Category = "Poying|ISM")
    int32 AddPropInstance(const FTransform& WorldTransform);

    UFUNCTION(BlueprintCallable, Category = "Poying|ISM")
    int32 GetInstanceCount() const;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|ISM")
    TObjectPtr<UInstancedStaticMeshComponent> BatchISM;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|ISM")
    bool bEnableCollision = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|ISM")
    bool bCastDynamicShadow = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|ISM", meta = (ClampMin = "0"))
    int32 EndCullDistanceCm = 0;

protected:
    void ApplyBatchSettings();
};
