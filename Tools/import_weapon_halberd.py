"""Import Meshy Dragon Crescent Halberd FBX + 4 PBR textures into /Game/Poying/Weapons/,
build M_Dragon_Halberd_PBR, enable Nanite, and wire onto DA_Weapon_Guandao and
BP_PoyingHero (UE 5.8).
"""

import os
import unreal


SOURCE_DIR = (
    "E:/workspace/code/wushuang/Tools/IncomingAssets/Weapon/"
    "Meshy_AI_Dragon_Crescent_Halberd_20261206_texture_fbx"
)
BASE_FILE_STEM = "Meshy_AI_Dragon_Crescent_Halberd_20261206_texture"

FBX_SOURCE_PATH = f"{SOURCE_DIR}/{BASE_FILE_STEM}.fbx"
TEXTURE_SPECS = (
    {
        "key": "base_color",
        "filename": f"{SOURCE_DIR}/{BASE_FILE_STEM}.png",
        "asset_name": "T_Halberd_BaseColor",
        "srgb": True,
        "compression": None,
    },
    {
        "key": "metallic",
        "filename": f"{SOURCE_DIR}/{BASE_FILE_STEM}_metallic.png",
        "asset_name": "T_Halberd_Metallic",
        "srgb": False,
        "compression": None,
    },
    {
        "key": "normal",
        "filename": f"{SOURCE_DIR}/{BASE_FILE_STEM}_normal.png",
        "asset_name": "T_Halberd_Normal",
        "srgb": False,
        "compression": unreal.TextureCompressionSettings.TC_NORMALMAP,
    },
    {
        "key": "roughness",
        "filename": f"{SOURCE_DIR}/{BASE_FILE_STEM}_roughness.png",
        "asset_name": "T_Halberd_Roughness",
        "srgb": False,
        "compression": None,
    },
)

DEST_ROOT_PATH = "/Game/Poying/Weapons"
DEST_MESH_NAME = "SM_Dragon_Halberd"
DEST_MESH_PATH = f"{DEST_ROOT_PATH}/{DEST_MESH_NAME}"
DEST_TEXTURES_PATH = f"{DEST_ROOT_PATH}/Textures"
PBR_MATERIAL_NAME = "M_Dragon_Halberd_PBR"
PBR_MATERIAL_PATH = f"{DEST_ROOT_PATH}/{PBR_MATERIAL_NAME}"

DA_WEAPON_GUANDAO_PATH = "/Game/Poying/DataAssets/Weapons/DA_Weapon_Guandao"
BP_HERO_PATH = "/Game/Poying/Blueprints/BP_PoyingHero"

TARGET_LENGTH_CM = 215.0
MIN_SCALE = 0.01
MAX_SCALE = 500.0


def log_info(msg: str) -> None:
    unreal.log(f"[ImportWeaponHalberd] {msg}")


def log_warn(msg: str) -> None:
    unreal.log_warning(f"[ImportWeaponHalberd] {msg}")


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


def import_halberd_fbx() -> list:
    if not os.path.isfile(FBX_SOURCE_PATH):
        raise RuntimeError(f"Missing FBX source file: {FBX_SOURCE_PATH}")

    ensure_directory(DEST_ROOT_PATH)

    options = unreal.FbxImportUI()
    safe_set_property(options, "import_mesh", True)
    safe_set_property(options, "import_as_skeletal", False)
    safe_set_property(options, "import_materials", True)
    safe_set_property(options, "import_textures", False)
    safe_set_property(options, "automated_import_should_detect_type", False)
    safe_set_property(
        options, "mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH
    )

    static_data = options.get_editor_property("static_mesh_import_data")
    if static_data is not None:
        safe_set_property(static_data, "convert_scene", True)
        safe_set_property(static_data, "combine_meshes", True)

    task = unreal.AssetImportTask()
    task.filename = FBX_SOURCE_PATH
    task.destination_path = DEST_ROOT_PATH
    task.destination_name = DEST_MESH_NAME
    task.replace_existing = True
    task.automated = True
    task.save = True
    task.options = options

    log_info(
        f"Importing FBX '{FBX_SOURCE_PATH}' -> '{DEST_MESH_PATH}'..."
    )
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

    mel.recompile_material(mat)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log_info(f"Recompiled and saved PBR material '{PBR_MATERIAL_PATH}' (saved={saved}).")
    return mat


def find_imported_halberd_mesh() -> tuple:
    if unreal.EditorAssetLibrary.does_asset_exist(DEST_MESH_PATH):
        asset = unreal.EditorAssetLibrary.load_asset(DEST_MESH_PATH)
        if isinstance(asset, unreal.StaticMesh):
            log_info(f"Loaded expected StaticMesh '{DEST_MESH_PATH}'.")
            return DEST_MESH_PATH, asset

    asset_paths = unreal.EditorAssetLibrary.list_assets(DEST_ROOT_PATH, recursive=False)
    static_meshes = []
    for asset_path in sorted(asset_paths):
        asset = unreal.EditorAssetLibrary.load_asset(asset_path)
        if isinstance(asset, unreal.StaticMesh):
            static_meshes.append((asset_path, asset))

    if not static_meshes:
        raise RuntimeError(f"No StaticMesh found in '{DEST_ROOT_PATH}' after FBX import.")

    for path, mesh in static_meshes:
        if DEST_MESH_NAME in path:
            log_info(f"Selected StaticMesh '{path}'.")
            return path, mesh

    path, mesh = static_meshes[0]
    log_info(f"Selected fallback StaticMesh '{path}'.")
    return path, mesh


def get_mesh_bounds(mesh: unreal.StaticMesh) -> tuple:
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
        ext = unreal.Vector(
            (bbox.max.x - bbox.min.x) * 0.5,
            (bbox.max.y - bbox.min.y) * 0.5,
            (bbox.max.z - bbox.min.z) * 0.5,
        )
        return origin, ext

    raise RuntimeError(f"Unable to query bounds on StaticMesh: {mesh}")


def configure_halberd_static_mesh(
    halberd_mesh: unreal.StaticMesh, pbr_mat: unreal.Material
) -> float:
    static_materials = list(halberd_mesh.get_editor_property("static_materials"))
    if static_materials:
        for idx, slot in enumerate(static_materials):
            slot.set_editor_property("material_interface", pbr_mat)
            halberd_mesh.set_material(idx, pbr_mat)
            log_info(f"Assigned '{PBR_MATERIAL_NAME}' to StaticMesh slot[{idx}].")
        halberd_mesh.set_editor_property("static_materials", static_materials)
    else:
        slot = unreal.StaticMaterial()
        slot.set_editor_property("material_interface", pbr_mat)
        slot.set_editor_property("material_slot_name", PBR_MATERIAL_NAME)
        halberd_mesh.set_editor_property("static_materials", [slot])
        log_info(f"Created slot[0] with '{PBR_MATERIAL_NAME}' on StaticMesh.")

    nanite_settings = halberd_mesh.get_editor_property("nanite_settings")
    nanite_settings.set_editor_property("enabled", True)
    halberd_mesh.set_editor_property("nanite_settings", nanite_settings)

    try:
        halberd_mesh.post_edit_change()
    except Exception:
        pass

    origin, ext = get_mesh_bounds(halberd_mesh)
    size_x = float(ext.x) * 2.0
    size_y = float(ext.y) * 2.0
    size_z = float(ext.z) * 2.0

    axis_sizes = (("X", size_x), ("Y", size_y), ("Z", size_z))
    longest_axis, length_cm = max(axis_sizes, key=lambda pair: pair[1])
    raw_scale = TARGET_LENGTH_CM / max(length_cm, 1.0)
    scale_factor = max(MIN_SCALE, min(MAX_SCALE, raw_scale))

    log_info(
        f"StaticMesh bounds: origin=({origin.x:.2f}, {origin.y:.2f}, {origin.z:.2f}), "
        f"full size=(X={size_x:.2f}, Y={size_y:.2f}, Z={size_z:.2f}) cm, "
        f"longest_axis={longest_axis} ({length_cm:.2f} cm) -> "
        f"scale_factor={scale_factor:.4f} (target={TARGET_LENGTH_CM:.1f} cm)"
    )

    saved = unreal.EditorAssetLibrary.save_loaded_asset(halberd_mesh)
    log_info(
        f"Enabled Nanite and saved StaticMesh '{halberd_mesh.get_path_name()}' (saved={saved})."
    )
    return scale_factor


def wire_weapon_data_asset(halberd_mesh: unreal.StaticMesh) -> None:
    da_guandao = unreal.EditorAssetLibrary.load_asset(DA_WEAPON_GUANDAO_PATH)
    if da_guandao is None:
        raise RuntimeError(f"Failed to load Weapon DataAsset: {DA_WEAPON_GUANDAO_PATH}")

    da_guandao.set_editor_property("primary_mesh", halberd_mesh)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(da_guandao)
    log_info(
        f"Wired primary_mesh='{halberd_mesh.get_name()}' onto '{DA_WEAPON_GUANDAO_PATH}' "
        f"(saved={saved})."
    )


def wire_hero_blueprint(halberd_mesh: unreal.StaticMesh, scale_factor: float) -> None:
    bp_hero = unreal.EditorAssetLibrary.load_asset(BP_HERO_PATH)
    if bp_hero is None:
        raise RuntimeError(f"Failed to load Blueprint: {BP_HERO_PATH}")

    gen_class = bp_hero.generated_class()
    if gen_class is None:
        raise RuntimeError(f"Blueprint has no generated_class: {BP_HERO_PATH}")

    hero_cdo = unreal.get_default_object(gen_class)
    if hero_cdo is None:
        raise RuntimeError(f"Failed to get CDO for: {BP_HERO_PATH}")

    weapon_comp = hero_cdo.get_editor_property("primary_weapon_mesh")
    if weapon_comp is None:
        raise RuntimeError("BP_PoyingHero CDO has no 'primary_weapon_mesh' component.")

    scale_vec = unreal.Vector(scale_factor, scale_factor, scale_factor)
    weapon_comp.set_static_mesh(halberd_mesh)
    weapon_comp.set_editor_property("relative_scale3d", scale_vec)
    weapon_comp.set_visibility(True)
    safe_set_property(weapon_comp, "visible", True)
    safe_set_property(weapon_comp, "hidden_in_game", False)

    unreal.BlueprintEditorLibrary.compile_blueprint(bp_hero)
    saved_bp = unreal.EditorAssetLibrary.save_loaded_asset(bp_hero)
    log_info(
        f"Wired primary_weapon_mesh='{halberd_mesh.get_name()}' with scale=({scale_factor:.4f}), "
        f"compiled and saved '{BP_HERO_PATH}' (saved={saved_bp})."
    )


def main() -> None:
    import_halberd_fbx()
    textures = import_pbr_textures()
    pbr_mat = build_pbr_material(textures)
    _, halberd_mesh = find_imported_halberd_mesh()
    scale_factor = configure_halberd_static_mesh(halberd_mesh, pbr_mat)
    wire_weapon_data_asset(halberd_mesh)
    wire_hero_blueprint(halberd_mesh, scale_factor)
    log_info(
        "Completed Dragon Crescent Halberd import, PBR material setup, Nanite, "
        "DA_Weapon_Guandao, and BP_PoyingHero wiring."
    )


if __name__ == "__main__":
    main()
