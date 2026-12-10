#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingFortressWallActor.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;

UCLASS()
class POYING_API APoyingFortressWallActor : public AActor
{
    GENERATED_BODY()

public:
    APoyingFortressWallActor();

    virtual void OnConstruction(const FTransform& Transform) override;

    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Poying|Fortress")
    void RebuildWallInstances();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Fortress", meta = (ClampMin = "1"))
    int32 SegmentCount = 10;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Fortress", meta = (ClampMin = "100.0"))
    float SegmentLengthCm = 1200.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Fortress", meta = (ClampMin = "100.0"))
    float WallThicknessCm = 600.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Fortress", meta = (ClampMin = "100.0"))
    float WallHeightCm = 1000.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Fortress")
    TObjectPtr<UStaticMesh> WallStaticMesh;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Fortress")
    TObjectPtr<UMaterialInterface> WallMaterial;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Fortress")
    TObjectPtr<USceneComponent> WallRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Fortress")
    TObjectPtr<UInstancedStaticMeshComponent> WallISM;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Poying|Fortress")
    TObjectPtr<UInstancedStaticMeshComponent> CrenellationISM;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> DefaultCubeMesh;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> DefaultBaseMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> FallbackStoneMID;
};
