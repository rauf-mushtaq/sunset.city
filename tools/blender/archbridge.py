# The arch bridges over the river: two steel ribs that spring from the banks, the road hung from them on rods, made in Blender along the road's own line and height
# (tools/blender/bridges.json, written from the game's road network by tools/blender/bridges.mjs), with photo-scanned painted steel and concrete (Poly Haven, CC0).
#   node tools/blender/bridges.mjs && python tools/blender/archbridge.py <folder of the 1k textures> <output folder>      (Python with bpy and Pillow)
# One <name>.glb for each; its frame: the middle of the bridge at the origin, +Z along it. The road and the pavements on it are the game's own (src/newcity.js).
import sys, os, math, json, bisect
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bridgekit import *
from PIL import Image
import numpy as np

OUT, TX = sys.argv[2], sys.argv[1]; materials(TX); HW, W = 11.0, 15.5
def tint(src, name, col, keep=.35):
    """A scan of paint in another colour: its own light and dark, wear and rust kept."""
    a = np.asarray(Image.open(f'{TX}/{src}_diff.jpg').convert('RGB')).astype(float) / 255; l = a.mean(2, keepdims=True); k = l / l.mean(); hue = a / np.maximum(l, .02); hue /= hue.mean((0, 1), keepdims=True)
    Image.fromarray((np.clip(np.array(col) * k * (1 - keep + keep * hue), 0, 1) * 255).astype('uint8')).save(f'{TX}/{name}_diff.jpg', quality=92)
    for s in ('nor', 'rough'): Image.open(f'{TX}/{src}_{s}.jpg').save(f'{TX}/{name}_{s}.jpg', quality=92)
tint('green_metal_rust', 'paint_orange', (.60, .17, .075)); tint('green_metal_rust', 'paint_green', (.20, .34, .27))
mat('orange', tex='paint_orange', tile=3., metal=.1); mat('green', tex='paint_green', tile=3., metal=.1)

for D in json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'bridges.json'))):
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    S, paint = D['s'], D['paint']; b = B(D['file'])
    def at(s, o=0., y=0.):
        """The point at distance s along the road, o to its side, y over the road's height there."""
        i = min(max(bisect.bisect_right(S, s) - 1, 0), len(S) - 2); f = (s - S[i]) / (S[i + 1] - S[i]); g = lambda k: D[k][i] + (D[k][i + 1] - D[k][i]) * f; a = g('a')
        return (g('x') + math.cos(a) * o, g('h') + y, g('z') - math.sin(a) * o)
    def road(s): return at(s)[1]
    def sweep(m, pts, w, h):
        """A box beam through the points: w wide (across the bridge), h deep, square to its own line."""
        n = len(pts); R = []
        for k, p in enumerate(pts):
            a, c = Vector(pts[max(k - 1, 0)]), Vector(pts[min(k + 1, n - 1)]); d = (c - a).normalized(); x = Vector((d.z, 0, -d.x)).normalized(); u = d.cross(x) * -1; q = Vector(p); u = u if u.y > 0 else -u
            R.append([tuple(q + x * (sx * w / 2) + u * (sy * h / 2)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
        for a, c in zip(R, R[1:]):
            for k in range(4): b.quad(m, a[k], a[(k + 1) % 4], c[(k + 1) % 4], c[k])
        b.quad(m, *reversed(R[0])); b.quad(m, *R[-1])
    def beam(m, p, q, w, h): sweep(m, [p, q], w, h)
    steps = lambda a, c, d: [a + (c - a) * k / max(1, round((c - a) / d)) for k in range(max(1, round((c - a) / d)) + 1)]

    s0, s1, w0, w1 = D['s0'], D['s1'], D['w0'], D['w1']; run = w1 - w0; foot0, foot1 = w0 - 2.5, w1 + 2.5; mid = (w0 + w1) / 2; crown = road(mid) + D['rise']; F = -1.6
    rib = lambda s: F + (crown - F) * (1 - ((s - mid) / ((foot1 - foot0) / 2)) ** 2)
    panel = run / round(run / 5.6); nodes = [w0 + panel * k for k in range(round(run / panel) + 1)]; RO = W + .95
    for sd in (-1, 1):
        # The rib: a riveted box with cover plates top and bottom, joint plates where the rods meet it.
        path = lambda dy: [(at(s, sd * RO)[0], rib(s) + dy, at(s, sd * RO)[2]) for s in steps(foot0, foot1, 1.9)]
        sweep(paint, path(0), .72, 1.25); sweep(paint, path(.66), .98, .07); sweep(paint, path(-.66), .98, .07)
        for s in nodes[1:-1]:
            x, _, z = at(s, sd * RO); y = rib(s); c = road(s)
            for dz in (-.62, .62): x1, _, z1 = at(s + dz, sd * RO); y1 = rib(s + dz); beam(paint, (x1, y1 - .64, z1), (x1, y1 + .64, z1), .84, .05)
            if y - c > 2.2:                                                                                                          # two rods, in sockets
                for dz in (-.14, .14): p = at(s + dz, sd * RO, -.3); b.tube('railing', p, (p[0], y - .7, p[2]), .045, 6)
                b.tube('dark', at(s, sd * RO, .1), at(s, sd * RO, 1.1), .16, 8); b.tube('dark', (x, y - 1.35, z), (x, y - .6, z), .16, 8)
            elif c - y > .8: b.box(paint, x - .3, x + .3, y + .5, c - .7, z - .3, z + .3)                                               # (near the banks the road stands on the rib)
        # Where it springs from the bank: a stepped concrete block.
        for s, k in ((foot0, -1), (foot1, 1)):
            x, _, z = at(s, sd * (RO + .1)); b.box('concrete', x - 1.7, x + 1.7, -9, -.35, z - 2.6, z + 2.6); b.box('concrete', x - 1.35, x + 1.35, -.35, .35, z - 2.0, z + 2.0, top=.12)
        # The girder along the deck's edge, its flanges and stiffeners.
        e = steps(s0 + 1, s1 - 1, 2.0); g = lambda y: [at(s, sd * (W + .12), y) for s in e]
        sweep(paint, g(-.52), .1, 1.35); sweep(paint, g(.17), .46, .06); sweep(paint, g(-1.2), .5, .07)
        for s in e[1:-1]: p, q = at(s, sd * (W + .28), -1.17), at(s, sd * (W + .28), .14); beam(paint, p, q, .22, .03)
        # The railing, all along: posts, rails and bars.
        r = W - .22; R = lambda y: [at(s, sd * r, y) for s in e]
        for y, w in ((1.30, .085), (.32, .045), (1.12, .04)): sweep('railing', R(y), w, w * .7)
        for s in e: p = at(s, sd * r); b.box('railing', p[0] - .035, p[0] + .035, p[1] + .1, p[1] + 1.3, p[2] - .035, p[2] + .035)
        for s in steps(s0 + 1.2, s1 - 1.2, .3): p = at(s, sd * r); y0, y1 = p[1] + .32, p[1] + 1.12; d = .009; c = [(p[0] - d, p[2] - d), (p[0] + d, p[2] - d), (p[0], p[2] + d)]; [b.quad('railing', (c[k][0], y0, c[k][1]), (c[(k + 1) % 3][0], y0, c[(k + 1) % 3][1]), (c[(k + 1) % 3][0], y1, c[(k + 1) % 3][1]), (c[k][0], y1, c[k][1])) for k in range(3)]
    # Under the road: a floor beam at every rod, and stringers from beam to beam.
    for s in nodes: beam(paint, at(s, -W - .9, -1.75), at(s, W + .9, -1.75), .42, .8)
    for o in (-11, -5.5, 0, 5.5, 11): sweep(paint, [at(s, o, -1.55) for s in steps(w0 - 1, w1 + 1, 2.8)], .3, .5)
    # Overhead, wherever lorries clear them: struts from rib to rib, and the wind bracing between.
    top = [s for s in nodes if rib(s) - road(s) > 7.4]; T = lambda s, o, dy=0.: (at(s, o)[0], rib(s) + dy, at(s, o)[2])
    for k, s in enumerate(top):
        if k in (0, len(top) - 1) or k % 2 == 0:
            for dy in (-.42, .42): beam(paint, T(s, -RO, dy), T(s, RO, dy), .34, .16)
            for j in range(12): o = -RO + (j + .5) * RO / 6; beam(paint, T(s, o - 1.3, -.4 if j % 2 else .4), T(s, o + 1.3, .4 if j % 2 else -.4), .1, .1)
    for a, c in zip(top[::2], top[2::2]):
        for u, v in ((-RO, 0), (0, RO)): beam(paint, T(a, u, -.1), T(c, v, -.1), .24, .24); beam(paint, T(c, u, -.1), T(a, v, -.1), .24, .24)
    # A red lamp at the top of each rib, for aircraft.
    for sd in (-1, 1): x, y, z = T(mid, sd * RO, .7); b.tube('dark', (x, y, z), (x, y + .5, z), .05, 6); b.tube('lampred', (x, y + .5, z), (x, y + .78, z), .13, 10)
    b.done(angle=30); export(f"{OUT}/{D['file']}.glb")
