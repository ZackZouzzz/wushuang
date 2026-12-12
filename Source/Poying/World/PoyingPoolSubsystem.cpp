#include "World/PoyingPoolSubsystem.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "World/PoyingBladeWaveProjectile.h"
#include "World/PoyingProjectile.h"

void UPoyingPoolSubsystem::Deinitialize()
{
    ArrowPool.Reset();
    BladeWavePool.Reset();
    EnemyPool.Reset();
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

APoyingBladeWaveProjectile* UPoyingPoolSubsystem::SpawnPooledBladeWave(
    AActor* InstigatorActor,
    const FVector& SpawnLocation,
    const FVector& Direction,
    float MaxRangeCm,
    int32 Damage,
    int32 AuraTier,
    bool bIsExBurst)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    FVector SafeDir = Direction.GetSafeNormal();
    if (SafeDir.IsNearlyZero() && InstigatorActor)
    {
        SafeDir = InstigatorActor->GetActorForwardVector().GetSafeNormal();
    }
    if (SafeDir.IsNearlyZero())
    {
        SafeDir = FVector::ForwardVector;
    }

    for (int32 i = BladeWavePool.Num() - 1; i >= 0; --i)
    {
        APoyingBladeWaveProjectile* Candidate = BladeWavePool[i].Get();
        if (!Candidate)
        {
            BladeWavePool.RemoveAtSwap(i);
            continue;
        }
        if (!Candidate->IsActiveWave())
        {
            Candidate->ActivateWave(InstigatorActor, SpawnLocation, SafeDir, MaxRangeCm, Damage, AuraTier, bIsExBurst);
            return Candidate;
        }
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    SpawnParams.Owner = InstigatorActor;
    SpawnParams.Instigator = Cast<APawn>(InstigatorActor);

    APoyingBladeWaveProjectile* NewWave = World->SpawnActor<APoyingBladeWaveProjectile>(
        APoyingBladeWaveProjectile::StaticClass(),
        SpawnLocation,
        SafeDir.Rotation(),
        SpawnParams);
    if (NewWave)
    {
        BladeWavePool.Add(NewWave);
        NewWave->ActivateWave(InstigatorActor, SpawnLocation, SafeDir, MaxRangeCm, Damage, AuraTier, bIsExBurst);
    }
    return NewWave;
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

    for (int32 i = BladeWavePool.Num() - 1; i >= 0; --i)
    {
        APoyingBladeWaveProjectile* Wave = BladeWavePool[i].Get();
        if (!Wave)
        {
            BladeWavePool.RemoveAtSwap(i);
            continue;
        }
        if (Wave->IsActiveWave())
        {
            Wave->DeactivateWave();
        }
    }
}

APoyingEnemyCharacter* UPoyingPoolSubsystem::SpawnPooledEnemy(
    TSubclassOf<APoyingEnemyCharacter> EnemyClass,
    const FVector& SpawnLocation,
    const FRotator& SpawnRotation)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    UClass* DesiredClass = EnemyClass ? EnemyClass.Get() : APoyingEnemyCharacter::StaticClass();

    for (int32 i = EnemyPool.Num() - 1; i >= 0; --i)
    {
        APoyingEnemyCharacter* Candidate = EnemyPool[i].Get();
        if (!Candidate)
        {
            EnemyPool.RemoveAtSwap(i);
            continue;
        }
        if (Candidate->IsDormantInPool() && Candidate->GetClass() == DesiredClass)
        {
            Candidate->ActivateFromPool(SpawnLocation, SpawnRotation);
            return Candidate;
        }
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    APoyingEnemyCharacter* NewEnemy = World->SpawnActor<APoyingEnemyCharacter>(DesiredClass, SpawnLocation, SpawnRotation, SpawnParams);
    if (NewEnemy)
    {
        NewEnemy->SetManagedByPool(true);
        NewEnemy->ActivateFromPool(SpawnLocation, SpawnRotation);
        EnemyPool.Add(NewEnemy);
    }
    return NewEnemy;
}

void UPoyingPoolSubsystem::ReturnPooledEnemy(APoyingEnemyCharacter* Enemy)
{
    if (!Enemy || Enemy->IsDormantInPool())
    {
        return;
    }
    Enemy->DeactivateToPool();
}

void UPoyingPoolSubsystem::PrewarmEnemies(TSubclassOf<APoyingEnemyCharacter> EnemyClass, int32 Count)
{
    UWorld* World = GetWorld();
    if (!World || Count <= 0)
    {
        return;
    }

    UClass* DesiredClass = EnemyClass ? EnemyClass.Get() : APoyingEnemyCharacter::StaticClass();
    const FVector ParkLocation(0.f, 0.f, -50000.f);

    for (int32 Idx = 0; Idx < Count; ++Idx)
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        APoyingEnemyCharacter* NewEnemy = World->SpawnActor<APoyingEnemyCharacter>(DesiredClass, ParkLocation, FRotator::ZeroRotator, SpawnParams);
        if (NewEnemy)
        {
            NewEnemy->SetManagedByPool(true);
            NewEnemy->DeactivateToPool();
            EnemyPool.Add(NewEnemy);
        }
    }
}

void UPoyingPoolSubsystem::ReleaseAllActivePooledEnemies()
{
    for (int32 i = EnemyPool.Num() - 1; i >= 0; --i)
    {
        APoyingEnemyCharacter* Enemy = EnemyPool[i].Get();
        if (!Enemy)
        {
            EnemyPool.RemoveAtSwap(i);
            continue;
        }
        if (!Enemy->IsDormantInPool())
        {
            Enemy->DeactivateToPool();
        }
    }
}

int32 UPoyingPoolSubsystem::GetActivePooledEnemyCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<APoyingEnemyCharacter>& Ptr : EnemyPool)
    {
        if (const APoyingEnemyCharacter* Enemy = Ptr.Get())
        {
            if (!Enemy->IsDormantInPool())
            {
                ++Count;
            }
        }
    }
    return Count;
}

int32 UPoyingPoolSubsystem::GetDormantPooledEnemyCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<APoyingEnemyCharacter>& Ptr : EnemyPool)
    {
        if (const APoyingEnemyCharacter* Enemy = Ptr.Get())
        {
            if (Enemy->IsDormantInPool())
            {
                ++Count;
            }
        }
    }
    return Count;
}

int32 UPoyingPoolSubsystem::GetTotalPooledEnemyCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<APoyingEnemyCharacter>& Ptr : EnemyPool)
    {
        if (Ptr.IsValid())
        {
            ++Count;
        }
    }
    return Count;
}
