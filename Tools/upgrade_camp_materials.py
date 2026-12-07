import unreal


ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET = unreal.EditorAssetLibrary

MAT_DIR = "/Game/Poying/Materials"
CH1_MAP_PATH = "/Game/Poying/Maps/L_Ch1_Poying"
DRILL_MAP_PATH = "/Game/Poying/Maps/L_DrillArena"
BP_DIRECTOR_PATH = "/Game/Poying/Blueprints/BP_DrillArenaDirector"
BP_GENERAL_PATH = "/Game/Poying/Blueprints/BP_Enemy_General"


def ensure_dir(path: str):
    if not EDITOR_ASSET.does_directory_exist(path):
        EDITOR_ASSET.make_directory(path)


def _clamp01(value: float) -> float:
    return max(0.0, min(1.0, value))


def _scale_rgb(rgb, factor: float):
    return (
        _clamp01(rgb[0] * factor),
        _clamp01(rgb[1] * factor),
        _clamp01(rgb[2] * factor),
    )


def create_procedural_material(
    name: str,
    base_rgb,
    roughness: float,
    noise_scale: float = 0.01,
    noise_levels: int = 4,
    variation: float = 0.14,
    specular: float = 0.28,
    dark_rgb=None,
    light_rgb=None,
    roughness_range=None,
):
    ensure_dir(MAT_DIR)
    full_path = f"{MAT_DIR}/{name}"

    if EDITOR_ASSET.does_asset_exist(full_path):
        mat = EDITOR_ASSET.load_asset(full_path)
    else:
        factory = unreal.MaterialFactoryNew()
        mat = ASSET_TOOLS.create_asset(name, MAT_DIR, unreal.Material, factory)

    if mat is None:
        raise RuntimeError(f"Failed to create or load material: {full_path}")

    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)

    # BaseColor: world-space procedural noise variation between dark_rgb and light_rgb
    noise_expr = None
    noise_connected = False
    try:
        resolved_dark = dark_rgb if dark_rgb is not None else _scale_rgb(base_rgb, 1.0 - variation)
        resolved_light = light_rgb if light_rgb is not None else _scale_rgb(base_rgb, 1.0 + variation)

        color_a = mel.create_material_expression(
            mat, unreal.MaterialExpressionConstant3Vector, -600, -260
        )
        color_a.set_editor_property(
            "constant", unreal.LinearColor(resolved_dark[0], resolved_dark[1], resolved_dark[2], 1.0)
        )

        color_b = mel.create_material_expression(
            mat, unreal.MaterialExpressionConstant3Vector, -600, -100
        )
        color_b.set_editor_property(
            "constant", unreal.LinearColor(resolved_light[0], resolved_light[1], resolved_light[2], 1.0)
        )

        noise_expr = mel.create_material_expression(
            mat, unreal.MaterialExpressionNoise, -640, 80
        )
        noise_expr.set_editor_property("scale", noise_scale)
        noise_expr.set_editor_property("levels", noise_levels)
        noise_expr.set_editor_property("output_min", 0.0)
        noise_expr.set_editor_property("output_max", 1.0)

        lerp_expr = mel.create_material_expression(
            mat, unreal.MaterialExpressionLinearInterpolate, -280, -140
        )
        mel.connect_material_expressions(color_a, "", lerp_expr, "A")
        mel.connect_material_expressions(color_b, "", lerp_expr, "B")
        mel.connect_material_expressions(noise_expr, "", lerp_expr, "Alpha")
        mel.connect_material_property(lerp_expr, "", unreal.MaterialProperty.MP_BASE_COLOR)
        noise_connected = True
    except Exception as exc:
        unreal.log_warning(
            f"[upgrade_camp_materials] Procedural noise fallback for {name}: {exc}"
        )

    if not noise_connected:
        color_expr = mel.create_material_expression(
            mat, unreal.MaterialExpressionConstant3Vector, -300, -140
        )
        color_expr.set_editor_property(
            "constant", unreal.LinearColor(base_rgb[0], base_rgb[1], base_rgb[2], 1.0)
        )
        mel.connect_material_property(color_expr, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Roughness: optional noise-driven roughness variation (e.g. damp trampled mud vs dry dust)
    rough_varied = False
    if roughness_range is not None and noise_expr is not None:
        try:
            rough_min_expr = mel.create_material_expression(
                mat, unreal.MaterialExpressionConstant, -520, 140
            )
            rough_min_expr.set_editor_property("r", roughness_range[0])

            rough_max_expr = mel.create_material_expression(
                mat, unreal.MaterialExpressionConstant, -520, 220
            )
            rough_max_expr.set_editor_property("r", roughness_range[1])

            rough_lerp = mel.create_material_expression(
                mat, unreal.MaterialExpressionLinearInterpolate, -280, 160
            )
            mel.connect_material_expressions(rough_min_expr, "", rough_lerp, "A")
            mel.connect_material_expressions(rough_max_expr, "", rough_lerp, "B")
            mel.connect_material_expressions(noise_expr, "", rough_lerp, "Alpha")
            mel.connect_material_property(rough_lerp, "", unreal.MaterialProperty.MP_ROUGHNESS)
            rough_varied = True
        except Exception as exc:
            unreal.log_warning(
                f"[upgrade_camp_materials] Roughness variation fallback for {name}: {exc}"
            )

    if not rough_varied:
        rough_expr = mel.create_material_expression(
            mat, unreal.MaterialExpressionConstant, -300, 140
        )
        rough_expr.set_editor_property("r", roughness)
        mel.connect_material_property(rough_expr, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # Specular (matte natural response under bright directional sunlight)
    try:
        spec_expr = mel.create_material_expression(
            mat, unreal.MaterialExpressionConstant, -300, 280
        )
        spec_expr.set_editor_property("r", specular)
        mel.connect_material_property(spec_expr, "", unreal.MaterialProperty.MP_SPECULAR)
    except Exception as exc:
        unreal.log_warning(f"[upgrade_camp_materials] Specular skipped for {name}: {exc}")

    mel.recompile_material(mat)
    EDITOR_ASSET.save_loaded_asset(mat)
    unreal.log(
        f"[upgrade_camp_materials] Built material {full_path} "
        f"(rgb={base_rgb}, dark={dark_rgb}, light={light_rgb}, "
        f"roughness={roughness_range or roughness}, noise={noise_connected})"
    )
    return mat


def build_camp_materials():
    specs = [
        {
            # Weathered dark-ochre & trampled charcoal-mud blended with stone-dust patches
            "name": "M_Camp_Earth",
            "base_rgb": (0.20, 0.16, 0.1275),
            "dark_rgb": (0.15, 0.11, 0.085),
            "light_rgb": (0.25, 0.21, 0.17),
            "roughness": 0.82,
            "roughness_range": (0.68, 0.92),
            "noise_scale": 0.006,
            "noise_levels": 5,
            "variation": 0.18,
            "specular": 0.30,
        },
        {
            # Weathered dark cedar / charred palisade timber
            "name": "M_Camp_Timber",
            "base_rgb": (0.18, 0.115, 0.0725),
            "dark_rgb": (0.14, 0.09, 0.055),
            "light_rgb": (0.22, 0.14, 0.09),
            "roughness": 0.84,
            "roughness_range": (0.76, 0.90),
            "noise_scale": 0.015,
            "noise_levels": 4,
            "variation": 0.16,
            "specular": 0.28,
        },
        {
            # Cool weathered dark fortress granite for warm-vs-cool contrast
            "name": "M_Camp_Stone",
            "base_rgb": (0.24, 0.235, 0.235),
            "dark_rgb": (0.18, 0.18, 0.19),
            "light_rgb": (0.30, 0.29, 0.28),
            "roughness": 0.84,
            "roughness_range": (0.74, 0.90),
            "noise_scale": 0.012,
            "noise_levels": 4,
            "variation": 0.16,
            "specular": 0.32,
        },
        {
            "name": "M_Camp_BannerRed",
            "base_rgb": (0.62, 0.06, 0.05),
            "roughness": 0.65,
            "noise_scale": 0.020,
            "noise_levels": 2,
            "variation": 0.10,
            "specular": 0.42,
        },
        {
            "name": "M_Camp_TentCanvas",
            "base_rgb": (0.48, 0.42, 0.31),
            "roughness": 0.90,
            "noise_scale": 0.014,
            "noise_levels": 3,
            "variation": 0.10,
            "specular": 0.25,
        },
    ]
    materials = {}
    for spec in specs:
        materials[spec["name"]] = create_procedural_material(**spec)
    return materials


def resolve_ch1_material(actor_label: str, materials: dict):
    """Map L_Ch1_Poying StaticMeshActor labels to procedural camp materials.

    Ordered so specific structural suffixes (Plinth/Dais/Pillar/Ridge/Pole) take
    precedence over broader prefixes (Banner/Tent).
    """
    low = actor_label.lower()
    if "floor" in low:
        return "M_Camp_Earth", materials["M_Camp_Earth"]
    if any(tok in low for tok in ("plinth", "pier", "lintel", "dais")):
        return "M_Camp_Stone", materials["M_Camp_Stone"]
    if any(tok in low for tok in ("wall", "palisade", "pillar", "ridge", "pole")):
        return "M_Camp_Timber", materials["M_Camp_Timber"]
    if any(tok in low for tok in ("flag", "banner")):
        return "M_Camp_BannerRed", materials["M_Camp_BannerRed"]
    if any(tok in low for tok in ("tent", "canopy")):
        return "M_Camp_TentCanvas", materials["M_Camp_TentCanvas"]
    return None, None


def upgrade_ch1_poying_map(materials: dict):
    if not EDITOR_ASSET.does_asset_exist(CH1_MAP_PATH):
        unreal.log_warning(f"[upgrade_camp_materials] Map not found: {CH1_MAP_PATH}")
        return

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_sub.load_level(CH1_MAP_PATH):
        raise RuntimeError(f"Failed to load level: {CH1_MAP_PATH}")

    updated = 0
    counts = {}
    for actor in actor_sub.get_all_level_actors():
        if not isinstance(actor, unreal.StaticMeshActor):
            continue
        label = actor.get_actor_label()
        mat_name, mat = resolve_ch1_material(label, materials)
        if mat is None:
            continue
        smc = actor.static_mesh_component
        if smc is None:
            continue
        actor.modify()
        smc.set_material(0, mat)
        updated += 1
        counts[mat_name] = counts.get(mat_name, 0) + 1

    level_sub.save_current_level()
    unreal.log(
        f"[upgrade_camp_materials] Saved {CH1_MAP_PATH}: updated {updated} StaticMeshActors ({counts})"
    )


def upgrade_drill_arena_map(materials: dict):
    if not EDITOR_ASSET.does_asset_exist(DRILL_MAP_PATH):
        unreal.log_warning(f"[upgrade_camp_materials] Map not found: {DRILL_MAP_PATH}")
        return

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_sub.load_level(DRILL_MAP_PATH):
        raise RuntimeError(f"Failed to load level: {DRILL_MAP_PATH}")

    updated = 0
    for actor in actor_sub.get_all_level_actors():
        if not isinstance(actor, unreal.StaticMeshActor):
            continue
        label = actor.get_actor_label()
        if label == "ArenaFloor" or "floor" in label.lower():
            smc = actor.static_mesh_component
            if smc is not None:
                actor.modify()
                smc.set_material(0, materials["M_Camp_Earth"])
                updated += 1

    level_sub.save_current_level()
    unreal.log(
        f"[upgrade_camp_materials] Saved {DRILL_MAP_PATH}: updated {updated} floor StaticMeshActor(s) -> M_Camp_Earth"
    )


def wire_general_on_drill_director():
    if not EDITOR_ASSET.does_asset_exist(BP_DIRECTOR_PATH):
        unreal.log_warning(
            f"[upgrade_camp_materials] Blueprint not found: {BP_DIRECTOR_PATH}"
        )
        return
    if not EDITOR_ASSET.does_asset_exist(BP_GENERAL_PATH):
        unreal.log_warning(
            f"[upgrade_camp_materials] Blueprint not found (skipping general_class wire): {BP_GENERAL_PATH}"
        )
        return

    bp_director = EDITOR_ASSET.load_asset(BP_DIRECTOR_PATH)
    bp_general = EDITOR_ASSET.load_asset(BP_GENERAL_PATH)
    if bp_director is None or bp_general is None:
        unreal.log_warning(
            "[upgrade_camp_materials] Failed to load BP_DrillArenaDirector or BP_Enemy_General"
        )
        return

    dir_cdo = unreal.get_default_object(bp_director.generated_class())
    dir_cdo.set_editor_property("general_class", bp_general.generated_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_director)
    EDITOR_ASSET.save_loaded_asset(bp_director)
    unreal.log(
        "[upgrade_camp_materials] Wired BP_Enemy_General -> BP_DrillArenaDirector.general_class and saved."
    )


def main():
    materials = build_camp_materials()
    upgrade_ch1_poying_map(materials)
    upgrade_drill_arena_map(materials)
    wire_general_on_drill_director()
    unreal.log("[upgrade_camp_materials] Camp material upgrade complete!")


if __name__ == "__main__":
    main()
