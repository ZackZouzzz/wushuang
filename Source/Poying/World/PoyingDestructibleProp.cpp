#include "World/PoyingDestructibleProp.h"
#include "World/PoyingImpactField.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NiagaraFunctionLibrary.h"

APoyingDestructibleProp::APoyingDestructibleProp()
{
    PrimaryActorTick.bCanEverTick = false;

    HitBounds = CreateDefaultSubobject<USphereComponent>(TEXT("HitBounds"));
    SetRootComponent(HitBounds);
    HitBounds->InitSphereRadius(65.f);
    HitBounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    HitBounds->SetCollisionResponseToAllChannels(ECR_Ignore);
    HitBounds->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap); // WeaponTrace
    HitBounds->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

    PropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PropMesh"));
    PropMesh->SetupAttachment(HitBounds);
    PropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void APoyingDestructibleProp::BeginPlay()
{
    Super::BeginPlay();
    if (HitBounds)
    {
        HitBounds->OnComponentBeginOverlap.AddDynamic(this, &APoyingDestructibleProp::OnImpactOverlap);
    }
}

void APoyingDestructibleProp::OnImpactOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (!bIntact || PropType != EPoyingPropType::OilJar)
    {
        return;
    }

    // Knocked-back enemies or charging bosses slamming into an Oil Jar detonate it!
    if (const APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(OtherActor))
    {
        if (Enemy->GetVelocity().Size2D() >= KnockedEnemyTriggerSpeedCm)
        {
            TriggerDestroy(OtherActor);
        }
    }
}

bool APoyingDestructibleProp::TriggerDestroy(AActor* InstigatorActor)
{
    if (!bIntact)
    {
        return false;
    }
    bIntact = false;
    APoyingImpactField::Spawn(*this, GetActorLocation(), GetActorForwardVector(),
        PropType == EPoyingPropType::OilJar ? EPoyingRupture::Jar : EPoyingRupture::Crate);

    if (DestroyFX)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, DestroyFX, GetActorLocation());
    }

    if (PropType == EPoyingPropType::SupplyCrate)
    {
        if (UWorld* World = GetWorld())
        {
            UClass* SpawnCls = PickupClass ? PickupClass.Get() : APoyingPickupActor::StaticClass();
            if (APoyingPickupActor* Spawned = World->SpawnActor<APoyingPickupActor>(SpawnCls, GetActorLocation(), FRotator::ZeroRotator))
            {
                Spawned->InitPickupType(CrateDropType);
            }
        }
    }
    else
    {
        DetonateOilJar(InstigatorActor);
    }

    Destroy();
    return true;
}

void APoyingDestructibleProp::DetonateOilJar(AActor* InstigatorActor)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const FVector Origin = GetActorLocation();
    const float RadiusSq = FMath::Square(ExplosionRadiusCm);

    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Enemy = *It;
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }
        const FVector Offset = Enemy->GetActorLocation() - Origin;
        if (Offset.SizeSquared2D() > RadiusSq)
        {
            continue;
        }

        // Respect wall/closed-gate line of sight
        FHitResult WallHit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(PoyingOilJarLOS), false, this);
        Params.AddIgnoredActor(Enemy);
        if (World->LineTraceSingleByChannel(WallHit, Origin + FVector(0.f, 0.f, 50.f), Enemy->GetActorLocation() + FVector(0.f, 0.f, 50.f), ECC_Visibility, Params))
        {
            continue;
        }

        FPoyingHitRequest BlastReq{};
        BlastReq.Attacker = InstigatorActor ? InstigatorActor : this;
        BlastReq.HitLocation = Enemy->GetActorLocation();
        BlastReq.KnockbackDir = Offset.GetSafeNormal2D();
        BlastReq.Damage = ExplosionDamage;
        BlastReq.KnockbackSpeedCm = 780.f;
        BlastReq.LaunchVerticalSpeedCm = 450.f;
        BlastReq.bBreaksFrontalShield = true;
        BlastReq.bHeavyImpact = true;
        BlastReq.bIgnoreBossPoise = true;
        Enemy->ReceiveBladeHit(BlastReq);
    }
}
