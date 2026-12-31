#!/usr/bin/env python3
"""Sunset City's own moves, made from key poses: punches, kicks, the knife, every gun held, drawn, fired and reloaded, grenades thrown,
hits taken. Each is written into the plugin's Moves folder as the same kind of file unreal/tools/video_to_move.py makes from a video: which
way each part of the body points, frame by frame (x forward, y right, z up), nothing about bone lengths. So the game plays them on any
character's skeleton (SunsetCityMoves.h): City Sample's MetaHumans and anyone else.

A move here is a list of key poses in time. A pose gives the hips' turn and how high they are, the chest's turn on the hips, the head's on
the chest, where each hand is and which way it points, and where each foot is on the floor (or in the air, for a kick). Hands and feet are
placed in the body's own frame: x forward, y right, z up, from the floor between the feet as the body stood at the start. The arms and the legs are bent to reach (two bones, the elbow or the knee pointing the way it is told), on a body
of a MetaHuman's proportions. Between key poses, every number goes smoothly from one to the next (each key says how: eased, snapped, ...).

    python3 unreal/tools/make_moves.py              all of them
    python3 unreal/tools/make_moves.py Punch_Jab    only these
    python3 unreal/tools/make_moves.py --list       their names
    python3 unreal/tools/make_moves.py --check      whether the files are as it makes them now (the tests run this)

Then unreal/tools/preview_moves.py draws them (a sheet of pictures, and a moving picture of each), to look at before the game is built.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, '..', 'Plugins', 'SunsetCityGame', 'Moves'))
FPS = 30

# ------------------------------------------------------------------------------------------------------------------------ arithmetic


def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def length(a): return math.sqrt(dot(a, a))


def unit(a, otherwise=(1.0, 0.0, 0.0)):
    n = length(a)
    return mul(a, 1.0 / n) if n > 1e-9 else otherwise


def flat(a, axis):
    """a without its part along axis (a unit vector)"""
    return sub(a, mul(axis, dot(a, axis)))


def lerp(a, b, t):
    if isinstance(a, (int, float)):
        return a + (b - a) * t
    return tuple(lerp(x, y, t) for x, y in zip(a, b))


# A turn is a 3x3 matrix as its three columns: where x (forward), y (right) and z (up) go.
def turn_yaw(deg):
    """to the right (forward goes towards +y)"""
    a = math.radians(deg)
    return ((math.cos(a), math.sin(a), 0.0), (-math.sin(a), math.cos(a), 0.0), (0.0, 0.0, 1.0))


def turn_pitch(deg):
    """up (forward goes towards +z)"""
    a = math.radians(deg)
    return ((math.cos(a), 0.0, math.sin(a)), (0.0, 1.0, 0.0), (-math.sin(a), 0.0, math.cos(a)))


def turn_roll(deg):
    """leaning to the right (up goes towards +y)"""
    a = math.radians(deg)
    return ((1.0, 0.0, 0.0), (0.0, math.cos(a), -math.sin(a)), (0.0, math.sin(a), math.cos(a)))


def apply(m, v):
    return add(add(mul(m[0], v[0]), mul(m[1], v[1])), mul(m[2], v[2]))


def compose(a, b):
    """a after b"""
    return (apply(a, b[0]), apply(a, b[1]), apply(a, b[2]))


def ypr(yaw, pitch, roll):
    return compose(turn_yaw(yaw), compose(turn_pitch(pitch), turn_roll(roll)))


def about(axis, deg, v):
    """v turned about a unit axis (by the right hand's rule in these numbers)"""
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    return add(add(mul(v, c), mul(cross(axis, v), s)), mul(axis, dot(axis, v) * (1 - c)))


# ------------------------------------------------------------------------------------------------------------------------ the body

# A MetaHuman's proportions (cm), standing: the same as the made-up skeleton in unreal/Tests/cpp/moves_test.cpp.
UPPER_ARM, FOREARM, HAND = 28.3, 25.5, 8.5
THIGH, CALF = 42.0, 41.0
PELVIS_Z = 95.0                      # the hips' middle, standing straight
HIP = (0.0, 10.0, -3.0)              # each hip joint from the hips' middle (y: + right)
CHEST_UP = 30.0                      # the chest's turning point above the hips' middle (the middle of the spine)
SHOULDER = (0.0, 17.0, 22.0)         # each shoulder from the chest's turning point
NECK_UP = 28.0
ANKLE_Z = 9.0                        # the ankle over the floor, the foot flat
LEG = THIGH + CALF                   # a leg's length as the game measures it (the hip to the ankle)
BALL = (14.0, -7.0)                  # the ball of the foot from the ankle: along the toes, along the sole's up
HEEL = (-5.0, -8.0)                  # the back of the heel, the same way
PALM = HAND * 0.55                   # where the left palm holds a gun, along the hand from the wrist
# How each weapon lies in the right hand, in the hand's own directions (the knuckles', the index finger's side, the palm's side): its barrel, its top,
# and the middle of its grip from the wrist in lengths of the palm. The same as the game's (SunsetCityGunParts.h, Kits: Barrel and Grip).
GRIPS = {
    'Pistol': ((0.943, -0.092, 0.318), (0.106, 0.994, -0.028), (0.897, 0.042, 0.449)),
    'SMG': ((0.989, -0.145, 0.026), (0.146, 0.988, -0.042), (0.939, 0.147, 0.449)),
    'Shotgun': ((0.989, -0.145, 0.026), (0.146, 0.988, -0.042), (0.855, -0.161, 0.343)),
    'Rocket': ((0.968, 0.0, 0.250), (0.0, 1.0, 0.0), (0.981, 0.119, 0.449)),
    'Knife': ((0.740, 0.669, 0.074), (-0.666, 0.743, -0.067), (0.987, 0.056, 0.385)),
}


def two_bone(root, target, a, b, pole):
    """the middle joint for a limb from root reaching target (bones a and b long), bent the way pole points; and where the end got to"""
    to = sub(target, root)
    d = length(to)
    u = unit(to, (0.0, 0.0, -1.0))
    d = max(abs(a - b) + 0.01, min(a + b - 0.01, d))
    n = unit(flat(pole, u), unit(flat((0.0, 0.0, -1.0), u), (1.0, 0.0, 0.0)))
    ca = max(-1.0, min(1.0, (a * a + d * d - b * b) / (2 * a * d)))
    sa = math.sqrt(max(0.0, 1 - ca * ca))
    mid = add(root, mul(add(mul(u, ca), mul(n, sa)), a))
    end = add(root, mul(u, d))
    return mid, end


class Pose:
    """One key pose. Angles in degrees; places in cm. Every number has a default, so a key gives only what it changes from the last one."""
    FIELDS = {
        # the hips: turned (to the right, up, leaning right) and moved (forward, right, up) from standing over the middle of the feet
        'hips': (0.0, 0.0, 0.0), 'hips_at': (0.0, 0.0, -2.0),
        # the chest on the hips, the head on the chest
        'chest': (0.0, 0.0, 0.0), 'head': (0.0, 0.0, 0.0),
        # each hand: where the wrist is, which way the knuckles point and which way the index finger's side is (the thumb's side); and
        # which way the elbow points
        'r_hand': (6.0, 22.0, 94.0), 'r_dir': (0.15, 0.2, -1.0), 'r_side': (1.0, 0.0, 0.0), 'r_elbow': (-1.0, 0.3, 0.0),
        'l_hand': (6.0, -22.0, 94.0), 'l_dir': (0.15, -0.2, -1.0), 'l_side': (1.0, 0.0, 0.0), 'l_elbow': (-1.0, -0.3, 0.0),
        # each foot: where the ankle is (on the floor: forward, right, how high), which way the toes point (turned right, up) and which way
        # the knee points (turned right from the toes, up from level)
        'r_foot': (0.0, 11.0, ANKLE_Z), 'r_toes': (8.0, 0.0), 'r_knee': (0.0, 0.0),
        'l_foot': (0.0, -11.0, ANKLE_Z), 'l_toes': (-8.0, 0.0), 'l_knee': (0.0, 0.0),
    }

    def __init__(self, **kw):
        for k in kw:
            if k not in self.FIELDS and k not in ('t', 'ease'):
                raise KeyError(k)
        self.values = kw

    def filled(self, before):
        v = dict(before)
        v.update({k: x for k, x in self.values.items() if k in self.FIELDS})
        return v


PARTS = ['pelvis', 'chest', 'head', 'upperarm_l', 'lowerarm_l', 'hand_l', 'upperarm_r', 'lowerarm_r', 'hand_r',
         'thigh_l', 'calf_l', 'foot_l', 'thigh_r', 'calf_r', 'foot_r']


def solve(v):
    """A pose's numbers, as each part's two directions (and the joints' places, for drawing)."""
    hips = ypr(*v['hips'])
    mid = add((0.0, 0.0, PELVIS_Z), v['hips_at'])
    chest = compose(hips, ypr(*v['chest']))
    head = compose(chest, ypr(*v['head']))
    pivot = add(mid, apply(hips, (0.0, 0.0, CHEST_UP)))
    out, at = {}, {'pelvis': mid, 'pivot': pivot, 'neck': add(pivot, apply(chest, (0.0, 0.0, NECK_UP)))}
    at['head'] = add(at['neck'], apply(head, (2.0, 0.0, 12.0)))
    out['pelvis'] = (hips[0], hips[2])
    out['chest'] = (chest[0], chest[2])
    out['head'] = (head[0], head[2])

    for s, sign in (('l', -1.0), ('r', 1.0)):
        shoulder = add(pivot, apply(chest, (SHOULDER[0], SHOULDER[1] * sign, SHOULDER[2])))
        wanted = v[s + '_hand']
        pole = v[s + '_elbow']
        elbow, wrist = two_bone(shoulder, wanted, UPPER_ARM, FOREARM, pole)
        at['miss_hand_' + s] = length(sub(wanted, wrist))
        upper = unit(sub(elbow, shoulder))
        fore = unit(sub(wrist, elbow))
        bend = flat(fore, upper)
        upper2 = unit(bend) if length(bend) > 0.05 else unit(flat(mul(pole, -1.0), upper), (1.0, 0.0, 0.0))
        hand = unit(v[s + '_dir'])
        side = unit(flat(v[s + '_side'], hand), unit(flat((0.0, 0.0, 1.0), hand)))
        out['upperarm_' + s] = (upper, upper2)
        out['lowerarm_' + s] = (fore, None)
        out['hand_' + s] = (hand, side)
        at['shoulder_' + s], at['elbow_' + s], at['wrist_' + s] = shoulder, elbow, wrist
        at['knuckles_' + s] = add(wrist, mul(hand, HAND))

        hip = add(mid, apply(hips, (HIP[0], HIP[1] * sign, HIP[2])))
        ankle = v[s + '_foot']
        toes_yaw, toes_pitch = v[s + '_toes']
        toes = apply(ypr(toes_yaw, toes_pitch, 0.0), (1.0, 0.0, 0.0))
        sole = apply(ypr(toes_yaw, toes_pitch, 0.0), (0.0, 0.0, 1.0))
        k_yaw, k_up = v[s + '_knee']
        knee_dir = apply(ypr(toes_yaw + k_yaw, k_up, 0.0), (1.0, 0.0, 0.0))
        knee, got = two_bone(hip, ankle, THIGH, CALF, knee_dir)
        at['miss_foot_' + s] = length(sub(ankle, got))
        ankle = got
        thigh = unit(sub(knee, hip))
        calf = unit(sub(ankle, knee))
        fold = flat(calf, thigh)
        thigh2 = unit(fold) if length(fold) > 0.05 else unit(flat(mul(knee_dir, -1.0), thigh), (-1.0, 0.0, 0.0))
        out['thigh_' + s] = (thigh, thigh2)
        out['calf_' + s] = (calf, None)
        out['foot_' + s] = (toes, sole)
        at['hip_' + s], at['knee_' + s], at['ankle_' + s] = hip, knee, ankle
        at['toe_' + s] = add(ankle, add(mul(toes, BALL[0]), mul(sole, BALL[1])))
    return out, at


def lift_of(at):
    """how high the lowest foot is off the floor, as a share of the leg (the game puts it there: a run's moment with both feet up); the
    ankles and the balls of the feet against where they are standing"""
    low = min(min(at['ankle_' + s][2] - ANKLE_Z, at['toe_' + s][2] - (ANKLE_Z + BALL[1])) for s in 'lr')
    return low / LEG if low > 0.3 else 0.0


# ------------------------------------------------------------------------------------------------------------------------ easing

def ease(kind, t):
    t = max(0.0, min(1.0, t))
    if kind == 'linear':
        return t
    if kind == 'in':           # slow, then fast (a wind-up into a strike)
        return t * t * t
    if kind == 'out':          # fast, then slow (a strike landing, a recoil)
        return 1 - (1 - t) ** 3
    if kind == 'snap':         # very fast out (a punch)
        return 1 - (1 - t) ** 5
    if kind == 'hold':         # stays, then jumps at the end
        return 0.0 if t < 1.0 else 1.0
    return t * t * (3 - 2 * t)  # 'smooth'


class Move:
    """mode: full (the whole body), upper (the spine, the head and the arms, over the legs as they go), torso (the spine and the head only:
    the arms go with the chest as they are) or hold (a gun held: the first frame aimed, the second low and ready). aim: how far the move
    turns to where the camera looks (0..1; its frames are aimed level and straight ahead). ready (holds): what the ready frame moves, right
    (the right arm), arms (both) or none (nothing: only the aimed frame, while aiming). lefthand (holds): the gun the left hand holds, where
    SUPPORT says (the game keeps it there wherever the gun goes)."""
    def __init__(self, name, what, mode='full', aim=None, ready=None, lefthand=None, keys=(), hold_frames=None):
        self.name, self.what, self.mode, self.aim, self.ready, self.lefthand = name, what, mode, aim, ready, lefthand
        self.keys = list(keys)
        self.hold_frames = hold_frames

    def frames(self):
        """every frame's numbers, from the keys (each key: t in seconds, and how it is reached: ease)"""
        if self.hold_frames is not None:
            values = []
            v = dict(Pose.FIELDS)
            for k in self.hold_frames:
                v = k.filled(v)
                values.append(dict(v))
            return values
        filled, v = [], dict(Pose.FIELDS)
        for k in self.keys:
            v = k.filled(v)
            filled.append((k.values.get('t', 0.0), k.values.get('ease', 'smooth'), dict(v)))
        end = filled[-1][0]
        n = int(round(end * FPS)) + 1
        out = []
        for i in range(n):
            t = i / FPS
            j = 0
            while j + 1 < len(filled) and filled[j + 1][0] <= t:
                j += 1
            if j + 1 >= len(filled):
                out.append(filled[-1][2])
                continue
            t0, _, a = filled[j]
            t1, kind, b = filled[j + 1]
            s = ease(kind, (t - t0) / max(1e-6, t1 - t0))
            out.append({f: lerp(a[f], b[f], s) for f in Pose.FIELDS})
        return out

    loop = False
    stride = None

    def text(self):
        lines = ['# Sunset City move %s: %s. Made from key poses by unreal/tools/make_moves.py: which way each part of the body points'
                 % (self.name, self.what),
                 '# (x forward, y right, z up, as the body faced at the start).',
                 'move ' + self.name, 'fps %d' % FPS, 'mode ' + self.mode]
        if self.aim is not None:
            lines.append('aim %.2f' % self.aim)
        if self.ready:
            lines.append('ready ' + self.ready)
        if self.lefthand:
            spot, knuckles, side = SUPPORT[self.lefthand]
            lines.append('lefthand ' + ' '.join('%.3f' % x for x in list(spot) + list(unit(knuckles)) + list(unit(side))))
        if self.loop:
            lines.append('loop 1')
        if self.stride:
            lines.append('stride %.4f' % (self.stride / LEG))
        frames = self.frames()
        lines.append('frames %d' % len(frames))
        lines.append('parts ' + ' '.join(PARTS))
        for v in frames:
            parts, at = solve(v)
            nums = [lift_of(at)]
            for p in PARTS:
                a, b = parts[p]
                nums += list(a) + (list(b) if b is not None else [0.0, 0.0, 0.0])
            lines.append('f ' + ' '.join('%.3f' % (0.0 if abs(x) < 0.0005 else x) for x in nums))
        return '\n'.join(lines) + '\n'


class Cycle(Move):
    """A move that goes round and round (walking, running, standing and breathing): fn(p) gives a pose's numbers for p from 0 to 1 round
    the cycle (the last frame the same as the first). stride: how far the body goes in one cycle (cm, on this body), for the game to play it
    as fast as the character moves (as a share of the leg in the file)."""
    loop = True

    def __init__(self, name, what, period, fn, stride=None, mode='full'):
        Move.__init__(self, name, what, mode=mode)
        self.period, self.fn, self.stride = period, fn, stride

    def frames(self):
        n = max(2, int(round(self.period * FPS)))
        out = []
        for i in range(n + 1):
            v = dict(Pose.FIELDS)
            v.update(self.fn((i % n) / n))
            out.append(v)
        return out


def cycle(name, what, period, fn, **kw):
    MOVES.append(Cycle(name, what, period, fn, **kw))


def smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def foot_turned(deg, u, w):
    """a point on the foot (u along the toes, w along the sole's up, from the ankle), the toes turned up by deg: forward and up"""
    a = math.radians(deg)
    return (u * math.cos(a) - w * math.sin(a), u * math.sin(a) + w * math.cos(a))


def gait(stride, duty, heel0, strike, off, swing_up, swing_peak=0.45, flat_at=0.15, roll_at=0.55, width=10.0, give=0.97):
    """Where each foot is (the ankle, forward and up) and how its toes point, for p round a walk or a run from the right heel coming
    down (p 0; the left one at p 0.5). On the floor for duty of the cycle: the heel landing heel0 ahead of the hips, toes up by strike, flat
    from flat_at of the way, rolled onto the ball from roll_at until it leaves toes down by off; the floor going back under it as fast as the
    body goes forward (stride in a cycle), so it does not slide. Then swung through the air, swing_up at the most (swing_peak of the way),
    to land again. And how high the hips can be (cm, their middle) for the legs on the floor to reach, bent a little (give)."""
    travel = stride * duty

    def stance(q):
        hx = heel0 - travel * q
        if q < roll_at:
            a = strike * (1 - smooth(q / flat_at))
            dx, dz = foot_turned(a, *HEEL)
            return (hx - dx, ANKLE_Z + HEEL[1] - dz), a
        a = off * smooth((q - roll_at) / (1 - roll_at))
        dx, dz = foot_turned(a, *BALL)
        return (hx + BALL[0] - HEEL[0] - dx, ANKLE_Z + BALL[1] - dz), a

    leave, leave_a = stance(1.0)
    land, land_a = stance(0.0)
    # (the foot's speed as it leaves and lands: the floor's, so the swing joins on smoothly)
    tangent = -travel * (1 - duty) / duty

    def swing(s):
        h00, h10, h01, h11 = 2 * s ** 3 - 3 * s ** 2 + 1, s ** 3 - 2 * s ** 2 + s, -2 * s ** 3 + 3 * s ** 2, s ** 3 - s ** 2
        x = h00 * leave[0] + h10 * tangent + h01 * land[0] + h11 * tangent
        bump = math.sin(math.pi * min(1.0, s / (2 * swing_peak))) if s < swing_peak else math.sin(math.pi * (0.5 + 0.5 * (s - swing_peak) / (1 - swing_peak)))
        z = leave[1] + (land[1] - leave[1]) * smooth(s) + swing_up * bump
        a = leave_a + (0.0 - leave_a) * smooth(s / 0.5) if s < 0.5 else land_a * smooth((s - 0.5) / 0.5)
        return (x, z), a

    def foot(p):
        p %= 1.0
        if p < duty:
            (x, z), a = stance(p / duty)
            return (x, z), a, True
        (x, z), a = swing((p - duty) / (1 - duty))
        return (x, z), a, False

    def hips_z(p):
        """the highest the hips' middle can be at p, for the feet on the floor to be reached (none on the floor: as high as standing)"""
        best = PELVIS_Z
        for side, q in ((1.0, p), (-1.0, p + 0.5)):
            (x, z), _, down = foot(q)
            if down:
                reach = give * LEG
                best = min(best, z - HIP[2] + math.sqrt(max(0.0, reach * reach - x * x)))
        return best

    def at(p, side):
        """the foot on side (1 right, -1 left) at p: the ankle (forward, right, up), the toes' pitch, whether it is on the floor"""
        (x, z), a, down = foot(p if side > 0 else p + 0.5)
        return (x, width * side, z), a, down

    return at, hips_z


def round_smooth(values, reach):
    """values round a cycle, each the mean of those within reach of it (going round)"""
    n = len(values)
    return [sum(values[(i + j) % n] for j in range(-reach, reach + 1)) / (2 * reach + 1) for i in range(n)]


# ------------------------------------------------------------------------------------------------------------------------ guns in hand

IN_HAND = ['Pistol']                 # the weapon the moves being written are for (hold_of)


def hold_of(gun):
    IN_HAND[0] = gun


def gun_hand(barrel, top, gun):
    """the right hand's three ways (its knuckles', its index finger's side, its palm's) for a gun whose barrel and top point these ways"""
    a = unit(barrel)
    t = unit(flat(top, a))
    r = cross(t, a)
    ha = unit(GRIPS[gun][0])
    ht = unit(flat(GRIPS[gun][1], ha))
    hr = cross(ht, ha)
    return tuple(add(add(mul(a, ha[i]), mul(t, ht[i])), mul(r, hr[i])) for i in range(3))


def wrist_for(palm, knuckles):
    """the left wrist, for its palm to be at palm"""
    return sub(palm, mul(unit(knuckles), PALM))


def held(palm, barrel=(1, 0, 0), top=(0, 0, 1), gun=None):
    """the right hand holding a weapon (the one the moves are for, if none is named) by its grip, that at palm, its barrel (a knife's blade) and its
    top pointing these ways"""
    k, s, n = gun_hand(barrel, top, gun or IN_HAND[0])
    at = GRIPS[gun or IN_HAND[0]][2]
    grip = mul(add(add(mul(k, at[0]), mul(s, at[1])), mul(n, at[2])), HAND)
    return {'r_hand': sub(palm, grip), 'r_dir': k, 'r_side': s}


# Where the left hand holds each two-handed gun, in the gun's own frame (x along the barrel, y right, z up, from the middle of the right palm):
# the palm's place, the way its knuckles point and its index finger's side. The game does the same (SunsetCityBody.cpp keeps the left hand
# there while the gun is held).
SUPPORT = {
    'Pistol': ((1.0, -3.4, -1.6), (0.35, 0.55, 0.75), (1.0, 0.0, 0.0)),
    'SMG': ((23.0, -1.5, 3.0), (0.25, 0.75, 0.6), (1.0, 0.0, 0.0)),
    'Shotgun': ((29.0, -1.4, 1.8), (0.25, 0.75, 0.6), (1.0, 0.0, 0.0)),
    'Rocket': ((18.0, -2.0, 6.5), (0.25, 0.75, 0.6), (1.0, 0.0, 0.0)),
}


def gun_frame(palm, barrel, top):
    a = unit(barrel)
    t = unit(flat(top, a))
    r = cross(t, a)
    return palm, a, r, t


def on_gun(palm, barrel, top, v, point=True):
    """a place (or, point False, a way) on the gun, from its own frame (x along the barrel, y right, z up, from the right palm)"""
    o, a, r, t = gun_frame(palm, barrel, top)
    w = add(add(mul(a, v[0]), mul(r, v[1])), mul(t, v[2]))
    return add(o, w) if point else w


def left_at(spot, knuckles, side, palm, barrel=(1, 0, 0), top=(0, 0, 1)):
    """the left hand's palm at spot on the gun (its own frame), its knuckles and index finger's side pointing these ways (also its own)"""
    at = on_gun(palm, barrel, top, spot)
    k = unit(on_gun(palm, barrel, top, knuckles, False))
    return {'l_hand': wrist_for(at, k), 'l_dir': k, 'l_side': on_gun(palm, barrel, top, side, False)}


def left_on(gun, palm, barrel=(1, 0, 0), top=(0, 0, 1), slide=0.0):
    """the left hand where it holds the gun (the right hand's palm at palm, the barrel and top pointing these ways); slide: that far
    further along the barrel (a pump pulled back: below 0)"""
    spot, k, s = SUPPORT[gun]
    return left_at((spot[0] + slide, spot[1], spot[2]), k, s, palm, barrel, top)


def both(gun, palm, barrel=(1, 0, 0), top=(0, 0, 1), **more):
    d = held(palm, barrel, top, gun)
    d.update(left_on(gun, palm, barrel, top))
    d.update(more)
    return d


def at_chest(values, offset):
    """a place given from the chest's turning point in the chest's own frame (x out of the chest, y to its right, z up the spine), in the
    body's frame, for a pose given as Pose fields (the rest as they stand)"""
    v = dict(Pose.FIELDS)
    v.update(values)
    _, at = solve(v)
    chest = compose(ypr(*v['hips']), ypr(*v['chest']))
    return add(at['pivot'], apply(chest, offset))


def at_chest_way(values, way):
    """a way given in the chest's own frame, in the body's frame"""
    v = dict(Pose.FIELDS)
    v.update(values)
    return apply(compose(ypr(*v['hips']), ypr(*v['chest'])), way)


def k(t, ease='smooth', **kw):
    kw.update({'t': t, 'ease': ease})
    return Pose(**kw)


MOVES = []


def move(name, what, keys=(), **kw):
    MOVES.append(Move(name, what, keys=keys, **kw))


import make_moves_book  # noqa: E402  (the moves themselves)

make_moves_book.book(sys.modules[__name__])


def main(argv):
    if '--check' in argv:
        # what would be written now is what is in the folder (a move changed here and not made again, or made and not changed here)
        stale = []
        for m in MOVES:
            path = os.path.join(OUT, m.name + '.txt')
            try:
                with open(path, newline='') as f:
                    have = f.read()
            except OSError:
                have = None
            if have != m.text():
                stale.append(m.name)
        if stale:
            print('not as make_moves.py makes them now (run it again): ' + ' '.join(stale))
            return 1
        return 0
    if '--list' in argv:
        for m in MOVES:
            print('%-22s %-6s %5.2f s  %s' % (m.name, m.mode, (len(m.frames()) - 1) / FPS, m.what))
        return 0
    want = [a for a in argv if not a.startswith('-')]
    names = {m.name for m in MOVES}
    for w in want:
        if w not in names:
            print('no move called', w)
            return 1
    os.makedirs(OUT, exist_ok=True)
    for m in MOVES:
        if want and m.name not in want:
            continue
        # a hand or a foot that cannot reach where it is told (more than a little): said, so the key can be put right
        worst = {}
        for i, v in enumerate(m.frames()):
            _, at = solve(v)
            for part in ('hand_l', 'hand_r', 'foot_l', 'foot_r'):
                if at['miss_' + part] > worst.get(part, (2.0, 0))[0]:
                    worst[part] = (at['miss_' + part], i)
        for part, (miss, i) in sorted(worst.items()):
            print('  %s: the %s is %.0f cm short of where it is told (frame %d)' % (m.name, part.replace('_', ' '), miss, i))
        path = os.path.join(OUT, m.name + '.txt')
        with open(path, 'w', newline='\n') as f:
            f.write(m.text())
        print('%s (%d frames)' % (os.path.relpath(path, os.path.join(HERE, '..', '..')), len(m.frames())))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
