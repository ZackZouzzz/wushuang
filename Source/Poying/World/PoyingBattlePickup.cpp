#include "World/PoyingBattlePickup.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

APoyingBattlePickup::APoyingBattlePickup()
{
    PrimaryActorTick.bCanEverTick = true;

    RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
    SetRootComponent(RootScene);

    VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
    VisualMesh->SetupAttachment(RootScene);
    VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    VisualMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    VisualMesh->SetCastShadow(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (SphereFinder.Succeeded())
    {
        SphereMeshAsset = SphereFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderFinder.Succeeded())
    {
        CylinderMeshAsset = CylinderFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeFinder.Succeeded())
    {
        CubeMeshAsset = CubeFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (MatFinder.Succeeded())
    {
        BaseMaterialAsset = MatFinder.Object;
    }
}

APoyingBattlePickup* APoyingBattlePickup::SpawnPickup(UWorld* World, const FVector& Location, EPoyingPickupType Type)
{
    if (!World)
    {
        return nullptr;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    APoyingBattlePickup* Pickup = World->SpawnActor<APoyingBattlePickup>(APoyingBattlePickup::StaticClass(), Location, FRotator::ZeroRotator, SpawnParams);
    if (Pickup)
    {
        Pickup->ConfigurePickup(Type);
    }
    return Pickup;
}

void APoyingBattlePickup::BeginPlay()
{
    Super::BeginPlay();

    BaseLocation = GetActorLocation();
    ApplyPickupVisuals();
}

void APoyingBattlePickup::ConfigurePickup(EPoyingPickupType NewType)
{
    PickupType = NewType;
    BaseLocation = GetActorLocation();
    ApplyPickupVisuals();
}

void APoyingBattlePickup::ApplyPickupVisuals()
{
    if (!VisualMesh)
    {
        return;
    }

    UStaticMesh* ChosenMesh = SphereMeshAsset.Get();
    FVector MeshScale(0.32f, 0.32f, 0.28f);
    FRotator MeshRot = FRotator::ZeroRotator;
    FLinearColor TintColor(0.95f, 0.86f, 0.58f, 1.f);

    switch (PickupType)
    {
    case EPoyingPickupType::MeatBun:
        ChosenMesh = SphereMeshAsset.Get();
        MeshScale = FVector(0.32f, 0.32f, 0.28f);
        MeshRot = FRotator::ZeroRotator;
        TintColor = FLinearColor(0.95f, 0.86f, 0.58f, 1.f);
        break;
    case EPoyingPickupType::WarWine:
        ChosenMesh = CylinderMeshAsset.Get();
        MeshScale = FVector(0.28f, 0.28f, 0.36f);
        MeshRot = FRotator::ZeroRotator;
        TintColor = FLinearColor(0.72f, 0.14f, 0.10f, 1.f);
        break;
    case EPoyingPickupType::ValorJade:
        ChosenMesh = CubeMeshAsset.Get();
        MeshScale = FVector(0.30f, 0.30f, 0.30f);
        MeshRot = FRotator(35.f, 0.f, 45.f);
        TintColor = FLinearColor(0.14f, 0.80f, 0.44f, 1.f);
        break;
    default:
        break;
    }

    if (ChosenMesh)
    {
        VisualMesh->SetStaticMesh(ChosenMesh);
    }
    VisualMesh->SetRelativeScale3D(MeshScale);
    VisualMesh->SetRelativeRotation(MeshRot);

    UMaterialInterface* BaseMat = BaseMaterialAsset.Get();
    if (!BaseMat)
    {
        BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        BaseMaterialAsset = BaseMat;
    }

    if (BaseMat)
    {
        if (!VisualMID)
        {
            VisualMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (VisualMID)
        {
            VisualMID->SetVectorParameterValue(TEXT("Color"), TintColor);
            VisualMID->SetVectorParameterValue(TEXT("BaseColor"), TintColor);
            VisualMesh->SetMaterial(0, VisualMID);
        }
    }
}

void APoyingBattlePickup::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (bCollected)
    {
        return;
    }

    ElapsedSeconds += DeltaSeconds;
    if (ElapsedSeconds >= LifetimeSeconds)
    {
        Destroy();
        return;
    }

    // Gentle continuous rotation
    AddActorLocalRotation(FRotator(0.f, 110.f * DeltaSeconds, 0.f));

    APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (Hero && Hero->IsAlive())
    {
        const FVector HeroChestLoc = Hero->GetActorLocation() + FVector(0.f, 0.f, 35.f);
        const FVector CurLoc = GetActorLocation();
        const float DistToHero = static_cast<float>(FVector::Dist(CurLoc, HeroChestLoc));

        if (DistToHero <= CollectRangeCm)
        {
            ApplyRewardToHero(Hero);
            return;
        }

        if (bIsMagnetizing || DistToHero <= MagnetRangeCm)
        {
            bIsMagnetizing = true;
            CurrentPullSpeedCm = FMath::FInterpTo(CurrentPullSpeedCm, MaxPullSpeedCm, DeltaSeconds, 8.f);
            const FVector PullDir = (HeroChestLoc - CurLoc).GetSafeNormal();
            const float StepDist = FMath::Min(DistToHero, CurrentPullSpeedCm * DeltaSeconds);
            const FVector NewLoc = CurLoc + PullDir * StepDist;
            SetActorLocation(NewLoc);

            if (static_cast<float>(FVector::Dist(NewLoc, HeroChestLoc)) <= CollectRangeCm)
            {
                ApplyRewardToHero(Hero);
            }
            return;
        }
    }
    else
    {
        bIsMagnetizing = false;
        CurrentPullSpeedCm = 0.f;
    }

    // Gentle vertical bob when idle on the battlefield
    const float BobOffsetZ = FMath::Sin(ElapsedSeconds * 3.5f) * 10.f;
    SetActorLocation(BaseLocation + FVector(0.f, 0.f, BobOffsetZ));
}

void APoyingBattlePickup::ApplyRewardToHero(APoyingHeroCharacter* Hero)
{
    if (bCollected || !Hero || !Hero->IsAlive())
    {
        return;
    }
    bCollected = true;

    FString PopupText;
    FColor PopupColor = FColor::White;

    switch (PickupType)
    {
    case EPoyingPickupType::MeatBun:
        Hero->Heal(3);
        PopupText = TEXT("+3 生命!");
        PopupColor = FColor(120, 255, 140);
        break;
    case EPoyingPickupType::WarWine:
        if (UPoyingCombatComponent* Combat = Hero->GetCombatComponent())
        {
            Combat->AddMusou(35.f);
        }
        PopupText = TEXT("+35% 无双!");
        PopupColor = FColor(255, 195, 65);
        break;
    case EPoyingPickupType::ValorJade:
        Hero->ActivateValorBuff(12.f);
        PopupText = TEXT("武魂附体 +25%攻!");
        PopupColor = FColor(80, 255, 170);
        break;
    default:
        break;
    }

    if (UWorld* World = GetWorld())
    {
        if (!PopupText.IsEmpty())
        {
            DrawDebugString(World, Hero->GetActorLocation() + FVector(0.f, 0.f, 150.f), PopupText, nullptr, PopupColor, 1.35f, true, 1.6f);
        }
    }

    Destroy();
}
