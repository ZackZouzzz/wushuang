#pragma once
#include "PoyingCombatTypes.h"

namespace camp {

inline Swing swing(Move m, HeroStyle style = HeroStyle::Guandao) {
    if (style == HeroStyle::TwinHalberd) {
        switch (m) {
        case Move::Light:   return {.055f, .095f, .15f, -1.25f,  1.25f, 2.28f, 1.7f, 1};
        case Move::Return:  return {.052f, .098f, .15f,  1.30f, -1.30f, 2.32f, 1.8f, 1};
        case Move::Chop:    return {.110f, .110f, .20f,  -.50f,   .50f, 2.78f, 4.4f, 2};
        case Move::Lift:    return {.100f, .130f, .22f,  -.88f,   .88f, 2.65f, 3.8f, 3};
        case Move::Whirl:   return {.150f, .200f, .30f, -2.75f,  2.75f, 3.22f, 8.2f, 3};
        case Move::AirSlam: return {.115f, .130f, .24f,  -.70f,   .70f, 2.95f, 7.2f, 4};
        case Move::Musou:   return {.050f, 1.08f, .24f, -2.35f,  2.35f, 3.40f, 3.2f, 2};
        default:            return {.160f, .180f, .27f, -1.95f,  1.95f, 3.10f, 7.4f, 3};
        }
    }
    switch (m) {
    case Move::Light:   return {.075f, .115f, .19f, -1.40f,  1.30f, 2.45f, 1.9f, 1};
    case Move::Return:  return {.070f, .120f, .19f,  1.40f, -1.40f, 2.50f, 1.9f, 1};
    case Move::Chop:    return {.170f, .120f, .26f,  -.52f,   .55f, 2.80f, 4.2f, 2};
    case Move::Lift:    return {.130f, .150f, .28f,  -.72f,   .77f, 2.80f, 4.0f, 3};
    case Move::Whirl:   return {.200f, .240f, .38f, -2.62f,  2.62f, 3.45f, 8.8f, 3};
    case Move::AirSlam: return {.145f, .140f, .28f,  -.65f,   .65f, 3.05f, 7.8f, 4};
    case Move::Musou:   return {.060f, 1.00f, .28f, -2.25f,  2.25f, 3.50f, 3.4f, 2};
    default:            return {.220f, .210f, .34f, -1.87f,  1.87f, 3.30f, 8.0f, 3};
    }
}

inline int musouPhaseCount(HeroStyle style) {
    return style == HeroStyle::TwinHalberd ? 8 : 5;
}

inline float musouPhaseLen(HeroStyle style) {
    return style == HeroStyle::TwinHalberd ? .135f : .20f;
}

inline Swing musouSlice(int phase, HeroStyle style = HeroStyle::Guandao) {
    int last = musouPhaseCount(style) - 1;
    float dur = musouPhaseLen(style);
    if (phase >= last) return {0.f, dur, 0.f, -pi, pi, 4.20f, 10.6f, 4};
    float dir = (phase % 2 == 0) ? 1.f : -1.f;
    float arc = style == HeroStyle::TwinHalberd ? 2.40f : 2.25f;
    int dmg = style == HeroStyle::TwinHalberd ? (phase % 2 == 1 ? 2 : 1) : 2;
    return {0.f, dur, 0.f, -arc * dir, arc * dir, 3.45f, 3.0f, dmg};
}

inline Move resolveComboMove(Move previous, Key key, bool airborneEnemyNearby) {
    if (key == Key::Musou) return Move::Musou;
    if (key == Key::Dodge) return Move::Dodge;
    if (key == Key::Guard) return Move::Guard;
    if (key == Key::Heavy) {
        if ((previous == Move::Lift || airborneEnemyNearby) && previous != Move::Light && previous != Move::Return) {
            return Move::AirSlam;
        }
        return (previous == Move::Light) ? Move::Lift : (previous == Move::Return) ? Move::Whirl : Move::Sweep;
    }
    return (previous == Move::Light) ? Move::Return : (previous == Move::Return) ? Move::Chop : Move::Light;
}

inline bool isHeavyCommitMove(Move m) {
    return m == Move::Sweep || m == Move::Whirl || m == Move::AirSlam;
}

inline bool canConsumeQueuedInput(Move currentMove, Key queued, float elapsed, int hits, float musou, float maxMusou, HeroStyle style) {
    if (currentMove == Move::Idle) return true;
    if ((queued == Key::Musou && musou >= maxMusou && currentMove != Move::Musou) ||
        (queued == Key::Guard && currentMove != Move::Musou && currentMove != Move::Dodge)) {
        return true;
    }
    if (currentMove == Move::Guard) {
        return elapsed >= .16f;
    }
    if (currentMove != Move::Dodge && currentMove != Move::Musou) {
        Swing a = swing(currentMove, style);
        bool heavyCommit = isHeavyCommitMove(currentMove);
        bool earlyDodge = (queued == Key::Dodge && hits > 0 && !heavyCommit);
        float cancelTail = earlyDodge ? -.015f : (heavyCommit ? .20f : .045f);
        return elapsed >= a.prep + a.active + cancelTail;
    }
    return false;
}

inline float computeAdditionalHitstop(Move m, const FeedbackTiming& timing, bool alreadyFrozenOnce, float stopUsed) {
    bool isWideHeavy = (m == Move::Sweep || m == Move::Whirl);
    float baseStop = isWideHeavy ? timing.sweepStop : timing.lightStop;
    float cap = isWideHeavy ? timing.maxSweepStop : timing.lightStop + .016f;
    if (!alreadyFrozenOnce) return baseStop;
    if (stopUsed < cap) return std::min(.009f, cap - stopUsed);
    return 0.f;
}

} // namespace camp
