import math
import random
import unreal


ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET = unreal.EditorAssetLibrary

AUTO_GEN_TAG = "PoyingAutoGen_HulaoPass"

BP_DIR = "/Game/Poying/Blueprints"
HULAO_BP_DIR = "/Game/Poying/HulaoPass/Blueprints"
HULAO_MAT_DIR = "/Game/Poying/HulaoPass/Materials"
MAT_DIR = "/Game/Poying/Materials"
MAP_DIR = "/Game/Poying/Maps"
MAP_PATH = f"{MAP_DIR}/L_HulaoPass"


def ensure_dir(path: str):
    if not EDITOR_ASSET.does_directory_exist(path):
        EDITOR_ASSET.make_directory(path)


def require_asset(asset_path: str):
    if not EDITOR_ASSET.does_asset_exist(asset_path):
        raise RuntimeError(f"Required asset not found: {asset_path}")
    asset = EDITOR_ASSET.load_asset(asset_path)
    if asset is None:
        raise RuntimeError(f"Failed to load required asset: {asset_path}")
    return asset


def load_class_safe(class_path: str):
    try:
        return unreal.load_class(None, class_path)
    except Exception as exc:
        unreal.log_warning(f"[build_hulao_grand_pass] Class not loaded ({class_path}): {exc}")
        return None


def try_set_prop(obj, prop_name: str, value) -> bool:
    if obj is None:
        return False
    try:
        obj.set_editor_property(prop_name, value)
        return True
    except Exception:
        return False


def tag_autogen(actor):
    if actor is None:
        return actor
    try:
        tags = list(actor.tags)
        tag_name = unreal.Name(AUTO_GEN_TAG)
        if tag_name not in tags and AUTO_GEN_TAG not in [str(t) for t in tags]:
            tags.append(tag_name)
            actor.set_editor_property("tags", tags)
    except Exception as exc:
        unreal.log_warning(f"[build_hulao_grand_pass] Failed to tag actor {actor.get_name()}: {exc}")
    return actor


def has_autogen_tag(actor) -> bool:
    if actor is None:
        return False
    try:
        return any(str(t) == AUTO_GEN_TAG for t in actor.tags)
    except Exception:
        return False


def load_existing_assets():
    return {
        "BP_PoyingGameMode": require_asset(f"{BP_DIR}/BP_PoyingGameMode"),
        "BP_Enemy_Infantry": require_asset(f"{BP_DIR}/BP_Enemy_Infantry"),
        "BP_Enemy_Shield": require_asset(f"{BP_DIR}/BP_Enemy_Shield"),
        "BP_Enemy_Archer": require_asset(f"{BP_DIR}/BP_Enemy_Archer"),
        "BP_Enemy_Captain": require_asset(f"{BP_DIR}/BP_Enemy_Captain"),
        "BP_Enemy_General": require_asset(f"{BP_DIR}/BP_Enemy_General"),
        "BP_OilJar": require_asset(f"{BP_DIR}/BP_OilJar"),
        "M_Camp_Earth": require_asset(f"{MAT_DIR}/M_Camp_Earth"),
        "M_Camp_Timber": require_asset(f"{MAT_DIR}/M_Camp_Timber"),
        "M_Camp_Stone": require_asset(f"{MAT_DIR}/M_Camp_Stone"),
        "M_Camp_BannerRed": require_asset(f"{MAT_DIR}/M_Camp_BannerRed"),
        "M_Camp_TentCanvas": require_asset(f"{MAT_DIR}/M_Camp_TentCanvas"),
        "Cube": require_asset("/Engine/BasicShapes/Cube.Cube"),
        "Cylinder": require_asset("/Engine/BasicShapes/Cylinder.Cylinder"),
        "Cone": EDITOR_ASSET.load_asset("/Engine/BasicShapes/Cone.Cone"),
        "Sphere": EDITOR_ASSET.load_asset("/Engine/BasicShapes/Sphere.Sphere"),
        "BasicShapeMaterial": EDITOR_ASSET.load_asset("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"),
    }


def ensure_tinted_material(assets, mic_name: str, color_rgba, fallback_key: str = "M_Camp_Earth"):
    """Ensure a MaterialInstanceConstant under HULAO_MAT_DIR with the given LinearColor tint."""
    ensure_dir(HULAO_MAT_DIR)
    mic_path = f"{HULAO_MAT_DIR}/{mic_name}"
    parent_mat = assets.get("BasicShapeMaterial") or assets.get(fallback_key)
    if parent_mat is None:
        return assets.get(fallback_key)

    try:
        if EDITOR_ASSET.does_asset_exist(mic_path):
            mic = EDITOR_ASSET.load_asset(mic_path)
        else:
            factory = unreal.MaterialInstanceConstantFactoryNew()
            mic = ASSET_TOOLS.create_asset(mic_name, HULAO_MAT_DIR, unreal.MaterialInstanceConstant, factory)
        if mic is not None:
            mic.set_editor_property("parent", parent_mat)
            tint = unreal.LinearColor(*color_rgba)
            for param_name in ("Color", "BaseColor"):
                try:
                    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(
                        mic, param_name, tint
                    )
                except Exception:
                    pass
            try:
                unreal.MaterialEditingLibrary.update_material_instance(mic)
            except Exception:
                pass
            EDITOR_ASSET.save_loaded_asset(mic)
            return mic
    except Exception as exc:
        unreal.log_warning(f"[build_hulao_grand_pass] Tinted material '{mic_name}' fallback to {fallback_key}: {exc}")
    return assets.get(fallback_key)


def ensure_dry_brush_material(assets):
    """Ensure an earthy olive-ochre MaterialInstanceConstant for battlefield dry brush tufts."""
    return ensure_tinted_material(assets, "MI_Hulao_DryBrush", (0.36, 0.34, 0.16, 1.0), "M_Camp_Earth")


def ensure_blueprint(bp_name: str, package_path: str, parent_class):
    ensure_dir(package_path)
    full_path = f"{package_path}/{bp_name}"
    if EDITOR_ASSET.does_asset_exist(full_path):
        bp = EDITOR_ASSET.load_asset(full_path)
        if bp is not None:
            return bp
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    return ASSET_TOOLS.create_asset(bp_name, package_path, unreal.Blueprint, factory)


def compile_and_save_bp(bp):
    if bp is None:
        return
    try:
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    except Exception as exc:
        unreal.log_warning(f"[build_hulao_grand_pass] Compile skipped for {bp.get_name()}: {exc}")
    EDITOR_ASSET.save_loaded_asset(bp)


# ----------------------------------------------------------------------
# Step A: Ensure 8 Modular Blueprints under /Game/Poying/HulaoPass/Blueprints/
# ----------------------------------------------------------------------
def ensure_hulao_blueprints(assets):
    ensure_dir(HULAO_BP_DIR)
    cube_mesh = assets["Cube"]
    stone_mat = assets["M_Camp_Stone"]
    timber_mat = assets["M_Camp_Timber"]

    bps = {}

    # 1. BP_ModularFortressWall
    wall_parent = load_class_safe("/Script/Poying.PoyingFortressWallActor") or unreal.Actor
    bp_wall = ensure_blueprint("BP_ModularFortressWall", HULAO_BP_DIR, wall_parent)
    wall_cdo = unreal.get_default_object(bp_wall.generated_class())
    try_set_prop(wall_cdo, "wall_material", stone_mat)
    try_set_prop(wall_cdo, "default_wall_material", stone_mat)
    try_set_prop(wall_cdo, "wall_mesh", cube_mesh)
    try_set_prop(wall_cdo, "segment_length", 1220.0)
    try_set_prop(wall_cdo, "wall_thickness", 600.0)
    try_set_prop(wall_cdo, "wall_height", 1000.0)
    try:
        for ism in wall_cdo.get_components_by_class(unreal.InstancedStaticMeshComponent):
            ism.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
            ism.set_static_mesh(cube_mesh)
            ism.set_material(0, stone_mat)
    except Exception:
        pass
    compile_and_save_bp(bp_wall)
    bps["BP_ModularFortressWall"] = bp_wall

    # 2. BP_FortressGate (parent /Script/Poying.PoyingCampGate, scaled for giant 14m x 9m archway)
    gate_parent = load_class_safe("/Script/Poying.PoyingCampGate") or unreal.Actor
    bp_gate = ensure_blueprint("BP_FortressGate", HULAO_BP_DIR, gate_parent)
    gate_cdo = unreal.get_default_object(bp_gate.generated_class())
    try:
        blocker = gate_cdo.get_editor_property("gate_blocker")
        if blocker:
            blocker.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
            blocker.set_editor_property("box_extent", unreal.Vector(90.0, 700.0, 450.0))
            blocker.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, 450.0))
    except Exception:
        pass
    try:
        left_door = gate_cdo.get_editor_property("left_door_mesh")
        if left_door:
            left_door.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
            left_door.set_static_mesh(cube_mesh)
            left_door.set_material(0, timber_mat)
            left_door.set_editor_property("relative_location", unreal.Vector(0.0, -350.0, 450.0))
            left_door.set_relative_scale3d(unreal.Vector(0.8, 7.0, 9.0))
    except Exception:
        pass
    try:
        right_door = gate_cdo.get_editor_property("right_door_mesh")
        if right_door:
            right_door.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
            right_door.set_static_mesh(cube_mesh)
            right_door.set_material(0, timber_mat)
            right_door.set_editor_property("relative_location", unreal.Vector(0.0, 350.0, 450.0))
            right_door.set_relative_scale3d(unreal.Vector(0.8, 7.0, 9.0))
    except Exception:
        pass
    compile_and_save_bp(bp_gate)
    bps["BP_FortressGate"] = bp_gate

    # 3. BP_WatchTower
    bp_tower = ensure_blueprint("BP_WatchTower", HULAO_BP_DIR, unreal.Actor)
    compile_and_save_bp(bp_tower)
    bps["BP_WatchTower"] = bp_tower

    # 4. BP_MilitaryCamp
    bp_camp = ensure_blueprint("BP_MilitaryCamp", HULAO_BP_DIR, unreal.Actor)
    compile_and_save_bp(bp_camp)
    bps["BP_MilitaryCamp"] = bp_camp

    # 5. BP_BattleOutpost
    outpost_parent = load_class_safe("/Script/Poying.PoyingBattleOutpost") or unreal.Actor
    bp_outpost = ensure_blueprint("BP_BattleOutpost", HULAO_BP_DIR, outpost_parent)
    compile_and_save_bp(bp_outpost)
    bps["BP_BattleOutpost"] = bp_outpost

    # 6. BP_ArmySpawner
    spawner_parent = load_class_safe("/Script/Poying.PoyingArmySpawner") or unreal.Actor
    bp_spawner = ensure_blueprint("BP_ArmySpawner", HULAO_BP_DIR, spawner_parent)
    spawner_cdo = unreal.get_default_object(bp_spawner.generated_class())
    try_set_prop(spawner_cdo, "infantry_class", assets["BP_Enemy_Infantry"].generated_class())
    try_set_prop(spawner_cdo, "shield_class", assets["BP_Enemy_Shield"].generated_class())
    try_set_prop(spawner_cdo, "archer_class", assets["BP_Enemy_Archer"].generated_class())
    try_set_prop(spawner_cdo, "captain_class", assets["BP_Enemy_Captain"].generated_class())
    try_set_prop(spawner_cdo, "max_spawns_per_frame", 6)
    try_set_prop(spawner_cdo, "spawn_radius_cm", 1650.0)
    compile_and_save_bp(bp_spawner)
    bps["BP_ArmySpawner"] = bp_spawner

    # 7. BP_BattlefieldManager
    mgr_parent = load_class_safe("/Script/Poying.PoyingHulaoBattlefieldManager") or unreal.Actor
    bp_mgr = ensure_blueprint("BP_BattlefieldManager", HULAO_BP_DIR, mgr_parent)
    mgr_cdo = unreal.get_default_object(bp_mgr.generated_class())
    try_set_prop(mgr_cdo, "lu_bu_boss_class", assets["BP_Enemy_General"].generated_class())
    compile_and_save_bp(bp_mgr)
    bps["BP_BattlefieldManager"] = bp_mgr

    # 8. BP_BattleObjective (Component Blueprint with safe fallback to direct C++ class reference)
    obj_parent = load_class_safe("/Script/Poying.PoyingBattleObjectiveComponent")
    if obj_parent is not None:
        full_obj_path = f"{HULAO_BP_DIR}/BP_BattleObjective"
        try:
            if EDITOR_ASSET.does_asset_exist(full_obj_path):
                bp_obj = EDITOR_ASSET.load_asset(full_obj_path)
            else:
                factory = unreal.BlueprintFactory()
                factory.set_editor_property("parent_class", obj_parent)
                bp_obj = ASSET_TOOLS.create_asset("BP_BattleObjective", HULAO_BP_DIR, unreal.Blueprint, factory)
            if bp_obj is not None:
                compile_and_save_bp(bp_obj)
                bps["BP_BattleObjective"] = bp_obj
            else:
                unreal.log("[build_hulao_grand_pass] BP_BattleObjective fell back to /Script/Poying.PoyingBattleObjectiveComponent.")
                bps["BP_BattleObjective"] = obj_parent
        except Exception as exc:
            unreal.log(f"[build_hulao_grand_pass] Component BP creation skipped ({exc}); using /Script/Poying.PoyingBattleObjectiveComponent directly.")
            bps["BP_BattleObjective"] = obj_parent
    else:
        unreal.log("[build_hulao_grand_pass] /Script/Poying.PoyingBattleObjectiveComponent not yet compiled; will reference C++ class once built.")
        bps["BP_BattleObjective"] = None

    unreal.log(f"[build_hulao_grand_pass] Step A complete: ensured {len(bps)} modular Blueprints in {HULAO_BP_DIR}.")
    return bps


# ----------------------------------------------------------------------
# Geometry & ISM Spawning Helpers (all actors tagged with AUTO_GEN_TAG)
# ----------------------------------------------------------------------
def spawn_static_shape(actor_sub, label: str, location, scale, mesh, material=None, rotation=None):
    rot = rotation if rotation is not None else unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)
    actor = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, location, rot)
    actor.set_actor_label(label)
    smc = actor.static_mesh_component
    smc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    if mesh:
        smc.set_static_mesh(mesh)
    if material:
        smc.set_material(0, material)
    actor.set_actor_scale3d(scale)
    return tag_autogen(actor)


_ISM_BATCH_ACTOR_CLASS = None


def _get_ism_batch_actor_class():
    global _ISM_BATCH_ACTOR_CLASS
    if _ISM_BATCH_ACTOR_CLASS is None:
        _ISM_BATCH_ACTOR_CLASS = load_class_safe("/Script/Poying.PoyingInstancedPropBatchActor")
    return _ISM_BATCH_ACTOR_CLASS


def spawn_ism_batch(
    actor_sub,
    label: str,
    mesh,
    material,
    transforms,
    enable_collision: bool = True,
    cast_shadow: bool = True,
    end_cull_distance_cm: int = 0,
):
    """
    Spawn a native APoyingInstancedPropBatchActor holding a single UInstancedStaticMeshComponent
    (1 draw call for all instances). Falls back to StaticMeshActors only if the C++ class is unavailable.
    """
    if not transforms:
        return None

    batch_cls = _get_ism_batch_actor_class()
    if batch_cls is not None:
        actor = actor_sub.spawn_actor_from_class(
            batch_cls,
            unreal.Vector(0.0, 0.0, 0.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
        )
        actor.set_actor_label(label)
        tag_autogen(actor)
        actor.configure_batch(
            mesh,
            material,
            bool(enable_collision),
            bool(cast_shadow),
            int(end_cull_distance_cm),
        )
        actor.clear_instances()
        for xform in transforms:
            actor.add_prop_instance(xform)
        count = actor.get_instance_count()
        unreal.log(
            f"[build_hulao_grand_pass] Spawned ISM batch '{label}' "
            f"({count} instances, collision={enable_collision}, shadow={cast_shadow}, cull={end_cull_distance_cm}cm)."
        )
        return actor

    unreal.log_warning(
        f"[build_hulao_grand_pass] /Script/Poying.PoyingInstancedPropBatchActor unavailable; "
        f"falling back to StaticMeshActors for '{label}'."
    )
    fallback_actor = None
    for idx, xform in enumerate(transforms, start=1):
        fallback_actor = spawn_static_shape(
            actor_sub,
            f"{label}_Fallback_{idx:03d}",
            xform.translation,
            xform.scale3d,
            mesh,
            material,
            xform.rotation.rotator(),
        )
    return fallback_actor


def spawn_ism_cluster(
    actor_sub,
    label: str,
    batches,
    enable_collision: bool = True,
    cast_shadow: bool = True,
    end_cull_distance_cm: int = 0,
):
    """
    Spawn one APoyingInstancedPropBatchActor per non-empty batch.
    Each entry in `batches` may be (mesh, material, transforms) or (suffix, mesh, material, transforms).
    """
    normalized = []
    for entry in batches:
        if len(entry) == 4:
            suffix, mesh, material, transforms = entry
        else:
            mesh, material, transforms = entry
            suffix = ""
        if transforms:
            normalized.append((suffix, mesh, material, transforms))

    spawned = []
    single_batch = len(normalized) == 1
    for idx, (suffix, mesh, material, transforms) in enumerate(normalized, start=1):
        if single_batch and not suffix:
            batch_label = label
        elif suffix:
            batch_label = f"{label}_{suffix}"
        else:
            batch_label = f"{label}_Batch{idx:02d}"
        actor = spawn_ism_batch(
            actor_sub,
            batch_label,
            mesh,
            material,
            transforms,
            enable_collision=enable_collision,
            cast_shadow=cast_shadow,
            end_cull_distance_cm=end_cull_distance_cm,
        )
        if actor is not None:
            spawned.append(actor)
    return spawned


def make_transform(loc, scale, rot=None):
    r = rot if rot is not None else unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)
    return unreal.Transform(location=loc, rotation=r, scale=scale)


def spawn_brazier(actor_sub, label: str, x: float, y: float, z_light: float, intensity: float, radius: float, cyl_mesh, cone_mesh, stone_mat, banner_mat):
    spawn_static_shape(
        actor_sub,
        f"{label}_Stand",
        unreal.Vector(x, y, 75.0),
        unreal.Vector(0.85, 0.85, 1.5),
        cyl_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_Flame",
        unreal.Vector(x, y, 185.0),
        unreal.Vector(0.75, 0.75, 1.15),
        cone_mesh if cone_mesh else cyl_mesh,
        banner_mat,
    )
    light = actor_sub.spawn_actor_from_class(
        unreal.PointLight,
        unreal.Vector(x, y, z_light),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    light.set_actor_label(label)
    plc = light.point_light_component
    plc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    plc.set_light_color(unreal.LinearColor(1.0, 0.46, 0.14, 1.0))
    plc.set_intensity(intensity)
    plc.set_editor_property("attenuation_radius", radius)
    plc.set_editor_property("cast_shadows", False)
    return tag_autogen(light)


def spawn_war_banner(actor_sub, label: str, x: float, y: float, z_base: float, height_scale: float, cyl_mesh, cube_mesh, timber_mat, banner_mat):
    pole_h = 460.0 * height_scale
    spawn_static_shape(
        actor_sub,
        f"{label}_BannerPole",
        unreal.Vector(x, y, z_base + pole_h * 0.5),
        unreal.Vector(0.22 * height_scale, 0.22 * height_scale, pole_h / 100.0),
        cyl_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_BannerFlag",
        unreal.Vector(x + 95.0 * height_scale, y, z_base + pole_h * 0.76),
        unreal.Vector(1.8 * height_scale, 0.08, 2.4 * height_scale),
        cube_mesh,
        banner_mat,
    )


def spawn_watch_tower(actor_sub, bp_tower_class, label: str, x: float, y: float, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat):
    marker = actor_sub.spawn_actor_from_class(
        bp_tower_class,
        unreal.Vector(x, y, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    marker.set_actor_label(label)
    tag_autogen(marker)

    # Battered stone base (10m tall) + timber archer pavilion + roof + banner
    spawn_static_shape(actor_sub, f"{label}_StoneBase", unreal.Vector(x, y, 500.0), unreal.Vector(5.2, 5.2, 10.0), cube_mesh, stone_mat)
    spawn_static_shape(actor_sub, f"{label}_Parapet", unreal.Vector(x, y, 1040.0), unreal.Vector(5.8, 5.8, 0.8), cube_mesh, stone_mat)
    spawn_static_shape(actor_sub, f"{label}_Pavilion", unreal.Vector(x, y, 1240.0), unreal.Vector(4.4, 4.4, 3.2), cube_mesh, timber_mat)
    spawn_static_shape(actor_sub, f"{label}_Eaves", unreal.Vector(x, y, 1430.0), unreal.Vector(6.2, 6.2, 0.55), cube_mesh, timber_mat)
    spawn_static_shape(
        actor_sub,
        f"{label}_Roof",
        unreal.Vector(x, y, 1580.0),
        unreal.Vector(5.5, 5.5, 2.4),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )
    spawn_static_shape(actor_sub, f"{label}_Banner", unreal.Vector(x, y - 240.0, 1260.0), unreal.Vector(1.5, 0.12, 2.6), cube_mesh, banner_mat)
    return marker


def spawn_camp_tent(actor_sub, label: str, x: float, y: float, scale_mult: float, yaw: float, cube_mesh, cone_mesh, timber_mat, canvas_mat, banner_mat=None):
    rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
    spawn_static_shape(
        actor_sub,
        f"{label}_Body",
        unreal.Vector(x, y, 125.0 * scale_mult),
        unreal.Vector(4.2 * scale_mult, 5.6 * scale_mult, 2.5 * scale_mult),
        cube_mesh,
        canvas_mat,
        rot,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_Roof",
        unreal.Vector(x, y, 310.0 * scale_mult),
        unreal.Vector(4.8 * scale_mult, 6.2 * scale_mult, 1.5 * scale_mult),
        cone_mesh if cone_mesh else cube_mesh,
        canvas_mat,
        rot,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_TimberTrim",
        unreal.Vector(x, y, 252.0 * scale_mult),
        unreal.Vector(4.4 * scale_mult, 5.8 * scale_mult, 0.25 * scale_mult),
        cube_mesh,
        timber_mat,
        rot,
    )
    if banner_mat is not None:
        spawn_static_shape(
            actor_sub,
            f"{label}_BannerAccent",
            unreal.Vector(x, y, 420.0 * scale_mult),
            unreal.Vector(0.18 * scale_mult, 2.2 * scale_mult, 1.2 * scale_mult),
            cube_mesh,
            banner_mat,
            rot,
        )


# ----------------------------------------------------------------------
# Step C: Valley Terrain, Cliffs & Six-Zone Battlefield Builders
# ----------------------------------------------------------------------
def build_valley_and_roads(actor_sub, assets):
    cube_mesh = assets["Cube"]
    earth_mat = assets["M_Camp_Earth"]
    stone_mat = assets["M_Camp_Stone"]

    # 1000m x 1000m Ground Plane (top surface at Z = 0)
    spawn_static_shape(
        actor_sub,
        "HulaoValley_GroundPlane",
        unreal.Vector(0.0, 0.0, -50.0),
        unreal.Vector(1000.0, 1000.0, 1.0),
        cube_mesh,
        earth_mat,
    )

    # Main War Road: 24m wide from Y = -36000 to Y = +38000
    spawn_static_shape(
        actor_sub,
        "HulaoMainWarRoad",
        unreal.Vector(0.0, 1000.0, -48.0),
        unreal.Vector(24.0, 740.0, 1.0),
        cube_mesh,
        stone_mat,
    )

    # West & East Outpost Roads branching from (0, 4000) to (+-18000, 6000)
    road_len_scale = math.hypot(18000.0, 2000.0) / 100.0
    branch_yaw = math.degrees(math.atan2(2000.0, 18000.0))
    spawn_static_shape(
        actor_sub,
        "HulaoWestOutpostRoad",
        unreal.Vector(-9000.0, 5000.0, -48.5),
        unreal.Vector(road_len_scale, 12.0, 1.0),
        cube_mesh,
        stone_mat,
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=-branch_yaw),
    )
    spawn_static_shape(
        actor_sub,
        "HulaoEastOutpostRoad",
        unreal.Vector(9000.0, 5000.0, -48.5),
        unreal.Vector(road_len_scale, 12.0, 1.0),
        cube_mesh,
        stone_mat,
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=branch_yaw),
    )


def build_canyon_cliffs_and_peaks(actor_sub, assets):
    """ISM-backed 1000m x 1000m canyon cliff envelope (X = +-32000..+-46000, 40m..100m tall) + northern backdrop peaks."""
    cube_mesh = assets["Cube"]
    cone_mesh = assets["Cone"] or cube_mesh
    stone_mat = assets["M_Camp_Stone"]
    earth_mat = assets["M_Camp_Earth"]

    for side_name, side_sign in [("HulaoCliffWall_West", -1.0), ("HulaoCliffWall_East", 1.0)]:
        stone_blocks = []
        earth_blocks = []
        spire_blocks = []

        # Inner cliff wall tier (X = +-32000..+-36500, heights 42m..68m)
        for i in range(18):
            cy = -42000.0 + i * 4900.0
            x_abs = 32500.0 + ((i * 733) % 3600)
            sx = 62.0 + (i % 4) * 11.0
            sy = 66.0 + ((i + 1) % 3) * 12.0
            sz = 44.0 + ((i * 7) % 24)
            yaw = side_sign * (12.0 if i % 2 == 0 else -15.0)
            pitch = -5.0 if i % 3 == 0 else 5.0
            roll = side_sign * (6.0 if i % 2 == 0 else -7.0)
            xf = make_transform(
                unreal.Vector(side_sign * x_abs, cy, sz * 50.0 - 250.0),
                unreal.Vector(sx, sy, sz),
                unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw),
            )
            if i % 2 == 0:
                stone_blocks.append(xf)
            else:
                earth_blocks.append(xf)

        # Outer high canyon ridge tier (X = +-39500..+-46000, heights 72m..100m)
        for i in range(14):
            cy = -43000.0 + i * 6600.0
            x_abs = 40000.0 + ((i * 1103) % 5800)
            sx = 85.0 + (i % 3) * 18.0
            sy = 90.0 + ((i + 2) % 3) * 16.0
            sz = 72.0 + ((i * 11) % 29)
            yaw = side_sign * (-18.0 if i % 2 == 0 else 16.0)
            xf = make_transform(
                unreal.Vector(side_sign * x_abs, cy, sz * 50.0 - 300.0),
                unreal.Vector(sx, sy, sz),
                unreal.Rotator(roll=side_sign * 4.0, pitch=-4.0, yaw=yaw),
            )
            if i % 2 == 0:
                spire_blocks.append(xf)
            else:
                stone_blocks.append(xf)

        spawn_ism_cluster(
            actor_sub,
            side_name,
            [
                ("Stone_ISM", cube_mesh, stone_mat, stone_blocks),
                ("Earth_ISM", cube_mesh, earth_mat, earth_blocks),
                ("Spires_ISM", cone_mesh, stone_mat, spire_blocks),
            ],
            enable_collision=True,
            cast_shadow=True,
            end_cull_distance_cm=0,
        )

    # Northern backdrop mountain peaks behind Hulao Pass (Y = +45000..+50000)
    north_stone_peaks = []
    north_earth_peaks = []
    for i in range(13):
        px = -45000.0 + i * 7500.0
        py = 45500.0 + ((i * 1319) % 4500)
        sx = 110.0 + (i % 3) * 28.0
        sy = 105.0 + ((i + 1) % 3) * 24.0
        sz = 82.0 + ((i * 17) % 54)
        xf = make_transform(
            unreal.Vector(px, py, sz * 50.0 - 400.0),
            unreal.Vector(sx, sy, sz),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=float((i * 23) % 35 - 17)),
        )
        if i % 2 == 0:
            north_stone_peaks.append(xf)
        else:
            north_earth_peaks.append(xf)

    spawn_ism_cluster(
        actor_sub,
        "HulaoNorthBackdropPeaks",
        [
            ("Stone_ISM", cone_mesh, stone_mat, north_stone_peaks),
            ("Earth_ISM", cone_mesh, earth_mat, north_earth_peaks),
        ],
        enable_collision=False,
        cast_shadow=False,
        end_cull_distance_cm=0,
    )


def build_zone1_south_coalition_camp(actor_sub, assets, bps):
    cube_mesh = assets["Cube"]
    cyl_mesh = assets["Cylinder"]
    cone_mesh = assets["Cone"]
    timber_mat = assets["M_Camp_Timber"]
    canvas_mat = assets["M_Camp_TentCanvas"]
    banner_mat = assets["M_Camp_BannerRed"]
    stone_mat = assets["M_Camp_Stone"]

    # BP_MilitaryCamp marker
    camp_marker = actor_sub.spawn_actor_from_class(
        bps["BP_MilitaryCamp"].generated_class(),
        unreal.Vector(0.0, -33000.0, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    camp_marker.set_actor_label("SouthCoalitionCamp_Marker")
    tag_autogen(camp_marker)

    # Grand Coalition Command Tent
    spawn_camp_tent(actor_sub, "Coalition_CommandTent", 0.0, -33200.0, 2.2, 0.0, cube_mesh, cone_mesh, timber_mat, canvas_mat, banner_mat)

    # 12 Coalition Tents arranged symmetrically west & east of the Main War Road
    tent_coords = [
        (-2800.0, -34200.0, 15.0),
        (-5200.0, -34000.0, 10.0),
        (-2800.0, -30500.0, 5.0),
        (-5400.0, -30200.0, 12.0),
        (-2800.0, -26400.0, -5.0),
        (-5200.0, -26000.0, 8.0),
        (2800.0, -34200.0, -15.0),
        (5200.0, -34000.0, -10.0),
        (2800.0, -30500.0, -5.0),
        (5400.0, -30200.0, -12.0),
        (2800.0, -26400.0, 5.0),
        (5200.0, -26000.0, -8.0),
    ]
    for idx, (tx, ty, tyaw) in enumerate(tent_coords, start=1):
        spawn_camp_tent(actor_sub, f"CoalitionTent_{idx:02d}", tx, ty, 1.2, tyaw, cube_mesh, cone_mesh, timber_mat, canvas_mat)

    # Palisade walls enclosing Zone 1 (ISM-backed)
    palisade_xforms = []
    # South rear palisade (Y = -36000, X = -8400..+8400)
    for x in range(-8400, 8600, 600):
        palisade_xforms.append(make_transform(unreal.Vector(float(x), -36000.0, 180.0), unreal.Vector(5.6, 0.9, 3.6)))
    # West & East camp palisades (X = +-8400, Y = -35600..-22400)
    for y in range(-35400, -22200, 600):
        palisade_xforms.append(make_transform(unreal.Vector(-8400.0, float(y), 180.0), unreal.Vector(0.9, 5.6, 3.6)))
        palisade_xforms.append(make_transform(unreal.Vector(8400.0, float(y), 180.0), unreal.Vector(0.9, 5.6, 3.6)))
    # North camp entrance palisades leaving 28m gap for Main War Road
    for x in range(-8000, -1400, 600):
        palisade_xforms.append(make_transform(unreal.Vector(float(x), -22400.0, 180.0), unreal.Vector(5.6, 0.9, 3.6)))
    for x in range(1800, 8400, 600):
        palisade_xforms.append(make_transform(unreal.Vector(float(x), -22400.0, 180.0), unreal.Vector(5.6, 0.9, 3.6)))
    spawn_ism_batch(
        actor_sub,
        "SouthCampPalisade_ISM",
        cube_mesh,
        timber_mat,
        palisade_xforms,
        enable_collision=True,
        cast_shadow=True,
        end_cull_distance_cm=0,
    )

    # Coalition Crimson/Gold War Banners ("Banner" in label)
    for idx, (bx, by) in enumerate([
        (-1500.0, -32000.0), (1500.0, -32000.0),
        (-1500.0, -27500.0), (1500.0, -27500.0),
        (-1550.0, -22500.0), (1550.0, -22500.0),
    ], start=1):
        spawn_war_banner(actor_sub, f"CoalitionWarBanner_{idx:02d}", bx, by, 0.0, 1.35, cyl_mesh, cube_mesh, timber_mat, banner_mat)

    # Camp braziers at entrance
    spawn_brazier(actor_sub, "Brazier_SouthCamp_W", -1450.0, -22800.0, 260.0, 1100.0, 1600.0, cyl_mesh, cone_mesh, stone_mat, banner_mat)
    spawn_brazier(actor_sub, "Brazier_SouthCamp_E", 1450.0, -22800.0, 260.0, 1100.0, 1600.0, cyl_mesh, cone_mesh, stone_mat, banner_mat)

    # PlayerStart at (0, -29000, 120) facing +Y (yaw=90)
    ps = actor_sub.spawn_actor_from_class(
        unreal.PlayerStart,
        unreal.Vector(0.0, -29000.0, 120.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0),
    )
    ps.set_actor_label("HeroStart")
    tag_autogen(ps)

    # AllySouthSpawner (BP_ArmySpawner, b_spawn_allies = True)
    ally_spawner = actor_sub.spawn_actor_from_class(
        bps["BP_ArmySpawner"].generated_class(),
        unreal.Vector(0.0, -25000.0, 100.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0),
    )
    ally_spawner.set_actor_label("AllySouthSpawner")
    try_set_prop(ally_spawner, "b_spawn_allies", True)
    try_set_prop(ally_spawner, "spawn_allies", True)
    try_set_prop(ally_spawner, "max_spawns_per_frame", 6)
    try_set_prop(ally_spawner, "spawn_radius_cm", 1650.0)
    tag_autogen(ally_spawner)

    return ally_spawner


def build_zone2_central_battlefield(actor_sub, assets, bps):
    cube_mesh = assets["Cube"]
    cyl_mesh = assets["Cylinder"]
    timber_mat = assets["M_Camp_Timber"]
    banner_mat = assets["M_Camp_BannerRed"]
    oil_jar_class = assets["BP_OilJar"].generated_class()

    # Scattered battlefield timber barricades (ISM-backed)
    barricade_xforms = []
    barricade_locs = [
        (-4200.0, -7800.0, 18.0), (4200.0, -7600.0, -20.0),
        (-7600.0, -3200.0, 32.0), (7400.0, -2800.0, -28.0),
        (-3600.0, 1200.0, -14.0), (3800.0, 1600.0, 15.0),
        (-8800.0, 5800.0, 22.0), (8800.0, 6200.0, -24.0),
        (-4600.0, 9800.0, 10.0), (4600.0, 10200.0, -12.0),
    ]
    for bx, by, byaw in barricade_locs:
        barricade_xforms.append(
            make_transform(
                unreal.Vector(bx, by, 75.0),
                unreal.Vector(4.6, 0.85, 1.5),
                unreal.Rotator(roll=0.0, pitch=0.0, yaw=byaw),
            )
        )
    spawn_ism_batch(
        actor_sub,
        "CentralBattlefieldBarricades_ISM",
        cube_mesh,
        timber_mat,
        barricade_xforms,
        enable_collision=True,
        cast_shadow=True,
        end_cull_distance_cm=0,
    )

    # Tactical Oil Jars (BP_OilJar) across the central war plain
    oil_jar_coords = [
        (-1600.0, -4200.0), (1600.0, -4200.0),
        (-2800.0, 800.0), (2800.0, 800.0),
        (-1800.0, 6400.0), (1800.0, 6400.0),
        (-3400.0, 10800.0), (3400.0, 10800.0),
    ]
    for idx, (ox, oy) in enumerate(oil_jar_coords, start=1):
        jar = actor_sub.spawn_actor_from_class(
            oil_jar_class,
            unreal.Vector(ox, oy, 50.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
        )
        jar.set_actor_label(f"CentralOilJar_{idx:02d}")
        tag_autogen(jar)

    # Central Battlefield War Banners
    for idx, (bx, by) in enumerate([
        (-2200.0, -6000.0), (2200.0, -6000.0),
        (-2400.0, 2000.0), (2400.0, 2000.0),
        (-2200.0, 10000.0), (2200.0, 10000.0),
    ], start=1):
        spawn_war_banner(actor_sub, f"CentralWarBanner_{idx:02d}", bx, by, 0.0, 1.4, cyl_mesh, cube_mesh, timber_mat, banner_mat)

    # CentralEnemySpawner (BP_ArmySpawner) at (0, 2000, 100)
    central_spawner = actor_sub.spawn_actor_from_class(
        bps["BP_ArmySpawner"].generated_class(),
        unreal.Vector(0.0, 2000.0, 100.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0),
    )
    central_spawner.set_actor_label("CentralEnemySpawner")
    try_set_prop(central_spawner, "b_spawn_allies", False)
    try_set_prop(central_spawner, "max_spawns_per_frame", 6)
    try_set_prop(central_spawner, "spawn_radius_cm", 1800.0)
    tag_autogen(central_spawner)

    return central_spawner


def build_zone3_enemy_outposts(actor_sub, assets, bps):
    cube_mesh = assets["Cube"]
    cyl_mesh = assets["Cylinder"]
    cone_mesh = assets["Cone"]
    stone_mat = assets["M_Camp_Stone"]
    timber_mat = assets["M_Camp_Timber"]
    banner_mat = assets["M_Camp_BannerRed"]

    outpost_class = bps["BP_BattleOutpost"].generated_class()
    spawner_class = bps["BP_ArmySpawner"].generated_class()
    tower_class = bps["BP_WatchTower"].generated_class()

    results = {}
    outpost_specs = [
        ("WestOutpost", "西翼敌军据点", "WestOutpostSpawner", -18000.0, 6000.0, 1.0),
        ("EastOutpost", "东翼敌军据点", "EastOutpostSpawner", 18000.0, 6000.0, -1.0),
    ]

    for label, cn_name, spawner_label, ox, oy, inward_sign in outpost_specs:
        # Outpost stone dais
        spawn_static_shape(
            actor_sub,
            f"{label}_StoneDais",
            unreal.Vector(ox, oy, -44.0),
            unreal.Vector(34.0, 34.0, 1.0),
            cube_mesh,
            stone_mat,
        )

        # BP_BattleOutpost actor
        outpost = actor_sub.spawn_actor_from_class(
            outpost_class,
            unreal.Vector(ox, oy, 50.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
        )
        outpost.set_actor_label(label)
        try_set_prop(outpost, "outpost_name", cn_name)
        try_set_prop(outpost, "display_name", cn_name)
        tag_autogen(outpost)

        # Twin flanking watchtowers
        spawn_watch_tower(actor_sub, tower_class, f"{label}_WatchTower_N", ox - inward_sign * 1800.0, oy + 1900.0, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat)
        spawn_watch_tower(actor_sub, tower_class, f"{label}_WatchTower_S", ox - inward_sign * 1800.0, oy - 1900.0, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat)

        # Timber palisade perimeter (ISM-backed, open toward central valley road)
        pal_xforms = []
        for dy in range(-2200, 2400, 550):
            pal_xforms.append(make_transform(unreal.Vector(ox - inward_sign * 2400.0, oy + float(dy), 180.0), unreal.Vector(0.9, 5.2, 3.6)))
        for dx in range(-2200, 2400, 550):
            pal_xforms.append(make_transform(unreal.Vector(ox + float(dx), oy + 2400.0, 180.0), unreal.Vector(5.2, 0.9, 3.6)))
            pal_xforms.append(make_transform(unreal.Vector(ox + float(dx), oy - 2400.0, 180.0), unreal.Vector(5.2, 0.9, 3.6)))
        spawn_ism_batch(
            actor_sub,
            f"{label}_Palisade_ISM",
            cube_mesh,
            timber_mat,
            pal_xforms,
            enable_collision=True,
            cast_shadow=True,
            end_cull_distance_cm=0,
        )

        # Braziers & Banners
        spawn_brazier(actor_sub, f"{label}_Brazier_N", ox + inward_sign * 1400.0, oy + 1100.0, 260.0, 1200.0, 1800.0, cyl_mesh, cone_mesh, stone_mat, banner_mat)
        spawn_brazier(actor_sub, f"{label}_Brazier_S", ox + inward_sign * 1400.0, oy - 1100.0, 260.0, 1200.0, 1800.0, cyl_mesh, cone_mesh, stone_mat, banner_mat)
        spawn_war_banner(actor_sub, f"{label}_Banner_C", ox, oy, 0.0, 1.8, cyl_mesh, cube_mesh, timber_mat, banner_mat)

        # Outpost Army Spawner
        spawner = actor_sub.spawn_actor_from_class(
            spawner_class,
            unreal.Vector(ox + inward_sign * 600.0, oy, 100.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0 if inward_sign > 0 else 180.0),
        )
        spawner.set_actor_label(spawner_label)
        try_set_prop(spawner, "b_spawn_allies", False)
        try_set_prop(spawner, "max_spawns_per_frame", 6)
        try_set_prop(spawner, "spawn_radius_cm", 1650.0)
        tag_autogen(spawner)

        results[label] = outpost
        results[spawner_label] = spawner

    return (
        results["WestOutpost"],
        results["EastOutpost"],
        results["WestOutpostSpawner"],
        results["EastOutpostSpawner"],
    )


def build_zone4_lubu_boss_arena(actor_sub, assets):
    """100m x 100m Lu Bu Boss Arena (Y = +18000..+28000) with stone plaza, 8 blazing braziers & dark war banners."""
    cube_mesh = assets["Cube"]
    cyl_mesh = assets["Cylinder"]
    cone_mesh = assets["Cone"]
    stone_mat = assets["M_Camp_Stone"]
    timber_mat = assets["M_Camp_Timber"]
    banner_mat = assets["M_Camp_BannerRed"]

    arena_cy = 23000.0

    # 100m x 100m (10000 x 10000 cm) Stone Battle Plaza
    spawn_static_shape(
        actor_sub,
        "LuBuArena_StonePlaza",
        unreal.Vector(0.0, arena_cy, -46.0),
        unreal.Vector(100.0, 100.0, 1.0),
        cube_mesh,
        stone_mat,
    )

    # Raised stone perimeter curbs on West & East flanks (ISM-backed)
    curb_xforms = []
    for i in range(16):
        ang = (2.0 * math.pi * i) / 16.0
        # Leave South & North war road approaches open
        if abs(math.cos(ang)) < 0.25:
            continue
        cx = math.cos(ang) * 4850.0
        cy = arena_cy + math.sin(ang) * 4850.0
        curb_xforms.append(
            make_transform(
                unreal.Vector(cx, cy, 45.0),
                unreal.Vector(4.5, 14.0, 0.9),
                unreal.Rotator(roll=0.0, pitch=0.0, yaw=math.degrees(ang)),
            )
        )
    spawn_ism_batch(
        actor_sub,
        "LuBuArena_StoneEdgeRing_ISM",
        cube_mesh,
        stone_mat,
        curb_xforms,
        enable_collision=True,
        cast_shadow=True,
        end_cull_distance_cm=0,
    )

    # 8 Blazing Braziers (MOVABLE, cast_shadows=False, intensity=1200.0) & 8 War Banners around the 100m Arena
    ring_radius = 4200.0
    for idx in range(8):
        ang = (2.0 * math.pi * idx) / 8.0 + (math.pi / 8.0)
        bx = math.cos(ang) * ring_radius
        by = arena_cy + math.sin(ang) * ring_radius
        spawn_brazier(
            actor_sub,
            f"LuBuArena_Brazier_{idx + 1:02d}",
            bx,
            by,
            270.0,
            1200.0,
            2400.0,
            cyl_mesh,
            cone_mesh,
            stone_mat,
            banner_mat,
        )
        # Banner slightly outside each brazier
        fx = math.cos(ang) * (ring_radius + 480.0)
        fy = arena_cy + math.sin(ang) * (ring_radius + 480.0)
        spawn_war_banner(actor_sub, f"LuBuArena_WarBanner_{idx + 1:02d}", fx, fy, 0.0, 1.85, cyl_mesh, cube_mesh, timber_mat, banner_mat)


def _populate_fortress_wall_wing(actor_sub, bp_wall_class, label: str, x_start: float, x_end: float, y_pos: float, segment_count: int, cube_mesh, stone_mat):
    """Spawn BP_ModularFortressWall and ensure 24 ISM segments (12m x 6m x 10m) render cleanly in 1 actor."""
    x_center = 0.5 * (x_start + x_end)
    wall = actor_sub.spawn_actor_from_class(
        bp_wall_class,
        unreal.Vector(x_center, y_pos, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    wall.set_actor_label(label)
    tag_autogen(wall)

    span = abs(x_end - x_start)
    seg_len = span / float(segment_count)

    try_set_prop(wall, "segment_count", segment_count)
    try_set_prop(wall, "segment_length", seg_len)
    try_set_prop(wall, "wall_thickness", 600.0)
    try_set_prop(wall, "wall_height", 1000.0)
    try_set_prop(wall, "wall_material", stone_mat)
    try_set_prop(wall, "wall_mesh", cube_mesh)

    for rebuild_fn in ("rebuild_wall_instances", "rebuild_wall"):
        if hasattr(wall, rebuild_fn):
            try:
                getattr(wall, rebuild_fn)()
                break
            except Exception:
                pass

    # Verify ISM component has instances; populate 24 ISM segments + battlements if empty
    isms = []
    try:
        isms = list(wall.get_components_by_class(unreal.InstancedStaticMeshComponent))
    except Exception:
        isms = []

    has_instances = any(ism.get_instance_count() > 0 for ism in isms)
    if not has_instances and isms:
        ism = isms[0]
        ism.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        ism.set_static_mesh(cube_mesh)
        ism.set_material(0, stone_mat)
        for i in range(segment_count):
            local_x = -0.5 * span + (i + 0.5) * seg_len
            # Main wall block: ~12m x 6m x 10m
            ism.add_instance(
                make_transform(
                    unreal.Vector(local_x, 0.0, 500.0),
                    unreal.Vector(seg_len / 100.0, 6.0, 10.0),
                )
            )
            # Twin crenellations atop each 12m segment
            for cx_off in (-seg_len * 0.25, seg_len * 0.25):
                ism.add_instance(
                    make_transform(
                        unreal.Vector(local_x + cx_off, -250.0, 1075.0),
                        unreal.Vector(2.8, 1.0, 1.5),
                    )
                )
    return wall


def build_zone5_northern_fortress_wall_and_keep(actor_sub, assets, bps):
    """Northern Hulao Pass 600m Fortress Wall (2 ISM actors), 14m x 9m Main Gate, Han-dynasty Gatehouse Keep & 4 WatchTowers."""
    cube_mesh = assets["Cube"]
    cyl_mesh = assets["Cylinder"]
    cone_mesh = assets["Cone"]
    stone_mat = assets["M_Camp_Stone"]
    timber_mat = assets["M_Camp_Timber"]
    banner_mat = assets["M_Camp_BannerRed"]

    wall_y = 29000.0
    bp_wall_class = bps["BP_ModularFortressWall"].generated_class()
    bp_gate_class = bps["BP_FortressGate"].generated_class()
    bp_tower_class = bps["BP_WatchTower"].generated_class()

    # Left & Right 24-segment ISM fortress walls (600m total width in just 2 ISM actors!)
    _populate_fortress_wall_wing(actor_sub, bp_wall_class, "HulaoFortressWall_West", -30000.0, -800.0, wall_y, 24, cube_mesh, stone_mat)
    _populate_fortress_wall_wing(actor_sub, bp_wall_class, "HulaoFortressWall_East", 800.0, 30000.0, wall_y, 24, cube_mesh, stone_mat)

    # Central HulaoMainGate (BP_FortressGate, yaw=90 so 14m doorway spans X = -700..+700)
    hulao_main_gate = actor_sub.spawn_actor_from_class(
        bp_gate_class,
        unreal.Vector(0.0, wall_y, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0),
    )
    hulao_main_gate.set_actor_label("HulaoMainGate")
    tag_autogen(hulao_main_gate)

    # Giant Archway Stone Piers & Lintel framing the 14m x 9m gateway
    spawn_static_shape(actor_sub, "HulaoGate_Pier_W", unreal.Vector(-900.0, wall_y, 550.0), unreal.Vector(4.0, 7.6, 11.0), cube_mesh, stone_mat)
    spawn_static_shape(actor_sub, "HulaoGate_Pier_E", unreal.Vector(900.0, wall_y, 550.0), unreal.Vector(4.0, 7.6, 11.0), cube_mesh, stone_mat)
    spawn_static_shape(actor_sub, "HulaoGate_Lintel", unreal.Vector(0.0, wall_y, 1020.0), unreal.Vector(22.0, 7.8, 2.4), cube_mesh, stone_mat)

    # Towering Multi-Tier Han-Dynasty Gatehouse Keep above the 14m x 9m archway (Z = 1140..2550)
    spawn_static_shape(actor_sub, "HulaoGrandKeep_LowerHall", unreal.Vector(0.0, wall_y, 1340.0), unreal.Vector(19.0, 6.4, 4.2), cube_mesh, timber_mat)
    spawn_static_shape(actor_sub, "HulaoGrandKeep_LowerTrim", unreal.Vector(0.0, wall_y, 1550.0), unreal.Vector(20.0, 6.9, 0.45), cube_mesh, banner_mat)
    spawn_static_shape(actor_sub, "HulaoGrandKeep_LowerEaves", unreal.Vector(0.0, wall_y, 1610.0), unreal.Vector(23.5, 8.8, 0.65), cube_mesh, timber_mat)
    spawn_static_shape(actor_sub, "HulaoGrandKeep_UpperHall", unreal.Vector(0.0, wall_y, 1840.0), unreal.Vector(13.5, 5.2, 3.8), cube_mesh, timber_mat)
    spawn_static_shape(actor_sub, "HulaoGrandKeep_UpperTrim", unreal.Vector(0.0, wall_y, 2035.0), unreal.Vector(14.4, 5.7, 0.40), cube_mesh, banner_mat)
    spawn_static_shape(actor_sub, "HulaoGrandKeep_UpperEaves", unreal.Vector(0.0, wall_y, 2090.0), unreal.Vector(18.5, 7.8, 0.60), cube_mesh, timber_mat)
    spawn_static_shape(
        actor_sub,
        "HulaoGrandKeep_RoofCrown",
        unreal.Vector(0.0, wall_y, 2260.0),
        unreal.Vector(15.5, 6.6, 2.8),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )
    spawn_static_shape(actor_sub, "HulaoGrandKeep_RoofRidge", unreal.Vector(0.0, wall_y, 2410.0), unreal.Vector(11.0, 1.0, 0.9), cube_mesh, stone_mat)
    spawn_static_shape(actor_sub, "HulaoGrandKeep_Banner_W", unreal.Vector(-900.0, wall_y - 410.0, 1420.0), unreal.Vector(1.8, 0.14, 3.6), cube_mesh, banner_mat)
    spawn_static_shape(actor_sub, "HulaoGrandKeep_Banner_E", unreal.Vector(900.0, wall_y - 410.0, 1420.0), unreal.Vector(1.8, 0.14, 3.6), cube_mesh, banner_mat)

    # Summit Signal Beacon Light atop Hulao Grand Keep
    beacon = actor_sub.spawn_actor_from_class(
        unreal.PointLight,
        unreal.Vector(0.0, wall_y, 2550.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    beacon.set_actor_label("HulaoGrandKeep_SummitBeaconLight")
    bplc = beacon.point_light_component
    bplc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    bplc.set_light_color(unreal.LinearColor(1.0, 0.40, 0.10, 1.0))
    bplc.set_intensity(2000.0)
    bplc.set_editor_property("attenuation_radius", 3600.0)
    bplc.set_editor_property("cast_shadows", False)
    tag_autogen(beacon)

    # 4 Flanking BP_WatchTowers along the 600m northern fortress wall
    for idx, tx in enumerate([-18000.0, -4500.0, 4500.0, 18000.0], start=1):
        spawn_watch_tower(actor_sub, bp_tower_class, f"HulaoWall_WatchTower_{idx:02d}", tx, wall_y - 360.0, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat)

    return hulao_main_gate


def build_zone6_rear_dong_zhuo_camp(actor_sub, assets, bps):
    """Rear Dong Zhuo Camp (Y = +31000..+39000)."""
    cube_mesh = assets["Cube"]
    cyl_mesh = assets["Cylinder"]
    cone_mesh = assets["Cone"]
    stone_mat = assets["M_Camp_Stone"]
    timber_mat = assets["M_Camp_Timber"]
    canvas_mat = assets["M_Camp_TentCanvas"]
    banner_mat = assets["M_Camp_BannerRed"]

    camp_marker = actor_sub.spawn_actor_from_class(
        bps["BP_MilitaryCamp"].generated_class(),
        unreal.Vector(0.0, 36500.0, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    camp_marker.set_actor_label("DongZhuoCamp_Marker")
    tag_autogen(camp_marker)

    # Dong Zhuo Command Tent at Y = 36500
    spawn_camp_tent(actor_sub, "DongZhuo_CommandTent", 0.0, 36500.0, 2.4, 180.0, cube_mesh, cone_mesh, timber_mat, canvas_mat, banner_mat)

    # Supporting Dong Zhuo army tents
    for idx, (tx, ty, tyaw) in enumerate([
        (-3200.0, 33200.0, 170.0), (3200.0, 33200.0, -170.0),
        (-5400.0, 35800.0, 165.0), (5400.0, 35800.0, -165.0),
        (-3400.0, 37800.0, 175.0), (3400.0, 37800.0, -175.0),
    ], start=1):
        spawn_camp_tent(actor_sub, f"DongZhuoTent_{idx:02d}", tx, ty, 1.3, tyaw, cube_mesh, cone_mesh, timber_mat, canvas_mat)

    # Rear Camp Barricades (ISM-backed)
    bar_xforms = []
    for bx, by in [(-2400.0, 31800.0), (2400.0, 31800.0), (-4200.0, 34400.0), (4200.0, 34400.0), (0.0, 38800.0)]:
        bar_xforms.append(make_transform(unreal.Vector(bx, by, 85.0), unreal.Vector(6.0, 1.0, 1.7)))
    spawn_ism_batch(
        actor_sub,
        "DongZhuoCampBarricades_ISM",
        cube_mesh,
        timber_mat,
        bar_xforms,
        enable_collision=True,
        cast_shadow=True,
        end_cull_distance_cm=0,
    )

    # Braziers & Banners
    for idx, (bx, by) in enumerate([
        (-1600.0, 32600.0), (1600.0, 32600.0),
        (-1800.0, 35600.0), (1800.0, 35600.0),
    ], start=1):
        spawn_brazier(actor_sub, f"DongZhuoCamp_Brazier_{idx:02d}", bx, by, 260.0, 1200.0, 1800.0, cyl_mesh, cone_mesh, stone_mat, banner_mat)
        spawn_war_banner(actor_sub, f"DongZhuoCamp_Banner_{idx:02d}", bx * 1.15, by, 0.0, 1.6, cyl_mesh, cube_mesh, timber_mat, banner_mat)

    # DongZhuoCampSpawner (BP_ArmySpawner)
    dz_spawner = actor_sub.spawn_actor_from_class(
        bps["BP_ArmySpawner"].generated_class(),
        unreal.Vector(0.0, 34000.0, 100.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0),
    )
    dz_spawner.set_actor_label("DongZhuoCampSpawner")
    try_set_prop(dz_spawner, "b_spawn_allies", False)
    try_set_prop(dz_spawner, "max_spawns_per_frame", 6)
    try_set_prop(dz_spawner, "spawn_radius_cm", 1650.0)
    tag_autogen(dz_spawner)

    return dz_spawner


def _point_to_segment_dist(px: float, py: float, ax: float, ay: float, bx: float, by: float) -> float:
    vx = bx - ax
    vy = by - ay
    wx = px - ax
    wy = py - ay
    seg_len_sq = vx * vx + vy * vy
    if seg_len_sq <= 1e-6:
        return math.hypot(wx, wy)
    t = max(0.0, min(1.0, (wx * vx + wy * vy) / seg_len_sq))
    cx = ax + t * vx
    cy = ay + t * vy
    return math.hypot(px - cx, py - cy)


def _is_in_combat_or_road_clear_zone(x: float, y: float, road_half_width: float = 2200.0) -> bool:
    """Return True if (x, y) overlaps any road, camp, outpost, arena, wall, or combat hub."""
    # Main War Road (24m wide + safety margin)
    if abs(x) < road_half_width and -37000.0 <= y <= 39000.0:
        return True
    # West & East Outpost Branch Roads (12m wide + margin)
    if _point_to_segment_dist(x, y, 0.0, 4000.0, -18000.0, 6000.0) < 1350.0:
        return True
    if _point_to_segment_dist(x, y, 0.0, 4000.0, 18000.0, 6000.0) < 1350.0:
        return True
    # Zone 1: South Coalition Camp
    if abs(x) < 9200.0 and -37000.0 <= y <= -21600.0:
        return True
    # Zone 2: Central Battlefield Clash Hub
    if math.hypot(x, y - 2000.0) < 4200.0:
        return True
    # Zone 3: West & East Enemy Outposts
    if math.hypot(x + 18000.0, y - 6000.0) < 3400.0:
        return True
    if math.hypot(x - 18000.0, y - 6000.0) < 3400.0:
        return True
    # Zone 4: Lu Bu 100m Boss Arena
    if abs(x) < 5800.0 and 17200.0 <= y <= 28800.0:
        return True
    # Zone 5: Northern Fortress Wall corridor
    if 27500.0 <= y <= 30800.0 and abs(x) < 31000.0:
        return True
    # Zone 6: Rear Dong Zhuo Camp
    if abs(x) < 7600.0 and 30800.0 <= y <= 40000.0:
        return True
    return False


def build_natural_battlefield_scatter(actor_sub, assets):
    """
    True ISM Natural Battlefield Scatter pass (100% tagged AUTO_GEN_TAG):
    - HulaoBattlefieldBoulders_ISM: ~95 weathered granite boulders along canyon bases & flanks
      (EndCullDistanceCm = 32000, bCastShadow = False, bEnableCollision = True, clear of roads/hubs).
    - HulaoDryBrushTufts_ISM: ~110 earthy olive-ochre dry brush/shrub clusters along road verges
      & outpost edges (bEnableCollision = False, bCastShadow = False, EndCullDistanceCm = 24000).
    """
    boulder_mesh = assets.get("Sphere") or assets["Cube"]
    brush_mesh = assets.get("Cone") or assets.get("Sphere") or assets["Cube"]
    stone_mat = assets["M_Camp_Stone"]
    brush_mat = ensure_dry_brush_material(assets)

    rng = random.Random(20260522)

    # 1. HulaoBattlefieldBoulders_ISM (95 scattered granite boulders along canyon bases & flanks)
    boulder_xforms = []
    attempts = 0
    while len(boulder_xforms) < 95 and attempts < 2000:
        attempts += 1
        side = -1.0 if (attempts % 2 == 0) else 1.0
        # 60% along canyon cliff bases, 40% across mid-valley flanks
        if (attempts % 5) < 3:
            bx = side * rng.uniform(21500.0, 31200.0)
            by = rng.uniform(-37500.0, 36500.0)
        else:
            bx = side * rng.uniform(6200.0, 21500.0)
            by = rng.uniform(-24500.0, 26500.0)

        if _is_in_combat_or_road_clear_zone(bx, by):
            continue

        sx = rng.uniform(2.2, 6.4)
        sy = rng.uniform(1.8, 5.6)
        sz = rng.uniform(1.3, 4.1)
        bz = sz * 26.0
        rot = unreal.Rotator(
            roll=rng.uniform(-18.0, 18.0),
            pitch=rng.uniform(-16.0, 16.0),
            yaw=rng.uniform(0.0, 360.0),
        )
        boulder_xforms.append(
            make_transform(
                unreal.Vector(bx, by, bz),
                unreal.Vector(sx, sy, sz),
                rot,
            )
        )

    spawn_ism_batch(
        actor_sub,
        "HulaoBattlefieldBoulders_ISM",
        boulder_mesh,
        stone_mat,
        boulder_xforms,
        enable_collision=True,
        cast_shadow=False,
        end_cull_distance_cm=32000,
    )

    # 2. HulaoDryBrushTufts_ISM (110 olive-ochre dry grass/shrub clusters along road verges & outpost edges)
    brush_xforms = []

    # 56 tufts along Main War Road verges (West & East edges at X = +-1350..+-2150)
    for i in range(56):
        side = -1.0 if (i % 2 == 0) else 1.0
        by = -34500.0 + (i * 1120.0) + rng.uniform(-280.0, 280.0)
        # Skip Lu Bu Arena plaza & Fortress Wall gateway
        if 17600.0 <= by <= 30600.0:
            by = -20500.0 + ((i * 893) % 36000)
        bx = side * rng.uniform(1380.0, 2150.0)
        sx = rng.uniform(1.5, 3.1)
        sy = rng.uniform(1.5, 3.1)
        sz = rng.uniform(0.65, 1.35)
        brush_xforms.append(
            make_transform(
                unreal.Vector(bx, by, sz * 32.0),
                unreal.Vector(sx, sy, sz),
                unreal.Rotator(
                    roll=rng.uniform(-9.0, 9.0),
                    pitch=rng.uniform(-9.0, 9.0),
                    yaw=rng.uniform(0.0, 360.0),
                ),
            )
        )

    # 24 tufts along West & East Outpost Branch Road verges
    for side in (-1.0, 1.0):
        for i in range(12):
            t = 0.14 + (i / 12.0) * 0.72 + rng.uniform(-0.02, 0.02)
            base_x = side * (18000.0 * t)
            base_y = 4000.0 + 2000.0 * t
            verge_sign = -1.0 if (i % 2 == 0) else 1.0
            by = base_y + verge_sign * rng.uniform(760.0, 1220.0)
            bx = base_x + rng.uniform(-220.0, 220.0)
            sx = rng.uniform(1.6, 3.0)
            sy = rng.uniform(1.6, 3.0)
            sz = rng.uniform(0.65, 1.30)
            brush_xforms.append(
                make_transform(
                    unreal.Vector(bx, by, sz * 32.0),
                    unreal.Vector(sx, sy, sz),
                    unreal.Rotator(
                        roll=rng.uniform(-8.0, 8.0),
                        pitch=rng.uniform(-8.0, 8.0),
                        yaw=rng.uniform(0.0, 360.0),
                    ),
                )
            )

    # 30 tufts around West & East Outpost outer perimeter edges (15 each)
    for ox in (-18000.0, 18000.0):
        oy = 6000.0
        for i in range(15):
            ang = (2.0 * math.pi * i) / 15.0 + rng.uniform(-0.14, 0.14)
            rad = rng.uniform(2750.0, 3850.0)
            bx = ox + math.cos(ang) * rad
            by = oy + math.sin(ang) * rad
            sx = rng.uniform(1.7, 3.4)
            sy = rng.uniform(1.7, 3.4)
            sz = rng.uniform(0.75, 1.45)
            brush_xforms.append(
                make_transform(
                    unreal.Vector(bx, by, sz * 34.0),
                    unreal.Vector(sx, sy, sz),
                    unreal.Rotator(
                        roll=rng.uniform(-10.0, 10.0),
                        pitch=rng.uniform(-10.0, 10.0),
                        yaw=rng.uniform(0.0, 360.0),
                    ),
                )
            )

    spawn_ism_batch(
        actor_sub,
        "HulaoDryBrushTufts_ISM",
        brush_mesh,
        brush_mat,
        brush_xforms,
        enable_collision=False,
        cast_shadow=False,
        end_cull_distance_cm=24000,
    )


def _append_war_banner_instance(flag_xforms, pole_xforms, x: float, y: float, z_base: float, flag_side_sign: float, height_scale: float = 1.0):
    """Append a tall Han-dynasty war banner (pole + horizontal crossbar + vertical pennant) into ISM lists."""
    pole_h = 620.0 * height_scale
    pole_xforms.append(
        make_transform(
            unreal.Vector(x, y, z_base + pole_h * 0.5),
            unreal.Vector(0.18 * height_scale, 0.18 * height_scale, pole_h / 100.0),
        )
    )
    pole_xforms.append(
        make_transform(
            unreal.Vector(x + flag_side_sign * 72.0 * height_scale, y, z_base + pole_h * 0.94),
            unreal.Vector(0.10 * height_scale, 0.10 * height_scale, 1.55 * height_scale),
            unreal.Rotator(roll=0.0, pitch=90.0, yaw=0.0),
        )
    )
    flag_xforms.append(
        make_transform(
            unreal.Vector(x + flag_side_sign * 85.0 * height_scale, y, z_base + pole_h * 0.69),
            unreal.Vector(1.55 * height_scale, 0.08, 3.0 * height_scale),
        )
    )


def _append_cheval_de_frise(xforms, x: float, y: float, yaw_deg: float, length_scale: float = 4.2):
    """Append an angled timber cheval-de-frise (拒马) barricade (spine + 3 X-crossed stake pairs) into an ISM list."""
    rad = math.radians(yaw_deg)
    cos_y = math.cos(rad)
    sin_y = math.sin(rad)

    xforms.append(
        make_transform(
            unreal.Vector(x, y, 78.0),
            unreal.Vector(length_scale, 0.34, 0.34),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw_deg),
        )
    )
    for local_offset in (-135.0, 0.0, 135.0):
        sx = x + local_offset * cos_y
        sy = y + local_offset * sin_y
        for roll_deg in (42.0, -42.0):
            xforms.append(
                make_transform(
                    unreal.Vector(sx, sy, 82.0),
                    unreal.Vector(0.22, 0.22, 2.35),
                    unreal.Rotator(roll=roll_deg, pitch=0.0, yaw=yaw_deg),
                )
            )


def _append_tripod_brazier(iron_xforms, ember_xforms, x: float, y: float, z_base: float = 0.0, scale: float = 1.0):
    """Append a dark-iron tripod brazier (3 legs + fire basin) and glowing ember core into ISM lists."""
    for leg_i in range(3):
        ang = (2.0 * math.pi * leg_i) / 3.0
        lx = x + math.cos(ang) * 32.0 * scale
        ly = y + math.sin(ang) * 32.0 * scale
        iron_xforms.append(
            make_transform(
                unreal.Vector(lx, ly, z_base + 76.0 * scale),
                unreal.Vector(0.14 * scale, 0.14 * scale, 1.65 * scale),
                unreal.Rotator(roll=0.0, pitch=14.0, yaw=math.degrees(ang)),
            )
        )
    iron_xforms.append(
        make_transform(
            unreal.Vector(x, y, z_base + 150.0 * scale),
            unreal.Vector(1.18 * scale, 1.18 * scale, 0.42 * scale),
        )
    )
    ember_xforms.append(
        make_transform(
            unreal.Vector(x, y, z_base + 188.0 * scale),
            unreal.Vector(0.92 * scale, 0.92 * scale, 0.78 * scale),
        )
    )


def build_epic_siege_atmosphere_props(actor_sub, assets):
    """
    Sprint 24 Epic Visual & Siege Atmosphere Polish (100% ISM-batched & AUTO_GEN_TAG):
    1. Grand War Banner Forests: HulaoCoalitionBanners_ISM (cobalt/gold) + HulaoDongZhuoBanners_ISM (crimson/black)
    2. Epic Siege Battlefield Props: HulaoSiegeBarricades_ISM (cheval-de-frise / 拒马)
       + HulaoSiegeBraziers_ISM (dark-iron tripod braziers with glowing ember cores)
       + 6 warm amber PointLights at Gatehouse Archway & Lu Bu Arena entrance.
    """
    cube_mesh = assets["Cube"]
    cyl_mesh = assets["Cylinder"]
    cone_mesh = assets.get("Cone") or assets.get("Sphere") or cyl_mesh
    timber_mat = assets["M_Camp_Timber"]

    cobalt_mat = ensure_tinted_material(assets, "MI_Hulao_CoalitionCobalt", (0.10, 0.24, 0.62, 1.0), "M_Camp_BannerRed")
    gold_mat = ensure_tinted_material(assets, "MI_Hulao_CoalitionGold", (0.82, 0.64, 0.18, 1.0), "M_Camp_Timber")
    crimson_mat = ensure_tinted_material(assets, "MI_Hulao_DongZhuoCrimson", (0.58, 0.06, 0.06, 1.0), "M_Camp_BannerRed")
    dark_iron_mat = ensure_tinted_material(assets, "MI_Hulao_DarkIron", (0.09, 0.09, 0.11, 1.0), "M_Camp_Stone")
    ember_mat = ensure_tinted_material(assets, "MI_Hulao_EmberGlow", (1.0, 0.36, 0.06, 1.0), "M_Camp_BannerRed")

    # ------------------------------------------------------------------
    # 1. Grand War Banner Forests (bCastShadow=False, bEnableCollision=False, EndCullDistanceCm=35000)
    # ------------------------------------------------------------------
    coalition_flags = []
    coalition_poles = []
    # South Coalition Camp war road edges (Y = -28000 .. -16000, X = +-1450)
    for by in range(-28000, -15500, 1500):
        _append_war_banner_instance(coalition_flags, coalition_poles, -1450.0, float(by), 0.0, -1.0, 1.15)
        _append_war_banner_instance(coalition_flags, coalition_poles, 1450.0, float(by), 0.0, 1.0, 1.15)

    spawn_ism_batch(
        actor_sub,
        "HulaoCoalitionBanners_ISM",
        cube_mesh,
        cobalt_mat,
        coalition_flags,
        enable_collision=False,
        cast_shadow=False,
        end_cull_distance_cm=35000,
    )
    spawn_ism_batch(
        actor_sub,
        "HulaoCoalitionBanners_GoldPoles_ISM",
        cyl_mesh,
        gold_mat,
        coalition_poles,
        enable_collision=False,
        cast_shadow=False,
        end_cull_distance_cm=35000,
    )

    dong_zhuo_flags = []
    dong_zhuo_poles = []
    # Approach to Lu Bu's Arena (Y = 14000 .. 27000, X = +-1550)
    for by in range(14000, 27500, 1300):
        _append_war_banner_instance(dong_zhuo_flags, dong_zhuo_poles, -1550.0, float(by), 0.0, -1.0, 1.25)
        _append_war_banner_instance(dong_zhuo_flags, dong_zhuo_poles, 1550.0, float(by), 0.0, 1.0, 1.25)

    # Top battlements of the 600m Northern Fortress Wall (Y = 28900, Z = 1050, X = -12000 .. +12000 excluding gatehouse)
    for bx in range(-12000, 12600, 1200):
        if abs(bx) < 1600:
            continue
        side_sign = -1.0 if bx < 0 else 1.0
        _append_war_banner_instance(dong_zhuo_flags, dong_zhuo_poles, float(bx), 28900.0, 1050.0, side_sign, 1.2)

    spawn_ism_batch(
        actor_sub,
        "HulaoDongZhuoBanners_ISM",
        cube_mesh,
        crimson_mat,
        dong_zhuo_flags,
        enable_collision=False,
        cast_shadow=False,
        end_cull_distance_cm=35000,
    )
    spawn_ism_batch(
        actor_sub,
        "HulaoDongZhuoBanners_BlackPoles_ISM",
        cyl_mesh,
        dark_iron_mat,
        dong_zhuo_poles,
        enable_collision=False,
        cast_shadow=False,
        end_cull_distance_cm=35000,
    )

    # ------------------------------------------------------------------
    # 2. Epic Siege Battlefield Props: Cheval-de-Frise (拒马) Barricades
    #    Strictly outside main 24m road & combat hubs
    # ------------------------------------------------------------------
    siege_barricade_xforms = []
    candidate_barricades = [
        # Central Valley clash west & east flanks (Y = -12000 .. +12000, X = +-2600 .. +-7500)
        (-2900.0, -11200.0, 22.0), (2900.0, -11200.0, -22.0),
        (-5400.0, -9600.0, 16.0), (5400.0, -9600.0, -16.0),
        (-3200.0, -6400.0, 28.0), (3200.0, -6400.0, -28.0),
        (-6600.0, -4800.0, 14.0), (6600.0, -4800.0, -14.0),
        (-5200.0, -1400.0, 34.0), (5200.0, -1400.0, -34.0),
        (-7100.0, 1800.0, 18.0), (7100.0, 1800.0, -18.0),
        (-5600.0, 6800.0, -24.0), (5600.0, 6800.0, 24.0),
        (-3400.0, 8600.0, -18.0), (3400.0, 8600.0, 18.0),
        (-6800.0, 10600.0, -12.0), (6800.0, 10600.0, 12.0),
        (-3100.0, 11800.0, -26.0), (3100.0, 11800.0, 26.0),
        # Outpost approach flanks (strictly clear of branch roads & outpost hubs)
        (-7400.0, 2900.0, 20.0), (7400.0, 2900.0, -20.0),
        (-10200.0, 7400.0, -18.0), (10200.0, 7400.0, 18.0),
        (-12600.0, 3400.0, 24.0), (12600.0, 3400.0, -24.0),
        (-13800.0, 8100.0, -22.0), (13800.0, 8100.0, 22.0),
    ]
    for bx, by, byaw in candidate_barricades:
        if _is_in_combat_or_road_clear_zone(bx, by, road_half_width=2400.0):
            continue
        _append_cheval_de_frise(siege_barricade_xforms, bx, by, byaw)

    spawn_ism_batch(
        actor_sub,
        "HulaoSiegeBarricades_ISM",
        cube_mesh,
        timber_mat,
        siege_barricade_xforms,
        enable_collision=True,
        cast_shadow=False,
        end_cull_distance_cm=28000,
    )

    # ------------------------------------------------------------------
    # 3. Epic Siege Braziers (ISM dark-iron tripod + glowing ember cores)
    #    + 6 warm amber PointLights at Lu Bu Arena entrance & Gatehouse Archway
    # ------------------------------------------------------------------
    brazier_iron_xforms = []
    brazier_ember_xforms = []
    siege_brazier_locs = [
        # Lining Lu Bu Arena entrance avenue
        (-1550.0, 17800.0, 1.05), (1550.0, 17800.0, 1.05),
        (-2350.0, 18400.0, 1.0), (2350.0, 18400.0, 1.0),
        (-1550.0, 19800.0, 1.05), (1550.0, 19800.0, 1.05),
        # Framing the 14m Hulao Main Gate archway
        (-1050.0, 28450.0, 1.15), (1050.0, 28450.0, 1.15),
        (-1750.0, 28450.0, 1.05), (1750.0, 28450.0, 1.05),
        (-1050.0, 29550.0, 1.10), (1050.0, 29550.0, 1.10),
    ]
    for bx, by, bscale in siege_brazier_locs:
        _append_tripod_brazier(brazier_iron_xforms, brazier_ember_xforms, bx, by, 0.0, bscale)

    spawn_ism_batch(
        actor_sub,
        "HulaoSiegeBraziers_ISM",
        cyl_mesh,
        dark_iron_mat,
        brazier_iron_xforms,
        enable_collision=False,
        cast_shadow=False,
        end_cull_distance_cm=30000,
    )
    spawn_ism_batch(
        actor_sub,
        "HulaoSiegeBraziers_Embers_ISM",
        cone_mesh,
        ember_mat,
        brazier_ember_xforms,
        enable_collision=False,
        cast_shadow=False,
        end_cull_distance_cm=30000,
    )

    amber_lights = [
        ("LuBuEntrance_SiegeBrazierLight_SW", -1550.0, 17800.0, 275.0),
        ("LuBuEntrance_SiegeBrazierLight_SE", 1550.0, 17800.0, 275.0),
        ("LuBuEntrance_SiegeBrazierLight_NW", -1550.0, 19800.0, 275.0),
        ("LuBuEntrance_SiegeBrazierLight_NE", 1550.0, 19800.0, 275.0),
        ("HulaoGateArch_SiegeBrazierLight_W", -1050.0, 28450.0, 310.0),
        ("HulaoGateArch_SiegeBrazierLight_E", 1050.0, 28450.0, 310.0),
    ]
    for light_label, lx, ly, lz in amber_lights:
        light = actor_sub.spawn_actor_from_class(
            unreal.PointLight,
            unreal.Vector(lx, ly, lz),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
        )
        light.set_actor_label(light_label)
        plc = light.point_light_component
        plc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        plc.set_light_color(unreal.LinearColor(1.0, 0.48, 0.14, 1.0))
        plc.set_intensity(950.0)
        plc.set_editor_property("attenuation_radius", 1800.0)
        plc.set_editor_property("cast_shadows", False)
        tag_autogen(light)


def build_lighting_navmesh_and_wiring(actor_sub, assets, bps, refs):
    # ------------------------------------------------------------------
    # BP_BattlefieldManager wired to all zones, outposts, gate & spawners
    # ------------------------------------------------------------------
    mgr = actor_sub.spawn_actor_from_class(
        bps["BP_BattlefieldManager"].generated_class(),
        unreal.Vector(0.0, 2000.0, 200.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    mgr.set_actor_label("HulaoBattlefieldManager")
    tag_autogen(mgr)

    wired_props = []
    for prop_name, ref_actor in refs.items():
        if try_set_prop(mgr, prop_name, ref_actor):
            wired_props.append(prop_name)
    unreal.log(f"[build_hulao_grand_pass] HulaoBattlefieldManager wired properties: {', '.join(wired_props) if wired_props else 'pending C++ compile'}")

    # ------------------------------------------------------------------
    # NavMeshBoundsVolume covering 640m x 840m (scale 320 x 420 x 40 at (0, 2000, 500))
    # ------------------------------------------------------------------
    nav = actor_sub.spawn_actor_from_class(
        unreal.NavMeshBoundsVolume,
        unreal.Vector(0.0, 2000.0, 500.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    nav.set_actor_label("HulaoGrandNavMesh")
    nav.set_actor_scale3d(unreal.Vector(320.0, 420.0, 40.0))
    tag_autogen(nav)

    # ------------------------------------------------------------------
    # Calibrated Sunset Lighting (100% MOVABLE -> zero unbuilt lighting)
    # ------------------------------------------------------------------
    sunset = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 2000.0, 2500.0),
        unreal.Rotator(roll=0.0, pitch=-18.0, yaw=155.0),
    )
    sunset.set_actor_label("SunsetLight")
    sunset.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sunset.light_component.set_editor_property("atmosphere_sun_light", True)
    sunset.light_component.set_editor_property("atmosphere_sun_light_index", 0)
    sunset.light_component.set_intensity(2.6)
    sunset.light_component.set_light_color(unreal.LinearColor(1.0, 0.56, 0.28, 1.0))
    tag_autogen(sunset)

    sky_atmo = actor_sub.spawn_actor_from_class(
        unreal.SkyAtmosphere,
        unreal.Vector(0.0, 0.0, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    sky_atmo.set_actor_label("SkyAtmosphere")
    tag_autogen(sky_atmo)

    sky_light = actor_sub.spawn_actor_from_class(
        unreal.SkyLight,
        unreal.Vector(0.0, 2000.0, 1200.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    sky_light.set_actor_label("SkyLight")
    sky_light.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_intensity(0.40)
    sky_light.light_component.set_light_color(unreal.LinearColor(0.85, 0.52, 0.36, 1.0))
    sky_light.light_component.set_editor_property("lower_hemisphere_is_black", False)
    sky_light.light_component.set_editor_property("lower_hemisphere_color", unreal.LinearColor(0.85, 0.52, 0.36, 1.0))
    tag_autogen(sky_light)

    height_fog = actor_sub.spawn_actor_from_class(
        unreal.ExponentialHeightFog,
        unreal.Vector(0.0, 0.0, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    height_fog.set_actor_label("HulaoGrandSunsetFog")
    height_fog.component.set_editor_property("fog_density", 0.0025)
    try:
        height_fog.component.set_editor_property(
            "fog_inscattering_luminance", unreal.LinearColor(0.45, 0.22, 0.14, 1.0)
        )
    except Exception:
        pass
    tag_autogen(height_fog)

    ppv = actor_sub.spawn_actor_from_class(
        unreal.PostProcessVolume,
        unreal.Vector(0.0, 2000.0, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    ppv.set_actor_label("HulaoGrandPostProcess")
    ppv.set_editor_property("unbound", True)
    pp_settings = ppv.get_editor_property("settings")
    for prop_name, prop_val in [
        ("override_auto_exposure_min_brightness", True),
        ("auto_exposure_min_brightness", 1.0),
        ("override_auto_exposure_max_brightness", True),
        ("auto_exposure_max_brightness", 1.0),
        ("override_auto_exposure_bias", True),
        ("auto_exposure_bias", -1.30),
        ("override_bloom_intensity", True),
        ("bloom_intensity", 0.25),
    ]:
        try_set_prop(pp_settings, prop_name, prop_val)
    ppv.set_editor_property("settings", pp_settings)
    tag_autogen(ppv)

    # Multi-Zone Dynamic Battlefield Atmosphere (3 epic focal zones)
    atmo_cls = load_class_safe("/Script/Poying.PoyingBattleAtmosphereActor")
    if atmo_cls is not None:
        atmo_zones = [
            ("BattleAtmosphere_CentralValley", unreal.Vector(0.0, 0.0, 50.0), 40),
            ("BattleAtmosphere_LuBuArena", unreal.Vector(0.0, 23000.0, 50.0), 44),
            ("BattleAtmosphere_MainGatehouse", unreal.Vector(0.0, 29000.0, 250.0), 44),
        ]
        for atmo_label, atmo_loc, ember_cnt in atmo_zones:
            atmo_actor = actor_sub.spawn_actor_from_class(
                atmo_cls,
                atmo_loc,
                unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
            )
            atmo_actor.set_actor_label(atmo_label)
            try_set_prop(atmo_actor, "ember_count", ember_cnt)
            tag_autogen(atmo_actor)
        unreal.log("[build_hulao_grand_pass] Spawned 3 BattleAtmosphere focal zone actors.")
    else:
        unreal.log_warning(
            "[build_hulao_grand_pass] /Script/Poying.PoyingBattleAtmosphereActor not available; skipping multi-zone atmosphere actors."
        )


def log_missing_asset_inventory():
    inventory = [
        "1. Landscape Heightmap & Weightmap Layers (currently 1000m x 1000m M_Camp_Earth ground plane)",
        "2. Modular Han-Dynasty Fortress Wall / Crenellation / Gatehouse Static Meshes (currently BasicShapes + M_Camp_Stone/M_Camp_Timber)",
        "3. Sculpted Canyon Cliff & Distant Mountain Peak Static Meshes (currently ISM BasicShapes + M_Camp_Stone/M_Camp_Earth)",
        "4. Cloth-Simulated Coalition / Dong Zhuo / Lu Bu War Banner Meshes & Emblems (currently M_Camp_BannerRed + wind animation)",
        "5. Bespoke Lu Bu Boss Skeletal Mesh, Red Hare Mount & Sky Piercer Halberd (currently BP_Enemy_General)",
        "6. Niagara Battlefield Dust, Arrow Volley & Brazier Fire/Smoke VFX (currently PointLights + BattleAtmosphere embers)",
    ]
    unreal.log("========== [L_HulaoPass Missing Asset Inventory] ==========")
    for line in inventory:
        unreal.log(f"  {line}")
    unreal.log("===========================================================")


def build_hulao_grand_pass_level(assets, bps):
    ensure_dir(MAP_DIR)

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    # Step B: Idempotent, Non-Destructive Level Open/Create
    if EDITOR_ASSET.does_asset_exist(MAP_PATH):
        level_sub.load_level(MAP_PATH)
        all_actors = list(actor_sub.get_all_level_actors())
        removed = 0
        preserved = 0
        for act in all_actors:
            if has_autogen_tag(act):
                actor_sub.destroy_actor(act)
                removed += 1
            else:
                preserved += 1
        unreal.log(
            f"[build_hulao_grand_pass] Non-destructive rebuild of {MAP_PATH}: "
            f"removed {removed} '{AUTO_GEN_TAG}' actors, preserved {preserved} hand-placed actors."
        )
    else:
        level_sub.new_level(MAP_PATH)
        unreal.log(f"[build_hulao_grand_pass] Created new level {MAP_PATH}.")

    # Step C: Build 1000m x 1000m Valley & 600m x 800m Six-Zone Battlefield
    build_valley_and_roads(actor_sub, assets)
    build_canyon_cliffs_and_peaks(actor_sub, assets)

    ally_south_spawner = build_zone1_south_coalition_camp(actor_sub, assets, bps)
    central_enemy_spawner = build_zone2_central_battlefield(actor_sub, assets, bps)
    west_outpost, east_outpost, west_outpost_spawner, east_outpost_spawner = build_zone3_enemy_outposts(actor_sub, assets, bps)
    build_zone4_lubu_boss_arena(actor_sub, assets)
    hulao_main_gate = build_zone5_northern_fortress_wall_and_keep(actor_sub, assets, bps)
    dong_zhuo_camp_spawner = build_zone6_rear_dong_zhuo_camp(actor_sub, assets, bps)
    build_natural_battlefield_scatter(actor_sub, assets)
    build_epic_siege_atmosphere_props(actor_sub, assets)

    build_lighting_navmesh_and_wiring(
        actor_sub,
        assets,
        bps,
        {
            "west_outpost": west_outpost,
            "east_outpost": east_outpost,
            "hulao_main_gate": hulao_main_gate,
            "ally_south_spawner": ally_south_spawner,
            "central_enemy_spawner": central_enemy_spawner,
            "west_outpost_spawner": west_outpost_spawner,
            "east_outpost_spawner": east_outpost_spawner,
            "dong_zhuo_camp_spawner": dong_zhuo_camp_spawner,
        },
    )

    # WorldSettings: default_game_mode & force_no_precomputed_lighting
    unreal_editor_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = unreal_editor_sub.get_editor_world()
    if world:
        ws = world.get_world_settings()
        ws.set_editor_property("default_game_mode", assets["BP_PoyingGameMode"].generated_class())
        ws.set_editor_property("force_no_precomputed_lighting", True)

    level_sub.save_current_level()
    log_missing_asset_inventory()
    unreal.log("[build_hulao_grand_pass] L_HulaoPass Grand Battle of Hulao Pass (600m x 800m) built and saved!")


def main():
    assets = load_existing_assets()
    bps = ensure_hulao_blueprints(assets)
    build_hulao_grand_pass_level(assets, bps)


if __name__ == "__main__":
    main()
