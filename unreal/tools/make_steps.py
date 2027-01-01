#!/usr/bin/env python3
"""Everybody's own way of walking and running: steps.txt says who has which recording, and this makes a move file of each
(Plugins/SunsetCityGame/Moves/<Name><What>_<n>.txt), which the game puts together as they go (SunsetCityGait.h).

    python3 -I unreal/tools/make_steps.py --recordings FOLDER            all of steps.txt, from the recordings in that folder (--fetch: those that are not
                                                                         there yet are downloaded first)
    python3 -I unreal/tools/make_steps.py --recordings FOLDER Victor     only Victor's
    python3 -I unreal/tools/make_steps.py --recordings FOLDER --look 07_01 08_05     what is in a recording: how fast they go, and where it can go round

The recordings are Carnegie Mellon University's (mocap.cs.cmu.edu, free for any use), as .bvh files. A line of steps.txt:

    Victor | Walk | 07_01 | round 0.50 1.60 | speed=1.0 arms=2

    round A B    from A to B seconds of the recording, closed so that it goes round and round, straight on
    from A B     from A to B as it was: setting off, turning, stopping
    speed        that many times as fast
    arms         degrees by which both arms hang further out (a heavier body), or less far (negative)
    back         degrees by which the chest is held further back: more upright
    head         degrees by which the head is held further up

What is kept, for every thirtieth of a second: which way each part of the body points, as the body faces; where the hips are from the body's own place;
and where that place has got to, and how far it has turned (leg lengths, radians): "the body's own place" goes along smoothly with the person, without the
sway of each step. Plain Python, nothing to install.
"""
import argparse
import math
import os
import sys
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import clip_to_move as C                                                      # noqa: E402
from clip_to_move import add, dot, flat, length, mul, sub, unit               # noqa: E402

FPS = 30
LIST = os.path.join(HERE, 'steps.txt')
FROM = 'https://raw.githubusercontent.com/una-dinosauria/cmu-mocap/master/data/%03d/%s.bvh'
WEIGHT = dict(zip(C.PARTS, [1.0, 0.8, 0.5, 0.5, 0.5, 0.15, 0.5, 0.5, 0.15, 1.5, 1.5, 0.8, 1.5, 1.5, 0.8]))


def smooth(v, sigma):
    """a row of numbers smoothed (sigma in frames); beyond its ends it goes on as it was going"""
    n, w = len(v), int(math.ceil(3 * sigma))
    if w < 1 or n < 3:
        return list(v)
    k = [math.exp(-0.5 * (i / sigma) ** 2) for i in range(-w, w + 1)]
    whole = sum(k)

    def at(i):
        if i < 0:
            return 2 * v[0] - v[min(n - 1, -i)]
        if i >= n:
            return 2 * v[-1] - v[max(0, 2 * (n - 1) - i)]
        return v[i]
    return [sum(k[j + w] * at(i + j) for j in range(-w, w + 1)) / whole for i in range(n)]


def unwound(a):
    out = [a[0]]
    for x in a[1:]:
        out.append(out[-1] + (x - out[-1] + math.pi) % (2 * math.pi) - math.pi)
    return out


def ease(w):
    w = min(1.0, max(0.0, w))
    return w * w * (3 - 2 * w)


def leaned(v, degrees):
    """a direction tipped backwards (about the axis to the right)"""
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return (v[0] * c - v[2] * s, v[1], v[0] * s + v[2] * c)


def spread(v, degrees, sign):
    """a direction of an arm turned outwards (about the axis ahead); sign: 1 the right one"""
    a = math.radians(degrees) * sign
    c, s = math.cos(a), math.sin(a)
    return (v[0], v[1] * c - v[2] * s, v[1] * s + v[2] * c)


def mixed(a, b, w):
    out = []
    for (a1, a2), (b1, b2) in zip(a, b):
        one = unit(add(mul(a1, 1 - w), mul(b1, w)))
        out.append((one, unit(flat(add(mul(a2, 1 - w), mul(b2, w)), one)) if a2 and b2 else None))
    return out


class Steps:
    """a recording, thirty times a second: where the person goes, and the body as it stands"""

    def __init__(self, path, speed=1.0, arms=0.0, back=0.0, head=0.0):
        clip = C.Recording(path)
        p = clip.pose(clip.start)
        now = sum(length(sub(p['calf_' + s][1], p['thigh_' + s][1])) + length(sub(p['foot_' + s][1], p['calf_' + s][1])) for s in 'lr') / 2
        clip.unit = clip.leg / now
        self.speed = speed
        self.n = n = int((clip.end - clip.start) * FPS / speed)
        some = [C.measure(clip, clip.start + k * speed / FPS) for k in range(n)]
        hips = [C.ours(m['at']['hips']) for m in some]
        x, y, face = [h[0] for h in hips], [h[1] for h in hips], []
        for m in some:
            a, b = C.ours(m['pelvis'][0]), C.ours(m['chest'][0])
            face.append(math.atan2(a[1] + b[1], a[0] + b[0]))
        slow = 0.40 * FPS / speed          # (a step takes less time when it is played faster)
        face, sx, sy = smooth(unwound(face), slow), smooth(x, slow), smooth(y, slow)
        # the way they face: the way they go, while they do; else the way their hips and chest do
        yaw = []
        for k in range(n):
            a, b = max(0, k - 1), min(n - 1, k + 1)
            vx, vy = (sx[b] - sx[a]) * FPS / (b - a), (sy[b] - sy[a]) * FPS / (b - a)
            d = (math.atan2(vy, vx) - face[k] + math.pi) % (2 * math.pi) - math.pi
            yaw.append(face[k] + d * (0.0 if abs(d) > 1.2 else ease((math.hypot(vx, vy) / speed - 0.5) / 0.7)))          # (not backwards, nor sideways)
        self.yaw = yaw = smooth(yaw, 0.08 * FPS)
        # they sway sideways once in two steps, and ahead once in each: so the one is smoothed further than the other
        ahead = smooth([(x[k] - sx[k]) * math.cos(yaw[k]) + (y[k] - sy[k]) * math.sin(yaw[k]) for k in range(n)], 0.16 * FPS / speed)
        self.x = [sx[k] + ahead[k] * math.cos(yaw[k]) for k in range(n)]
        self.y = [sy[k] + ahead[k] * math.sin(yaw[k]) for k in range(n)]
        self.v, self.hx, self.hy, self.rows = [], [], [], []
        for k in range(n):
            a, b = max(0, k - 1), min(n - 1, k + 1)
            self.v.append(math.hypot(self.x[b] - self.x[a], self.y[b] - self.y[a]) * FPS / (b - a))
            c, s = math.cos(yaw[k]), math.sin(yaw[k])
            dx, dy = x[k] - self.x[k], y[k] - self.y[k]
            self.hx.append(dx * c + dy * s)
            self.hy.append(-dx * s + dy * c)

            def put(v, c=c, s=s):
                a, b, z = C.ours(v)
                return (a * c + b * s, -a * s + b * c, z)
            row = []
            for q in C.PARTS:
                one, two = put(some[k][q][0]), put(some[k][q][1]) if some[k][q][1] else None
                if arms and q[:-2] in ('upperarm', 'lowerarm', 'hand'):
                    by = arms * (1.0 if q.startswith('upper') else 0.7)
                    one, two = [spread(v, by, 1 if q.endswith('_r') else -1) if v else None for v in (one, two)]
                if back and q in ('chest', 'head'):
                    one, two = leaned(one, back * (1.0 if q == 'chest' else 0.6)), leaned(two, back * (1.0 if q == 'chest' else 0.6))
                if head and q == 'head':
                    one, two = leaned(one, head), leaned(two, head)
                row.append((one, two))
            self.rows.append(row)
        # off the floor only while neither foot is on it
        low = {q: [min(m['at']['foot_' + q][1], m['at']['toe_' + q][1]) for m in some] for q in 'lr'}
        floor = {q: sorted(low[q])[len(low[q]) // 20] for q in 'lr'}
        held = [k for k in range(n) if any(low[q][k] < floor[q] + 0.05 for q in 'lr')] or [0]
        on, raised, self.lift = set(held), [m['low'] for m in some], []
        for k in range(n):
            if k in on:
                self.lift.append(0.0)
                continue
            before, after = max([h for h in held if h < k] or [held[0]]), min([h for h in held if h > k] or [held[-1]])
            w = (k - before) / float(max(1, after - before))
            self.lift.append(max(0.0, raised[k] - raised[before] * (1 - w) - raised[after] * w))

    def apart(self, i, j):
        """how unlike two moments are"""
        s = 0.0
        for q, a, b in zip(C.PARTS, self.rows[i], self.rows[j]):
            d = sub(a[0], b[0])
            s += WEIGHT[q] * dot(d, d)
            if a[1]:
                d = sub(a[1], b[1])
                s += 0.4 * WEIGHT[q] * dot(d, d)
        return s + 6.0 * ((self.hx[i] - self.hx[j]) ** 2 + (self.hy[i] - self.hy[j]) ** 2) + 0.6 * (self.v[i] - self.v[j]) ** 2 + 20.0 * (self.lift[i] - self.lift[j]) ** 2

    def rounds(self, close, shortest, longest, least):
        """where it can go round: (how unlike its two ends are, from, to), the best first, none of them nearly the same as a better one"""
        known, found = {}, []

        def d(i, j):
            if (i, j) not in known:
                known[(i, j)] = self.apart(i, j)
            return known[(i, j)]
        for i in range(close + 1, self.n - int(shortest * FPS)):
            for j in range(i + int(shortest * FPS), min(self.n - 2, i + int(longest * FPS))):
                if self.v[i] < least or self.v[j] < least:
                    break
                if abs(self.v[i] - self.v[j]) > 0.12 * self.v[i] or d(i, j) > 0.5:
                    continue
                e = (d(i - close, j - close) + d(i - close // 2, j - close // 2) + 2 * d(i, j)) / 4
                between = self.v[i:j]
                e += 0.25 * max(0.0, (max(between) - min(between)) * len(between) / sum(between) - 0.25) + 0.3 * max(0.0, abs(self.yaw[j] - self.yaw[i]) - 0.12)
                found.append((e, i, j))
        out = []
        for f in sorted(found):
            if all(abs((f[2] - f[1]) - (o[2] - o[1])) > 6 or abs(f[1] - o[1]) > 12 for o in out):
                out.append(f)
            if len(out) >= 8:
                break
        return out

    def round(self, i, j, close):
        """round and round from one moment to another: straight on, its last moments eased into those before the first"""
        some = []
        for k in range(i, j):
            a = (self.rows[k], self.hx[k], self.hy[k], self.lift[k], self.v[k])
            w = ease((k - (j - close) + 1) / float(close + 1))
            m = k - (j - i)
            if w > 0.0 and m >= 0:
                b = (self.rows[m], self.hx[m], self.hy[m], self.lift[m], self.v[m])
                a = (mixed(a[0], b[0], w),) + tuple(p * (1 - w) + q * w for p, q in zip(a[1:], b[1:]))
            some.append(a)
        n, x, out = j - i, 0.0, []
        side = sum(a[2] for a in some) / n          # (on average straight over where they go)
        for k in range(n + 1):
            row, hx, hy, lift, v = some[k % n]
            out.append((lift, row, hx, hy - side, x, 0.0, 0.0))
            x += 0.5 * (v + some[(k + 1) % n][4]) / FPS
        return out

    def piece(self, i, j):
        """from one moment to another, as it was"""
        c, s, out = math.cos(self.yaw[i]), math.sin(self.yaw[i]), []
        for k in range(i, j + 1):
            dx, dy = self.x[k] - self.x[i], self.y[k] - self.y[i]
            out.append((self.lift[k], self.rows[k], self.hx[k], self.hy[k], dx * c + dy * s, -dx * s + dy * c, self.yaw[k] - self.yaw[i]))
        return out


def text(name, frames, loop, recording):
    """a move file (frames: lift, row, the hips, the body's place and turn)"""
    a, b = frames[0], frames[-1]
    lines = ['# Sunset City move %s. Made from recording %s of Carnegie Mellon University\'s motion capture (mocap.cs.cmu.edu) by unreal/tools/make_steps.py.' % (name, recording),
             'move ' + name, 'fps %d' % FPS, 'mode full'] + (['loop 1'] if loop else []) + [
             'stride %.4f' % math.hypot(b[4] - a[4], b[5] - a[5]),
             'root ' + ' '.join('%.4f %.4f %.4f' % f[4:7] for f in frames),
             'hips ' + ' '.join('%.4f %.4f' % f[2:4] for f in frames),
             'frames %d' % len(frames), 'parts ' + ' '.join(C.PARTS)]
    for f in frames:
        nums = [f[0]]
        for one, two in f[1]:
            nums += list(one) + (list(two) if two else [0.0, 0.0, 0.0])
        lines.append('f ' + ' '.join('%.3f' % (0.0 if abs(x) < 0.0005 else x) for x in nums))
    return '\n'.join(lines).replace('-0.0000', '0.0000') + '\n'


def wanted(path):
    """steps.txt: (who, what, recording, kind, from, to, {speed, arms, back, head})"""
    out = []
    with open(path) as f:
        for number, line in enumerate(f, 1):
            line = line.split('#')[0].strip()
            if not line:
                continue
            w = [x.strip() for x in line.split('|')]
            how = w[3].split() if len(w) > 3 else []
            if len(w) < 4 or len(how) != 3 or how[0] not in ('round', 'from'):
                raise SystemExit('%s, line %d: not understood: %s' % (path, number, line))
            more = dict(x.split('=') for x in w[4].split()) if len(w) > 4 else {}
            if set(more) - {'speed', 'arms', 'back', 'head'}:
                raise SystemExit('%s, line %d: what is %s?' % (path, number, ', '.join(sorted(set(more) - {'speed', 'arms', 'back', 'head'}))))
            out.append((w[0], w[1], w[2], how[0], float(how[1]), float(how[2]), {k: float(v) for k, v in more.items()}))
    return out


def made(lines, folder, only=()):
    """the files of those lines: (name, text, a few words)"""
    count, known = {}, {}
    for who, what, recording, kind, t0, t1, more in lines:
        count[who + what] = count.get(who + what, 0) + 1
        if only and who not in only:
            continue
        name = '%s%s_%d' % (who, what, count[who + what])
        key = (recording, tuple(sorted(more.items())))
        if key not in known:
            known[key] = Steps(os.path.join(folder, recording + '.bvh'), **more)
        s = known[key]
        # (the times are the recording's own; its first row is a T-pose)
        i, j = [max(0, min(s.n - 1, int(round(t * FPS / s.speed)))) for t in (t0, t1)]
        if kind == 'round':          # (where its two ends meet best, a moment earlier or later)
            j = min((k for k in range(j - 2, min(s.n - 2, j + 2) + 1)), key=lambda k: s.apart(i, k))
        frames = s.round(i, j, max(2, min(9, (j - i) // 4, i - 1))) if kind == 'round' else s.piece(i, j)
        pace = sum(s.v[i:j]) / max(1, j - i)
        yield name, text(name, frames, kind == 'round', recording), '%3d frames, %.2f leg lengths a second%s' % (len(frames), pace, ', its ends %.3f apart' % s.apart(i, j) if kind == 'round' else '')


def look(path):
    s = Steps(path)
    going = sorted(v for v in s.v if v > 0.7)
    pace = going[len(going) // 2] if going else 0.0
    runs = pace > 2.6
    print('%s: %.1f s, %.2f leg lengths a second (%.2f to %.2f), turns %.0f degrees' % (os.path.basename(path), s.n / FPS, pace, going[len(going) // 10] if going else 0.0,
          going[len(going) * 9 // 10] if going else 0.0, math.degrees(max(s.yaw) - min(s.yaw))))
    for e, i, j in s.rounds(5, 0.55, 2.4, 2.0) if runs else s.rounds(9, 0.9, 5.0, 0.7):
        print('    round %.2f %.2f   %.2f s, its ends %.3f apart, %.2f leg lengths a second' % (i / FPS, j / FPS, (j - i) / FPS, e, sum(s.v[i:j]) / (j - i)))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('names', nargs='*')
    ap.add_argument('--recordings', required=True)
    ap.add_argument('--list', default=LIST)
    ap.add_argument('--out', default=C.OUT)
    ap.add_argument('--fetch', action='store_true')
    ap.add_argument('--look', action='store_true')
    a = ap.parse_args()
    if a.look:
        for n in a.names:
            look(os.path.join(a.recordings, n + '.bvh'))
        return 0
    lines = wanted(a.list)
    if a.fetch:
        for n in sorted({l[2] for l in lines}):
            path = os.path.join(a.recordings, n + '.bvh')
            if not os.path.exists(path):
                with urllib.request.urlopen(FROM % (int(n.split('_')[0]), n), timeout=60) as r, open(path, 'wb') as f:
                    f.write(r.read())
    for name, body, words in made(lines, a.recordings, a.names):
        with open(os.path.join(a.out, name + '.txt'), 'w', newline='\n') as f:
            f.write(body)
        print('%-18s %s' % (name, words))
    return 0


if __name__ == '__main__':
    sys.exit(main())
