#include "World/PoyingProjectile.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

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

    ArrowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArrowMesh"));
    ArrowMesh->SetupAttachment(CollisionSphere);
    ArrowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void APoyingProjectile::LaunchInDirection(const FVector& Direction, float SpeedCm, float LifetimeSec)
{
    const FVector Dir = Direction.GetSafeNormal();
    Velocity = Dir * SpeedCm;
    TimeToLive = LifetimeSec;
    bActive = true;
    SetActorRotation(Dir.Rotation());
}

bool APoyingProjectile::DeflectByBlade()
{
    if (!bActive)
    {
        return false;
    }
    bActive = false;
    Destroy();
    return true;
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
        bActive = false;
        Destroy();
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
            bActive = false;
            Destroy();
            return;
        }
    }

    SetActorLocation(End, true);
}
