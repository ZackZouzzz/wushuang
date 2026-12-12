#pragma once

#include <algorithm>
#include <cmath>

// Pure C++17 commercial action-game hit-feel tuning parameters & 3-phase PlayRate curve.
// Usable in both UE 5.8 C++ gameplay/UI and standalone Preview/CombatChecks.cpp unit tests.
struct FPoyingHitFeelTuning
{
    // 3-phase animation PlayRate curve (replaces flat 1.0x linear Mixamo playback):
    // Phase A [0.0 .. WindupEndAlpha]: heavy coiled wind-up
    // Phase B [WindupEndAlpha .. ActiveEndAlpha]: explosive whip-slash acceleration
    // Phase C [ActiveEndAlpha .. 1.0]: heavy momentum follow-through settle
    float LightWindupRate = 0.62f;
    float LightActiveRate = 2.05f;
    float LightRecoveryRate = 0.55f;

    float HeavyWindupRate = 0.48f;
    float HeavyActiveRate = 2.35f;
    float HeavyRecoveryRate = 0.46f;

    float WindupEndAlpha = 0.30f;
    float ActiveEndAlpha = 0.56f;

    // Selective HitStop (freezes ONLY attacker & struck enemy; world/camera/VFX keep running)
    float LightHitStopMs = 46.f;
    float HeavyHitStopMs = 82.f;
    float MusouHitStopMs = 115.f;
    float HitStopAnimRate = 0.02f;

    // Enemy "Bite" micro-shake during HitStop + delayed tangential launch
    float EnemyMicroShakeCm = 3.8f;
    float EnemyMicroShakeHz = 62.f;
    float EnemyTorsoSnapDeg = 22.f;
    bool bEnableDelayedLaunch = true;

    // Directional spring-damped Camera Punch + dynamic FOV snap (instead of raw random shake)
    float LightFovPunchDeg = 2.6f;
    float HeavyFovPunchDeg = 5.4f;
    float MusouFovPunchDeg = 7.8f;
    float CameraPunchDistanceCm = 22.f;
    float CameraRollKickDeg = 1.6f;
    float CameraSpringRecoveryRate = 12.f;

    static FPoyingHitFeelTuning MakeHeavyGuandaoPreset()
    {
        return FPoyingHitFeelTuning{};
    }

    static FPoyingHitFeelTuning MakeSwiftSlashPreset()
    {
        FPoyingHitFeelTuning P;
        P.LightWindupRate = 0.82f;
        P.LightActiveRate = 2.40f;
        P.LightRecoveryRate = 0.80f;
        P.HeavyWindupRate = 0.65f;
        P.HeavyActiveRate = 2.55f;
        P.HeavyRecoveryRate = 0.68f;
        P.LightHitStopMs = 32.f;
        P.HeavyHitStopMs = 58.f;
        P.EnemyMicroShakeCm = 2.8f;
        P.LightFovPunchDeg = 2.0f;
        P.HeavyFovPunchDeg = 4.0f;
        P.CameraPunchDistanceCm = 16.f;
        return P;
    }

    static FPoyingHitFeelTuning MakeCinematicBrutalPreset()
    {
        FPoyingHitFeelTuning P;
        P.LightWindupRate = 0.52f;
        P.LightActiveRate = 2.25f;
        P.LightRecoveryRate = 0.44f;
        P.HeavyWindupRate = 0.40f;
        P.HeavyActiveRate = 2.60f;
        P.HeavyRecoveryRate = 0.38f;
        P.LightHitStopMs = 64.f;
        P.HeavyHitStopMs = 110.f;
        P.MusouHitStopMs = 140.f;
        P.EnemyMicroShakeCm = 5.2f;
        P.EnemyTorsoSnapDeg = 28.f;
        P.LightFovPunchDeg = 3.6f;
        P.HeavyFovPunchDeg = 7.0f;
        P.CameraPunchDistanceCm = 30.f;
        P.CameraRollKickDeg = 2.4f;
        return P;
    }
};

inline float PoyingEvaluateAttackPlayRate(
    const FPoyingHitFeelTuning& Tuning,
    float NormalizedAlpha,
    bool bIsHeavyOrCharge)
{
    const float Alpha = std::clamp(NormalizedAlpha, 0.0f, 1.0f);
    const float WindupEnd = std::clamp(Tuning.WindupEndAlpha, 0.12f, 0.50f);
    const float ActiveEnd = std::clamp(Tuning.ActiveEndAlpha, WindupEnd + 0.10f, 0.85f);

    const float WRate = bIsHeavyOrCharge ? Tuning.HeavyWindupRate : Tuning.LightWindupRate;
    const float ARate = bIsHeavyOrCharge ? Tuning.HeavyActiveRate : Tuning.LightActiveRate;
    const float RRate = bIsHeavyOrCharge ? Tuning.HeavyRecoveryRate : Tuning.LightRecoveryRate;

    if (Alpha < WindupEnd)
    {
        // Ease-in coil: slow start ramping smoothly into explosive acceleration near WindupEnd
        const float T = Alpha / WindupEnd;
        const float Ease = T * T;
        return WRate + (ARate * 0.65f - WRate) * Ease * 0.35f;
    }
    if (Alpha < ActiveEnd)
    {
        // Explosive whip-slash peak
        return ARate;
    }
    // Follow-through inertia: drop to heavy settle rate, then recover smoothly toward 0.90x at the tail
    const float TailT = (Alpha - ActiveEnd) / std::max(0.05f, 1.0f - ActiveEnd);
    return RRate + (0.90f - RRate) * (TailT * TailT);
}

inline float PoyingEvaluateMicroShakeOffset(float ElapsedSec, float RemainingSec, float AmplitudeCm, float FrequencyHz)
{
    if (RemainingSec <= 0.0f || AmplitudeCm <= 0.0f)
    {
        return 0.0f;
    }
    constexpr float TwoPi = 6.28318530718f;
    return std::sin(ElapsedSec * FrequencyHz * TwoPi) * AmplitudeCm;
}
