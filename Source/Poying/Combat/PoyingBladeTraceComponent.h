#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PoyingBladeTraceComponent.generated.h"

class UPrimitiveComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPoyingBladeHitActor, AActor*, HitActor, const FHitResult&, HitResult);

UCLASS(ClassGroup = (Poying), meta = (BlueprintSpawnableComponent))
class POYING_API UPoyingBladeTraceComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPoyingBladeTraceComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UFUNCTION(BlueprintCallable, Category = "Poying|BladeTrace")
    void ConfigureWeaponMesh(UPrimitiveComponent* WeaponMesh, FName RootSocket = TEXT("blade_root"), FName MidSocket = TEXT("blade_mid"), FName TipSocket = TEXT("blade_tip"));

    UFUNCTION(BlueprintCallable, Category = "Poying|BladeTrace")
    void BeginBladeSweep();

    UFUNCTION(BlueprintCallable, Category = "Poying|BladeTrace")
    void EndBladeSweep();

    UFUNCTION(BlueprintCallable, Category = "Poying|BladeTrace")
    void ResetHitDeduplication() { StruckActors.Reset(); }

    UFUNCTION(BlueprintCallable, Category = "Poying|BladeTrace")
    void ToggleDebugArc() { bDrawDebugArc = !bDrawDebugArc; }

    UFUNCTION(BlueprintPure, Category = "Poying|BladeTrace")
    bool IsSweeping() const { return bSweeping; }

    UPROPERTY(BlueprintAssignable, Category = "Poying|BladeTrace")
    FOnPoyingBladeHitActor OnBladeHitActor;

protected:
    void SampleSocketPositions(FVector& OutRoot, FVector& OutMid, FVector& OutTip) const;
    void SweepSegment(const FVector& Start, const FVector& End);
    bool IsBlockedByWall(const AActor* Target) const;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|BladeTrace", meta = (ClampMin = "4.0"))
    float TraceSphereRadiusCm = 22.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|BladeTrace", meta = (ClampMin = "5.0"))
    float MaxDegreesPerSubstep = 25.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|Debug")
    bool bDrawDebugArc = false;

private:
    TWeakObjectPtr<UPrimitiveComponent> ActiveWeaponMesh;
    FName BladeRootSocket = TEXT("blade_root");
    FName BladeMidSocket = TEXT("blade_mid");
    FName BladeTipSocket = TEXT("blade_tip");

    bool bSweeping = false;
    bool bHasPreviousSample = false;
    FVector PrevRoot = FVector::ZeroVector;
    FVector PrevMid = FVector::ZeroVector;
    FVector PrevTip = FVector::ZeroVector;

    TSet<TWeakObjectPtr<AActor>> StruckActors;
};
