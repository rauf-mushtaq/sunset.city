#!/usr/bin/env python3
"""Draws the moves in the plugin's Moves folder as the game poses them: the made-up skeleton of unreal/Tests/cpp/moves_test.cpp (a
MetaHuman's proportions) is posed by the game's own code (SunsetCityMoves.h, built here with g++), with the gun in its hand where the game
puts it, and the left hand on the gun where the game keeps it.

    python3 unreal/tools/preview_moves.py OUTDIR [NAME ...]

writes OUTDIR/sheet.png (a few frames of each move) and OUTDIR/<move>.gif (each one moving). SC_MOVES=<folder> draws the moves of another
folder (to look at one before it goes in). Needs matplotlib and Pillow.
"""
import csv
import math
import os
import subprocess
import sys
import tempfile

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib import animation  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
MOVES = os.environ.get('SC_MOVES') or os.path.join(ROOT, 'unreal', 'Plugins', 'SunsetCityGame', 'Moves')
TEST = os.path.join(ROOT, 'unreal', 'Tests', 'cpp', 'moves_test.cpp')

CHAINS = [
    (['pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'neck_01', 'neck_02', 'head'], 'k'),
    (['spine_05', 'clavicle_l', 'upperarm_l', 'lowerarm_l', 'hand_l', 'index_01_l'], 'tab:blue'),
    (['hand_l', 'pinky_01_l'], 'tab:blue'),
    (['spine_05', 'clavicle_r', 'upperarm_r', 'lowerarm_r', 'hand_r', 'index_01_r'], 'tab:red'),
    (['hand_r', 'pinky_01_r'], 'tab:red'),
    (['pelvis', 'thigh_l', 'calf_l', 'foot_l', 'ball_l'], 'tab:blue'),
    (['pelvis', 'thigh_r', 'calf_r', 'foot_r', 'ball_r'], 'tab:red'),
]

# each gun drawn as its barrel's line and its stock's, from the palm (cm along the barrel; how high above the palm)
GUNS = {'Pistol': (-5.0, 16.0, 6.0), 'SMG': (-26.0, 30.0, 7.0), 'Shotgun': (-38.0, 70.0, 8.0), 'Rocket': (-62.0, 88.0, 11.0),
        'Knife': (-6.0, 24.0, 0.0), 'Rifle': (-26.0, 30.0, 7.0)}


def gun_of(name):
    for g in ('Pistol', 'SMG', 'Shotgun', 'Rocket', 'Knife', 'Rifle'):
        if g in name:
            return g
    if name.startswith('Stab'):
        return 'Knife'
    return None


def sub(a, b): return [a[i] - b[i] for i in range(3)]
def add(a, b): return [a[i] + b[i] for i in range(3)]
def mul(a, s): return [x * s for x in a]
def dot(a, b): return sum(a[i] * b[i] for i in range(3))


def unit(a):
    n = math.sqrt(dot(a, a))
    return [x / n for x in a] if n > 1e-9 else [1.0, 0.0, 0.0]


def build():
    exe = os.path.join(tempfile.gettempdir(), 'sc_moves_preview')
    if not os.path.exists(exe) or os.path.getmtime(exe) < max(os.path.getmtime(TEST), os.path.getmtime(
            os.path.join(ROOT, 'unreal/Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityMoves.h'))):
        subprocess.check_call(['g++', '-std=c++17', '-O1', '-o', exe, TEST])
    return exe


def frames_of(exe, name):
    out = os.path.join(tempfile.gettempdir(), 'sc_preview_%s.csv' % name)
    subprocess.check_call([exe, '--preview', os.path.join(MOVES, name + '.txt'), out], stdout=subprocess.DEVNULL)
    with open(out) as f:
        rows = list(csv.reader(f))
    head = rows[0]
    frames = []
    for r in rows[1:]:
        p = {}
        for i in range(1, len(head), 3):
            p[head[i][:-2]] = [float(r[i]), float(r[i + 1]), float(r[i + 2])]
        frames.append(p)
    return frames


def gun_line(p, gun):
    h, i, k = p['hand_r'], p['index_01_r'], p['pinky_01_r']
    kn = mul(add(i, k), 0.5)
    first = unit(sub(kn, h))
    side = unit(sub(sub(i, k), mul(first, dot(sub(i, k), first))))
    along = unit(add(first, mul(side, 0.2)))
    top = unit(sub(side, mul(along, dot(side, along))))
    palm = add(h, mul(first, 0.55 * math.sqrt(dot(sub(kn, h), sub(kn, h)))))
    back, front, up = GUNS[gun]
    if gun == 'Knife':
        return [add(palm, mul(along, back)), add(palm, mul(along, front))], None
    bore = add(palm, mul(top, up))
    grip = [palm, bore]
    return [add(bore, mul(along, back)), add(bore, mul(along, front))], grip


def view(p, yaw_deg, elev_deg):
    """a point seen from yaw (degrees, from the front, to the right) and elevation"""
    a, e = math.radians(yaw_deg), math.radians(elev_deg)
    x, y, z = p
    # the camera is out at yaw (0: in front, 90: on the body's right), looking back at it; screen right and up
    right = (math.sin(a), -math.cos(a), 0.0)
    up = (-math.cos(a) * math.sin(e), -math.sin(a) * math.sin(e), math.cos(e))
    return (x * right[0] + y * right[1] + z * right[2], x * up[0] + y * up[1] + z * up[2])


def draw(ax, p, gun, yaw=35.0, elev=10.0, title=None):
    ax.clear()
    ax.set_aspect('equal')
    ax.axis('off')
    ax.set_xlim(-110, 110)
    ax.set_ylim(-5, 205)
    ax.plot([-100, 100], [0, 0], color='0.8', lw=1)
    for chain, colour in CHAINS:
        pts = [view(p[n], yaw, elev) for n in chain if n in p]
        ax.plot([q[0] for q in pts], [q[1] for q in pts], color=colour, lw=3, solid_capstyle='round')
    hx, hy = view(p['head'], yaw, elev)
    ax.add_patch(plt.Circle((hx, hy + 9), 9, fill=False, color='k', lw=2))
    if gun:
        line, grip = gun_line(p, gun)
        a, b = view(line[0], yaw, elev), view(line[1], yaw, elev)
        ax.plot([a[0], b[0]], [a[1], b[1]], color='0.25', lw=5 if gun != 'Knife' else 2, solid_capstyle='butt')
        if grip:
            a, b = view(grip[0], yaw, elev), view(grip[1], yaw, elev)
            ax.plot([a[0], b[0]], [a[1], b[1]], color='0.25', lw=4)
    if 'support' in p:
        # where the left hand holds the gun (the game keeps it there)
        sx, sy = view(p['support'], yaw, elev)
        ax.plot([sx], [sy], 'o', color='tab:green', ms=4)
    if title:
        ax.set_title(title, fontsize=8)


def main(argv):
    if not argv:
        print(__doc__)
        return 1
    outdir = argv[0]
    os.makedirs(outdir, exist_ok=True)
    names = argv[1:] or sorted(f[:-4] for f in os.listdir(MOVES) if f.endswith('.txt'))
    exe = build()
    every = {n: frames_of(exe, n) for n in names}

    # the sheet: five frames of each move, from the front-right
    cols = 6
    fig, axes = plt.subplots(len(names), cols, figsize=(cols * 2.0, len(names) * 2.2))
    if len(names) == 1:
        axes = [axes]
    for row, n in zip(axes, names):
        fr = every[n]
        if len(fr) <= 3:
            # a pose held: each of its frames from the front-right, the right and from behind
            for c in range(cols):
                i = min(c // 3, len(fr) - 1)
                yaw = (35.0, 90.0, 200.0)[c % 3]
                draw(row[c], fr[i], gun_of(n), yaw=yaw, title=(n + ' ' if c == 0 else '') + '%d %s' % (i, ('front', 'side', 'behind')[c % 3]))
            continue
        # the frame furthest from the first (the move at its height), from the side
        def apart(q):
            return sum(dot(sub(q[b], fr[0][b]), sub(q[b], fr[0][b])) for b in ('hand_l', 'hand_r', 'foot_l', 'foot_r'))
        peak = max(range(len(fr)), key=lambda i: apart(fr[i]))
        for c in range(cols):
            if c == cols - 1:
                draw(row[c], fr[peak], gun_of(n), yaw=90.0, elev=5.0, title='%d side' % peak)
                continue
            i = round(c * (len(fr) - 1) / max(1, cols - 2))
            draw(row[c], fr[min(i, len(fr) - 1)], gun_of(n), title=(n if c == 0 else '') + ' %d' % i)
    fig.tight_layout()
    fig.savefig(os.path.join(outdir, 'sheet.png'), dpi=70)
    plt.close(fig)

    for n in names:
        fr = every[n]
        fig, ax = plt.subplots(1, 2, figsize=(6, 3.4))
        def step(i):
            draw(ax[0], fr[i], gun_of(n), title='%s  %d/%d' % (n, i, len(fr) - 1))
            draw(ax[1], fr[i], gun_of(n), yaw=90.0, elev=5.0, title='side')
            return []
        anim = animation.FuncAnimation(fig, step, frames=len(fr), interval=1000 / 30)
        anim.save(os.path.join(outdir, n + '.gif'), writer=animation.PillowWriter(fps=15))
        plt.close(fig)
    print('%d moves drawn in %s' % (len(names), outdir))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
