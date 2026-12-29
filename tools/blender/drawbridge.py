# The drawbridges (bascule bridges) over the river, modelled in Blender at their real sizes and dressed with photo-scanned materials (Poly Haven, CC0).
#   python tools/blender/drawbridge.py <folder of the 1k textures (name_diff.jpg, _nor.jpg, _rough.jpg)> <output folder>      (Python with bpy)
# Out comes drawbridge.glb with three things in it, which src/drawbridges.js places and moves:
#   leaf   half of the opening span, closed, its hinge at the origin and its tip at +Z: riveted plate girders tapering to the tip, floor beams and stringers
#          under a steel deck, pavements, railings, the toothed joints at both ends, hazard stripes and red lamps at the tip;
#   pier   the concrete pier the leaf turns on, with a bridge keeper's tower at each side (glazed control room, cornice, tiled hipped roof);
#   post   a barrier's cabinet with its twin red lamps; boom: its striped arm (from the origin along +X), which the game lowers across the road.
# Materials named road, walk, mark and marky are swapped by the game for the city's own asphalt, paving and road paint, so the deck matches the road.
import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bridgekit import *

OUT = sys.argv[2]; materials(sys.argv[1])
L, HW, W = 19.0, 11.0, 15.5            # the leaf's length, half the road's width, half the whole deck's (src/drawbridges.js has the same numbers)

# ---- The leaf ---------------------------------------------------------------------------------------------------------------------------------------------
b = B('leaf')
def flat(m, x0, x1, z0, z1, y): b.quad(m, (x0, y, z0), (x0, y, z1), (x1, y, z1), (x1, y, z0))
b.box('road', -HW, HW, -.05, 0, 0, L)
for s in (-1, 1):
    x0, x1 = sorted((s * HW, s * W)); b.box('walk', x0, x1, -.05, .15, 0, L)
    b.box('steel', *sorted((s * W, s * (W + .14))), -.62, .2, 0, L)                                                       # the edge channel, with its flanges
    for y in (-.62, .16): b.box('steel', *sorted((s * W, s * (W + .3))), y, y + .045, 0, L)
    for k in range(9): z = .9 + k * 2.15; b.box('steel', *sorted((s * (W + .14), s * (W + .29))), -.6, .16, z, z + .03)   # (stiffeners)
    # The railing: posts, rails and bars.
    x = s * (W - .22)
    for k in range(10): z = .35 + k * (L - .7) / 9; b.box('railing', x - .035, x + .035, .15, 1.28, z - .035, z + .035)
    for y, r in ((1.28, .042), (.32, .022), (1.1, .02)): b.tube('railing', (x, y, .2), (x, y, L - .2), r, 6)
    n = 76
    for k in range(n):
        z = .5 + k * (L - 1) / (n - 1); b.box('railing', x - .008, x + .008, .32, 1.1, z - .008, z + .008)
    for a, c, col in ((1.75, 1.9, 'marky'), (10.25, 10.4, 'mark')): flat(col, *sorted((s * a, s * c)), .5, L - .5, .012)
    for z in (1.5, 10.5): flat('mark', s * 6.3 - .07, s * 6.3 + .07, z, z + 3, .012)
# Plate girders: a web that tapers from the hinge to the tip, top and bottom flanges, stiffeners with their rivets' plates.
D0, D1 = 1.62, .72
depth = lambda z: D1 + (D0 - D1) * (1 - z / L) ** 1.5
Z = [L * k / 12 for k in range(13)]
for gx in (-13.4, -7.8, -2.6, 2.6, 7.8, 13.4):
    for k in range(12):
        a, c = Z[k], Z[k + 1]; da, dc = -depth(a), -depth(c)
        b.quad('steel', (gx - .02, -.05, a), (gx - .02, -.05, c), (gx - .02, dc, c), (gx - .02, da, a)); b.quad('steel', (gx + .02, -.05, c), (gx + .02, -.05, a), (gx + .02, da, a), (gx + .02, dc, c))
        b.hull('steel', [(a, da), (c, dc), (c, dc - .05), (a, da - .05)], gx - .24, gx + .24)
        b.box('steel', gx - .2, gx + .2, da + .02, -.06, a + .02, a + .05)
    b.box('steel', gx - .24, gx + .24, -.11, -.055, 0, L)
for k in range(1, 9): z = L * k / 9; b.box('steel', -15.8, 15.8, -.56, -.1, z - .015, z + .015); b.box('steel', -15.8, 15.8, -.6, -.555, z - .13, z + .13)       # floor beams
for k in range(15): x = -14.6 + k * 2.086; b.box('steel', x - .07, x + .07, -.3, -.06, .1, L - .1)                                                       # stringers
for k in range(0, 8, 2):                                                                                                                              # wind bracing underneath
    for g0 in (-13.4, -2.6, 7.8): a, c = L * k / 9 + .1, L * (k + 2) / 9; w = 5.6 if g0 != -2.6 else 5.2; b.tube('steel', (g0, -.72, a), (g0 + w, -.72, c), .05, 5); b.tube('steel', (g0 + w, -.72, a), (g0, -.72, c), .05, 5)
# The trunnion: the great axle it turns on, and its bosses.
b.tube('dark', (-15.5, -.95, .0), (15.5, -.95, .0), .24, 14)
for gx in (-13.4, -7.8, -2.6, 2.6, 7.8, 13.4): b.tube('steel', (gx - .3, -.95, 0), (gx + .3, -.95, 0), .5, 16)
# The joints: a toothed steel plate across the road at each end, and the tip's end plate in hazard stripes with its red lamps.
for z0, z1, n in ((0, .42, 1), (L - .42, L, -1)):
    flat('grate', -HW, HW, z0, z1, .009)
    for k in range(44): x = -HW + .25 + k * .5; e = z1 if n > 0 else z0; b.quad('grate', *[(x - .15, .009, e), (x, .009, e + n * .28), (x + .15, .009, e)][::n])
flat('grate', -W, -HW, L - .42, L, .159); flat('grate', HW, W, L - .42, L, .159)
for k in range(31): x = -W + k; b.box('yellow' if k % 2 else 'black', x, x + 1, -.62, .0 if abs(x + .5) < HW else .15, L, L + .06)
for x in (-15.2, -7.6, 0, 7.6, 15.2): b.box('dark', x - .22, x + .22, -.42, -.12, L + .06, L + .1); b.tube('lampred', (x, -.27, L + .08), (x, -.27, L + .18), .12, 12)
leaf = b.done(angle=32)

# ---- The pier and its towers --------------------------------------------------------------------------------------------------------------------------------
b = B('pier')
b.box('concrete', -16.4, 16.4, -10, -1.34, -6.4, -.9); b.box('concrete', -16.7, 16.7, -10, -6.4, -6.8, -.4)
for s in (-1, 1):
    x0, x1 = sorted((s * 16.35, s * 20.4)); b.box('concrete', x0, x1, -10, .15, -6.6, -.6); b.box('concrete', x0 - .15, x1 + .15, -.35, .0, -6.75, -.45)      # the base, with a string course
    x0, x1 = sorted((s * 16.75, s * 20.0)); z0, z1 = -5.6, -1.7; H = 5.4
    b.box('concrete', x0 - .1, x1 + .1, .15, .75, z0 - .1, z1 + .1); b.box('concrete', x0, x1, .75, H, z0, z1)                                                 # the shaft
    for cx in (x0, x1):                                                                                                                                 # corner piers, standing a little proud
        for cz in (z0, z1): b.box('concrete', cx - .14, cx + .14, .75, H, cz - .14, cz + .14)
    b.box('concrete', x0 - .42, x1 + .42, H, H + .28, z0 - .42, z1 + .42); b.box('concrete', x0 - .6, x1 + .6, H + .28, H + .5, z0 - .6, z1 + .6)               # the balcony's slab
    for a, c in ((( x0 - .5, z0 - .5), (x1 + .5, z0 - .5)), ((x1 + .5, z0 - .5), (x1 + .5, z1 + .5)), ((x1 + .5, z1 + .5), (x0 - .5, z1 + .5)), ((x0 - .5, z1 + .5), (x0 - .5, z0 - .5))):
        for y, r in ((H + 1.5, .035), (H + 1.05, .02), (H + .75, .02)): b.tube('railing', (a[0], y, a[1]), (c[0], y, c[1]), r, 6)
        for k in range(4): f = k / 4; x, z = a[0] + (c[0] - a[0]) * f, a[1] + (c[1] - a[1]) * f; b.box('railing', x - .03, x + .03, H + .5, H + 1.5, z - .03, z + .03)
    T = H + .5; r0, r1, q0, q1 = x0 + .25, x1 - .25, z0 + .25, z1 - .25                                                                                      # the control room: a sill, glass all round, mullions, a cornice
    b.box('white', r0, r1, T, T + .8, q0, q1); b.box('glass', r0 + .06, r1 - .06, T + .8, T + 2.5, q0 + .06, q1 - .06); b.box('white', r0, r1, T + 2.5, T + 2.8, q0, q1)
    for k in range(5):
        f = k / 4; x, z = r0 + (r1 - r0) * f, q0 + (q1 - q0) * f
        for zz in (q0, q1): b.box('white', x - .055, x + .055, T + .8, T + 2.5, zz - .04, zz + .06)
        for xx in (r0, r1): b.box('white', xx - .04, xx + .06, T + .8, T + 2.5, z - .055, z + .055)
    b.box('lampwarm', (r0 + r1) / 2 - .9, (r0 + r1) / 2 + .9, T + 2.3, T + 2.36, (q0 + q1) / 2 - .5, (q0 + q1) / 2 + .5)
    e = .75; y0 = T + 2.8; a = [(r0 - e, y0 + .16, q0 - e), (r1 + e, y0 + .16, q0 - e), (r1 + e, y0 + .16, q1 + e), (r0 - e, y0 + .16, q1 + e)]; top = ((r0 + r1) / 2, y0 + 1.95, (q0 + q1) / 2)
    b.box('white', r0 - e, r1 + e, y0, y0 + .16, q0 - e, q1 + e)
    for k in range(4): b.quad('tiles', a[k], a[(k + 1) % 4], top)
    b.tube('dark', (top[0], top[1] - .1, top[2]), (top[0], top[1] + 1.5, top[2]), .035, 6); b.tube('lampred', (top[0], top[1] + 1.5, top[2]), (top[0], top[1] + 1.66, top[2]), .08, 8)
    d = s * -1; dx = x0 if s > 0 else x1; b.box('dark', *sorted((dx + d * .0, dx + d * .05)), .75, 2.95, -4.2, -3.1)                                          # the door, on the pavement's side, and slit windows
    for y in (3.6,): b.box('glass', *sorted((dx, dx + d * .04)), y, y + 1.1, -4.0, -3.3)
    for zz, dd in ((z0, -1), (z1, 1)): b.box('glass', (x0 + x1) / 2 - .35, (x0 + x1) / 2 + .35, 2.6, 4.2, *sorted((zz, zz + dd * .04)))
b.done(bevel=.035, angle=35)

# ---- The barrier ------------------------------------------------------------------------------------------------------------------------------------------
b = B('post')
b.box('concrete', -.45, .45, 0, .14, -.45, .45); b.box('white', -.27, .27, .14, 1.25, -.3, .3); b.box('dark', -.3, .3, 1.25, 1.32, -.33, .33); b.tube('dark', (-.34, 1.02, 0), (.34, 1.02, 0), .13, 12)
b.tube('dark', (0, 1.3, .12), (0, 3.55, .12), .055, 8); b.box('dark', -.62, .62, 2.6, 2.68, .08, .16)
for x in (-.44, .44): b.tube('black', (x, 2.64, -.02), (x, 2.64, .2), .24, 18); b.tube('lampred', (x, 2.64, -.05), (x, 2.64, -.02), .15, 16)
b.box('yellow', -.62, .62, 3.0, 3.55, .04, .07); b.box('black', -.57, .57, 3.05, 3.5, .03, .045)
b.done(bevel=.012)
b = B('boom')                                                                                                    # (it turns about the origin, its cabinet's axle)
for k in range(14): x = .35 + k * .72; w = .085 - k * .003; b.box('red' if k % 2 else 'white', x, x + .72, -w, w, -.03, .03)
b.box('dark', -.55, .4, -.12, .12, -.05, .05); b.box('dark', -.95, -.5, -.24, .24, -.09, .09)
for k in (3, 7, 11): x = .7 + k * .72; b.tube('lampred', (x, .1, 0), (x, .2, 0), .06, 10)
b.done()

export(f'{OUT}/drawbridge.glb')
