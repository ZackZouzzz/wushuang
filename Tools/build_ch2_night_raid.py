import unreal


EDITOR_ASSET = unreal.EditorAssetLibrary

BP_DIR = "/Game/Poying/Blueprints"
MAT_DIR = "/Game/Poying/Materials"
MAP_DIR = "/Game/Poying/Maps"
MAP_PATH = f"{MAP_DIR}/L_Ch2_NightRaid"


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


def spawn_grain_silo(actor_sub, label: str, x: float, y: float, cyl_mesh, cone_mesh, cube_mesh, timber_mat, stone_mat):
    # Stone plinth foundation
    spawn_static_shape(
        actor_sub,
        f"{label}_Base",
        unreal.Vector(x, y, 30.0),
        unreal.Vector(3.1, 3.1, 0.6),
        cyl_mesh,
        stone_mat,
    )
    # Tall dark timber grain silo cylinder
    spawn_static_shape(
        actor_sub,
        f"{label}_Tower",
        unreal.Vector(x, y, 320.0),
        unreal.Vector(2.8, 2.8, 5.4),
        cyl_mesh,
        timber_mat,
    )
    # Conical granary roof
    spawn_static_shape(
        actor_sub,
        f"{label}_Roof",
        unreal.Vector(x, y, 650.0),
        unreal.Vector(3.4, 3.4, 1.5),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )


def spawn_storehouse(actor_sub, label: str, x: float, y: float, length_y: float, cube_mesh, cone_mesh, timber_mat, stone_mat):
    # Stone foundation
    spawn_static_shape(
        actor_sub,
        f"{label}_Foundation",
        unreal.Vector(x, y, 25.0),
        unreal.Vector(2.8, length_y + 0.3, 0.5),
        cube_mesh,
        stone_mat,
    )
    # Tall timber grain storehouse walls
    spawn_static_shape(
        actor_sub,
        f"{label}_Body",
        unreal.Vector(x, y, 260.0),
        unreal.Vector(2.5, length_y, 4.4),
        cube_mesh,
        timber_mat,
    )
    # Overhanging timber eaves & pitched ridge
    spawn_static_shape(
        actor_sub,
        f"{label}_Eaves",
        unreal.Vector(x, y, 495.0),
        unreal.Vector(3.1, length_y + 0.5, 0.35),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_Roof",
        unreal.Vector(x, y, 565.0),
        unreal.Vector(2.4, length_y, 1.1),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )


def spawn_distant_mountains_and_watchtowers(
    actor_sub, cube_mesh, cyl_mesh, cone_mesh, stone_mat, earth_mat, timber_mat, banner_mat
):
    ridge_mesh = cone_mesh if cone_mesh else cube_mesh
    mountain_specs = [
        # North Wu Chao valley mountain range (framing the burning granary skyline)
        ("DistantMountain_N1", (-4900.0, 7200.0, 1300.0), (29.0, 24.0, 35.0), (5.0, -5.0, 20.0), stone_mat),
        ("DistantMountain_N2", (-2500.0, 8500.0, 1700.0), (35.0, 28.0, 45.0), (-4.0, 5.0, 32.0), earth_mat),
        ("DistantMountain_N3", (150.0, 9300.0, 1850.0), (40.0, 32.0, 48.0), (3.0, -3.0, 10.0), stone_mat),
        ("DistantMountain_N4", (2800.0, 8300.0, 1600.0), (33.0, 26.0, 43.0), (-5.0, 6.0, -24.0), earth_mat),
        ("DistantMountain_N5", (5300.0, 7500.0, 1400.0), (30.0, 25.0, 37.0), (6.0, -4.0, 48.0), stone_mat),
        ("DistantMountain_N6", (-7300.0, 6300.0, 1200.0), (26.0, 22.0, 32.0), (-6.0, 4.0, 66.0), earth_mat),
        # West mountain wall
        ("DistantMountain_W1", (-6000.0, 4300.0, 1150.0), (25.0, 32.0, 31.0), (5.0, 7.0, 14.0), stone_mat),
        ("DistantMountain_W2", (-7500.0, 2100.0, 1500.0), (29.0, 38.0, 39.0), (-4.0, -6.0, -18.0), earth_mat),
        ("DistantMountain_W3", (-6300.0, -100.0, 1050.0), (22.0, 30.0, 28.0), (5.0, 5.0, 38.0), stone_mat),
        ("DistantMountain_W4", (-8300.0, -2500.0, 1350.0), (27.0, 35.0, 36.0), (-5.0, 6.0, 12.0), earth_mat),
        # East mountain wall
        ("DistantMountain_E1", (6100.0, 4400.0, 1250.0), (26.0, 34.0, 33.0), (-5.0, -7.0, -16.0), stone_mat),
        ("DistantMountain_E2", (7700.0, 2200.0, 1550.0), (31.0, 40.0, 41.0), (4.0, 6.0, 22.0), earth_mat),
        ("DistantMountain_E3", (6300.0, -150.0, 1020.0), (23.0, 28.0, 27.0), (-6.0, -4.0, -32.0), stone_mat),
        ("DistantMountain_E4", (8300.0, -2350.0, 1380.0), (28.0, 36.0, 37.0), (5.0, -5.0, -14.0), earth_mat),
        # South-West & South-East flanking ridges
        ("DistantMountain_SW", (-4900.0, -5500.0, 960.0), (26.0, 22.0, 25.0), (4.0, 5.0, 45.0), stone_mat),
        ("DistantMountain_SE", (5100.0, -5300.0, 920.0), (24.0, 20.0, 24.0), (-4.0, -6.0, -42.0), earth_mat),
    ]
    for label, (mx, my, mz), (sx, sy, sz), (pitch, roll, yaw), mat in mountain_specs:
        spawn_static_shape(
            actor_sub,
            label,
            unreal.Vector(mx, my, mz),
            unreal.Vector(sx, sy, sz),
            ridge_mesh,
            mat,
            unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw),
        )

    # 2 distant beacon watchtowers perched on northern ridges
    watchtower_specs = [
        ("DistantWatchtower_NW", -4850.0, 6950.0, 2400.0, 20.0),
        ("DistantWatchtower_NE", 5150.0, 7250.0, 2550.0, -24.0),
    ]
    for label, wx, wy, wz, wyaw in watchtower_specs:
        rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=wyaw)
        spawn_static_shape(
            actor_sub,
            f"{label}_Plinth",
            unreal.Vector(wx, wy, wz),
            unreal.Vector(5.2, 5.2, 2.2),
            cube_mesh,
            stone_mat,
            rot,
        )
        spawn_static_shape(
            actor_sub,
            f"{label}_Shaft",
            unreal.Vector(wx, wy, wz + 380.0),
            unreal.Vector(3.4, 3.4, 5.6),
            cube_mesh,
            timber_mat,
            rot,
        )
        spawn_static_shape(
            actor_sub,
            f"{label}_Deck",
            unreal.Vector(wx, wy, wz + 690.0),
            unreal.Vector(4.8, 4.8, 0.7),
            cube_mesh,
            timber_mat,
            rot,
        )
        spawn_static_shape(
            actor_sub,
            f"{label}_Roof",
            unreal.Vector(wx, wy, wz + 840.0),
            unreal.Vector(5.4, 5.4, 2.4),
            cone_mesh if cone_mesh else cube_mesh,
            timber_mat,
            rot,
        )
        spawn_static_shape(
            actor_sub,
            f"{label}_FlagPole",
            unreal.Vector(wx + 120.0, wy, wz + 1020.0),
            unreal.Vector(0.25, 0.25, 4.2),
            cyl_mesh,
            timber_mat,
            rot,
        )
        spawn_static_shape(
            actor_sub,
            f"{label}_Banner",
            unreal.Vector(wx + 210.0, wy, wz + 1140.0),
            unreal.Vector(1.8, 0.12, 1.5),
            cube_mesh,
            banner_mat,
            rot,
        )


def spawn_cheval_de_frise(actor_sub, label: str, x: float, y: float, yaw: float, cube_mesh, cyl_mesh, timber_mat):
    """Compact wooden cheval-de-frise barricade (拒马鹿砦) keeping |X| >= 845 clear."""
    base_rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
    spawn_static_shape(
        actor_sub,
        f"{label}_Beam",
        unreal.Vector(x, y, 50.0),
        unreal.Vector(0.20, 1.75, 0.20),
        cube_mesh,
        timber_mat,
        base_rot,
    )
    for idx, dy in enumerate((-56.0, 0.0, 56.0)):
        spawn_static_shape(
            actor_sub,
            f"{label}_StakeA_{idx}",
            unreal.Vector(x, y + dy, 54.0),
            unreal.Vector(0.09, 0.09, 1.35),
            cyl_mesh,
            timber_mat,
            unreal.Rotator(roll=30.0, pitch=0.0, yaw=yaw),
        )
        spawn_static_shape(
            actor_sub,
            f"{label}_StakeB_{idx}",
            unreal.Vector(x, y + dy, 54.0),
            unreal.Vector(0.09, 0.09, 1.35),
            cyl_mesh,
            timber_mat,
            unreal.Rotator(roll=-30.0, pitch=0.0, yaw=yaw),
        )


def spawn_war_drum_platform(actor_sub, label: str, x: float, y: float, yaw: float, cube_mesh, cyl_mesh, timber_mat, banner_mat):
    """War drum on timber platform (战鼓台) sized cleanly for Wu Chao depot flanks."""
    rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
    spawn_static_shape(
        actor_sub,
        f"{label}_Deck",
        unreal.Vector(x, y, 22.0),
        unreal.Vector(0.72, 1.35, 0.44),
        cube_mesh,
        timber_mat,
        rot,
    )
    for post_tag, py_off in (("S", -44.0), ("N", 44.0)):
        spawn_static_shape(
            actor_sub,
            f"{label}_Stand_{post_tag}",
            unreal.Vector(x, y + py_off, 80.0),
            unreal.Vector(0.12, 0.12, 0.92),
            cube_mesh,
            timber_mat,
            rot,
        )
    spawn_static_shape(
        actor_sub,
        f"{label}_DrumBody",
        unreal.Vector(x, y, 118.0),
        unreal.Vector(0.64, 0.64, 0.80),
        cyl_mesh,
        banner_mat,
        unreal.Rotator(roll=0.0, pitch=90.0, yaw=yaw),
    )


def spawn_weapon_rack(actor_sub, label: str, x: float, y: float, yaw: float, cube_mesh, cyl_mesh, timber_mat, stone_mat):
    """Timber weapon rack with spears/halberds (兵器架) tucked along depot walls."""
    rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
    for post_tag, py_off in (("S", -64.0), ("N", 64.0)):
        spawn_static_shape(
            actor_sub,
            f"{label}_Post_{post_tag}",
            unreal.Vector(x, y + py_off, 70.0),
            unreal.Vector(0.12, 0.12, 1.4),
            cube_mesh,
            timber_mat,
            rot,
        )
    spawn_static_shape(
        actor_sub,
        f"{label}_Crossbar",
        unreal.Vector(x, y, 95.0),
        unreal.Vector(0.10, 1.42, 0.12),
        cube_mesh,
        timber_mat,
        rot,
    )
    for idx, py_off in enumerate((-40.0, -13.0, 13.0, 40.0)):
        spawn_static_shape(
            actor_sub,
            f"{label}_Spear_{idx}",
            unreal.Vector(x, y + py_off, 108.0),
            unreal.Vector(0.055, 0.055, 2.1),
            cyl_mesh,
            timber_mat,
            unreal.Rotator(roll=6.0, pitch=0.0, yaw=yaw),
        )
        spawn_static_shape(
            actor_sub,
            f"{label}_Tip_{idx}",
            unreal.Vector(x, y + py_off, 218.0),
            unreal.Vector(0.08, 0.08, 0.26),
            cube_mesh,
            stone_mat,
            unreal.Rotator(roll=6.0, pitch=0.0, yaw=yaw),
        )


def spawn_granary_supply_cluster(actor_sub, label: str, x: float, y: float, yaw: float, cube_mesh, cyl_mesh, timber_mat, canvas_mat):
    """Rich Wu Chao grain sacks, supply barrels & crates (粮草堆) tucked against walls."""
    rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
    spawn_static_shape(
        actor_sub,
        f"{label}_CrateA",
        unreal.Vector(x, y - 46.0, 34.0),
        unreal.Vector(0.60, 0.78, 0.68),
        cube_mesh,
        timber_mat,
        rot,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_BarrelA",
        unreal.Vector(x, y + 26.0, 42.0),
        unreal.Vector(0.50, 0.50, 0.84),
        cyl_mesh,
        timber_mat,
        rot,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_BarrelB",
        unreal.Vector(x, y + 84.0, 42.0),
        unreal.Vector(0.48, 0.48, 0.84),
        cyl_mesh,
        timber_mat,
        rot,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_GrainSackTop",
        unreal.Vector(x, y - 46.0, 86.0),
        unreal.Vector(0.56, 0.72, 0.38),
        cube_mesh,
        canvas_mat,
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw + 10.0),
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_GrainSackLow",
        unreal.Vector(x, y - 114.0, 28.0),
        unreal.Vector(0.54, 0.64, 0.56),
        cube_mesh,
        canvas_mat,
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw - 12.0),
    )


def spawn_sideline_banner(actor_sub, label: str, x: float, y: float, flag_dir_x: float, cube_mesh, cyl_mesh, timber_mat, banner_mat):
    """Sideline depot war banner with 'Banner' in flag label for wind animation."""
    spawn_static_shape(
        actor_sub,
        f"{label}_Pole",
        unreal.Vector(x, y, 220.0),
        unreal.Vector(0.13, 0.13, 4.4),
        cyl_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        f"{label}_Banner",
        unreal.Vector(x + flag_dir_x * 40.0, y, 345.0),
        unreal.Vector(0.76, 0.08, 1.50),
        cube_mesh,
        banner_mat,
    )


def build_ch2_night_raid_map(assets):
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
    # Earthen supply-depot ground: 24m x 56m (X: -1200..1200, Y: -1000..4600)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "WuChao_DepotFloor",
        unreal.Vector(0.0, 1800.0, -50.0),
        unreal.Vector(24.0, 56.0, 1.0),
        cube_mesh,
        earth_mat,
    )

    # Central stone-paved grain cart road down the depot spine
    spawn_static_shape(
        actor_sub,
        "WuChao_CartRoad",
        unreal.Vector(0.0, 1800.0, -48.0),
        unreal.Vector(4.4, 52.0, 1.0),
        cube_mesh,
        stone_mat,
    )

    # ------------------------------------------------------------------
    # Perimeter palisade walls (narrower depot corridor at X = +-980)
    # Keeps X: -920..+920 unobstructed for StageDirector spawns (max +-840)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "WestDepotPalisade",
        unreal.Vector(-980.0, 1900.0, 210.0),
        unreal.Vector(0.9, 50.0, 4.2),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "EastDepotPalisade",
        unreal.Vector(980.0, 1900.0, 210.0),
        unreal.Vector(0.9, 50.0, 4.2),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "SouthDepotWall",
        unreal.Vector(0.0, -600.0, 190.0),
        unreal.Vector(20.6, 1.0, 3.8),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "NorthDepotWall",
        unreal.Vector(0.0, 4400.0, 230.0),
        unreal.Vector(20.6, 1.0, 4.6),
        cube_mesh,
        stone_mat,
    )

    # ------------------------------------------------------------------
    # Flanking tall dark timber grain silos & storehouses across all 3 courtyards
    # Positioned outside the +-980 palisade line so silhouettes tower over the depot
    # ------------------------------------------------------------------
    silo_specs = [
        ("GrainSilo_C1_W", -1100.0, 150.0),
        ("GrainSilo_C1_E", 1100.0, 150.0),
        ("GrainSilo_C2_W", -1100.0, 1380.0),
        ("GrainSilo_C2_E", 1100.0, 1380.0),
        ("GrainSilo_C3_W", -1100.0, 2980.0),
        ("GrainSilo_C3_E", 1100.0, 2980.0),
        ("GrainSilo_North_W", -1080.0, 4120.0),
        ("GrainSilo_North_E", 1080.0, 4120.0),
    ]
    for label, sx, sy in silo_specs:
        spawn_grain_silo(actor_sub, label, sx, sy, cyl_mesh, cone_mesh, cube_mesh, timber_mat, stone_mat)

    storehouse_specs = [
        ("GranaryStorehouse_C1_W", -1110.0, 560.0, 5.2),
        ("GranaryStorehouse_C1_E", 1110.0, 560.0, 5.2),
        ("GranaryStorehouse_C2_W", -1110.0, 1980.0, 6.4),
        ("GranaryStorehouse_C2_E", 1110.0, 1980.0, 6.4),
        ("GranaryStorehouse_C3_W", -1110.0, 3560.0, 6.2),
        ("GranaryStorehouse_C3_E", 1110.0, 3560.0, 6.2),
    ]
    for label, sx, sy, length_y in storehouse_specs:
        spawn_storehouse(actor_sub, label, sx, sy, length_y, cube_mesh, cone_mesh, timber_mat, stone_mat)

    # ------------------------------------------------------------------
    # Outer depot fortress wall & gatehouse at Y = 900 (440cm doorway X: -220..220)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "OuterWall_West",
        unreal.Vector(-600.0, 900.0, 210.0),
        unreal.Vector(7.6, 1.0, 4.2),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterWall_East",
        unreal.Vector(600.0, 900.0, 210.0),
        unreal.Vector(7.6, 1.0, 4.2),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Pillar_W",
        unreal.Vector(-240.0, 900.0, 250.0),
        unreal.Vector(0.95, 1.35, 5.0),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Pillar_E",
        unreal.Vector(240.0, 900.0, 250.0),
        unreal.Vector(0.95, 1.35, 5.0),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Lintel",
        unreal.Vector(0.0, 900.0, 420.0),
        unreal.Vector(5.6, 1.3, 0.85),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "OuterGate_Roof",
        unreal.Vector(0.0, 900.0, 495.0),
        unreal.Vector(6.2, 2.0, 0.9),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )

    # ------------------------------------------------------------------
    # Inner granary fortress wall & gatehouse at Y = 2500 (460cm doorway X: -230..230)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "InnerWall_West",
        unreal.Vector(-605.0, 2500.0, 220.0),
        unreal.Vector(7.5, 1.0, 4.4),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerWall_East",
        unreal.Vector(605.0, 2500.0, 220.0),
        unreal.Vector(7.5, 1.0, 4.4),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Pillar_W",
        unreal.Vector(-250.0, 2500.0, 260.0),
        unreal.Vector(1.0, 1.35, 5.2),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Pillar_E",
        unreal.Vector(250.0, 2500.0, 260.0),
        unreal.Vector(1.0, 1.35, 5.2),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Lintel",
        unreal.Vector(0.0, 2500.0, 435.0),
        unreal.Vector(5.8, 1.3, 0.85),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "InnerGate_Roof",
        unreal.Vector(0.0, 2500.0, 515.0),
        unreal.Vector(6.4, 2.1, 0.95),
        cone_mesh if cone_mesh else cube_mesh,
        timber_mat,
    )

    # ------------------------------------------------------------------
    # Central War Banner Plinth & Yuan-Army War Banner at (0, 1920, 0)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "WarBanner_Plinth",
        unreal.Vector(0.0, 1920.0, 30.0),
        unreal.Vector(2.2, 2.2, 0.6),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "WarBanner_Pole",
        unreal.Vector(0.0, 1920.0, 310.0),
        unreal.Vector(0.22, 0.22, 5.6),
        cyl_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "WarBanner_Flag",
        unreal.Vector(85.0, 1920.0, 470.0),
        unreal.Vector(1.5, 0.08, 1.8),
        cube_mesh,
        banner_mat,
    )

    # ------------------------------------------------------------------
    # Wu Chao Granary Command Tent (乌巢粮仓中军帐) at (0, 3950, 0)
    # ------------------------------------------------------------------
    spawn_static_shape(
        actor_sub,
        "WuChaoTent_Dais",
        unreal.Vector(0.0, 3950.0, 20.0),
        unreal.Vector(7.6, 4.6, 0.4),
        cube_mesh,
        stone_mat,
    )
    for pillar_label, px, py in [
        ("WuChaoTent_Pillar_SW", -320.0, 3760.0),
        ("WuChaoTent_Pillar_SE", 320.0, 3760.0),
        ("WuChaoTent_Pillar_NW", -320.0, 4140.0),
        ("WuChaoTent_Pillar_NE", 320.0, 4140.0),
    ]:
        spawn_static_shape(
            actor_sub,
            pillar_label,
            unreal.Vector(px, py, 215.0),
            unreal.Vector(0.36, 0.36, 3.9),
            cyl_mesh,
            timber_mat,
        )
    spawn_static_shape(
        actor_sub,
        "WuChaoTent_Canopy",
        unreal.Vector(0.0, 3950.0, 420.0),
        unreal.Vector(8.2, 5.2, 0.35),
        cube_mesh,
        canvas_mat,
    )
    spawn_static_shape(
        actor_sub,
        "WuChaoTent_Ridge",
        unreal.Vector(0.0, 3950.0, 505.0),
        unreal.Vector(6.6, 4.2, 1.4),
        cone_mesh if cone_mesh else cube_mesh,
        canvas_mat,
    )
    # Flanking crimson depot banners beside the Command Tent
    for side_tag, bx in [("W", -460.0), ("E", 460.0)]:
        spawn_static_shape(
            actor_sub,
            f"WuChaoTent_BannerPole_{side_tag}",
            unreal.Vector(bx, 3780.0, 240.0),
            unreal.Vector(0.16, 0.16, 4.6),
            cyl_mesh,
            timber_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"WuChaoTent_BannerFlag_{side_tag}",
            unreal.Vector(bx, 3740.0, 360.0),
            unreal.Vector(0.08, 1.1, 1.7),
            cube_mesh,
            banner_mat,
        )

    # ------------------------------------------------------------------
    # Distant Horizon Mountain Ridges (16) & 2 Ridge Watchtowers
    # ------------------------------------------------------------------
    spawn_distant_mountains_and_watchtowers(
        actor_sub, cube_mesh, cyl_mesh, cone_mesh, stone_mat, earth_mat, timber_mat, banner_mat
    )

    # ------------------------------------------------------------------
    # Sideline Ancient War Camp & Wu Chao Supply Depot Props (|X| >= 860)
    # ------------------------------------------------------------------
    # 1. Wooden Chevaux-de-frise / Barricades (拒马鹿砦)
    for label, cx, cy, cyaw in [
        ("ChevalDeFrise_C1_W", -885.0, 220.0, 5.0),
        ("ChevalDeFrise_C1_E", 885.0, 220.0, -5.0),
        ("ChevalDeFrise_OuterGate_W", -885.0, 740.0, 8.0),
        ("ChevalDeFrise_OuterGate_E", 885.0, 740.0, -8.0),
        ("ChevalDeFrise_C2_W", -885.0, 1280.0, 5.0),
        ("ChevalDeFrise_C2_E", 885.0, 1280.0, -5.0),
        ("ChevalDeFrise_InnerGate_W", -885.0, 2340.0, 8.0),
        ("ChevalDeFrise_InnerGate_E", 885.0, 2340.0, -8.0),
    ]:
        spawn_cheval_de_frise(actor_sub, label, cx, cy, cyaw, cube_mesh, cyl_mesh, timber_mat)

    # 2. War Drums on Platforms (战鼓台) near Banner Courtyard & Wu Chao Command Tent
    for label, dx, dy, dyaw in [
        ("WarDrumPlatform_Banner_W", -885.0, 1920.0, 0.0),
        ("WarDrumPlatform_Banner_E", 885.0, 1920.0, 180.0),
        ("WarDrumPlatform_Tent_W", -885.0, 3680.0, 0.0),
        ("WarDrumPlatform_Tent_E", 885.0, 3680.0, 180.0),
    ]:
        spawn_war_drum_platform(actor_sub, label, dx, dy, dyaw, cube_mesh, cyl_mesh, timber_mat, banner_mat)

    # 3. Weapon Racks (兵器架) tucked tightly against depot palisades
    for label, rx, ry, ryaw in [
        ("WeaponRack_C1_W", -905.0, -140.0, 0.0),
        ("WeaponRack_C1_E", 905.0, -140.0, 180.0),
        ("WeaponRack_C2_W", -905.0, 1600.0, 0.0),
        ("WeaponRack_C2_E", 905.0, 1600.0, 180.0),
        ("WeaponRack_C3_W", -905.0, 2860.0, 0.0),
        ("WeaponRack_C3_E", 905.0, 2860.0, 180.0),
    ]:
        spawn_weapon_rack(actor_sub, label, rx, ry, ryaw, cube_mesh, cyl_mesh, timber_mat, stone_mat)

    # 4. Rich Wu Chao Grain Sacks, Barrels & Crates (粮草堆) along depot walls & storehouses
    for label, sx, sy, syaw in [
        ("WuChaoSupply_C1_S_W", -890.0, 40.0, 4.0),
        ("WuChaoSupply_C1_S_E", 890.0, 40.0, -4.0),
        ("WuChaoSupply_C1_N_W", -890.0, 500.0, -5.0),
        ("WuChaoSupply_C1_N_E", 890.0, 500.0, 5.0),
        ("WuChaoSupply_C2_S_W", -890.0, 1100.0, 6.0),
        ("WuChaoSupply_C2_S_E", 890.0, 1100.0, -6.0),
        ("WuChaoSupply_C2_N_W", -890.0, 2120.0, -4.0),
        ("WuChaoSupply_C2_N_E", 890.0, 2120.0, 4.0),
        ("WuChaoSupply_C3_W", -890.0, 3280.0, 5.0),
        ("WuChaoSupply_C3_E", 890.0, 3280.0, -5.0),
    ]:
        spawn_granary_supply_cluster(actor_sub, label, sx, sy, syaw, cube_mesh, cyl_mesh, timber_mat, canvas_mat)

    # 5. Sideline Depot War Banners (label contains 'Banner' for wind animation)
    for label, bx, by, fdir in [
        ("SidelineDepot_C1_W", -910.0, 360.0, 1.0),
        ("SidelineDepot_C1_E", 910.0, 360.0, -1.0),
        ("SidelineDepot_C2_W", -910.0, 1760.0, 1.0),
        ("SidelineDepot_C2_E", 910.0, 1760.0, -1.0),
        ("SidelineDepot_C3_W", -910.0, 3920.0, 1.0),
        ("SidelineDepot_C3_E", 910.0, 3920.0, -1.0),
    ]:
        spawn_sideline_banner(actor_sub, label, bx, by, fdir, cube_mesh, cyl_mesh, timber_mat, banner_mat)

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
    # Battle Atmosphere Actor (wind-swaying banners & intense burning-granary embers)
    # ------------------------------------------------------------------
    atmo_cls = unreal.load_class(None, "/Script/Poying.PoyingBattleAtmosphereActor")
    if atmo_cls:
        atmo_actor = actor_sub.spawn_actor_from_class(atmo_cls, unreal.Vector(0.0, 1500.0, 100.0))
        atmo_actor.set_actor_label("BattleAtmosphere")
        try:
            atmo_actor.set_editor_property("ember_count", 44)
        except Exception as exc:
            unreal.log_warning(f"[build_ch2_night_raid] BattleAtmosphere ember_count skipped: {exc}")
        unreal.log("[build_ch2_night_raid] Spawned APoyingBattleAtmosphereActor as BattleAtmosphere (ember_count=44)")
    else:
        unreal.log_warning("[build_ch2_night_raid] /Script/Poying.PoyingBattleAtmosphereActor not found; skipping")

    # ------------------------------------------------------------------
    # Atmospheric Moonlit Night Lighting (100% movable -> zero unbuilt lighting)
    # ------------------------------------------------------------------
    moon = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 1800.0, 900.0),
        unreal.Rotator(roll=0.0, pitch=-45.0, yaw=135.0),
    )
    moon.set_actor_label("MoonLight")
    moon.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    moon.light_component.set_editor_property("atmosphere_sun_light", True)
    moon.light_component.set_editor_property("atmosphere_sun_light_index", 0)
    moon.light_component.set_intensity(1.1)
    moon.light_component.set_light_color(unreal.LinearColor(0.52, 0.64, 0.92, 1.0))

    sky_atmo = actor_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    sky_atmo.set_actor_label("SkyAtmosphere")

    sky_light = actor_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0.0, 1800.0, 500.0))
    sky_light.set_actor_label("SkyLight")
    sky_light.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_intensity(0.28)
    sky_light.light_component.set_editor_property("lower_hemisphere_is_black", False)
    sky_light.light_component.set_editor_property("lower_hemisphere_color", unreal.LinearColor(0.06, 0.08, 0.14, 1.0))

    height_fog = actor_sub.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 0.0))
    height_fog.set_actor_label("NightRaidMist")
    height_fog.component.set_editor_property("fog_density", 0.008)
    try:
        height_fog.component.set_editor_property(
            "fog_inscattering_luminance", unreal.LinearColor(0.08, 0.12, 0.22, 1.0)
        )
    except Exception as exc:
        unreal.log_warning(f"[build_ch2_night_raid] fog_inscattering_luminance skipped: {exc}")

    ppv = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0.0, 1800.0, 0.0))
    ppv.set_actor_label("NightRaidPostProcess")
    ppv.set_editor_property("unbound", True)
    pp_settings = ppv.get_editor_property("settings")
    pp_applied = []
    for prop_name, prop_val in [
        ("override_auto_exposure_min_brightness", True),
        ("auto_exposure_min_brightness", 1.0),
        ("override_auto_exposure_max_brightness", True),
        ("auto_exposure_max_brightness", 1.0),
        ("override_auto_exposure_bias", True),
        ("auto_exposure_bias", -1.1),
        ("override_bloom_intensity", True),
        ("bloom_intensity", 0.30),
    ]:
        try:
            pp_settings.set_editor_property(prop_name, prop_val)
            pp_applied.append(f"{prop_name}={prop_val}")
        except Exception as exc:
            unreal.log_warning(f"[build_ch2_night_raid] PostProcessSettings '{prop_name}' skipped: {exc}")
    ppv.set_editor_property("settings", pp_settings)
    unreal.log(f"[build_ch2_night_raid] NightRaidPostProcess settings applied: {', '.join(pp_applied)}")

    # ------------------------------------------------------------------
    # 12 Blazing Orange Campfire Braziers (warm dynamic PointLights, no shadows)
    # Illuminating the gates, grain corridors, banner plinth, and command tent
    # ------------------------------------------------------------------
    brazier_specs = [
        # Courtyard 1 grain corridor
        ("Brazier_Corridor1_W", (-720.0, 320.0, 240.0)),
        ("Brazier_Corridor1_E", (720.0, 320.0, 240.0)),
        # Outer gate (Y = 900)
        ("Brazier_OuterGate_W", (-280.0, 860.0, 260.0)),
        ("Brazier_OuterGate_E", (280.0, 860.0, 260.0)),
        # Courtyard 2 grain corridor & War Banner Plinth
        ("Brazier_Corridor2_W", (-740.0, 1460.0, 240.0)),
        ("Brazier_Corridor2_E", (740.0, 1460.0, 240.0)),
        ("Brazier_Banner_W", (-220.0, 1920.0, 240.0)),
        ("Brazier_Banner_E", (220.0, 1920.0, 240.0)),
        # Inner gate (Y = 2500)
        ("Brazier_InnerGate_W", (-290.0, 2460.0, 260.0)),
        ("Brazier_InnerGate_E", (290.0, 2460.0, 260.0)),
        # Wu Chao Granary Command Tent (Y = 3950)
        ("Brazier_WuChaoTent_W", (-420.0, 3820.0, 280.0)),
        ("Brazier_WuChaoTent_E", (420.0, 3820.0, 280.0)),
    ]
    for label, (bx, by, bz) in brazier_specs:
        # Grounded stone brazier stand beneath each flame point light
        spawn_static_shape(
            actor_sub,
            f"{label}_Stand",
            unreal.Vector(bx, by, 55.0),
            unreal.Vector(0.55, 0.55, 1.1),
            cyl_mesh,
            stone_mat,
        )
        brazier = actor_sub.spawn_actor_from_class(unreal.PointLight, unreal.Vector(bx, by, bz))
        brazier.set_actor_label(label)
        plc = brazier.point_light_component
        plc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        plc.set_light_color(unreal.LinearColor(1.0, 0.42, 0.10, 1.0))
        plc.set_intensity(1200.0)
        plc.set_editor_property("attenuation_radius", 1100.0)
        plc.set_editor_property("cast_shadows", False)

    # ------------------------------------------------------------------
    # NavMeshBoundsVolume & PlayerStart (facing +Y)
    # ------------------------------------------------------------------
    nav = actor_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0.0, 1800.0, 100.0))
    nav.set_actor_label("NightRaidNavMesh")
    nav.set_actor_scale3d(unreal.Vector(22.0, 52.0, 5.0))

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
    unreal.log("[build_ch2_night_raid] L_Ch2_NightRaid moonlit Wu Chao supply-depot map generated and saved!")


def main():
    assets = load_existing_assets()
    build_ch2_night_raid_map(assets)


if __name__ == "__main__":
    main()
