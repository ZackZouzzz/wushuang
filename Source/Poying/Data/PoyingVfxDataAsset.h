#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Data/PoyingMoveDataAsset.h"
#include "Materials/MaterialInterface.h"
#include "PoyingVfxDataAsset.generated.h"

USTRUCT(BlueprintType)
struct POYING_API FPoyingSlashArcSpec
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX", meta = (ClampMin = "15.0", ClampMax = "360.0"))
    float ArcAngleDeg = 155.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX", meta = (ClampMin = "40.0", ClampMax = "800.0"))
    float RadiusCm = 245.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX", meta = (ClampMin = "10.0", ClampMax = "300.0"))
    float WidthCm = 92.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX", meta = (ClampMin = "-90.0", ClampMax = "90.0"))
    float PitchTiltDeg = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX", meta = (ClampMin = "-90.0", ClampMax = "90.0"))
    float RollTiltDeg = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    bool bReverseDirection = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX", meta = (ClampMin = "0.05", ClampMax = "2.0"))
    float LifetimeSec = 0.24f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX", meta = (ClampMin = "0.1", ClampMax = "20.0"))
    float EmissiveIntensity = 3.2f;

    // Azure-Cyan body (苍青色主体)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    FLinearColor BodyColor = FLinearColor(0.08f, 0.86f, 0.78f, 1.f);

    // Golden cutting edge (金色锋刃)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    FLinearColor EdgeColor = FLinearColor(1.0f, 0.80f, 0.25f, 1.f);

    // Pure white specular core (少量白色高光)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    FLinearColor HighlightColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    bool bSpawnGroundImpact = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    bool bSpawnShockwave = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    bool bSpawnTrailDust = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX", meta = (ClampMin = "50.0", ClampMax = "900.0"))
    float ShockwaveRadiusCm = 280.f;
};

USTRUCT(BlueprintType)
struct POYING_API FPoyingVfxDebugOverrides
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug")
    bool bOverrideEnabled = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug", meta = (ClampMin = "0.25", ClampMax = "3.0"))
    float RadiusScale = 1.0f;

    // > 0 overrides arc angle
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug", meta = (ClampMin = "0.0", ClampMax = "360.0"))
    float AngleOverrideDeg = 0.f;

    // > 0 overrides width
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug", meta = (ClampMin = "0.0", ClampMax = "300.0"))
    float WidthOverrideCm = 0.f;

    // > 0 overrides emissive
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug", meta = (ClampMin = "0.0", ClampMax = "20.0"))
    float EmissiveOverride = 0.f;

    // > 0 overrides lifetime
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug", meta = (ClampMin = "0.0", ClampMax = "2.0"))
    float LifetimeOverrideSec = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug")
    bool bShowBodyLayer = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug")
    bool bShowEdgeLayer = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug")
    bool bShowHighlightLayer = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX|Debug")
    bool bShowNoiseLayer = true;
};

UCLASS(BlueprintType)
class POYING_API UPoyingVfxDataAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPoyingVfxDataAsset()
        : SlashArcMasterMaterial(FSoftObjectPath(TEXT("/Game/Poying/VFX/Materials/M_Poying_SlashArc_Master.M_Poying_SlashArc_Master")))
        , ShockwaveMasterMaterial(FSoftObjectPath(TEXT("/Game/Poying/VFX/Materials/M_Poying_Shockwave_Master.M_Poying_Shockwave_Master")))
    {
    }

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TMap<EPoyingMoveType, FPoyingSlashArcSpec> MoveSpecs;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TSoftObjectPtr<UMaterialInterface> SlashArcMasterMaterial;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Poying|VFX")
    TSoftObjectPtr<UMaterialInterface> ShockwaveMasterMaterial;

    UFUNCTION(BlueprintPure, Category = "Poying|VFX")
    FPoyingSlashArcSpec GetSpecForMove(EPoyingMoveType MoveType) const
    {
        if (const FPoyingSlashArcSpec* Found = MoveSpecs.Find(MoveType))
        {
            return *Found;
        }
        return GetDefaultGuanYuSpecForMove(MoveType);
    }

    static FPoyingSlashArcSpec GetDefaultGuanYuSpecForMove(EPoyingMoveType MoveType)
    {
        FPoyingSlashArcSpec Spec;
        // Default Guan Yu Green Dragon Crescent Blade palette
        Spec.BodyColor = FLinearColor(0.08f, 0.86f, 0.78f, 1.f);
        Spec.EdgeColor = FLinearColor(1.0f, 0.80f, 0.25f, 1.f);
        Spec.HighlightColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.f);

        switch (MoveType)
        {
        case EPoyingMoveType::Light:
            // N1: Horizontal crescent sweep <= 180 deg
            Spec.ArcAngleDeg = 155.f;
            Spec.RadiusCm = 245.f;
            Spec.WidthCm = 92.f;
            Spec.PitchTiltDeg = 0.f;
            Spec.RollTiltDeg = -6.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.22f;
            Spec.EmissiveIntensity = 3.2f;
            break;

        case EPoyingMoveType::Return:
            // N2: Reverse diagonal slash
            Spec.ArcAngleDeg = 165.f;
            Spec.RadiusCm = 250.f;
            Spec.WidthCm = 95.f;
            Spec.PitchTiltDeg = 24.f;
            Spec.RollTiltDeg = 10.f;
            Spec.bReverseDirection = true;
            Spec.LifetimeSec = 0.23f;
            Spec.EmissiveIntensity = 3.4f;
            break;

        case EPoyingMoveType::Chop:
            // N3: 300-deg whirlwind sweep + ground dust
            Spec.ArcAngleDeg = 300.f;
            Spec.RadiusCm = 275.f;
            Spec.WidthCm = 108.f;
            Spec.PitchTiltDeg = -6.f;
            Spec.RollTiltDeg = 4.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.28f;
            Spec.EmissiveIntensity = 3.9f;
            Spec.bSpawnTrailDust = true;
            break;

        case EPoyingMoveType::Sweep:
            // C1: Vertical overhead slam + ground impact & shockwave
            Spec.ArcAngleDeg = 145.f;
            Spec.RadiusCm = 255.f;
            Spec.WidthCm = 98.f;
            Spec.PitchTiltDeg = 82.f;
            Spec.RollTiltDeg = 0.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.26f;
            Spec.EmissiveIntensity = 4.1f;
            Spec.bSpawnGroundImpact = true;
            Spec.bSpawnShockwave = true;
            Spec.ShockwaveRadiusCm = 290.f;
            break;

        case EPoyingMoveType::Lift:
            // C2: Diagonal upward cleave launcher
            Spec.ArcAngleDeg = 155.f;
            Spec.RadiusCm = 250.f;
            Spec.WidthCm = 96.f;
            Spec.PitchTiltDeg = -58.f;
            Spec.RollTiltDeg = 16.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.25f;
            Spec.EmissiveIntensity = 3.8f;
            Spec.bSpawnTrailDust = true;
            break;

        case EPoyingMoveType::Whirl:
        case EPoyingMoveType::C3_Rush:
            // 300-deg dragon whirl
            Spec.ArcAngleDeg = 300.f;
            Spec.RadiusCm = 280.f;
            Spec.WidthCm = 112.f;
            Spec.PitchTiltDeg = -8.f;
            Spec.RollTiltDeg = 6.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.28f;
            Spec.EmissiveIntensity = 4.2f;
            Spec.bSpawnTrailDust = true;
            Spec.bSpawnShockwave = true;
            Spec.ShockwaveRadiusCm = 270.f;
            break;

        case EPoyingMoveType::Light4:
            Spec.ArcAngleDeg = 160.f;
            Spec.RadiusCm = 250.f;
            Spec.WidthCm = 94.f;
            Spec.PitchTiltDeg = -16.f;
            Spec.RollTiltDeg = -8.f;
            Spec.bReverseDirection = true;
            Spec.LifetimeSec = 0.22f;
            Spec.EmissiveIntensity = 3.4f;
            break;

        case EPoyingMoveType::Light5:
            Spec.ArcAngleDeg = 175.f;
            Spec.RadiusCm = 260.f;
            Spec.WidthCm = 100.f;
            Spec.PitchTiltDeg = 20.f;
            Spec.RollTiltDeg = 8.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.24f;
            Spec.EmissiveIntensity = 3.7f;
            break;

        case EPoyingMoveType::Light6:
            Spec.ArcAngleDeg = 310.f;
            Spec.RadiusCm = 285.f;
            Spec.WidthCm = 114.f;
            Spec.PitchTiltDeg = -5.f;
            Spec.RollTiltDeg = 4.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.30f;
            Spec.EmissiveIntensity = 4.3f;
            Spec.bSpawnTrailDust = true;
            Spec.bSpawnShockwave = true;
            Spec.ShockwaveRadiusCm = 295.f;
            break;

        case EPoyingMoveType::AirSlam:
            Spec.ArcAngleDeg = 160.f;
            Spec.RadiusCm = 265.f;
            Spec.WidthCm = 104.f;
            Spec.PitchTiltDeg = 85.f;
            Spec.RollTiltDeg = 0.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.28f;
            Spec.EmissiveIntensity = 4.4f;
            Spec.bSpawnGroundImpact = true;
            Spec.bSpawnShockwave = true;
            Spec.ShockwaveRadiusCm = 320.f;
            break;

        case EPoyingMoveType::C5_LaunchWave:
            Spec.ArcAngleDeg = 175.f;
            Spec.RadiusCm = 285.f;
            Spec.WidthCm = 112.f;
            Spec.PitchTiltDeg = -52.f;
            Spec.RollTiltDeg = 12.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.30f;
            Spec.EmissiveIntensity = 4.5f;
            Spec.bSpawnGroundImpact = true;
            Spec.bSpawnShockwave = true;
            Spec.ShockwaveRadiusCm = 310.f;
            break;

        case EPoyingMoveType::C6_Finisher:
            Spec.ArcAngleDeg = 330.f;
            Spec.RadiusCm = 305.f;
            Spec.WidthCm = 124.f;
            Spec.PitchTiltDeg = -6.f;
            Spec.RollTiltDeg = 6.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.34f;
            Spec.EmissiveIntensity = 4.8f;
            Spec.bSpawnGroundImpact = true;
            Spec.bSpawnShockwave = true;
            Spec.bSpawnTrailDust = true;
            Spec.ShockwaveRadiusCm = 350.f;
            break;

        case EPoyingMoveType::Musou:
            // Musou: 360-deg massive azure-gold dragon sweep
            Spec.ArcAngleDeg = 360.f;
            Spec.RadiusCm = 340.f;
            Spec.WidthCm = 140.f;
            Spec.PitchTiltDeg = -4.f;
            Spec.RollTiltDeg = 5.f;
            Spec.bReverseDirection = false;
            Spec.LifetimeSec = 0.40f;
            Spec.EmissiveIntensity = 5.5f;
            Spec.BodyColor = FLinearColor(0.06f, 0.92f, 0.84f, 1.f);
            Spec.EdgeColor = FLinearColor(1.0f, 0.84f, 0.28f, 1.f);
            Spec.HighlightColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.f);
            Spec.bSpawnGroundImpact = true;
            Spec.bSpawnShockwave = true;
            Spec.bSpawnTrailDust = true;
            Spec.ShockwaveRadiusCm = 420.f;
            break;

        default:
            break;
        }

        return Spec;
    }
};
