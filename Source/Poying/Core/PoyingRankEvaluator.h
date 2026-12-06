#pragma once
#include "PoyingCombatTypes.h"

namespace camp {

struct RankInput {
    GameMode mode = GameMode::Campaign;
    float elapsedSeconds = 0.f;
    int damageTaken = 0;
    int maxCombo = 0;
};

// Returns 3 = S, 2 = A, 1 = B
inline int evaluateRankGrade(const RankInput& in) {
    const float t = in.elapsedSeconds;
    if (in.mode == GameMode::Drill) {
        return (t <= 18.f && in.damageTaken == 0) ? 3 : (t <= 32.f && in.damageTaken <= 2) ? 2 : 1;
    }
    if (in.mode == GameMode::Siege) {
        return (t <= 48.f && in.damageTaken <= 3) ? 3 : (t <= 80.f && in.damageTaken <= 6) ? 2 : 1;
    }
    return (t <= 145.f && in.damageTaken <= 4 && in.maxCombo >= 10) ? 3
         : (t <= 220.f && in.damageTaken <= 8) ? 2 : 1;
}

inline char rankGradeLetter(int grade) {
    return grade >= 3 ? 'S' : (grade == 2 ? 'A' : 'B');
}

} // namespace camp
