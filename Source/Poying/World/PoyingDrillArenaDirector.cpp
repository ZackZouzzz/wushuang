#include "World/PoyingDrillArenaDirector.h"
#include "AI/PoyingCrowdSubsystem.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Characters/PoyingHeroCharacter.h"
#include "Combat/PoyingCombatComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "World/PoyingDestructibleProp.h"
#include "World/PoyingPoolSubsystem.h"
#include "World/PoyingImpactField.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

APoyingDrillArenaDirector::APoyingDrillArenaDirector()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.2f;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Floor(TEXT("/Game/Poying/VFX/Materials/M_Court_Slate"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Walls(TEXT("/Game/Poying/VFX/Materials/M_Court_Masonry"));
    Slate = Floor.Object;
    Masonry = Walls.Object;
}

void APoyingDrillArenaDirector::BeginPlay()
{
    Super::BeginPlay();
    DressCourtyard();
    ResetArena();
}

void APoyingDrillArenaDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    if (UPoyingCrowdSubsystem* Crowd = World->GetSubsystem<UPoyingCrowdSubsystem>())
    {
        if (APoyingHeroCharacter* Hero = Cast<APoyingHeroCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
        {
            Crowd->UpdateCrowdPerformanceBudgets(Hero->GetActorLocation());
        }
    }
}

void APoyingDrillArenaDirector::ToggleDrillPreset()
{
    switch (ActivePreset)
    {
    case EPoyingDrillPreset::GateDrill6:
        ActivePreset = EPoyingDrillPreset::Siege30;
        break;
    case EPoyingDrillPreset::Siege30:
        ActivePreset = EPoyingDrillPreset::Musou100;
        break;
    case EPoyingDrillPreset::Musou100:
    default:
        ActivePreset = EPoyingDrillPreset::GateDrill6;
        break;
    }
    ResetArena();
}

void APoyingDrillArenaDirector::ClearSpawnedActors()
{
    for (TActorIterator<APoyingImpactField> It(GetWorld()); It; ++It)
    {
        It->Destroy();
    }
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

        if (ActivePreset == EPoyingDrillPreset::Siege30 || ActivePreset == EPoyingDrillPreset::Musou100)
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
    else if (ActivePreset == EPoyingDrillPreset::Siege30)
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
    else
    {
        // 100-Enemy Musou Benchmark: 100 Infantry (10x10 phalanx) + 5 Elites + 1 General
        for (int32 Row = 0; Row < 10; ++Row)
        {
            const float X = 300.f + Row * 150.f;
            for (int32 Col = 0; Col < 10; ++Col)
            {
                const float Y = -675.f + Col * 150.f;
                SpawnEnemy(InfantryClass, FVector(X, Y, 0.f), 180.f);
            }
        }

        // 3 Shield vanguard elites in front of the phalanx
        SpawnEnemy(ShieldClass, FVector(210.f, -220.f, 0.f), 180.f);
        SpawnEnemy(ShieldClass, FVector(210.f, 0.f, 0.f), 180.f);
        SpawnEnemy(ShieldClass, FVector(210.f, 220.f, 0.f), 180.f);

        // 2 Captain (or Shield fallback) flank elites at Y = ±450
        TSubclassOf<APoyingEnemyCharacter> FlankEliteClass = CaptainClass ? CaptainClass : ShieldClass;
        SpawnEnemy(FlankEliteClass, FVector(750.f, -450.f, 0.f), 180.f);
        SpawnEnemy(FlankEliteClass, FVector(750.f, 450.f, 0.f), 180.f);

        // 1 Camp General Boss commanding behind the phalanx
        SpawnEnemy(GeneralClass, FVector(1850.f, 0.f, 0.f), 180.f);
    }

    if (OilJarClass && GetWorld())
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

        if (ActivePreset == EPoyingDrillPreset::Musou100)
        {
            static const FVector JarOffsets[4] = {
                FVector(480.f, -320.f, 0.f),
                FVector(480.f, 320.f, 0.f),
                FVector(1050.f, -420.f, 0.f),
                FVector(1050.f, 420.f, 0.f)
            };
            for (const FVector& JarOffset : JarOffsets)
            {
                if (APoyingDestructibleProp* Jar = GetWorld()->SpawnActor<APoyingDestructibleProp>(OilJarClass, Origin + JarOffset, FRotator::ZeroRotator, Params))
                {
                    SpawnedActors.Add(Jar);
                }
            }
        }
        else
        {
            if (APoyingDestructibleProp* Jar = GetWorld()->SpawnActor<APoyingDestructibleProp>(OilJarClass, Origin + FVector(380.f, 220.f, 0.f), FRotator::ZeroRotator, Params))
            {
                SpawnedActors.Add(Jar);
            }
        }
    }
}
