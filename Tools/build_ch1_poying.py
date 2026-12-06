import unreal


ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET = unreal.EditorAssetLibrary

BP_DIR = "/Game/Poying/Blueprints"
MAP_DIR = "/Game/Poying/Maps"
MAP_PATH = f"{MAP_DIR}/L_Ch1_Poying"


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


def create_blueprint(bp_name: str, package_path: str, parent_class):
    ensure_dir(package_path)
    full_path = f"{package_path}/{bp_name}"
    if EDITOR_ASSET.does_asset_exist(full_path):
        return EDITOR_ASSET.load_asset(full_path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    return ASSET_TOOLS.create_asset(bp_name, package_path, unreal.Blueprint, factory)


def sync_weapon_mesh_from_parent(bp_asset, parent_class):
    parent_cdo = unreal.get_default_object(parent_class)
    bp_cdo = unreal.get_default_object(bp_asset.generated_class())
    try:
        parent_comp = parent_cdo.get_editor_property("primary_weapon_mesh")
        bp_comp = bp_cdo.get_editor_property("primary_weapon_mesh")
        if parent_comp and bp_comp:
            bp_comp.set_static_mesh(parent_comp.get_editor_property("static_mesh"))
            bp_comp.set_relative_scale3d(parent_comp.get_editor_property("relative_scale3d"))
            bp_comp.set_relative_location(parent_comp.get_editor_property("relative_location"))
    except Exception:
        pass


def load_existing_assets():
    assets = {
        "BP_Enemy_Infantry": require_asset(f"{BP_DIR}/BP_Enemy_Infantry"),
        "BP_Enemy_Shield": require_asset(f"{BP_DIR}/BP_Enemy_Shield"),
        "BP_Enemy_Archer": require_asset(f"{BP_DIR}/BP_Enemy_Archer"),
        "BP_Enemy_Captain": require_asset(f"{BP_DIR}/BP_Enemy_Captain"),
        "BP_OilJar": require_asset(f"{BP_DIR}/BP_OilJar"),
        "BP_PoyingGameMode": require_asset(f"{BP_DIR}/BP_PoyingGameMode"),
        "DA_Enemy_General": require_asset("/Game/Poying/DataAssets/Enemies/DA_Enemy_General"),
    }
    return assets


def build_campaign_blueprints(existing):
    ensure_dir(BP_DIR)
    cube_mesh = require_asset("/Engine/BasicShapes/Cube.Cube")

    # 1. BP_Enemy_General
    bp_general = create_blueprint("BP_Enemy_General", BP_DIR, unreal.PoyingEnemyCharacter)
    general_cdo = unreal.get_default_object(bp_general.generated_class())
    general_cdo.set_editor_property("enemy_data", existing["DA_Enemy_General"])
    general_cdo.set_editor_property("ai_controller_class", unreal.PoyingAIController)
    general_cdo.set_editor_property("auto_possess_ai", unreal.AutoPossessAI.PLACED_IN_WORLD_OR_SPAWNED)
    sync_weapon_mesh_from_parent(bp_general, unreal.PoyingEnemyCharacter)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_general)
    EDITOR_ASSET.save_loaded_asset(bp_general)

    # 2. BP_SupplyCrate_Bun
    bp_crate_bun = create_blueprint("BP_SupplyCrate_Bun", BP_DIR, unreal.PoyingDestructibleProp)
    bun_cdo = unreal.get_default_object(bp_crate_bun.generated_class())
    bun_cdo.set_editor_property("prop_type", unreal.PoyingPropType.SUPPLY_CRATE)
    bun_cdo.set_editor_property("crate_drop_type", unreal.PoyingPickupType.MEAT_BUN)
    bun_mesh = bun_cdo.get_editor_property("prop_mesh")
    if bun_mesh:
        bun_mesh.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        bun_mesh.set_static_mesh(cube_mesh)
        bun_mesh.set_relative_scale3d(unreal.Vector(0.75, 0.75, 0.75))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_crate_bun)
    EDITOR_ASSET.save_loaded_asset(bp_crate_bun)

    # 3. BP_SupplyCrate_Wine
    bp_crate_wine = create_blueprint("BP_SupplyCrate_Wine", BP_DIR, unreal.PoyingDestructibleProp)
    wine_cdo = unreal.get_default_object(bp_crate_wine.generated_class())
    wine_cdo.set_editor_property("prop_type", unreal.PoyingPropType.SUPPLY_CRATE)
    wine_cdo.set_editor_property("crate_drop_type", unreal.PoyingPickupType.WAR_WINE)
    wine_mesh = wine_cdo.get_editor_property("prop_mesh")
    if wine_mesh:
        wine_mesh.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        wine_mesh.set_static_mesh(cube_mesh)
        wine_mesh.set_relative_scale3d(unreal.Vector(0.75, 0.75, 0.75))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_crate_wine)
    EDITOR_ASSET.save_loaded_asset(bp_crate_wine)

    # 4. BP_CampGate
    bp_gate = create_blueprint("BP_CampGate", BP_DIR, unreal.PoyingCampGate)
    gate_cdo = unreal.get_default_object(bp_gate.generated_class())
    left_door = gate_cdo.get_editor_property("left_door_mesh")
    right_door = gate_cdo.get_editor_property("right_door_mesh")
    if left_door:
        left_door.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        left_door.set_static_mesh(cube_mesh)
        left_door.set_editor_property("relative_location", unreal.Vector(0.0, -105.0, 180.0))
        left_door.set_relative_scale3d(unreal.Vector(0.35, 2.0, 3.6))
    if right_door:
        right_door.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        right_door.set_static_mesh(cube_mesh)
        right_door.set_editor_property("relative_location", unreal.Vector(0.0, 105.0, 180.0))
        right_door.set_relative_scale3d(unreal.Vector(0.35, 2.0, 3.6))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_gate)
    EDITOR_ASSET.save_loaded_asset(bp_gate)

    # 5. BP_StageDirector
    bp_director = create_blueprint("BP_StageDirector", BP_DIR, unreal.PoyingStageDirector)
    dir_cdo = unreal.get_default_object(bp_director.generated_class())
    dir_cdo.set_editor_property("infantry_class", existing["BP_Enemy_Infantry"].generated_class())
    dir_cdo.set_editor_property("shield_class", existing["BP_Enemy_Shield"].generated_class())
    dir_cdo.set_editor_property("archer_class", existing["BP_Enemy_Archer"].generated_class())
    dir_cdo.set_editor_property("captain_class", existing["BP_Enemy_Captain"].generated_class())
    dir_cdo.set_editor_property("general_class", bp_general.generated_class())
    dir_cdo.set_editor_property("oil_jar_class", existing["BP_OilJar"].generated_class())
    dir_cdo.set_editor_property("supply_crate_bun_class", bp_crate_bun.generated_class())
    dir_cdo.set_editor_property("supply_crate_wine_class", bp_crate_wine.generated_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_director)
    EDITOR_ASSET.save_loaded_asset(bp_director)

    return {
        "BP_Enemy_General": bp_general,
        "BP_SupplyCrate_Bun": bp_crate_bun,
        "BP_SupplyCrate_Wine": bp_crate_wine,
        "BP_CampGate": bp_gate,
        "BP_StageDirector": bp_director,
    }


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


def build_ch1_poying_map(existing, campaign_bps):
    ensure_dir(MAP_DIR)

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if EDITOR_ASSET.does_asset_exist(MAP_PATH):
        EDITOR_ASSET.delete_asset(MAP_PATH)

    level_sub.new_level(MAP_PATH)

    cube_mesh = require_asset("/Engine/BasicShapes/Cube.Cube")
    cyl_mesh = require_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    cone_mesh = EDITOR_ASSET.load_asset("/Engine/BasicShapes/Cone.Cone")
    grid_mat = EDITOR_ASSET.load_asset("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial")

    # ------------------------------------------------------------------
    # Ground floor: top surface at Z = 0, covering X: -1400..1400, Y: -1000..4600
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "ArenaCampFloor",
        unreal.Vector(0.0, 1800.0, -50.0),
        unreal.Vector(28.0, 56.0, 1.0),
        cube_mesh,
        grid_mat,
    )

    # ------------------------------------------------------------------
    # Perimeter palisade walls (West X=-1100, East X=1100, plus South/North ends)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "WestPalisadeWall",
        unreal.Vector(-1100.0, 1900.0, 200.0),
        unreal.Vector(1.0, 50.0, 4.0),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "EastPalisadeWall",
        unreal.Vector(1100.0, 1900.0, 200.0),
        unreal.Vector(1.0, 50.0, 4.0),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "SouthBoundaryWall",
        unreal.Vector(0.0, -600.0, 180.0),
        unreal.Vector(23.0, 1.0, 3.6),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "NorthBoundaryWall",
        unreal.Vector(0.0, 4400.0, 220.0),
        unreal.Vector(23.0, 1.0, 4.4),
        cube_mesh,
        grid_mat,
    )

    # ------------------------------------------------------------------
    # Outer dividing fortress wall at Y = 900 (440cm doorway at X: -220..220)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "OuterWall_West",
        unreal.Vector(-660.0, 900.0, 200.0),
        unreal.Vector(8.8, 1.0, 4.0),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterWall_East",
        unreal.Vector(660.0, 900.0, 200.0),
        unreal.Vector(8.8, 1.0, 4.0),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Pillar_W",
        unreal.Vector(-240.0, 900.0, 240.0),
        unreal.Vector(0.9, 1.3, 4.8),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Pillar_E",
        unreal.Vector(240.0, 900.0, 240.0),
        unreal.Vector(0.9, 1.3, 4.8),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Lintel",
        unreal.Vector(0.0, 900.0, 405.0),
        unreal.Vector(5.4, 1.2, 0.8),
        cube_mesh,
        grid_mat,
    )

    # ------------------------------------------------------------------
    # Inner dividing fortress wall at Y = 2500 (460cm doorway at X: -230..230)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "InnerWall_West",
        unreal.Vector(-665.0, 2500.0, 210.0),
        unreal.Vector(8.7, 1.0, 4.2),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerWall_East",
        unreal.Vector(665.0, 2500.0, 210.0),
        unreal.Vector(8.7, 1.0, 4.2),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Pillar_W",
        unreal.Vector(-250.0, 2500.0, 250.0),
        unreal.Vector(0.95, 1.3, 5.0),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Pillar_E",
        unreal.Vector(250.0, 2500.0, 250.0),
        unreal.Vector(0.95, 1.3, 5.0),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Lintel",
        unreal.Vector(0.0, 2500.0, 420.0),
        unreal.Vector(5.6, 1.2, 0.8),
        cube_mesh,
        grid_mat,
    )

    # ------------------------------------------------------------------
    # Central War Banner Plinth & tall War Banner pole at (0, 1920, 0)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "WarBanner_Plinth",
        unreal.Vector(0.0, 1920.0, 30.0),
        unreal.Vector(2.2, 2.2, 0.6),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "WarBanner_Pole",
        unreal.Vector(0.0, 1920.0, 310.0),
        unreal.Vector(0.22, 0.22, 5.6),
        cyl_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "WarBanner_Flag",
        unreal.Vector(85.0, 1920.0, 470.0),
        unreal.Vector(1.5, 0.08, 1.8),
        cube_mesh,
        grid_mat,
    )

    # ------------------------------------------------------------------
    # Grand Commander's Tent (中军帅帐) canopy & pillars at (0, 3950, 0)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "CommanderTent_Dais",
        unreal.Vector(0.0, 3950.0, 20.0),
        unreal.Vector(7.6, 4.6, 0.4),
        cube_mesh,
        grid_mat,
    )
    for pillar_label, px, py in [
        ("CommanderTent_Pillar_SW", -320.0, 3760.0),
        ("CommanderTent_Pillar_SE", 320.0, 3760.0),
        ("CommanderTent_Pillar_NW", -320.0, 4140.0),
        ("CommanderTent_Pillar_NE", 320.0, 4140.0),
    ]:
        spawn_static_shape(
            actor_sub,
            pillar_label,
            unreal.Vector(px, py, 210.0),
            unreal.Vector(0.35, 0.35, 3.8),
            cyl_mesh,
            grid_mat,
        )
    spawn_static_shape(
        actor_sub,
        "CommanderTent_Canopy",
        unreal.Vector(0.0, 3950.0, 415.0),
        unreal.Vector(8.2, 5.2, 0.35),
        cube_mesh,
        grid_mat,
    )
    spawn_static_shape(
        actor_sub,
        "CommanderTent_Ridge",
        unreal.Vector(0.0, 3950.0, 495.0),
        unreal.Vector(6.5, 4.0, 1.3),
        cone_mesh if cone_mesh else cube_mesh,
        grid_mat,
    )

    # ------------------------------------------------------------------
    # Camp Gates (rotated yaw=90 so local Y doorway aligns with world X)
    # ------------------------------------------------------------------
    gate_class = campaign_bps["BP_CampGate"].generated_class()
    gate_rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0)

    outer_gate = actor_sub.spawn_actor_from_class(gate_class, unreal.Vector(0.0, 900.0, 0.0), gate_rot)
    outer_gate.set_actor_label("OuterCampGate")

    inner_gate = actor_sub.spawn_actor_from_class(gate_class, unreal.Vector(0.0, 2500.0, 0.0), gate_rot)
    inner_gate.set_actor_label("InnerCampGate")

    # ------------------------------------------------------------------
    # Stage Director (wired to OuterCampGate & InnerCampGate)
    # ------------------------------------------------------------------
    director_class = campaign_bps["BP_StageDirector"].generated_class()
    director = actor_sub.spawn_actor_from_class(director_class, unreal.Vector(0.0, 0.0, 100.0))
    director.set_actor_label("PoyingStageDirector")
    director.set_editor_property("outer_camp_gate", outer_gate)
    director.set_editor_property("inner_camp_gate", inner_gate)

    # ------------------------------------------------------------------
    # Golden-hour dynamic lighting (100% movable -> zero unbuilt lighting)
    # ------------------------------------------------------------------
    sun = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 1800.0, 800.0),
        unreal.Rotator(roll=0.0, pitch=-32.0, yaw=40.0),
    )
    sun.set_actor_label("SunLight")
    sun.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sun.light_component.set_editor_property("atmosphere_sun_light_index", 0)
    sun.light_component.set_intensity(3.0)
    sun.light_component.set_light_color(unreal.LinearColor(1.0, 0.90, 0.76, 1.0))

    sky_atmo = actor_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    sky_atmo.set_actor_label("SkyAtmosphere")

    sky_light = actor_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0.0, 1800.0, 500.0))
    sky_light.set_actor_label("SkyLight")
    sky_light.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_intensity(0.45)
    sky_light.light_component.set_editor_property("lower_hemisphere_is_black", False)
    sky_light.light_component.set_editor_property("lower_hemisphere_color", unreal.LinearColor(0.28, 0.24, 0.20, 1.0))

    height_fog = actor_sub.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 0.0))
    height_fog.set_actor_label("CampHeightFog")
    height_fog.component.set_editor_property("fog_density", 0.004)

    ppv = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0.0, 1800.0, 0.0))
    ppv.set_actor_label("CampPostProcess")
    ppv.set_editor_property("unbound", True)
    pp_settings = ppv.get_editor_property("settings")
    pp_applied = []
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
            pp_applied.append(f"{prop_name}={prop_val}")
        except Exception as exc:
            unreal.log_warning(f"PostProcessSettings property '{prop_name}' skipped: {exc}")
    ppv.set_editor_property("settings", pp_settings)
    unreal.log(f"CampPostProcess settings applied: {', '.join(pp_applied)}")

    # ------------------------------------------------------------------
    # Camp Fire Braziers (warm dynamic PointLights, no shadow casting for 60 FPS)
    # ------------------------------------------------------------------
    brazier_specs = [
        ("Brazier_OuterGate_W", (-280.0, 860.0, 260.0)),
        ("Brazier_OuterGate_E", (280.0, 860.0, 260.0)),
        ("Brazier_Banner_W", (-220.0, 1920.0, 240.0)),
        ("Brazier_Banner_E", (220.0, 1920.0, 240.0)),
        ("Brazier_InnerGate_W", (-290.0, 2460.0, 260.0)),
        ("Brazier_InnerGate_E", (290.0, 2460.0, 260.0)),
        ("Brazier_CommanderTent_W", (-420.0, 3850.0, 280.0)),
        ("Brazier_CommanderTent_E", (420.0, 3850.0, 280.0)),
    ]
    for label, (bx, by, bz) in brazier_specs:
        brazier = actor_sub.spawn_actor_from_class(unreal.PointLight, unreal.Vector(bx, by, bz))
        brazier.set_actor_label(label)
        plc = brazier.point_light_component
        plc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        plc.set_light_color(unreal.LinearColor(1.0, 0.48, 0.14, 1.0))
        plc.set_intensity(850.0)
        plc.set_editor_property("attenuation_radius", 950.0)
        plc.set_editor_property("cast_shadows", False)

    # ------------------------------------------------------------------
    # NavMeshBoundsVolume & PlayerStart
    # ------------------------------------------------------------------
    nav = actor_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0.0, 1800.0, 100.0))
    nav.set_actor_label("CampNavMesh")
    nav.set_actor_scale3d(unreal.Vector(26.0, 52.0, 5.0))

    ps = actor_sub.spawn_actor_from_class(
        unreal.PlayerStart,
        unreal.Vector(0.0, -100.0, 95.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0),
    )
    ps.set_actor_label("HeroStart")

    # ------------------------------------------------------------------
    # WorldSettings: GameMode override & zero precomputed lighting
    # ------------------------------------------------------------------
    unreal_editor_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = unreal_editor_sub.get_editor_world()
    if world:
        ws = world.get_world_settings()
        ws.set_editor_property("default_game_mode", existing["BP_PoyingGameMode"].generated_class())
        ws.set_editor_property("force_no_precomputed_lighting", True)

    level_sub.save_current_level()
    unreal.log("Poying Chapter 1 build completed: L_Ch1_Poying and campaign Blueprints generated!")


def main():
    existing = load_existing_assets()
    campaign_bps = build_campaign_blueprints(existing)
    build_ch1_poying_map(existing, campaign_bps)


if __name__ == "__main__":
    main()
