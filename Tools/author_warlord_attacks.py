"""Bake the Warlord's two-hand attack set in Blender 4.5.
blender -b --factory-startup -P Tools/author_warlord_attacks.py -- WarlordRig.fbx output_dir
Input is the skeletal FBX exported from UE. Armature space is Y-up, in metres.
"""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Quaternion, Vector

rig_file, out = map(lambda arg: Path(arg).resolve(), sys.argv[-2:])
out.mkdir(exist_ok=True, parents=True)
rad = math.radians
UP = Vector((0, 1, 0))
FRONT = Vector((0, 0, 1))
X = Vector((1, 0, 0))
SIDES = [('Left', 1), ('Right', -1)]


def yaw(deg):
    return Quaternion(UP, rad(deg))


def tilt(deg):
    return Quaternion(X, rad(deg))


def smooth(t):
    t = max(0, min(t, 1))
    return t * t * (3 - 2 * t)


# Frame, pelvis XYZ (cm), pelvis yaw, chest yaw, lean, gaze,
# hand midpoint bearing/radius/drop from shoulders, prop yaw/elevation.
# The combat clock maps the heavy active phase to samples 28..50.
READY = (0, 90, 0, 6, 14, 6, 0, 9, 29, 30, 61, 19)
ATTACKS = {
    'Heavy': [
        (0, *READY),
        (7, 3, 87, -3, 17, 26, 7, 5, 19, 29, 22, 61, 19),
        (16, 9, 81, -8, 42, 63, 12, 13, 58, 34, 2, 116, 29),
        (23, 12, 77, -10, 48, 78, 14, 19, 77, 35, -8, 145, 34),
        (28, 8, 75, -6, 30, 69, 17, 5, 70, 34, -5, 130, 23),
        (33, 2, 79, 2, 5, 39, 13, -7, 37, 41, 2, 79, 10),
        (39, -5, 80, 11, -23, -9, 19, -16, -3, 47, 10, 0, -4),
        (45, -11, 74, 17, -44, -55, 22, -27, -49, 41, 18, -75, -13),
        (50, -12, 71, 18, -50, -78, 24, -38, -77, 35, 22, -119, -17),
        (55, -13, 70, 17, -46, -84, 26, -38, -84, 33, 22, -136, -16),
        (61, -11, 73, 15, -33, -66, 21, -24, -66, 33, 19, -118, -6),
        (70, -4, 84, 7, -11, -27, 10, -5, -24, 32, 21, -52, 18),
        (77, 0, 90, 1, 1, 5, 4, 0, 3, 27, 31, 29, 16),
        (80, *READY),
    ],
    'Light': [
        (0, *READY),
        (14, 5, 85, -3, 24, 41, 8, 9, 38, 30, 12, 88, 14),
        (22, 4, 83, -1, 17, 41, 10, 3, 43, 34, 9, 97, 10),
        (36, -2, 85, 6, -11, -3, 13, -6, 0, 39, 15, 0, 0),
        (50, -6, 81, 9, -30, -49, 13, -18, -48, 33, 19, -87, -9),
        (57, -6, 81, 8, -26, -52, 14, -18, -51, 32, 20, -97, -10),
        (68, -3, 85, 5, -13, -27, 10, -8, -23, 30, 22, -51, 2),
        (80, *READY),
    ],
    'Return': [
        (0, -3, 85, 5, -13, -27, 10, -8, -23, 30, 22, -51, 2),
        (17, -6, 80, 5, -29, -53, 14, -9, -53, 30, 28, -95, -16),
        (22, -5, 79, 4, -21, -50, 12, -4, -51, 33, 28, -91, -14),
        (36, 1, 84, 6, 12, 3, 10, 6, 1, 39, 14, 0, 1),
        (50, 5, 86, 3, 28, 48, 7, 13, 47, 33, 5, 94, 18),
        (57, 5, 87, 2, 24, 48, 6, 12, 48, 32, 3, 104, 23),
        (68, 3, 88, 0, 13, 25, 5, 7, 27, 28, 16, 70, 21),
        (80, *READY),
    ],
    'Chop': [
        (0, 3, 88, 0, 13, 25, 5, 7, 27, 28, 16, 70, 21),
        (15, 5, 89, -4, 21, 31, 0, 5, 27, 27, -22, 51, 53),
        (22, 4, 88, -3, 13, 30, -4, 4, 21, 24, -28, 43, 63),
        (30, 0, 86, 2, -3, 15, 7, 0, 12, 33, -12, 24, 37),
        (36, -3, 81, 7, -16, -4, 16, -2, 0, 39, 5, 0, 6),
        (50, -6, 77, 11, -25, -32, 24, -9, -25, 31, 27, -36, -20),
        (57, -6, 77, 10, -24, -35, 24, -10, -27, 29, 30, -41, -19),
        (68, -3, 84, 4, -10, -14, 14, -5, -12, 29, 26, -12, -2),
        (80, *READY),
    ],
}


# The last three normals change the plane of motion, building into a wide finish.
LOW = (-5, 78, 9, -22, -32, 23, -9, -24, 31, 26, -37, -18)
HIGH = (6, 88, 1, 22, 46, 3, 10, 44, 32, -13, 91, 44)
LEFT = (-6, 81, 8, -26, -52, 14, -18, -51, 32, 20, -97, -10)
RIGHT = (5, 87, 2, 24, 48, 6, 12, 48, 32, 3, 104, 23)
JUMP = (1, 91, 1, 10, 24, 12, -4, 20, 29, 17, 68, 18)
ATTACKS.update({
    'Light4': [
        (0, *LOW),
        (15, 7, 76, -2, 21, 39, 16, 9, 35, 33, 26, 68, -15),
        (22, 8, 74, -4, 25, 50, 19, 3, 50, 33, 27, 92, -13),
        (36, 0, 76, 8, -9, -5, 22, -12, 0, 46, 25, 0, -9),
        (50, -8, 80, 7, -36, -62, 15, -24, -63, 35, 12, -102, 2),
        (58, -7, 82, 6, -34, -68, 13, -22, -66, 33, 10, -114, 8),
        (80, *READY)],
    'Light5': [
        (0, *LEFT),
        (13, -8, 78, 4, -32, -61, 17, -16, -61, 34, 25, -111, -13),
        (22, -6, 76, 2, -21, -53, 16, -3, -55, 36, 32, -102, -18),
        (36, 2, 83, 7, 10, 5, 10, 6, 4, 43, 15, 0, 10),
        (50, *HIGH),
        (58, 6, 89, 0, 25, 49, 4, 10, 47, 30, -16, 104, 51),
        (80, *READY)],
    'Light6': [
        (0, *HIGH),
        (14, 8, 86, -5, 36, 59, 7, 11, 50, 30, -17, 127, 40),
        (22, 6, 82, -3, 25, 52, 10, 4, 52, 36, -10, 121, 32),
        (36, -3, 78, 10, -19, -7, 21, -13, -3, 49, 12, 0, 1),
        (50, -9, 72, 13, -38, -66, 27, -27, -64, 36, 29, -111, -18),
        (57, -10, 72, 12, -42, -75, 25, -29, -71, 34, 28, -129, -16),
        (70, -5, 83, 5, -16, -31, 16, -10, -30, 32, 26, -49, 0),
        (80, *READY)],
    'Lift': [
        (0, *LEFT),
        (15, -4, 73, -3, -15, -30, 27, -9, -27, 29, 31, -54, -19),
        (22, -2, 71, -1, -9, -24, 28, -2, -21, 30, 34, -39, -18),
        (36, 2, 82, 10, 7, 6, 13, 0, 1, 45, 14, 0, 6),
        (50, 3, 91, 6, 13, 26, -5, 4, 24, 28, -26, 43, 63),
        (56, 3, 92, 5, 16, 29, -8, 5, 26, 26, -30, 51, 68),
        (80, *READY)],
    'Rush': [
        (0, *RIGHT),
        (15, 5, 79, -9, 33, 55, 16, 8, 45, 27, 13, 93, 18),
        (22, 4, 77, -6, 24, 44, 21, 0, 37, 28, 15, 59, 9),
        (35, -2, 75, 16, -12, -4, 27, -4, 0, 51, 10, 0, 7),
        (43, -4, 74, 20, -19, -18, 26, -4, -8, 49, 11, -14, 4),
        (55, -6, 76, 16, -27, -39, 19, -9, -32, 34, 19, -60, 0),
        (80, *READY)],
    'AirSlam': [
        (0, *JUMP),
        (15, 4, 92, -5, 18, 36, -6, 6, 32, 27, -24, 63, 63),
        (22, 3, 91, -3, 10, 23, -8, 0, 17, 26, -33, 35, 70),
        (34, 0, 84, 9, -6, 0, 21, -3, 1, 43, 4, 0, 8),
        (42, -4, 69, 14, -17, -19, 35, -6, -13, 33, 28, -14, -18),
        (51, -6, 65, 13, -23, -31, 38, -12, -23, 27, 29, -29, -20),
        (60, -5, 69, 10, -21, -27, 32, -8, -21, 29, 29, -31, -15),
        (80, *READY)],
    'Idle': [(0, *READY), (37, 1, 91, 0, 7, 16, 4, -2, 11, 28, 28, 64, 21), (80, *READY)],
    'Guard': [(0, *READY), (19, 2, 80, -3, 16, 25, 17, 0, 15, 36, 5, 86, 11),
              (31, 2, 82, -2, 15, 23, 14, 0, 12, 33, 7, 82, 16),
              (58, 1, 83, -1, 13, 22, 13, 0, 11, 32, 7, 82, 16), (80, *READY)],
    'Dodge': [(0, *READY), (21, 4, 75, 4, 25, 38, 31, 4, 32, 24, 18, 106, 5),
              (45, 0, 77, 9, 12, 26, 33, 0, 27, 26, 17, 95, -4), (80, *READY)],
    'Jump': [(0, *READY), (29, *JUMP), (60, 0, 90, 0, 4, 18, 16, 0, 16, 32, 19, 72, 9), (80, *READY)],
})

# One complete pivot. Each variant has its own height, travel and landing.
ATTACKS['Whirl'] = [
    (0, *LOW), (16, 5, 78, -3, 34, 61, 14, 13, 56, 35, 5, 125, 14),
    (22, 6, 76, -2, 28, 64, 15, 3, 63, 35, 7, 147, 9),
    (36, 0, 80, 7, -17, -7, 16, -12, -2, 48, 14, 0, 0),
    (50, -7, 74, 11, -49, -82, 22, -44, -78, 37, 19, -145, -9),
    (58, -8, 73, 9, -51, -85, 21, -42, -83, 35, 21, -152, -9),
    (69, -4, 82, 5, -17, -32, 12, -11, -31, 30, 22, -60, 3), (80, *READY)]
ATTACKS['Wave'] = [
    (0, *LEFT), (14, 4, 74, -6, 26, 49, 22, 5, 42, 29, 28, 81, -18),
    (22, 4, 70, -4, 19, 45, 25, 2, 44, 32, 32, 80, -15),
    (36, 0, 81, 4, 0, 0, 9, 0, 0, 41, 10, 0, 7),
    (50, -4, 91, 3, -21, -40, -5, -8, -35, 29, -19, -80, 48),
    (57, -5, 90, 4, -22, -43, -7, -12, -41, 27, -23, -90, 53),
    (80, *READY)]
ATTACKS['Finisher'] = [
    (0, *HIGH), (14, 7, 80, -6, 37, 64, 15, 10, 54, 32, -7, 113, 29),
    (22, 5, 86, -2, 30, 50, 3, 0, 46, 32, -22, 93, 38),
    (31, 2, 94, 2, 12, 26, -3, 0, 20, 29, -22, 43, 47),
    (36, -1, 85, 8, -9, 0, 19, -12, 0, 46, 4, 0, 11),
    (45, -10, 69, 15, -38, -58, 31, -22, -55, 38, 24, -71, -16),
    (52, -12, 66, 15, -49, -75, 34, -28, -75, 32, 29, -98, -16),
    (61, -10, 69, 13, -41, -68, 29, -23, -67, 34, 26, -95, -13),
    (71, -4, 83, 6, -11, -23, 14, -8, -22, 29, 23, -32, 9), (80, *READY)]
# Release samples match warlordMusouBeats in PoyingMoveRules.h. Each change of
# direction has a different height. The last rising pass leads straight into the pivot.
ATTACKS['Musou'] = [
    (0, *READY),
    (4, 4, 84, -4, 19, 38, 10, 7, 38, 30, 12, 97, 18),
    (6, 5, 80, -4, 23, 49, 14, 2, 49, 34, 8, 116, 15),
    (11, -1, 83, 4, -12, 1, 16, -8, 3, 43, 15, 8, 0),
    (16, -6, 77, 6, -29, -54, 20, -15, -53, 33, 25, -104, -12),
    (17, -6, 76, 5, -24, -55, 21, -9, -55, 32, 27, -110, -14),
    (22, 1, 83, 4, 12, 5, 12, 5, 0, 43, 14, 0, 9),
    (26, 5, 85, 2, 25, 48, 6, 12, 44, 32, -3, 107, 26),
    (27, 5, 84, 1, 20, 48, 7, 6, 48, 32, -4, 112, 28),
    (32, -1, 81, 6, -16, -6, 18, -10, -1, 45, 14, 0, 2),
    (36, -5, 76, 6, -29, -51, 22, -13, -50, 34, 25, -107, -13),
    (37, -6, 75, 5, -22, -53, 23, -5, -52, 32, 28, -115, -15),
    (42, 1, 82, 5, 13, 5, 13, 8, 4, 44, 14, -5, 3),
    (45, 3, 86, 3, 14, 19, 9, 18, 16, 35, 4, 32, 20),
    (48, 2, 89, 0, 5, 9, 6, 25, 6, 29, -3, 42, 24),
    (52, 1, 91, 0, -8, -18, 8, 22, -12, 29, -5, 9, 25),
    (56, 0, 83, 6, 11, 3, 15, 17, 3, 45, 8, 19, 5),
    (60, 6, 73, 10, 33, 52, 24, 29, 54, 38, 20, 92, -10),
    (65, 11, 67, 14, 44, 76, 30, 31, 73, 34, 28, 134, -18),
    (68, 10, 67, 13, 40, 74, 29, 24, 73, 33, 28, 138, -16),
    (72, 6, 74, 7, 23, 54, 19, 12, 51, 34, 25, 112, -3),
    (77, 1, 88, 1, 7, 17, 8, 1, 14, 30, 28, 67, 20),
    (80, *READY)]


def musou_step(f, sign):
    """Four running contacts followed by a tucked pivot and a wide planted finish."""
    neutral = Vector((.19*sign, .137, -.014))
    first = Vector((.15*sign, .137, .36*sign))
    if f < 6:
        t = smooth(f/6)
        return neutral.lerp(first, t) + UP*(.06*math.sin(math.pi*t))
    if f < 43:
        beats = (6, 17, 27, 37, 48)
        i = next(j for j in range(4) if f < beats[j+1])
        t = (f-beats[i])/(beats[i+1]-beats[i])
        support = (i%2 == 0) == (sign > 0)
        z = .36*(1-2*t) if support else .36*(2*smooth(t)-1)
        lift = 0 if support else .22*math.sin(math.pi*t)**2
        return Vector((.15*sign, .137+lift, z))

    # Reach the same foot positions at sample 43 before closing the stance.
    contact = Vector((.15*sign, .137+(.22 if sign>0 else 0), .035*sign))
    tuck = Vector((.105*sign, .137+(.26 if sign>0 else 0), .04*sign))
    land = Vector((.29*sign, .137, .24*sign))
    if f < 50:
        return contact.lerp(tuck, smooth((f-43)/7))
    if f < 62:
        t = smooth((f-(51 if sign>0 else 55))/(8 if sign>0 else 7))
        return tuck.lerp(land, t) + UP*((.06 if sign>0 else .11)*math.sin(math.pi*t))
    t = smooth((f-(71 if sign>0 else 68))/(9 if sign>0 else 10))
    return land.lerp(neutral, t) + UP*(.07*math.sin(math.pi*t))


for i, base in enumerate(('Light', 'Return', 'Chop'), 1):
    ATTACKS['Air'+str(i)] = [(0, *JUMP), *ATTACKS[base][2:-2], (80, *JUMP)]
for gait in ('Walk', 'Run'):
    ATTACKS[gait] = [(0, *READY), (80, *READY)]


def sample(keys, frame):
    """Cubic interpolation with time-scaled tangents and flat extrema."""
    i = next(j for j in range(len(keys) - 1) if keys[j+1][0] >= frame)
    a, b = keys[i:i+2]
    h = b[0] - a[0]
    t = (frame - a[0]) / h

    def slope(j, k):
        if j == 0 or j == len(keys)-1:
            return 0
        left, mid, right = keys[j-1:j+2]
        d0 = (mid[k]-left[k]) / (mid[0]-left[0])
        d1 = (right[k]-mid[k]) / (right[0]-mid[0])
        return 2*d0*d1/(d0+d1) if d0*d1 > 0 else 0

    return [a[k]+(b[k]-a[k])*smooth(t) + h*t*(1-t)*((1-t)*slope(i,k)-t*slope(i+1,k))
            for k in range(1, len(a))]


def bake(name, keys):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(rig_file))
    arm = next(o for o in bpy.context.selected_objects if o.type == 'ARMATURE')
    bpy.context.view_layer.update()
    world = arm.matrix_world.copy()
    arm.parent = None
    arm.matrix_world = world
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, 81
    scene.render.fps, scene.render.fps_base = 30, 1
    bones = arm.data.bones
    rest = {b.name: b.head_local.copy() for b in bones}
    rot = {b.name: b.matrix_local.to_quaternion() for b in bones}
    prev = {}
    heavy = name in ('Heavy', 'Finisher', 'Light6', 'Whirl', 'Rush', 'AirSlam')
    gait = name in ('Walk', 'Run')
    aerial = name in ('Jump', 'Air1', 'Air2', 'Air3')
    link = name in ('Return', 'Chop', 'Light4', 'Light5', 'Light6', 'Lift', 'Rush', 'Whirl', 'Wave', 'Finisher')

    def origin(b):
        par = bones[b].parent.name
        return pos[par] + delta[par] @ (rest[b]-rest[par])

    def pose(b, q):
        pos[b], delta[b] = origin(b), q

    def chain(a, b, c, target, pole, extra=0):
        """Two-link IK. Extend the forearm to the virtual palm for a rigid grip."""
        start = origin(a)
        upper, lower = rest[b]-rest[a], rest[c]-rest[b]
        u, v = upper.length, lower.length + extra
        ray = target-start
        d = min(u+v-.001, max(abs(u-v)+.001, ray.length))
        ray.normalize()
        side = (pole - ray*pole.dot(ray)).normalized()
        proj = (d*d + u*u - v*v) / (2*d)
        bend = start + ray*proj + side*math.sqrt(max(u*u-proj*proj, 0))
        base = delta[bones[a].parent.name]
        q = (base @ upper).rotation_difference(bend-start) @ base
        pose(a, q)
        pose(b, (q @ lower).rotation_difference(start + d*ray - bend) @ q)

    for f in range(81):
        scene.frame_set(f+1)
        x, y, z, hip, chest, lean, gaze, bearing, reach, drop, az, elevation = sample(keys, f)
        phase = 2*math.pi*f/80
        run = name == 'Run'
        if gait:
            x, y = -2*math.cos(phase), (86 if run else 89) - (3 if run else 1.8)*math.cos(2*phase)
            hip, chest, lean = -10*math.cos(phase), 13+10*math.cos(phase), 19 if run else 10
            bearing, az, elevation = chest, 65+10*math.cos(phase), (4 if run else 14)+3*math.sin(2*phase)
            drop, reach = 25+2*math.cos(phase), 33
        turn = 0
        if name in ('Wave', 'Finisher'):
            # Anticipate the turn before the active window. Face forward at contact.
            turn = -sample([(0,0),(10,69),(22,264),(36,360),(50,437),(57,442),(80,360)], f)[0]
        if name == 'Musou':
            turn = sample([(0,0),(41,0),(45,67),(48,138),(52,237),(56,332),
                           (60,358),(63,360),(80,360)], f)[0]
        pos = {'Hips': Vector((x, y, z))*.01}
        delta = {'Hips': yaw(hip)}
        for b, w in [('Spine', .25), ('Spine1', .63), ('Spine2', 1)]:
            pose(b, yaw(hip+(chest-hip)*w) @ tilt(lean*w))
        pose('Neck', yaw((chest+gaze)*.5) @ tilt(lean*.42))
        pose('Head', yaw(gaze) @ tilt(lean*.18-5))

        # One weight-bearing foot stays planted while the other repositions.
        feet = {}
        for s, sign in SIDES:
            pose(s+'Shoulder',delta['Spine2'])
            start, stop = ((2,16) if sign == 1 else (16,31)) if heavy else ((1,15) if sign==1 else (8,22))
            back = 62 if sign == -1 else 68
            stride = smooth((f-start)/(stop-start)) - smooth((f-back)/(80-back))
            if link:
                stride = max(stride, 1-smooth(f/16))
            if name == 'Idle' or aerial:
                stride = 0
            lift = 4*stride*(1-stride)
            ankle = Vector((.19*sign, .137, -.014))
            ankle += Vector((sign*(.12 if heavy else .055), 0, -sign*(.26 if heavy else .135))) * stride
            ankle.y += (.085 if heavy else .035)*lift
            if gait:
                # Contact travels back at the stride speed, swing clears the ground.
                t = (f/80 + (0 if sign == 1 else .5)) % 1
                support = .35 if run else .52
                swing = max(0, (t-support)/(1-support))
                fore = 1-2*t/support if t<support else 2*smooth(swing)-1
                ankle = Vector((.12*sign, .137+(.32 if run else .13)*math.sin(math.pi*swing)**2,
                                (.46 if run else .37)*fore-.025))
            if aerial or name in ('Finisher', 'AirSlam'):
                tuck = 1 if name.startswith('Air') and aerial else smooth(f/20)*smooth((51-f)/18)
                if name == 'Jump':
                    tuck = smooth(f/22)*smooth((80-f)/22)
                ankle += Vector((-.05*sign, .33 if sign>0 else .14, .09 if sign>0 else -.24))*tuck
            if name == 'Musou':
                ankle = musou_step(f, sign)
            elif turn:
                ankle.x *= .75
                ankle.z *= .65
            feet[s] = ankle
            a, b, c = s+'UpLeg', s+'Leg', s+'Foot'
            span = (rest[b]-rest[a]).length+(rest[c]-rest[b]).length-.006
            offset = origin(a)-ankle
            ceiling = math.sqrt(max(.01, span*span-offset.x**2-offset.z**2))
            pos['Hips'].y -= max(0, offset.y-ceiling)
        for s, sign in SIDES:
            a, b, c = s+'UpLeg', s+'Leg', s+'Foot'
            swivel = sign*6 if gait else sign*19 + hip*.54
            if name == 'Musou':
                # Keep the supporting foot facing forward through the running beats.
                run_weight = smooth(f/6)*smooth((49-f)/7)
                swivel = swivel*(1-run_weight) + sign*8*run_weight
            chain(a, b, c, feet[s], yaw(swivel) @ FRONT)
            pose(c, yaw(swivel-sign*10))

        center = (origin('LeftArm')+origin('RightArm'))*.5
        mid = center + (yaw(bearing) @ FRONT * reach - UP*drop)*.01
        direction = yaw(az) @ tilt(-elevation) @ FRONT
        goals = {s:mid+direction*sign*(.161 if heavy else .131) for s,sign in SIDES}
        for _ in range(5):
            for s, sign in SIDES:
                a,b,c = s+'Arm',s+'ForeArm',s+'Hand'
                d = goals[s]-origin(a)
                limit = (rest[b]-rest[a]).length+(rest[c]-rest[b]).length+.087
                if d.length>limit:
                    adjust = d.normalized()*(limit-d.length)
                    for k in goals:
                        goals[k] += adjust
        for s, sign in SIDES:
            a,b,c = s+'Arm',s+'ForeArm',s+'Hand'
            hand = rest[c+'Middle1']-rest[c]
            pole = yaw(chest) @ Vector((sign*.67,-1,-.3))
            chain(a,b,c,goals[s],pole,hand.length*.75)
            pose(c, (delta[b] @ hand).rotation_difference(goals[s]-origin(c)) @ delta[b])

            # The rig only supplies a single finger chain on each hand.
            for joint, bend in enumerate((32, 72, 101), 1):
                pose(c+'Middle'+str(joint), delta[c] @ Quaternion(FRONT, rad(-sign*bend)))

        if turn:
            q = yaw(turn)
            pos['Hips'] = q @ pos['Hips']
            delta = {n:q@r for n,r in delta.items()}
        for b in arm.pose.bones:
            n = b.name
            if n not in delta:
                continue
            parent = delta[b.parent.name] if b.parent else Quaternion()
            q = rot[n].inverted() @ parent.inverted() @ delta[n] @ rot[n]
            if n in prev:
                q.make_compatible(prev[n])
            prev[n] = q.copy()
            b.rotation_mode = 'QUATERNION'
            b.rotation_quaternion = q
            b.keyframe_insert('rotation_quaternion',frame=f+1)
            if not b.parent:
                b.location = rot[n].inverted() @ (pos[n]-rest[n])
                b.keyframe_insert('location',frame=f+1)
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=str(out/('AS_Guandao_'+name+'.fbx')),use_selection=True,
        object_types={'ARMATURE'},add_leaf_bones=False,axis_forward='-Z',axis_up='Y',
        bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0.0)


# Match the outgoing pose at the buffered combo window (sample 60).
for previous, following in [('Light','Return'), ('Return','Chop'), ('Chop','Light4'),
                            ('Light4','Light5'), ('Light5','Light6'), ('Light','Lift'),
                            ('Return','Rush'), ('Chop','Whirl'), ('Light4','Wave'), ('Light5','Finisher')]:
    ATTACKS[following][0] = (0, *sample(ATTACKS[previous], 60))

for attack, poses in ATTACKS.items():
    bake(attack, poses)
