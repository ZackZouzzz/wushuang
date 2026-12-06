import unreal


ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET = unreal.EditorAssetLibrary


def ensure_dir(path: str):
    if not EDITOR_ASSET.does_directory_exist(path):
        EDITOR_ASSET.make_directory(path)


def create_or_load_asset(asset_name: str, package_path: str, asset_class, factory):
    ensure_dir(package_path)
    full_path = f"{package_path}/{asset_name}"
    if EDITOR_ASSET.does_asset_exist(full_path):
        return EDITOR_ASSET.load_asset(full_path)
    asset = ASSET_TOOLS.create_asset(asset_name, package_path, asset_class, factory)
    return asset


def create_data_asset(asset_name: str, package_path: str, data_asset_class):
    ensure_dir(package_path)
    full_path = f"{package_path}/{asset_name}"
    if EDITOR_ASSET.does_asset_exist(full_path):
        return EDITOR_ASSET.load_asset(full_path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", data_asset_class)
    return ASSET_TOOLS.create_asset(asset_name, package_path, data_asset_class, factory)


def create_blueprint(bp_name: str, package_path: str, parent_class):
    ensure_dir(package_path)
    full_path = f"{package_path}/{bp_name}"
    if EDITOR_ASSET.does_asset_exist(full_path):
        return EDITOR_ASSET.load_asset(full_path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    return ASSET_TOOLS.create_asset(bp_name, package_path, unreal.Blueprint, factory)


def make_key(key_name: str):
    k = unreal.Key()
    k.import_text(key_name)
    return k


def get_key_name(key_obj) -> str:
    try:
        kn = key_obj.get_editor_property("key_name")
        if kn is not None:
            return str(kn)
    except Exception:
        pass
    try:
        txt = str(key_obj.export_text()).strip()
        if "KeyName=" in txt:
            txt = txt.split("KeyName=", 1)[1].strip("()\"' ")
        return txt.strip("\"' ")
    except Exception:
        return str(key_obj)


def make_swizzle_yxz(outer):
    swizzle = unreal.InputModifierSwizzleAxis(outer=outer)
    swizzle.set_editor_property("order", unreal.InputAxisSwizzle.YXZ)
    return swizzle


def make_negate(outer, x=True, y=True, z=True):
    neg = unreal.InputModifierNegate(outer=outer)
    neg.set_editor_property("x", x)
    neg.set_editor_property("y", y)
    neg.set_editor_property("z", z)
    return neg


def build_input_assets():
    input_dir = "/Game/Poying/Core/Input"
    ensure_dir(input_dir)

    actions = {}
    action_specs = [
        ("IA_Move", unreal.InputActionValueType.AXIS2D),
        ("IA_Look", unreal.InputActionValueType.AXIS2D),
        ("IA_Light", unreal.InputActionValueType.BOOLEAN),
        ("IA_Heavy", unreal.InputActionValueType.BOOLEAN),
        ("IA_Dodge", unreal.InputActionValueType.BOOLEAN),
        ("IA_Guard", unreal.InputActionValueType.BOOLEAN),
        ("IA_Musou", unreal.InputActionValueType.BOOLEAN),
        ("IA_LockOn", unreal.InputActionValueType.BOOLEAN),
        ("IA_SwitchWeapon", unreal.InputActionValueType.BOOLEAN),
        ("IA_DebugBlade", unreal.InputActionValueType.BOOLEAN),
        ("IA_ResetDrill", unreal.InputActionValueType.BOOLEAN),
        ("IA_TogglePreset", unreal.InputActionValueType.BOOLEAN),
        ("IA_Pause", unreal.InputActionValueType.BOOLEAN),
    ]

    for name, val_type in action_specs:
        ia = create_data_asset(name, input_dir, unreal.InputAction)
        ia.set_editor_property("value_type", val_type)
        EDITOR_ASSET.save_loaded_asset(ia)
        actions[name] = ia

    imc = create_data_asset("IMC_Combat", input_dir, unreal.InputMappingContext)
    imc.unmap_all()

    # WASD -> IA_Move
    imc.map_key(actions["IA_Move"], make_key("W"))
    imc.map_key(actions["IA_Move"], make_key("S"))
    imc.map_key(actions["IA_Move"], make_key("A"))
    imc.map_key(actions["IA_Move"], make_key("D"))
    imc.map_key(actions["IA_Move"], make_key("Gamepad_Left2D"))

    # Mouse & Right Stick -> IA_Look
    imc.map_key(actions["IA_Look"], make_key("Mouse2D"))
    imc.map_key(actions["IA_Look"], make_key("Gamepad_Right2D"))

    # Combat buttons
    button_map = [
        ("IA_Light", ["J", "LeftMouseButton", "Gamepad_FaceButton_Left"]),
        ("IA_Heavy", ["K", "RightMouseButton", "Gamepad_FaceButton_Top"]),
        ("IA_Dodge", ["SpaceBar", "Gamepad_FaceButton_Bottom"]),
        ("IA_Guard", ["E", "Gamepad_RightShoulder"]),
        ("IA_Musou", ["L", "U", "Gamepad_FaceButton_Right"]),
        ("IA_LockOn", ["F", "MiddleMouseButton", "Gamepad_RightThumbstick"]),
        ("IA_SwitchWeapon", ["Q", "Gamepad_LeftShoulder"]),
        ("IA_DebugBlade", ["F3"]),
        ("IA_ResetDrill", ["R"]),
        ("IA_TogglePreset", ["Tab"]),
        ("IA_Pause", ["Escape", "P"]),
    ]
    for act_name, keys in button_map:
        for k in keys:
            imc.map_key(actions[act_name], make_key(k))

    # UE 5.8 stores mappings inside default_key_mappings.mappings (the top-level 'mappings' property is deprecated).
    dkm = imc.get_editor_property("default_key_mappings")
    mappings = list(dkm.get_editor_property("mappings"))
    for mapping in mappings:
        act = mapping.get_editor_property("action")
        kname = get_key_name(mapping.get_editor_property("key"))
        if act == actions["IA_Move"]:
            if kname == "W":
                mapping.set_editor_property("modifiers", [make_swizzle_yxz(imc)])
            elif kname == "S":
                mapping.set_editor_property("modifiers", [make_negate(imc, True, True, True), make_swizzle_yxz(imc)])
            elif kname == "A":
                mapping.set_editor_property("modifiers", [make_negate(imc, True, True, True)])
            elif kname == "D":
                mapping.set_editor_property("modifiers", [])
        elif act == actions["IA_Look"]:
            if kname == "Mouse2D":
                mapping.set_editor_property("modifiers", [make_negate(imc, False, True, False)])

    dkm.set_editor_property("mappings", mappings)
    imc.set_editor_property("default_key_mappings", dkm)

    # Verify mappings persisted with modifiers
    verified_dkm = imc.get_editor_property("default_key_mappings")
    verified_mappings = list(verified_dkm.get_editor_property("mappings"))
    verified_move_mods = {}
    for m in verified_mappings:
        act = m.get_editor_property("action")
        kname = get_key_name(m.get_editor_property("key"))
        mods = list(m.get_editor_property("modifiers"))
        act_name = act.get_name() if act else "None"
        unreal.log(f"IMC_Combat mapping verified: action={act_name}, key={kname}, modifiers={len(mods)}")
        if act == actions["IA_Move"]:
            verified_move_mods[kname] = len(mods)

    for req_key in ("W", "S", "A"):
        mod_count = verified_move_mods.get(req_key, 0)
        assert mod_count >= 1, (
            f"IMC_Combat IA_Move key '{req_key}' must have >= 1 modifier, got {mod_count}"
        )

    EDITOR_ASSET.save_loaded_asset(imc)
    return imc, actions


def build_data_assets():
    weapon_dir = "/Game/Poying/DataAssets/Weapons"
    enemy_dir = "/Game/Poying/DataAssets/Enemies"
    cube_mesh = EDITOR_ASSET.load_asset("/Engine/BasicShapes/Cube.Cube")
    cyl_mesh = EDITOR_ASSET.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")

    da_guandao = create_data_asset("DA_Weapon_Guandao", weapon_dir, unreal.PoyingWeaponDataAsset)
    da_guandao.set_editor_property("display_name", unreal.Text("青龙长刀"))
    da_guandao.set_editor_property("move_speed_cm", 400.0)
    da_guandao.set_editor_property("musou_phase_count", 5)
    if cube_mesh:
        da_guandao.set_editor_property("primary_mesh", cube_mesh)
    EDITOR_ASSET.save_loaded_asset(da_guandao)

    da_halberd = create_data_asset("DA_Weapon_TwinHalberd", weapon_dir, unreal.PoyingWeaponDataAsset)
    da_halberd.set_editor_property("display_name", unreal.Text("烈风双戟"))
    da_halberd.set_editor_property("move_speed_cm", 445.0)
    da_halberd.set_editor_property("musou_phase_count", 8)
    if cube_mesh:
        da_halberd.set_editor_property("primary_mesh", cube_mesh)
        da_halberd.set_editor_property("secondary_mesh", cube_mesh)
    EDITOR_ASSET.save_loaded_asset(da_halberd)

    enemy_specs = [
        ("DA_Enemy_Infantry", unreal.PoyingEnemyKind.INFANTRY, "步兵", 3, False, False, 1.0, 108.0),
        ("DA_Enemy_Shield",   unreal.PoyingEnemyKind.SHIELD,   "持盾兵", 6, True, False, 1.0, 78.0),
        ("DA_Enemy_Archer",   unreal.PoyingEnemyKind.ARCHER,   "弓手", 2, False, False, 1.0, 95.0),
        ("DA_Enemy_Captain",  unreal.PoyingEnemyKind.CAPTAIN,  "营旗队长", 14, False, False, 0.68, 128.0),
        ("DA_Enemy_General",  unreal.PoyingEnemyKind.GENERAL,  "中军守将", 38, False, True, 0.42, 155.0),
    ]
    enemies = {}
    for name, kind, label, hp, shield, poise, kb_res, spd in enemy_specs:
        da = create_data_asset(name, enemy_dir, unreal.PoyingEnemyDataAsset)
        da.set_editor_property("enemy_kind", kind)
        da.set_editor_property("display_name", unreal.Text(label))
        da.set_editor_property("max_hp", hp)
        da.set_editor_property("has_frontal_shield", shield)
        da.set_editor_property("has_attack_poise", poise)
        da.set_editor_property("knockback_resistance", kb_res)
        da.set_editor_property("move_speed_cm", spd)
        if cyl_mesh and shield:
            da.set_editor_property("shield_mesh", cyl_mesh)
        EDITOR_ASSET.save_loaded_asset(da)
        enemies[name] = da

    return da_guandao, da_halberd, enemies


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


def build_blueprints(imc, actions, da_guandao, da_halberd, enemies):
    bp_dir = "/Game/Poying/Blueprints"
    ensure_dir(bp_dir)

    # Hero Blueprint
    bp_hero = create_blueprint("BP_PoyingHero", bp_dir, unreal.PoyingHeroCharacter)
    hero_cdo = unreal.get_default_object(bp_hero.generated_class())
    hero_cdo.set_editor_property("combat_mapping_context", imc)
    hero_cdo.set_editor_property("move_action", actions["IA_Move"])
    hero_cdo.set_editor_property("look_action", actions["IA_Look"])
    hero_cdo.set_editor_property("light_attack_action", actions["IA_Light"])
    hero_cdo.set_editor_property("heavy_attack_action", actions["IA_Heavy"])
    hero_cdo.set_editor_property("dodge_action", actions["IA_Dodge"])
    hero_cdo.set_editor_property("guard_action", actions["IA_Guard"])
    hero_cdo.set_editor_property("musou_action", actions["IA_Musou"])
    hero_cdo.set_editor_property("toggle_lock_action", actions["IA_LockOn"])
    hero_cdo.set_editor_property("toggle_weapon_style_action", actions["IA_SwitchWeapon"])
    hero_cdo.set_editor_property("toggle_debug_blade_action", actions["IA_DebugBlade"])
    hero_cdo.set_editor_property("reset_drill_action", actions["IA_ResetDrill"])
    hero_cdo.set_editor_property("toggle_drill_preset_action", actions["IA_TogglePreset"])
    try:
        hero_cdo.set_editor_property("pause_action", actions["IA_Pause"])
    except Exception as exc:
        unreal.log_warning(f"BP_PoyingHero pause_action property skipped: {exc}")
    hero_cdo.set_editor_property("guandao_weapon_data", da_guandao)
    hero_cdo.set_editor_property("twin_halberd_weapon_data", da_halberd)
    sync_weapon_mesh_from_parent(bp_hero, unreal.PoyingHeroCharacter)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_hero)
    EDITOR_ASSET.save_loaded_asset(bp_hero)

    # Enemy Blueprints
    enemy_bps = {}
    for bp_name, da_key in [
        ("BP_Enemy_Infantry", "DA_Enemy_Infantry"),
        ("BP_Enemy_Shield",   "DA_Enemy_Shield"),
        ("BP_Enemy_Archer",   "DA_Enemy_Archer"),
        ("BP_Enemy_Captain",  "DA_Enemy_Captain"),
    ]:
        bp = create_blueprint(bp_name, bp_dir, unreal.PoyingEnemyCharacter)
        cdo = unreal.get_default_object(bp.generated_class())
        cdo.set_editor_property("enemy_data", enemies[da_key])
        cdo.set_editor_property("ai_controller_class", unreal.PoyingAIController)
        cdo.set_editor_property("auto_possess_ai", unreal.AutoPossessAI.PLACED_IN_WORLD_OR_SPAWNED)
        sync_weapon_mesh_from_parent(bp, unreal.PoyingEnemyCharacter)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        EDITOR_ASSET.save_loaded_asset(bp)
        enemy_bps[bp_name] = bp

    # Oil Jar Blueprint
    bp_jar = create_blueprint("BP_OilJar", bp_dir, unreal.PoyingDestructibleProp)
    jar_cdo = unreal.get_default_object(bp_jar.generated_class())
    jar_cdo.set_editor_property("prop_type", unreal.PoyingPropType.OIL_JAR)
    sphere_mesh = EDITOR_ASSET.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    if sphere_mesh:
        pm = jar_cdo.get_editor_property("prop_mesh")
        if pm:
            pm.set_static_mesh(sphere_mesh)
            pm.set_relative_scale3d(unreal.Vector(0.85, 0.85, 1.05))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_jar)
    EDITOR_ASSET.save_loaded_asset(bp_jar)

    # GameMode Blueprint
    bp_gm = create_blueprint("BP_PoyingGameMode", bp_dir, unreal.PoyingGameMode)
    gm_cdo = unreal.get_default_object(bp_gm.generated_class())
    gm_cdo.set_editor_property("default_pawn_class", bp_hero.generated_class())
    if gm_cdo.get_editor_property("hud_widget_class") is None:
        gm_cdo.set_editor_property("hud_widget_class", unreal.PoyingHUDWidget)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_gm)
    EDITOR_ASSET.save_loaded_asset(bp_gm)

    return bp_hero, enemy_bps, bp_jar, bp_gm


def build_drill_arena_map(enemy_bps, bp_jar, bp_gm):
    map_dir = "/Game/Poying/Maps"
    ensure_dir(map_dir)
    map_path = f"{map_dir}/L_DrillArena"

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if EDITOR_ASSET.does_asset_exist(map_path):
        EDITOR_ASSET.delete_asset(map_path)

    level_sub.new_level(map_path)

    # Floor (40m x 40m bright stone-gray arena)
    floor = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0.0, 0.0, -50.0))
    floor.set_actor_label("ArenaFloor")
    floor.static_mesh_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    cube_mesh = EDITOR_ASSET.load_asset("/Engine/BasicShapes/Cube.Cube")
    if cube_mesh:
        floor.static_mesh_component.set_static_mesh(cube_mesh)
    grid_mat = EDITOR_ASSET.load_asset("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial")
    if grid_mat:
        floor.static_mesh_component.set_material(0, grid_mat)
    floor.set_actor_scale3d(unreal.Vector(40.0, 40.0, 1.0))

    # Movable Sun + Sky + Atmosphere + HeightFog (100% dynamic lighting -> zero "Lighting Needs to be Rebuilt" warning!)
    sun = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 0.0, 600.0),
        unreal.Rotator(roll=0.0, pitch=-42.0, yaw=35.0),
    )
    sun.set_actor_label("SunLight")
    sun.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sun.light_component.set_editor_property("atmosphere_sun_light_index", 0)
    sun.light_component.set_intensity(10.0)
    sun.light_component.set_light_color(unreal.LinearColor(1.0, 0.96, 0.88, 1.0))

    sky_atmo = actor_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    sky_atmo.set_actor_label("SkyAtmosphere")

    sky_light = actor_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0.0, 0.0, 400.0))
    sky_light.set_actor_label("SkyLight")
    sky_light.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_intensity(1.2)
    sky_light.light_component.set_editor_property("lower_hemisphere_is_black", False)
    sky_light.light_component.set_editor_property("lower_hemisphere_color", unreal.LinearColor(0.25, 0.25, 0.28, 1.0))

    height_fog = actor_sub.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 0.0))
    height_fog.set_actor_label("ArenaHeightFog")
    height_fog.component.set_editor_property("fog_density", 0.005)

    # Unbound PostProcessVolume for crisp daytime exposure
    ppv = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0.0, 0.0, 0.0))
    ppv.set_actor_label("ArenaPostProcess")
    ppv.set_editor_property("unbound", True)
    pp_settings = ppv.get_editor_property("settings")
    pp_applied = []
    for prop_name, prop_val in [
        ("override_auto_exposure_min_brightness", True),
        ("auto_exposure_min_brightness", 1.0),
        ("override_auto_exposure_max_brightness", True),
        ("auto_exposure_max_brightness", 1.0),
        ("override_auto_exposure_bias", True),
        ("auto_exposure_bias", 0.5),
    ]:
        try:
            pp_settings.set_editor_property(prop_name, prop_val)
            pp_applied.append(f"{prop_name}={prop_val}")
        except Exception as exc:
            unreal.log_warning(f"PostProcessSettings property '{prop_name}' skipped: {exc}")
    ppv.set_editor_property("settings", pp_settings)
    unreal.log(f"ArenaPostProcess settings applied: {', '.join(pp_applied)}")

    # NavMeshBoundsVolume for AI crowd pathing
    nav = actor_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0.0, 0.0, 100.0))
    nav.set_actor_label("ArenaNavMesh")
    nav.set_actor_scale3d(unreal.Vector(25.0, 25.0, 5.0))

    # PlayerStart
    ps = actor_sub.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0.0, 0.0, 95.0))
    ps.set_actor_label("HeroStart")

    # Drill Arena Director Blueprint (sets EditDefaultsOnly classes on CDO)
    bp_dir = "/Game/Poying/Blueprints"
    bp_director = create_blueprint("BP_DrillArenaDirector", bp_dir, unreal.PoyingDrillArenaDirector)
    dir_cdo = unreal.get_default_object(bp_director.generated_class())
    dir_cdo.set_editor_property("infantry_class", enemy_bps["BP_Enemy_Infantry"].generated_class())
    dir_cdo.set_editor_property("shield_class", enemy_bps["BP_Enemy_Shield"].generated_class())
    dir_cdo.set_editor_property("archer_class", enemy_bps["BP_Enemy_Archer"].generated_class())
    dir_cdo.set_editor_property("captain_class", enemy_bps["BP_Enemy_Captain"].generated_class())
    general_bp_path = f"{bp_dir}/BP_Enemy_General"
    if EDITOR_ASSET.does_asset_exist(general_bp_path):
        bp_gen = EDITOR_ASSET.load_asset(general_bp_path)
        if bp_gen is not None:
            dir_cdo.set_editor_property("general_class", bp_gen.generated_class())
    dir_cdo.set_editor_property("oil_jar_class", bp_jar.generated_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(bp_director)
    EDITOR_ASSET.save_loaded_asset(bp_director)

    # Spawn Drill Arena Director (spawns 5 infantry + 1 shield + 1 archer + oil jar on BeginPlay)
    director = actor_sub.spawn_actor_from_class(bp_director.generated_class(), unreal.Vector(0.0, 0.0, 95.0))
    director.set_actor_label("PoyingDrillArenaDirector")

    # Set WorldSettings GameModeOverride and disable precomputed lighting
    unreal_editor_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = unreal_editor_sub.get_editor_world()
    if world:
        ws = world.get_world_settings()
        ws.set_editor_property("default_game_mode", bp_gm.generated_class())
        ws.set_editor_property("force_no_precomputed_lighting", True)

    level_sub.save_current_level()
    unreal.log("Poying bootstrap completed: L_DrillArena and all Content/Poying assets generated!")


def main():
    imc, actions = build_input_assets()
    da_guandao, da_halberd, enemies = build_data_assets()
    _, enemy_bps, bp_jar, bp_gm = build_blueprints(imc, actions, da_guandao, da_halberd, enemies)
    build_drill_arena_map(enemy_bps, bp_jar, bp_gm)


if __name__ == "__main__":
    main()
