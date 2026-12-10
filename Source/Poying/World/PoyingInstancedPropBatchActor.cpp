#include "World/PoyingInstancedPropBatchActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

APoyingInstancedPropBatchActor::APoyingInstancedPropBatchActor()
{
    PrimaryActorTick.bCanEverTick = false;

    BatchISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BatchISM"));
    BatchISM->SetMobility(EComponentMobility::Movable);
    SetRootComponent(BatchISM);

    ApplyBatchSettings();
}

void APoyingInstancedPropBatchActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyBatchSettings();
}

void APoyingInstancedPropBatchActor::ApplyBatchSettings()
{
    if (!BatchISM)
    {
        return;
    }

    BatchISM->SetMobility(EComponentMobility::Movable);

    if (bEnableCollision)
    {
        BatchISM->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        BatchISM->SetCollisionResponseToAllChannels(ECR_Block);
    }
    else
    {
        BatchISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BatchISM->SetCollisionResponseToAllChannels(ECR_Ignore);
    }

    BatchISM->SetCastShadow(bCastDynamicShadow);
    BatchISM->bCastDynamicShadow = bCastDynamicShadow;

    EndCullDistanceCm = FMath::Max(0, EndCullDistanceCm);
    BatchISM->SetCullDistances(0, EndCullDistanceCm);
}

void APoyingInstancedPropBatchActor::ConfigureBatch(
    UStaticMesh* InMesh,
    UMaterialInterface* InMaterial,
    bool bInEnableCollision,
    bool bInCastShadow,
    int32 InEndCullDistanceCm)
{
    bEnableCollision = bInEnableCollision;
    bCastDynamicShadow = bInCastShadow;
    EndCullDistanceCm = FMath::Max(0, InEndCullDistanceCm);

    if (!BatchISM)
    {
        return;
    }

    if (InMesh)
    {
        BatchISM->SetStaticMesh(InMesh);
    }

    if (InMaterial)
    {
        BatchISM->SetMaterial(0, InMaterial);
    }

    ApplyBatchSettings();
}

void APoyingInstancedPropBatchActor::ClearInstances()
{
    if (BatchISM)
    {
        BatchISM->ClearInstances();
    }
}

int32 APoyingInstancedPropBatchActor::AddPropInstance(const FTransform& WorldTransform)
{
    if (!BatchISM)
    {
        return INDEX_NONE;
    }

    return BatchISM->AddInstance(WorldTransform, true);
}

int32 APoyingInstancedPropBatchActor::GetInstanceCount() const
{
    return BatchISM ? BatchISM->GetInstanceCount() : 0;
}
