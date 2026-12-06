#include "World/PoyingDrillArenaDirector.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "World/PoyingDestructibleProp.h"
#include "World/PoyingPoolSubsystem.h"

APoyingDrillArenaDirector::APoyingDrillArenaDirector()
{
    PrimaryActorTick.bCanEverTick = false;
}

void APoyingDrillArenaDirector::BeginPlay()
{
    Super::BeginPlay();
    ResetArena();
}

void APoyingDrillArenaDirector::ToggleDrillPreset()
{
    ActivePreset = (ActivePreset == EPoyingDrillPreset::GateDrill6)
        ? EPoyingDrillPreset::Siege30
        : EPoyingDrillPreset::GateDrill6;
    ResetArena();
}

void APoyingDrillArenaDirector::ClearSpawnedActors()
{
    for (const TWeakObjectPtr<AActor>& Ptr : SpawnedActors)
    {
        if (AActor* Actor = Ptr.Get())
        {
            Actor->Destroy();
        }
    }
    SpawnedActors.Reset();

    if (UPoyingPoolSubsystem* Pool = GetWorld() ? GetWorld()->GetSubsystem<UPoyingPoolSubsystem>() : nullptr)
    {
        Pool->ClearAllActiveProjectiles();
    }
}

void APoyingDrillArenaDirector::SpawnEnemy(TSubclassOf<APoyingEnemyCharacter> ClassToSpawn, const FVector& OffsetCm, float FacingYawDeg)
{
    UWorld* World = GetWorld();
    if (!World || !ClassToSpawn)
    {
        return;
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    const FVector SpawnLoc = GetActorLocation() + OffsetCm;
    if (APoyingEnemyCharacter* Enemy = World->SpawnActor<APoyingEnemyCharacter>(ClassToSpawn, SpawnLoc, FRotator(0.f, FacingYawDeg, 0.f), Params))
    {
        SpawnedActors.Add(Enemy);
    }
}

void APoyingDrillArenaDirector::ResetArena()
{
    ClearSpawnedActors();

    const FVector Origin = GetActorLocation();
    if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        Hero->SetActorLocation(Origin);
        Hero->SetActorRotation(FRotator::ZeroRotator);
        Hero->SetCurrentHP(Hero->GetMaxHP());
        Hero->ClearHardLockOn();

        if (ActivePreset == EPoyingDrillPreset::Siege30)
        {
            if (UPoyingCombatComponent* Combat = Hero->FindComponentByClass<UPoyingCombatComponent>())
            {
                Combat->AddMusou(100.f);
            }
        }
    }

    if (ActivePreset == EPoyingDrillPreset::GateDrill6)
    {
        // Classic "一刀扫五人" arc + frontal shieldman + flank archer
        for (int32 i = 0; i < 5; ++i)
        {
            const float AngleRad = (i - 2) * 0.43f;
            const FVector Offset(FMath::Cos(AngleRad) * 245.f, FMath::Sin(AngleRad) * 245.f, 0.f);
            SpawnEnemy(InfantryClass, Offset, 180.f);
        }
        SpawnEnemy(ShieldClass, FVector(460.f, 30.f, 0.f), 180.f);
        SpawnEnemy(ArcherClass, FVector(640.f, -380.f, 0.f), 155.f);
    }
    else
    {
        // 30-enemy Siege benchmark formation matching Core/Training.h
        for (int32 i = 0; i < 30; ++i)
        {
            const int32 Row = i / 10;
            const int32 Col = i % 10;
            const float AngleRad = (Col - 4.5f) * 0.31f;
            const float DistCm = 255.f + Row * 145.f;
            const FVector Offset(FMath::Cos(AngleRad) * DistCm, FMath::Sin(AngleRad) * DistCm, 0.f);

            TSubclassOf<APoyingEnemyCharacter> Cls = InfantryClass;
            if (i == 24 && CaptainClass) Cls = CaptainClass;
            else if ((i == 21 || i == 28) && ArcherClass) Cls = ArcherClass;
            else if ((i % 7 == 5) && ShieldClass) Cls = ShieldClass;

            SpawnEnemy(Cls, Offset, 180.f + FMath::RadiansToDegrees(AngleRad * 0.3f));
        }
    }

    if (OilJarClass && GetWorld())
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
        if (APoyingDestructibleProp* Jar = GetWorld()->SpawnActor<APoyingDestructibleProp>(OilJarClass, Origin + FVector(380.f, 220.f, 0.f), FRotator::ZeroRotator, Params))
        {
            SpawnedActors.Add(Jar);
        }
    }
}
