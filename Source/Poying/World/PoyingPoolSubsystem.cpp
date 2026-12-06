#include "World/PoyingPoolSubsystem.h"
#include "Engine/World.h"
#include "World/PoyingProjectile.h"

void UPoyingPoolSubsystem::Deinitialize()
{
    ArrowPool.Reset();
    Super::Deinitialize();
}

APoyingProjectile* UPoyingPoolSubsystem::SpawnPooledArrow(TSubclassOf<APoyingProjectile> ArrowClass, const FVector& SpawnLocation, const FVector& Direction, float SpeedCm, float LifetimeSec)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    UClass* DesiredClass = ArrowClass ? ArrowClass.Get() : APoyingProjectile::StaticClass();

    for (int32 i = ArrowPool.Num() - 1; i >= 0; --i)
    {
        APoyingProjectile* Candidate = ArrowPool[i].Get();
        if (!Candidate)
        {
            ArrowPool.RemoveAtSwap(i);
            continue;
        }
        if (!Candidate->IsActiveProjectile() && Candidate->IsA(DesiredClass))
        {
            Candidate->SetActorLocation(SpawnLocation, false);
            Candidate->LaunchInDirection(Direction, SpeedCm, LifetimeSec);
            return Candidate;
        }
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    APoyingProjectile* NewArrow = World->SpawnActor<APoyingProjectile>(DesiredClass, SpawnLocation, Direction.Rotation(), SpawnParams);
    if (NewArrow)
    {
        ArrowPool.Add(NewArrow);
        NewArrow->LaunchInDirection(Direction, SpeedCm, LifetimeSec);
    }
    return NewArrow;
}

void UPoyingPoolSubsystem::ClearAllActiveProjectiles()
{
    for (const TWeakObjectPtr<APoyingProjectile>& Ptr : ArrowPool)
    {
        if (APoyingProjectile* Arrow = Ptr.Get())
        {
            if (Arrow->IsActiveProjectile())
            {
                Arrow->DeactivateToPool();
            }
        }
    }
}
