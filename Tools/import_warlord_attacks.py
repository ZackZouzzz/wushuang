"""UE 5.8 Python commandlet. Bind the generated set to BP_PoyingHero.
Place the Blender outputs under Saved/Mocap/HalberdSweep. Existing sequences
are reused so manual edits in UE survive subsequent blueprint binding.
"""
from pathlib import Path
import unreal as u

folder = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())) / 'Mocap/HalberdSweep'
dest = '/Game/Poying/Characters/WarlordV2/Combat'
bp = u.load_asset('/Game/Poying/Blueprints/BP_PoyingHero')


def defaults():
    return u.get_default_object(bp.generated_class())


skel = defaults().get_editor_property('mesh').get_editor_property('skeletal_mesh_asset').get_editor_property('skeleton')
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(world, 'Interchange.FeatureFlags.Import.FBX 0')


def props(obj, **values):
    for k, v in values.items():
        obj.set_editor_property(k, v)


def load_clip(label):
    name = 'AS_Guandao_' + label
    path = dest + '/' + name
    existing = u.EditorAssetLibrary.does_asset_exist(path)
    if existing:
        anim = u.load_asset(path)
    else:
        source = folder / (name + '.fbx')
        assert source.is_file(), source
        opt = u.FbxImportUI()
        props(opt, automated_import_should_detect_type=False, mesh_type_to_import=u.FBXImportType.FBXIT_ANIMATION,
              import_as_skeletal=True, import_mesh=False, import_animations=True, skeleton=skel,
              import_materials=False, import_textures=False, create_physics_asset=False, override_animation_name=name)
        props(opt.get_editor_property('anim_sequence_import_data'), import_bone_tracks=True, import_custom_attribute=False,
              convert_scene=True, convert_scene_unit=True, use_default_sample_rate=True,
              animation_length=u.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
        task = u.AssetImportTask()
        props(task, automated=True, replace_existing=False, save=False, filename=str(source),
              destination_path=dest, destination_name=name, options=opt)
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        anim, = task.get_objects()
    assert isinstance(anim, u.AnimSequence) and anim.get_editor_property('skeleton') == skel
    assert anim.get_path_name() == path + '.' + name and abs(anim.get_play_length()*30 - 80) < .01
    for i in range(81):
        pose = anim.get_anim_pose_at_time(i/30, u.AnimPoseEvaluationOptions())

        def point(b):
            return u.AnimPoseExtensions.get_bone_pose(pose, b, u.AnimPoseSpaces.WORLD).translation

        def palm(b):
            return point(b)*.25 + point(b+'Middle1')*.75

        distance = (palm('LeftHand')-palm('RightHand')).length()
        assert min(abs(distance-d) for d in (26.2, 32.2)) < .4, (name, i, distance)
        assert 75 < point('Head').z < 180
    if not existing:
        assert u.EditorAssetLibrary.save_loaded_asset(anim, False)
    return anim


labels = {
    'Idle': 'Idle', 'Light': 'Light', 'Return': 'Return', 'Chop': 'Chop',
    'Light4': 'Light4', 'Light5': 'Light5', 'Light6': 'Light6',
    'Sweep': 'Heavy', 'Lift': 'Lift', 'C3_Rush': 'Rush', 'Whirl': 'Whirl',
    'C5_LaunchWave': 'Wave', 'C6_Finisher': 'Finisher', 'AirSlam': 'AirSlam',
    'Dodge': 'Dodge', 'Guard': 'Guard', 'Musou': 'Musou'
}
enum = u.PoyingMoveType
members = {n.lower().replace('_', ''): getattr(enum, n) for n in dir(enum) if n.isupper()}
u.log('TEST moves ' + str(members))
moves = {members[k.lower().replace('_', '')]: load_clip(v) for k, v in labels.items()}
air = [load_clip('Air'+str(i)) for i in range(1, 4)]
gait = {'guandao_'+s.lower(): load_clip(s) for s in ('Walk', 'Run', 'Jump')}
keep = {k: defaults().get_editor_property(k) for k in ('light_attack_anim', 'light_attack_anim2',
        'light_attack_anim3', 'heavy_attack_anim', 'jump_attack_anim', 'musou_anim', 'guard_break_anim')}
bp.modify()
props(defaults(), guandao_moves=moves, guandao_air_combo=air, **gait)
u.BlueprintEditorLibrary.compile_blueprint(bp)
for k, v in {**keep, **gait}.items():
    assert defaults().get_editor_property(k) == v, k
assert dict(defaults().get_editor_property('guandao_moves')) == moves
assert list(defaults().get_editor_property('guandao_air_combo')) == air
assert u.EditorAssetLibrary.save_loaded_asset(bp, False)
u.log('POYING_GUANDAO_SET validated 23 clips and hero bindings')
