#include "../Source/Poying/Training.h"
#if __has_include("Core/PoyingComboGraph.h")
#include "Core/PoyingComboGraph.h"
#else
#include "../Source/Poying/Core/PoyingComboGraph.h"
#endif
#include "../Source/Poying/Core/PoyingHitFeelConfig.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <vector>
using namespace camp;

namespace {

enum class CrowdLodTier {
    CombatFull = 0,     // 0 - 25m
    MidSkirmish = 1,    // 25 - 70m
    FarMarch = 2,       // 70 - 160m
    DormantCull = 3     // 160m+
};

CrowdLodTier classifyCrowdDistanceTier(float distanceMeters) {
    if (distanceMeters < 25.f) return CrowdLodTier::CombatFull;
    if (distanceMeters < 70.f) return CrowdLodTier::MidSkirmish;
    if (distanceMeters < 160.f) return CrowdLodTier::FarMarch;
    return CrowdLodTier::DormantCull;
}

float computeBenchAverage(const std::vector<float>& samples) {
    if (samples.empty()) return 0.f;
    double sum = 0.0;
    for (float v : samples) sum += static_cast<double>(v);
    return static_cast<float>(sum / static_cast<double>(samples.size()));
}

float computeBenchPercentile(std::vector<float> samples, float percentile01) {
    if (samples.empty()) return 0.f;
    std::sort(samples.begin(), samples.end());
    int idx = static_cast<int>(std::ceil(static_cast<float>(samples.size()) * percentile01)) - 1;
    if (idx < 0) idx = 0;
    if (idx >= static_cast<int>(samples.size())) idx = static_cast<int>(samples.size()) - 1;
    return samples[static_cast<size_t>(idx)];
}

struct MockEnemyPool {
    int active = 0;
    int dormant = 0;

    void spawn(int count) {
        for (int i = 0; i < count; ++i) {
            if (dormant > 0) {
                --dormant;
                ++active;
            } else {
                ++active;
            }
        }
    }

    void recycle(int count) {
        const int toRecycle = (count < active) ? count : active;
        active -= toRecycle;
        dormant += toRecycle;
    }

    int total() const { return active + dormant; }
};

void TestSuite20_CrowdPoolAndBenchmarkMetrics() {
    // 20a. 4-tier distance crowd budgeting thresholds (0-25m, 25-70m, 70-160m, 160m+)
    assert(classifyCrowdDistanceTier(0.f) == CrowdLodTier::CombatFull);
    assert(classifyCrowdDistanceTier(24.99f) == CrowdLodTier::CombatFull);
    assert(classifyCrowdDistanceTier(25.f) == CrowdLodTier::MidSkirmish);
    assert(classifyCrowdDistanceTier(69.99f) == CrowdLodTier::MidSkirmish);
    assert(classifyCrowdDistanceTier(70.f) == CrowdLodTier::FarMarch);
    assert(classifyCrowdDistanceTier(159.99f) == CrowdLodTier::FarMarch);
    assert(classifyCrowdDistanceTier(160.f) == CrowdLodTier::DormantCull);
    assert(classifyCrowdDistanceTier(450.f) == CrowdLodTier::DormantCull);

    // 20b. Benchmark percentile/average frame-time math (P95, AvgFPS, GT/RT/GPU ms)
    std::vector<float> frameMs;
    frameMs.reserve(100);
    for (int i = 1; i <= 100; ++i) {
        frameMs.push_back(10.0f + static_cast<float>(i) * 0.1f); // 10.1ms .. 20.0ms
    }
    const float avgFrameMs = computeBenchAverage(frameMs);
    const float avgFps = 1000.f / avgFrameMs;
    const float p95Ms = computeBenchPercentile(frameMs, 0.95f);
    assert(std::abs(avgFrameMs - 15.05f) < 1e-3f);
    assert(std::abs(avgFps - (1000.f / 15.05f)) < 1e-2f);
    assert(std::abs(p95Ms - 19.5f) < 1e-3f);

    const std::vector<float> gtMs = { 4.0f, 5.0f, 6.0f, 5.0f };
    const std::vector<float> rtMs = { 3.0f, 3.5f, 4.0f, 3.5f };
    const std::vector<float> gpuMs = { 8.0f, 9.0f, 10.0f, 9.0f };
    assert(std::abs(computeBenchAverage(gtMs) - 5.0f) < 1e-4f);
    assert(std::abs(computeBenchAverage(rtMs) - 3.5f) < 1e-4f);
    assert(std::abs(computeBenchAverage(gpuMs) - 9.0f) < 1e-4f);

    // 20c. Pool capacity & reuse invariants (spawn 500 -> recycle 200 -> active=300, dormant=200, total=500)
    MockEnemyPool pool{};
    pool.spawn(500);
    assert(pool.active == 500 && pool.dormant == 0 && pool.total() == 500);
    pool.recycle(200);
    assert(pool.active == 300 && pool.dormant == 200 && pool.total() == 500);
    // Re-spawning 150 reuses dormant slots without allocating new total actors
    pool.spawn(150);
    assert(pool.active == 450 && pool.dormant == 50 && pool.total() == 500);
    // Recycling all leaves active=0, dormant=500, total=500
    pool.recycle(450);
    assert(pool.active == 0 && pool.dormant == 500 && pool.total() == 500);
}

void TestSuite21_HitFeelCurvesAndMicroShake() {
    // 21a. 3-phase PlayRate curve for Heavy Guandao preset
    const FPoyingHitFeelTuning guandao = FPoyingHitFeelTuning::MakeHeavyGuandaoPreset();

    const float lightWindup = PoyingEvaluateAttackPlayRate(guandao, 0.10f, false);
    const float lightActive = PoyingEvaluateAttackPlayRate(guandao, 0.42f, false);
    const float lightRecovery = PoyingEvaluateAttackPlayRate(guandao, 0.72f, false);
    assert(lightWindup < 0.85f);
    assert(lightActive > 1.90f);
    assert(lightRecovery < 0.95f);

    const float heavyWindup = PoyingEvaluateAttackPlayRate(guandao, 0.10f, true);
    const float heavyActive = PoyingEvaluateAttackPlayRate(guandao, 0.42f, true);
    const float heavyRecovery = PoyingEvaluateAttackPlayRate(guandao, 0.72f, true);
    assert(heavyWindup < 0.85f);
    assert(heavyActive > 1.90f);
    assert(heavyRecovery < 0.95f);

    // 21b. Heavy attacks have slower wind-up and faster active snap than Light attacks
    assert(heavyWindup < lightWindup);
    assert(heavyActive > lightActive);

    // 21c. All 3 presets satisfy monotonic HitStop ordering (Light < Heavy < Musou)
    const FPoyingHitFeelTuning presets[3] = {
        FPoyingHitFeelTuning::MakeHeavyGuandaoPreset(),
        FPoyingHitFeelTuning::MakeSwiftSlashPreset(),
        FPoyingHitFeelTuning::MakeCinematicBrutalPreset()
    };
    for (const FPoyingHitFeelTuning& p : presets) {
        assert(p.LightHitStopMs < p.HeavyHitStopMs);
        assert(p.HeavyHitStopMs < p.MusouHitStopMs);
    }

    // 21d. Enemy micro-shake oscillates within [-Amp, +Amp] while active and returns 0 when expired
    const float amp = guandao.EnemyMicroShakeCm;
    const float hz = guandao.EnemyMicroShakeHz;
    bool sawPositive = false;
    bool sawNegative = false;
    for (int i = 0; i < 64; ++i) {
        const float elapsed = static_cast<float>(i) * 0.001f;
        const float offset = PoyingEvaluateMicroShakeOffset(elapsed, 0.05f, amp, hz);
        assert(offset >= -amp - 1e-4f && offset <= amp + 1e-4f);
        if (offset > 0.5f) sawPositive = true;
        if (offset < -0.5f) sawNegative = true;
    }
    assert(sawPositive && sawNegative);
    assert(PoyingEvaluateMicroShakeOffset(0.012f, 0.0f, amp, hz) == 0.0f);
    assert(PoyingEvaluateMicroShakeOffset(0.012f, -0.02f, amp, hz) == 0.0f);
}

void checkWarlordMusouTiming() {
    const Swing s = warlordMusou();
    assert(std::abs(s.prep + s.active + s.recover - 1.98f) < .0001f);
    assert(musouPhaseCount(HeroStyle::Guandao) == 5 && musouPhaseCount(HeroStyle::TwinHalberd) == 8);
    for (const auto beat : warlordMusouBeats) {
        assert(std::abs(warlordMusouClipProgress(beat.time) * 80.f - beat.frame) < .001f);
    }
    assert(warlordMusouClipProgress(-1.f) == 0.f && warlordMusouClipProgress(3.f) == 1.f);
    for (int fps : {15, 30, 60, 144}) {
        float travel = 0.f;
        for (int i = 1; i <= 2 * fps; ++i) {
            float a = float(i-1) / fps, b = float(i) / fps;
            assert(warlordMusouClipProgress(a) <= warlordMusouClipProgress(b));
            travel += warlordMusouTravelCm(b) - warlordMusouTravelCm(a);
        }
        assert(std::abs(travel - 328.f) < .001f);
    }
    assert(warlordMusouTravelCm(.16f) == 0.f && warlordMusouTravelCm(1.2f) == 328.f);
}

void checkWarlordSweepTiming() {
    for (float duration : {.80f, .88f, .84f, .98f}) {
        const Swing base = swing(Move::Light);
        const Swing light = warlordNormal(base, duration);
        assert(light.damage == base.damage && light.force == base.force && light.reach == base.reach);
        assert(std::abs(light.prep + light.active + light.recover - duration) < .0001f);
        assert(std::abs(warlordBranchProgress(light.prep, light) * 80.f - 22.f) < .001f);
        assert(std::abs(warlordBranchProgress(light.prep + light.active, light) * 80.f - 50.f) < .001f);
        assert(std::abs(warlordBranchProgress(.75f * duration, light) * 80.f - 60.f) < .001f);
        assert(warlordBranchProgress(-1.f, light) == 0.f && warlordBranchProgress(2.f, light) == 1.f);
    }
    const Swing baseline = swing(Move::Sweep, HeroStyle::Guandao);
    const Swing s = warlordSweep();
    assert(s.prep > baseline.prep && s.recover > baseline.recover);
    assert(s.damage == baseline.damage && s.reach == baseline.reach && s.force == baseline.force);
    const float end = s.prep + s.active;
    assert(std::abs(end + s.recover - 1.30f) < 1e-5f);
    const auto frame = [](float seconds) { return warlordSweepClipProgress(seconds) * 80.f; };
    assert(frame(-.01f) == 0.f && frame(end + s.recover + .01f) == 80.f);
    assert(std::abs(frame(s.prep) - 28.f) < .001f);
    assert(std::abs(frame(s.prep + .5f * s.active) - 39.f) < .001f);
    assert(std::abs(frame(end) - 50.f) < .001f);
    for (int i = 1; i <= 1300; ++i) {
        assert(frame(i * .001f) >= frame((i - 1) * .001f));
    }
}

} // namespace
void advance(Training& g, int steps){for(int i=0;i<steps;++i)g.step(1.f/120,{});}
int main(){
    checkWarlordMusouTiming();
    checkWarlordSweepTiming();
    Training g;
    g.press(Key::Heavy);advance(g,140);
    assert(g.kills==5 && g.serial==5 && g.lastHits==5 && g.soldiers[5].hp==6);
    auto& shield=g.soldiers[5];
    shield.pos=g.pos+Vec{0,1.65f};shield.yaw=pi;
    g.press(Key::Light);advance(g,25);
    assert(g.guardSerial==1 && shield.hp==6);
    g.press(Key::Heavy);advance(g,55);
    assert(shield.hp==3 && g.serial==6);
    advance(g,80);
    shield.pos=g.pos+Vec{0,1.5f};g.press(Key::Heavy);advance(g,140);
    assert(g.done() && g.kills==6);
    g.reset();assert(!g.done() && g.hp==8 && g.serial==0 && !g.engaged);
    g.pos={0,-5};g.press(Key::Heavy);advance(g,140);
    assert(g.serial==0 && !g.engaged);
    g.engaged=true;auto &enemy=g.soldiers[0];enemy.pos=g.pos+Vec{0,1};enemy.warning=.04f;
    g.press(Key::Dodge);advance(g,9);assert(g.hp==8 && g.pos.y>-5);
    g.reset();g.engaged=true;g.hp=1;g.soldiers[0].pos=g.pos+Vec{0,1};g.soldiers[0].warning=.04f;
    advance(g,12);assert(g.done() && g.hp==0);

    // 1. Guard-break stun: J->K (Lift) opens frontal shield to follow-up light slashes
    g.reset();
    auto &sh = g.soldiers[5];
    for(int i=0;i<5;++i) g.soldiers[i].hp = 0;
    sh.pos = g.pos + Vec{0, 1.6f}; sh.yaw = pi;
    g.press(Key::Light); advance(g, 25);
    assert(sh.hp == 6 && g.guardSerial == 1);
    g.press(Key::Heavy); advance(g, 45);
    assert(sh.hp == 3 && sh.guardBroken > 0.f);
    sh.pos = g.pos + Vec{0, 1.5f}; sh.velocity = {};
    advance(g, 35);
    g.press(Key::Light); advance(g, 30);
    assert(sh.hp == 2 && g.guardSerial == 1);

    // 2. J->J->K Whirlwind (Move::Whirl) hits wide side-rear targets
    g.reset();
    for(auto &s:g.soldiers) s.pos = {0, -4.8f};
    g.soldiers[0].pos = g.pos + forward(2.25f) * 2.3f;
    g.press(Key::Light); advance(g, 30);
    g.press(Key::Light); advance(g, 30);
    assert(g.move == Move::Return && g.soldiers[0].hp == 3);
    g.press(Key::Heavy); advance(g, 20);
    assert(g.move == Move::Whirl);
    advance(g, 60);
    assert(g.soldiers[0].hp == 0);

    // 3. Wall & closed-gate line-of-sight protection ("墙后目标不掉血")
    Training campGame(GameMode::Campaign);
    for(auto &s:campGame.soldiers) s.hp = 0;
    campGame.soldiers[0] = campGame.makeUnit(UnitKind::Infantry, {0.f, 9.8f}, pi, 5.f, 1);
    campGame.soldiers[1] = campGame.makeUnit(UnitKind::Infantry, {4.2f, 9.8f}, pi, 5.f, 1);
    campGame.pos = {0.f, 8.2f}; campGame.gate1Open = false;
    campGame.press(Key::Heavy); advance(campGame, 90);
    assert(campGame.soldiers[0].hp == 3); // Blocked by closed Gate 1
    campGame.gate1Open = true;
    campGame.pos = {0.f, 8.2f};
    campGame.press(Key::Heavy); advance(campGame, 90);
    assert(campGame.soldiers[0].hp == 0); // Hits through open doorway
    campGame.pos = {4.2f, 8.2f};
    campGame.press(Key::Heavy); advance(campGame, 90);
    assert(campGame.soldiers[1].hp == 3); // Still blocked by solid palisade wall!

    // 4. Musou gauge & multi-hit advancing Musou with 360 finisher
    campGame.reset();
    campGame.press(Key::Musou); advance(campGame, 10);
    assert(campGame.move == Move::Idle); // Cannot cast below full gauge
    campGame.musou = Training::maxMusou;
    Soldier bossDummy = campGame.makeUnit(UnitKind::Captain, campGame.pos + Vec{0, 1.8f}, pi, .05f, 1);
    Soldier rearDummy = campGame.makeUnit(UnitKind::Infantry, campGame.pos + Vec{0, -1.6f}, 0.f, 5.f, 1);
    campGame.soldiers = {bossDummy, rearDummy};
    int hpBefore = campGame.hp;
    campGame.press(Key::Musou); advance(campGame, 175);
    assert(campGame.musouUsed == 1 && campGame.musou < 50.f);
    assert(campGame.soldiers[0].hp < 8);  // Hit across multiple Musou phases
    assert(campGame.hp == hpBefore);      // Invulnerable during Musou

    // 5. 30-enemy crowd token cap (at most 2 simultaneous normal attackers)
    Training siege(GameMode::Siege);
    for(int step=0; step<360; ++step){
        siege.step(1.f/120, {});
        int activeThreats = 0;
        for(const auto &s:siege.soldiers)
            if(s.hp>0 && s.warning>0 && s.kind!=UnitKind::General) ++activeThreats;
        assert(activeThreats <= Training::maxActiveAttackers);
    }

    // 6. Full 3-stage campaign transitions, same-frame Captain/reinforcement guard, retry idempotency & Boss victory
    Training run(GameMode::Campaign);
    for(auto &s:run.soldiers) if(s.stageTag==1) s.hp = 0;
    run.kills = 10;
    advance(run, 5);
    assert(run.gate1Open && run.stage == 2 && run.gateOpenCount == 1);

    // Enter Courtyard 2 and collide Captain death with reinforcement timer expiration on the exact same tick
    run.pos = {0.f, 15.8f};
    advance(run, 5);
    assert(run.stageEngaged);
    int stage2BaselineCount = int(run.checkpoint.stage == 2 ? run.soldiers.size() : 0);
    int stage2BaselineKills = run.checkpoint.kills;
    Soldier* cap = nullptr;
    for(auto &s:run.soldiers) if(s.kind==UnitKind::Captain) cap = &s;
    assert(cap != nullptr);
    cap->hp = 2;
    cap->pos = run.pos + forward(swing(Move::Sweep).start + .05f) * 1.6f;
    run.softLockEnabled = false;
    run.press(Key::Heavy);
    // Advance to the exact tick before Sweep enters active frames, then collide Captain death with timer expiry
    while(run.elapsed + 1.f/120.f < swing(Move::Sweep).prep) run.step(1.f/120, {});
    run.reinforceTimer = 1.f/240.f;
    run.step(1.f/120, {});
    assert(run.bannerCaptured && run.gate2Open && run.reinforceWavesLeft == 0 && run.gateOpenCount == 2);

    // Mutate state & verify two consecutive retryStage() calls restore identical Stage 2 baseline
    run.hp = 0;
    run.retryStage();
    size_t countRetry1 = run.soldiers.size();
    int killsRetry1 = run.kills;
    float timeRetry1 = run.time;
    assert(int(countRetry1) == stage2BaselineCount && killsRetry1 == stage2BaselineKills && !run.bannerCaptured && !run.gate2Open);
    run.soldiers[0].hp = 0; ++run.kills; advance(run, 40);
    run.retryStage();
    assert(run.soldiers.size() == countRetry1 && run.kills == killsRetry1 && std::abs(run.time - timeRetry1) < 1e-5f);

    // Re-capture banner, enter Stage 3, test Boss vulnerability & single-settlement victory
    for(auto &s:run.soldiers) if(s.kind==UnitKind::Captain){ s.hp=1; s.pos=run.pos+Vec{0,1.4f}; }
    run.press(Key::Heavy); advance(run, 80);
    assert(run.bannerCaptured && run.gate2Open);
    run.pos = {0.f, 26.2f};
    advance(run, 5);
    assert(run.stage == 3 && !run.gate2Open);

    Soldier* gen = nullptr;
    for(auto &s:run.soldiers) if(s.kind==UnitKind::General) gen = &s;
    assert(gen != nullptr);
    gen->pos = {0.f, 28.8f}; gen->wait = 0.f;
    run.pos = {0.f, 26.6f};
    advance(run, 15);
    assert(gen->warning > 0.f && gen->bossMove != BossAttack::None);
    run.pos = {5.f, 26.6f}; // Step out of Boss Slam cone and wait for punish opening
    advance(run, 110);
    assert(gen->vulnerable > 0.f);
    gen->hp = 18;
    int waveEvents = run.eventSerial;
    advance(run, 2);
    assert(run.bossWaveSpawned && run.eventSerial == waveEvents + 1);

    gen = nullptr;
    for(auto &s:run.soldiers) if(s.kind==UnitKind::General) gen = &s;
    assert(gen != nullptr);
    gen->hp = 2; run.pos = gen->pos - Vec{0, 1.6f}; run.yaw = 0.f;
    int prevEvents = run.eventSerial;
    run.press(Key::Heavy); advance(run, 90);
    assert(run.victory && run.done() && run.eventSerial == prevEvents + 1);
    advance(run, 60);
    assert(run.eventSerial == prevEvents + 1);

    // 7. Archer arrow firing & mid-air blade deflection
    Training archTest(GameMode::Campaign);
    archTest.soldiers = {archTest.makeUnit(UnitKind::Archer, {0.f, 4.8f}, pi, 0.f, 1)};
    archTest.props.clear();
    archTest.pos = {0.f, -1.f}; archTest.yaw = 0.f; archTest.engaged = true;
    advance(archTest, 120); // Archer draws (.92s) and looses arrow toward hero
    bool arrowInFlight = false;
    for(const auto &p:archTest.projectiles) if(p.active) arrowInFlight = true;
    assert(arrowInFlight);
    while(true){
        float bestDist = 99.f;
        for(const auto &p:archTest.projectiles) if(p.active) bestDist = std::min(bestDist, (p.pos - archTest.pos).length());
        if(bestDist < 2.9f) break;
        archTest.step(1.f/120.f, {});
    }
    archTest.press(Key::Light);
    advance(archTest, 28);
    assert(archTest.deflectCount == 1 && archTest.musou >= 10.f);

    // 8. Just Dodge (看破瞬闪) + Armor-Piercing Surge Counter breaking frontal shield with Light slash
    Training jdTest;
    for(int i=0;i<5;++i) jdTest.soldiers[i].hp = 0;
    jdTest.engaged = true;
    auto &jdShield = jdTest.soldiers[5];
    jdShield.pos = jdTest.pos + Vec{0.f, 1.35f}; jdShield.yaw = pi; jdShield.warning = .05f;
    jdTest.press(Key::Dodge);
    advance(jdTest, 10);
    assert(jdTest.perfectDodges == 1 && jdTest.perfectTimer > 0.f && jdTest.musou >= 20.f);
    advance(jdTest, 24); // Finish dodge roll
    jdShield.pos = jdTest.pos + Vec{0.f, 2.0f}; jdShield.yaw = pi;
    jdTest.press(Key::Light);
    advance(jdTest, 35);
    assert(jdShield.hp < 6 && jdShield.guardBroken > 0.f);

    // 9. Explosive Oil Jar shatters shields & Supply Crate drops healing Meat Bun
    Training propTest(GameMode::Campaign);
    propTest.soldiers = {propTest.makeUnit(UnitKind::Shield, {0.f, 3.2f}, pi, 5.f, 1)};
    propTest.props = {
        {{0.f, 1.5f}, PropKind::OilJar, 1, true, false},
        {{0.f, -3.0f}, PropKind::SupplyCrate, 1, true, false}
    };
    propTest.pos = {0.f, 0.f}; propTest.yaw = 0.f; propTest.hp = 5;
    propTest.press(Key::Light); advance(propTest, 30);
    assert(!propTest.props[0].intact && propTest.soldiers[0].hp == 2 && propTest.soldiers[0].guardBroken > 0.f);
    propTest.pos = {0.f, -1.6f}; propTest.yaw = pi;
    propTest.press(Key::Light); advance(propTest, 35);
    assert(!propTest.props[1].intact && !propTest.pickups.empty() && propTest.pickups[0].active);
    propTest.pos = {0.f, -3.0f}; advance(propTest, 5);
    assert(propTest.hp == 8 && !propTest.pickups[0].active);

    // 10. Twin Halberds (烈风双戟) style switch & 8-phase frenzy Musou
    Training twinTest(GameMode::Campaign);
    twinTest.toggleStyle();
    assert(twinTest.heroStyle == HeroStyle::TwinHalberd);
    twinTest.musou = Training::maxMusou;
    twinTest.soldiers = {twinTest.makeUnit(UnitKind::Captain, twinTest.pos + Vec{0.f, 1.7f}, pi, 5.f, 1)};
    twinTest.props.clear();
    twinTest.press(Key::Musou);
    advance(twinTest, 175);
    assert(twinTest.musouUsed == 1 && twinTest.comboHits >= 4 && twinTest.soldiers[0].hp < 8);

    // 11. General Phase 2 Charge rush & post-charge vulnerability
    Training chargeTest(GameMode::Campaign);
    chargeTest.stage = 3; chargeTest.stageEngaged = true; chargeTest.engaged = true;
    chargeTest.pos = {0.f, 27.5f};
    Soldier enragedGen = chargeTest.makeUnit(UnitKind::General, {0.f, 33.0f}, pi, 0.f, 3);
    enragedGen.hp = 18; // Enraged (< 60% HP) and at mid-long range (5.5m)
    chargeTest.soldiers = {enragedGen};
    chargeTest.props.clear();
    advance(chargeTest, 5);
    assert(chargeTest.soldiers[0].bossMove == BossAttack::Charge && chargeTest.soldiers[0].warning > 0.f);
    chargeTest.pos = {4.5f, 27.5f}; // Sidestep the charge lane
    advance(chargeTest, 155);
    assert(chargeTest.soldiers[0].pos.y < 30.f && chargeTest.soldiers[0].vulnerable > 0.f && chargeTest.hp == 10);

    // 12. Guard / Perfect Parry (铁壁弹反) stuns nearby enemies & awards +25 Musou
    Training parryTest;
    for(int i=1;i<6;++i) parryTest.soldiers[i].hp = 0;
    parryTest.engaged = true;
    parryTest.soldiers[0].pos = parryTest.pos + Vec{0.f, 1.3f};
    parryTest.soldiers[0].warning = .06f;
    parryTest.press(Key::Guard);
    advance(parryTest, 15);
    assert(parryTest.parryCount == 1 && parryTest.hp == 8 && parryTest.musou >= 25.f && parryTest.soldiers[0].stun > .5f);

    // 13. Aerial Follow-up Ground Slam (J->K Lift into K AirSlam) & Damage Popups
    Training airTest;
    for(int i=1;i<6;++i) airTest.soldiers[i].hp = 0;
    airTest.soldiers[0].hp = 12;
    airTest.soldiers[0].pos = airTest.pos + Vec{0.f, 1.8f};
    airTest.press(Key::Light); advance(airTest, 28);
    airTest.press(Key::Heavy); advance(airTest, 45);
    assert(airTest.move == Move::Lift || airTest.soldiers[0].height > .22f);
    airTest.press(Key::Heavy); advance(airTest, 40);
    assert(airTest.move == Move::AirSlam && airTest.soldiers[0].hp < 8);
    bool hasPopup = false;
    for(const auto &pp:airTest.popups) if(pp.ttl > 0.f && pp.amount > 0) hasPopup = true;
    assert(hasPopup);

    // 14. Soft-Lock snapping & Hard Lock-On target tracking
    Training lockTest(GameMode::Campaign);
    lockTest.soldiers = {lockTest.makeUnit(UnitKind::Captain, {2.0f, 1.0f}, pi, 5.f, 1)};
    lockTest.props.clear();
    lockTest.pos = {0.f, -1.f}; lockTest.yaw = 0.f;
    lockTest.press(Key::Light); advance(lockTest, 20);
    assert(lockTest.yaw > .3f); // Soft-lock snapped toward Captain at (+2, +1)
    lockTest.toggleLockOn();
    assert(lockTest.getLockedEnemy() == &lockTest.soldiers[0]);
    lockTest.toggleLockOn();
    assert(lockTest.getLockedEnemy() == nullptr);

    // 15. Core/PoyingBoonRules aggregation & 25-combo Bloodlust threshold
    {
        std::vector<BoonId> boons = {BoonId::GaleBladeWave, BoonId::IronParryShock, BoonId::BloodlustCombo, BoonId::HeavyGuardCrusher};
        BoonModifiers lowCombo = aggregateBoons(boons, 10);
        assert(lowCombo.enableSweepBladeWave && lowCombo.parryRadiusBonus > 1.f);
        assert(std::abs(lowCombo.attackSpeedScale - 1.f) < 1e-4f && std::abs(lowCombo.heavyDamageScale - 1.2f) < 1e-4f);
        BoonModifiers highCombo = aggregateBoons(boons, 25);
        assert(highCombo.attackSpeedScale > 1.14f && highCombo.musouGainScale > 1.14f);
    }

    // 16. Core/PoyingRankEvaluator & Core/PoyingCrowdRules invariants
    {
        assert(rankGradeLetter(evaluateRankGrade({GameMode::Campaign, 120.f, 2, 18})) == 'S');
        assert(rankGradeLetter(evaluateRankGrade({GameMode::Campaign, 190.f, 6, 8})) == 'A');
        assert(rankGradeLetter(evaluateRankGrade({GameMode::Campaign, 260.f, 10, 4})) == 'B');
        assert(crowd::canClaimAttackToken(0.f, 1) && !crowd::canClaimAttackToken(0.f, crowd::kMaxActiveAttackers));
        Vec orbit = crowd::computeOrbitStep({0.f, 2.0f}, 2.0f, 0, .5f);
        assert(orbit.length() > .1f);
    }

    // 17. Core/PoyingComboGraph: 4-Tier Blade Aura Evolution (0, 1, 20, 55, 120 hits + boundaries)
    {
        AuraStats s0 = computeAuraStats(0);
        assert(s0.tier == AuraTier::None && std::abs(s0.extraReachCm) < 1e-4f && std::abs(s0.gapCloseMaxRangeCm - 650.f) < 1e-4f && !s0.spawnHeavyBladeWave);

        AuraStats s1 = computeAuraStats(1);
        assert(s1.tier == AuraTier::Fierce && std::abs(s1.extraReachCm) < 1e-4f && std::abs(s1.attackSpeedMult - 1.0f) < 1e-4f &&
               std::abs(s1.gatherPullMult - 1.0f) < 1e-4f && std::abs(s1.gapCloseMaxRangeCm - 650.f) < 1e-4f && !s1.spawnHeavyBladeWave);
        assert(computeAuraStats(14).tier == AuraTier::Fierce);

        AuraStats s20 = computeAuraStats(20);
        assert(s20.tier == AuraTier::Brave && std::abs(s20.extraReachCm - 20.f) < 1e-4f && std::abs(s20.attackSpeedMult - 1.08f) < 1e-4f &&
               std::abs(s20.gatherPullMult - 1.40f) < 1e-4f && std::abs(s20.gapCloseMaxRangeCm - 750.f) < 1e-4f && !s20.spawnHeavyBladeWave);
        assert(computeAuraStats(15).tier == AuraTier::Brave && computeAuraStats(39).tier == AuraTier::Brave);

        AuraStats s55 = computeAuraStats(55);
        assert(s55.tier == AuraTier::Blazing && std::abs(s55.extraReachCm - 65.f) < 1e-4f && std::abs(s55.attackSpeedMult - 1.12f) < 1e-4f &&
               std::abs(s55.gatherPullMult - 1.50f) < 1e-4f && std::abs(s55.gapCloseMaxRangeCm - 780.f) < 1e-4f &&
               std::abs(s55.poiseDamageMult - 1.15f) < 1e-4f && std::abs(s55.bowlingKnockbackMult - 1.35f) < 1e-4f &&
               s55.spawnHeavyBladeWave && std::abs(s55.bladeWaveRangeCm - 1000.f) < 1e-4f);
        assert(computeAuraStats(40).tier == AuraTier::Blazing && computeAuraStats(99).tier == AuraTier::Blazing);

        AuraStats s120 = computeAuraStats(120);
        assert(s120.tier == AuraTier::Musou && std::abs(s120.extraReachCm - 105.f) < 1e-4f && std::abs(s120.attackSpeedMult - 1.16f) < 1e-4f &&
               std::abs(s120.gatherPullMult - 1.65f) < 1e-4f && std::abs(s120.gapCloseMaxRangeCm - 820.f) < 1e-4f &&
               std::abs(s120.poiseDamageMult - 1.35f) < 1e-4f && std::abs(s120.bowlingKnockbackMult - 2.0f) < 1e-4f &&
               s120.spawnHeavyBladeWave && std::abs(s120.bladeWaveRangeCm - 1200.f) < 1e-4f);
        assert(computeAuraStats(100).tier == AuraTier::Musou);
    }

    // 18. Core/PoyingComboGraph: ComboHeatState 4.2s hold, 0.35x sprint preservation, warhorse freeze, -12/s step-down & mid-decay recovery
    {
        // Normal 4.2s hold + gradual -12 hits/sec step-down + mid-decay hit recovery
        ComboHeatState heat{};
        onComboHitRegistered(heat, 50);
        assert(heat.comboCount == 50 && std::abs(heat.heatNormalized - 1.0f) < 1e-5f);

        // Mounted warhorse charge freezes heat indefinitely
        updateComboHeat(heat, 25.0f, false, true);
        assert(heat.comboCount == 50 && std::abs(heat.heatNormalized - 1.0f) < 1e-5f);

        // Normal idle drain holds full combo for 4.2s without wiping
        updateComboHeat(heat, 4.0f, false, false);
        assert(heat.comboCount == 50 && heat.heatNormalized > 0.04f);
        updateComboHeat(heat, 0.2f, false, false);
        assert(heat.comboCount == 50 && std::abs(heat.heatNormalized) < 1e-4f);

        // Step-down at 12 hits/sec instead of instant wipe (1.0s -> -12 hits => 38 hits left)
        updateComboHeat(heat, 0.5f, false, false);
        assert(heat.comboCount == 44);
        updateComboHeat(heat, 0.5f, false, false);
        assert(heat.comboCount == 38);

        // Mid-decay hit immediately restores full heat and preserves remaining 38 combo
        onComboHitRegistered(heat, 4);
        assert(heat.comboCount == 42 && std::abs(heat.heatNormalized - 1.0f) < 1e-5f && std::abs(heat.stepDownAccumulator) < 1e-5f);

        // Sprinting toward next enemy pack slows drain to 0.35x (~12.0s hold!)
        updateComboHeat(heat, 11.5f, true, false);
        assert(heat.comboCount == 42 && heat.heatNormalized > 0.03f);

        // Letting step-down finish decays cleanly to 0, and resetComboImmediately clears state
        updateComboHeat(heat, 10.0f, false, false);
        assert(heat.comboCount == 0 && std::abs(heat.heatNormalized) < 1e-5f);
        onComboHitRegistered(heat, 15);
        resetComboImmediately(heat);
        assert(heat.comboCount == 0 && std::abs(heat.heatNormalized) < 1e-5f);
    }

    // 19. Core/PoyingComboGraph: 200ms Blade Pulse window, 5-tier Cancel Priority Pyramid & Magnetic Gap-Closer
    {
        // Blade Pulse 200ms post-active window [activeEnd, activeEnd + 0.20s]
        const float activeEnd = 0.35f;
        assert(isBladePulseWindowOpen(true, 1, 0.35f, activeEnd));
        assert(isBladePulseWindowOpen(true, 3, 0.48f, activeEnd));
        assert(isBladePulseWindowOpen(true, 2, 0.55f, activeEnd));
        assert(!isBladePulseWindowOpen(true, 0, 0.42f, activeEnd));   // Missed swing (0 hits)
        assert(!isBladePulseWindowOpen(false, 2, 0.42f, activeEnd));  // Not a heavy/C-move
        assert(!isBladePulseWindowOpen(true, 2, 0.34f, activeEnd));   // Before activeEnd
        assert(!isBladePulseWindowOpen(true, 2, 0.56f, activeEnd));   // After activeEnd + 0.20s

        // 5-Tier Cancel Priority Pyramid
        assert(canPriorityCancel(CancelTier::None, CancelTier::LightNormal, false));
        assert(!canPriorityCancel(CancelTier::LightNormal, CancelTier::HeavyCharge, false)); // Needs hit confirm / active done
        assert(!canPriorityCancel(CancelTier::LightNormal, CancelTier::LightNormal, true));  // Same tier cannot self-cancel
        assert(canPriorityCancel(CancelTier::LightNormal, CancelTier::HeavyCharge, true));
        assert(canPriorityCancel(CancelTier::HeavyCharge, CancelTier::ExBladePulse, true));
        assert(canPriorityCancel(CancelTier::ExBladePulse, CancelTier::TacticalCancel, true));
        assert(canPriorityCancel(CancelTier::TacticalCancel, CancelTier::UltimateGuard, true));
        assert(!canPriorityCancel(CancelTier::TacticalCancel, CancelTier::HeavyCharge, true)); // Cannot downgrade
        assert(!canPriorityCancel(CancelTier::UltimateGuard, CancelTier::TacticalCancel, true));

        // Magnetic Gap-Closer slide calculation
        assert(std::abs(computeGapCloserSlideCm(180.f)) < 1e-4f);
        assert(std::abs(computeGapCloserSlideCm(210.f)) < 1e-4f);
        assert(std::abs(computeGapCloserSlideCm(400.f) - 255.f) < 1e-4f);
        assert(std::abs(computeGapCloserSlideCm(650.f) - 505.f) < 1e-4f);
        assert(std::abs(computeGapCloserSlideCm(680.f)) < 1e-4f);
        // Extended range with Musou AuraTier (maxRangeCm = 820cm)
        assert(std::abs(computeGapCloserSlideCm(780.f, 210.f, computeAuraStats(120).gapCloseMaxRangeCm) - 635.f) < 1e-4f);
    }

    // 20. Crowd LOD Distance Budgeting, Benchmark Frame-Time Math & Pool Reuse Invariants
    TestSuite20_CrowdPoolAndBenchmarkMetrics();

    // 21. Core/PoyingHitFeelConfig: 3-Phase Attack PlayRate Curves, Preset HitStop Monotonicity & Micro-Shake
    TestSuite21_HitFeelCurvesAndMicroShake();

    return 0;
}

