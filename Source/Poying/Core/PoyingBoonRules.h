#pragma once
#include <cstdint>
#include <vector>

namespace camp {

enum class BoonId : uint8_t {
    None = 0,
    GaleBladeWave,     // 疾风刀气：横扫/旋扫附加穿透刀波
    ThunderJustDodge,  // 雷霆看破：看破瞬闪原地落雷震晕
    IronParryShock,    // 铁壁反震：弹反震晕范围扩大并破甲
    ChainFireOil,      // 连环火计：火油灼烧击败敌兵引发二次爆燃
    BloodlustCombo,    // 嗜血连斩：25 连击以上提升攻速与无双获取
    HeavyGuardCrusher  // 破军重势：重击伤害与破盾硬直提升
};

struct BoonModifiers {
    float attackSpeedScale = 1.f;
    float musouGainScale = 1.f;
    float heavyDamageScale = 1.f;
    float parryRadiusBonus = 0.f;
    bool enableSweepBladeWave = false;
    bool enableThunderDodge = false;
    bool enableChainFire = false;
};

inline BoonModifiers aggregateBoons(const std::vector<BoonId>& boons, int currentCombo = 0) {
    BoonModifiers m{};
    for (BoonId id : boons) {
        switch (id) {
        case BoonId::GaleBladeWave:
            m.enableSweepBladeWave = true;
            break;
        case BoonId::ThunderJustDodge:
            m.enableThunderDodge = true;
            break;
        case BoonId::IronParryShock:
            m.parryRadiusBonus += 1.2f;
            break;
        case BoonId::ChainFireOil:
            m.enableChainFire = true;
            break;
        case BoonId::BloodlustCombo:
            if (currentCombo >= 25) {
                m.attackSpeedScale += .15f;
                m.musouGainScale += .15f;
            }
            break;
        case BoonId::HeavyGuardCrusher:
            m.heavyDamageScale += .20f;
            break;
        default:
            break;
        }
    }
    return m;
}

} // namespace camp
