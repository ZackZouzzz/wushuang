"""Build Sprint 21 Combat VFX Master Materials, Guan Yu VFX DataAsset, and L_CombatVFX_Test studio map (UE 5.8).

Assets generated/updated:
  A. /Game/Poying/VFX/Materials/M_Poying_SlashArc_Master
  B. /Game/Poying/VFX/Materials/M_Poying_Shockwave_Master
  C. /Game/Poying/VFX/Data/DA_VFX_GuanYu_Guandao
  D. /Game/Poying/Maps/L_CombatVFX_Test
"""

import unreal


ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

VFX_MAT_DIR = "/Game/Poying/VFX/Materials"
VFX_DATA_DIR = "/Game/Poying/VFX/Data"
MAP_DIR = "/Game/Poying/Maps"

SLASH_ARC_MAT_NAME = "M_Poying_SlashArc_Master"
SHOCKWAVE_MAT_NAME = "M_Poying_Shockwave_Master"
GUANYU_VFX_DA_NAME = "DA_VFX_GuanYu_Guandao"
VFX_TEST_MAP_NAME = "L_CombatVFX_Test"

SLASH_ARC_MAT_PATH = f"{VFX_MAT_DIR}/{SLASH_ARC_MAT_NAME}"
SHOCKWAVE_MAT_PATH = f"{VFX_MAT_DIR}/{SHOCKWAVE_MAT_NAME}"
GUANYU_VFX_DA_PATH = f"{VFX_DATA_DIR}/{GUANYU_VFX_DA_NAME}"
VFX_TEST_MAP_PATH = f"{MAP_DIR}/{VFX_TEST_MAP_NAME}"

STONE_MAT_PATH = "/Game/Poying/Materials/M_Camp_Stone"
FALLBACK_GRID_MAT_PATH = "/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial"
CUBE_MESH_PATH = "/Engine/BasicShapes/Cube.Cube"
BP_DIRECTOR_PATH = "/Game/Poying/Blueprints/BP_DrillArenaDirector"
BP_GAMEMODE_PATH = "/Game/Poying/Blueprints/BP_PoyingGameMode"
VFX_DATA_ASSET_CLASS_PATH = "/Script/Poying.PoyingVfxDataAsset"


def log_info(msg: str) -> None:
    unreal.log(f"[BuildCombatVfxAssets] {msg}")


def log_warn(msg: str) -> None:
    unreal.log_warning(f"[BuildCombatVfxAssets] {msg}")


def ensure_dir(path: str) -> None:
    if not EDITOR_ASSET.does_directory_exist(path):
        EDITOR_ASSET.make_directory(path)


def safe_set_property(obj, prop_name: str, value) -> bool:
    try:
        obj.set_editor_property(prop_name, value)
        return True
    except Exception as exc:
        log_warn(f"Could not set property '{prop_name}' on {obj}: {exc}")
        return False


def create_or_reset_material(asset_name: str, package_path: str) -> unreal.Material:
    ensure_dir(package_path)
    full_path = f"{package_path}/{asset_name}"
    if EDITOR_ASSET.does_asset_exist(full_path):
        mat = EDITOR_ASSET.load_asset(full_path)
        if not isinstance(mat, unreal.Material):
            raise RuntimeError(f"Existing asset at {full_path} is not a Material: {mat}")
        MEL.delete_all_material_expressions(mat)
        log_info(f"Reset existing Material '{full_path}' for clean rebuild.")
    else:
        factory = unreal.MaterialFactoryNew()
        mat = ASSET_TOOLS.create_asset(asset_name, package_path, unreal.Material, factory)
        if mat is None:
            raise RuntimeError(f"Failed to create Material: {full_path}")
        log_info(f"Created new Material '{full_path}'.")

    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    return mat


# ---------------------------------------------------------------------------
# Material Graph Helpers
# ---------------------------------------------------------------------------

def _scalar_param(mat, name: str, default_value: float, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", float(default_value))
    return node


def _vector_param(mat, name: str, rgba, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property(
        "default_value",
        unreal.LinearColor(float(rgba[0]), float(rgba[1]), float(rgba[2]), float(rgba[3])),
    )
    return node


def _const(mat, value: float, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", float(value))
    return node


def _mask(mat, src, r: bool = False, g: bool = False, b: bool = False, a: bool = False, x: int = 0, y: int = 0):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
    node.set_editor_property("r", r)
    node.set_editor_property("g", g)
    node.set_editor_property("b", b)
    node.set_editor_property("a", a)
    MEL.connect_material_expressions(src, "", node, "")
    return node


def _add(mat, a, b, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, x, y)
    MEL.connect_material_expressions(a, "", node, "A")
    MEL.connect_material_expressions(b, "", node, "B")
    return node


def _sub(mat, a, b, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionSubtract, x, y)
    MEL.connect_material_expressions(a, "", node, "A")
    MEL.connect_material_expressions(b, "", node, "B")
    return node


def _mul(mat, a, b, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, x, y)
    MEL.connect_material_expressions(a, "", node, "A")
    MEL.connect_material_expressions(b, "", node, "B")
    return node


def _div(mat, a, b, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionDivide, x, y)
    MEL.connect_material_expressions(a, "", node, "A")
    MEL.connect_material_expressions(b, "", node, "B")
    return node


def _pow(mat, base, exp, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionPower, x, y)
    MEL.connect_material_expressions(base, "", node, "Base")
    MEL.connect_material_expressions(exp, "", node, "Exp")
    return node


def _saturate(mat, src, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionSaturate, x, y)
    MEL.connect_material_expressions(src, "", node, "")
    return node


def _one_minus(mat, src, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionOneMinus, x, y)
    MEL.connect_material_expressions(src, "", node, "")
    return node


def _abs(mat, src, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionAbs, x, y)
    MEL.connect_material_expressions(src, "", node, "")
    return node


def _lerp(mat, a, b, alpha, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    MEL.connect_material_expressions(a, "", node, "A")
    MEL.connect_material_expressions(b, "", node, "B")
    MEL.connect_material_expressions(alpha, "", node, "Alpha")
    return node


def _append(mat, a, b, x: int, y: int):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionAppendVector, x, y)
    MEL.connect_material_expressions(a, "", node, "A")
    MEL.connect_material_expressions(b, "", node, "B")
    return node


# ---------------------------------------------------------------------------
# Asset A: M_Poying_SlashArc_Master
# ---------------------------------------------------------------------------

def build_slash_arc_master_material() -> unreal.Material:
    mat = create_or_reset_material(SLASH_ARC_MAT_NAME, VFX_MAT_DIR)

    # Vector Parameters (exact names matching APoyingSlashArcActor)
    body_color = _vector_param(mat, "BodyColorParam", (0.08, 0.86, 0.78, 1.0), -1400, -700)
    edge_color = _vector_param(mat, "EdgeColorParam", (1.0, 0.80, 0.25, 1.0), -1400, -480)
    highlight_color = _vector_param(mat, "HighlightColorParam", (1.0, 1.0, 1.0, 1.0), -1400, -260)

    # Scalar Parameters
    emissive_intensity = _scalar_param(mat, "EmissiveIntensityParam", 3.2, -300, -420)
    opacity_param = _scalar_param(mat, "OpacityParam", 0.88, -420, 620)
    scroll_speed = _scalar_param(mat, "ScrollSpeedParam", 2.4, -1550, 120)
    dissolve_progress = _scalar_param(mat, "DissolveProgressParam", 0.0, -1100, 620)
    arc_sweep_head = _scalar_param(mat, "ArcSweepHeadParam", 1.0, -1400, 440)
    arc_sweep_tail = _scalar_param(mat, "ArcSweepTailParam", 0.0, -1400, 540)

    enable_body = _scalar_param(mat, "EnableBodyLayer", 1.0, -1150, -640)
    enable_edge = _scalar_param(mat, "EnableEdgeLayer", 1.0, -1150, -420)
    enable_highlight = _scalar_param(mat, "EnableHighlightLayer", 1.0, -1150, -200)
    enable_noise = _scalar_param(mat, "EnableNoiseLayer", 1.0, -900, 180)

    # UV Coordinates: U = sweep along arc (0..1), V = inner-to-outer blade width (0..1)
    tex_coord = MEL.create_material_expression(
        mat, unreal.MaterialExpressionTextureCoordinate, -1750, -100
    )
    u_coord = _mask(mat, tex_coord, r=True, x=-1550, y=-160)
    v_coord = _mask(mat, tex_coord, g=True, x=-1550, y=-40)
    v_sat = _saturate(mat, v_coord, -1350, -40)

    # Layer 1 (Body): BodyColorParam * EnableBodyLayer masked smoothly across V
    body_v_mask = _pow(mat, v_sat, _const(mat, 0.75, -1350, -600), -1150, -720)
    body_weighted = _mul(mat, body_color, enable_body, -920, -680)
    body_layer = _mul(mat, body_weighted, body_v_mask, -720, -680)

    # Layer 2 (Outer Golden Edge): sharp band on outer V (Power(V, 4.5)) * EdgeColorParam * EnableEdgeLayer
    edge_mask = _pow(mat, v_sat, _const(mat, 4.5, -1350, -380), -1150, -500)
    edge_weighted = _mul(mat, edge_color, enable_edge, -920, -460)
    edge_layer = _mul(mat, edge_weighted, edge_mask, -720, -460)

    # Layer 3 (White Rim Highlight): razor rim (Power(V, 14.0)) * HighlightColorParam * EnableHighlightLayer
    highlight_mask = _pow(mat, v_sat, _const(mat, 14.0, -1350, -160), -1150, -280)
    highlight_weighted = _mul(mat, highlight_color, enable_highlight, -920, -240)
    highlight_layer = _mul(mat, highlight_weighted, highlight_mask, -720, -240)

    # Sum 3 color layers
    body_plus_edge = _add(mat, body_layer, edge_layer, -520, -560)
    combined_layers = _add(mat, body_plus_edge, highlight_layer, -360, -480)

    # Layer 4 (Flowing Noise Energy): MaterialExpressionNoise modulated by Time * ScrollSpeedParam
    time_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTime, -1550, 40)
    scroll_phase = _mul(mat, time_node, scroll_speed, -1350, 80)
    u_tiled = _mul(mat, u_coord, _const(mat, 3.0, -1550, 220), -1350, 180)
    u_flow = _sub(mat, u_tiled, scroll_phase, -1160, 120)
    v_tiled = _mul(mat, v_sat, _const(mat, 2.5, -1350, 280), -1160, 220)
    z_flow = _mul(mat, scroll_phase, _const(mat, 0.25, -1350, 340), -1160, 300)
    uv_flow = _append(mat, u_flow, v_tiled, -980, 160)
    noise_pos = _append(mat, uv_flow, z_flow, -820, 160)

    noise_node = MEL.create_material_expression(mat, unreal.MaterialExpressionNoise, -660, 140)
    noise_node.set_editor_property("scale", 1.6)
    noise_node.set_editor_property("levels", 3)
    noise_node.set_editor_property("output_min", 0.0)
    noise_node.set_editor_property("output_max", 1.0)
    try:
        MEL.connect_material_expressions(noise_pos, "", noise_node, "Position")
    except Exception as exc:
        log_warn(f"Noise Position pin skipped on {SLASH_ARC_MAT_NAME}: {exc}")

    # Blend noise energy modulation via EnableNoiseLayer: Lerp(1.0, 0.55 + noise * 0.85, Saturate(EnableNoiseLayer))
    noise_scaled = _mul(mat, noise_node, _const(mat, 0.85, -660, 260), -480, 140)
    noise_energy = _add(mat, noise_scaled, _const(mat, 0.55, -660, 320), -340, 140)
    noise_factor = _lerp(
        mat,
        _const(mat, 1.0, -480, 40),
        noise_energy,
        _saturate(mat, enable_noise, -660, 40),
        -220,
        80,
    )

    # Emissive output: total layered color * noise_factor * EmissiveIntensityParam
    modulated_color = _mul(mat, combined_layers, noise_factor, -160, -340)
    emissive_out = _mul(mat, modulated_color, emissive_intensity, 20, -340)
    MEL.connect_material_property(emissive_out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Layer 5 (Dynamic Sweep & Dissolve Alpha)
    # V soft-fade: soft inner edge + crisp anti-aliased outer edge
    v_inner_fade = _saturate(mat, _mul(mat, v_sat, _const(mat, 3.5, -1180, 380), -1020, 380), -860, 380)
    v_outer_fade = _saturate(
        mat,
        _mul(mat, _one_minus(mat, v_sat, -1180, 460), _const(mat, 10.0, -1180, 520), -1020, 460),
        -860,
        460,
    )
    v_alpha = _mul(mat, v_inner_fade, v_outer_fade, -700, 420)

    # U arc tail/head fade
    u_tail_delta = _sub(mat, u_coord, arc_sweep_tail, -1180, 560)
    u_tail_mask = _saturate(mat, _mul(mat, u_tail_delta, _const(mat, 4.0, -1180, 640), -1000, 560), -840, 560)

    u_head_delta = _sub(mat, arc_sweep_head, u_coord, -1180, 700)
    u_head_mask = _saturate(mat, _mul(mat, u_head_delta, _const(mat, 12.0, -1180, 780), -1000, 700), -840, 700)

    u_sweep_mask = _mul(mat, u_tail_mask, u_head_mask, -680, 620)

    # Dissolve: (1.0 - DissolveProgressParam) with subtle noise erosion
    dissolve_clamped = _saturate(mat, dissolve_progress, -900, 780)
    dissolve_remain = _one_minus(mat, dissolve_clamped, -720, 780)
    inv_noise = _one_minus(mat, noise_node, -660, 380)
    noise_erode = _mul(mat, _mul(mat, inv_noise, dissolve_clamped, -520, 740), _const(mat, 0.45, -660, 860), -380, 760)
    dissolve_eroded = _saturate(
        mat,
        _sub(mat, _mul(mat, dissolve_remain, _const(mat, 1.45, -720, 860), -520, 820), noise_erode, -240, 800),
        -100,
        800,
    )
    dissolve_alpha = _mul(mat, dissolve_eroded, dissolve_remain, 40, 760)

    # Combine all opacity factors
    uv_alpha = _mul(mat, v_alpha, u_sweep_mask, -500, 520)
    alpha_with_dissolve = _mul(mat, uv_alpha, dissolve_alpha, -220, 560)
    final_opacity = _saturate(mat, _mul(mat, alpha_with_dissolve, opacity_param, -40, 580), 120, 580)
    MEL.connect_material_property(final_opacity, "", unreal.MaterialProperty.MP_OPACITY)

    MEL.recompile_material(mat)
    saved = EDITOR_ASSET.save_loaded_asset(mat)
    log_info(f"Built, compiled, and saved '{SLASH_ARC_MAT_PATH}' (saved={saved}).")
    return mat


# ---------------------------------------------------------------------------
# Asset B: M_Poying_Shockwave_Master
# ---------------------------------------------------------------------------

def build_shockwave_master_material() -> unreal.Material:
    mat = create_or_reset_material(SHOCKWAVE_MAT_NAME, VFX_MAT_DIR)

    # Parameters
    ring_color = _vector_param(mat, "RingColorParam", (0.14, 0.88, 0.80, 1.0), -1100, -480)
    edge_color = _vector_param(mat, "EdgeColorParam", (1.0, 0.82, 0.30, 1.0), -1100, -280)
    progress = _scalar_param(mat, "ProgressParam", 0.0, -1500, 140)
    emissive_intensity = _scalar_param(mat, "EmissiveIntensityParam", 2.6, -260, -320)
    opacity_param = _scalar_param(mat, "OpacityParam", 0.85, -260, 420)

    progress_sat = _saturate(mat, progress, -1320, 140)

    # Radial distance from UV center (0.5, 0.5), normalized to [0, 1] at quad radius
    tex_coord = MEL.create_material_expression(
        mat, unreal.MaterialExpressionTextureCoordinate, -1720, -120
    )
    u_coord = _mask(mat, tex_coord, r=True, x=-1520, y=-180)
    v_coord = _mask(mat, tex_coord, g=True, x=-1520, y=-60)
    half_const = _const(mat, 0.5, -1520, 40)

    du = _sub(mat, u_coord, half_const, -1340, -180)
    dv = _sub(mat, v_coord, half_const, -1340, -60)
    du_sq = _mul(mat, du, du, -1160, -180)
    dv_sq = _mul(mat, dv, dv, -1160, -60)
    dist_sq = _add(mat, _add(mat, du_sq, dv_sq, -980, -120), _const(mat, 0.0001, -980, -20), -840, -120)
    dist_raw = _pow(mat, dist_sq, _const(mat, 0.5, -840, -20), -680, -120)
    dist_norm = _mul(mat, dist_raw, _const(mat, 2.0, -680, -20), -520, -120)

    # Expanding circular ring radius: 0.18 + ProgressParam * 0.74
    ring_radius = _add(
        mat,
        _const(mat, 0.18, -1160, 80),
        _mul(mat, progress_sat, _const(mat, 0.74, -1160, 180), -980, 140),
        -800,
        120,
    )
    ring_delta = _abs(mat, _sub(mat, dist_norm, ring_radius, -520, 80), -380, 80)

    # Primary shockwave ring band & sharp golden outer crest
    ring_band_raw = _saturate(
        mat,
        _one_minus(mat, _div(mat, ring_delta, _const(mat, 0.14, -380, 180), -220, 80), -80, 80),
        60,
        80,
    )
    ring_band = _pow(mat, ring_band_raw, _const(mat, 2.0, 60, 160), 200, 80)

    crest_raw = _saturate(
        mat,
        _one_minus(mat, _div(mat, ring_delta, _const(mat, 0.055, -380, 260), -220, 200), -80, 200),
        60,
        200,
    )
    crest_mask = _pow(mat, crest_raw, _const(mat, 2.5, 60, 280), 200, 200)

    # Radial dust/energy noise ring
    du_n = _mul(mat, du, _const(mat, 6.0, -1160, 300), -980, 280)
    dv_n = _mul(mat, dv, _const(mat, 6.0, -1160, 380), -980, 360)
    z_n = _mul(mat, progress_sat, _const(mat, 1.5, -1160, 460), -980, 440)
    noise_pos = _append(mat, _append(mat, du_n, dv_n, -800, 320), z_n, -640, 340)

    noise_node = MEL.create_material_expression(mat, unreal.MaterialExpressionNoise, -480, 340)
    noise_node.set_editor_property("scale", 1.8)
    noise_node.set_editor_property("levels", 3)
    noise_node.set_editor_property("output_min", 0.0)
    noise_node.set_editor_property("output_max", 1.0)
    try:
        MEL.connect_material_expressions(noise_pos, "", noise_node, "Position")
    except Exception as exc:
        log_warn(f"Noise Position pin skipped on {SHOCKWAVE_MAT_NAME}: {exc}")

    # Color: RingColorParam blended to golden EdgeColorParam on crest, modulated by radial energy noise
    base_ring_color = _lerp(mat, ring_color, edge_color, crest_mask, -440, -380)
    energy_mod = _add(
        mat,
        _const(mat, 0.65, -440, -200),
        _mul(mat, noise_node, _const(mat, 0.70, -440, -120), -280, -200),
        -140,
        -220,
    )
    emissive_out = _mul(mat, _mul(mat, base_ring_color, energy_mod, -100, -340), emissive_intensity, 120, -340)
    MEL.connect_material_property(emissive_out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Opacity: crisp circular ring + quad boundary clip + dissolve as ProgressParam -> 1.0
    circle_clip = _saturate(
        mat,
        _mul(mat, _one_minus(mat, dist_norm, -380, 480), _const(mat, 8.0, -380, 560), -220, 480),
        -80,
        480,
    )
    life_fade = _one_minus(mat, progress_sat, -220, 580)
    dust_alpha_mod = _add(
        mat,
        _const(mat, 0.65, -220, 660),
        _mul(mat, noise_node, _const(mat, 0.35, -220, 740), -60, 680),
        80,
        660,
    )
    ring_clipped = _mul(mat, ring_band, circle_clip, 80, 440)
    ring_faded = _mul(mat, ring_clipped, life_fade, 220, 460)
    final_opacity = _saturate(
        mat,
        _mul(mat, _mul(mat, ring_faded, dust_alpha_mod, 360, 500), opacity_param, 500, 480),
        640,
        480,
    )
    MEL.connect_material_property(final_opacity, "", unreal.MaterialProperty.MP_OPACITY)

    MEL.recompile_material(mat)
    saved = EDITOR_ASSET.save_loaded_asset(mat)
    log_info(f"Built, compiled, and saved '{SHOCKWAVE_MAT_PATH}' (saved={saved}).")
    return mat


# ---------------------------------------------------------------------------
# Asset C: DA_VFX_GuanYu_Guandao
# ---------------------------------------------------------------------------

def _set_first_matching_property(obj, candidate_names, value) -> str:
    for prop_name in candidate_names:
        try:
            obj.set_editor_property(prop_name, value)
            return prop_name
        except Exception:
            continue
    return ""


def build_guanyu_vfx_data_asset(slash_arc_mat: unreal.Material, shockwave_mat: unreal.Material):
    ensure_dir(VFX_DATA_DIR)

    vfx_da_class = unreal.load_class(None, VFX_DATA_ASSET_CLASS_PATH)
    if vfx_da_class is None:
        vfx_da_class = getattr(unreal, "PoyingVfxDataAsset", None)

    if vfx_da_class is None:
        log_warn(
            f"Class '{VFX_DATA_ASSET_CLASS_PATH}' is not loaded yet; "
            f"skipping creation of '{GUANYU_VFX_DA_PATH}'."
        )
        return None

    if EDITOR_ASSET.does_asset_exist(GUANYU_VFX_DA_PATH):
        da = EDITOR_ASSET.load_asset(GUANYU_VFX_DA_PATH)
        log_info(f"Loaded existing VFX DataAsset '{GUANYU_VFX_DA_PATH}'.")
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", vfx_da_class)
        da = ASSET_TOOLS.create_asset(GUANYU_VFX_DA_NAME, VFX_DATA_DIR, vfx_da_class, factory)
        if da is None:
            raise RuntimeError(f"Failed to create VFX DataAsset: {GUANYU_VFX_DA_PATH}")
        log_info(f"Created new VFX DataAsset '{GUANYU_VFX_DA_PATH}'.")

    slash_prop = _set_first_matching_property(
        da,
        ("slash_arc_material", "slash_arc_master_material", "blade_arc_material", "arc_material"),
        slash_arc_mat,
    )
    shock_prop = _set_first_matching_property(
        da,
        ("shockwave_material", "shockwave_master_material", "ground_shockwave_material"),
        shockwave_mat,
    )

    if not slash_prop:
        log_warn(f"No matching slash arc material property found on {GUANYU_VFX_DA_PATH}.")
    if not shock_prop:
        log_warn(f"No matching shockwave material property found on {GUANYU_VFX_DA_PATH}.")

    saved = EDITOR_ASSET.save_loaded_asset(da)
    log_info(
        f"Saved '{GUANYU_VFX_DA_PATH}' (slash_prop='{slash_prop}', "
        f"shockwave_prop='{shock_prop}', saved={saved})."
    )
    return da


# ---------------------------------------------------------------------------
# Asset D: L_CombatVFX_Test Studio Level
# ---------------------------------------------------------------------------

def build_combat_vfx_test_map() -> None:
    ensure_dir(MAP_DIR)

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if EDITOR_ASSET.does_asset_exist(VFX_TEST_MAP_PATH):
        EDITOR_ASSET.delete_asset(VFX_TEST_MAP_PATH)
        log_info(f"Deleted existing '{VFX_TEST_MAP_PATH}' for idempotent rebuild.")

    if not level_sub.new_level(VFX_TEST_MAP_PATH):
        raise RuntimeError(f"Failed to create new level: {VFX_TEST_MAP_PATH}")

    # 1. Dark neutral stone floor (MOVABLE, M_Camp_Stone)
    floor = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0.0, 0.0, -50.0))
    floor.set_actor_label("VFXStudioFloor")
    floor.static_mesh_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    cube_mesh = EDITOR_ASSET.load_asset(CUBE_MESH_PATH)
    if cube_mesh is not None:
        floor.static_mesh_component.set_static_mesh(cube_mesh)
    floor_mat = (
        EDITOR_ASSET.load_asset(STONE_MAT_PATH)
        if EDITOR_ASSET.does_asset_exist(STONE_MAT_PATH)
        else EDITOR_ASSET.load_asset(FALLBACK_GRID_MAT_PATH)
    )
    if floor_mat is not None:
        floor.static_mesh_component.set_material(0, floor_mat)
    floor.set_actor_scale3d(unreal.Vector(40.0, 40.0, 1.0))

    # 1b. 3 dark granite reference distance-marker pillars at 3m / 6m / 10m along +Y
    for dist_m, height_scale, width_scale in (
        (3, 1.4, 0.35),
        (6, 1.8, 0.40),
        (10, 2.2, 0.45),
    ):
        dist_cm = float(dist_m) * 100.0
        half_height_cm = height_scale * 50.0
        pillar = actor_sub.spawn_actor_from_class(
            unreal.StaticMeshActor,
            unreal.Vector(0.0, dist_cm, half_height_cm),
        )
        pillar.set_actor_label(f"DistanceMarker_{dist_m}m")
        pillar.static_mesh_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        if cube_mesh is not None:
            pillar.static_mesh_component.set_static_mesh(cube_mesh)
        if floor_mat is not None:
            pillar.static_mesh_component.set_material(0, floor_mat)
        pillar.set_actor_scale3d(unreal.Vector(width_scale, width_scale, height_scale))

        marker_label = actor_sub.spawn_actor_from_class(
            unreal.TextRenderActor,
            unreal.Vector(0.0, dist_cm, half_height_cm * 2.0 + 28.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0),
        )
        if marker_label is not None:
            marker_label.set_actor_label(f"DistanceMarkerLabel_{dist_m}m")
            text_comp = marker_label.text_render
            safe_set_property(text_comp, "mobility", unreal.ComponentMobility.MOVABLE)
            safe_set_property(text_comp, "text", unreal.Text(f"{dist_m}m"))
            safe_set_property(text_comp, "world_size", 32.0)
            safe_set_property(text_comp, "horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
            safe_set_property(text_comp, "text_render_color", unreal.Color(235, 220, 165, 255))
    log_info("Spawned 3 dark granite distance-marker pillars at 3m / 6m / 10m along +Y.")

    # 2. Calibrated Studio Directional Light (MOVABLE, intensity = 2.4)
    sun = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 0.0, 600.0),
        unreal.Rotator(roll=0.0, pitch=-45.0, yaw=35.0),
    )
    sun.set_actor_label("StudioKeyLight")
    sun.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sun.light_component.set_editor_property("atmosphere_sun_light_index", 0)
    sun.light_component.set_intensity(2.4)
    sun.light_component.set_light_color(unreal.LinearColor(1.0, 0.97, 0.92, 1.0))

    # 3. SkyAtmosphere + Neutral Movable SkyLight (intensity = 0.45)
    sky_atmo = actor_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    sky_atmo.set_actor_label("StudioSkyAtmosphere")

    sky_light = actor_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0.0, 0.0, 400.0))
    sky_light.set_actor_label("StudioSkyLight")
    sky_light.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_intensity(0.45)
    sky_light.light_component.set_editor_property("lower_hemisphere_is_black", False)
    sky_light.light_component.set_editor_property(
        "lower_hemisphere_color", unreal.LinearColor(0.12, 0.13, 0.15, 1.0)
    )

    # 4. Locked Unbound PostProcessVolume (auto_exposure_bias = -1.25, bloom_intensity = 0.22)
    ppv = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0.0, 0.0, 0.0))
    ppv.set_actor_label("StudioPostProcess")
    ppv.set_editor_property("unbound", True)
    pp_settings = ppv.get_editor_property("settings")
    pp_applied = []
    for prop_name, prop_val in (
        ("override_auto_exposure_min_brightness", True),
        ("auto_exposure_min_brightness", 1.0),
        ("override_auto_exposure_max_brightness", True),
        ("auto_exposure_max_brightness", 1.0),
        ("override_auto_exposure_bias", True),
        ("auto_exposure_bias", -1.25),
        ("override_bloom_intensity", True),
        ("bloom_intensity", 0.22),
    ):
        if safe_set_property(pp_settings, prop_name, prop_val):
            pp_applied.append(f"{prop_name}={prop_val}")
    ppv.set_editor_property("settings", pp_settings)
    log_info(f"StudioPostProcess configured: {', '.join(pp_applied)}")

    # 5. BP_DrillArenaDirector (instant dummies + 6/30/100 soldier clusters via Tab, reset via R)
    if EDITOR_ASSET.does_asset_exist(BP_DIRECTOR_PATH):
        bp_director = EDITOR_ASSET.load_asset(BP_DIRECTOR_PATH)
        if bp_director is not None and bp_director.generated_class() is not None:
            director = actor_sub.spawn_actor_from_class(
                bp_director.generated_class(), unreal.Vector(0.0, 0.0, 95.0)
            )
            director.set_actor_label("VFXTestDrillDirector")
            log_info("Spawned BP_DrillArenaDirector in L_CombatVFX_Test.")
        else:
            log_warn(f"Failed to load generated_class for '{BP_DIRECTOR_PATH}'.")
    else:
        log_warn(f"Blueprint not found (skipping spawn): '{BP_DIRECTOR_PATH}'.")

    # 6. NavMeshBoundsVolume for AI crowd pathing
    nav = actor_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0.0, 0.0, 100.0))
    nav.set_actor_label("VFXStudioNavMesh")
    nav.set_actor_scale3d(unreal.Vector(25.0, 25.0, 5.0))

    # 7. PlayerStart
    ps = actor_sub.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0.0, 0.0, 95.0))
    ps.set_actor_label("HeroStart")

    # 8. WorldSettings: default_game_mode = BP_PoyingGameMode & dynamic-only lighting
    unreal_editor_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = unreal_editor_sub.get_editor_world()
    if world is not None:
        ws = world.get_world_settings()
        ws.set_editor_property("force_no_precomputed_lighting", True)
        if EDITOR_ASSET.does_asset_exist(BP_GAMEMODE_PATH):
            bp_gm = EDITOR_ASSET.load_asset(BP_GAMEMODE_PATH)
            if bp_gm is not None and bp_gm.generated_class() is not None:
                ws.set_editor_property("default_game_mode", bp_gm.generated_class())
                log_info("Set WorldSettings.default_game_mode = BP_PoyingGameMode.")
        else:
            log_warn(f"GameMode Blueprint not found: '{BP_GAMEMODE_PATH}'.")

    level_sub.save_current_level()
    log_info(f"Built and saved VFX test studio level '{VFX_TEST_MAP_PATH}'.")


def main() -> None:
    slash_arc_mat = build_slash_arc_master_material()
    shockwave_mat = build_shockwave_master_material()
    build_guanyu_vfx_data_asset(slash_arc_mat, shockwave_mat)
    build_combat_vfx_test_map()
    log_info("Completed Sprint 21 Combat VFX asset & studio level build.")


if __name__ == "__main__":
    main()
