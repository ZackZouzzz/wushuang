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


def spawn_canyon_cliffs(actor_sub, cube_mesh, cone_mesh, stone_mat, earth_mat):
    """Two-mountain canyon gorge walls ('两山夹一关') + distant twilight peaks."""
    # Inner cliff wall tier hugging outside the 750cm fortress walls (X = +-1750..+-2150, Y = -1100..5650)
    west_inner = [
        (-1100.0, 1820.0, 8.2, 9.6, 21.5, 11.0, -5.0, 8.0, True),
        (-350.0, 1940.0, 9.0, 10.2, 26.0, -14.0, 6.0, -7.0, False),
        (400.0, 1780.0, 8.6, 9.8, 23.5, 8.0, -4.0, 10.0, True),
        (1150.0, 1980.0, 9.4, 10.6, 29.0, -18.0, 7.0, -6.0, True),
        (1900.0, 1800.0, 8.5, 9.4, 24.5, 15.0, -6.0, 9.0, False),
        (2650.0, 2020.0, 9.8, 10.8, 30.5, -11.0, 5.0, -8.0, True),
        (3400.0, 1840.0, 8.8, 9.8, 25.0, 19.0, -7.0, 7.0, False),
        (4150.0, 1960.0, 9.6, 10.4, 28.5, -9.0, 6.0, -10.0, True),
        (4900.0, 1860.0, 9.2, 10.2, 31.0, 13.0, -5.0, 8.0, True),
        (5650.0, 2050.0, 10.5, 11.0, 27.5, -16.0, 4.0, -7.0, False),
    ]
    east_inner = [
        (-1050.0, 1860.0, 8.5, 9.8, 22.5, -12.0, 5.0, -9.0, False),
        (-300.0, 1790.0, 8.8, 9.5, 25.0, 16.0, -6.0, 7.0, True),
        (450.0, 1960.0, 9.4, 10.4, 28.0, -9.0, 7.0, -8.0, True),
        (1200.0, 1810.0, 8.6, 9.6, 24.0, 14.0, -5.0, 10.0, False),
        (1950.0, 2010.0, 9.8, 10.8, 30.0, -17.0, 6.0, -6.0, True),
        (2700.0, 1830.0, 8.7, 9.8, 25.5, 12.0, -7.0, 9.0, False),
        (3450.0, 1990.0, 9.5, 10.5, 29.5, -15.0, 5.0, -8.0, True),
        (4200.0, 1850.0, 9.0, 10.0, 26.5, 18.0, -4.0, 7.0, True),
        (4950.0, 2040.0, 10.0, 10.8, 31.0, -10.0, 6.0, -9.0, False),
        (5700.0, 1900.0, 9.6, 10.6, 28.0, 15.0, -5.0, 8.0, True),
    ]
    for side_tag, side_sign, specs in [("W", -1.0, west_inner), ("E", 1.0, east_inner)]:
        for idx, (cy, x_abs, sx, sy, sz, yaw, pitch, roll, is_stone) in enumerate(specs, start=1):
            spawn_static_shape(
                actor_sub,
                f"CanyonCliff_Inner_{side_tag}_{idx:02d}",
                unreal.Vector(side_sign * x_abs, cy, sz * 50.0 - 140.0),
                unreal.Vector(sx, sy, sz),
                cube_mesh,
                stone_mat if is_stone else earth_mat,
                unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw),
            )

    # Outer high ridge tier (X = +-2450..+-3180, heights 2800..3800 cm, 16 massive monoliths & crag spires)
    outer_specs = [
        (-1200.0, 2620.0, 12.5, 13.0, 31.0, 18.0, -6.0, 9.0, True, False),
        (-200.0, 2880.0, 14.0, 14.0, 36.0, -22.0, 5.0, -7.0, False, True),
        (800.0, 2560.0, 12.0, 13.5, 33.5, 14.0, -5.0, 8.0, True, False),
        (1800.0, 3020.0, 15.0, 14.5, 38.0, -16.0, 7.0, -9.0, True, True),
        (2800.0, 2680.0, 13.0, 13.0, 34.5, 21.0, -6.0, 7.0, False, False),
        (3800.0, 3120.0, 14.5, 15.0, 37.5, -19.0, 4.0, -8.0, True, True),
        (4800.0, 2740.0, 13.5, 14.0, 35.0, 12.0, -5.0, 9.0, False, False),
        (5800.0, 3060.0, 15.0, 15.0, 38.0, -14.0, 6.0, -6.0, True, True),
    ]
    for side_tag, side_sign in [("W", -1.0), ("E", 1.0)]:
        for idx, (cy, x_abs, sx, sy, sz, yaw, pitch, roll, is_stone, is_spire) in enumerate(outer_specs, start=1):
            y_jitter = 180.0 if side_sign > 0.0 else 0.0
            x_jitter = 110.0 if (side_sign > 0.0 and idx % 2 == 0) else 0.0
            mesh = cone_mesh if (is_spire and cone_mesh) else cube_mesh
            spawn_static_shape(
                actor_sub,
                f"CanyonCliff_Ridge_{side_tag}_{idx:02d}",
                unreal.Vector(side_sign * (x_abs + x_jitter), cy + y_jitter, sz * 50.0 - 180.0),
                unreal.Vector(sx, sy, sz),
                mesh,
                stone_mat if is_stone else earth_mat,
                unreal.Rotator(roll=roll * side_sign, pitch=pitch, yaw=yaw * side_sign),
            )

    # Distant twilight mountain peaks behind Hulao Keep (Y = 6600..9400)
    distant_peaks = [
        ("DistantPeak_01", -3600.0, 7200.0, 22.0, 20.0, 44.0, 15.0, True, True),
        ("DistantPeak_02", -2350.0, 8200.0, 26.0, 22.0, 52.0, -12.0, False, True),
        ("DistantPeak_03", -1150.0, 7000.0, 20.0, 18.0, 38.0, 22.0, True, False),
        ("DistantPeak_04", -450.0, 9100.0, 28.0, 24.0, 56.0, -8.0, True, True),
        ("DistantPeak_05", 520.0, 8600.0, 24.0, 22.0, 48.0, 17.0, False, True),
        ("DistantPeak_06", 1550.0, 7100.0, 21.0, 19.0, 40.0, -19.0, True, False),
        ("DistantPeak_07", 2550.0, 8400.0, 27.0, 23.0, 54.0, 11.0, True, True),
        ("DistantPeak_08", 3650.0, 7400.0, 23.0, 21.0, 45.0, -14.0, False, True),
        ("DistantPeak_09", 0.0, 9450.0, 30.0, 22.0, 46.0, 6.0, False, False),
    ]
    for label, px, py, sx, sy, sz, yaw, is_stone, is_cone in distant_peaks:
        mesh = cone_mesh if (is_cone and cone_mesh) else cube_mesh
        spawn_static_shape(
            actor_sub,
            label,
            unreal.Vector(px, py, sz * 50.0 - 250.0),
            unreal.Vector(sx, sy, sz),
            mesh,
            stone_mat if is_stone else earth_mat,
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw),
        )


def spawn_hulao_keep_citadel(actor_sub, cube_mesh, cyl_mesh, cone_mesh, stone_mat, timber_mat, banner_mat, canvas_mat):
    """Multi-tiered ancient Chinese fortress keep (虎牢关重檐主城楼), twin flanking gatehouses & summit beacon."""
    # Lower battered stone bastion & parapet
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
        "HulaoKeep_BastionTerrace",
        unreal.Vector(0.0, 4010.0, 45.0),
        unreal.Vector(11.6, 1.4, 0.9),
        cube_mesh,
        stone_mat,
    )
    for idx, cx in enumerate([-560.0, -370.0, -185.0, 0.0, 185.0, 370.0, 560.0], start=1):
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_BastionCrenel_{idx:02d}",
            unreal.Vector(cx, 4035.0, 635.0),
            unreal.Vector(1.05, 0.45, 0.75),
            cube_mesh,
            stone_mat,
        )

    # Tier 1 Story: Upper Keep Hall + crimson front colonnade & fascia trim
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_UpperKeep",
        unreal.Vector(0.0, 4250.0, 760.0),
        unreal.Vector(10.6, 3.6, 3.2),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_LowerCrimsonTrim",
        unreal.Vector(0.0, 4250.0, 915.0),
        unreal.Vector(11.1, 3.9, 0.24),
        cube_mesh,
        banner_mat,
    )
    for idx, px in enumerate([-420.0, -160.0, 160.0, 420.0], start=1):
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_FrontPillar_{idx:02d}",
            unreal.Vector(px, 4062.0, 760.0),
            unreal.Vector(0.28, 0.28, 3.1),
            cyl_mesh,
            banner_mat,
        )

    # Tier 1 Heavy Sloped Upturned Eaves (下重檐)
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_LowerEaves",
        unreal.Vector(0.0, 4250.0, 955.0),
        unreal.Vector(12.8, 4.9, 0.35),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_LowerRoofSlope_Front",
        unreal.Vector(0.0, 4085.0, 1005.0),
        unreal.Vector(12.4, 2.3, 0.24),
        cube_mesh,
        timber_mat,
        unreal.Rotator(roll=-18.0, pitch=0.0, yaw=0.0),
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_LowerRoofSlope_Back",
        unreal.Vector(0.0, 4415.0, 1005.0),
        unreal.Vector(12.4, 2.3, 0.24),
        cube_mesh,
        timber_mat,
        unreal.Rotator(roll=18.0, pitch=0.0, yaw=0.0),
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_LowerEaveCrimsonBand",
        unreal.Vector(0.0, 3995.0, 965.0),
        unreal.Vector(13.0, 0.22, 0.22),
        cube_mesh,
        banner_mat,
    )
    for side_tag, sgn in [("W", -1.0), ("E", 1.0)]:
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_LowerFlyingEave_{side_tag}",
            unreal.Vector(sgn * 675.0, 4250.0, 990.0),
            unreal.Vector(1.85, 4.9, 0.26),
            cube_mesh,
            timber_mat,
            unreal.Rotator(roll=0.0, pitch=sgn * 20.0, yaw=0.0),
        )
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_LowerFlyingTrim_{side_tag}",
            unreal.Vector(sgn * 725.0, 4250.0, 1015.0),
            unreal.Vector(0.85, 5.05, 0.16),
            cube_mesh,
            banner_mat,
            unreal.Rotator(roll=0.0, pitch=sgn * 24.0, yaw=0.0),
        )

    # Tier 2 Story: Crown Pavilion
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_CrownPavilion",
        unreal.Vector(0.0, 4250.0, 1140.0),
        unreal.Vector(7.0, 2.8, 2.4),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_UpperCrimsonTrim",
        unreal.Vector(0.0, 4250.0, 1255.0),
        unreal.Vector(7.4, 3.1, 0.22),
        cube_mesh,
        banner_mat,
    )

    # Tier 2 Grand Upturned Double-Eave Roof (上重檐庑殿顶)
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_UpperEaves",
        unreal.Vector(0.0, 4250.0, 1285.0),
        unreal.Vector(9.6, 4.3, 0.30),
        cube_mesh,
        timber_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_UpperRoofSlope_Front",
        unreal.Vector(0.0, 4125.0, 1360.0),
        unreal.Vector(9.1, 2.5, 0.26),
        cube_mesh,
        timber_mat,
        unreal.Rotator(roll=-25.0, pitch=0.0, yaw=0.0),
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_UpperRoofSlope_Back",
        unreal.Vector(0.0, 4375.0, 1360.0),
        unreal.Vector(9.1, 2.5, 0.26),
        cube_mesh,
        timber_mat,
        unreal.Rotator(roll=25.0, pitch=0.0, yaw=0.0),
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_UpperEaveCrimsonBand",
        unreal.Vector(0.0, 4030.0, 1295.0),
        unreal.Vector(9.8, 0.22, 0.20),
        cube_mesh,
        banner_mat,
    )
    for side_tag, sgn in [("W", -1.0), ("E", 1.0)]:
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_UpperFlyingEave_{side_tag}",
            unreal.Vector(sgn * 515.0, 4250.0, 1320.0),
            unreal.Vector(1.7, 4.35, 0.24),
            cube_mesh,
            timber_mat,
            unreal.Rotator(roll=0.0, pitch=sgn * 24.0, yaw=0.0),
        )
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_UpperFlyingTrim_{side_tag}",
            unreal.Vector(sgn * 555.0, 4250.0, 1345.0),
            unreal.Vector(0.75, 4.5, 0.16),
            cube_mesh,
            banner_mat,
            unreal.Rotator(roll=0.0, pitch=sgn * 28.0, yaw=0.0),
        )
    # Grand Main Roof Ridge (正脊) & upturned ridge-end finials (鸱吻)
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_GrandRoofRidge",
        unreal.Vector(0.0, 4250.0, 1445.0),
        unreal.Vector(6.4, 0.65, 0.55),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_RidgeCrimsonCrest",
        unreal.Vector(0.0, 4250.0, 1478.0),
        unreal.Vector(6.6, 0.35, 0.20),
        cube_mesh,
        banner_mat,
    )
    for side_tag, sgn in [("W", -1.0), ("E", 1.0)]:
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_RidgeFinial_{side_tag}",
            unreal.Vector(sgn * 335.0, 4250.0, 1495.0),
            unreal.Vector(0.55, 0.50, 0.85),
            cube_mesh,
            stone_mat,
            unreal.Rotator(roll=0.0, pitch=sgn * 22.0, yaw=0.0),
        )

    # Blazing Summit Signal Beacon (狼烟烽火台) atop Hulao Keep
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_SummitBeaconPedestal",
        unreal.Vector(0.0, 4250.0, 1515.0),
        unreal.Vector(1.35, 1.35, 0.55),
        cube_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_SummitBeaconBowl",
        unreal.Vector(0.0, 4250.0, 1560.0),
        unreal.Vector(1.15, 1.15, 0.42),
        cyl_mesh,
        stone_mat,
    )
    spawn_static_shape(
        actor_sub,
        "HulaoKeep_SummitBeaconFlame",
        unreal.Vector(0.0, 4250.0, 1625.0),
        unreal.Vector(0.95, 0.95, 1.35),
        cone_mesh if cone_mesh else cube_mesh,
        banner_mat,
    )
    beacon_light = actor_sub.spawn_actor_from_class(
        unreal.PointLight,
        unreal.Vector(0.0, 4250.0, 1680.0),
    )
    beacon_light.set_actor_label("HulaoKeep_SummitBeaconLight")
    beacon_plc = beacon_light.point_light_component
    beacon_plc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    beacon_plc.set_light_color(unreal.LinearColor(1.0, 0.42, 0.10, 1.0))
    beacon_plc.set_intensity(1800.0)
    beacon_plc.set_editor_property("attenuation_radius", 2200.0)
    beacon_plc.set_editor_property("cast_shadows", False)

    # Twin Grand Flanking Stone Gatehouses projecting forward at X = +-710, Y = 4060
    for side_tag, sgn in [("W", -1.0), ("E", 1.0)]:
        gx = sgn * 710.0
        gy = 4060.0
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_GatehouseBase_{side_tag}",
            unreal.Vector(gx, gy, 270.0),
            unreal.Vector(2.8, 2.6, 5.4),
            cube_mesh,
            stone_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_GatehouseParapet_{side_tag}",
            unreal.Vector(gx, gy, 555.0),
            unreal.Vector(3.15, 2.95, 0.45),
            cube_mesh,
            stone_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_GatehouseChamber_{side_tag}",
            unreal.Vector(gx, gy, 670.0),
            unreal.Vector(2.35, 2.2, 1.9),
            cube_mesh,
            timber_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_GatehouseTrim_{side_tag}",
            unreal.Vector(gx, gy, 768.0),
            unreal.Vector(2.65, 2.5, 0.20),
            cube_mesh,
            banner_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_GatehouseEaves_{side_tag}",
            unreal.Vector(gx, gy, 795.0),
            unreal.Vector(3.55, 3.35, 0.28),
            cube_mesh,
            timber_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_GatehouseRoof_{side_tag}",
            unreal.Vector(gx, gy, 880.0),
            unreal.Vector(3.15, 2.95, 1.45),
            cone_mesh if cone_mesh else cube_mesh,
            timber_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"HulaoKeep_GatehouseBanner_{side_tag}",
            unreal.Vector(gx, gy - 145.0, 625.0),
            unreal.Vector(1.05, 0.09, 1.75),
            cube_mesh,
            banner_mat,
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


def spawn_siege_warfare_props(actor_sub, cube_mesh, cyl_mesh, stone_mat, timber_mat, banner_mat, canvas_mat):
    """Siege ladders, iron-tipped barricades, war drum platforms & chariot wreckage strictly outside |X| >= 980."""
    # 1. Six tall angled Siege Ladders (攻城云梯) leaning against the West & East fortress walls
    ladder_specs = [
        ("W", -1.0, -100.0),
        ("W", -1.0, 1520.0),
        ("W", -1.0, 3180.0),
        ("E", 1.0, 380.0),
        ("E", 1.0, 2060.0),
        ("E", 1.0, 3580.0),
    ]
    for idx, (side_tag, sgn, ly) in enumerate(ladder_specs, start=1):
        # Base at |X| = 1015, Z = 0; top leaning onto wall parapet at |X| = 1138, Z = 755
        rail_pitch = -sgn * 9.25
        for rail_tag, y_off in [("L", -42.0), ("R", 42.0)]:
            spawn_static_shape(
                actor_sub,
                f"SiegeLadder_{idx:02d}_{side_tag}_Rail_{rail_tag}",
                unreal.Vector(sgn * 1076.5, ly + y_off, 377.5),
                unreal.Vector(0.14, 0.14, 7.65),
                cube_mesh,
                timber_mat,
                unreal.Rotator(roll=0.0, pitch=rail_pitch, yaw=0.0),
            )
        for rung_idx in range(1, 13):
            t = (rung_idx - 0.5) / 12.0
            rx = sgn * (1015.0 + 123.0 * t)
            rz = 755.0 * t
            spawn_static_shape(
                actor_sub,
                f"SiegeLadder_{idx:02d}_{side_tag}_Rung_{rung_idx:02d}",
                unreal.Vector(rx, ly, rz),
                unreal.Vector(0.10, 0.92, 0.10),
                cube_mesh,
                timber_mat,
            )

    # 2. Eight Iron-Tipped Barricades (拒马阵) lining the wall bases (|X| = 1005..1105)
    barricade_specs = [
        ("W", -1.0, -420.0),
        ("W", -1.0, 1260.0),
        ("W", -1.0, 1780.0),
        ("W", -1.0, 2860.0),
        ("E", 1.0, -420.0),
        ("E", 1.0, 140.0),
        ("E", 1.0, 1720.0),
        ("E", 1.0, 3260.0),
    ]
    for idx, (side_tag, sgn, by) in enumerate(barricade_specs, start=1):
        bx = sgn * 1055.0
        spawn_static_shape(
            actor_sub,
            f"IronBarricade_{idx:02d}_{side_tag}_Beam",
            unreal.Vector(bx, by, 52.0),
            unreal.Vector(0.22, 2.2, 0.22),
            cube_mesh,
            timber_mat,
        )
        for stake_idx, y_off in enumerate([-72.0, 0.0, 72.0], start=1):
            # Forward-angled stake pointing inward toward the pass + counter-brace stake
            spawn_static_shape(
                actor_sub,
                f"IronBarricade_{idx:02d}_{side_tag}_StakeA_{stake_idx}",
                unreal.Vector(bx, by + y_off, 58.0),
                unreal.Vector(0.12, 0.12, 1.50),
                cube_mesh,
                timber_mat,
                unreal.Rotator(roll=0.0, pitch=sgn * 38.0, yaw=0.0),
            )
            spawn_static_shape(
                actor_sub,
                f"IronBarricade_{idx:02d}_{side_tag}_StakeB_{stake_idx}",
                unreal.Vector(bx, by + y_off, 58.0),
                unreal.Vector(0.12, 0.12, 1.50),
                cube_mesh,
                timber_mat,
                unreal.Rotator(roll=0.0, pitch=-sgn * 38.0, yaw=0.0),
            )
            # Stone/iron spike tip cap facing the causeway (|X| = 1009 >= 980)
            spawn_static_shape(
                actor_sub,
                f"IronBarricade_{idx:02d}_{side_tag}_Spike_{stake_idx}",
                unreal.Vector(bx - sgn * 44.0, by + y_off, 112.0),
                unreal.Vector(0.15, 0.15, 0.30),
                cube_mesh,
                stone_mat,
                unreal.Rotator(roll=0.0, pitch=sgn * 38.0, yaw=0.0),
            )

    # 3. Four War Drum Platforms (战鼓台) tucked against the wall flanks (inner edge |X| = 1000 >= 980)
    drum_specs = [
        ("E", 1.0, -260.0),
        ("W", -1.0, 1650.0),
        ("E", 1.0, 2940.0),
        ("W", -1.0, 3420.0),
    ]
    for idx, (side_tag, sgn, dy) in enumerate(drum_specs, start=1):
        dx = sgn * 1065.0
        spawn_static_shape(
            actor_sub,
            f"WarDrumPlatform_{idx:02d}_{side_tag}_Dais",
            unreal.Vector(dx, dy, 42.5),
            unreal.Vector(1.3, 2.0, 0.85),
            cube_mesh,
            timber_mat,
        )
        for post_tag, y_off in [("S", -62.0), ("N", 62.0)]:
            spawn_static_shape(
                actor_sub,
                f"WarDrumPlatform_{idx:02d}_{side_tag}_Post_{post_tag}",
                unreal.Vector(dx, dy + y_off, 130.0),
                unreal.Vector(0.16, 0.16, 1.35),
                cube_mesh,
                timber_mat,
            )
        # Crimson war drum shell + pale canvas drumheads facing the battlefield
        spawn_static_shape(
            actor_sub,
            f"WarDrumPlatform_{idx:02d}_{side_tag}_DrumBody",
            unreal.Vector(dx, dy, 152.0),
            unreal.Vector(0.95, 0.95, 0.84),
            cyl_mesh,
            banner_mat,
            unreal.Rotator(roll=0.0, pitch=90.0, yaw=0.0),
        )
        spawn_static_shape(
            actor_sub,
            f"WarDrumPlatform_{idx:02d}_{side_tag}_DrumHead",
            unreal.Vector(dx, dy, 152.0),
            unreal.Vector(0.84, 0.84, 0.88),
            cyl_mesh,
            canvas_mat,
            unreal.Rotator(roll=0.0, pitch=90.0, yaw=0.0),
        )
        # Wind-animated war drum banner (label includes "Banner")
        spawn_static_shape(
            actor_sub,
            f"WarDrumBanner_{idx:02d}_{side_tag}_Pole",
            unreal.Vector(dx + sgn * 35.0, dy + 82.0, 220.0),
            unreal.Vector(0.12, 0.12, 3.2),
            cyl_mesh,
            timber_mat,
        )
        spawn_static_shape(
            actor_sub,
            f"WarDrumBanner_{idx:02d}_{side_tag}_Flag",
            unreal.Vector(dx - sgn * 15.0, dy + 82.0, 310.0),
            unreal.Vector(0.95, 0.07, 1.35),
            cube_mesh,
            banner_mat,
        )

    # 4. Four Shattered Chariot / Cart Wreckage Clusters along the wall flanks (|X| = 995..1115)
    wreck_specs = [
        ("W", -1.0, 520.0),
        ("E", 1.0, 1380.0),
        ("W", -1.0, 2180.0),
        ("E", 1.0, 3760.0),
    ]
    for idx, (side_tag, sgn, wy) in enumerate(wreck_specs, start=1):
        wx = sgn * 1055.0
        spawn_static_shape(
            actor_sub,
            f"ChariotWreck_{idx:02d}_{side_tag}_Bed",
            unreal.Vector(wx, wy, 42.0),
            unreal.Vector(1.05, 1.75, 0.26),
            cube_mesh,
            timber_mat,
            unreal.Rotator(roll=12.0, pitch=sgn * 16.0, yaw=sgn * 14.0),
        )
        spawn_static_shape(
            actor_sub,
            f"ChariotWreck_{idx:02d}_{side_tag}_Wheel",
            unreal.Vector(wx - sgn * 32.0, wy + 78.0, 34.0),
            unreal.Vector(0.76, 0.76, 0.14),
            cyl_mesh,
            timber_mat,
            unreal.Rotator(roll=18.0, pitch=70.0, yaw=sgn * 22.0),
        )
        spawn_static_shape(
            actor_sub,
            f"ChariotWreck_{idx:02d}_{side_tag}_Shaft",
            unreal.Vector(wx + sgn * 12.0, wy - 105.0, 22.0),
            unreal.Vector(0.14, 1.55, 0.14),
            cube_mesh,
            timber_mat,
            unreal.Rotator(roll=-14.0, pitch=sgn * 8.0, yaw=-sgn * 18.0),
        )
        spawn_static_shape(
            actor_sub,
            f"ChariotWreck_{idx:02d}_{side_tag}_TornCanvas",
            unreal.Vector(wx + sgn * 8.0, wy + 12.0, 62.0),
            unreal.Vector(0.92, 1.20, 0.10),
            cube_mesh,
            canvas_mat,
            unreal.Rotator(roll=15.0, pitch=sgn * 18.0, yaw=sgn * 10.0),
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
    # Towering Canyon Cliff Walls ("两山夹一关") & Distant Twilight Peaks
    # ------------------------------------------------------------------
    spawn_canyon_cliffs(actor_sub, cube_mesh, cone_mesh, stone_mat, earth_mat)

    # ------------------------------------------------------------------
    # Siege Warfare Props Along Wall Flanks (Strictly Outside |X| >= 980)
    # ------------------------------------------------------------------
    spawn_siege_warfare_props(actor_sub, cube_mesh, cyl_mesh, stone_mat, timber_mat, banner_mat, canvas_mat)

    # ------------------------------------------------------------------
    # Grand Hulao Keep Citadel Backdrop at Y = 4250 (虎牢关重檐主城楼)
    # ------------------------------------------------------------------
    spawn_hulao_keep_citadel(actor_sub, cube_mesh, cyl_mesh, cone_mesh, stone_mat, timber_mat, banner_mat, canvas_mat)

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
    # Battle Atmosphere Actor (sunset siege embers & wind-animated banners)
    # ------------------------------------------------------------------
    atmo_cls = unreal.load_class(None, "/Script/Poying.PoyingBattleAtmosphereActor")
    if atmo_cls is not None:
        atmo_actor = actor_sub.spawn_actor_from_class(atmo_cls, unreal.Vector(0.0, 1800.0, 100.0))
        atmo_actor.set_actor_label("BattleAtmosphere")
        try:
            atmo_actor.set_editor_property("ember_count", 40)
        except Exception as exc:
            unreal.log_warning(f"[build_ch3_hulao_pass] BattleAtmosphere ember_count skipped: {exc}")
        unreal.log("[build_ch3_hulao_pass] Spawned BattleAtmosphere (ember_count=40).")
    else:
        unreal.log_warning("[build_ch3_hulao_pass] /Script/Poying.PoyingBattleAtmosphereActor not found; skipped.")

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
