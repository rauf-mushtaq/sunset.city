"""Epic's own motion capture as Sunset City's move files: guns and hits from the free Lyra Starter Game, jumps and Ace's own way of standing, walking,
running, stopping and turning from the free Game Animation Sample, and how other people stand and walk from City Sample itself.

Run in the editor of the City Sample project, after the one-click script has copied the animations in (they come from your own copies, and what
is made from them stays in this project: Saved/SunsetCity/Moves). Those people have other skeletons than the ones who move here, so an
animation cannot simply be played on them; a move file says which way each part of the body points, frame by frame, which any body can
follow (Private/SunsetCityMoves.h). The hands' own files say how the gun lies in the hand and how the fingers close round it.

    UnrealEditor-Cmd CitySample.uproject -run=pythonscript -script="lyra_moves.py" -nullrhi [-sunset_out="<folder>"]
        [-sunset_rig="<file>|<animation>"] [-sunset_hands="<file>|<animation>|<animation>..."] [-sunset_guns="<file>|<animation>..."]

And with any Python, no editor: which of a sample's animations are wanted from it (/Game/..., one a line), or copied from its Content folder into the
project's, those that are not there yet:

    python -I lyra_moves.py --list | --fetch "<sample>/Content" "<project>/Content"
"""
import math
import os
import re
import shutil
import sys
try:
    import unreal
except ImportError:
    unreal = None

VERSION = 5
HOME = '/Game/Characters/Heroes/Mannequin/Animations/'
PARTS = ['pelvis', 'chest', 'head', 'upperarm_l', 'lowerarm_l', 'hand_l', 'upperarm_r', 'lowerarm_r', 'hand_r',
         'thigh_l', 'calf_l', 'foot_l', 'thigh_r', 'calf_r', 'foot_r']
FINGERS = ['thumb', 'index', 'middle', 'ring', 'pinky']
FPS = 30.0

# name, mode, the animation(s) it is made from (a hold: aimed, then ready; from HOME, or a whole path), more lines (aim: how far it turns with where the
# camera looks), and how it is made: cut (from, to: seconds), off (it leaves the ground: heights are from where the animation has the person's own place,
# which the game moves), way (the person is moved along with it, as it goes), fps (fewer frames for something slow), own (one of a person's own steps:
# with where they get to and how they turn, frame by frame, for SunsetCityGait.h to choose from)
WANTS = [
    ('Hold_Pistol', 'hold', ['Locomotion/Pistol/MM_Pistol_Idle_ADS', 'Locomotion/Pistol/MM_Pistol_Idle_Hipfire'], {'ready': 'arms'}),
    ('Hold_SMG', 'hold', ['Locomotion/Rifle/MM_Rifle_Idle_ADS', 'Locomotion/Rifle/MM_Rifle_Idle_Hipfire'], {'ready': 'arms'}),
    ('Hold_Shotgun', 'hold', ['Locomotion/Shotgun/MM_Shotgun_Idle_ADS', 'Locomotion/Shotgun/MM_Shotgun_Idle_Hipfire'], {'ready': 'arms'}),
    ('ReloadPistol_Lyra', 'upper', ['Actions/MM_Pistol_Reload'], {'aim': 0.5}),
    ('ReloadRifle_Lyra', 'upper', ['Actions/MM_Rifle_Reload'], {'aim': 0.5}),
    ('ReloadShotgun_Lyra', 'upper', ['Actions/MM_Shotgun_Reload'], {'aim': 0.5}),
    ('EquipPistol_Lyra', 'upper', ['Actions/MM_Pistol_Equip'], {'aim': 0.5}),
    ('EquipRifle_Lyra', 'upper', ['Actions/MM_Rifle_Equip'], {'aim': 0.5}),
    ('FirePistol_Lyra', 'added', ['Actions/MM_Pistol_Fire'], {'aim': 1}),
    ('FireRifle_Lyra', 'added', ['Actions/MM_Rifle_Fire'], {'aim': 1}),
    ('FireShotgun_Lyra', 'added', ['Actions/MM_Shotgun_Fire'], {'aim': 1}),
    ('ButtPistol_Lyra', 'upper', ['Actions/MM_Pistol_Melee'], {'aim': 0.4}),
    ('ButtRifle_Lyra', 'upper', ['Actions/MM_Rifle_Melee'], {'aim': 0.4}),
    ('ButtShotgun_Lyra', 'upper', ['Actions/MM_Shotgun_Melee'], {'aim': 0.4}),
    ('Throw_Lyra', 'upper', ['Actions/MM_Rifle_GrenadeToss'], {'aim': 0.7}),
]
for w in ('Back_Lgt_01', 'Back_Med_01', 'Front_Hvy_01', 'Front_Lgt_01', 'Front_Lgt_02', 'Front_Lgt_03', 'Front_Lgt_04', 'Front_Med_01',
          'Front_Med_02', 'Left_Lgt_01', 'Left_Med_01', 'Right_Lgt_01', 'Right_Med_01'):
    WANTS.append(('React%s' % w.replace('_', '', 1).replace('_01', '_A').replace('_02', '_B').replace('_03', '_C').replace('_04', '_D'), 'added',
                  ['Actions/MM_HitReact_' + w], {}))
for w, n in (('Back_01', 'Back_A'), ('Front_01', 'Front_A'), ('Front_02', 'Front_B'), ('Front_03', 'Front_C'), ('Left_01', 'Left_A'), ('Right_01', 'Right_A')):
    WANTS.append(('Die' + n, 'full', ['Actions/MM_Death_' + w], {'way': 1}))
for gun, short in (('Pistol', 'Pistol'), ('Rifle', 'Rifle'), ('Unarmed', 'Free')):
    pre = 'MF' if gun == 'Unarmed' else 'MM'
    for go in ('Jog', 'Walk'):
        for way in ('Fwd', 'Bwd', 'Left', 'Right'):
            WANTS.append(('%s%s_%s' % (go, way, short), 'full', ['Locomotion/%s/%s_%s_%s_%s' % (gun, pre, gun, go, way)], {'loop': 1}))
    WANTS.append(('IdleLook_' + short, 'full', ['Locomotion/%s/%s' % (gun, {'Pistol': 'MM_Pistol_IdleBreak_Scan', 'Rifle': 'MM_Rifle_IdleBreak_Scan',
                                                                              'Unarmed': 'MF_Unarmed_Idle_Break'}[gun])], {}))
WANTS.append(('IdleFidget_Rifle', 'full', ['Locomotion/Rifle/MM_Rifle_IdleBreak_Fidget'], {}))
for gun in ('Pistol', 'Rifle', 'Shotgun'):
    WANTS.append(('Stand_' + gun, 'full', ['Locomotion/%s/MM_%s_Idle_Hipfire' % (gun, gun)], {'loop': 1}))          # (standing with it, low and ready; and aiming)
    WANTS.append(('Aimed_' + gun, 'full', ['Locomotion/%s/MM_%s_Idle_ADS' % (gun, gun)], {'loop': 1}))
for gun in ('Pistol', 'Rifle'):
    WANTS.append(('CrouchIdle_' + gun, 'full', ['Locomotion/%s/MM_%s_Crouch_Idle' % (gun, gun)], {'loop': 1}))
    for way in ('Fwd', 'Bwd', 'Left', 'Right'):
        WANTS.append(('Crouch%s_%s' % (way, gun), 'full', ['Locomotion/%s/MM_%s_Crouch_Walk_%s' % (gun, gun, way)], {'loop': 1}))

# jumps: from just before the feet leave the ground (blows: when they do) until well after they would be back on it
JUMPS = '/Game/Characters/UEFN_Mannequin/Animations/Jump/M_Neutral_Jump_'
for name, clip, first, off, last in (
        ('Stand_L', 'F_Start_Stand_Lfoot', 5, 11, 57), ('Stand_R', 'F_Start_Stand_Rfoot', 0, 4, 50), ('Walk_L', 'F_Start_Walk_Lfoot', 13, 18, 63),
        ('Walk_R', 'F_Start_Walk_Rfoot', 11, 16, 62), ('Run_L', 'F_Start_Run_Lfoot', 3, 8, 53), ('Run_R', 'F_Start_Run_Rfoot', 5, 10, 55),
        ('Sprint_L', 'F_Start_Sprint_Lfoot', 6, 11, 56), ('Sprint_R', 'F_Start_Sprint_Rfoot', 6, 11, 56), ('Back_L', 'B_Start_Lfoot', 0, 2, 38),
        ('Back_R', 'B_Start_Rfoot', 0, 2, 39), ('Left_L', 'LL_Start_Lfoot', 0, 4, 40), ('Left_R', 'LL_Start_Rfoot', 0, 0, 43),
        ('Right_L', 'RL_Start_Lfoot', 0, 0, 44), ('Right_R', 'RL_Start_Rfoot', 0, 2, 39)):
    WANTS.append(('Leap_' + name, 'full', [JUMPS + clip], {'off': 1, 'cut': (first / 30.0, last / 30.0), 'blows': '%.3f' % ((off - first) / 30.0)}))
for name, clip, first, last in (('Run_L', 'F_Off_Run_Lfoot', 22, 60), ('Run_R', 'F_Off_Run_Rfoot', 24, 62), ('Walk_L', 'F_Off_Walk_Lfoot', 36, 74), ('Walk_R', 'F_Off_Walk_Rfoot', 36, 74)):
    WANTS.append(('Off_' + name, 'full', [JUMPS + clip], {'off': 1, 'cut': (first / 30.0, last / 30.0)}))
WANTS.append(('Falling_Loop', 'full', [JUMPS + 'Loop_Fall'], {'off': 1, 'loop': 1, 'fps': 15}))
# ... and coming down (blows: when the feet touch)
for way, pre in (('', 'F'), ('Back', 'B'), ('Left', 'LL'), ('Right', 'RL')):
    for hard, kind, touch in (('', 'Light', 15), ('Hard', 'Heavy', 30)):
        for go in ('Stand', 'Walk', 'Run') + (('Sprint',) if not way else ()):
            for foot in ('L', 'R') if not way or go == 'Stand' else ('A',):
                clip = '%s_Land_%s_%s%s' % (pre, go, kind, '' if foot == 'A' else '_%sfoot' % foot)
                WANTS.append(('Land%s%s_%s_%s' % (way, hard, go, foot), 'full', [JUMPS + clip],
                              {'off': 1, 'cut': ((touch - 9) / 30.0, (touch + (44 if hard else 34) - (0 if go == 'Stand' else 12)) / 30.0), 'blows': '0.300'}))
for foot in 'LR':
    WANTS.append(('LandRoll_' + foot, 'full', [JUMPS + 'F_Land_Roll_%sfoot' % foot], {'off': 1, 'way': 2, 'cut': (0.7, 2.4), 'blows': '0.300'}))
    WANTS.append(('LandTrip_' + foot, 'full', [JUMPS + 'F_Land_Stumble_%sfoot' % foot], {'off': 1, 'cut': (0.7, 2.3), 'blows': '0.300'}))
# how the people of the city stand and walk: women and men, of an ordinary, a heavy and a slight build
CROWD = '/Game/Crowd/Character/Anims/Loco/'
for who in ('FTN', 'FTO', 'FTU'):
    for n, w in zip('ABCDE', ('Base', 'VarA', 'VarB', 'VarC', 'VarD')):
        WANTS.append(('Idle%s_%s' % (who, n), 'full', ['%s%s_Set/%s_N_Idle_%s' % (CROWD, who, who, w)], {'loop': 1, 'fps': 15}))
    for n, w in zip('ABC', ('', '_VarA', '_VarB')):
        WANTS.append(('Walk%s_%s' % (who, n), 'full', ['%s%s_Set/%s_N_Walk_F%s' % (CROWD, who, who, w)], {'loop': 1}))
    WANTS.append(('Hurry%s_A' % who, 'full', ['%s%s_Set/%s_N_Walk_F_Quickly' % (CROWD, who, who)], {'loop': 1}))
for who in ('MTN', 'MTO', 'MTU'):
    for n, w in zip('ABCDE', ('', '_B', '_C', '_D', '_E')):
        WANTS.append(('Idle%s_%s' % (who, n), 'full', ['%s%s_Set/%s_N_Idle%s' % (CROWD, who, who, w)], {'loop': 1, 'fps': 15}))
    for n, w in zip('ABC', ('B', 'E', 'F')):
        WANTS.append(('Walk%s_%s' % (who, n), 'full', ['%s%s_Set/%s_N_Walk_F_Var%s' % (CROWD, who, who, w)], {'loop': 1}))
WANTS.append(('HurryMTN_A', 'full', [CROWD + 'MTN_N_WalkQuickly_F'], {'loop': 1}))
# how you move: every start, step, turn and stop there is, on either foot
STEPS = '/Game/Characters/UEFN_Mannequin/Animations/'
WANTS.append(('AceStand_Loop', 'full', [STEPS + 'Idle/M_Neutral_Stand_Idle_Loop'], {'own': 1, 'loop': 1}))
for i in range(6):
    WANTS.append(('AceStand_%s' % 'ABCDEF'[i], 'full', [STEPS + 'Idle/M_Neutral_Stand_Idle_Break_v0%d' % (i + 1)], {'own': 1}))
for side in 'LR':
    for far in ('045', '090', '135', '180'):
        WANTS.append(('AceStand_Turn%s%s' % (side, far), 'full', [STEPS + 'Idle/M_Neutral_Stand_Turn_%s_%s' % (far, side)], {'own': 1}))
for go in ('Walk', 'Run', 'Sprint'):
    clip = STEPS + '%s/M_Neutral_%s_' % (go, go)
    for n, w in (('Loop', 'Loop_F'), ('LoopL', 'Loop_F_L_20'), ('LoopR', 'Loop_F_R_20')):
        WANTS.append(('Ace%s_%s' % (go, n), 'full', [clip + w], {'own': 1, 'loop': 1}))
    for foot in 'LR':
        WANTS.append(('Ace%s_Start%s' % (go, foot), 'full', [clip + 'Start_F_%sfoot' % foot], {'own': 1}))
        WANTS.append(('Ace%s_Stop%s' % (go, foot), 'full', [clip + 'Stop_F_%sfoot' % foot], {'own': 1}))
    for side in 'LR':
        for far in ('090', '180'):
            WANTS.append(('Ace%s_Away%s%s' % (go, side, far), 'full', [clip + 'Reface_Start_F_%s_%s' % (side, far)], {'own': 1}))
        for far in ('045', '090', '135', '180') if go != 'Sprint' else ('090', '180'):
            for foot in 'LR':
                WANTS.append(('Ace%s_Turn%s%s%s' % (go, side, far, foot), 'full', [clip + 'Turn_%s_%s_%sfoot' % (side, far, foot)], {'own': 1}))
        if go != 'Sprint':
            for wide in ('Small', 'Tight', 'Wide'):
                WANTS.append(('Ace%s_Arc%s%s' % (go, wide, side), 'full', [clip + ('Arc_F_%s_%s' if go == 'Walk' else 'Arc_%s_%s') % (wide, side)], {'own': 1}))
for a, b in (('Walk', 'Run'), ('Run', 'Walk'), ('Run', 'Sprint'), ('Sprint', 'Run'), ('Walk', 'Sprint'), ('Sprint', 'Walk')):
    for foot in 'LR':
        WANTS.append(('AceShift_%sTo%s%s' % (a, b, foot), 'full', [STEPS + '%s/M_Neutral_Transition_%s_to_%s_%sfoot' % (b, a, b, foot)], {'own': 1}))


# ------------------------------------------------------------------------------------------------------------ vectors (x, y, z), turns (x, y, z, w)

def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, k): return (a[0] * k, a[1] * k, a[2] * k)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def size(a): return math.sqrt(dot(a, a))


def unit(a, other=(0.0, 0.0, 0.0)):
    n = size(a)
    return mul(a, 1.0 / n) if n > 1e-9 else other


def flat(a, axis): return sub(a, mul(axis, dot(a, axis)))
def back(q): return (-q[0], -q[1], -q[2], q[3])


def times(a, b):
    return (a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
            a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2])


def turn(q, v):
    u = q[:3]
    t = mul(cross(u, v), 2.0)
    return add(add(v, mul(t, q[3])), cross(u, t))


# ------------------------------------------------------------------------------------------------------------ poses

LIB = unreal.AnimPoseExtensions if unreal else None
WORLD = unreal.AnimPoseSpaces.WORLD if unreal else None


def place(t):
    p, q = t.translation, t.rotation
    return (p.x, p.y, p.z), (q.x, q.y, q.z, q.w)


class Body:
    """the body in its reference pose: which way it faces, and each part's own directions (as FRig::Build works them out)"""

    def __init__(self, pose):
        self.names = set(str(n) for n in LIB.get_bone_names(pose))
        self.ref = {}
        r = self.r
        up = (0.0, 0.0, 1.0)
        for b in ('pelvis', 'head', 'thigh_l', 'thigh_r'):
            self.look(pose, b)
        left = unit(flat(sub(r('thigh_l'), r('thigh_r')), up))
        self.up, self.fwd = up, unit(cross(up, left))
        self.right = unit(cross(up, self.fwd))
        spine = [s for s in ('spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05') if s in self.names]
        self.bone = dict((p, p) for p in PARTS)
        self.bone['chest'] = spine[-1]
        self.need = set(self.bone.values())
        for s in 'lr':
            self.need |= {'clavicle_' + s, 'ball_' + s, 'weapon_' + s}
            for f in FINGERS:
                for n in (1, 2, 3):
                    self.need.add('%s_0%d_%s' % (f, n, s))
        self.need.add('root')
        self.need &= self.names
        for b in self.need:
            self.look(pose, b)
        self.leg = size(sub(r('calf_l'), r('thigh_l'))) + size(sub(r('foot_l'), r('calf_l')))
        self.second = {}
        for s in 'lr':
            self.second['upperarm_' + s] = unit(flat(self.fwd, unit(sub(r('lowerarm_' + s), r('upperarm_' + s)))))
            self.second['thigh_' + s] = unit(flat(mul(self.fwd, -1.0), unit(sub(r('calf_' + s), r('thigh_' + s)))))
            self.second['foot_' + s] = unit(flat(sub(r('ball_' + s), r('foot_' + s)), up), self.fwd)
        self.hand = {}
        for s in 'lr':
            k = unit(sub(mul(add(r('index_01_' + s), r('pinky_01_' + s)), 0.5), r('hand_' + s)))
            i = unit(flat(sub(r('index_01_' + s), r('pinky_01_' + s)), k))
            self.hand[s] = (k, i, cross(k, i) if s == 'r' else cross(i, k))
        self.palm = dict((s, size(sub(mul(add(r('index_01_' + s), r('pinky_01_' + s)), 0.5), r('hand_' + s)))) for s in 'lr')
        self.tip = {}
        for s in 'lr':
            for f in FINGERS:
                a, b, c = ['%s_0%d_%s' % (f, n, s) for n in (1, 2, 3)]
                if c not in self.need:
                    continue
                way = unit(sub(r(c), r(b)))
                mine = turn(back(self.ref[b][1]), way)
                self.tip[(s, f)] = (turn(back(self.ref[a][1]), unit(sub(r(b), r(a)))), mine, mine)

    def look(self, pose, b):
        self.ref[b] = place(LIB.get_ref_bone_pose(pose, b, WORLD))

    def r(self, b): return self.ref[b][0]

    def out(self, v, yaw=0.0):
        x, y, z = dot(v, self.fwd), dot(v, self.right), dot(v, self.up)
        if yaw:          # (as seen by somebody turned this far to the right)
            c, s = math.cos(yaw), math.sin(yaw)
            x, y = x * c + y * s, y * c - x * s
        return (x, y, z)

    def frame(self, pose):
        now = dict((b, place(LIB.get_bone_pose(pose, b, WORLD))) for b in self.need)
        at = lambda b: now[b][0]
        since = lambda b: times(now[b][1], back(self.ref[b][1]))
        ways = {}
        for p in ('pelvis', 'chest', 'head'):
            q = since(self.bone[p])
            ways[p] = (turn(q, self.fwd), turn(q, self.up))
        for s in 'lr':
            for top, mid, end in (('upperarm_', 'lowerarm_', 'hand_'), ('thigh_', 'calf_', 'foot_')):
                a, b, c = top + s, mid + s, end + s
                first, low = unit(sub(at(b), at(a))), unit(sub(at(c), at(b)))
                bend = flat(low, first)
                carried = unit(flat(turn(since(a), self.second[a]), first))
                much = min(1.0, max(0.0, (size(bend) - 0.12) / 0.3))          # (the way the joint bends; nearly straight: as the bone itself is turned)
                ways[a] = (first, unit(add(mul(unit(bend), much), mul(carried, 1.0 - much)), carried))
                ways[b] = (low, (0.0, 0.0, 0.0))
            k = unit(sub(mul(add(at('index_01_' + s), at('pinky_01_' + s)), 0.5), at('hand_' + s)))
            ways['hand_' + s] = (k, unit(flat(sub(at('index_01_' + s), at('pinky_01_' + s)), k)))
            q = since('foot_' + s)
            ways['foot_' + s] = (turn(q, self.second['foot_' + s]), turn(q, self.up))
        low = min(dot(sub(at(b), self.r(b)), self.up) for b in ('foot_l', 'foot_r', 'ball_l', 'ball_r') if b in now)
        # the shoulders: how far each collar bone points from where it does at rest, in the chest's own frame
        chest = since(self.bone['chest'])
        collar = []
        for s in 'lr':
            if 'clavicle_' + s in now:
                w = turn(back(chest), unit(sub(at('upperarm_' + s), at('clavicle_' + s))))
                collar += list(self.out(sub(w, unit(sub(self.r('upperarm_' + s), self.r('clavicle_' + s))))))
            else:
                collar += [0.0, 0.0, 0.0]
        f = turn(since('root'), self.fwd) if 'root' in now else self.fwd
        return {'now': now, 'ways': ways, 'lift': low / self.leg, 'collar': collar, 'root': at('root') if 'root' in now else (0.0, 0.0, 0.0),
                'yaw': math.atan2(dot(f, self.right), dot(f, self.fwd))}

    def axes(self, fr, s):
        """a hand's own directions now: its knuckles' way, its index finger's side, its palm's side"""
        k, i = fr['ways']['hand_' + s]
        return k, i, (cross(k, i) if s == 'r' else cross(i, k))

    def fingers(self, fr, s):
        ax = self.axes(fr, s)
        out = []
        for f in FINGERS:
            if (s, f) not in self.tip:
                return None
            for n, mine in enumerate(self.tip[(s, f)]):
                b = '%s_0%d_%s' % (f, n + 1, s)
                w = turn(fr['now'][b][1], mine)
                out += [dot(w, ax[0]), dot(w, ax[1]), dot(w, ax[2])]
        return out

    def gun(self, fr):
        """how the gun lies in the right hand while it is aimed (its barrel then points straight ahead, its top up), and where: in the hand's directions"""
        ax = self.axes(fr, 'r')
        o = sub(fr['now']['weapon_r'][0], fr['now']['hand_r'][0]) if 'weapon_r' in fr['now'] else (0.0, 0.0, 0.0)
        return [dot(self.fwd, a) for a in ax] + [dot(self.up, a) for a in ax] + [dot(o, a) / self.palm['r'] for a in ax]

    def left(self, fr):
        """where the left palm is on the gun in the right hand (the gun's own frame: x along the barrel, y right, z up), its knuckles' way and its
        index finger's side: None if there is no gun"""
        if 'weapon_r' not in fr['now']:
            return None
        o, q = fr['now']['weapon_r']
        x, z = unit(turn(q, (1.0, 0.0, 0.0))), unit(turn(q, (0.0, 0.0, 1.0)))
        y = cross(z, x)
        k, i, n = self.axes(fr, 'l')
        at = add(fr['now']['hand_l'][0], mul(k, self.palm['l'] * 0.55))
        gun = lambda v: [dot(v, x), dot(v, y), dot(v, z)]
        return gun(sub(at, o)) + gun(k) + gun(i)


def options():
    o = unreal.AnimPoseEvaluationOptions()
    for k, v in (('evaluation_type', unreal.AnimDataEvalType.RAW), ('should_retarget', False), ('extract_root_motion', False), ('incorporate_root_motion_into_pose', True)):
        try:
            o.set_editor_property(k, v)
        except Exception as why:
            unreal.log_warning('Sunset City moves: %s: %s' % (k, why))
    return o


def load(path):
    whole = path if path.startswith('/') else HOME + path
    a = unreal.EditorAssetLibrary.load_asset(whole + '.' + path.split('/')[-1]) if unreal.EditorAssetLibrary.does_asset_exist(whole) else None
    return a if isinstance(a, unreal.AnimSequence) else None


def length(seq):
    try:
        return float(seq.get_play_length())
    except Exception:
        return float(unreal.AnimationLibrary.get_sequence_length(seq))


def numbers(v): return ' '.join(('%.3f' % x) if abs(x) >= 0.0005 else '0' for x in v)


def rounds(frames, body, way):
    """how many times round the legs go in a loop, and the frame its first round starts at: as the right foot is furthest ahead, about to come down"""
    n = len(frames) - 1
    ahead = [dot(sub(f['now']['foot_r'][0], f['now']['pelvis'][0]), way) for f in frames[:n]]
    soft = [sum(ahead[(i + d) % n] for d in (-2, -1, 0, 1, 2)) / 5.0 for i in range(n)]
    top, low = max(soft), min(soft)
    tops, up = [], None
    first = soft.index(low)          # (from its lowest: every crest after it is whole)
    for j in range(n + 1):
        i = (first + j) % n
        if up is None and soft[i] > low + 0.72 * (top - low):
            up = i
        if up is not None and soft[i] > soft[up]:
            up = i
        if up is not None and soft[i] < low + 0.35 * (top - low):
            tops.append(up)
            up = None
    return (max(1, len(tops)), min(tops) if tops else 0)


def write(folder, name, mode, frames, body, more, fps, notes):
    lines = ['# made from Epic\'s own animations by lyra_moves.py: kept in this project only', 'move ' + name, 'mode ' + mode, 'fps %g' % fps]
    for k, v in more.items():
        lines.append('%s %s' % (k, v))
    lines += notes
    lines += ['frames %d' % len(frames), 'parts ' + ' '.join(PARTS)]
    for fr in frames:
        v = [fr['lift']]
        for p in PARTS:
            for w in fr['ways'][p]:
                v += list(body.out(w, fr.get('turned', 0.0)))
        lines.append('f ' + numbers(v))
        lines.append('c ' + numbers(fr['collar']))
        if fr.get('hands'):
            lines.append('h ' + ' '.join(('%.2f' % x) if abs(x) >= 0.005 else '0' for x in fr['hands']))
        if fr.get('left'):
            lines.append('l ' + numbers(fr['left']))
    with open(os.path.join(folder, name + '.txt'), 'w', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')


def body_of(pose, known):
    """each skeleton's own body, made once"""
    key = tuple('%.2f' % x for b in ('pelvis', 'head', 'hand_l', 'foot_r') for x in place(LIB.get_ref_bone_pose(pose, b, WORLD))[0])
    if key not in known:
        known[key] = Body(pose)
    return known[key]


def make(folder):
    opt = options()
    bodies = {}
    done, missing = [], []
    for name, mode, sources, more in WANTS:
        seqs = [load(s) for s in sources]
        if None in seqs:
            missing.append(name + ' (' + ', '.join(s.split('/')[-1] for s, q in zip(sources, seqs) if q is None) + ')')
            continue
        frames, notes = [], []
        more = dict(more)
        cut, off, way, rate, own = more.pop('cut', None), more.pop('off', 0), more.pop('way', 0), float(more.pop('fps', FPS)), more.pop('own', 0)
        if mode == 'hold':
            poses = [LIB.get_anim_pose_at_time(q, 0.0, opt) for q in seqs]
            fps = FPS
        else:
            whole = length(seqs[0]) - 1e-4
            start, end = (max(0.0, cut[0]), min(whole, cut[1])) if cut else (0.0, whole)
            n = max(2, int(round((end - start) * rate)) + 1)
            poses = [LIB.get_anim_pose_at_time(seqs[0], start + (end - start) * i / (n - 1), opt) for i in range(n)]
            fps = (n - 1) / max(1e-3, end - start)
        body = body_of(poses[0], bodies)
        frames = [body.frame(p) for p in poses]
        if off:
            for fr in frames:
                fr['lift'] -= dot(fr['root'], body.up) / body.leg
        if way == 1:          # (where the hips go, for the person to go there)
            o = frames[0]['now']['pelvis'][0]
            more['path'] = ' '.join('%.3f %.3f' % (dot(d, body.fwd) / body.leg, dot(d, body.right) / body.leg) for d in (sub(fr['now']['pelvis'][0], o) for fr in frames))
        elif way == 2:          # (how far they have come, straight on)
            more['travel'] = ' '.join('%.3f' % (dot(sub(fr['root'], frames[0]['root']), body.fwd) / body.leg) for fr in frames)
        gone = sub(frames[-1]['root'], frames[0]['root'])
        if own:
            # where they have got to and how far they have turned, as they stood at the first frame; the body and the hips as they stand at each
            first, at, hips, turned = frames[0], [], [], 0.0
            rest = sub(body.r('pelvis'), body.r('root')) if 'root' in body.ref else (0.0, 0.0, 0.0)
            rest = body.out(rest)
            for i, fr in enumerate(frames):
                if i:          # (never more than half a turn from one frame to the next)
                    turned += (fr['yaw'] - frames[i - 1]['yaw'] + math.pi) % (2.0 * math.pi) - math.pi
                fr['turned'] = fr['yaw']
                fr['lift'] -= dot(fr['root'], body.up) / body.leg
                x, y = body.out(sub(fr['root'], first['root']), first['yaw'])[:2]
                at.append('%.4f %.4f %.4f' % (x / body.leg, y / body.leg, turned))
                h = body.out(sub(fr['now']['pelvis'][0], fr['root']), fr['yaw'])
                hips.append('%.4f %.4f' % ((h[0] - rest[0]) / body.leg, (h[1] - rest[1]) / body.leg))
            more['root'] = ' '.join(at)
            more['hips'] = ' '.join(hips)
            more['stride'] = '%.4f' % (size(flat(gone, body.up)) / body.leg)
        elif more.get('loop'):
            over = flat(gone, body.up)
            more['stride'] = '%.4f' % (size(over) / body.leg)
            if size(over) > 20.0:          # (it goes somewhere: begun as the right foot comes down, as every walk and run of the game is)
                n, first = rounds(frames, body, unit(over))
                more['rounds'] = str(n)
                frames = frames[first:-1] + frames[:first + 1]
        elif mode in ('upper', 'full', 'added'):
            for fr in frames:
                l, r = body.fingers(fr, 'l'), body.fingers(fr, 'r')
                if l and r:
                    fr['hands'] = l + r
                if name.startswith(('Reload', 'Equip', 'Fire')):
                    fr['left'] = body.left(fr)
        for i, side in enumerate('rl'):
            fg = body.fingers(frames[0], side)
            if fg:
                notes.append('fingers_%s %s' % (side, numbers(fg)))
        if mode == 'hold':
            notes.append('gun ' + numbers(body.gun(frames[0])))
        write(folder, name, mode, frames, body, more, fps, notes)
        done.append(name)
        if mode == 'hold':
            ax = [unit(turn(frames[0]['now']['weapon_r'][1], v)) for v in ((1, 0, 0), (0, 1, 0), (0, 0, 1))] if 'weapon_r' in frames[0]['now'] else []
            unreal.log('Sunset City moves: %s: the weapon bone\'s axes %s' % (name, ' | '.join(numbers(body.out(a)) for a in ax)))
    unreal.log('Sunset City moves: %d made in %s' % (len(done), folder))
    if missing:
        unreal.log_warning('Sunset City moves: left out, not there: ' + '; '.join(missing))
    return len(done)


def rig(path, animation):
    """(for trying things out away from the game) a skeleton's bones: name, parent, and its place in its parent's space"""
    a = unreal.EditorAssetLibrary.load_asset(animation)
    pose = LIB.get_anim_pose_at_time(a, 0.0, options())
    names = [str(n) for n in LIB.get_bone_names(pose)]
    with open(path, 'w', newline='\n') as f:
        for n in names:
            up = [str(x) for x in unreal.AnimationLibrary.find_bone_path_to_root(a, n)]
            p, q = place(LIB.get_ref_bone_pose(pose, n, unreal.AnimPoseSpaces.LOCAL))
            f.write('%s %s %s\n' % (n, up[1] if len(up) > 1 else '-', ' '.join('%.5f' % x for x in p + q)))
    unreal.log('Sunset City moves: %d bones of %s in %s' % (len(names), animation, path))


def hands(path, animations):
    """(for trying things out away from the game) how the fingers lie in some animations"""
    with open(path, 'w', newline='\n') as f:
        for a in animations:
            seq = unreal.EditorAssetLibrary.load_asset(a)
            if not isinstance(seq, unreal.AnimSequence):
                f.write('# not there: %s\n' % a)
                continue
            pose = LIB.get_anim_pose_at_time(seq, 0.0, options())
            body = Body(pose)
            fr = body.frame(pose)
            for side in 'rl':
                fg = body.fingers(fr, side)
                f.write('%s fingers_%s %s\n' % (a.split('/')[-1], side, numbers(fg) if fg else '-'))


def guns(path, animations):
    """(for trying things out away from the game) how the parts of a gun move in its own animations: each bone's way from where it is at rest, in
    centimetres in the gun's own space, frame by frame"""
    with open(path, 'w', newline='\n') as f:
        for a in animations:
            seq = unreal.EditorAssetLibrary.load_asset(a)
            if not isinstance(seq, unreal.AnimSequence):
                f.write('# not there: %s\n' % a)
                continue
            n = max(2, int(round(length(seq) * FPS)) + 1)
            poses = [LIB.get_anim_pose_at_time(seq, min(length(seq) - 1e-4, i / FPS), options()) for i in range(n)]
            f.write('%s %.3f s\n' % (a.split('/')[-1], length(seq)))
            for b in LIB.get_bone_names(poses[0]):
                rest = place(LIB.get_ref_bone_pose(poses[0], b, WORLD))
                off = [sub(place(LIB.get_bone_pose(p, b, WORLD))[0], rest[0]) for p in poses]
                f.write('  %s at %s: %s\n' % (b, ' '.join('%.1f' % x for x in rest[0]), ' '.join('%d:%s' % (i, ','.join('%.1f' % x for x in o)) for i, o in enumerate(off) if size(o) > 0.15)))


def fetch(source, project):
    """Copies what is wanted and is not there yet: how many of them, how many bytes, and which the sample does not have."""
    here = [p[len('/Game/'):] + '.uasset' for w in WANTS for p in [q if q.startswith('/') else HOME + q for q in w[2]]]
    copied, size_, missing = 0, 0, []
    for f in sorted(set(here)):
        a, b = os.path.join(source, *f.split('/')), os.path.join(project, *f.split('/'))
        if os.path.exists(b):
            continue
        if not os.path.exists(a):
            missing.append(f)
            continue
        os.makedirs(os.path.dirname(b), exist_ok=True)
        shutil.copyfile(a, b + '.part')
        os.replace(b + '.part', b)
        copied, size_ = copied + 1, size_ + os.path.getsize(b)
    print('%d copied (%.1f MB), %d there already, %d not in it' % (copied, size_ / 1e6, len(set(here)) - copied - len(missing), len(missing)))
    for f in missing[:12]:
        print('  not in it: ' + f)


def main():
    given = dict((k, v) for k, v in re.findall(r'-sunset_(\w+)="?([^"]+)"?', unreal.SystemLibrary.get_command_line()))
    folder = given.get('out') or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'SunsetCity', 'Moves')
    os.makedirs(folder, exist_ok=True)
    if given.get('rig'):
        where, animation = given['rig'].split('|', 1)
        rig(where, animation)
    if given.get('hands'):
        where = given['hands'].split('|')
        hands(where[0], where[1:])
    if given.get('guns'):
        where = given['guns'].split('|')
        guns(where[0], where[1:])
    n = make(folder)
    with open(os.path.join(folder, 'made.txt'), 'w', newline='\n') as f:
        f.write('version %d\nmoves %d\n' % (VERSION, n))


if unreal:
    main()
elif sys.argv[1:2] == ['--fetch'] and len(sys.argv) == 4:
    fetch(sys.argv[2], sys.argv[3])
else:
    print('\n'.join(sorted(set(p if p.startswith('/') else HOME + p for w in WANTS for p in w[2]))))
