import unreal


MAP_PATH = "/Game/Poying/Maps/L_HulaoPass"
TARGET_LOC = unreal.Vector(0.0, 0.0, 500.0)
TARGET_SCALE = unreal.Vector(320.0, 420.0, 40.0)
MIN_X_EXTENT = 32000.0
MIN_Y_EXTENT = 42000.0


def get_actor_bounds_xy(actor):
    try:
        origin, extent = actor.get_actor_bounds(False)
        return origin, extent
    except Exception:
        loc = actor.get_actor_location()
        scale = actor.get_actor_scale3d()
        # Default Brush/NavMeshBoundsVolume base half-extent is 100cm * scale
        return loc, unreal.Vector(abs(scale.x) * 100.0, abs(scale.y) * 100.0, abs(scale.z) * 100.0)


def covers_playable_area(nav_vol) -> bool:
    origin, extent = get_actor_bounds_xy(nav_vol)
    min_x = origin.x - extent.x
    max_x = origin.x + extent.x
    min_y = origin.y - extent.y
    max_y = origin.y + extent.y
    return (
        min_x <= -MIN_X_EXTENT + 500.0
        and max_x >= MIN_X_EXTENT - 500.0
        and min_y <= -MIN_Y_EXTENT + 500.0
        and max_y >= MIN_Y_EXTENT - 500.0
    )


def verify_and_rebuild_hulao_navmesh():
    editor_asset = unreal.EditorAssetLibrary
    if not editor_asset.does_asset_exist(MAP_PATH):
        raise RuntimeError(f"Map not found: {MAP_PATH}")

    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    unreal_editor_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)

    level_sub.load_level(MAP_PATH)
    world = unreal_editor_sub.get_editor_world()
    if world is None:
        raise RuntimeError("Failed to acquire editor world after loading L_HulaoPass.")

    all_actors = list(actor_sub.get_all_level_actors())
    nav_volumes = [a for a in all_actors if isinstance(a, unreal.NavMeshBoundsVolume)]

    if not nav_volumes:
        nav_vol = actor_sub.spawn_actor_from_class(
            unreal.NavMeshBoundsVolume,
            TARGET_LOC,
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
        )
        nav_vol.set_actor_label("HulaoGrandNavMesh")
        nav_vol.set_actor_scale3d(TARGET_SCALE)
        unreal.log(
            f"[verify_hulao_navmesh] Spawned NavMeshBoundsVolume '{nav_vol.get_actor_label()}' "
            f"at {TARGET_LOC} with scale {TARGET_SCALE}."
        )
        nav_volumes = [nav_vol]
    else:
        primary = nav_volumes[0]
        if not covers_playable_area(primary):
            old_scale = primary.get_actor_scale3d()
            primary.set_actor_location(TARGET_LOC, False, False)
            primary.set_actor_scale3d(TARGET_SCALE)
            unreal.log(
                f"[verify_hulao_navmesh] Resized undersized NavMeshBoundsVolume "
                f"'{primary.get_actor_label()}' from scale {old_scale} to {TARGET_SCALE} at {TARGET_LOC}."
            )
        else:
            origin, extent = get_actor_bounds_xy(primary)
            unreal.log(
                f"[verify_hulao_navmesh] Existing NavMeshBoundsVolume '{primary.get_actor_label()}' "
                f"covers playable area (origin={origin}, extent={extent})."
            )

    # Trigger UE 5.8 Navigation Rebuild
    unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
    unreal.log("[verify_hulao_navmesh] Executed RebuildNavigation console command.")

    # Re-scan actors for RecastNavMesh and BP_FortressGate verification
    all_actors = list(actor_sub.get_all_level_actors())
    recast_actors = [a for a in all_actors if isinstance(a, unreal.RecastNavMesh)]
    if recast_actors:
        for rn in recast_actors:
            rt_gen = "unknown"
            try:
                rt_gen = str(rn.get_editor_property("runtime_generation"))
            except Exception:
                pass
            unreal.log(
                f"[verify_hulao_navmesh] RecastNavMesh verified: label='{rn.get_actor_label()}', "
                f"name='{rn.get_name()}', runtime_generation={rt_gen}"
            )
    else:
        unreal.log_warning(
            "[verify_hulao_navmesh] No RecastNavMesh actor present yet (will be generated on map load/build)."
        )

    gate_actors = []
    for act in all_actors:
        cls_name = act.get_class().get_name()
        label = act.get_actor_label()
        if "FortressGate" in cls_name or "CampGate" in cls_name or "HulaoMainGate" in label:
            gate_actors.append(act)

    if gate_actors:
        for gate in gate_actors:
            loc = gate.get_actor_location()
            rot = gate.get_actor_rotation()
            blocker_info = "no_blocker_prop"
            try:
                blocker = gate.get_editor_property("gate_blocker")
                if blocker is not None:
                    extent = blocker.get_editor_property("box_extent")
                    can_nav = blocker.get_editor_property("can_ever_affect_navigation")
                    blocker_info = f"box_extent={extent}, can_ever_affect_navigation={can_nav}"
            except Exception:
                pass
            unreal.log(
                f"[verify_hulao_navmesh] Gate verified: label='{gate.get_actor_label()}', "
                f"class='{gate.get_class().get_name()}', loc={loc}, rot={rot}, {blocker_info}"
            )
    else:
        unreal.log_warning("[verify_hulao_navmesh] No BP_FortressGate / PoyingCampGate actor found in L_HulaoPass.")

    saved = level_sub.save_current_level()
    unreal.log(
        f"[verify_hulao_navmesh] Complete: nav_volumes={len(nav_volumes)}, "
        f"recast_navmeshes={len(recast_actors)}, gates={len(gate_actors)}, saved={saved}."
    )


if __name__ == "__main__":
    verify_and_rebuild_hulao_navmesh()
