#pragma once
#include <algorithm>
#include <cmath>

namespace camp {

constexpr float pi = 3.14159265f;

inline float clamp(float x, float a, float b) { return std::max(a, std::min(b, x)); }
inline float angle(float a) { return std::remainder(a, 2.f * pi); }

struct Vec {
    float x = 0.f, y = 0.f;
    Vec operator+(Vec b) const { return {x + b.x, y + b.y}; }
    Vec operator-(Vec b) const { return {x - b.x, y - b.y}; }
    Vec operator*(float k) const { return {x * k, y * k}; }
    float length() const { return std::hypot(x, y); }
};

inline Vec unitVec(Vec v) {
    float d = v.length();
    return d > .0001f ? v * (1.f / d) : Vec{0.f, 1.f};
}
inline Vec forward(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
inline float bearing(Vec d) { return std::atan2(d.x, d.y); }

enum class GameMode { Drill, Campaign, Siege };
enum class HeroStyle { Guandao, TwinHalberd };
enum class Move { Idle, Light, Return, Chop, Lift, Sweep, Whirl, AirSlam, Guard, Musou, Dodge };
enum class Key { None, Light, Heavy, Dodge, Musou, Guard };
enum class UnitKind { Infantry, Shield, Captain, General, Archer };
enum class BossAttack { None, Slam, Sweep, Charge };
enum class PropKind { OilJar, SupplyCrate };
enum class PickupKind { MeatBun, WarWine };
enum class Callout { None, JustDodge, Deflect, Explosion, GuardBreak, Heal, Wine, Parry, AirSlam };

struct Swing {
    float prep, active, recover, start, end, reach, force;
    int damage;
};

struct Soldier {
    Vec pos{}, velocity{};
    float yaw = pi, stun = 0.f, flash = 0.f, height = 0.f, vz = 0.f, warning = 0.f, wait = 0.f, fallen = 0.f;
    float guardBroken = 0.f, vulnerable = 0.f, attackTimer = 0.f;
    int hp = 3, maxHp = 3, stageTag = 1;
    UnitKind kind = UnitKind::Infantry;
    BossAttack bossMove = BossAttack::None;
    bool shield = false, struck = false, blocked = false, dashHitHero = false;
};

struct Projectile {
    Vec pos{}, vel{};
    float yaw = 0.f, ttl = 0.f;
    int stageTag = 1;
    bool active = false;
};

struct CampProp {
    Vec pos{};
    PropKind kind = PropKind::OilJar;
    int stageTag = 1;
    bool intact = true, dropsWine = false;
};

struct Pickup {
    Vec pos{};
    PickupKind kind = PickupKind::MeatBun;
    int stageTag = 1;
    bool active = false;
};

struct Blast {
    Vec pos{};
    float ttl = 0.f, radius = 3.25f;
    bool golden = false;
};

struct Impact {
    Vec pos{};
    float ttl = 0.f;
    bool metal = false, heavy = false;
};

struct DamagePopup {
    Vec pos{};
    float height = 1.2f, ttl = 0.f;
    int amount = 0;
    bool crit = false;
};

struct FeedbackTiming {
    float inputBuffer = .22f;
    float lightStop = .026f;
    float sweepStop = .045f;
    float guardStop = .035f;
    float maxSweepStop = .068f;
};

struct StageSnapshot {
    int stage = 1, hp = 10, kills = 0, bestHits = 0, musouUsed = 0;
    int maxCombo = 0, damageTaken = 0, perfectDodges = 0, deflectCount = 0;
    float musou = 0.f, time = 0.f;
    Vec startPos{0.f, -1.f};
};

} // namespace camp
