"""Import Meshy+Mixamo rigged & animated Enemy Soldier FBX + PBR textures
into /Game/Poying/Characters/EnemySoldier/, build M_EnemySoldier_PBR, and wire
SkeletalMesh + AnimSequences onto BP_Enemy_Infantry, BP_Enemy_Shield,
BP_Enemy_Archer, and BP_Enemy_Captain (UE 5.8).
"""

import os
import unreal


SOURCE_ROOT_DIR = (
    "E:/workspace/code/wushuang/Tools/IncomingAssets/Soldier"
    if os.path.isdir("E:/workspace/code/wushuang/Tools/IncomingAssets/Soldier")
    else "E:/workspace/code/wushuang/Tools/IncomingAssets/Enemy_Soldier"
)

DEST_ROOT_PATH = "/Game/Poying/Characters/EnemySoldier"
DEST_TEXTURES_PATH = f"{DEST_ROOT_PATH}/Textures"
PBR_MATERIAL_NAME = "M_EnemySoldier_PBR"
PBR_MATERIAL_PATH = f"{DEST_ROOT_PATH}/{PBR_MATERIAL_NAME}"

TARGET_HEIGHT_CM = 175.0
MIN_SCALE = 0.01
MAX_SCALE = 500.0
CAPSULE_HALF_HEIGHT_CM = 88.0

ENEMY_BLUEPRINT_TARGETS = (
    ("/Game/Poying/Blueprints/BP_Enemy_Infantry", 1.00),
    ("/Game/Poying/Blueprints/BP_Enemy_Shield", 1.00),
    ("/Game/Poying/Blueprints/BP_Enemy_Archer", 1.00),
    ("/Game/Poying/Blueprints/BP_Enemy_Captain", 1.12),
)

LEGACY_STATIC_MESH_PROPS = (
    "body_visual_mesh",
    "head_visual_mesh",
    "shoulders_visual_mesh",
    "helmet_crest_mesh",
)

ANIM_SLOT_KEYWORDS = (
    ("idle_anim", ("idle", "stand", "breathe", "guard")),
    ("walk_anim", ("walking", "walk_forward", "walk")),
    ("run_anim", ("running", "run", "sprint", "rifle_charge", "charge")),
    ("attack_anim", ("attack", "slash", "strike", "swing", "stab", "archery_shot", "shoot", "punch", "combo")),
    ("hit_anim", ("hit", "react", "impact", "hurt", "stagger", "dying_backwards", "dead", "death", "die")),
)

TEXTURE_SLOT_METADATA = {
    "base_color": {
        "asset_name": "T_EnemySoldier_BaseColor",
        "srgb": True,
        "compression": None,
    },
    "metallic": {
        "asset_name": "T_EnemySoldier_Metallic",
        "srgb": False,
        "compression": None,
    },
    "normal": {
        "asset_name": "T_EnemySoldier_Normal",
        "srgb": False,
        "compression": unreal.TextureCompressionSettings.TC_NORMALMAP,
    },
    "roughness": {
        "asset_name": "T_EnemySoldier_Roughness",
        "srgb": False,
        "compression": None,
    },
}


def log_info(msg: str) -> None:
    unreal.log(f"[ImportEnemySoldier] {msg}")


def log_warn(msg: str) -> None:
    unreal.log_warning(f"[ImportEnemySoldier] {msg}")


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


def _classify_texture_png(png_path: str, fbx_stem_lower: str):
    stem = os.path.splitext(os.path.basename(png_path))[0].lower()
    if any(tok in stem for tok in ("metallic", "metalness", "_metal")):
        return "metallic"
    if any(tok in stem for tok in ("normal", "_nrm", "_norm")):
        return "normal"
    if any(tok in stem for tok in ("roughness", "_rough")):
        return "roughness"
    if (
        stem == fbx_stem_lower
        or any(tok in stem for tok in ("basecolor", "base_color", "albedo", "diffuse", "color"))
    ):
        return "base_color"
    return None


def discover_source_assets(root_dir: str) -> tuple:
    """Recursively locate the first .fbx and any BaseColor/Metallic/Normal/Roughness .png
    textures inside root_dir.
    """
    if not os.path.isdir(root_dir):
        raise RuntimeError(f"Incoming Enemy_Soldier directory does not exist: {root_dir}")

    fbx_files = []
    png_files = []

    for dirpath, dirnames, filenames in os.walk(root_dir):
        dirnames.sort()
        for fname in sorted(filenames):
            full_path = os.path.join(dirpath, fname).replace("\\", "/")
            lower_name = fname.lower()
            if lower_name.endswith(".fbx"):
                fbx_files.append(full_path)
            elif lower_name.endswith(".png"):
                png_files.append(full_path)

    if not fbx_files:
        raise RuntimeError(f"No .fbx file found recursively under: {root_dir}")

    chosen_fbx = fbx_files[0]
    fbx_dir = os.path.dirname(chosen_fbx)
    fbx_stem_lower = os.path.splitext(os.path.basename(chosen_fbx))[0].lower()
    log_info(f"Discovered FBX: '{chosen_fbx}' (total found={len(fbx_files)}).")

    # Prioritize PNGs in the same folder as the chosen FBX, then any remaining PNGs.
    ordered_pngs = sorted(
        png_files,
        key=lambda p: (0 if os.path.dirname(p) == fbx_dir else 1, p.lower()),
    )

    discovered_textures = {}
    unclassified_pngs = []
    for png_path in ordered_pngs:
        slot = _classify_texture_png(png_path, fbx_stem_lower)
        if slot is not None:
            if slot not in discovered_textures:
                discovered_textures[slot] = png_path
        else:
            unclassified_pngs.append(png_path)

    # Fallback: if no explicit base_color tag matched, pick the first generic PNG.
    if "base_color" not in discovered_textures:
        for png_path in unclassified_pngs:
            stem = os.path.splitext(os.path.basename(png_path))[0].lower()
            if not any(skip in stem for skip in ("ao", "occlusion", "opacity", "alpha", "emissive", "height")):
                discovered_textures["base_color"] = png_path
                break

    log_info(f"Discovered PBR texture(s): {discovered_textures}")
    return chosen_fbx, discovered_textures


def import_enemy_fbx(fbx_source_path: str) -> list:
    if not os.path.isfile(fbx_source_path):
        raise RuntimeError(f"Missing FBX source file: {fbx_source_path}")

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
    task.filename = fbx_source_path
    task.destination_path = DEST_ROOT_PATH
    task.replace_existing = True
    task.automated = True
    task.save = True
    task.options = options

    log_info(f"Importing FBX '{fbx_source_path}' -> '{DEST_ROOT_PATH}'...")
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset_tools.import_asset_tasks([task])

    imported_paths = (
        list(task.imported_object_paths) if task.imported_object_paths else []
    )
    log_info(f"FBX import reported {len(imported_paths)} object(s): {imported_paths}")
    return imported_paths


def import_pbr_textures(discovered_textures: dict) -> dict:
    if not discovered_textures:
        log_warn("No PBR .png textures discovered; material will use default scalar values.")
        return {}

    ensure_directory(DEST_TEXTURES_PATH)

    tasks = []
    ordered_keys = [k for k in ("base_color", "metallic", "normal", "roughness") if k in discovered_textures]
    for key in ordered_keys:
        src_path = discovered_textures[key]
        meta = TEXTURE_SLOT_METADATA[key]
        if not os.path.isfile(src_path):
            log_warn(f"Skipping missing texture file for '{key}': {src_path}")
            continue

        task = unreal.AssetImportTask()
        task.filename = src_path
        task.destination_path = DEST_TEXTURES_PATH
        task.destination_name = meta["asset_name"]
        task.replace_existing = True
        task.automated = True
        task.save = True
        tasks.append(task)

    if not tasks:
        return {}

    log_info(f"Importing {len(tasks)} PBR texture(s) into '{DEST_TEXTURES_PATH}'...")
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset_tools.import_asset_tasks(tasks)

    textures = {}
    for key in ordered_keys:
        meta = TEXTURE_SLOT_METADATA[key]
        asset_path = f"{DEST_TEXTURES_PATH}/{meta['asset_name']}"
        tex = unreal.EditorAssetLibrary.load_asset(asset_path)
        if tex is None:
            log_warn(f"Failed to load imported texture: {asset_path}")
            continue

        if meta["compression"] is not None:
            tex.set_editor_property("compression_settings", meta["compression"])
        tex.set_editor_property("srgb", meta["srgb"])

        try:
            tex.post_edit_change()
        except Exception:
            pass

        saved = unreal.EditorAssetLibrary.save_loaded_asset(tex)
        log_info(
            f"Configured texture '{asset_path}': srgb={meta['srgb']}, "
            f"compression={meta['compression']} (saved={saved})."
        )
        textures[key] = tex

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
        if key not in textures:
            log_warn(f"Texture slot '{key}' not present; leaving {mat_prop} unconnected.")
            continue
        node = mel.create_material_expression(
            mat, unreal.MaterialExpressionTextureSample, pos_x, pos_y
        )
        node.set_editor_property("texture", textures[key])
        node.set_editor_property("sampler_type", sampler_type)
        mel.connect_material_property(node, "", mat_prop)

    try:
        mel.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    except Exception:
        pass

    mel.recompile_material(mat)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log_info(f"Recompiled and saved PBR material '{PBR_MATERIAL_PATH}' (saved={saved}).")
    return mat


def scan_enemy_assets() -> tuple:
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
        f"base_scale_factor={scale_factor:.4f} (target height={TARGET_HEIGHT_CM:.1f}cm)"
    )
    return scale_factor


def match_animations(anim_sequences: list) -> dict:
    """Match imported UAnimSequences to the 5 enemy CDO animation slots using keyword
    priority, falling back to available sequences so every slot is populated.
    """
    matched = {}
    if not anim_sequences:
        log_warn("No AnimSequence assets available to match!")
        return matched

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


def wire_enemy_blueprint(
    bp_path: str,
    skel_mesh: unreal.SkeletalMesh,
    base_scale: float,
    scale_multiplier: float,
    matched_anims: dict,
) -> None:
    bp_enemy = unreal.EditorAssetLibrary.load_asset(bp_path)
    if bp_enemy is None:
        log_warn(f"Skipping missing Blueprint: {bp_path}")
        return

    gen_class = bp_enemy.generated_class()
    if gen_class is None:
        log_warn(f"Blueprint has no generated_class: {bp_path}")
        return

    enemy_cdo = unreal.get_default_object(gen_class)
    if enemy_cdo is None:
        log_warn(f"Failed to get CDO for: {bp_path}")
        return

    mesh_comp = enemy_cdo.get_editor_property("mesh")
    if mesh_comp is None:
        log_warn(f"{bp_path} CDO has no 'mesh' component.")
        return

    final_scale = max(MIN_SCALE, min(MAX_SCALE, base_scale * scale_multiplier))

    mesh_comp.set_skeletal_mesh_asset(skel_mesh)
    mesh_comp.set_editor_property(
        "relative_scale3d", unreal.Vector(final_scale, final_scale, final_scale)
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
        f"Wired SkeletalMesh onto {bp_path}.mesh: scale={final_scale:.4f} "
        f"(mult={scale_multiplier:.2f}x), location=(0, 0, {-CAPSULE_HALF_HEIGHT_CM:.1f}), "
        f"rotation=(R=0, P=0, Y=-90)"
    )

    for prop_name in LEGACY_STATIC_MESH_PROPS:
        try:
            comp = enemy_cdo.get_editor_property(prop_name)
            if comp is not None:
                comp.set_visibility(False)
                safe_set_property(comp, "visible", False)
                safe_set_property(comp, "hidden_in_game", True)
        except Exception:
            pass

    for prop_name, anim_seq in matched_anims.items():
        ok = safe_set_property(enemy_cdo, prop_name, anim_seq)
        if ok:
            log_info(f"Set {bp_path}.{prop_name} = '{anim_seq.get_name()}'.")

    unreal.BlueprintEditorLibrary.compile_blueprint(bp_enemy)
    saved_bp = unreal.EditorAssetLibrary.save_loaded_asset(bp_enemy)
    log_info(f"Compiled and saved '{bp_path}' (saved={saved_bp}).")


def main() -> None:
    fbx_path, discovered_textures = discover_source_assets(SOURCE_ROOT_DIR)
    import_enemy_fbx(fbx_path)
    textures = import_pbr_textures(discovered_textures)
    pbr_mat = build_pbr_material(textures)
    _, skel_mesh, anim_sequences = scan_enemy_assets()
    assign_material_to_skeletal_mesh(skel_mesh, pbr_mat)
    base_scale = compute_scale_and_log_bounds(skel_mesh)
    matched_anims = match_animations(anim_sequences)

    for bp_path, scale_mult in ENEMY_BLUEPRINT_TARGETS:
        wire_enemy_blueprint(bp_path, skel_mesh, base_scale, scale_mult, matched_anims)

    log_info(
        "Completed Enemy Soldier import, M_EnemySoldier_PBR setup, and wiring onto "
        "BP_Enemy_Infantry, BP_Enemy_Shield, BP_Enemy_Archer, and BP_Enemy_Captain."
    )


if __name__ == "__main__":
    main()
