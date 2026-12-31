#!/usr/bin/env python3
"""Turns an animation clip (a .glb: a rigged figure with one animation, as Higgsfield's rigging gives with a clip of its library; or a .bvh: a motion
capture recording, as Carnegie Mellon's, its first frame a T-pose facing us) into a Sunset City move file (Plugins/SunsetCityGame/Moves/<Name>.txt),
the same kind video_to_move.py makes from a video and make_moves.py from key poses.

    python3 -I unreal/tools/clip_to_move.py CLIP.glb                                     what is in it: its bones and how long it is
    python3 -I unreal/tools/clip_to_move.py CLIP.glb Punch_Hook --from 0.3 --to 1.2      that part of it, as a move
        --mode full|upper|torso   the whole body; the hips up, over the legs as they go; the spine and head only
        --aim 0.8                 how far it turns to where the camera looks (0..1)
        --turn 20                 degrees to the right to turn it first (a clip that does not face straight ahead)
        --ahead 4.6               turned so that at this time of the clip the figure faces straight ahead (its hips and chest)
        --toward hand_r 35.36     turned so that at this time that hand or foot is straight ahead (someone who stands sideways on and hits)
        --speed 1.2               that many times as fast
        --loop                    it goes round (a run): the last frame leads into the first, it starts as the right foot comes down (so that
                                  a walk, a run and a sprint can be mixed), and the stride is worked out
        --even                    with --loop: the ground goes by at one speed all the way round (a careful walk, that speeds up and slows down
                                  with each step, slides otherwise: the game moves the body evenly)
        --air                     the feet leave the floor (a jump): keep how high
        --hop 0.5 1.1             the game itself takes the body up between these times of the clip (a real jump): the clip's own rise is taken
                                  out, and only how high the feet are drawn up is kept
        --travel                  the game moves the body along as the clip did (a roll): keep how far forward it has gone at each frame
        --path                    ... and every way it did (a fall, getting up, a step with a punch); all of the body is kept off the floor, not only
                                  the feet, so it can lie, kneel and lean on its hands
        --mat 2.9 3.4             (--path) they came down on a thick mat: from the floor at the first time of the clip to the mat at the second
        --close 8                 the last frames ease into the first, over that many: something that went on and on goes round (with --loop, --path)
        --blows 0.2 0.6           when each blow lands, in seconds of the move (else the game works it out from how far the fist or foot reaches)
        --blend 4                 the first and last frames ease in from and out to a standing pose, over that many frames
        --note "..."              a few words for the file's first line

NAME says what the move is for, by the part before "_" (see unreal/README.md, Moves). Only which way each part of the body points is kept (no
positions, no sizes, nothing of the figure), so a move fits any body: SunsetCityMoves.h turns each bone of the character's own skeleton to point
the same way. x is forward, y right, z up. The figure must have been rigged standing upright and facing forward, its arms down or out at its
sides, thumbs forward. Plain Python, nothing to install.
"""
import argparse
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, '..', 'Plugins', 'SunsetCityGame', 'Moves'))
FPS = 30
PARTS = ['pelvis', 'chest', 'head', 'upperarm_l', 'lowerarm_l', 'hand_l', 'upperarm_r', 'lowerarm_r', 'hand_r',
         'thigh_l', 'calf_l', 'foot_l', 'thigh_r', 'calf_r', 'foot_r']
# the bones needed, by the names rigs give them (without a "mixamorig:" in front; letters' case does not matter)
BONES = {'hips': ['hips', 'pelvis'], 'chest': ['spine', 'spine2', 'spine_03', 'chest', 'upperchest'], 'head': ['head']}
for _s, _side in (('l', 'left'), ('r', 'right')):
    BONES.update({'arm_' + _s: [_side + 'arm', 'upperarm_' + _s], 'fore_' + _s: [_side + 'forearm', 'lowerarm_' + _s],
                  'hand_' + _s: [_side + 'hand', 'hand_' + _s], 'thigh_' + _s: [_side + 'upleg', 'thigh_' + _s],
                  'calf_' + _s: [_side + 'leg', 'calf_' + _s], 'foot_' + _s: [_side + 'foot', 'foot_' + _s],
                  'toe_' + _s: [_side + 'toebase', 'ball_' + _s]})

# ------------------------------------------------------------------------------------------------------------------------ arithmetic
# A turn is a quaternion (x, y, z, w); a place is three numbers.


def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def length(a): return math.sqrt(dot(a, a))
def flat(a, axis): return sub(a, mul(axis, dot(a, axis)))


def unit(a, otherwise=(1.0, 0.0, 0.0)):
    n = length(a)
    return mul(a, 1.0 / n) if n > 1e-9 else otherwise


def qmul(a, b):
    return (a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
            a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2])


def qinv(q): return (-q[0], -q[1], -q[2], q[3])


def qturn(q, v):
    u = q[:3]
    t = mul(cross(u, v), 2.0)
    return add(add(v, mul(t, q[3])), cross(u, t))


def qunit(q):
    n = math.sqrt(sum(x * x for x in q))
    return tuple(x / n for x in q) if n > 1e-12 else (0.0, 0.0, 0.0, 1.0)


def slerp(a, b, t):
    d = sum(x * y for x, y in zip(a, b))
    if d < 0:
        b, d = tuple(-x for x in b), -d
    if d > 0.9995:
        return qunit(tuple(x + (y - x) * t for x, y in zip(a, b)))
    w = math.acos(min(1.0, d))
    s = math.sin(w)
    p, q = math.sin((1 - t) * w) / s, math.sin(t * w) / s
    return tuple(x * p + y * q for x, y in zip(a, b))


def of_matrix(m):
    """the turn and the place in a glTF matrix (its 16 numbers by columns), its size taken out"""
    c = [unit((m[4 * i], m[4 * i + 1], m[4 * i + 2])) for i in range(3)]
    r = [[c[j][i] for j in range(3)] for i in range(3)]
    t = r[0][0] + r[1][1] + r[2][2]
    if t > 0:
        s = math.sqrt(t + 1.0) * 2
        q = ((r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s, s / 4)
    elif r[0][0] > r[1][1] and r[0][0] > r[2][2]:
        s = math.sqrt(1.0 + r[0][0] - r[1][1] - r[2][2]) * 2
        q = (s / 4, (r[0][1] + r[1][0]) / s, (r[0][2] + r[2][0]) / s, (r[2][1] - r[1][2]) / s)
    elif r[1][1] > r[2][2]:
        s = math.sqrt(1.0 + r[1][1] - r[0][0] - r[2][2]) * 2
        q = ((r[0][1] + r[1][0]) / s, s / 4, (r[1][2] + r[2][1]) / s, (r[0][2] - r[2][0]) / s)
    else:
        s = math.sqrt(1.0 + r[2][2] - r[0][0] - r[1][1]) * 2
        q = ((r[0][2] + r[2][0]) / s, (r[1][2] + r[2][1]) / s, s / 4, (r[1][0] - r[0][1]) / s)
    return qunit(q), (m[12], m[13], m[14]), length((m[0], m[1], m[2]))


# ------------------------------------------------------------------------------------------------------------------------ the clip

class Clip:
    def __init__(self, path):
        with open(path, 'rb') as f:
            b = f.read()
        if b[:4] != b'glTF':
            raise SystemExit(path + ' is not a .glb')
        n = struct.unpack('<I', b[12:16])[0]
        self.g = json.loads(b[20:20 + n])
        self.bin = b[28 + n:]
        self.nodes = self.g['nodes']
        self.parent = {c: i for i, x in enumerate(self.nodes) for c in x.get('children', [])}
        if not self.g.get('animations'):
            raise SystemExit(path + ' has no animation in it')
        anim = max(self.g['animations'], key=lambda a: len(a['channels']))
        self.name = anim.get('name', '')
        self.tracks, self.start, self.end = {}, 1e9, 0.0
        for c in anim['channels']:
            s = anim['samplers'][c['sampler']]
            if 'node' not in c['target'] or c['target']['path'] not in ('rotation', 'translation'):
                continue
            t, v = [x[0] for x in self.read(s['input'])], self.read(s['output'])
            if s.get('interpolation') == 'CUBICSPLINE':
                v = v[1::3]
            self.tracks[(c['target']['node'], c['target']['path'])] = (t, v)
            self.start, self.end = min(self.start, t[0]), max(self.end, t[-1])
        by = {}
        for i, x in enumerate(self.nodes):
            by.setdefault(x.get('name', '').lower().split(':')[-1].replace('mixamorig', ''), i)
        self.bone = {}
        for k, names in BONES.items():
            got = [by[m] for m in names if m in by]
            if not got:
                raise SystemExit('no %s bone in %s (it has: %s)' % (k, path, ', '.join(sorted(by))))
            self.bone[k] = got[0]
        # how the figure stood when it was rigged (not the nodes' own place: that can be a frame of the clip)
        skin = self.g['skins'][0]
        self.rest = {}
        for j, m in zip(skin['joints'], self.read(skin['inverseBindMatrices'])):
            q, p, size = of_matrix(m)
            self.rest[j] = (qinv(q), mul(qturn(qinv(q), p), -1.0 / (size * size) if size else -1.0))
        # (a rig may be in centimetres under a node a hundredth of the size: only shares of the leg are used, so the unit does not matter)
        r = {k: self.rest[i][1] for k, i in self.bone.items()}
        self.leg = sum(length(sub(r['calf_' + s], r['thigh_' + s])) + length(sub(r['foot_' + s], r['calf_' + s])) for s in 'lr') / 2
        self.unit = None

    def read(self, i):
        a = self.g['accessors'][i]
        v = self.g['bufferViews'][a['bufferView']]
        n = {'SCALAR': 1, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
        if a['componentType'] != 5126:
            raise SystemExit('an animation of whole numbers: not handled')
        at, step = v.get('byteOffset', 0) + a.get('byteOffset', 0), v.get('byteStride', 4 * n)
        return [struct.unpack_from('<%df' % n, self.bin, at + step * k) for k in range(a['count'])]

    def track(self, node, path, t, otherwise):
        tv = self.tracks.get((node, path))
        if not tv:
            return tuple(self.nodes[node].get(path, otherwise))
        ts, vs = tv
        if t <= ts[0]:
            return vs[0]
        for k in range(1, len(ts)):
            if t <= ts[k]:
                s = (t - ts[k - 1]) / max(1e-9, ts[k] - ts[k - 1])
                return slerp(vs[k - 1], vs[k], s) if path == 'rotation' else add(vs[k - 1], mul(sub(vs[k], vs[k - 1]), s))
        return vs[-1]

    def pose(self, t):
        """every bone's turn and place at a time"""
        done = {}

        def world(i):
            if i in done:
                return done[i]
            q, p = qunit(self.track(i, 'rotation', t, (0.0, 0.0, 0.0, 1.0))), self.track(i, 'translation', t, (0.0, 0.0, 0.0))
            size = self.nodes[i].get('scale', (1.0, 1.0, 1.0))[0] if self.nodes[i].get('name', '').lower() == 'armature' else 1.0
            if i in self.parent:
                pq, pp, ps = world(self.parent[i])
                q, p, size = qunit(qmul(pq, q)), add(pp, mul(qturn(pq, p), ps)), ps * size
            done[i] = (q, p, size)
            return done[i]
        return {k: world(i)[:2] for k, i in self.bone.items()}


class Recording:
    """A motion capture recording (.bvh): a skeleton, then where it is and how each joint is turned at every moment."""
    NAMES = {'hips': 'Hips', 'chest': 'Spine1', 'head': 'Head'}
    for _s, _side in (('l', 'Left'), ('r', 'Right')):
        NAMES.update({'arm_' + _s: _side + 'Arm', 'fore_' + _s: _side + 'ForeArm', 'hand_' + _s: _side + 'Hand', 'thigh_' + _s: _side + 'UpLeg',
                      'calf_' + _s: _side + 'Leg', 'foot_' + _s: _side + 'Foot', 'toe_' + _s: _side + 'ToeBase'})

    def __init__(self, path):
        with open(path) as f:
            lines = f.read().split('\n')
        self.name = os.path.splitext(os.path.basename(path))[0]
        self.names, self.parent, self.offset, self.turns = [], [], [], []
        stack, k, last, order = [], 0, -1, 0
        while not lines[k].startswith('MOTION'):
            w = lines[k].split()
            if w and w[0] in ('ROOT', 'JOINT'):
                self.names.append(w[1])
                self.parent.append(stack[-1] if stack else -1)
                self.offset.append((0.0, 0.0, 0.0))
                self.turns.append((0, []))
                last = len(self.names) - 1
            elif w and w[0] == 'End':
                last = -1
            elif w and w[0] == '{':
                stack.append(last)
            elif w and w[0] == '}':
                stack.pop()
            elif w and w[0] == 'OFFSET' and stack[-1] >= 0:
                self.offset[stack[-1]] = tuple(float(x) for x in w[1:4])
            elif w and w[0] == 'CHANNELS':
                self.turns[stack[-1]] = (order, w[2:])
                order += int(w[1])
            k += 1
        n, self.step = int(lines[k + 1].split(':')[1]), float(lines[k + 2].split(':')[1])
        self.rows = [[float(x) for x in l.split()] for l in lines[k + 3:k + 3 + n] if l.strip()]
        self.start, self.end = self.step, self.step * (len(self.rows) - 1)
        self.bone = {b: self.names.index(x) for b, x in self.NAMES.items()}
        self.rest = dict(enumerate(self.stand(self.rows[0])))
        r = {b: self.rest[i][1] for b, i in self.bone.items()}
        self.leg = sum(length(sub(r['calf_' + s], r['thigh_' + s])) + length(sub(r['foot_' + s], r['calf_' + s])) for s in 'lr') / 2
        self.unit = None
        # (its first frame does not stand on the floor: where each foot is lowest in the whole recording, that is the floor under it)
        some = [self.stand(row) for row in self.rows[1::6]]
        for s in 'lr':
            foot, toe = self.bone['foot_' + s], self.bone['toe_' + s]
            over = sorted(min(w[foot][1][1] - self.rest[foot][1][1], w[toe][1][1] - self.rest[toe][1][1]) for w in some)
            for i in (foot, toe):
                q, at = self.rest[i]
                self.rest[i] = (q, add(at, (0.0, over[len(over) // 40], 0.0)))

    def stand(self, row):
        """every joint's turn and place in one row of the recording"""
        out = []
        for i in range(len(self.names)):
            at, what = self.turns[i]
            q, p, moved = (0.0, 0.0, 0.0, 1.0), self.offset[i], [0.0, 0.0, 0.0]
            for j, name in enumerate(what):
                axis = 'XYZ'.index(name[0])
                if name.endswith('position'):
                    moved[axis] = row[at + j]
                    continue
                half, a = math.radians(row[at + j]) / 2, [0.0, 0.0, 0.0]
                a[axis] = math.sin(half)
                q = qmul(q, (a[0], a[1], a[2], math.cos(half)))
            p = add(p, tuple(moved))
            if self.parent[i] >= 0:
                pq, pp = out[self.parent[i]]
                q, p = qunit(qmul(pq, q)), add(pp, qturn(pq, p))
            out.append((q, p))
        return out

    def pose(self, t):
        """every bone's turn and place at a time (the mean of a few rows round it: a recording trembles a little)"""
        at = min(len(self.rows) - 1.0, max(1.0, t / self.step))
        some = [min(len(self.rows) - 1, max(1, int(round(at)) + j)) for j in (-2, -1, 0, 1, 2)]
        poses = [self.stand(self.rows[k]) for k in some]
        out = {}
        for b, i in self.bone.items():
            turns = [p[i][0] for p in poses]
            turns = [q if sum(x * y for x, y in zip(q, turns[2])) >= 0 else tuple(-x for x in q) for q in turns]
            out[b] = (qunit(tuple(sum(q[j] for q in turns) for j in range(4))), mul(tuple(sum(p[i][1][j] for p in poses) for j in range(3)), 0.2))
        return out


def ours(v):
    """glTF's (x to the figure's left, y up, z the way it faces) to a move's (x forward, y right, z up)"""
    return (v[2], -v[0], v[1])


def measure(clip, t):
    """which way each part points at a time (each part's two directions, glTF's axes), and where the joints are"""
    now = clip.pose(t)
    rest = {k: clip.rest[i] for k, i in clip.bone.items()}
    at = {k: v[1] for k, v in now.items()}
    was = {k: v[1] for k, v in rest.items()}

    def turned(bone, v):
        return qturn(qmul(now[bone][0], qinv(rest[bone][0])), v)
    fwd, up, out = (0.0, 0.0, 1.0), (0.0, 1.0, 0.0), {}
    out['pelvis'] = (turned('hips', fwd), turned('hips', up))
    out['chest'] = (turned('chest', fwd), turned('chest', up))
    out['head'] = (turned('head', fwd), turned('head', up))
    for s in 'lr':
        upper, fore = unit(sub(at['fore_' + s], at['arm_' + s])), unit(sub(at['hand_' + s], at['fore_' + s]))
        bend = flat(fore, upper)
        # (an arm nearly straight has no bend to go by: the way its forearm was bent when rigged, turned with it)
        spare = unit(flat(turned('arm_' + s, fwd), upper))
        share = min(1.0, length(bend) / 0.25)
        out['upperarm_' + s] = (upper, unit(add(mul(unit(bend, spare), share), mul(spare, 1.0 - share)), spare))
        out['lowerarm_' + s] = (fore, None)
        hand = unit(sub(was['hand_' + s], was['fore_' + s]))
        out['hand_' + s] = (turned('hand_' + s, hand), turned('hand_' + s, unit(flat(fwd, hand))))
        thigh, calf = unit(sub(at['calf_' + s], at['thigh_' + s])), unit(sub(at['foot_' + s], at['calf_' + s]))
        fold = flat(calf, thigh)
        spare = unit(flat(mul(turned('thigh_' + s, fwd), -1.0), thigh))
        share = min(1.0, length(fold) / 0.25)
        out['thigh_' + s] = (thigh, unit(add(mul(unit(fold, spare), share), mul(spare, 1.0 - share)), spare))
        out['calf_' + s] = (calf, None)
        toes = sub(was['toe_' + s], was['foot_' + s])
        toes = unit((toes[0], 0.0, toes[2]))
        out['foot_' + s] = (turned('foot_' + s, toes), turned('foot_' + s, up))
    # how far the ankles and the toes are off the floor, against how they were when the figure stood on it
    out['low'] = min(min(at['foot_' + s][1] * clip.unit - was['foot_' + s][1], at['toe_' + s][1] * clip.unit - was['toe_' + s][1]) for s in 'lr') / clip.leg
    out['at'] = {k: mul(v, clip.unit / clip.leg) for k, v in at.items()}
    # and the lowest of the whole body, each part as thick as it is (as SunsetCityMoves.h, LowestOf)
    p, hip, trunk, face, crown = out['at'], out['pelvis'][0], out['chest'][0], out['head'][0], out['head'][1]
    round_ = [(add(p['chest'], mul(trunk, 0.05)), 0.125), (add(add(p['head'], mul(crown, 0.10)), mul(face, 0.02)), 0.11)]
    for s in 'lr':
        round_ += [(sub(p['thigh_' + s], mul(hip, 0.02)), 0.115), (p['calf_' + s], 0.062), (p['arm_' + s], 0.07), (p['fore_' + s], 0.045), (p['hand_' + s], 0.035)]
    out['lowest'] = min([out['low']] + [v[1] - thick for v, thick in round_])
    return out


def even(clip, t0, t1, n):
    """n times from t0 to t1 between which the ground goes by equally far each, as the feet on it say; and how far it goes by in all."""
    fine = max(120, 8 * n)
    at = [measure(clip, t0 + (t1 - t0) * k / fine)['at'] for k in range(fine)]
    floor = {q: min(min(m['foot_' + q][1], m['toe_' + q][1]) for m in at) for q in 'lr'}
    rate = []
    for k in range(fine):
        now, after = at[k], at[(k + 1) % fine]
        gone, whole = 0.0, 1e-9
        for q in 'lr':
            up = min(now['foot_' + q][1], now['toe_' + q][1]) - floor[q]
            w = math.exp(-(up / 0.012) ** 2) + 1e-6          # (the foot that is on the floor says; both, while both are)
            gone += w * (sub(now['toe_' + q], now['hips'])[2] - sub(after['toe_' + q], after['hips'])[2])
            whole += w
        rate.append(gone / whole)
    middle = sorted(rate)[fine // 2]
    rate = [min(2.5 * middle, max(0.35 * middle, r)) for r in rate]
    span = max(1, fine // 40)
    rate = [sum(rate[(k + j) % fine] for j in range(-span, span + 1)) / (2 * span + 1) for k in range(fine)]
    total, times, gone, k = sum(rate), [], 0.0, 0
    for i in range(n):
        want = total * i / n
        while gone + rate[k] <= want:
            gone += rate[k]
            k += 1
        times.append(t0 + (t1 - t0) * (k + (want - gone) / rate[k]) / fine)
    return times, total


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('clip')
    ap.add_argument('name', nargs='?')
    ap.add_argument('--from', dest='start', type=float, default=0.0)
    ap.add_argument('--to', dest='end', type=float, default=0.0)
    ap.add_argument('--mode', choices=['full', 'upper', 'torso'], default='full')
    ap.add_argument('--aim', type=float)
    ap.add_argument('--turn', type=float, default=0.0)
    ap.add_argument('--ahead', type=float)
    ap.add_argument('--toward', nargs=2)
    ap.add_argument('--speed', type=float, default=1.0)
    ap.add_argument('--loop', action='store_true')
    ap.add_argument('--even', action='store_true')
    ap.add_argument('--air', action='store_true')
    ap.add_argument('--hop', type=float, nargs=2)
    ap.add_argument('--travel', action='store_true')
    ap.add_argument('--path', action='store_true')
    ap.add_argument('--mat', type=float, nargs=2)
    ap.add_argument('--close', type=int, default=0)
    ap.add_argument('--blows', type=float, nargs='+')
    ap.add_argument('--blend', type=int, default=0)
    ap.add_argument('--note', default='')
    ap.add_argument('--out', default=OUT)
    a = ap.parse_args()
    clip = Recording(a.clip) if a.clip.lower().endswith('.bvh') else Clip(a.clip)
    # the clip's own unit against the rig's: a bone's length is the same in both
    p = clip.pose(clip.start)
    now = sum(length(sub(p['calf_' + s][1], p['thigh_' + s][1])) + length(sub(p['foot_' + s][1], p['calf_' + s][1])) for s in 'lr') / 2
    clip.unit = clip.leg / now
    long = clip.end - clip.start
    if not a.name:
        print('%s: %s, %.2f s' % (a.clip, clip.name, long))
        n = max(2, int(long * 6) + 1)
        for k in range(n):
            t = clip.start + long * k / (n - 1)
            m = measure(clip, t)
            r, l = m['at']['hand_r'], m['at']['hand_l']
            f = ours(m['pelvis'][0])
            print('  %.2f s  hips face %4.0f  right hand %5.2f %5.2f %5.2f  left hand %5.2f %5.2f %5.2f  right foot up %.2f  left foot up %.2f  off the floor %.2f'
                  % (t - clip.start, math.degrees(math.atan2(f[1], f[0])), *ours(sub(r, m['at']['hips'])), *ours(sub(l, m['at']['hips'])),
                     m['at']['foot_r'][1], m['at']['foot_l'][1], m['low']))
        return 0
    t0, t1 = clip.start + a.start, clip.start + (a.end if a.end > 0 else long)
    n = max(1, int(round((t1 - t0) / a.speed * FPS)))
    if a.ahead is not None:
        m = measure(clip, clip.start + a.ahead)
        f = add(ours(m['pelvis'][0]), ours(m['chest'][0]))
        a.turn -= math.degrees(math.atan2(f[1], f[0]))
    if a.toward:
        m = measure(clip, clip.start + float(a.toward[1]))
        f = ours(sub(m['at'][a.toward[0]], mul(add(m['at']['thigh_l'], m['at']['thigh_r']), 0.5)))
        a.turn -= math.degrees(math.atan2(f[1], f[0]))
    times, paced = even(clip, t0, t1, n) if a.loop and a.even else ([t0 + (t1 - t0) * k / n for k in range(n if a.loop else n + 1)], 0.0)
    frames = [measure(clip, t) for t in times]
    stride = 1.0
    if a.loop and not a.path:
        # when each foot is on the floor: near its own lowest (a clip put on another body floats a little, or sinks, so its floor is not ours)
        down = {}
        for q in 'lr':
            low = [min(m['at']['foot_' + q][1], m['at']['toe_' + q][1]) for m in frames]
            down[q] = [v < min(low) + 0.06 for v in low]
        first = [k for k in range(n) if down['r'][k] and not down['r'][k - 1]]
        if first:
            frames = frames[first[0]:] + frames[:first[0]]
            down = {q: v[first[0]:] + v[:first[0]] for q, v in down.items()}
        # the stride: how far a foot goes back under the body, from frame to frame, while it is on the floor
        back = sorted(sub(frames[k]['at']['toe_' + q], frames[k]['at']['hips'])[2]
                      - sub(frames[(k + 1) % n]['at']['toe_' + q], frames[(k + 1) % n]['at']['hips'])[2]
                      for q in 'lr' for k in range(n) if down[q][k] and down[q][(k + 1) % n])
        if back:
            stride = paced or back[len(back) // 2] * n
        # off the floor only between one foot and the other: as far as the clip has it over a line from the one to the other
        held = [k for k in range(n) if down['l'][k] or down['r'][k]] or [0]
        raised = [m['low'] for m in frames]
        for k in range(n):
            if k in held:
                frames[k]['low'] = 0.0
                continue
            before, after = max([h for h in held if h < k] or [held[-1] - n]), min([h for h in held if h > k] or [held[0] + n])
            w = (k - before) / float(after - before)
            frames[k]['low'] = max(0.0, raised[k] - raised[before % n] * (1 - w) - raised[after % n] * w)
        frames.append(frames[0])
    c, s = math.cos(math.radians(a.turn)), math.sin(math.radians(a.turn))

    def put(v):
        x, y, z = ours(v)
        return (x * c - y * s, x * s + y * c, z)
    rows = [[(put(m[q][0]), put(m[q][1]) if m[q][1] else None) for q in PARTS] for m in frames]
    if a.close:
        # the last frames ease into what came just before the first (what went on for a while goes round)
        early = [measure(clip, max(clip.start, t0 - (a.close - k) * a.speed / FPS)) for k in range(a.close)]
        early = [[(put(m[q][0]), put(m[q][1]) if m[q][1] else None) for q in PARTS] for m in early]
        for k in range(a.close):
            w = (k + 1.0) / a.close
            w = w * w * (3 - 2 * w)
            row, to = rows[len(rows) - a.close + k], early[k] if k + 1 < a.close else rows[0]
            for q in range(len(PARTS)):
                one = unit(add(mul(row[q][0], 1 - w), mul(to[q][0], w)))
                row[q] = (one, unit(flat(add(mul(row[q][1], 1 - w), mul(to[q][1], w)), one)) if row[q][1] else None)
    floor = 0.0 if a.loop else sorted(m['low'] for m in frames)[len(frames) // 10]          # (a jump: the floor is where the feet are lowest, but for a frame or two)
    lifts = [m['low'] - floor if m['low'] - floor > (0.0 if a.loop else 0.04) and (a.air or a.loop) else 0.0 for m in frames]
    if a.path:
        # it touches the floor with something all the time, but when it is thrown or jumps
        off = [m['lowest'] for m in frames]
        if a.mat:
            at = [clip.start + t for t in a.mat]
            thick = sorted(o for o, t in zip(off, times) if t >= at[1])
            thick = thick[len(thick) // 4] if thick else 0.0
            off = [o - thick * min(1.0, max(0.0, (t - at[0]) / (at[1] - at[0]))) for o, t in zip(off, times)]
        lifts = [max(0.0, o - 0.05) for o in off]
    if a.hop:
        # the game itself takes the body up and down between these two times (the clip's own): the hips' rise over the line from the one to the
        # other is taken out, and what is left is how high the feet are drawn up
        hips = [m['at']['hips'][1] for m in frames]
        i0, i1 = [min(len(frames) - 1, max(0, int(round((clip.start + t - t0) / (t1 - t0) * n)))) for t in a.hop]
        for k in range(i0, i1 + 1):
            line = hips[i0] + (hips[i1] - hips[i0]) * (k - i0) / float(max(1, i1 - i0))
            lifts[k] = frames[k]['low'] - floor - (hips[k] - line)
    if a.blend:
        stand = [((1, 0, 0), (0, 0, 1)), ((1, 0, 0), (0, 0, 1)), ((1, 0, 0), (0, 0, 1))]
        for sign in (-1, 1):
            stand += [((0.05, 0.16 * sign, -0.98), (1, 0, 0)), ((0.25, 0.08 * sign, -0.96), None), ((0.2, 0.05 * sign, -0.98), (0.97, -0.1 * sign, 0.2))]
        for sign in (-1, 1):
            stand += [((0.03, 0.04 * sign, -1.0), (-1, 0, 0)), ((-0.05, 0.02 * sign, -1.0), None), ((0.99, 0.12 * sign, 0), (0, 0, 1))]
        for k in range(min(a.blend, len(rows) // 3)):
            w = (k + 1.0) / (a.blend + 1)
            w = w * w * (3 - 2 * w)
            for row in (rows[k], rows[-1 - k]):
                for q in range(len(PARTS)):
                    one = unit(add(mul(unit(stand[q][0]), 1 - w), mul(row[q][0], w)))
                    two = unit(flat(add(mul(unit(stand[q][1]), 1 - w), mul(row[q][1], w)), one)) if row[q][1] else None
                    row[q] = (one, two)
    lines = ['# Sunset City move %s%s. Made from %s by unreal/tools/clip_to_move.py: only which way each part of the'
             % (a.name, ': ' + a.note if a.note else '', 'a motion capture recording (Carnegie Mellon University, mocap.cs.cmu.edu)' if a.clip.lower().endswith('.bvh') else 'an animation clip'),
             '# body points (x forward, y right, z up, as the figure faced), nothing of the figure.',
             'move ' + a.name, 'fps %d' % FPS, 'mode ' + a.mode]
    if a.aim is not None:
        lines.append('aim %.2f' % a.aim)
    if a.loop:
        lines.append('loop 1')
        if not a.path:
            lines.append('stride %.4f' % stride)
    if a.blows:
        lines.append('blows ' + ' '.join('%.2f' % t for t in a.blows))
    if a.travel:
        gone = [put(m['at']['hips'])[0] for m in frames]
        lines.append('travel ' + ' '.join('%.3f' % (x - gone[0]) for x in gone))
    if a.path:
        middle = [put(mul(add(m['at']['thigh_l'], m['at']['thigh_r']), 0.5)) for m in frames]
        lines.append('path ' + ' '.join('%.3f %.3f' % (p[0] - middle[0][0], p[1] - middle[0][1]) for p in middle))
    lines.append('frames %d' % len(rows))
    lines.append('parts ' + ' '.join(PARTS))
    for up, row in zip(lifts, rows):
        nums = [up]
        for one, two in row:
            nums += list(one) + (list(two) if two else [0.0, 0.0, 0.0])
        lines.append('f ' + ' '.join('%.3f' % (0.0 if abs(x) < 0.0005 else x) for x in nums))
    path = os.path.join(a.out, a.name + '.txt')
    with open(path, 'w', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    print('%s: %d frames, %.2f s%s' % (path, len(rows), len(rows) / FPS, ', ' + lines[6] if a.loop and not a.path else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main())
