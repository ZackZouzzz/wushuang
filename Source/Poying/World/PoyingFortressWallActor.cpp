#include "World/PoyingFortressWallActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

APoyingFortressWallActor::APoyingFortressWallActor()
{
    PrimaryActorTick.bCanEverTick = false;

    WallRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WallRoot"));
    WallRoot->SetMobility(EComponentMobility::Movable);
    SetRootComponent(WallRoot);

    WallISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("WallISM"));
    WallISM->SetupAttachment(WallRoot);
    WallISM->SetMobility(EComponentMobility::Movable);
    WallISM->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    WallISM->SetCollisionResponseToAllChannels(ECR_Block);

    CrenellationISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("CrenellationISM"));
    CrenellationISM->SetupAttachment(WallRoot);
    CrenellationISM->SetMobility(EComponentMobility::Movable);
    CrenellationISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CrenellationISM->SetCollisionResponseToAllChannels(ECR_Ignore);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeFinder.Succeeded())
    {
        DefaultCubeMesh = CubeFinder.Object;
        WallStaticMesh = CubeFinder.Object;
        WallISM->SetStaticMesh(DefaultCubeMesh);
        CrenellationISM->SetStaticMesh(DefaultCubeMesh);
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (MatFinder.Succeeded())
    {
        DefaultBaseMaterial = MatFinder.Object;
    }
}

void APoyingFortressWallActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    RebuildWallInstances();
}

void APoyingFortressWallActor::RebuildWallInstances()
{
    if (!WallISM || !CrenellationISM)
    {
        return;
    }

    UStaticMesh* MeshToUse = WallStaticMesh.Get();
    if (!MeshToUse)
    {
        MeshToUse = DefaultCubeMesh.Get();
        if (!MeshToUse)
        {
            MeshToUse = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
            DefaultCubeMesh = MeshToUse;
        }
    }

    if (MeshToUse)
    {
        WallISM->SetStaticMesh(MeshToUse);
        CrenellationISM->SetStaticMesh(MeshToUse);
    }

    UMaterialInterface* MatToUse = WallMaterial.Get();
    if (!MatToUse)
    {
        UMaterialInterface* BaseMat = DefaultBaseMaterial.Get();
        if (!BaseMat)
        {
            BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
            DefaultBaseMaterial = BaseMat;
        }
        if (BaseMat)
        {
            if (!FallbackStoneMID)
            {
                FallbackStoneMID = UMaterialInstanceDynamic::Create(BaseMat, this);
            }
            if (FallbackStoneMID)
            {
                const FLinearColor FortressStoneColor(0.32f, 0.30f, 0.27f, 1.f);
                FallbackStoneMID->SetVectorParameterValue(TEXT("Color"), FortressStoneColor);
                FallbackStoneMID->SetVectorParameterValue(TEXT("BaseColor"), FortressStoneColor);
                MatToUse = FallbackStoneMID;
            }
        }
    }

    if (MatToUse)
    {
        WallISM->SetMaterial(0, MatToUse);
        CrenellationISM->SetMaterial(0, MatToUse);
    }

    WallISM->ClearInstances();
    CrenellationISM->ClearInstances();

    const int32 SafeSegments = FMath::Max(1, SegmentCount);
    const float SafeLength = FMath::Max(100.f, SegmentLengthCm);
    const float SafeThickness = FMath::Max(100.f, WallThicknessCm);
    const float SafeHeight = FMath::Max(100.f, WallHeightCm);

    const FVector WallScale(SafeLength / 100.f, SafeThickness / 100.f, SafeHeight / 100.f);
    const float WallCenterZ = SafeHeight * 0.5f;

    constexpr int32 CrenelsPerSegment = 4;
    const float CrenelStepX = SafeLength / static_cast<float>(CrenelsPerSegment);
    const float CrenelWidthX = CrenelStepX * 0.52f;
    const float CrenelThicknessY = FMath::Min(SafeThickness * 0.30f, 160.f);
    const float CrenelHeightZ = FMath::Max(SafeHeight * 0.16f, 140.f);
    const float CrenelOffsetY = -(SafeThickness * 0.5f - CrenelThicknessY * 0.5f);
    const float CrenelCenterZ = SafeHeight + CrenelHeightZ * 0.5f;
    const FVector CrenelScale(CrenelWidthX / 100.f, CrenelThicknessY / 100.f, CrenelHeightZ / 100.f);

    const float TotalSpanX = static_cast<float>(SafeSegments) * SafeLength;
    const float BaseStartX = -0.5f * TotalSpanX;

    for (int32 SegIdx = 0; SegIdx < SafeSegments; ++SegIdx)
    {
        const float SegStartX = BaseStartX + static_cast<float>(SegIdx) * SafeLength;
        const float SegCenterX = SegStartX + SafeLength * 0.5f;

        WallISM->AddInstance(FTransform(
            FRotator::ZeroRotator,
            FVector(SegCenterX, 0.f, WallCenterZ),
            WallScale));

        for (int32 CrenelIdx = 0; CrenelIdx < CrenelsPerSegment; ++CrenelIdx)
        {
            const float CrenelX = SegStartX + (static_cast<float>(CrenelIdx) + 0.5f) * CrenelStepX;
            CrenellationISM->AddInstance(FTransform(
                FRotator::ZeroRotator,
                FVector(CrenelX, CrenelOffsetY, CrenelCenterZ),
                CrenelScale));
        }
    }
}
