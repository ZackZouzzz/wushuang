import math
import unreal


ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET = unreal.EditorAssetLibrary

MAP_DIR = "/Game/Poying/Maps"
MAP_PATH = f"{MAP_DIR}/L_TitleCamp"
MAT_DIR = "/Game/Poying/Materials/TitleCamp"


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


def create_solid_material(name: str, rgb, roughness: float = 0.85, emissive_boost: float = 0.0, fallback=None):
    ensure_dir(MAT_DIR)
    full_path = f"{MAT_DIR}/{name}"
    if EDITOR_ASSET.does_asset_exist(full_path):
        loaded = EDITOR_ASSET.load_asset(full_path)
        if loaded is not None:
            return loaded

    try:
        factory = unreal.MaterialFactoryNew()
        mat = ASSET_TOOLS.create_asset(name, MAT_DIR, unreal.Material, factory)
        if mat is None:
            return fallback

        mel = unreal.MaterialEditingLibrary
        color_expr = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, -100)
        color_expr.set_editor_property("constant", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        mel.connect_material_property(color_expr, "", unreal.MaterialProperty.MP_BASE_COLOR)

        rough_expr = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 100)
        rough_expr.set_editor_property("r", roughness)
        mel.connect_material_property(rough_expr, "", unreal.MaterialProperty.MP_ROUGHNESS)

        if emissive_boost > 0.0:
            emissive_expr = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, 260)
            emissive_expr.set_editor_property(
                "constant",
                unreal.LinearColor(rgb[0] * emissive_boost, rgb[1] * emissive_boost, rgb[2] * emissive_boost, 1.0),
            )
            mel.connect_material_property(emissive_expr, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

        mel.recompile_material(mat)
        EDITOR_ASSET.save_loaded_asset(mat)
        return mat
    except Exception as exc:
        unreal.log_warning(f"[build_title_camp] Could not create material {name}, using fallback: {exc}")
        return fallback


def spawn_static_shape(actor_sub, label: str, location, scale, mesh, material=None, rotation=None):
    rot = rotation if rotation is not None else unreal.Rotator(0.0, 0.0, 0.0)
    actor = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, location, rot)
    actor.set_actor_label(label)
    smc = actor.static_mesh_component
    smc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    if mesh:
        smc.set_static_mesh(mesh)
    if material:
        smc.set_material(0, material)
    actor.set_actor_scale3d(scale)
    return actor


def spawn_campfire(actor_sub, prefix: str, center_xy, cube_mesh, cyl_mesh, sphere_mesh, timber_mat, ember_mat, stone_mat):
    cx, cy = center_xy

    # Stone ring around campfire
    for idx in range(8):
        angle = (2.0 * math.pi * idx) / 8.0
        sx = cx + math.cos(angle) * 62.0
        sy = cy + math.sin(angle) * 62.0
        spawn_static_shape(
            actor_sub,
            f"{prefix}_Stone_{idx}",
            unreal.Vector(sx, sy, 12.0),
            unreal.Vector(0.28, 0.24, 0.24),
            sphere_mesh if sphere_mesh else cube_mesh,
            stone_mat,
            unreal.Rotator(0.0, 0.0, math.degrees(angle)),
        )

    # Crossed campfire timber logs
    for idx, yaw in enumerate([20.0, 80.0, 140.0]):
        spawn_static_shape(
            actor_sub,
            f"{prefix}_Log_{idx}",
            unreal.Vector(cx, cy, 24.0),
            unreal.Vector(0.14, 0.14, 0.95),
            cyl_mesh,
            timber_mat,
            unreal.Rotator(roll=0.0, pitch=72.0, yaw=yaw),
        )

    # Glowing ember heart
    spawn_static_shape(
        actor_sub,
        f"{prefix}_EmberCore",
        unreal.Vector(cx, cy, 22.0),
        unreal.Vector(0.45, 0.45, 0.32),
        sphere_mesh if sphere_mesh else cube_mesh,
        ember_mat,
    )

    # Warm movable PointLight (no shadow casting for crisp 60 FPS)
    fire_light = actor_sub.spawn_actor_from_class(unreal.PointLight, unreal.Vector(cx, cy, 95.0))
    fire_light.set_actor_label(f"{prefix}_Light")
    plc = fire_light.point_light_component
    plc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    plc.set_light_color(unreal.LinearColor(1.0, 0.45, 0.12, 1.0))
    plc.set_intensity(900.0)
    plc.set_editor_property("attenuation_radius", 1100.0)
    plc.set_editor_property("cast_shadows", False)


def build_title_camp_map():
    ensure_dir(MAP_DIR)

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if EDITOR_ASSET.does_asset_exist(MAP_PATH):
        EDITOR_ASSET.delete_asset(MAP_PATH)

    level_sub.new_level(MAP_PATH)

    cube_mesh = require_asset("/Engine/BasicShapes/Cube.Cube")
    cyl_mesh = require_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    cone_mesh = EDITOR_ASSET.load_asset("/Engine/BasicShapes/Cone.Cone")
    sphere_mesh = EDITOR_ASSET.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    grid_mat = EDITOR_ASSET.load_asset("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial")

    earth_mat = create_solid_material("M_TitleEarth", (0.14, 0.10, 0.07), roughness=0.95, fallback=grid_mat)
    timber_mat = create_solid_material("M_TitleTimber", (0.15, 0.09, 0.05), roughness=0.90, fallback=grid_mat)
    stone_mat = create_solid_material("M_TitleStone", (0.20, 0.18, 0.16), roughness=0.92, fallback=grid_mat)
    crimson_mat = create_solid_material("M_TitleCrimsonBanner", (0.58, 0.05, 0.05), roughness=0.78, fallback=grid_mat)
    gold_mat = create_solid_material("M_TitleGoldAccent", (0.76, 0.56, 0.18), roughness=0.38, fallback=grid_mat)
    ember_mat = create_solid_material("M_TitleEmber", (1.0, 0.36, 0.06), roughness=0.5, emissive_boost=8.0, fallback=grid_mat)

    # ------------------------------------------------------------------
    # Earthen camp ground floor (top surface at Z = 0)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "TitleCampFloor",
        unreal.Vector(600.0, 100.0, -50.0),
        unreal.Vector(48.0, 48.0, 1.0),
        cube_mesh,
        earth_mat,
    )

    # ------------------------------------------------------------------
    # Foreground & Midground Campfires (warm golden-dusk focal points)
    # ------------------------------------------------------------------
    spawn_campfire(
        actor_sub,
        "Campfire_Main",
        (110.0, 170.0),
        cube_mesh,
        cyl_mesh,
        sphere_mesh,
        timber_mat,
        ember_mat,
        stone_mat,
    )
    spawn_campfire(
        actor_sub,
        "Campfire_GateSide",
        (560.0, -40.0),
        cube_mesh,
        cyl_mesh,
        sphere_mesh,
        timber_mat,
        ember_mat,
        stone_mat,
    )

    # ------------------------------------------------------------------
    # Crimson War Banner (right-of-center silhouette catching firelight)
    # ------------------------------------------------------------------
    banner_x, banner_y = 290.0, 340.0
    spawn_static_shape(
        actor_sub,
        "WarBanner_Pole",
        unreal.Vector(banner_x, banner_y, 240.0),
        unreal.Vector(0.16, 0.16, 4.8),
        cyl_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "WarBanner_Finial",
        unreal.Vector(banner_x, banner_y, 490.0),
        unreal.Vector(0.24, 0.24, 0.45),
        cone_mesh if cone_mesh else cube_mesh,
        gold_mat,
    )
    spawn_static_shape(
        actor_sub,
        "WarBanner_Crossbeam",
        unreal.Vector(banner_x, banner_y - 35.0, 445.0),
        unreal.Vector(0.10, 1.35, 0.10),
        cube_mesh,
        gold_mat,
    )
    spawn_static_shape(
        actor_sub,
        "WarBanner_CrimsonCloth",
        unreal.Vector(banner_x, banner_y - 38.0, 315.0),
        unreal.Vector(0.06, 1.15, 2.45),
        cube_mesh,
        crimson_mat,
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=12.0),
    )

    # ------------------------------------------------------------------
    # Camp Gate Silhouettes & Flanking Palisade Walls (X = 820)
    # ------------------------------------------------------------------
    gate_x = 820.0
    for label, gy in [("CampGate_Pillar_Left", -60.0), ("CampGate_Pillar_Right", 340.0)]:
        spawn_static_shape(
            actor_sub,
            label,
            unreal.Vector(gate_x, gy, 240.0),
            unreal.Vector(0.95, 0.95, 4.8),
            cube_mesh,
            timber_mat,
        )
        # Gate brazier light on each pillar
        brazier = actor_sub.spawn_actor_from_class(unreal.PointLight, unreal.Vector(gate_x - 65.0, gy, 255.0))
        brazier.set_actor_label(f"{label}_BrazierLight")
        plc = brazier.point_light_component
        plc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        plc.set_light_color(unreal.LinearColor(1.0, 0.50, 0.15, 1.0))
        plc.set_intensity(900.0)
        plc.set_editor_property("attenuation_radius", 850.0)
        plc.set_editor_property("cast_shadows", False)

    # Overhead gate lintel and pitched roof silhouette
    spawn_static_shape(
        actor_sub,
        "CampGate_Lintel",
        unreal.Vector(gate_x, 140.0, 430.0),
        unreal.Vector(1.3, 5.4, 0.65),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "CampGate_RoofRidge",
        unreal.Vector(gate_x, 140.0, 505.0),
        unreal.Vector(1.8, 6.2, 0.95),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )
    # Slightly ajar timber gate doors
    spawn_static_shape(
        actor_sub,
        "CampGate_Door_Left",
        unreal.Vector(gate_x + 20.0, 45.0, 190.0),
        unreal.Vector(0.28, 1.65, 3.8),
        cube_mesh,
        timber_mat,
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=14.0),
    )
    spawn_static_shape(
        actor_sub,
        "CampGate_Door_Right",
        unreal.Vector(gate_x + 20.0, 235.0, 190.0),
        unreal.Vector(0.28, 1.65, 3.8),
        cube_mesh,
        timber_mat,
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=-18.0),
    )

    # Flanking wooden palisade walls
    spawn_static_shape(
        actor_sub,
        "Palisade_LeftWing",
        unreal.Vector(gate_x + 20.0, -560.0, 175.0),
        unreal.Vector(0.75, 9.2, 3.5),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "Palisade_RightWing",
        unreal.Vector(gate_x + 20.0, 840.0, 175.0),
        unreal.Vector(0.75, 9.2, 3.5),
        cube_mesh,
        timber_mat,
    )

    # Distant camp silhouettes beyond the gate (Watchtower & Commander Tent)
    spawn_static_shape(
        actor_sub,
        "DistantWatchtower_Base",
        unreal.Vector(1360.0, 480.0, 310.0),
        unreal.Vector(1.8, 1.8, 6.2),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "DistantWatchtower_Roof",
        unreal.Vector(1360.0, 480.0, 660.0),
        unreal.Vector(2.8, 2.8, 1.3),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "DistantTent_Canopy",
        unreal.Vector(1420.0, 80.0, 220.0),
        unreal.Vector(4.6, 5.4, 2.4),
        cone_mesh if cone_mesh else cube_mesh,
        stone_mat,
    )

    # ------------------------------------------------------------------
    # CameraActor framing the golden-dusk camp (right-weighted for left menu)
    # ------------------------------------------------------------------
    title_cam = actor_sub.spawn_actor_from_class(
        unreal.CameraActor,
        unreal.Vector(-580.0, -40.0, 185.0),
        unreal.Rotator(roll=0.0, pitch=-4.0, yaw=4.0),
    )
    title_cam.set_actor_label("TitleCamera")

    # ------------------------------------------------------------------
    # Golden-Dusk Lighting (SunLight pitch -18°, SkyAtmosphere, SkyLight, Fog, PPV)
    # ------------------------------------------------------------------
    sun = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 0.0, 800.0),
        unreal.Rotator(roll=0.0, pitch=-18.0, yaw=165.0),
    )
    sun.set_actor_label("SunLight")
    sun.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sun.light_component.set_editor_property("atmosphere_sun_light_index", 0)
    sun.light_component.set_intensity(2.8)
    sun.light_component.set_light_color(unreal.LinearColor(1.0, 0.72, 0.42, 1.0))

    sky_atmo = actor_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    sky_atmo.set_actor_label("SkyAtmosphere")

    sky_light = actor_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0.0, 0.0, 500.0))
    sky_light.set_actor_label("SkyLight")
    sky_light.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_intensity(0.42)
    sky_light.light_component.set_editor_property("lower_hemisphere_is_black", False)
    sky_light.light_component.set_editor_property("lower_hemisphere_color", unreal.LinearColor(0.20, 0.14, 0.10, 1.0))

    height_fog = actor_sub.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 0.0))
    height_fog.set_actor_label("TitleDuskFog")
    height_fog.component.set_editor_property("fog_density", 0.008)

    ppv = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0.0, 0.0, 0.0))
    ppv.set_actor_label("TitlePostProcess")
    ppv.set_editor_property("unbound", True)
    pp_settings = ppv.get_editor_property("settings")
    for prop_name, prop_val in [
        ("override_auto_exposure_min_brightness", True),
        ("auto_exposure_min_brightness", 1.0),
        ("override_auto_exposure_max_brightness", True),
        ("auto_exposure_max_brightness", 1.0),
        ("override_auto_exposure_bias", True),
        ("auto_exposure_bias", -1.2),
        ("override_bloom_intensity", True),
        ("bloom_intensity", 0.25),
    ]:
        try:
            pp_settings.set_editor_property(prop_name, prop_val)
        except Exception as exc:
            unreal.log_warning(f"[build_title_camp] PostProcessSettings property '{prop_name}' skipped: {exc}")
    ppv.set_editor_property("settings", pp_settings)

    # ------------------------------------------------------------------
    # WorldSettings: APoyingTitleGameMode & zero precomputed lighting
    # ------------------------------------------------------------------
    unreal_editor_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = unreal_editor_sub.get_editor_world()
    if world:
        ws = world.get_world_settings()
        ws.set_editor_property("default_game_mode", unreal.PoyingTitleGameMode)
        ws.set_editor_property("force_no_precomputed_lighting", True)

    level_sub.save_current_level()
    unreal.log("[build_title_camp] L_TitleCamp golden-dusk campfire map generated and saved successfully!")


def main():
    build_title_camp_map()


if __name__ == "__main__":
    main()
