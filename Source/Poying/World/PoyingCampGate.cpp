#include "World/PoyingCampGate.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"

APoyingCampGate::APoyingCampGate()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    GateBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("GateBlocker"));
    GateBlocker->SetupAttachment(Root);
    GateBlocker->SetBoxExtent(FVector(42.f, 220.f, 220.f));
    GateBlocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    GateBlocker->SetCollisionResponseToAllChannels(ECR_Block);

    LeftDoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftDoorMesh"));
    LeftDoorMesh->SetupAttachment(Root);
    LeftDoorMesh->SetRelativeLocation(FVector(0.f, -210.f, 0.f));
    LeftDoorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    RightDoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightDoorMesh"));
    RightDoorMesh->SetupAttachment(Root);
    RightDoorMesh->SetRelativeLocation(FVector(0.f, 210.f, 0.f));
    RightDoorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void APoyingCampGate::SetGateOpen(bool bOpen, bool bInstant)
{
    bIsOpen = bOpen;
    if (bInstant)
    {
        OpenAlpha = bIsOpen ? 1.f : 0.f;
    }
    ApplyDoorVisualAndCollision();
}

void APoyingCampGate::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const float Target = bIsOpen ? 1.f : 0.f;
    if (!FMath::IsNearlyEqual(OpenAlpha, Target))
    {
        OpenAlpha = FMath::FInterpConstantTo(OpenAlpha, Target, DeltaSeconds, OpenSpeed);
        ApplyDoorVisualAndCollision();
    }
}

void APoyingCampGate::ApplyDoorVisualAndCollision()
{
    if (GateBlocker)
    {
        // Closed gate blocks Pawn AND Visibility so blades cannot hit enemies behind a closed gate.
        GateBlocker->SetCollisionEnabled(bIsOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    }
    if (LeftDoorMesh)
    {
        LeftDoorMesh->SetRelativeRotation(FRotator(0.f, -OpenAngleDeg * OpenAlpha, 0.f));
    }
    if (RightDoorMesh)
    {
        RightDoorMesh->SetRelativeRotation(FRotator(0.f, OpenAngleDeg * OpenAlpha, 0.f));
    }
}
