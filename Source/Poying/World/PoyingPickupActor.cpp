#include "World/PoyingPickupActor.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"

APoyingPickupActor::APoyingPickupActor()
{
    PrimaryActorTick.bCanEverTick = false;

    TriggerSphere = CreateDefaultSubobject<USphereComponent>(TEXT("TriggerSphere"));
    SetRootComponent(TriggerSphere);
    TriggerSphere->InitSphereRadius(105.f);
    TriggerSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    TriggerSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    TriggerSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

    PickupMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupMesh"));
    PickupMesh->SetupAttachment(TriggerSphere);
    PickupMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void APoyingPickupActor::BeginPlay()
{
    Super::BeginPlay();
    if (TriggerSphere)
    {
        TriggerSphere->OnComponentBeginOverlap.AddDynamic(this, &APoyingPickupActor::OnPickupOverlap);
    }
}

void APoyingPickupActor::OnPickupOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(OtherActor);
    if (!Hero || !Hero->IsAlive())
    {
        return;
    }

    if (PickupType == EPoyingPickupType::WarWine)
    {
        if (UPoyingCombatComponent* Combat = Hero->FindComponentByClass<UPoyingCombatComponent>())
        {
            Combat->AddMusou(MusouAmount);
        }
    }
    else
    {
        Hero->Heal(HealAmount);
    }

    Destroy();
}
