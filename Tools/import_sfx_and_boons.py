import os
import unreal


ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET = unreal.EditorAssetLibrary

GENERATED_SFX_DIR = "E:/workspace/code/wushuang/Tools/GeneratedSFX"
AUDIO_DEST_PATH = "/Game/Poying/Audio"
BOON_DEST_PATH = "/Game/Poying/DataAssets/Boons"
BP_HERO_PATH = "/Game/Poying/Blueprints/BP_PoyingHero"
BP_DIRECTOR_PATH = "/Game/Poying/Blueprints/BP_StageDirector"

SFX_ASSETS = [
    ("SFX_BladeSwing", "SFX_BladeSwing.wav", "blade_swing_sound", False),
    ("SFX_FleshHit", "SFX_FleshHit.wav", "light_hit_sound", False),
    ("SFX_HeavyHit", "SFX_HeavyHit.wav", "heavy_hit_sound", False),
    ("SFX_ShieldClang", "SFX_ShieldClang.wav", "shield_clang_sound", False),
    ("SFX_GuardBreak", "SFX_GuardBreak.wav", "guard_break_sound", False),
    ("SFX_ParryRing", "SFX_ParryRing.wav", "parry_ring_sound", False),
    ("SFX_OilExplosion", "SFX_OilExplosion.wav", "oil_explosion_sound", False),
    ("SFX_MusouRoar", "SFX_MusouRoar.wav", "musou_roar_sound", False),
    ("BGM_WarDrums", "BGM_WarDrums.wav", "battle_bgm_sound", True),
]

BOON_SPECS = [
    {
        "asset_name": "DA_Boon_GaleBlade",
        "tag": "Boon.GaleBladeWave",
        "title": "疾风刀气",
        "description": "横扫与旋扫攻速 +12%，重击威力 +15%",
        "max_stacks": 1,
        "attack_speed_bonus": 0.12,
        "musou_gain_bonus": 0.0,
        "heavy_damage_bonus": 0.15,
    },
    {
        "asset_name": "DA_Boon_ThunderDodge",
        "tag": "Boon.ThunderJustDodge",
        "title": "雷霆看破",
        "description": "触发看破瞬闪时无双获取 +25%",
        "max_stacks": 1,
        "attack_speed_bonus": 0.0,
        "musou_gain_bonus": 0.25,
        "heavy_damage_bonus": 0.0,
    },
    {
        "asset_name": "DA_Boon_IronParry",
        "tag": "Boon.IronParryShock",
        "title": "铁壁反震",
        "description": "弹反震晕范围大幅扩大，无双获取 +15%",
        "max_stacks": 1,
        "attack_speed_bonus": 0.0,
        "musou_gain_bonus": 0.15,
        "heavy_damage_bonus": 0.0,
    },
    {
        "asset_name": "DA_Boon_ChainFire",
        "tag": "Boon.ChainFireOil",
        "title": "连环火计",
        "description": "重击与火油破阵伤害 +25%",
        "max_stacks": 1,
        "attack_speed_bonus": 0.0,
        "musou_gain_bonus": 0.0,
        "heavy_damage_bonus": 0.25,
    },
    {
        "asset_name": "DA_Boon_Bloodlust",
        "tag": "Boon.BloodlustCombo",
        "title": "嗜血连斩",
        "description": "攻速 +15%，无双积攒速度 +20%",
        "max_stacks": 1,
        "attack_speed_bonus": 0.15,
        "musou_gain_bonus": 0.20,
        "heavy_damage_bonus": 0.0,
    },
    {
        "asset_name": "DA_Boon_HeavyCrusher",
        "tag": "Boon.HeavyGuardCrusher",
        "title": "破军重势",
        "description": "所有重击与挑斩伤害 +30%",
        "max_stacks": 1,
        "attack_speed_bonus": 0.0,
        "musou_gain_bonus": 0.0,
        "heavy_damage_bonus": 0.30,
    },
]


def ensure_dir(path: str):
    if not EDITOR_ASSET.does_directory_exist(path):
        EDITOR_ASSET.make_directory(path)


def create_data_asset(asset_name: str, package_path: str, data_asset_class):
    ensure_dir(package_path)
    full_path = f"{package_path}/{asset_name}"
    if EDITOR_ASSET.does_asset_exist(full_path):
        return EDITOR_ASSET.load_asset(full_path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", data_asset_class)
    return ASSET_TOOLS.create_asset(asset_name, package_path, data_asset_class, factory)


def import_combat_sfx():
    ensure_dir(AUDIO_DEST_PATH)
    tasks = []
    for asset_name, filename, _prop_name, _is_looping in SFX_ASSETS:
        wav_path = os.path.join(GENERATED_SFX_DIR, filename).replace("\\", "/")
        if not os.path.isfile(wav_path):
            raise RuntimeError(f"Missing source WAV file: {wav_path}")

        task = unreal.AssetImportTask()
        task.filename = wav_path
        task.destination_path = AUDIO_DEST_PATH
        task.destination_name = asset_name
        task.replace_existing = True
        task.automated = True
        task.save = True
        tasks.append(task)

    ASSET_TOOLS.import_asset_tasks(tasks)

    imported = {}
    for asset_name, _filename, prop_name, is_looping in SFX_ASSETS:
        asset_path = f"{AUDIO_DEST_PATH}/{asset_name}"
        sound_wave = EDITOR_ASSET.load_asset(asset_path)
        if sound_wave is None:
            raise RuntimeError(f"Failed to load imported SoundWave: {asset_path}")
        if is_looping:
            sound_wave.set_editor_property("looping", True)
        EDITOR_ASSET.save_loaded_asset(sound_wave)
        imported[prop_name] = sound_wave
        unreal.log(
            f"[import_sfx_and_boons] Imported SoundWave: {asset_path} -> {prop_name} (looping={is_looping})"
        )

    return imported


def create_boon_data_assets():
    ensure_dir(BOON_DEST_PATH)
    boon_assets = []
    for spec in BOON_SPECS:
        da = create_data_asset(spec["asset_name"], BOON_DEST_PATH, unreal.PoyingBoonDataAsset)
        if da is None:
            raise RuntimeError(f"Failed to create Boon DataAsset: {spec['asset_name']}")

        da.set_editor_property("title", unreal.Text(spec["title"]))
        da.set_editor_property("description", unreal.Text(spec["description"]))
        da.set_editor_property("max_stacks", spec["max_stacks"])
        da.set_editor_property("attack_speed_bonus", spec["attack_speed_bonus"])
        da.set_editor_property("musou_gain_bonus", spec["musou_gain_bonus"])
        da.set_editor_property("heavy_damage_bonus", spec["heavy_damage_bonus"])

        try:
            tag = unreal.GameplayTag()
            tag.import_text(f'(TagName="{spec["tag"]}")')
            da.set_editor_property("boon_tag", tag)
        except Exception as exc:
            unreal.log_warning(
                f"[import_sfx_and_boons] Could not set boon_tag '{spec['tag']}' on {spec['asset_name']}: {exc}"
            )

        EDITOR_ASSET.save_loaded_asset(da)
        boon_assets.append(da)
        unreal.log(f"[import_sfx_and_boons] Saved Boon DataAsset: {BOON_DEST_PATH}/{spec['asset_name']}")

    return boon_assets


def wire_hero_audio(imported_sfx):
    bp_hero = EDITOR_ASSET.load_asset(BP_HERO_PATH)
    if bp_hero is None:
        raise RuntimeError(f"Required Blueprint not found: {BP_HERO_PATH}")

    hero_cdo = unreal.get_default_object(bp_hero.generated_class())
    audio_comp = hero_cdo.get_editor_property("audio_component")
    if audio_comp is None:
        raise RuntimeError("BP_PoyingHero CDO has no valid 'audio_component'")

    for prop_name, sound_wave in imported_sfx.items():
        audio_comp.set_editor_property(prop_name, sound_wave)
        unreal.log(f"[import_sfx_and_boons] Wired BP_PoyingHero.audio_component.{prop_name}")

    unreal.BlueprintEditorLibrary.compile_blueprint(bp_hero)
    EDITOR_ASSET.save_loaded_asset(bp_hero)
    unreal.log(f"[import_sfx_and_boons] Compiled and saved {BP_HERO_PATH}")


def wire_stage_director_boons(boon_assets):
    bp_director = EDITOR_ASSET.load_asset(BP_DIRECTOR_PATH)
    if bp_director is None:
        raise RuntimeError(f"Required Blueprint not found: {BP_DIRECTOR_PATH}")

    dir_cdo = unreal.get_default_object(bp_director.generated_class())
    dir_cdo.set_editor_property("boon_pool", boon_assets)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_director)
    EDITOR_ASSET.save_loaded_asset(bp_director)
    unreal.log(
        f"[import_sfx_and_boons] Wired {len(boon_assets)} boons into {BP_DIRECTOR_PATH}.boon_pool and saved"
    )


def main():
    imported_sfx = import_combat_sfx()
    boon_assets = create_boon_data_assets()
    wire_hero_audio(imported_sfx)
    wire_stage_director_boons(boon_assets)
    unreal.log("[import_sfx_and_boons] All 8 combat SFX, BGM_WarDrums (looping), and 6 Boon DataAssets imported and wired successfully.")


if __name__ == "__main__":
    main()
