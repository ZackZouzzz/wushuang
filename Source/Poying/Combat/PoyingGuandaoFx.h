#pragma once

#include "CoreMinimal.h"
#include "Data/PoyingMoveDataAsset.h"

class UProceduralMeshComponent;
class UPoyingCombatComponent;

// World-space samples and short-lived particles for one Guandao wielder.
// One mesh batches luminous strokes and refractive smoke in separate sections.
class FPoyingGuandaoFx
{
public:
    static void BuildAura(UProceduralMeshComponent& Mesh, int32 Tier);
    void Windup(EPoyingMoveType Move);
    void Release(EPoyingMoveType Move, int32 Beat = INDEX_NONE);
    void Impact(const FVector& Point, const FVector& Direction, bool bBlocked);
    bool Draw(UProceduralMeshComponent& Mesh, const UPoyingCombatComponent& Combat, float Dt,
        const FVector& Root, const FVector& Tip, const FVector& Feet, const FVector& Forward);

    void Accent(const FVector& Point, bool bExplosion);
    float Shade = 0.f;
    float Glow = 0.f;
    float Flash = 0.f;
    FVector LightPosition = FVector::ZeroVector;
    FVector RimPosition = FVector::ZeroVector;

private:
    struct FSample { FVector Root, Tip; float Age; };
    struct FMote
    {
        FVector P, V;
        FLinearColor Color;
        float Age, Life, Size, Gravity;
        int32 Layer;
    };
    struct FWave { FVector Origin, Forward; float Age; bool bFinal; };

    TArray<FSample> Samples;
    TArray<FMote> Motes;
    TArray<FWave> Waves;
    FRandomStream Random{29617};
    EPoyingMoveType Current = EPoyingMoveType::Idle;
    int32 Phase = INDEX_NONE;
    bool bCharging = false;
    bool bDrawing = false;
    bool bBurstPending = false;
    bool bLight = false;
    float FallingTime = 0.f;
    float EmberDistance = 0.f;
    void Emit(FMote Mote);
    void Burst(const FVector& Feet, const FVector& Forward, bool bFinal);
};
