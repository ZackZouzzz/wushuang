#pragma once
#include "PoyingCombatTypes.h"

namespace camp {

namespace crowd {

constexpr int kMaxActiveAttackers = 2;
constexpr float kSeparationRadius = .86f;
constexpr float kOrbitEngageRadius = 2.25f;
constexpr float kOrbitMinDist = 1.85f;

inline bool canClaimAttackToken(float waitTimer, int currentActiveThreats, int maxTokens = kMaxActiveAttackers) {
    return waitTimer <= 0.f && currentActiveThreats < maxTokens;
}

inline Vec computeOrbitStep(Vec toHero, float dist, int slotIndex, float dt) {
    float orbitDir = (slotIndex % 2 == 0) ? 1.f : -1.f;
    float denom = std::max(.1f, dist);
    Vec tang{-toHero.y / denom * orbitDir, toHero.x / denom * orbitDir};
    Vec stepVec = tang * (.65f * dt);
    if (dist < kOrbitMinDist) {
        stepVec = stepVec - unitVec(toHero) * (.55f * dt);
    }
    return stepVec;
}

inline float unitMoveSpeed(UnitKind kind, bool hasShield, bool enraged = false) {
    if (kind == UnitKind::General) return enraged ? 1.75f : 1.55f;
    if (kind == UnitKind::Captain) return 1.28f;
    if (hasShield) return .78f;
    return 1.08f;
}

inline float unitEngageDistance(UnitKind kind) {
    if (kind == UnitKind::General) return 2.15f;
    if (kind == UnitKind::Captain) return 1.50f;
    return 1.25f;
}

} // namespace crowd

} // namespace camp
