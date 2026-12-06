#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "PoyingAIController.generated.h"

class APoyingEnemyCharacter;
class APoyingHeroCharacter;

UCLASS()
class POYING_API APoyingAIController : public AAIController
{
    GENERATED_BODY()

public:
    APoyingAIController();

    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    void TickCrowdUnit(APoyingEnemyCharacter* Enemy, APoyingHeroCharacter* Hero, float DeltaSeconds);
    void TickArcher(APoyingEnemyCharacter* Enemy, APoyingHeroCharacter* Hero, float DeltaSeconds);
    void TickBossGeneral(APoyingEnemyCharacter* Enemy, APoyingHeroCharacter* Hero, float DeltaSeconds);
    void FaceTargetSmooth(APoyingEnemyCharacter* Enemy, const FVector& TargetLocation, float DeltaSeconds, float InterpSpeed = 6.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|AI")
    float AttackCooldownSeconds = 1.8f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|AI")
    float ArcherMinRangeCm = 420.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|AI")
    float ArcherMaxRangeCm = 860.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|AI")
    float BossEngageRangeCm = 335.f;

private:
    float AttackWaitRemaining = 1.2f;
    bool bHasRegisteredWithCrowd = false;
};
