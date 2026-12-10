#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoyingBattleAtmosphereActor.generated.h"

class UPointLightComponent;

UCLASS()
class POYING_API APoyingBattleAtmosphereActor : public AActor
{
    GENERATED_BODY()

public:
    APoyingBattleAtmosphereActor();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Atmosphere")
    bool bEnableFireFlicker = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Atmosphere")
    bool bEnableFloatingEmbers = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Atmosphere")
    bool bEnableBannerWind = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Atmosphere", meta = (ClampMin = "0", ClampMax = "256"))
    int32 EmberCount = 34;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Atmosphere")
    FLinearColor EmberColor = FLinearColor(1.0f, 0.48f, 0.12f, 1.0f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Atmosphere")
    FVector WindDirection = FVector(0.65f, 0.45f, 0.35f);

private:
    struct FFlickerLightEntry
    {
        TWeakObjectPtr<UPointLightComponent> LightComponent;
        float BaseIntensity = 0.0f;
        float PhaseOffset = 0.0f;
    };

    struct FWindBannerEntry
    {
        TWeakObjectPtr<AActor> BannerActor;
        FRotator BaseRotation = FRotator::ZeroRotator;
        float PhaseOffset = 0.0f;
    };

    struct FEmberParticle
    {
        FVector WorldPos = FVector::ZeroVector;
        FVector Velocity = FVector::ZeroVector;
        float Life = 0.0f;
        float MaxLife = 1.0f;
        float Phase = 0.0f;
    };

    void DiscoverFireLights(UWorld* World);
    void DiscoverWindBanners(UWorld* World);
    void InitializeEmbers(UWorld* World);
    void RespawnEmber(FEmberParticle& Ember, const FVector& AnchorPos, bool bInitialSeed) const;
    FVector GetPlayerAnchorLocation(const UWorld* World) const;

    UPROPERTY(VisibleAnywhere, Category = "Poying|Atmosphere")
    TObjectPtr<USceneComponent> Root;

    TArray<FFlickerLightEntry> CachedFireLights;
    TArray<FWindBannerEntry> CachedBanners;
    TArray<FEmberParticle> Embers;

    float ElapsedTime = 0.0f;
};
