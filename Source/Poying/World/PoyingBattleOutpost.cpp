#include "World/PoyingBattleOutpost.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "World/PoyingBattlePickup.h"

APoyingBattleOutpost::APoyingBattleOutpost()
{
    PrimaryActorTick.bCanEverTick = false;

    OutpostDisplayName = NSLOCTEXT("PoyingOutpost", "DefaultOutpostName", "前线据点");

    OutpostRoot = CreateDefaultSubobject<USceneComponent>(TEXT("OutpostRoot"));
    SetRootComponent(OutpostRoot);

    PlinthMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlinthMesh"));
    PlinthMesh->SetupAttachment(OutpostRoot);
    PlinthMesh->SetRelativeLocation(FVector(0.f, 0.f, 35.f));
    PlinthMesh->SetRelativeScale3D(FVector(3.4f, 3.4f, 0.7f));
    PlinthMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    PlinthMesh->SetCollisionResponseToAllChannels(ECR_Block);

    BannerPoleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BannerPoleMesh"));
    BannerPoleMesh->SetupAttachment(OutpostRoot);
    BannerPoleMesh->SetRelativeLocation(FVector(0.f, 0.f, 410.f));
    BannerPoleMesh->SetRelativeScale3D(FVector(0.16f, 0.16f, 7.6f));
    BannerPoleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BannerPoleMesh->SetCollisionResponseToAllChannels(ECR_Ignore);

    BannerFlagMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BannerFlagMesh"));
    BannerFlagMesh->SetupAttachment(OutpostRoot);
    BannerFlagMesh->SetRelativeLocation(FVector(0.f, 105.f, 620.f));
    BannerFlagMesh->SetRelativeScale3D(FVector(0.06f, 2.0f, 2.5f));
    BannerFlagMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BannerFlagMesh->SetCollisionResponseToAllChannels(ECR_Ignore);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeFinder.Succeeded())
    {
        CubeMeshAsset = CubeFinder.Object;
        PlinthMesh->SetStaticMesh(CubeMeshAsset);
        BannerFlagMesh->SetStaticMesh(CubeMeshAsset);
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderFinder.Succeeded())
    {
        CylinderMeshAsset = CylinderFinder.Object;
        BannerPoleMesh->SetStaticMesh(CylinderMeshAsset);
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (MatFinder.Succeeded())
    {
        BaseMaterialAsset = MatFinder.Object;
    }
}

void APoyingBattleOutpost::BeginPlay()
{
    Super::BeginPlay();
    UpdateBannerVisuals();
}

void APoyingBattleOutpost::RegisterGarrisonEnemy(APoyingEnemyCharacter* Enemy)
{
    if (!Enemy || bIsCaptured)
    {
        return;
    }

    const TWeakObjectPtr<APoyingEnemyCharacter> WeakEnemy(Enemy);
    if (!GarrisonEnemies.Contains(WeakEnemy))
    {
        GarrisonEnemies.Add(WeakEnemy);
    }

    if (Enemy->GetEnemyKind() == EPoyingEnemyKind::Captain)
    {
        GarrisonCaptain = Enemy;
        if (!GarrisonCaptains.Contains(WeakEnemy))
        {
            GarrisonCaptains.Add(WeakEnemy);
        }
    }

    Enemy->OnEnemyDefeated.AddUniqueDynamic(this, &APoyingBattleOutpost::HandleGarrisonEnemyDefeated);
}

int32 APoyingBattleOutpost::GetRemainingGarrisonCount() const
{
    int32 LivingCount = 0;
    for (const TWeakObjectPtr<APoyingEnemyCharacter>& WeakEnemy : GarrisonEnemies)
    {
        if (const APoyingEnemyCharacter* Enemy = WeakEnemy.Get())
        {
            if (Enemy->IsAlive())
            {
                ++LivingCount;
            }
        }
    }
    return LivingCount;
}

void APoyingBattleOutpost::HandleGarrisonEnemyDefeated(APoyingEnemyCharacter* DefeatedEnemy)
{
    if (!DefeatedEnemy || bIsCaptured)
    {
        return;
    }

    bool bAllCaptainsDefeated = false;
    if (GarrisonCaptains.Num() > 0)
    {
        bAllCaptainsDefeated = true;
        for (const TWeakObjectPtr<APoyingEnemyCharacter>& WeakCaptain : GarrisonCaptains)
        {
            if (const APoyingEnemyCharacter* Captain = WeakCaptain.Get())
            {
                if (Captain->IsAlive())
                {
                    bAllCaptainsDefeated = false;
                    break;
                }
            }
        }
    }

    const bool bAllGarrisonDefeated = (GetRemainingGarrisonCount() == 0);
    if (bAllCaptainsDefeated || bAllGarrisonDefeated)
    {
        CompleteCapture();
    }
}

void APoyingBattleOutpost::UpdateBannerVisuals()
{
    UMaterialInterface* BaseMat = BaseMaterialAsset.Get();
    if (!BaseMat)
    {
        BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        BaseMaterialAsset = BaseMat;
    }

    if (!BaseMat)
    {
        return;
    }

    if (PlinthMesh)
    {
        if (!PlinthMID)
        {
            PlinthMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (PlinthMID)
        {
            const FLinearColor StoneColor(0.36f, 0.34f, 0.31f, 1.f);
            PlinthMID->SetVectorParameterValue(TEXT("Color"), StoneColor);
            PlinthMID->SetVectorParameterValue(TEXT("BaseColor"), StoneColor);
            PlinthMesh->SetMaterial(0, PlinthMID);
        }
    }

    if (BannerPoleMesh)
    {
        if (!PoleMID)
        {
            PoleMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (PoleMID)
        {
            const FLinearColor PoleColor = bIsCaptured
                ? FLinearColor(0.86f, 0.68f, 0.22f, 1.f)
                : FLinearColor(0.24f, 0.16f, 0.10f, 1.f);
            PoleMID->SetVectorParameterValue(TEXT("Color"), PoleColor);
            PoleMID->SetVectorParameterValue(TEXT("BaseColor"), PoleColor);
            BannerPoleMesh->SetMaterial(0, PoleMID);
        }
    }

    if (BannerFlagMesh)
    {
        if (!BannerFlagMID)
        {
            BannerFlagMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (BannerFlagMID)
        {
            const FLinearColor FlagColor = bIsCaptured
                ? FLinearColor(0.14f, 0.66f, 0.96f, 1.f)
                : FLinearColor(0.58f, 0.06f, 0.06f, 1.f);
            BannerFlagMID->SetVectorParameterValue(TEXT("Color"), FlagColor);
            BannerFlagMID->SetVectorParameterValue(TEXT("BaseColor"), FlagColor);
            BannerFlagMesh->SetMaterial(0, BannerFlagMID);
        }
    }
}

void APoyingBattleOutpost::CompleteCapture()
{
    if (bIsCaptured)
    {
        return;
    }

    bIsCaptured = true;
    UpdateBannerVisuals();

    if (UWorld* World = GetWorld())
    {
        const FVector BaseLoc = GetActorLocation();
        const FVector BunLoc = BaseLoc + FVector(-220.f, -220.f, 55.f);
        const FVector WineLoc = BaseLoc + FVector(220.f, -220.f, 55.f);
        APoyingBattlePickup::SpawnPickup(World, BunLoc, EPoyingPickupType::MeatBun);
        APoyingBattlePickup::SpawnPickup(World, WineLoc, EPoyingPickupType::WarWine);
    }

    OnOutpostCaptured.Broadcast(this);
}
