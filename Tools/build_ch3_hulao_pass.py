import unreal


EDITOR_ASSET = unreal.EditorAssetLibrary

BP_DIR = "/Game/Poying/Blueprints"
MAT_DIR = "/Game/Poying/Materials"
MAP_DIR = "/Game/Poying/Maps"
MAP_PATH = f"{MAP_DIR}/L_Ch3_HulaoPass"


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


def load_existing_assets():
    return {
        "BP_PoyingGameMode": require_asset(f"{BP_DIR}/BP_PoyingGameMode"),
        "BP_CampGate": require_asset(f"{BP_DIR}/BP_CampGate"),
        "BP_StageDirector": require_asset(f"{BP_DIR}/BP_StageDirector"),
        "M_Camp_Earth": require_asset(f"{MAT_DIR}/M_Camp_Earth"),
        "M_Camp_Timber": require_asset(f"{MAT_DIR}/M_Camp_Timber"),
        "M_Camp_Stone": require_asset(f"{MAT_DIR}/M_Camp_Stone"),
        "M_Camp_BannerRed": require_asset(f"{MAT_DIR}/M_Camp_BannerRed"),
        "M_Camp_TentCanvas": require_asset(f"{MAT_DIR}/M_Camp_TentCanvas"),
    }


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
    return actor


def spawn_arrow_tower(actor_sub, label: str, x: float, y: float, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat):
    # Massive battered stone tower base (height 780cm)
    spawn_static_shape(
        actor_sub,
        f"{label}_StoneBase",
        unreal.Vector(x, y, 390.0),
        unreal.Vector(3.4, 3.4, 7.8),
        cube_mesh,
        stone_mat,
    )
    # Stone parapet collar
    spawn_static_shape(
        actor_sub,
        f"{label}_Parapet",
        unreal.Vector(x, y, 815.0),
        unreal.Vector(3.8, 3.8, 0.7),
        cube_mesh,
        stone_mat,
    )
    # Timber archer pavilion upper story
    spawn_static_shape(
        actor_sub,
        f"{label}_Pavilion",
        unreal.Vector(x, y, 975.0),
        unreal.Vector(2.9, 2.9, 2.5),
        cube_mesh,
        timber_mat,
    )
    # Sweeping fortress watchtower eaves & hipped roof
    spawn_static_shape(
        actor_sub,
        f"{label}_Eaves",
        unreal.Vector(x, y, 1115.0),
        unreal.Vector(4.1, 4.1, 0.45),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_Roof",
        unreal.Vector(x, y, 1215.0),
        unreal.Vector(3.6, 3.6, 1.7),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )
    # Crimson siege pennant atop the arrow tower
    spawn_static_shape(
        actor_sub,
        f"{label}_Banner",
        unreal.Vector(x, y - 160.0, 960.0),
        unreal.Vector(1.1, 0.1, 1.9),
        cube_mesh,
        banner_mat,
    )


def spawn_battlement_banner(actor_sub, label: str, x: float, y: float, z_base: float, inward_sign: float, cyl_mesh, cube_mesh, timber_mat, banner_mat):
    spawn_static_shape(
        actor_sub,
        f"{label}_Pole",
        unreal.Vector(x, y, z_base + 180.0),
        unreal.Vector(0.16, 0.16, 3.6),
        cyl_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_Flag",
        unreal.Vector(x + inward_sign * 65.0, y, z_base + 270.0),
        unreal.Vector(1.2, 0.08, 1.6),
        cube_mesh,
        banner_mat,
    )


def build_ch3_hulao_pass_map(assets):
    ensure_dir(MAP_DIR)

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if EDITOR_ASSET.does_asset_exist(MAP_PATH):
        EDITOR_ASSET.delete_asset(MAP_PATH)

    level_sub.new_level(MAP_PATH)

    cube_mesh = require_asset("/Engine/BasicShapes/Cube.Cube")
    cyl_mesh = require_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    cone_mesh = EDITOR_ASSET.load_asset("/Engine/BasicShapes/Cone.Cone")

    earth_mat = assets["M_Camp_Earth"]
    timber_mat = assets["M_Camp_Timber"]
    stone_mat = assets["M_Camp_Stone"]
    banner_mat = assets["M_Camp_BannerRed"]
    canvas_mat = assets["M_Camp_TentCanvas"]

    # ------------------------------------------------------------------
    # Hulao Pass Fortress Causeway Floor: 34m x 58m (X: -1700..1700, Y: -1100..4700)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "HulaoPass_GroundFloor",
        unreal.Vector(0.0, 1800.0, -50.0),
        unreal.Vector(34.0, 58.0, 1.0),
        cube_mesh,
        earth_mat,
    )

    # Central stone-paved imperial siege causeway down the pass spine
    spawn_static_shape(
        actor_sub,
        "HulaoPass_StoneCauseway",
        unreal.Vector(0.0, 1800.0, -48.0),
        unreal.Vector(6.2, 56.0, 1.0),
        cube_mesh,
        stone_mat,
    )

    # ------------------------------------------------------------------
    # Massive Stone Fortress Walls flanking both sides (X = +-1250, height 750cm)
    # Plus south & north closure walls
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "WestFortressWall",
        unreal.Vector(-1250.0, 1850.0, 375.0),
        unreal.Vector(2.2, 54.0, 7.5),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "EastFortressWall",
        unreal.Vector(1250.0, 1850.0, 375.0),
        unreal.Vector(2.2, 54.0, 7.5),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "SouthPassRampart",
        unreal.Vector(0.0, -850.0, 260.0),
        unreal.Vector(27.2, 1.8, 5.2),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "NorthFortressCurtain",
        unreal.Vector(0.0, 4550.0, 420.0),
        unreal.Vector(27.2, 2.2, 8.4),
        cube_mesh,
        stone_mat,
    )

    # Rhythmic stone battlements / crenellations along the top of both fortress walls (Z = 750..850cm)
    crenel_idx = 0
    for cy in range(-600, 4350, 300):
        crenel_idx += 1
        spawn_static_shape(
            actor_sub,
            f"WestCrenel_{crenel_idx:02d}",
            unreal.Vector(-1175.0, float(cy), 800.0),
            unreal.Vector(0.7, 1.5, 1.0),
            cube_mesh,
            stone_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"EastCrenel_{crenel_idx:02d}",
            unreal.Vector(1175.0, float(cy), 800.0),
            unreal.Vector(0.7, 1.5, 1.0),
            cube_mesh,
            stone_mat,
        )

    # War banners lining both fortress battlements
    banner_ys = [-200.0, 350.0, 1350.0, 1950.0, 3050.0, 3650.0]
    for idx, by in enumerate(banner_ys, start=1):
        spawn_battlement_banner(
            actor_sub,
            f"WestBattlementBanner_{idx:02d}",
            -1180.0,
            by,
            750.0,
            1.0,
            cyl_mesh,
            cube_mesh,
            timber_mat,
            banner_mat,
        )
        spawn_battlement_banner(
            actor_sub,
            f"EastBattlementBanner_{idx:02d}",
            1180.0,
            by,
            750.0,
            -1.0,
            cyl_mesh,
            cube_mesh,
            timber_mat,
            banner_mat,
        )

    # ------------------------------------------------------------------
    # Outer Gate Fortress Wall & Gatehouse at Y = 900 (440cm doorway X: -220..220)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "OuterGateWall_West",
        unreal.Vector(-685.0, 900.0, 290.0),
        unreal.Vector(9.3, 1.6, 5.8),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGateWall_East",
        unreal.Vector(685.0, 900.0, 290.0),
        unreal.Vector(9.3, 1.6, 5.8),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Pillar_W",
        unreal.Vector(-245.0, 900.0, 310.0),
        unreal.Vector(1.05, 1.8, 6.2),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Pillar_E",
        unreal.Vector(245.0, 900.0, 310.0),
        unreal.Vector(1.05, 1.8, 6.2),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Lintel",
        unreal.Vector(0.0, 900.0, 460.0),
        unreal.Vector(6.0, 1.9, 1.1),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Gatehouse",
        unreal.Vector(0.0, 900.0, 615.0),
        unreal.Vector(6.4, 2.2, 2.0),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Roof",
        unreal.Vector(0.0, 900.0, 770.0),
        unreal.Vector(7.4, 3.0, 1.3),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )

    # Flanking Arrow Towers at Outer Gate (Y = 900)
    spawn_arrow_tower(actor_sub, "ArrowTower_Outer_W", -1080.0, 900.0, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat)
    spawn_arrow_tower(actor_sub, "ArrowTower_Outer_E", 1080.0, 900.0, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat)

    # ------------------------------------------------------------------
    # Inner Fortress Wall & Gatehouse at Y = 2500 (460cm doorway X: -230..230)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "InnerGateWall_West",
        unreal.Vector(-690.0, 2500.0, 310.0),
        unreal.Vector(9.2, 1.7, 6.2),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGateWall_East",
        unreal.Vector(690.0, 2500.0, 310.0),
        unreal.Vector(9.2, 1.7, 6.2),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Pillar_W",
        unreal.Vector(-255.0, 2500.0, 325.0),
        unreal.Vector(1.1, 1.85, 6.5),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Pillar_E",
        unreal.Vector(255.0, 2500.0, 325.0),
        unreal.Vector(1.1, 1.85, 6.5),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Lintel",
        unreal.Vector(0.0, 2500.0, 480.0),
        unreal.Vector(6.2, 2.0, 1.15),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Gatehouse",
        unreal.Vector(0.0, 2500.0, 650.0),
        unreal.Vector(6.8, 2.4, 2.2),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Roof",
        unreal.Vector(0.0, 2500.0, 820.0),
        unreal.Vector(7.8, 3.2, 1.4),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )

    # Flanking Arrow Towers at Inner Fortress Gate (Y = 2500)
    spawn_arrow_tower(actor_sub, "ArrowTower_Inner_W", -1080.0, 2500.0, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat)
    spawn_arrow_tower(actor_sub, "ArrowTower_Inner_E", 1080.0, 2500.0, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat)

    # ------------------------------------------------------------------
    # Central Siege Banner Plinth at (0, 1920, 0) for Stage 2 Captain battle
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "HulaoBanner_Plinth",
        unreal.Vector(0.0, 1920.0, 35.0),
        unreal.Vector(2.4, 2.4, 0.7),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoBanner_Pole",
        unreal.Vector(0.0, 1920.0, 330.0),
        unreal.Vector(0.24, 0.24, 5.9),
        cyl_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoBanner_Flag",
        unreal.Vector(90.0, 1920.0, 500.0),
        unreal.Vector(1.6, 0.08, 1.9),
        cube_mesh,
        banner_mat,
    )

    # ------------------------------------------------------------------
    # Grand Hulao Keep Citadel Backdrop at Y = 4250
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_LowerBastion",
        unreal.Vector(0.0, 4250.0, 300.0),
        unreal.Vector(16.0, 4.6, 6.0),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_UpperKeep",
        unreal.Vector(0.0, 4250.0, 760.0),
        unreal.Vector(10.5, 3.6, 3.4),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_LowerEaves",
        unreal.Vector(0.0, 4250.0, 955.0),
        unreal.Vector(12.2, 4.6, 0.5),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_CrownPavilion",
        unreal.Vector(0.0, 4250.0, 1110.0),
        unreal.Vector(6.8, 2.8, 2.6),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_GrandRoof",
        unreal.Vector(0.0, 4250.0, 1340.0),
        unreal.Vector(8.6, 4.0, 2.2),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )
    # War canopy & grand crimson banners fronting the Hulao Keep
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_CommandCanopy",
        unreal.Vector(0.0, 3920.0, 380.0),
        unreal.Vector(7.2, 2.4, 0.35),
        cube_mesh,
        canvas_mat,
    )
    for side_tag, bx in [("W", -480.0), ("E", 480.0)]:
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_BannerPole_{side_tag}",
            unreal.Vector(bx, 3960.0, 300.0),
            unreal.Vector(0.2, 0.2, 5.8),
            cyl_mesh,
            timber_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_BannerFlag_{side_tag}",
            unreal.Vector(bx, 3915.0, 455.0),
            unreal.Vector(0.1, 1.3, 2.1),
            cube_mesh,
            banner_mat,
        )

    # Flanking Citadel Arrow Towers at Y = 4250
    spawn_arrow_tower(actor_sub, "ArrowTower_Keep_W", -980.0, 4250.0, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat)
    spawn_arrow_tower(actor_sub, "ArrowTower_Keep_E", 980.0, 4250.0, cube_mesh, cone_mesh, stone_mat, timber_mat, banner_mat)

    # ------------------------------------------------------------------
    # Camp Gates (rotated yaw=90 so local Y doorway aligns with world X)
    # ------------------------------------------------------------------
    gate_class = assets["BP_CampGate"].generated_class()
    gate_rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0)

    outer_gate = actor_sub.spawn_actor_from_class(gate_class, unreal.Vector(0.0, 900.0, 0.0), gate_rot)
    outer_gate.set_actor_label("OuterCampGate")

    inner_gate = actor_sub.spawn_actor_from_class(gate_class, unreal.Vector(0.0, 2500.0, 0.0), gate_rot)
    inner_gate.set_actor_label("InnerCampGate")

    # ------------------------------------------------------------------
    # Stage Director (wired to OuterCampGate & InnerCampGate)
    # ------------------------------------------------------------------
    director_class = assets["BP_StageDirector"].generated_class()
    director = actor_sub.spawn_actor_from_class(director_class, unreal.Vector(0.0, 0.0, 100.0))
    director.set_actor_label("PoyingStageDirector")
    director.set_editor_property("outer_camp_gate", outer_gate)
    director.set_editor_property("inner_camp_gate", inner_gate)

    # ------------------------------------------------------------------
    # Dramatic Crimson Sunset Fortress Lighting (100% movable -> zero unbuilt lighting)
    # ------------------------------------------------------------------
    sunset = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 1800.0, 950.0),
        unreal.Rotator(roll=0.0, pitch=-18.0, yaw=155.0),
    )
    sunset.set_actor_label("SunsetLight")
    sunset.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sunset.light_component.set_editor_property("atmosphere_sun_light", True)
    sunset.light_component.set_editor_property("atmosphere_sun_light_index", 0)
    sunset.light_component.set_intensity(2.6)
    sunset.light_component.set_light_color(unreal.LinearColor(1.0, 0.56, 0.28, 1.0))

    sky_atmo = actor_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    sky_atmo.set_actor_label("SkyAtmosphere")

    sky_light = actor_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0.0, 1800.0, 500.0))
    sky_light.set_actor_label("SkyLight")
    sky_light.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_intensity(0.40)
    sky_light.light_component.set_light_color(unreal.LinearColor(0.85, 0.52, 0.36, 1.0))
    sky_light.light_component.set_editor_property("lower_hemisphere_is_black", False)
    sky_light.light_component.set_editor_property("lower_hemisphere_color", unreal.LinearColor(0.85, 0.52, 0.36, 1.0))

    height_fog = actor_sub.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 0.0))
    height_fog.set_actor_label("HulaoSunsetHaze")
    height_fog.component.set_editor_property("fog_density", 0.005)
    try:
        height_fog.component.set_editor_property(
            "fog_inscattering_luminance", unreal.LinearColor(0.45, 0.22, 0.14, 1.0)
        )
    except Exception as exc:
        unreal.log_warning(f"[build_ch3_hulao_pass] fog_inscattering_luminance skipped: {exc}")

    ppv = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0.0, 1800.0, 0.0))
    ppv.set_actor_label("HulaoSunsetPostProcess")
    ppv.set_editor_property("unbound", True)
    pp_settings = ppv.get_editor_property("settings")
    pp_applied = []
    for prop_name, prop_val in [
        ("override_auto_exposure_min_brightness", True),
        ("auto_exposure_min_brightness", 1.0),
        ("override_auto_exposure_max_brightness", True),
        ("auto_exposure_max_brightness", 1.0),
        ("override_auto_exposure_bias", True),
        ("auto_exposure_bias", -1.35),
        ("override_bloom_intensity", True),
        ("bloom_intensity", 0.25),
    ]:
        try:
            pp_settings.set_editor_property(prop_name, prop_val)
            pp_applied.append(f"{prop_name}={prop_val}")
        except Exception as exc:
            unreal.log_warning(f"[build_ch3_hulao_pass] PostProcessSettings '{prop_name}' skipped: {exc}")
    ppv.set_editor_property("settings", pp_settings)
    unreal.log(f"[build_ch3_hulao_pass] HulaoSunsetPostProcess settings applied: {', '.join(pp_applied)}")

    # ------------------------------------------------------------------
    # 10 Blazing Sunset Fortress Braziers (warm amber-orange PointLights, no shadows)
    # ------------------------------------------------------------------
    brazier_specs = [
        # Outer causeway approach
        ("Brazier_Approach_W", (-820.0, 260.0, 240.0)),
        ("Brazier_Approach_E", (820.0, 260.0, 240.0)),
        # Outer fortress gate (Y = 900)
        ("Brazier_OuterGate_W", (-295.0, 840.0, 260.0)),
        ("Brazier_OuterGate_E", (295.0, 840.0, 260.0)),
        # Middle siege courtyard & War Banner Plinth
        ("Brazier_Banner_W", (-260.0, 1920.0, 240.0)),
        ("Brazier_Banner_E", (260.0, 1920.0, 240.0)),
        # Inner fortress gate (Y = 2500)
        ("Brazier_InnerGate_W", (-305.0, 2440.0, 260.0)),
        ("Brazier_InnerGate_E", (305.0, 2440.0, 260.0)),
        # Hulao Keep Citadel foreground
        ("Brazier_HulaoKeep_W", (-460.0, 3840.0, 280.0)),
        ("Brazier_HulaoKeep_E", (460.0, 3840.0, 280.0)),
    ]
    for label, (bx, by, bz) in brazier_specs:
        spawn_static_shape(
            actor_sub,
            f"{label}_Stand",
            unreal.Vector(bx, by, 55.0),
            unreal.Vector(0.6, 0.6, 1.1),
            cyl_mesh,
            stone_mat,
        )
        brazier = actor_sub.spawn_actor_from_class(unreal.PointLight, unreal.Vector(bx, by, bz))
        brazier.set_actor_label(label)
        plc = brazier.point_light_component
        plc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        plc.set_light_color(unreal.LinearColor(1.0, 0.48, 0.14, 1.0))
        plc.set_intensity(1100.0)
        plc.set_editor_property("attenuation_radius", 1200.0)
        plc.set_editor_property("cast_shadows", False)

    # ------------------------------------------------------------------
    # NavMeshBoundsVolume & PlayerStart (facing +Y)
    # ------------------------------------------------------------------
    nav = actor_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0.0, 1800.0, 100.0))
    nav.set_actor_label("HulaoPassNavMesh")
    nav.set_actor_scale3d(unreal.Vector(26.0, 54.0, 5.0))

    ps = actor_sub.spawn_actor_from_class(
        unreal.PlayerStart,
        unreal.Vector(0.0, -100.0, 95.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0),
    )
    ps.set_actor_label("HeroStart")

    # ------------------------------------------------------------------
    # WorldSettings: BP_PoyingGameMode & zero precomputed lighting
    # ------------------------------------------------------------------
    unreal_editor_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = unreal_editor_sub.get_editor_world()
    if world:
        ws = world.get_world_settings()
        ws.set_editor_property("default_game_mode", assets["BP_PoyingGameMode"].generated_class())
        ws.set_editor_property("force_no_precomputed_lighting", True)

    level_sub.save_current_level()
    unreal.log("[build_ch3_hulao_pass] L_Ch3_HulaoPass crimson sunset Hulao Pass siege map generated and saved!")


def main():
    assets = load_existing_assets()
    build_ch3_hulao_pass_map(assets)


if __name__ == "__main__":
    main()
