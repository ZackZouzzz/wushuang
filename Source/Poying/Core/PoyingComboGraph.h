#pragma once
#include <algorithm>

namespace camp {

enum class AuraTier : int {
    None = 0,     // 0 hits
    Fierce = 1,   // 1..14 hits   [猛] Cold Steel
    Brave = 2,    // 15..39 hits  [勇] Cyan-Gold Wind (+8% atk spd, +40% pull, 750cm gap-close)
    Blazing = 3,  // 40..99 hits  [烈/破军] Crimson Flame (+65cm reach, spawns 10m Blade Wave on heavy/C-moves)
    Musou = 4     // 100+ hits    [无双！] Violet-Gold Dragon (+105cm reach, 2.0x bowling knockback, +35% poise dmg, spawns 12m Blade Wave)
};

struct AuraStats {
    AuraTier tier = AuraTier::None;
    float extraReachCm = 0.f;
    float attackSpeedMult = 1.0f;
    float gatherPullMult = 1.0f;
    float gapCloseMaxRangeCm = 650.f;
    float poiseDamageMult = 1.0f;
    float bowlingKnockbackMult = 1.0f;
    bool spawnHeavyBladeWave = false;
    float bladeWaveRangeCm = 0.f;
};

inline AuraStats computeAuraStats(int comboCount) {
    AuraStats stats{};
    if (comboCount <= 0) {
        return stats;
    }
    if (comboCount < 15) {
        stats.tier = AuraTier::Fierce;
        return stats;
    }
    if (comboCount < 40) {
        stats.tier = AuraTier::Brave;
        stats.extraReachCm = 20.f;
        stats.attackSpeedMult = 1.08f;
        stats.gatherPullMult = 1.40f;
        stats.gapCloseMaxRangeCm = 750.f;
        return stats;
    }
    if (comboCount < 100) {
        stats.tier = AuraTier::Blazing;
        stats.extraReachCm = 65.f;
        stats.attackSpeedMult = 1.12f;
        stats.gatherPullMult = 1.50f;
        stats.gapCloseMaxRangeCm = 780.f;
        stats.poiseDamageMult = 1.15f;
        stats.bowlingKnockbackMult = 1.35f;
        stats.spawnHeavyBladeWave = true;
        stats.bladeWaveRangeCm = 1000.f;
        return stats;
    }
    stats.tier = AuraTier::Musou;
    stats.extraReachCm = 105.f;
    stats.attackSpeedMult = 1.16f;
    stats.gatherPullMult = 1.65f;
    stats.gapCloseMaxRangeCm = 820.f;
    stats.poiseDamageMult = 1.35f;
    stats.bowlingKnockbackMult = 2.0f;
    stats.spawnHeavyBladeWave = true;
    stats.bladeWaveRangeCm = 1200.f;
    return stats;
}

struct ComboHeatState {
    int comboCount = 0;
    float heatNormalized = 0.f;       // 0.0 .. 1.0 (base full duration = 4.2s)
    float stepDownAccumulator = 0.f;  // accumulates decay ticks at 12 hits/sec when heat == 0
};

inline void onComboHitRegistered(ComboHeatState& state, int addedHits = 1) {
    if (state.comboCount < 0) {
        state.comboCount = 0;
    }
    state.comboCount += std::max(1, addedHits);
    state.heatNormalized = 1.0f;
    state.stepDownAccumulator = 0.f;
}

inline void resetComboImmediately(ComboHeatState& state) {
    state.comboCount = 0;
    state.heatNormalized = 0.f;
    state.stepDownAccumulator = 0.f;
}

inline void updateComboHeat(ComboHeatState& state, float dt, bool bSprintingTowardEnemy, bool bMounted) {
    constexpr float kBaseDrainRate = 1.0f / 4.2f;
    constexpr float kStepDownHitsPerSec = 12.0f;

    if (state.comboCount <= 0) {
        state.comboCount = 0;
        state.heatNormalized = 0.f;
        state.stepDownAccumulator = 0.f;
        return;
    }
    if (dt <= 0.f) {
        return;
    }

    const float drainMult = bMounted ? 0.0f : (bSprintingTowardEnemy ? 0.35f : 1.0f);
    if (bMounted) {
        return;
    }

    float remainingDt = dt;
    if (state.heatNormalized > 0.f) {
        const float effectiveDrainRate = kBaseDrainRate * drainMult;
        const float heatDrain = remainingDt * effectiveDrainRate;
        if (state.heatNormalized > heatDrain) {
            state.heatNormalized -= heatDrain;
            remainingDt = 0.f;
        } else {
            const float timeToDepleteHeat = (effectiveDrainRate > 0.f) ? (state.heatNormalized / effectiveDrainRate) : remainingDt;
            state.heatNormalized = 0.f;
            remainingDt = std::max(0.f, remainingDt - timeToDepleteHeat);
        }
    }

    if (state.heatNormalized <= 0.f && remainingDt > 0.f) {
        state.stepDownAccumulator += remainingDt * kStepDownHitsPerSec;
        const int hitsToDecay = static_cast<int>(state.stepDownAccumulator);
        if (hitsToDecay > 0) {
            state.stepDownAccumulator -= static_cast<float>(hitsToDecay);
            state.comboCount = std::max(0, state.comboCount - hitsToDecay);
            if (state.comboCount == 0) {
                state.stepDownAccumulator = 0.f;
            }
        }
    }
}

enum class CancelTier : int {
    None = 0,
    LightNormal = 1,   // N1..N6
    HeavyCharge = 2,   // C1..C6 / AirSlam
    ExBladePulse = 3,  // 200ms Just-Timing EX burst
    TacticalCancel = 4,// Q Switch-Cancel / Space Dodge
    UltimateGuard = 5  // E Parry / L Musou
};

// Returns true if MoveElapsed is inside the generous 200ms (0.20s) post-active recovery "Blade Pulse" flash window for a heavy/C-move that landed >= 1 hit.
inline bool isBladePulseWindowOpen(bool bIsHeavyOrCMove, int hitsLandedThisSwing, float moveElapsed, float activeEndTime, float pulseWindowSec = 0.20f) {
    if (!bIsHeavyOrCMove || hitsLandedThisSwing < 1 || pulseWindowSec <= 0.f) {
        return false;
    }
    return moveElapsed >= activeEndTime && moveElapsed <= activeEndTime + pulseWindowSec;
}

// Returns true if incomingTier > currentTier (after first hit confirmed or active phase started)
inline bool canPriorityCancel(CancelTier currentTier, CancelTier incomingTier, bool bHitConfirmedOrActiveDone) {
    if (currentTier == CancelTier::None) {
        return static_cast<int>(incomingTier) > static_cast<int>(CancelTier::None);
    }
    if (!bHitConfirmedOrActiveDone) {
        return false;
    }
    return static_cast<int>(incomingTier) > static_cast<int>(currentTier);
}

// Computes magnetic gap-closer dash distance (0 if target too close <= 210cm or beyond maxRangeCm)
inline float computeGapCloserSlideCm(float distToTargetCm, float minRangeCm = 210.f, float maxRangeCm = 650.f, float stopOffsetCm = 145.f) {
    if (distToTargetCm <= minRangeCm || distToTargetCm > maxRangeCm) {
        return 0.f;
    }
    return std::max(0.f, distToTargetCm - stopOffsetCm);
}

} // namespace camp
