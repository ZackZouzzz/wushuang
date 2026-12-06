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

    # BaseColor: subtle world-space procedural noise variation around base_rgb
    noise_connected = False
    try:
        dark_rgb = _scale_rgb(base_rgb, 1.0 - variation)
        light_rgb = _scale_rgb(base_rgb, 1.0 + variation)

        color_a = mel.create_material_expression(
            mat, unreal.MaterialExpressionConstant3Vector, -600, -260
        )
        color_a.set_editor_property(
            "constant", unreal.LinearColor(dark_rgb[0], dark_rgb[1], dark_rgb[2], 1.0)
        )

        color_b = mel.create_material_expression(
            mat, unreal.MaterialExpressionConstant3Vector, -600, -100
        )
        color_b.set_editor_property(
            "constant", unreal.LinearColor(light_rgb[0], light_rgb[1], light_rgb[2], 1.0)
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

    # Roughness
    rough_expr = mel.create_material_expression(
        mat, unreal.MaterialExpressionConstant, -300, 140
    )
    rough_expr.set_editor_property("r", roughness)
    mel.connect_material_property(rough_expr, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # Specular (matte natural response under bright directional sunlight)
    try:
        spec_expr = mel.create_material_expression(
            mat, unreal.MaterialExpressionConstant, -300, 240
        )
        spec_expr.set_editor_property("r", specular)
        mel.connect_material_property(spec_expr, "", unreal.MaterialProperty.MP_SPECULAR)
    except Exception as exc:
        unreal.log_warning(f"[upgrade_camp_materials] Specular skipped for {name}: {exc}")

    mel.recompile_material(mat)
    EDITOR_ASSET.save_loaded_asset(mat)
    unreal.log(
        f"[upgrade_camp_materials] Built material {full_path} "
        f"(rgb={base_rgb}, roughness={roughness}, noise={noise_connected})"
    )
    return mat


def build_camp_materials():
    specs = [
        # (name, base_rgb, roughness, noise_scale, noise_levels, variation, specular)
        ("M_Camp_Earth", (0.34, 0.27, 0.19), 0.92, 0.008, 4, 0.15, 0.22),
        ("M_Camp_Timber", (0.18, 0.11, 0.06), 0.85, 0.015, 3, 0.14, 0.28),
        ("M_Camp_Stone", (0.28, 0.26, 0.24), 0.88, 0.012, 4, 0.14, 0.28),
        ("M_Camp_BannerRed", (0.62, 0.06, 0.05), 0.65, 0.020, 2, 0.10, 0.42),
        ("M_Camp_TentCanvas", (0.48, 0.42, 0.31), 0.90, 0.014, 3, 0.10, 0.25),
    ]
    materials = {}
    for name, rgb, roughness, noise_scale, noise_levels, variation, specular in specs:
        materials[name] = create_procedural_material(
            name=name,
            base_rgb=rgb,
            roughness=roughness,
            noise_scale=noise_scale,
            noise_levels=noise_levels,
            variation=variation,
            specular=specular,
        )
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
