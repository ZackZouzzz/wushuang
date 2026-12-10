"""Import Meshy+Mixamo rigged & animated Crimson Dragon Warlord FBX + PBR textures
into /Game/Poying/Characters/Warlord/, build M_Warlord_PBR, and wire SkeletalMesh +
AnimSequences onto /Game/Poying/Blueprints/BP_PoyingHero (UE 5.8).
"""

import os
import unreal


SOURCE_DIR = (
    "E:/workspace/code/wushuang/Tools/IncomingAssets/Hero/"
    "Meshy_AI_Crimson_Dragon_Warlord_20261206_animated_mixamo_All_animation"
)
BASE_FILE_STEM = (
    "Meshy_AI_Crimson_Dragon_Warlord_20261206_animated_mixamo_All_animation"
)

FBX_SOURCE_PATH = f"{SOURCE_DIR}/{BASE_FILE_STEM}.fbx"
TEXTURE_SPECS = (
    {
        "key": "base_color",
        "filename": f"{SOURCE_DIR}/{BASE_FILE_STEM}.png",
        "asset_name": "T_Warlord_BaseColor",
        "srgb": True,
        "compression": None,
    },
    {
        "key": "metallic",
        "filename": f"{SOURCE_DIR}/{BASE_FILE_STEM}_metallic.png",
        "asset_name": "T_Warlord_Metallic",
        "srgb": False,
        "compression": None,
    },
    {
        "key": "normal",
        "filename": f"{SOURCE_DIR}/{BASE_FILE_STEM}_normal.png",
        "asset_name": "T_Warlord_Normal",
        "srgb": False,
        "compression": unreal.TextureCompressionSettings.TC_NORMALMAP,
    },
    {
        "key": "roughness",
        "filename": f"{SOURCE_DIR}/{BASE_FILE_STEM}_roughness.png",
        "asset_name": "T_Warlord_Roughness",
        "srgb": False,
        "compression": None,
    },
)

DEST_ROOT_PATH = "/Game/Poying/Characters/WarlordV2"
DEST_TEXTURES_PATH = f"{DEST_ROOT_PATH}/Textures"
PBR_MATERIAL_NAME = "M_Warlord_PBR"
PBR_MATERIAL_PATH = f"{DEST_ROOT_PATH}/{PBR_MATERIAL_NAME}"
BP_HERO_PATH = "/Game/Poying/Blueprints/BP_PoyingHero"

TARGET_HEIGHT_CM = 180.0
MIN_SCALE = 0.01
MAX_SCALE = 500.0
CAPSULE_HALF_HEIGHT_CM = 88.0

LEGACY_STATIC_MESH_PROPS = (
    "body_visual_mesh",
    "head_visual_mesh",
    "shoulders_visual_mesh",
    "helmet_crest_mesh",
)

ANIM_SLOT_KEYWORDS = (
    ("idle_anim", ("idle_11", "idle", "stand")),
    ("walk_anim", ("walking", "walk_forward", "walk")),
    ("run_anim", ("running", "run", "sprint")),
    ("light_attack_anim", ("double_combo", "combo_attack", "slash", "attack")),
    ("light_attack_anim2", ("triple_combo", "double_combo", "slash")),
    ("light_attack_anim3", ("01a24baf", "double_combo", "triple_combo")),
    ("jump_attack_anim", ("01a24ba2", "01a24bad", "jump", "air")),
    ("guard_break_anim", ("01a24baf", "01a24bad", "guard_break", "cleave")),
    ("heavy_attack_anim", ("01a24baf", "triple_combo", "heavy")),
    ("dodge_anim", ("roll_dodge", "dodge", "roll", "dash", "evade")),
    ("musou_anim", ("__1", "standard_forward_charge", "head_down_charge", "musou", "ult")),
    ("hit_react_anim", ("hit_reaction", "hit", "react", "impact")),
    ("death_anim", ("electrocuted_fall", "fall", "death", "die", "dying")),
)


def log_info(msg: str) -> None:
    unreal.log(f"[ImportAnimatedWarlord] {msg}")


def log_warn(msg: str) -> None:
    unreal.log_warning(f"[ImportAnimatedWarlord] {msg}")


def safe_set_property(obj, prop_name: str, value) -> bool:
    try:
        obj.set_editor_property(prop_name, value)
        return True
    except Exception as exc:
        log_warn(f"Could not set property '{prop_name}' on {obj}: {exc}")
        return False


def ensure_directory(package_path: str) -> None:
    if not unreal.EditorAssetLibrary.does_directory_exist(package_path):
        unreal.EditorAssetLibrary.make_directory(package_path)


def import_warlord_fbx() -> list:
    if not os.path.isfile(FBX_SOURCE_PATH):
        raise RuntimeError(f"Missing FBX source file: {FBX_SOURCE_PATH}")

    if unreal.EditorAssetLibrary.does_directory_exist(DEST_ROOT_PATH):
        unreal.EditorAssetLibrary.delete_directory(DEST_ROOT_PATH)
    ensure_directory(DEST_ROOT_PATH)

    options = unreal.FbxImportUI()
    safe_set_property(options, "import_mesh", True)
    safe_set_property(options, "import_as_skeletal", True)
    safe_set_property(options, "import_animations", True)
    safe_set_property(options, "import_materials", True)
    safe_set_property(options, "import_textures", False)
    safe_set_property(options, "automated_import_should_detect_type", False)
    safe_set_property(
        options, "mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH
    )

    skeletal_data = options.get_editor_property("skeletal_mesh_import_data")
    if skeletal_data is not None:
        skeletal_data.set_editor_property("convert_scene", True)
        skeletal_data.set_editor_property("import_morph_targets", False)

    task = unreal.AssetImportTask()
    task.filename = FBX_SOURCE_PATH
    task.destination_path = DEST_ROOT_PATH
    task.replace_existing = True
    task.automated = True
    task.save = True
    task.options = options

    log_info(f"Importing FBX '{FBX_SOURCE_PATH}' -> '{DEST_ROOT_PATH}'...")
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset_tools.import_asset_tasks([task])

    imported_paths = (
        list(task.imported_object_paths) if task.imported_object_paths else []
    )
    log_info(f"FBX import reported {len(imported_paths)} object(s): {imported_paths}")
    return imported_paths


def import_pbr_textures() -> dict:
    ensure_directory(DEST_TEXTURES_PATH)

    tasks = []
    for spec in TEXTURE_SPECS:
        src_path = spec["filename"]
        if not os.path.isfile(src_path):
            raise RuntimeError(f"Missing texture source file: {src_path}")

        task = unreal.AssetImportTask()
        task.filename = src_path
        task.destination_path = DEST_TEXTURES_PATH
        task.destination_name = spec["asset_name"]
        task.replace_existing = True
        task.automated = True
        task.save = True
        tasks.append(task)

    log_info(f"Importing {len(tasks)} PBR texture(s) into '{DEST_TEXTURES_PATH}'...")
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset_tools.import_asset_tasks(tasks)

    textures = {}
    for spec in TEXTURE_SPECS:
        asset_path = f"{DEST_TEXTURES_PATH}/{spec['asset_name']}"
        tex = unreal.EditorAssetLibrary.load_asset(asset_path)
        if tex is None:
            raise RuntimeError(f"Failed to load imported texture: {asset_path}")

        if spec["compression"] is not None:
            tex.set_editor_property("compression_settings", spec["compression"])
        tex.set_editor_property("srgb", spec["srgb"])

        try:
            tex.post_edit_change()
        except Exception:
            pass

        saved = unreal.EditorAssetLibrary.save_loaded_asset(tex)
        log_info(
            f"Configured texture '{asset_path}': srgb={spec['srgb']}, "
            f"compression={spec['compression']} (saved={saved})."
        )
        textures[spec["key"]] = tex

    return textures


def build_pbr_material(textures: dict) -> unreal.Material:
    ensure_directory(DEST_ROOT_PATH)
    mel = unreal.MaterialEditingLibrary

    if unreal.EditorAssetLibrary.does_asset_exist(PBR_MATERIAL_PATH):
        mat = unreal.EditorAssetLibrary.load_asset(PBR_MATERIAL_PATH)
        if not isinstance(mat, unreal.Material):
            raise RuntimeError(
                f"Existing asset at {PBR_MATERIAL_PATH} is not a Material: {mat}"
            )
        mel.delete_all_material_expressions(mat)
        log_info(f"Cleared existing expressions in '{PBR_MATERIAL_PATH}' for rebuild.")
    else:
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        factory = unreal.MaterialFactoryNew()
        mat = asset_tools.create_asset(
            PBR_MATERIAL_NAME, DEST_ROOT_PATH, unreal.Material, factory
        )
        if mat is None:
            raise RuntimeError(f"Failed to create Material: {PBR_MATERIAL_PATH}")
        log_info(f"Created new Material '{PBR_MATERIAL_PATH}'.")

    sampler_specs = (
        (
            "base_color",
            unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
            unreal.MaterialProperty.MP_BASE_COLOR,
            -420,
            -260,
        ),
        (
            "metallic",
            unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
            unreal.MaterialProperty.MP_METALLIC,
            -420,
            -40,
        ),
        (
            "roughness",
            unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
            unreal.MaterialProperty.MP_ROUGHNESS,
            -420,
            180,
        ),
        (
            "normal",
            unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
            unreal.MaterialProperty.MP_NORMAL,
            -420,
            400,
        ),
    )

    for key, sampler_type, mat_prop, pos_x, pos_y in sampler_specs:
        node = mel.create_material_expression(
            mat, unreal.MaterialExpressionTextureSample, pos_x, pos_y
        )
        node.set_editor_property("texture", textures[key])
        node.set_editor_property("sampler_type", sampler_type)
        mel.connect_material_property(node, "", mat_prop)

    # Mark for skeletal mesh usage if supported in this engine version.
    try:
        mel.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    except Exception:
        pass

    mel.recompile_material(mat)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log_info(f"Recompiled and saved PBR material '{PBR_MATERIAL_PATH}' (saved={saved}).")
    return mat


def scan_warlord_assets():
    asset_paths = unreal.EditorAssetLibrary.list_assets(DEST_ROOT_PATH, recursive=True)
    log_info(f"Scanning {len(asset_paths)} asset(s) under '{DEST_ROOT_PATH}':")

    skeletal_meshes = []
    anim_sequences = []

    for asset_path in sorted(asset_paths):
        asset = unreal.EditorAssetLibrary.load_asset(asset_path)
        if asset is None:
            log_warn(f"  [Unloaded] {asset_path}")
            continue

        cls_name = asset.get_class().get_name()
        if isinstance(asset, unreal.SkeletalMesh):
            log_info(f"  [SkeletalMesh] {asset_path}")
            skeletal_meshes.append((asset_path, asset))
        elif isinstance(asset, unreal.AnimSequence):
            duration = float(asset.get_play_length())
            log_info(
                f"  [AnimSequence] name='{asset.get_name()}', "
                f"duration={duration:.3f}s, path={asset_path}"
            )
            anim_sequences.append((asset_path, asset))
        else:
            log_info(f"  [{cls_name}] {asset_path}")

    if not skeletal_meshes:
        raise RuntimeError(f"No SkeletalMesh found under '{DEST_ROOT_PATH}'.")

    skel_path, skel_mesh = skeletal_meshes[0]
    log_info(
        f"Selected SkeletalMesh: '{skel_path}' "
        f"(total SkeletalMeshes={len(skeletal_meshes)}, AnimSequences={len(anim_sequences)})."
    )
    return skel_path, skel_mesh, anim_sequences


def assign_material_to_skeletal_mesh(
    skel_mesh: unreal.SkeletalMesh, pbr_mat: unreal.Material
) -> None:
    materials = list(skel_mesh.get_editor_property("materials"))
    if materials:
        for idx, slot in enumerate(materials):
            slot.set_editor_property("material_interface", pbr_mat)
            log_info(f"Assigned '{PBR_MATERIAL_NAME}' to SkeletalMesh slot[{idx}].")
        skel_mesh.set_editor_property("materials", materials)
    else:
        slot = unreal.SkeletalMaterial()
        slot.set_editor_property("material_interface", pbr_mat)
        slot.set_editor_property("material_slot_name", PBR_MATERIAL_NAME)
        skel_mesh.set_editor_property("materials", [slot])
        log_info(f"Created slot[0] with '{PBR_MATERIAL_NAME}' on SkeletalMesh.")

    try:
        skel_mesh.post_edit_change()
    except Exception:
        pass

    saved = unreal.EditorAssetLibrary.save_loaded_asset(skel_mesh)
    log_info(f"Saved SkeletalMesh '{skel_mesh.get_path_name()}' (saved={saved}).")


def compute_scale_and_log_bounds(skel_mesh: unreal.SkeletalMesh) -> float:
    bounds = skel_mesh.get_bounds()
    origin = bounds.origin
    ext = bounds.box_extent
    size_x = float(ext.x) * 2.0
    size_y = float(ext.y) * 2.0
    size_z = float(ext.z) * 2.0

    raw_scale = TARGET_HEIGHT_CM / max(size_z, 1.0)
    scale_factor = max(MIN_SCALE, min(MAX_SCALE, raw_scale))

    log_info(
        f"SkeletalMesh bounds: origin=({origin.x:.2f}, {origin.y:.2f}, {origin.z:.2f}), "
        f"size X={size_x:.2f}cm, Y={size_y:.2f}cm, Z={size_z:.2f}cm -> "
        f"scale_factor={scale_factor:.4f}"
    )
    return scale_factor


def log_skeleton_bones(mesh_comp, skel_mesh: unreal.SkeletalMesh, max_bones: int = 30) -> None:
    try:
        num_bones = int(mesh_comp.get_num_bones())
        first_bones = [
            str(mesh_comp.get_bone_name(idx)) for idx in range(min(num_bones, max_bones))
        ]
        log_info(
            f"Skeleton bone count={num_bones}. First {len(first_bones)} bone(s): {first_bones}"
        )
        return
    except Exception as exc:
        log_warn(f"Could not query bones from mesh_comp: {exc}")

    try:
        skeleton = skel_mesh.get_editor_property("skeleton")
        if skeleton is not None:
            log_info(f"Skeleton asset: {skeleton.get_path_name()}")
    except Exception as exc:
        log_warn(f"Could not inspect skeleton asset: {exc}")


def match_animations(anim_sequences: list) -> dict:
    """Match imported UAnimSequences to the 13 hero CDO animation slots using keyword
    priority, falling back to available sequences so every slot is populated.
    """
    matched = {}
    if not anim_sequences:
        log_warn("No AnimSequence assets available to match!")
        return matched

    # Preserve deterministic order by asset name.
    ordered = sorted(anim_sequences, key=lambda item: item[1].get_name().lower())
    used_names = set()

    for prop_name, keywords in ANIM_SLOT_KEYWORDS:
        chosen = None
        match_reason = "fallback"

        # Pass 1: keyword match preferring an unused AnimSequence.
        for kw in keywords:
            for _, anim in ordered:
                name_l = anim.get_name().lower()
                if kw in name_l and name_l not in used_names:
                    chosen = anim
                    match_reason = f"keyword '{kw}' (unique)"
                    break
            if chosen is not None:
                break

        # Pass 2: keyword match allowing reuse if all matching clips were already taken.
        if chosen is None:
            for kw in keywords:
                for _, anim in ordered:
                    if kw in anim.get_name().lower():
                        chosen = anim
                        match_reason = f"keyword '{kw}' (shared)"
                        break
                if chosen is not None:
                    break

        # Pass 3: fallback to first unused sequence, then first available sequence.
        if chosen is None:
            for _, anim in ordered:
                if anim.get_name().lower() not in used_names:
                    chosen = anim
                    match_reason = "fallback (unused)"
                    break
        if chosen is None:
            chosen = ordered[0][1]
            match_reason = "fallback (first available)"

        used_names.add(chosen.get_name().lower())
        matched[prop_name] = chosen
        log_info(
            f"Anim match: {prop_name} -> '{chosen.get_name()}' "
            f"({float(chosen.get_play_length()):.3f}s) [{match_reason}]"
        )

    return matched


def wire_hero_blueprint(
    skel_mesh: unreal.SkeletalMesh, scale_factor: float, anim_sequences: list
) -> None:
    bp_hero = unreal.EditorAssetLibrary.load_asset(BP_HERO_PATH)
    if bp_hero is None:
        raise RuntimeError(f"Failed to load Blueprint: {BP_HERO_PATH}")

    gen_class = bp_hero.generated_class()
    if gen_class is None:
        raise RuntimeError(f"Blueprint has no generated_class: {BP_HERO_PATH}")

    hero_cdo = unreal.get_default_object(gen_class)
    if hero_cdo is None:
        raise RuntimeError(f"Failed to get CDO for: {BP_HERO_PATH}")

    mesh_comp = hero_cdo.get_editor_property("mesh")
    if mesh_comp is None:
        raise RuntimeError("BP_PoyingHero CDO has no 'mesh' component.")

    mesh_comp.set_skeletal_mesh_asset(skel_mesh)
    mesh_comp.set_editor_property(
        "relative_scale3d", unreal.Vector(scale_factor, scale_factor, scale_factor)
    )
    mesh_comp.set_editor_property(
        "relative_location", unreal.Vector(0.0, 0.0, -CAPSULE_HALF_HEIGHT_CM)
    )
    mesh_comp.set_editor_property(
        "relative_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0)
    )
    mesh_comp.set_visibility(True)
    safe_set_property(mesh_comp, "visible", True)
    safe_set_property(mesh_comp, "hidden_in_game", False)

    log_info(
        f"Wired SkeletalMesh onto BP_PoyingHero.mesh: scale=({scale_factor:.4f}), "
        f"location=(0, 0, {-CAPSULE_HALF_HEIGHT_CM:.1f}), rotation=(R=0, P=0, Y=-90)"
    )
    log_skeleton_bones(mesh_comp, skel_mesh, max_bones=30)

    # Hide legacy static placeholder meshes so only the animated SkeletalMesh renders.
    for prop_name in LEGACY_STATIC_MESH_PROPS:
        try:
            comp = hero_cdo.get_editor_property(prop_name)
            if comp is not None:
                comp.set_visibility(False)
                safe_set_property(comp, "visible", False)
                safe_set_property(comp, "hidden_in_game", True)
        except Exception:
            pass

    matched_anims = match_animations(anim_sequences)
    for prop_name, anim_seq in matched_anims.items():
        ok = safe_set_property(hero_cdo, prop_name, anim_seq)
        if ok:
            log_info(f"Set BP_PoyingHero.{prop_name} = '{anim_seq.get_name()}'.")

    unreal.BlueprintEditorLibrary.compile_blueprint(bp_hero)
    saved_bp = unreal.EditorAssetLibrary.save_loaded_asset(bp_hero)
    log_info(f"Compiled and saved '{BP_HERO_PATH}' (saved={saved_bp}).")


def main() -> None:
    wire_only = (
        os.environ.get("POYING_WIRE_ONLY") == "1"
        and unreal.EditorAssetLibrary.does_directory_exist(DEST_ROOT_PATH)
    )
    if wire_only:
        log_info(
            f"POYING_WIRE_ONLY=1 and '{DEST_ROOT_PATH}' exists: "
            "skipping FBX/texture import and wiring existing assets onto BP_PoyingHero."
        )
        _, skel_mesh, anim_sequences = scan_warlord_assets()
        if unreal.EditorAssetLibrary.does_asset_exist(PBR_MATERIAL_PATH):
            pbr_mat = unreal.EditorAssetLibrary.load_asset(PBR_MATERIAL_PATH)
            if isinstance(pbr_mat, unreal.Material):
                assign_material_to_skeletal_mesh(skel_mesh, pbr_mat)
            else:
                log_warn(
                    f"Existing asset at '{PBR_MATERIAL_PATH}' is not a Material: {pbr_mat}"
                )
        else:
            log_warn(
                f"Material '{PBR_MATERIAL_PATH}' not found during wire-only pass; "
                "keeping existing SkeletalMesh materials."
            )
        scale_factor = compute_scale_and_log_bounds(skel_mesh)
        wire_hero_blueprint(skel_mesh, scale_factor, anim_sequences)
        log_info("Completed wire-only Warlord wiring onto BP_PoyingHero.")
        return

    import_warlord_fbx()
    textures = import_pbr_textures()
    pbr_mat = build_pbr_material(textures)
    _, skel_mesh, anim_sequences = scan_warlord_assets()
    assign_material_to_skeletal_mesh(skel_mesh, pbr_mat)
    scale_factor = compute_scale_and_log_bounds(skel_mesh)
    wire_hero_blueprint(skel_mesh, scale_factor, anim_sequences)
    log_info("Completed animated Warlord import, PBR material setup, and BP_PoyingHero wiring.")


if __name__ == "__main__":
    main()
