#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingDrillArenaDirector.generated.h"

class APoyingEnemyCharacter;
class APoyingDestructibleProp;

UENUM(BlueprintType)
enum class EPoyingDrillPreset : uint8
{
    GateDrill6  UMETA(DisplayName = "Gate Drill (5 Infantry + 1 Shield + 1 Archer)"),
    Siege30     UMETA(DisplayName = "30-Enemy Siege Benchmark"),
    Musou100    UMETA(DisplayName = "100-Enemy Musou Benchmark (100+5+1)")
};

UCLASS()
class POYING_API APoyingDrillArenaDirector : public AActor
{
    GENERATED_BODY()

public:
    APoyingDrillArenaDirector();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Drill")
    void ResetArena();

    UFUNCTION(BlueprintCallable, Category = "Poying|Drill")
    void ToggleDrillPreset();

    UFUNCTION(BlueprintPure, Category = "Poying|Drill")
    EPoyingDrillPreset GetActivePreset() const { return ActivePreset; }

protected:
    void ClearSpawnedActors();
    void SpawnEnemy(TSubclassOf<APoyingEnemyCharacter> ClassToSpawn, const FVector& OffsetCm, float FacingYawDeg);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Poying|Drill")
    EPoyingDrillPreset ActivePreset = EPoyingDrillPreset::GateDrill6;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Drill|Classes")
    TSubclassOf<APoyingEnemyCharacter> InfantryClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Drill|Classes")
    TSubclassOf<APoyingEnemyCharacter> ShieldClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Drill|Classes")
    TSubclassOf<APoyingEnemyCharacter> ArcherClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Drill|Classes")
    TSubclassOf<APoyingEnemyCharacter> CaptainClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Drill|Classes")
    TSubclassOf<APoyingEnemyCharacter> GeneralClass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|Drill|Classes")
    TSubclassOf<APoyingDestructibleProp> OilJarClass;

private:
    void DressCourtyard();

    UPROPERTY()
    TObjectPtr<class UMaterialInterface> Slate;
    UPROPERTY()
    TObjectPtr<class UMaterialInterface> Masonry;

    UPROPERTY()
    TArray<TWeakObjectPtr<AActor>> SpawnedActors;
};
