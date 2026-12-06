#include "../Source/Poying/Training.h"
#include <cassert>
using namespace camp;
void advance(Training& g, int steps){for(int i=0;i<steps;++i)g.step(1.f/120,{});}
int main(){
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

    return 0;
}

