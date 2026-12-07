#include "World/PoyingProjectile.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

APoyingProjectile::APoyingProjectile()
{
    PrimaryActorTick.bCanEverTick = true;

    CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
    SetRootComponent(CollisionSphere);
    CollisionSphere->InitSphereRadius(24.f);
    CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    CollisionSphere->SetCollisionObjectType(ECC_GameTraceChannel2); // Projectile channel
    CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    CollisionSphere->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap); // WeaponTrace (deflectable!)
    CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> ShaftCylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ArrowConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));

    ArrowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArrowMesh"));
    ArrowMesh->SetupAttachment(CollisionSphere);
    ArrowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (ShaftCylinderFinder.Succeeded())
    {
        ArrowMesh->SetStaticMesh(ShaftCylinderFinder.Object);
    }
    ArrowMesh->SetRelativeLocation(FVector::ZeroVector);
    ArrowMesh->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
    ArrowMesh->SetRelativeScale3D(FVector(0.035f, 0.035f, 0.90f));

    ArrowTipMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArrowTipMesh"));
    ArrowTipMesh->SetupAttachment(CollisionSphere);
    ArrowTipMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (ArrowConeFinder.Succeeded())
    {
        ArrowTipMesh->SetStaticMesh(ArrowConeFinder.Object);
    }
    ArrowTipMesh->SetRelativeLocation(FVector(45.f, 0.f, 0.f));
    ArrowTipMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
    ArrowTipMesh->SetRelativeScale3D(FVector(0.065f, 0.065f, 0.16f));

    ArrowFletchingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArrowFletchingMesh"));
    ArrowFletchingMesh->SetupAttachment(CollisionSphere);
    ArrowFletchingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (ArrowConeFinder.Succeeded())
    {
        ArrowFletchingMesh->SetStaticMesh(ArrowConeFinder.Object);
    }
    ArrowFletchingMesh->SetRelativeLocation(FVector(-42.f, 0.f, 0.f));
    ArrowFletchingMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
    ArrowFletchingMesh->SetRelativeScale3D(FVector(0.085f, 0.085f, 0.16f));
}

void APoyingProjectile::BeginPlay()
{
    Super::BeginPlay();
    InitializeArrowVisuals();
}

void APoyingProjectile::InitializeArrowVisuals()
{
    UStaticMesh* ShaftMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    UStaticMesh* ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));

    if (ArrowMesh)
    {
        if (ShaftMesh)
        {
            ArrowMesh->SetStaticMesh(ShaftMesh);
        }
        ArrowMesh->SetRelativeLocation(FVector::ZeroVector);
        ArrowMesh->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
        ArrowMesh->SetRelativeScale3D(FVector(0.035f, 0.035f, 0.90f));
    }

    if (ArrowTipMesh)
    {
        if (ConeMesh)
        {
            ArrowTipMesh->SetStaticMesh(ConeMesh);
        }
        ArrowTipMesh->SetRelativeLocation(FVector(45.f, 0.f, 0.f));
        ArrowTipMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
        ArrowTipMesh->SetRelativeScale3D(FVector(0.065f, 0.065f, 0.16f));
    }

    if (ArrowFletchingMesh)
    {
        if (ConeMesh)
        {
            ArrowFletchingMesh->SetStaticMesh(ConeMesh);
        }
        ArrowFletchingMesh->SetRelativeLocation(FVector(-42.f, 0.f, 0.f));
        ArrowFletchingMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
        ArrowFletchingMesh->SetRelativeScale3D(FVector(0.085f, 0.085f, 0.16f));
    }

    UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (!BaseMat)
    {
        return;
    }

    auto ApplyArrowTint = [this, BaseMat](UStaticMeshComponent* Comp, TObjectPtr<UMaterialInstanceDynamic>& TargetMID, const FLinearColor& Tint, float MetallicVal, float RoughnessVal)
    {
        if (!Comp)
        {
            return;
        }
        if (!TargetMID)
        {
            TargetMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (TargetMID)
        {
            TargetMID->SetVectorParameterValue(TEXT("Color"), Tint);
            TargetMID->SetVectorParameterValue(TEXT("BaseColor"), Tint);
            TargetMID->SetScalarParameterValue(TEXT("Metallic"), MetallicVal);
            TargetMID->SetScalarParameterValue(TEXT("Roughness"), RoughnessVal);
            Comp->SetMaterial(0, TargetMID);
        }
    };

    ApplyArrowTint(ArrowMesh, ShaftMID, FLinearColor(0.22f, 0.17f, 0.12f, 1.f), 0.35f, 0.65f);
    ApplyArrowTint(ArrowTipMesh, TipMID, FLinearColor(0.84f, 0.88f, 0.94f, 1.f), 0.92f, 0.18f);
    ApplyArrowTint(ArrowFletchingMesh, FletchingMID, FLinearColor(0.76f, 0.10f, 0.08f, 1.f), 0.05f, 0.72f);
}

void APoyingProjectile::LaunchInDirection(const FVector& Direction, float SpeedCm, float LifetimeSec)
{
    const FVector Dir = Direction.GetSafeNormal();
    Velocity = Dir * SpeedCm;
    TimeToLive = LifetimeSec;
    bActive = true;
    SetActorHiddenInGame(false);
    SetActorEnableCollision(true);
    SetActorTickEnabled(true);
    SetActorRotation(Dir.Rotation());
}

bool APoyingProjectile::DeflectByBlade()
{
    if (!bActive)
    {
        return false;
    }
    DeactivateToPool();
    return true;
}

void APoyingProjectile::DeactivateToPool()
{
    bActive = false;
    Velocity = FVector::ZeroVector;
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    SetActorTickEnabled(false);
}

void APoyingProjectile::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (!bActive)
    {
        return;
    }

    TimeToLive -= DeltaSeconds;
    if (TimeToLive <= 0.f)
    {
        DeactivateToPool();
        return;
    }

    const FVector Start = GetActorLocation();
    const FVector End = Start + Velocity * DeltaSeconds;

    if (UWorld* World = GetWorld())
    {
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(PoyingArrowStep), false, this);
        if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
        {
            DeactivateToPool();
            return;
        }
    }

    SetActorLocation(End, false);

    if (UWorld* World = GetWorld())
    {
        const FVector FlightDir = Velocity.GetSafeNormal();
        if (!FlightDir.IsNearlyZero())
        {
            const FVector TipPos = End + FlightDir * 45.f;
            const FVector StreakStart = TipPos - FlightDir * 60.f;
            DrawDebugLine(World, StreakStart, TipPos, FColor(255, 244, 200), false, 0.03f, 0, 1.6f);
        }
    }

    if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        if (Hero->IsAlive() && FVector::DistSquared2D(End, Hero->GetActorLocation()) <= FMath::Square(60.f))
        {
            Hero->ReceiveEnemyHit(Damage, End);
            DeactivateToPool();
        }
    }
}
