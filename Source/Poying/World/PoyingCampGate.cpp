#include "World/PoyingCampGate.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NavAreas/NavArea_Default.h"
#include "NavAreas/NavArea_Null.h"
#include "NavigationInvokerComponent.h"
#include "NavigationSystem.h"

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
    GateBlocker->SetCanEverAffectNavigation(true);
    GateBlocker->bDynamicObstacle = true;
    GateBlocker->SetAreaClassOverride(UNavArea_Null::StaticClass());

    LeftDoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftDoorMesh"));
    LeftDoorMesh->SetupAttachment(Root);
    LeftDoorMesh->SetRelativeLocation(FVector(0.f, -210.f, 0.f));
    LeftDoorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LeftDoorMesh->SetCanEverAffectNavigation(false);

    RightDoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightDoorMesh"));
    RightDoorMesh->SetupAttachment(Root);
    RightDoorMesh->SetRelativeLocation(FVector(0.f, 210.f, 0.f));
    RightDoorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RightDoorMesh->SetCanEverAffectNavigation(false);

    GateNavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("GateNavInvoker"));
    GateNavInvoker->SetGenerationRadii(4500.f, 5500.f);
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
        // Closed gate blocks Pawn AND Visibility + registers NavArea_Null obstacle; Open gate unregisters obstacle cleanly.
        GateBlocker->SetCollisionEnabled(bIsOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
        GateBlocker->bDynamicObstacle = !bIsOpen;
        GateBlocker->SetCanEverAffectNavigation(!bIsOpen);
        GateBlocker->SetAreaClassOverride(bIsOpen ? UNavArea_Default::StaticClass() : UNavArea_Null::StaticClass());
        if (bIsOpen)
        {
            FNavigationSystem::UnregisterComponent(*GateBlocker);
        }
        else
        {
            FNavigationSystem::RegisterComponent(*GateBlocker);
        }
        FNavigationSystem::UpdateComponentData(*GateBlocker);
        if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
        {
            NavSys->UpdateComponentInNavOctree(*GateBlocker);
            const FBox DirtyBox = GateBlocker->Bounds.GetBox().ExpandBy(FVector(500.f, 500.f, 300.f));
            NavSys->AddDirtyArea(DirtyBox, ENavigationDirtyFlag::All);
        }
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
