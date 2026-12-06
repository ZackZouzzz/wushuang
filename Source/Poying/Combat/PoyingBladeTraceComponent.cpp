#include "Combat/PoyingBladeTraceComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

UPoyingBladeTraceComponent::UPoyingBladeTraceComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UPoyingBladeTraceComponent::ConfigureWeaponMesh(UPrimitiveComponent* WeaponMesh, FName RootSocket, FName MidSocket, FName TipSocket)
{
    ActiveWeaponMesh = WeaponMesh;
    BladeRootSocket = RootSocket;
    BladeMidSocket = MidSocket;
    BladeTipSocket = TipSocket;
}

void UPoyingBladeTraceComponent::BeginBladeSweep()
{
    bSweeping = true;
    bHasPreviousSample = false;
    StruckActors.Reset();
    SetComponentTickEnabled(true);

    if (ActiveWeaponMesh.IsValid())
    {
        SampleSocketPositions(PrevRoot, PrevMid, PrevTip);
        bHasPreviousSample = true;
    }
}

void UPoyingBladeTraceComponent::EndBladeSweep()
{
    bSweeping = false;
    bHasPreviousSample = false;
    SetComponentTickEnabled(false);
}

void UPoyingBladeTraceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!bSweeping || !ActiveWeaponMesh.IsValid())
    {
        return;
    }

    FVector CurRoot, CurMid, CurTip;
    SampleSocketPositions(CurRoot, CurMid, CurTip);

    if (!bHasPreviousSample)
    {
        PrevRoot = CurRoot;
        PrevMid = CurMid;
        PrevTip = CurTip;
        bHasPreviousSample = true;
        return;
    }

    // Subdivide sweep automatically when single-frame blade rotation exceeds MaxDegreesPerSubstep (25 deg)
    const FVector PrevDir = (PrevTip - PrevRoot).GetSafeNormal();
    const FVector CurDir = (CurTip - CurRoot).GetSafeNormal();
    const float AngleDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(PrevDir, CurDir), -1.f, 1.f)));
    const int32 Substeps = FMath::Clamp(FMath::CeilToInt(AngleDeg / FMath::Max(5.f, MaxDegreesPerSubstep)), 1, 6);

    FVector StepPrevRoot = PrevRoot;
    FVector StepPrevMid = PrevMid;
    FVector StepPrevTip = PrevTip;

    for (int32 Step = 1; Step <= Substeps; ++Step)
    {
        const float Alpha = static_cast<float>(Step) / static_cast<float>(Substeps);
        const FVector StepCurRoot = FMath::Lerp(PrevRoot, CurRoot, Alpha);
        const FVector StepCurMid = FMath::Lerp(PrevMid, CurMid, Alpha);
        const FVector StepCurTip = FMath::Lerp(PrevTip, CurTip, Alpha);

        SweepSegment(StepPrevRoot, StepCurRoot);
        SweepSegment(StepPrevMid, StepCurMid);
        SweepSegment(StepPrevTip, StepCurTip);

        if (bDrawDebugArc && GetWorld())
        {
            DrawDebugLine(GetWorld(), StepPrevTip, StepCurTip, FColor::Red, false, 0.35f, 0, 2.f);
            DrawDebugLine(GetWorld(), StepPrevMid, StepCurMid, FColor::Yellow, false, 0.35f, 0, 1.5f);
            DrawDebugLine(GetWorld(), StepCurRoot, StepCurTip, FColor::Green, false, 0.25f, 0, 1.f);
        }

        StepPrevRoot = StepCurRoot;
        StepPrevMid = StepCurMid;
        StepPrevTip = StepCurTip;
    }

    PrevRoot = CurRoot;
    PrevMid = CurMid;
    PrevTip = CurTip;
}

void UPoyingBladeTraceComponent::SampleSocketPositions(FVector& OutRoot, FVector& OutMid, FVector& OutTip) const
{
    const UPrimitiveComponent* MeshComp = ActiveWeaponMesh.Get();
    if (!MeshComp)
    {
        const FVector Origin = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
        OutRoot = OutMid = OutTip = Origin;
        return;
    }

    OutRoot = MeshComp->DoesSocketExist(BladeRootSocket) ? MeshComp->GetSocketLocation(BladeRootSocket) : MeshComp->GetComponentLocation();
    OutTip = MeshComp->DoesSocketExist(BladeTipSocket) ? MeshComp->GetSocketLocation(BladeTipSocket) : (OutRoot + MeshComp->GetForwardVector() * 220.f);
    OutMid = MeshComp->DoesSocketExist(BladeMidSocket) ? MeshComp->GetSocketLocation(BladeMidSocket) : ((OutRoot + OutTip) * 0.5f);
}

void UPoyingBladeTraceComponent::SweepSegment(const FVector& Start, const FVector& End)
{
    UWorld* World = GetWorld();
    AActor* OwnerActor = GetOwner();
    if (!World || !OwnerActor)
    {
        return;
    }

    TArray<FHitResult> Hits;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(PoyingBladeSweep), false, OwnerActor);
    const FCollisionShape Sphere = FCollisionShape::MakeSphere(TraceSphereRadiusCm);

    // ECC_GameTraceChannel1 is registered as "WeaponTrace" in Config/DefaultEngine.ini
    if (!World->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, ECC_GameTraceChannel1, Sphere, Params))
    {
        return;
    }

    for (const FHitResult& Hit : Hits)
    {
        AActor* HitActor = Hit.GetActor();
        if (!HitActor || HitActor == OwnerActor || StruckActors.Contains(HitActor))
        {
            continue;
        }
        if (IsBlockedByWall(HitActor))
        {
            continue;
        }

        StruckActors.Add(HitActor);
        if (bDrawDebugArc)
        {
            DrawDebugSphere(World, Hit.ImpactPoint, 18.f, 8, FColor::Cyan, false, 0.4f);
        }
        OnBladeHitActor.Broadcast(HitActor, Hit);
    }
}

bool UPoyingBladeTraceComponent::IsBlockedByWall(const AActor* Target) const
{
    UWorld* World = GetWorld();
    const AActor* OwnerActor = GetOwner();
    if (!World || !OwnerActor || !Target)
    {
        return false;
    }

    FHitResult WallHit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(PoyingBladeWallCheck), false, OwnerActor);
    Params.AddIgnoredActor(Target);

    const FVector ChestStart = OwnerActor->GetActorLocation() + FVector(0.f, 0.f, 50.f);
    const FVector TargetCenter = Target->GetActorLocation() + FVector(0.f, 0.f, 50.f);
    return World->LineTraceSingleByChannel(WallHit, ChestStart, TargetCenter, ECC_Visibility, Params);
}
