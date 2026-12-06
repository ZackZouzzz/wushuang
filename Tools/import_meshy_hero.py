"""Import Meshy Crimson Dragon Warlord FBX and wire onto BP_PoyingHero (UE 5.8)."""

import os
import unreal


FBX_SOURCE_PATH = (
    "E:/workspace/code/wushuang/Tools/IncomingAssets/Hero/"
    "Meshy_AI_Crimson_Dragon_Warlord_20261206_generate.fbx"
)
DEST_PACKAGE_PATH = "/Game/Poying/Characters/Hero"
DEST_ASSET_NAME = "SK_Hero_Warlord"
BP_HERO_PATH = "/Game/Poying/Blueprints/BP_PoyingHero"

TARGET_HEIGHT_CM = 180.0
MIN_SCALE = 0.01
MAX_SCALE = 500.0
CAPSULE_HALF_HEIGHT_CM = 88.0

PLACEHOLDER_SUBMESH_PROPS = (
    "head_visual_mesh",
    "shoulders_visual_mesh",
    "helmet_crest_mesh",
)


def log_info(msg: str) -> None:
    unreal.log(f"[ImportMeshyHero] {msg}")


def log_warn(msg: str) -> None:
    unreal.log_warning(f"[ImportMeshyHero] {msg}")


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

    ensure_directory(DEST_PACKAGE_PATH)

    options = unreal.FbxImportUI()
    safe_set_property(options, "import_materials", True)
    safe_set_property(options, "import_textures", True)
    safe_set_property(options, "import_animations", True)
    safe_set_property(options, "automated_import_should_detect_type", True)

    for import_data_prop in ("skeletal_mesh_import_data", "static_mesh_import_data"):
        try:
            import_data = options.get_editor_property(import_data_prop)
            if import_data is not None:
                safe_set_property(import_data, "convert_scene", True)
                safe_set_property(import_data, "force_front_x_axis", True)
        except Exception as exc:
            log_warn(f"Skipping {import_data_prop} tuning: {exc}")

    task = unreal.AssetImportTask()
    task.filename = FBX_SOURCE_PATH
    task.destination_path = DEST_PACKAGE_PATH
    task.destination_name = DEST_ASSET_NAME
    task.replace_existing = True
    task.automated = True
    task.save = True
    task.options = options

    log_info(
        f"Importing '{FBX_SOURCE_PATH}' -> '{DEST_PACKAGE_PATH}/{DEST_ASSET_NAME}'..."
    )
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset_tools.import_asset_tasks([task])

    imported_paths = list(task.imported_object_paths) if task.imported_object_paths else []
    log_info(f"AssetImportTask reported {len(imported_paths)} imported object(s): {imported_paths}")
    return imported_paths


def get_mesh_bounds(mesh):
    """Return (origin: Vector, box_extent: Vector) for SkeletalMesh or StaticMesh."""
    if hasattr(mesh, "get_bounds"):
        bounds = mesh.get_bounds()
        return bounds.origin, bounds.box_extent

    if hasattr(mesh, "get_bounding_box"):
        bbox = mesh.get_bounding_box()
        origin = unreal.Vector(
            (bbox.min.x + bbox.max.x) * 0.5,
            (bbox.min.y + bbox.max.y) * 0.5,
            (bbox.min.z + bbox.max.z) * 0.5,
        )
        box_extent = unreal.Vector(
            (bbox.max.x - bbox.min.x) * 0.5,
            (bbox.max.y - bbox.min.y) * 0.5,
            (bbox.max.z - bbox.min.z) * 0.5,
        )
        return origin, box_extent

    raise RuntimeError(f"Unable to query bounds on mesh: {mesh}")


def inspect_imported_hero_assets():
    asset_paths = unreal.EditorAssetLibrary.list_assets(DEST_PACKAGE_PATH, recursive=True)
    log_info(f"Found {len(asset_paths)} asset(s) in {DEST_PACKAGE_PATH}:")

    skeletal_meshes = []
    static_meshes = []

    for asset_path in asset_paths:
        asset = unreal.EditorAssetLibrary.load_asset(asset_path)
        if asset is None:
            log_warn(f"  [Unloaded] {asset_path}")
            continue

        cls_name = asset.get_class().get_name()
        log_info(f"  [{cls_name}] {asset_path}")

        if isinstance(asset, unreal.SkeletalMesh):
            skeletal_meshes.append((asset_path, asset))
        elif isinstance(asset, unreal.StaticMesh):
            static_meshes.append((asset_path, asset))

    def pick_preferred(candidates):
        for path, obj in candidates:
            if DEST_ASSET_NAME in path:
                return path, obj
        return candidates[0] if candidates else (None, None)

    if skeletal_meshes:
        return pick_preferred(skeletal_meshes)
    if static_meshes:
        return pick_preferred(static_meshes)
    return None, None


def compute_scale_factor(box_extent: unreal.Vector) -> float:
    height_cm = float(box_extent.z) * 2.0
    raw_scale = TARGET_HEIGHT_CM / max(height_cm, 1.0)
    return max(MIN_SCALE, min(MAX_SCALE, raw_scale))


def log_skeleton_bones(mesh_comp, skel_mesh, max_bones: int = 30) -> None:
    bone_names = []

    # Primary path: USkinnedMeshComponent BlueprintCallable APIs
    try:
        num_bones = mesh_comp.get_num_bones()
        for idx in range(min(num_bones, max_bones)):
            bone_names.append(str(mesh_comp.get_bone_name(idx)))
        log_info(
            f"Skeleton bone count = {num_bones}. First {len(bone_names)} bone(s): {bone_names}"
        )
        return
    except Exception as exc:
        log_warn(f"Could not read bones via mesh_comp: {exc}")

    # Fallback: Skeleton asset inspection
    try:
        skeleton = skel_mesh.get_editor_property("skeleton")
        if skeleton is not None:
            log_info(f"Skeleton asset: {skeleton.get_path_name()}")
    except Exception as exc:
        log_warn(f"Could not inspect skeleton asset: {exc}")


def wire_hero_blueprint(mesh_path: str, mesh_asset) -> None:
    origin, box_extent = get_mesh_bounds(mesh_asset)
    full_size = unreal.Vector(
        box_extent.x * 2.0,
        box_extent.y * 2.0,
        box_extent.z * 2.0,
    )
    scale_factor = compute_scale_factor(box_extent)

    log_info(
        f"Selected mesh: class={mesh_asset.get_class().get_name()}, path={mesh_path}"
    )
    log_info(
        f"Bounds origin=({origin.x:.2f}, {origin.y:.2f}, {origin.z:.2f}), "
        f"size=({full_size.x:.2f}, {full_size.y:.2f}, {full_size.z:.2f}) cm -> "
        f"scale_factor={scale_factor:.4f}"
    )

    bp_hero = unreal.EditorAssetLibrary.load_asset(BP_HERO_PATH)
    if bp_hero is None:
        raise RuntimeError(f"Failed to load Blueprint: {BP_HERO_PATH}")

    gen_class = bp_hero.generated_class()
    if gen_class is None:
        raise RuntimeError(f"Blueprint has no generated_class: {BP_HERO_PATH}")

    hero_cdo = unreal.get_default_object(gen_class)
    if hero_cdo is None:
        raise RuntimeError(f"Failed to get CDO for: {BP_HERO_PATH}")

    scale_vec = unreal.Vector(scale_factor, scale_factor, scale_factor)

    if isinstance(mesh_asset, unreal.SkeletalMesh):
        mesh_comp = hero_cdo.get_editor_property("mesh")
        if mesh_comp is None:
            raise RuntimeError("BP_PoyingHero CDO has no 'mesh' component.")

        mesh_comp.set_skeletal_mesh_asset(mesh_asset)
        mesh_comp.set_editor_property("relative_scale3d", scale_vec)
        mesh_comp.set_editor_property(
            "relative_location", unreal.Vector(0.0, 0.0, -CAPSULE_HALF_HEIGHT_CM)
        )
        log_info(
            f"Wired SkeletalMesh onto BP_PoyingHero.mesh: "
            f"scale=({scale_factor:.4f}), location=(0, 0, {-CAPSULE_HALF_HEIGHT_CM:.1f})"
        )
        log_skeleton_bones(mesh_comp, mesh_asset, max_bones=30)

    elif isinstance(mesh_asset, unreal.StaticMesh):
        # Enable Nanite so high-poly Meshy mesh renders smoothly at 60+ FPS.
        nanite_settings = mesh_asset.get_editor_property("nanite_settings")
        nanite_settings.set_editor_property("enabled", True)
        mesh_asset.set_editor_property("nanite_settings", nanite_settings)
        try:
            mesh_asset.post_edit_change()
        except Exception:
            pass
        saved_sm = unreal.EditorAssetLibrary.save_loaded_asset(mesh_asset)
        log_info(f"Enabled Nanite on StaticMesh '{mesh_path}' (saved={saved_sm}).")

        body_comp = hero_cdo.get_editor_property("body_visual_mesh")
        if body_comp is None:
            raise RuntimeError("BP_PoyingHero CDO has no 'body_visual_mesh' component.")

        z_offset = -CAPSULE_HALF_HEIGHT_CM - (origin.z - box_extent.z) * scale_factor
        body_comp.set_static_mesh(mesh_asset)
        body_comp.set_editor_property("relative_scale3d", scale_vec)
        body_comp.set_editor_property(
            "relative_location", unreal.Vector(0.0, 0.0, z_offset)
        )
        body_comp.set_visibility(True)
        safe_set_property(body_comp, "visible", True)
        safe_set_property(body_comp, "hidden_in_game", False)

        log_info(
            f"Wired StaticMesh onto BP_PoyingHero.body_visual_mesh: "
            f"scale=({scale_factor:.4f}), location=(0, 0, {z_offset:.2f})"
        )

        for prop_name in PLACEHOLDER_SUBMESH_PROPS:
            try:
                sub_comp = hero_cdo.get_editor_property(prop_name)
                if sub_comp is not None:
                    sub_comp.set_visibility(False)
                    safe_set_property(sub_comp, "visible", False)
                    safe_set_property(sub_comp, "hidden_in_game", True)
                    log_info(f"Hidden placeholder sub-mesh '{prop_name}'.")
            except Exception as exc:
                log_warn(f"Could not hide placeholder sub-mesh '{prop_name}': {exc}")

    else:
        raise RuntimeError(
            f"Unsupported mesh type '{mesh_asset.get_class().get_name()}' for {mesh_path}"
        )

    unreal.BlueprintEditorLibrary.compile_blueprint(bp_hero)
    saved_bp = unreal.EditorAssetLibrary.save_loaded_asset(bp_hero)
    log_info(f"Compiled and saved {BP_HERO_PATH} (saved={saved_bp}).")


def main() -> None:
    import_warlord_fbx()
    mesh_path, mesh_asset = inspect_imported_hero_assets()
    if mesh_asset is None:
        raise RuntimeError(
            f"No SkeletalMesh or StaticMesh found in {DEST_PACKAGE_PATH} after FBX import."
        )
    wire_hero_blueprint(mesh_path, mesh_asset)
    log_info("Completed Meshy Warlord import and BP_PoyingHero wiring.")


if __name__ == "__main__":
    main()
