#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace camp {
constexpr float pi = 3.14159265f;
inline float clamp(float x,float a,float b){ return std::max(a,std::min(b,x)); }
inline float angle(float a){ return std::remainder(a,2*pi); }
struct Vec {
    float x=0,y=0;
    Vec operator+(Vec b) const {return {x+b.x,y+b.y};}
    Vec operator-(Vec b) const {return {x-b.x,y-b.y};}
    Vec operator*(float k) const {return {x*k,y*k};}
    float length() const {return std::hypot(x,y);}
};
inline Vec unitVec(Vec v){ float d=v.length(); return d>.0001f ? v*(1.f/d) : Vec{0,1}; }
inline Vec forward(float yaw){ return {std::sin(yaw),std::cos(yaw)}; }
inline float bearing(Vec d){ return std::atan2(d.x,d.y); }

enum class GameMode { Drill, Campaign, Siege };
enum class HeroStyle { Guandao, TwinHalberd };
enum class Move { Idle, Light, Return, Chop, Lift, Sweep, Whirl, AirSlam, Guard, Musou, Dodge };
enum class Key { None, Light, Heavy, Dodge, Musou, Guard };
enum class UnitKind { Infantry, Shield, Captain, General, Archer };
enum class BossAttack { None, Slam, Sweep, Charge };
enum class PropKind { OilJar, SupplyCrate };
enum class PickupKind { MeatBun, WarWine };
enum class Callout { None, JustDodge, Deflect, Explosion, GuardBreak, Heal, Wine, Parry, AirSlam };

struct Swing { float prep, active, recover, start, end, reach, force; int damage; };
inline Swing swing(Move m, HeroStyle style=HeroStyle::Guandao){
    if(style==HeroStyle::TwinHalberd){
        switch(m){
        case Move::Light:   return {.055f,.095f,.15f,-1.25f, 1.25f,2.28f,1.7f,1};
        case Move::Return:  return {.052f,.098f,.15f, 1.30f,-1.30f,2.32f,1.8f,1};
        case Move::Chop:    return {.110f,.110f,.20f, -.50f,  .50f,2.78f,4.4f,2};
        case Move::Lift:    return {.100f,.130f,.22f, -.88f,  .88f,2.65f,3.8f,3};
        case Move::Whirl:   return {.150f,.200f,.30f,-2.75f, 2.75f,3.22f,8.2f,3};
        case Move::AirSlam: return {.115f,.130f,.24f, -.70f,  .70f,2.95f,7.2f,4};
        case Move::Musou:   return {.050f,1.08f,.24f,-2.35f, 2.35f,3.40f,3.2f,2};
        default:            return {.160f,.180f,.27f,-1.95f, 1.95f,3.10f,7.4f,3};
        }
    }
    switch(m){
    case Move::Light:   return {.075f,.115f,.19f,-1.40f, 1.30f,2.45f,1.9f,1};
    case Move::Return:  return {.070f,.120f,.19f, 1.40f,-1.40f,2.50f,1.9f,1};
    case Move::Chop:    return {.170f,.120f,.26f, -.52f,  .55f,2.80f,4.2f,2};
    case Move::Lift:    return {.130f,.150f,.28f, -.72f,  .77f,2.80f,4.0f,3};
    case Move::Whirl:   return {.200f,.240f,.38f,-2.62f, 2.62f,3.45f,8.8f,3};
    case Move::AirSlam: return {.145f,.140f,.28f, -.65f,  .65f,3.05f,7.8f,4};
    case Move::Musou:   return {.060f,1.00f,.28f,-2.25f, 2.25f,3.50f,3.4f,2};
    default:            return {.220f,.210f,.34f,-1.87f, 1.87f,3.30f,8.0f,3};
    }
}
inline int musouPhaseCount(HeroStyle style){ return style==HeroStyle::TwinHalberd ? 8 : 5; }
inline float musouPhaseLen(HeroStyle style){ return style==HeroStyle::TwinHalberd ? .135f : .20f; }
inline Swing musouSlice(int phase, HeroStyle style=HeroStyle::Guandao){
    int last = musouPhaseCount(style) - 1;
    float dur = musouPhaseLen(style);
    if(phase>=last) return {0.f,dur,0.f,-pi,pi,4.20f,10.6f,4};
    float dir = (phase%2==0) ? 1.f : -1.f;
    float arc = style==HeroStyle::TwinHalberd ? 2.40f : 2.25f;
    int dmg = style==HeroStyle::TwinHalberd ? (phase%2==1 ? 2 : 1) : 2;
    return {0.f,dur,0.f,-arc*dir,arc*dir,3.45f,3.0f,dmg};
}

struct Soldier {
    Vec pos{}, velocity{};
    float yaw=pi, stun=0, flash=0, height=0, vz=0, warning=0, wait=0, fallen=0;
    float guardBroken=0, vulnerable=0, attackTimer=0;
    int hp=3, maxHp=3, stageTag=1;
    UnitKind kind=UnitKind::Infantry;
    BossAttack bossMove=BossAttack::None;
    bool shield=false, struck=false, blocked=false, dashHitHero=false;
};

struct Projectile {
    Vec pos{}, vel{};
    float yaw=0, ttl=0;
    int stageTag=1;
    bool active=false;
};

struct CampProp {
    Vec pos{};
    PropKind kind=PropKind::OilJar;
    int stageTag=1;
    bool intact=true, dropsWine=false;
};

struct Pickup {
    Vec pos{};
    PickupKind kind=PickupKind::MeatBun;
    int stageTag=1;
    bool active=false;
};

struct Blast { Vec pos{}; float ttl=0, radius=3.25f; bool golden=false; };

struct Impact { Vec pos{}; float ttl=0; bool metal=false, heavy=false; };

struct DamagePopup { Vec pos{}; float height=1.2f, ttl=0; int amount=0; bool crit=false; };

struct FeedbackTiming {
    float inputBuffer=.22f, lightStop=.026f, sweepStop=.045f, guardStop=.035f, maxSweepStop=.068f;
};

struct StageSnapshot {
    int stage=1, hp=10, kills=0, bestHits=0, musouUsed=0;
    int maxCombo=0, damageTaken=0, perfectDodges=0, deflectCount=0;
    float musou=0, time=0;
    Vec startPos{0,-1};
};

struct Training {
    static constexpr float maxMusou = 100.f;
    static constexpr int maxActiveAttackers = 2;

    FeedbackTiming timing;
    GameMode mode=GameMode::Drill;
    HeroStyle heroStyle=HeroStyle::Guandao;
    std::vector<Soldier> soldiers;
    std::vector<CampProp> props;
    std::vector<Pickup> pickups;
    std::array<Projectile,20> projectiles{};
    std::array<Blast,6> blasts{};
    std::array<Impact,24> impacts{};
    std::array<DamagePopup,24> popups{};

    Vec pos{}, dodgeDir{}, shockwavePos{};
    float yaw=0, elapsed=0, stop=0, stopUsed=0, buffer=0, time=0, clearTime=0, hurt=0, shake=0;
    float musou=0, gate1Anim=0, gate2Anim=0, shockwaveTtl=0, reinforceTimer=0, bannerFlash=0;
    float comboTimer=0, perfectTimer=0, calloutTtl=0, killCamTtl=0;
    Callout callout=Callout::None;
    Move move=Move::Idle;
    Key queued=Key::None;
    int hp=8, maxHp=8, hits=0, lastHits=0, bestHits=0, kills=0;
    int comboHits=0, maxCombo=0, damageTaken=0, perfectDodges=0, deflectCount=0, parryCount=0;
    int serial=0, guardSerial=0, swingSerial=0, heavySerial=0, musouSerial=0, eventSerial=0;
    int impactSlot=0, projSlot=0, blastSlot=0, popupSlot=0, lockTarget=-1, stage=1, musouPhase=-1, musouUsed=0, reinforceWavesLeft=0, gateOpenCount=0;
    bool engaged=false, frozenOnce=false, walking=false, dodgeTriggered=false, surgeActive=false, softLockEnabled=true, slamBurstDone=false;
    bool gate1Open=false, gate2Open=false, bannerCaptured=false, stageEngaged=false, bossWaveSpawned=false, victory=false;
    StageSnapshot checkpoint{};

    Training(GameMode initialMode=GameMode::Drill):mode(initialMode){
        soldiers.reserve(64);
        props.reserve(16);
        pickups.reserve(16);
        reset();
    }

    Swing heroSwing(Move m) const { return swing(m, heroStyle); }

    void setMode(GameMode nextMode){
        mode=nextMode;
        reset();
    }

    void toggleStyle(){
        heroStyle = (heroStyle==HeroStyle::Guandao) ? HeroStyle::TwinHalberd : HeroStyle::Guandao;
        if(move!=Move::Idle && move!=Move::Dodge){ move=Move::Idle; elapsed=0; musouPhase=-1; }
    }

    void setCallout(Callout c, float dur=1.15f){
        callout=c; calloutTtl=dur;
    }

    void addCombo(int n=1){
        comboHits += n;
        maxCombo = std::max(maxCombo, comboHits);
        comboTimer = 3.2f;
    }

    int rankGrade() const {
        float t = victory ? clearTime : time;
        if(mode==GameMode::Drill) return (t<=18.f && damageTaken==0) ? 3 : (t<=32.f && damageTaken<=2) ? 2 : 1;
        if(mode==GameMode::Siege) return (t<=48.f && damageTaken<=3) ? 3 : (t<=80.f && damageTaken<=6) ? 2 : 1;
        return (t<=145.f && damageTaken<=4 && maxCombo>=10) ? 3 : (t<=220.f && damageTaken<=8) ? 2 : 1;
    }

    Soldier makeUnit(UnitKind kind, Vec p, float facing, float waitDelay, int stg=1){
        Soldier s{};
        s.pos=p; s.yaw=facing; s.wait=waitDelay; s.kind=kind; s.stageTag=stg;
        s.shield=(kind==UnitKind::Shield);
        s.maxHp = kind==UnitKind::General ? 38 : kind==UnitKind::Captain ? 14 : kind==UnitKind::Shield ? 6 : kind==UnitKind::Archer ? 2 : 3;
        s.hp=s.maxHp;
        return s;
    }

    void saveSnapshot(int stg, Vec spawnPos){
        checkpoint={stg, hp, kills, bestHits, musouUsed, maxCombo, damageTaken, perfectDodges, deflectCount, musou, time, spawnPos};
    }

    void appendStage3Entities(){
        soldiers.push_back(makeUnit(UnitKind::General,  { 0.0f, 35.2f}, pi, 1.35f, 3));
        soldiers.push_back(makeUnit(UnitKind::Shield,   {-2.3f, 32.0f}, pi+.15f, 1.8f, 3));
        soldiers.push_back(makeUnit(UnitKind::Shield,   { 2.3f, 32.0f}, pi-.15f, 2.0f, 3));
        soldiers.push_back(makeUnit(UnitKind::Infantry, {-4.2f, 31.3f}, pi+.30f, 1.6f, 3));
        soldiers.push_back(makeUnit(UnitKind::Infantry, {-1.3f, 30.8f}, pi+.08f, 2.2f, 3));
        soldiers.push_back(makeUnit(UnitKind::Infantry, { 1.3f, 30.8f}, pi-.08f, 2.4f, 3));
        soldiers.push_back(makeUnit(UnitKind::Infantry, { 4.2f, 31.3f}, pi-.30f, 1.9f, 3));
        soldiers.push_back(makeUnit(UnitKind::Archer,   {-6.4f, 36.8f}, pi+.32f, 2.1f, 3));
        soldiers.push_back(makeUnit(UnitKind::Archer,   { 6.4f, 36.8f}, pi-.32f, 2.5f, 3));
        props.push_back({{-4.8f, 33.6f}, PropKind::OilJar, 3, true, false});
        props.push_back({{ 4.8f, 33.6f}, PropKind::OilJar, 3, true, false});
        props.push_back({{-8.2f, 29.4f}, PropKind::SupplyCrate, 3, true, false});
        props.push_back({{ 8.2f, 29.4f}, PropKind::SupplyCrate, 3, true, true});
    }

    void buildStageUnits(int stg){
        soldiers.clear();
        props.clear();
        pickups.clear();
        projectiles={};
        reinforceTimer=0; reinforceWavesLeft=0; bossWaveSpawned=false;
        if(stg==1){
            for(int i=0;i<5;++i)
                soldiers.push_back(makeUnit(UnitKind::Infantry, Vec{0,-1}+forward((i-2)*.43f)*2.45f, pi, 1.6f+i*.32f, 1));
            soldiers.push_back(makeUnit(UnitKind::Shield,   { 0.0f, 5.6f}, pi, 2.0f, 1));
            soldiers.push_back(makeUnit(UnitKind::Infantry, {-3.1f, 5.0f}, pi+.25f, 2.2f, 1));
            soldiers.push_back(makeUnit(UnitKind::Infantry, { 3.1f, 5.0f}, pi-.25f, 2.4f, 1));
            soldiers.push_back(makeUnit(UnitKind::Infantry, {-1.7f, 6.7f}, pi+.10f, 2.6f, 1));
            soldiers.push_back(makeUnit(UnitKind::Infantry, { 1.7f, 6.7f}, pi-.10f, 2.8f, 1));
            soldiers.push_back(makeUnit(UnitKind::Archer,   {-5.4f, 6.4f}, pi+.36f, 2.4f, 1));
            soldiers.push_back(makeUnit(UnitKind::Archer,   { 5.4f, 6.4f}, pi-.36f, 2.9f, 1));
            props.push_back({{ 1.35f, 5.5f}, PropKind::OilJar, 1, true, false});
            props.push_back({{-6.5f, 2.6f},  PropKind::SupplyCrate, 1, true, false});
            props.push_back({{ 6.5f, 2.6f},  PropKind::SupplyCrate, 1, true, true});
        } else if(stg==2){
            soldiers.push_back(makeUnit(UnitKind::Shield,   {-1.55f, 14.3f}, pi, 1.4f, 2));
            soldiers.push_back(makeUnit(UnitKind::Shield,   { 0.00f, 14.0f}, pi, 1.6f, 2));
            soldiers.push_back(makeUnit(UnitKind::Shield,   { 1.55f, 14.3f}, pi, 1.8f, 2));
            soldiers.push_back(makeUnit(UnitKind::Infantry, {-4.2f, 15.0f}, pi+.35f, 1.5f, 2));
            soldiers.push_back(makeUnit(UnitKind::Infantry, {-2.9f, 16.4f}, pi+.22f, 1.9f, 2));
            soldiers.push_back(makeUnit(UnitKind::Infantry, { 2.9f, 16.4f}, pi-.22f, 2.1f, 2));
            soldiers.push_back(makeUnit(UnitKind::Infantry, { 4.2f, 15.0f}, pi-.35f, 1.7f, 2));
            soldiers.push_back(makeUnit(UnitKind::Infantry, {-1.8f, 17.8f}, pi+.12f, 2.3f, 2));
            soldiers.push_back(makeUnit(UnitKind::Infantry, { 1.8f, 17.8f}, pi-.12f, 2.5f, 2));
            soldiers.push_back(makeUnit(UnitKind::Archer,   {-5.2f, 20.5f}, pi+.30f, 2.0f, 2));
            soldiers.push_back(makeUnit(UnitKind::Archer,   { 5.2f, 20.5f}, pi-.30f, 2.6f, 2));
            soldiers.push_back(makeUnit(UnitKind::Captain,  { 0.0f, 17.2f}, pi, 1.8f, 2));
            props.push_back({{-2.75f, 14.5f}, PropKind::OilJar, 2, true, false});
            props.push_back({{ 2.75f, 14.5f}, PropKind::OilJar, 2, true, false});
            props.push_back({{-7.8f, 18.2f},  PropKind::SupplyCrate, 2, true, false});
            props.push_back({{ 7.8f, 18.2f},  PropKind::SupplyCrate, 2, true, true});
            reinforceTimer=8.5f;
            reinforceWavesLeft=2;
        } else if(stg==3){
            appendStage3Entities();
        }
    }

    void reset(){
        pos={0,-1}; dodgeDir={0,1}; yaw=elapsed=stop=stopUsed=buffer=time=clearTime=hurt=shake=0;
        musou=0; gate1Anim=gate2Anim=shockwaveTtl=reinforceTimer=bannerFlash=0;
        comboTimer=perfectTimer=calloutTtl=killCamTtl=0; callout=Callout::None;
        move=Move::Idle; queued=Key::None;
        maxHp = (mode==GameMode::Drill) ? 8 : 10;
        hp=maxHp; hits=lastHits=bestHits=kills=0;
        comboHits=maxCombo=damageTaken=perfectDodges=deflectCount=parryCount=0;
        serial=guardSerial=swingSerial=heavySerial=musouSerial=eventSerial=impactSlot=projSlot=blastSlot=popupSlot=0;
        lockTarget=-1; stage=1; musouPhase=-1; musouUsed=0; reinforceWavesLeft=0; gateOpenCount=0;
        engaged=frozenOnce=walking=dodgeTriggered=surgeActive=slamBurstDone=false;
        gate1Open=gate2Open=bannerCaptured=stageEngaged=bossWaveSpawned=victory=false;
        impacts={}; projectiles={}; blasts={}; popups={};
        soldiers.clear(); props.clear(); pickups.clear();

        if(mode==GameMode::Drill){
            for(int i=0;i<6;++i){
                Vec p = i<5 ? pos+forward((i-2)*.43f)*2.45f : Vec{.3f,4.6f};
                soldiers.push_back(makeUnit(i==5?UnitKind::Shield:UnitKind::Infantry, p, pi, 1.7f+i*.36f, 1));
            }
            saveSnapshot(1, pos);
        } else if(mode==GameMode::Siege){
            musou=maxMusou;
            engaged=true; stageEngaged=true;
            for(int i=0;i<30;++i){
                int row = i / 10;
                int col = i % 10;
                float ang = (col - 4.5f) * .31f;
                float dist = 2.55f + row * 1.45f;
                UnitKind k = (i==24) ? UnitKind::Captain : (i==21||i==28) ? UnitKind::Archer : (i%7==5) ? UnitKind::Shield : UnitKind::Infantry;
                soldiers.push_back(makeUnit(k, pos + forward(ang)*dist, pi+ang*.3f, 1.0f+(i%8)*.32f, 1));
            }
            props.push_back({{-3.6f, 3.8f}, PropKind::OilJar, 1, true, false});
            props.push_back({{ 3.6f, 3.8f}, PropKind::OilJar, 1, true, false});
            props.push_back({{ 0.0f,-4.2f}, PropKind::SupplyCrate, 1, true, false});
            saveSnapshot(1, pos);
        } else {
            stageEngaged=false;
            buildStageUnits(1);
            saveSnapshot(1, pos);
        }
    }

    void retryStage(){
        if(mode!=GameMode::Campaign){ reset(); return; }
        stage=checkpoint.stage;
        hp=checkpoint.hp;
        musou=checkpoint.musou;
        time=checkpoint.time;
        kills=checkpoint.kills;
        bestHits=checkpoint.bestHits;
        musouUsed=checkpoint.musouUsed;
        maxCombo=checkpoint.maxCombo;
        damageTaken=checkpoint.damageTaken;
        perfectDodges=checkpoint.perfectDodges;
        deflectCount=checkpoint.deflectCount;
        comboHits=0; comboTimer=perfectTimer=calloutTtl=killCamTtl=0; callout=Callout::None;
        pos=checkpoint.startPos;
        yaw=0; elapsed=stop=stopUsed=buffer=hurt=shake=shockwaveTtl=bannerFlash=0;
        move=Move::Idle; queued=Key::None; musouPhase=-1; lockTarget=-1;
        hits=lastHits=0; frozenOnce=walking=dodgeTriggered=surgeActive=slamBurstDone=victory=false;
        impacts={}; projectiles={}; blasts={}; popups={};
        gate1Open = (stage>=2);
        gate2Open = false;
        gateOpenCount = (stage>=2) ? 1 : 0;
        gate1Anim = gate1Open ? 1.f : 0.f;
        gate2Anim = 0.f;
        bannerCaptured = (stage>=3);
        stageEngaged = (stage>=2);
        engaged = stageEngaged;
        buildStageUnits(stage);
    }

    bool done() const {
        if(mode==GameMode::Drill) return kills==6 || hp<=0;
        if(mode==GameMode::Siege) return kills>=int(soldiers.size()) || hp<=0;
        return victory || hp<=0;
    }

    int stageAlive(int stg) const {
        int c=0;
        for(const auto &s:soldiers) if(s.stageTag==stg && s.hp>0) ++c;
        return c;
    }

    const Soldier* findBoss() const {
        for(const auto &s:soldiers)
            if((s.kind==UnitKind::General || s.kind==UnitKind::Captain) && s.hp>0) return &s;
        return nullptr;
    }

    const Soldier* getLockedEnemy() const {
        if(lockTarget >= 0 && lockTarget < int(soldiers.size())){
            const auto &s = soldiers[lockTarget];
            if(s.hp > 0 && (mode!=GameMode::Campaign || s.stageTag<=stage)) return &s;
        }
        return nullptr;
    }

    void toggleLockOn(){
        if(getLockedEnemy()){ lockTarget = -1; return; }
        int bestIdx = -1;
        float bestScore = 1e9f;
        for(size_t i=0; i<soldiers.size(); ++i){
            const auto &s = soldiers[i];
            if(s.hp<=0 || (mode==GameMode::Campaign && s.stageTag>stage)) continue;
            float d = (s.pos - pos).length();
            if(d > 16.f) continue;
            float prio = (s.kind==UnitKind::General) ? -8.f : (s.kind==UnitKind::Captain ? -5.f : 0.f);
            float score = d + prio;
            if(score < bestScore){ bestScore = score; bestIdx = int(i); }
        }
        lockTarget = bestIdx;
    }

    void spawnPopup(Vec p, float h, int dmg, bool crit){
        popups[popupSlot++%popups.size()] = {p, h + 1.45f, .72f, dmg, crit};
    }

    bool hasAirborneEnemyNearby() const {
        for(const auto &s:soldiers)
            if(s.hp>0 && s.height > .22f && (s.pos - pos).length() < 3.6f) return true;
        return false;
    }

    bool wallBlocked(Vec a, Vec b) const {
        auto crosses=[&](float wallY, float doorHalfW, bool open){
            if((a.y-wallY)*(b.y-wallY) > 0.f) return false;
            float dy = b.y - a.y;
            float x = std::abs(dy) < .0001f ? a.x : a.x + (b.x - a.x) * ((wallY - a.y) / dy);
            return !open || std::abs(x) > doorHalfW;
        };
        if(crosses(9.0f, 2.20f, mode==GameMode::Campaign && gate1Open)) return true;
        if(mode==GameMode::Campaign && crosses(25.0f, 2.30f, gate2Open)) return true;
        return false;
    }

    Vec constrainPos(Vec prev, Vec next, bool heroUnit, int unitStage=1) const {
        if(mode==GameMode::Drill){
            float mx = heroUnit ? 7.2f : 7.4f;
            return {clamp(next.x,-mx,mx), clamp(next.y, heroUnit?-5.f:-5.3f, heroUnit?7.2f:7.5f)};
        }
        if(mode==GameMode::Siege){
            float mx = heroUnit ? 10.2f : 10.5f;
            return {clamp(next.x,-mx,mx), clamp(next.y, -5.8f, 8.2f)};
        }
        float maxX = next.y < 9.0f ? 9.0f : (next.y < 25.0f ? 10.3f : 10.8f);
        next.x = clamp(next.x, -maxX, maxX);
        float minY = -5.2f;
        if(!heroUnit){
            if(unitStage==2) minY = 9.6f;
            else if(unitStage==3) minY = 25.6f;
        } else if(stage==3 && stageEngaged){
            minY = 25.55f;
        }
        next.y = clamp(next.y, minY, 41.2f);

        auto resolveGate=[&](float wallY, float halfThick, float doorHalfW, bool open){
            if(std::abs(next.y - wallY) < halfThick){
                if(!open || std::abs(next.x) > doorHalfW){
                    next.y = (prev.y <= wallY) ? (wallY - halfThick) : (wallY + halfThick);
                }
            } else if((prev.y - wallY) * (next.y - wallY) < 0.f){
                if(!open || std::abs(next.x) > doorHalfW){
                    next.y = (prev.y < wallY) ? (wallY - halfThick) : (wallY + halfThick);
                }
            }
        };
        resolveGate(9.0f,  .42f, 2.05f, gate1Open);
        resolveGate(25.0f, .42f, 2.15f, gate2Open);

        if(next.y > 16.f && next.y < 22.f){
            Vec plinth{0.f, 19.2f};
            Vec d = next - plinth;
            float len = d.length();
            if(len < .82f) next = plinth + unitVec(len>.001f ? d : Vec{0,-1}) * .82f;
        }
        return next;
    }

    void addMusou(float amount){
        if(move!=Move::Musou) musou = clamp(musou + amount, 0.f, maxMusou);
    }

    void openInnerGateOnce(){
        if(!gate2Open){
            gate2Open=true;
            ++gateOpenCount;
            ++eventSerial;
        }
    }

    void triggerJustDodge(){
        if(dodgeTriggered) return;
        dodgeTriggered = true;
        perfectTimer = 1.4f;
        ++perfectDodges;
        addMusou(20.f);
        addCombo(1);
        setCallout(Callout::JustDodge, 1.3f);
        ++musouSerial;
    }

    void triggerParry(Vec attackerPos){
        ++parryCount;
        ++guardSerial;
        ++heavySerial;
        addMusou(25.f);
        addCombo(2);
        setCallout(Callout::Parry, 1.35f);
        blasts[blastSlot++%blasts.size()] = {pos, .36f, 2.95f, true};
        impacts[impactSlot++%impacts.size()] = {pos + unitVec(attackerPos - pos)*.7f, .26f, true, true};
        shake = std::max(shake, .12f);
        for(auto &s:soldiers){
            if(s.hp<=0) continue;
            Vec d = s.pos - pos;
            if(d.length() <= 3.0f && !wallBlocked(pos, s.pos)){
                s.stun = std::max(s.stun, 1.15f);
                s.warning = 0; s.attackTimer = 0; s.bossMove = BossAttack::None;
                if(s.kind==UnitKind::General) s.vulnerable = std::max(s.vulnerable, 1.25f);
                if(s.shield) s.guardBroken = 1.8f;
                float resist = (s.kind==UnitKind::General) ? .35f : .95f;
                s.velocity = unitVec(d) * (6.2f * resist);
            }
        }
        perfectTimer = 1.2f;
    }

    void damageHero(int dmg, float shakeMag, Vec attackerPos={}){
        if(move==Move::Musou || hurt>0) return;
        if(move==Move::Dodge){
            if(elapsed < .20f) triggerJustDodge();
            return;
        }
        if(move==Move::Guard){
            if(elapsed <= .22f){
                triggerParry(attackerPos.length()>.01f ? attackerPos : pos + forward(yaw));
                return;
            }
            // Normal block absorbs light hits, reduces heavy hits to 1
            ++guardSerial;
            impacts[impactSlot++%impacts.size()] = {pos + forward(yaw)*.55f, .22f, true, false};
            if(dmg <= 1){ hurt = .25f; return; }
            dmg = 1;
        }
        hp = std::max(0, hp - dmg);
        damageTaken += dmg;
        comboHits = 0;
        comboTimer = 0;
        hurt = dmg > 1 ? .75f : .65f;
        shake = std::max(shake, shakeMag);
        if(dmg > 1) ++heavySerial;
    }

    void onEnemyDefeated(Soldier &s){
        ++kills;
        addMusou(12.f);
        if(s.kind==UnitKind::General || s.kind==UnitKind::Captain){
            killCamTtl = .52f;
        }
        if(mode!=GameMode::Campaign) return;
        if(stage==2 && s.kind==UnitKind::Captain && !bannerCaptured){
            bannerCaptured=true;
            bannerFlash=1.f;
            reinforceWavesLeft=0;
            reinforceTimer=0;
            openInnerGateOnce();
            for(auto &other:soldiers) if(other.stageTag==2 && other.hp>0) other.stun=std::max(other.stun, .65f);
            bool hasStage3=false;
            for(const auto &other:soldiers) if(other.stageTag==3) hasStage3=true;
            if(!hasStage3) appendStage3Entities();
        } else if(stage==3 && s.kind==UnitKind::General && !victory){
            victory=true;
            clearTime=time;
            ++eventSerial;
            for(auto &other:soldiers) if(other.hp>0){ other.warning=0; other.attackTimer=0; other.bossMove=BossAttack::None; other.stun=99.f; }
        }
    }

    void detonateProp(CampProp &pr){
        if(!pr.intact) return;
        pr.intact = false;
        engaged = true;
        if(pr.kind==PropKind::SupplyCrate){
            pickups.push_back({pr.pos, pr.dropsWine ? PickupKind::WarWine : PickupKind::MeatBun, pr.stageTag, true});
            impacts[impactSlot++%impacts.size()] = {pr.pos, .24f, false, true};
            ++serial;
            return;
        }
        blasts[blastSlot++%blasts.size()] = {pr.pos, .42f, 3.25f};
        impacts[impactSlot++%impacts.size()] = {pr.pos, .28f, false, true};
        shake = std::max(shake, .16f);
        ++heavySerial; ++eventSerial;
        setCallout(Callout::Explosion, 1.25f);

        const size_t initialCount = soldiers.size();
        for(size_t i=0; i<initialCount; ++i){
            auto &s = soldiers[i];
            if(s.hp<=0) continue;
            Vec d = s.pos - pr.pos;
            if(d.length() > 3.25f || wallBlocked(pr.pos, s.pos)) continue;
            s.hp -= 4;
            s.flash = .20f;
            s.guardBroken = 2.4f;
            s.stun = .95f;
            s.warning = 0;
            s.attackTimer = 0;
            s.bossMove = BossAttack::None;
            if(s.kind==UnitKind::General) s.vulnerable = 1.35f;
            float resist = (s.kind==UnitKind::General) ? .40f : (s.kind==UnitKind::Captain ? .70f : 1.f);
            s.velocity = unitVec(d) * (7.8f * resist);
            s.vz = 4.5f * resist;
            ++serial;
            addCombo(1);
            addMusou(8.f);
            if(s.hp<=0) onEnemyDefeated(s);
        }
    }

    void press(Key key){
        if(done()) return;
        if(key==Key::Musou && musou<maxMusou) return;
        queued=key; buffer=timing.inputBuffer;
    }

    void begin(Key key, Vec input){
        if(key==Key::Musou && musou<maxMusou) { queued=Key::None; return; }
        Move previous=move;
        surgeActive=false;
        slamBurstDone=false;
        if(key==Key::Musou){
            move=Move::Musou;
            musou=0; musouPhase=-1; ++musouUsed; ++musouSerial;
        } else if(key==Key::Dodge){
            move=Move::Dodge;
            dodgeTriggered=false;
        } else if(key==Key::Guard){
            move=Move::Guard;
        } else if(key==Key::Heavy){
            if((previous==Move::Lift || hasAirborneEnemyNearby()) && previous!=Move::Light && previous!=Move::Return){
                move=Move::AirSlam;
                setCallout(Callout::AirSlam, .95f);
            } else {
                move = (previous==Move::Light) ? Move::Lift : (previous==Move::Return) ? Move::Whirl : Move::Sweep;
            }
            if(perfectTimer>0){ surgeActive=true; perfectTimer=0; }
        } else {
            move = (previous==Move::Light) ? Move::Return : (previous==Move::Return) ? Move::Chop : Move::Light;
            if(perfectTimer>0){ surgeActive=true; perfectTimer=0; }
        }
        if(input.length()>.1f) yaw=bearing(input);
        // Hard Lock-On or Soft-Lock orientation snapping on combat initiation
        if(key!=Key::Dodge){
            if(const Soldier* locked = getLockedEnemy()){
                yaw = bearing(locked->pos - pos);
            } else if(softLockEnabled && move!=Move::Guard){
                float bestDist = 4.15f;
                float snapYaw = yaw;
                for(const auto &s:soldiers){
                    if(s.hp<=0 || (mode==GameMode::Campaign && s.stageTag>stage)) continue;
                    Vec d = s.pos - pos;
                    float dist = d.length();
                    if(dist < .2f || dist > bestDist) continue;
                    if(std::abs(angle(bearing(d) - yaw)) < .95f && !wallBlocked(pos, s.pos)){
                        bestDist = dist;
                        snapYaw = bearing(d);
                    }
                }
                yaw = snapYaw;
            }
        }
        dodgeDir=forward(yaw);
        elapsed=0; hits=0; stopUsed=0; frozenOnce=false; queued=Key::None;
        for(auto &s:soldiers) s.struck=false;
        if(move!=Move::Dodge && move!=Move::Musou && move!=Move::Guard) ++swingSerial;
    }

    void applySweepArc(const Swing &a, float lo, float hi, bool isMusouFinisher){
        // 1. Deflect incoming enemy arrows mid-air
        for(auto &p:projectiles){
            if(!p.active) continue;
            Vec d = p.pos - pos;
            float rel = angle(bearing(d) - yaw);
            if(d.length() <= a.reach + .40f && rel >= lo - .28f && rel <= hi + .28f){
                p.active = false;
                impacts[impactSlot++%impacts.size()] = {p.pos, .24f, true, false};
                ++guardSerial;
                ++deflectCount;
                addMusou(10.f);
                addCombo(1);
                setCallout(Callout::Deflect, 1.1f);
            }
        }

        // 2. Hit destructible camp props (Explosive Oil Jars & Supply Crates)
        for(auto &pr:props){
            if(!pr.intact) continue;
            Vec d = pr.pos - pos;
            float rel = angle(bearing(d) - yaw);
            if(d.length() <= a.reach + .35f && rel >= lo && rel <= hi && !wallBlocked(pos, pr.pos)){
                detonateProp(pr);
            }
        }

        // 3. Hit enemy soldiers
        const size_t initialCount = soldiers.size();
        for(size_t i=0; i<initialCount; ++i){
            auto &s = soldiers[i];
            if(s.hp<=0 || s.struck) continue;
            Vec delta=s.pos-pos;
            float dist=delta.length();
            float rel=angle(bearing(delta)-yaw);
            if(dist > a.reach+.25f || rel < lo || rel > hi) continue;
            if(wallBlocked(pos, s.pos)) continue;

            s.struck=true; engaged=true;
            if(mode==GameMode::Campaign && s.stageTag==stage) stageEngaged=true;

            bool frontal = std::abs(angle(bearing(pos-s.pos)-s.yaw)) < 1.25f;
            bool breaksGuard = (surgeActive || move==Move::Lift || move==Move::Sweep || move==Move::Whirl || move==Move::AirSlam || move==Move::Musou);
            s.blocked = s.shield && s.guardBroken<=0 && frontal && !breaksGuard;
            bool heavyImpact = (surgeActive || move==Move::Sweep || move==Move::Whirl || move==Move::Lift || move==Move::AirSlam || isMusouFinisher);
            impacts[impactSlot++%impacts.size()] = {s.pos, .24f, s.blocked, heavyImpact};
            s.flash = .15f;

            if(s.blocked){
                ++guardSerial;
                addMusou(5.f);
                if(!frozenOnce){ stop=timing.guardStop; stopUsed=stop; frozenOnce=true; }
                shake=std::max(shake, .035f);
                continue;
            }

            if(s.shield && frontal && (move==Move::Lift || move==Move::AirSlam || surgeActive)){
                s.guardBroken = 1.8f;
                setCallout(Callout::GuardBreak, 1.0f);
                ++heavySerial;
            }

            int dmg = a.damage + (surgeActive ? 2 : 0) + (move==Move::AirSlam && s.height>.15f ? 1 : 0);
            bool bossPoise = (s.kind==UnitKind::General && (s.warning>0 || s.attackTimer>0) && move!=Move::Musou && !surgeActive);
            if(s.kind==UnitKind::General && s.vulnerable>0 && heavyImpact){
                dmg += 1;
                s.vulnerable = 0;
                ++heavySerial;
            }

            ++hits; ++serial;
            addCombo(1);
            s.hp -= dmg;
            spawnPopup(s.pos, s.height, dmg, heavyImpact || surgeActive);
            addMusou(heavyImpact ? 13.f : 9.f);

            if(!bossPoise){
                s.stun = (move==Move::Sweep||move==Move::Whirl||isMusouFinisher) ? .72f : (move==Move::Lift ? .82f : .42f);
                s.warning = 0;
                s.attackTimer = 0;
                s.bossMove = BossAttack::None;
                Vec outDir = unitVec(delta);
                if(move==Move::Sweep || move==Move::Whirl){
                    float sign = (a.end >= a.start) ? 1.f : -1.f;
                    Vec tang = forward(bearing(delta) + sign * 1.05f);
                    outDir = unitVec(outDir * .62f + tang * .55f);
                } else if(move==Move::Musou && !isMusouFinisher){
                    outDir = unitVec(forward(yaw) * .78f + outDir * .28f);
                }
                float resist = (s.kind==UnitKind::General) ? .42f : (s.kind==UnitKind::Captain ? .68f : 1.f);
                s.velocity = outDir * (a.force * resist);
                if(move==Move::Sweep || move==Move::Whirl || move==Move::Lift || isMusouFinisher){
                    s.vz = (move==Move::Lift ? 5.0f : isMusouFinisher ? 4.6f : 3.2f) * resist;
                }
            }

            if(s.hp<=0) onEnemyDefeated(s);

            if(move!=Move::Musou){
                float baseStop = (move==Move::Sweep||move==Move::Whirl) ? timing.sweepStop : timing.lightStop;
                float cap = (move==Move::Sweep||move==Move::Whirl) ? timing.maxSweepStop : timing.lightStop + .016f;
                if(!frozenOnce){
                    stop = baseStop; stopUsed = baseStop; frozenOnce = true;
                    if(heavyImpact) ++heavySerial;
                } else if(stopUsed < cap){
                    float extra = std::min(.009f, cap - stopUsed);
                    stop += extra; stopUsed += extra;
                }
            } else if(isMusouFinisher && !frozenOnce){
                stop = timing.sweepStop; frozenOnce = true; ++heavySerial;
            }
            shake = std::max(shake, isMusouFinisher ? .14f : (move==Move::Sweep||move==Move::Whirl) ? .10f : .034f);
        }
    }

    void strike(float old, float now){
        if(move==Move::Musou){
            Swing total = heroSwing(Move::Musou);
            if(now < total.prep || old > total.prep + total.active) return;
            int totalPhases = musouPhaseCount(heroStyle);
            float pLen = musouPhaseLen(heroStyle);
            int phase = clamp(int((now - total.prep) / pLen), 0, totalPhases - 1);
            if(phase != musouPhase){
                musouPhase = phase;
                frozenOnce = false;
                for(auto &s:soldiers) s.struck=false;
                ++swingSerial;
                if(phase == totalPhases - 1){
                    shockwaveTtl = .38f;
                    shockwavePos = pos;
                    ++musouSerial;
                }
            }
            float sliceStart = total.prep + phase * pLen;
            Swing sl = musouSlice(phase, heroStyle);
            if(phase == totalPhases - 1){
                applySweepArc(sl, -pi-.2f, pi+.2f, true);
            } else {
                auto ph=[&](float t){ return sl.start + (sl.end - sl.start)*clamp((t - sliceStart)/sl.active, 0.f, 1.f); };
                float lo = std::min(ph(old), ph(now)) - .24f;
                float hi = std::max(ph(old), ph(now)) + .24f;
                applySweepArc(sl, lo, hi, false);
            }
            return;
        }
        Swing a=heroSwing(move);
        if(now<a.prep || old>a.prep+a.active) return;
        if(move==Move::AirSlam && !slamBurstDone){
            slamBurstDone = true;
            Vec slamPos = pos + forward(yaw)*1.35f;
            blasts[blastSlot++%blasts.size()] = {slamPos, .34f, 2.35f, false};
            shake = std::max(shake, .12f);
            ++heavySerial;
        }
        auto phase=[&](float t){ return a.start+(a.end-a.start)*clamp((t-a.prep)/a.active,0.f,1.f); };
        float lo=std::min(phase(old),phase(now))-.15f, hi=std::max(phase(old),phase(now))+.15f;
        applySweepArc(a, lo, hi, false);
    }

    void updateCampaignFlow(float dt){
        gate1Anim = clamp(gate1Anim + (gate1Open ? dt*2.4f : -dt*2.4f), 0.f, 1.f);
        gate2Anim = clamp(gate2Anim + (gate2Open ? dt*2.4f : -dt*2.4f), 0.f, 1.f);
        bannerFlash = std::max(0.f, bannerFlash - dt*1.4f);

        // Collect battlefield pickups (Meat Bun / War Wine)
        if(!done()){
            for(auto &pk:pickups){
                if(!pk.active) continue;
                if((pk.pos - pos).length() < 1.05f){
                    pk.active = false;
                    if(pk.kind==PickupKind::MeatBun){
                        hp = std::min(maxHp, hp + 3);
                        setCallout(Callout::Heal, 1.15f);
                    } else {
                        addMusou(35.f);
                        setCallout(Callout::Wine, 1.15f);
                    }
                    ++eventSerial;
                }
            }
        }

        if(mode!=GameMode::Campaign || done()) return;

        if(stage==1){
            if(!gate1Open && stageAlive(1)==0){
                gate1Open=true;
                ++gateOpenCount;
                ++eventSerial;
                hp = std::min(maxHp, hp + 2);
                buildStageUnits(2);
                saveSnapshot(2, {0.f, 10.2f});
                stage=2;
                stageEngaged=false;
            }
        } else if(stage==2){
            if(!stageEngaged && pos.y > 9.4f){
                stageEngaged=true;
                engaged=true;
            }
            if(stageEngaged && !bannerCaptured && reinforceWavesLeft > 0){
                reinforceTimer -= dt;
                if(reinforceTimer <= 0.f){
                    reinforceTimer = 9.0f;
                    --reinforceWavesLeft;
                    int living = stageAlive(2);
                    for(int i=0; i<3 && living<24; ++i, ++living){
                        float side = (i%2==0) ? -1.f : 1.f;
                        soldiers.push_back(makeUnit(UnitKind::Infantry, {side*8.4f, 16.5f + i*1.1f}, side<0 ? .5f*pi : -.5f*pi, .8f+i*.3f, 2));
                    }
                    ++eventSerial;
                }
            }
            if(bannerCaptured && pos.y > 25.55f){
                for(auto &s:soldiers) if(s.stageTag<3 && s.hp>0) { s.hp=0; s.fallen=1.f; }
                for(auto &p:projectiles) if(p.stageTag<3) p.active=false;
                hp = std::min(maxHp, hp + 3);
                gate2Open = false;
                stage = 3;
                stageEngaged = true;
                engaged = true;
                bool hasStage3=false;
                for(const auto &s:soldiers) if(s.stageTag==3 && s.hp>0) hasStage3=true;
                if(!hasStage3) buildStageUnits(3);
                saveSnapshot(3, {0.f, 26.6f});
                ++eventSerial;
            }
        } else if(stage==3){
            if(!bossWaveSpawned){
                for(const auto &s:soldiers){
                    if(s.kind==UnitKind::General && s.hp>0 && s.hp <= s.maxHp/2){
                        bossWaveSpawned = true;
                        soldiers.push_back(makeUnit(UnitKind::Infantry, {-3.8f, 39.6f}, pi, .9f, 3));
                        soldiers.push_back(makeUnit(UnitKind::Infantry, {-1.4f, 40.2f}, pi, 1.1f, 3));
                        soldiers.push_back(makeUnit(UnitKind::Infantry, { 1.4f, 40.2f}, pi, 1.3f, 3));
                        soldiers.push_back(makeUnit(UnitKind::Infantry, { 3.8f, 39.6f}, pi, 1.5f, 3));
                        ++eventSerial;
                        break;
                    }
                }
            }
        }
    }

    void step(float dt, Vec input){
        if(!done()) time+=dt;
        shake=std::max(0.f,shake-dt);
        shockwaveTtl=std::max(0.f,shockwaveTtl-dt);
        perfectTimer=std::max(0.f,perfectTimer-dt);
        calloutTtl=std::max(0.f,calloutTtl-dt);
        killCamTtl=std::max(0.f,killCamTtl-dt);
        if(calloutTtl<=0) callout=Callout::None;
        if(comboTimer>0){
            comboTimer=std::max(0.f,comboTimer-dt);
            if(comboTimer<=0) comboHits=0;
        }
        for(auto &v:impacts) v.ttl=std::max(0.f,v.ttl-dt);
        for(auto &b:blasts) b.ttl=std::max(0.f,b.ttl-dt);
        for(auto &pp:popups) if(pp.ttl>0){ pp.ttl=std::max(0.f,pp.ttl-dt); pp.height+=1.1f*dt; }
        if(lockTarget >= 0 && !getLockedEnemy()) lockTarget = -1;

        bool holdingPose = stop>0;
        stop=std::max(0.f,stop-dt);
        bool live = !done();
        hurt=std::max(0.f,hurt-dt);

        float n=input.length();
        if(n>1) input=input*(1.f/n);
        walking = live && move==Move::Idle && n>.1f;
        if(!live) move=Move::Idle;

        if(live && !holdingPose){
            bool ready = (move==Move::Idle);
            if((queued==Key::Musou && musou>=maxMusou && move!=Move::Musou) || (queued==Key::Guard && move!=Move::Musou && move!=Move::Dodge)){
                ready = true;
            } else if(move==Move::Guard){
                ready = (elapsed >= .16f);
            } else if(move!=Move::Idle && move!=Move::Dodge && move!=Move::Musou){
                Swing a=heroSwing(move);
                bool heavyCommit = (move==Move::Sweep || move==Move::Whirl || move==Move::AirSlam);
                bool earlyDodge = (queued==Key::Dodge && hits>0 && !heavyCommit);
                float cancelTail = earlyDodge ? -.015f : (heavyCommit ? .20f : .045f);
                ready = elapsed >= a.prep + a.active + cancelTail;
            }
            if(queued!=Key::None && ready) begin(queued, input);
            buffer -= dt;
            if(buffer<=0) queued=Key::None;

            Vec prevPos = pos;
            if(move==Move::Idle){
                float moveSpeed = heroStyle==HeroStyle::TwinHalberd ? 4.45f : 4.0f;
                pos = pos + input*(moveSpeed*dt);
                if(const Soldier* locked = getLockedEnemy()){
                    yaw = bearing(locked->pos - pos);
                } else if(n>.1f) {
                    yaw = bearing(input);
                }
            } else if(move==Move::Dodge){
                pos = pos + dodgeDir*(8.8f*dt);
                elapsed += dt;
                if(elapsed>.24f) move=Move::Idle;
            } else if(move==Move::Guard){
                elapsed += dt;
                if(n>.1f) yaw += clamp(angle(bearing(input)-yaw), -5.f*dt, 5.f*dt);
                if(elapsed>.42f) move=Move::Idle;
            } else if(move==Move::Musou){
                Swing a=heroSwing(Move::Musou);
                float old=elapsed; elapsed+=dt;
                float rushEnd = a.prep + a.active - musouPhaseLen(heroStyle);
                if(n>.1f && elapsed < rushEnd)
                    yaw += clamp(angle(bearing(input)-yaw), -2.5f*dt, 2.5f*dt);
                if(elapsed >= a.prep && elapsed < rushEnd)
                    pos = pos + forward(yaw)*((heroStyle==HeroStyle::TwinHalberd ? 4.7f : 4.1f)*dt);
                strike(old, elapsed);
                if(hits){ lastHits=hits; bestHits=std::max(bestHits, hits); }
                if(elapsed >= a.prep + a.active + a.recover){ move=Move::Idle; musouPhase=-1; }
            } else {
                Swing a=heroSwing(move);
                float old=elapsed; elapsed+=dt;
                if(n>.1f && elapsed < a.prep*.6f && (move==Move::Light||move==Move::Return||move==Move::Chop))
                    yaw += clamp(angle(bearing(input)-yaw), -4.2f*dt, 4.2f*dt);
                float stepSpeed = surgeActive ? 8.2f : (move==Move::AirSlam ? 3.2f : (move==Move::Chop ? (heroStyle==HeroStyle::TwinHalberd ? 2.3f : 1.55f) : (move==Move::Whirl ? 1.15f : .63f)));
                if(elapsed < a.prep+a.active) pos = pos + forward(yaw)*(stepSpeed*dt);
                strike(old, elapsed);
                if(hits){ lastHits=hits; bestHits=std::max(bestHits, hits); }
                if(elapsed >= a.prep+a.active+a.recover){ move=Move::Idle; surgeActive=false; }
            }
            pos = constrainPos(prevPos, pos, true);
        }

        // Step active projectiles (arrows)
        for(auto &p:projectiles){
            if(!p.active) continue;
            Vec prev = p.pos;
            p.pos = p.pos + p.vel * dt;
            p.ttl -= dt;
            if(p.ttl<=0 || wallBlocked(prev, p.pos)){
                p.active = false;
                continue;
            }
            if(live && (p.pos - pos).length() < .60f){
                p.active = false;
                damageHero(1, .09f, p.pos);
            }
        }

        updateCampaignFlow(dt);

        int threats=0;
        for(const auto &s:soldiers)
            if(s.hp>0 && s.warning>0 && s.kind!=UnitKind::General) ++threats;

        for(size_t idx=0; idx<soldiers.size(); ++idx){
            auto &s = soldiers[idx];
            if(holdingPose && s.struck && s.flash>0) continue;

            Vec prevPos = s.pos;
            s.pos = s.pos + s.velocity*dt;
            s.velocity = s.velocity * std::exp(-5.f*dt);
            s.vz -= 13.f*dt;
            s.height = std::max(0.f, s.height + s.vz*dt);
            if(s.height==0) s.vz=0;
            s.flash = std::max(0.f, s.flash-dt);
            s.stun = std::max(0.f, s.stun-dt);
            s.guardBroken = std::max(0.f, s.guardBroken-dt);
            s.vulnerable = std::max(0.f, s.vulnerable-dt);

            // Knocked-back enemies slamming into an Oil Jar detonate it!
            if(s.velocity.length() > 3.2f){
                for(auto &pr:props){
                    if(pr.intact && pr.kind==PropKind::OilJar && (s.pos - pr.pos).length() < .88f){
                        detonateProp(pr);
                        break;
                    }
                }
            }

            if(s.hp>0 && mode!=GameMode::Drill){
                Vec sep{};
                for(size_t j=0; j<soldiers.size(); ++j){
                    if(j==idx || soldiers[j].hp<=0 || soldiers[j].stageTag!=s.stageTag) continue;
                    Vec diff = s.pos - soldiers[j].pos;
                    float d = diff.length();
                    if(d > .001f && d < .86f) sep = sep + diff * ((.86f - d) / d);
                }
                s.pos = s.pos + sep * (1.8f * dt);
            }
            s.pos = constrainPos(prevPos, s.pos, false, s.stageTag);

            if(s.hp<=0){ s.fallen=std::min(1.f, s.fallen+dt*2.8f); continue; }
            bool activeStage = (mode!=GameMode::Campaign) ? engaged : (s.stageTag==stage && (stage==1 ? engaged : stageEngaged));
            if(!live || !activeStage || s.stun>0) continue;

            Vec delta = pos - s.pos;
            float dist = delta.length();

            if(s.kind==UnitKind::General){
                // Active Phase 2 Charge rush
                if(s.bossMove==BossAttack::Charge && s.attackTimer > 0){
                    s.attackTimer -= dt;
                    s.pos = constrainPos(s.pos, s.pos + forward(s.yaw)*(16.0f*dt), false, s.stageTag);
                    for(auto &pr:props){
                        if(pr.intact && pr.kind==PropKind::OilJar && (s.pos - pr.pos).length() < 1.05f){
                            detonateProp(pr);
                            break;
                        }
                    }
                    if(s.hp<=0 || s.stun>0) continue;
                    if(!s.dashHitHero && (pos - s.pos).length() < 1.25f && !wallBlocked(s.pos, pos)){
                        s.dashHitHero = true;
                        damageHero(2, .16f, s.pos);
                    }
                    if(s.attackTimer <= 0){
                        s.bossMove = BossAttack::None;
                        s.vulnerable = 1.25f;
                        s.wait = 1.65f;
                    }
                    continue;
                }
                if(s.warning > 0){
                    s.warning -= dt;
                    if(s.bossMove==BossAttack::Slam && s.warning < .22f)
                        s.pos = constrainPos(s.pos, s.pos + forward(s.yaw)*(2.4f*dt), false, s.stageTag);
                    if(s.warning <= 0){
                        if(s.bossMove==BossAttack::Charge){
                            s.attackTimer = .32f;
                            s.dashHitHero = false;
                            ++swingSerial;
                            continue;
                        }
                        s.attackTimer = .16f;
                        bool hitHero = false;
                        if(s.bossMove==BossAttack::Slam){
                            float rel = std::abs(angle(bearing(delta) - s.yaw));
                            hitHero = (dist < 3.45f && rel < .70f);
                            s.vulnerable = 1.15f;
                            s.wait = 1.55f;
                        } else {
                            float rel = std::abs(angle(bearing(delta) - s.yaw));
                            hitHero = (dist < 3.60f && rel < 2.25f);
                            s.vulnerable = .90f;
                            s.wait = 1.45f;
                        }
                        if(hitHero && !wallBlocked(s.pos, pos)){
                            damageHero(2, .15f, s.pos);
                        }
                        s.bossMove = BossAttack::None;
                    }
                    continue;
                }
                s.attackTimer = std::max(0.f, s.attackTimer - dt);
                if(s.vulnerable > 0) continue;
                s.yaw += clamp(angle(bearing(delta)-s.yaw), -2.8f*dt, 2.8f*dt);
                s.wait -= dt;
                bool enraged = (s.hp <= s.maxHp * 3 / 5);
                if(s.wait <= 0 && enraged && dist > 3.1f && dist < 8.2f && !wallBlocked(s.pos, pos)){
                    s.yaw = bearing(delta);
                    s.bossMove = BossAttack::Charge;
                    s.warning = .86f;
                    continue;
                }
                if(dist > 2.15f) s.pos = constrainPos(s.pos, s.pos + unitVec(delta)*((enraged ? 1.75f : 1.55f)*dt), false, s.stageTag);
                if(s.wait <= 0 && dist < 3.35f){
                    float rel = std::abs(angle(bearing(delta)-s.yaw));
                    if(dist < 2.55f && (rel > .55f || int(time*10)%2==0)){
                        s.bossMove = BossAttack::Sweep;
                        s.warning = .86f;
                    } else {
                        s.bossMove = BossAttack::Slam;
                        s.warning = .78f;
                    }
                }
                continue;
            }

            if(s.kind==UnitKind::Archer){
                if(s.warning > 0){
                    if(s.warning > .36f)
                        s.yaw += clamp(angle(bearing(delta)-s.yaw), -3.2f*dt, 3.2f*dt);
                    s.warning -= dt;
                    if(s.warning <= 0){
                        s.wait = 2.45f;
                        if(!wallBlocked(s.pos, pos)){
                            Vec dir = forward(s.yaw);
                            projectiles[projSlot++%projectiles.size()] = {s.pos + dir*.55f, dir*11.5f, s.yaw, 1.55f, s.stageTag, true};
                            ++swingSerial;
                        }
                    }
                    continue;
                }
                s.yaw += clamp(angle(bearing(delta)-s.yaw), -3.0f*dt, 3.0f*dt);
                s.wait -= dt;
                if(dist < 4.2f)
                    s.pos = constrainPos(s.pos, s.pos - unitVec(delta)*(.85f*dt), false, s.stageTag);
                else if(dist > 8.6f || wallBlocked(s.pos, pos))
                    s.pos = constrainPos(s.pos, s.pos + unitVec(delta)*(.95f*dt), false, s.stageTag);
                if(s.wait <= 0 && threats < maxActiveAttackers && dist < 10.5f && !wallBlocked(s.pos, pos)){
                    s.warning = .92f;
                    ++threats;
                }
                continue;
            }

            if(s.warning > 0){
                if(dist > 3.2f){ s.warning = 0; continue; }
                s.warning -= dt;
                if(s.warning <= 0){
                    s.wait = (s.kind==UnitKind::Captain) ? 1.45f : 1.8f;
                    float hitRange = (s.kind==UnitKind::Captain) ? 2.05f : 1.70f;
                    if(dist < hitRange && !wallBlocked(s.pos, pos)){
                        damageHero(1, .10f, s.pos);
                    }
                }
                continue;
            }

            s.yaw += clamp(angle(bearing(delta)-s.yaw), -2.5f*dt, 2.5f*dt);
            s.wait -= dt;
            float speed = (s.kind==UnitKind::Captain) ? 1.28f : (s.shield ? .78f : 1.08f);
            float engageDist = (s.kind==UnitKind::Captain) ? 1.50f : 1.25f;
            bool canClaimToken = (s.wait <= 0 && threats < maxActiveAttackers);

            if(mode!=GameMode::Drill && threats >= maxActiveAttackers && dist < 2.25f){
                float orbitDir = (idx%2==0) ? 1.f : -1.f;
                Vec tang{-delta.y/std::max(.1f,dist)*orbitDir, delta.x/std::max(.1f,dist)*orbitDir};
                Vec stepVec = tang * (.65f*dt);
                if(dist < 1.85f) stepVec = stepVec - unitVec(delta)*(.55f*dt);
                s.pos = constrainPos(s.pos, s.pos + stepVec, false, s.stageTag);
            } else if(dist > engageDist){
                s.pos = constrainPos(s.pos, s.pos + unitVec(delta)*(dt*speed), false, s.stageTag);
            } else if(canClaimToken){
                s.warning = (s.kind==UnitKind::Captain) ? .68f : .62f;
                ++threats;
            }
        }
    }
};
}

