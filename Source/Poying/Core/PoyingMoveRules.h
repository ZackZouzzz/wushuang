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

// Timing for the Warlord's 81-sample UE clip. Keep the other moves and the
// standalone preview's shorter sweep independent of this animation.
inline Swing warlordSweep() {
    Swing s = swing(Move::Sweep, HeroStyle::Guandao);
    s.prep = .44f;
    s.active = .27f;
    s.recover = .59f;
    return s;
}

// N1..N6 reach the release at sample 22 and follow-through at sample 50.
// Keep attack stats independent of the authored duration.
inline Swing warlordNormal(Swing s, float duration) {
    s.prep = duration * (22.f / 80.f);
    s.active = duration * (28.f / 80.f);
    s.recover = duration * (30.f / 80.f);
    return s;
}

inline float warlordBranchProgress(float elapsed, const Swing& s) {
    if (elapsed < s.prep) return .275f * clamp(elapsed / s.prep, 0.f, 1.f);
    if (elapsed < s.prep + s.active) return .275f + .35f * (elapsed - s.prep) / s.active;
    return .625f + .375f * clamp((elapsed - s.prep - s.active) / s.recover, 0.f, 1.f);
}

inline float warlordSweepClipProgress(float elapsed) {
    const Swing s = warlordSweep();
    // Frames 20-26 settle into the raised pose. The sweep crosses the front
    // at frame 39 and reaches the opposite side at frames 50-52.
    constexpr float release = 28.f / 80.f;
    constexpr float followThrough = 50.f / 80.f;
    if (elapsed < s.prep) {
        const float t = clamp(elapsed / s.prep, 0.f, 1.f);
        return release * (t + .45f * t * (1.f - t));
    }
    if (elapsed < s.prep + s.active) {
        const float t = (elapsed - s.prep) / s.active;
        return release + (followThrough - release) * t;
    }
    const float t = clamp((elapsed - s.prep - s.active) / s.recover, 0.f, 1.f);
    // Ease into the final resting pose after the natural follow-through.
    return followThrough + (1.f - followThrough) * (t + .55f * t * t * (1.f - t));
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

// Combat seconds and matching samples in the 81-pose Guandao sequence.
// The fourth pass carries into a longer pivot before the low finish.
struct MusouBeat { float time; float frame; };
inline constexpr MusouBeat warlordMusouBeats[] = {
    {0.f, 0.f}, {.16f, 6.f}, {.43f, 17.f}, {.67f, 27.f}, {.92f, 37.f},
    {1.20f, 48.f}, {1.62f, 65.f}, {1.98f, 80.f}
};

inline constexpr float warlordMusouImpactTime =
    (warlordMusouBeats[5].time + warlordMusouBeats[6].time) * .5f;

inline Swing warlordMusou() {
    Swing s = swing(Move::Musou);
    s.prep = warlordMusouBeats[1].time;
    s.active = warlordMusouBeats[6].time - s.prep;
    s.recover = warlordMusouBeats[7].time - warlordMusouBeats[6].time;
    return s;
}

inline float warlordMusouClipProgress(float elapsed) {
    MusouBeat prev = warlordMusouBeats[0];
    for (int i = 1; i <= 7; ++i) {
        const MusouBeat next = warlordMusouBeats[i];
        if (elapsed <= next.time) {
            const float t = clamp((elapsed - prev.time) / (next.time - prev.time), 0.f, 1.f);
            return (prev.frame + (next.frame - prev.frame) * t) / 80.f;
        }
        prev = next;
    }
    return 1.f;
}

// Keep the original 4 x 0.20s at 410 cm/s travel budget. The pivot stays in place.
inline float warlordMusouTravelCm(float elapsed) {
    const float start = warlordMusouBeats[1].time;
    const float end = warlordMusouBeats[5].time;
    return 328.f * clamp((elapsed - start) / (end - start), 0.f, 1.f);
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
