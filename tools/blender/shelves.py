# What is on the shelves of the shops, the fridges, the bar and the bookcases (assets/rooms/shelf_*.webp): bays of real things, set out in rows in Blender and
# photographed square on. Real modelled products (Poly Haven, CC0: cleaning bottles, tins, food cans, wine, paint, oil), and packets, cans, bottles, medicine boxes, books and
# folded clothes made here with labels of brands that do not exist (their pictures are of Poly Haven's scanned fruit). Each bay is 1.6 m along and four shelves
# (1.68 m) high and joins up with itself sideways; its colour (with the shade of one thing on the next), its relief and how shiny it is are kept, so the picture takes the room's own light.
#   python tools/blender/shelves.py <folder of downloaded models> assets/rooms [names...]
import bpy, sys, os, math, random, tempfile
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from mathutils import Matrix, Vector
SRC, OUT = sys.argv[1], sys.argv[2]; WANT = sys.argv[3:]; W, H, ROW, PX = 1.6, 1.68, .42, 1024
TMP = tempfile.mkdtemp(); R = random.Random(7); FONT = '/usr/share/fonts/truetype/'
def font(px, k=0):
    for f in (['liberation/LiberationSans-Bold.ttf', 'liberation/LiberationSerif-Bold.ttf', 'liberation/LiberationSansNarrow-Bold.ttf'][k], 'dejavu/DejaVuSans-Bold.ttf'):
        if os.path.exists(FONT + f): return ImageFont.truetype(FONT + f, px)
    return ImageFont.load_default(px)
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.use_denoising = False; sc.render.threads_mode = 'FIXED'; sc.render.threads = 2; return sc

# ---- Pictures for the packets: scanned fruit and cakes, cut out ------------------------------------------------------------------------------------------
FRUIT = ['lemon', 'food_apple_01', 'food_kiwi_01', 'food_lime_01', 'food_avocado_01', 'croissant', 'carrot_cake', 'yellow_onion', 'food_pomegranate_01', 'hamburger_buns']; PIC = []
def pictures():
    for n in FRUIT:
        if not os.path.isdir(f'{SRC}/{n}'): continue
        sc = reset(); sc.cycles.samples = 24; sc.render.film_transparent = True; sc.render.resolution_x = sc.render.resolution_y = 260; sc.view_settings.view_transform = 'Standard'; bpy.ops.import_scene.gltf(filepath=f'{SRC}/{n}/{n}.gltf')
        ms = [o for o in bpy.data.objects if o.type == 'MESH']; V = [o.matrix_world @ Vector(c) for o in ms for c in o.bound_box]; lo = Vector([min(v[i] for v in V) for i in range(3)]); hi = Vector([max(v[i] for v in V) for i in range(3)]); r = (hi - lo).length / 2
        w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[1].default_value = .9; w.node_tree.nodes['Background'].inputs[0].default_value = (1, 1, 1, 1)
        s = bpy.data.objects.new('s', bpy.data.lights.new('s', 'SUN')); s.data.energy = 3; s.rotation_euler = (.6, .3, .4); sc.collection.objects.link(s); c = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(c); sc.camera = c; d = Vector((.3, -1, .55)).normalized(); c.data.lens = 70; c.data.clip_start = r / 50; c.location = (lo + hi) / 2 + d * r * 4.3; c.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
        sc.render.filepath = f'{TMP}/{n}.png'; bpy.ops.render.render(write_still=True); PIC.append(Image.open(f'{TMP}/{n}.png').convert('RGBA'))
PAL = [('#c8202c', '#ffd23a'), ('#0f4fa8', '#ffffff'), ('#1c7a3c', '#f4f0d0'), ('#f0b400', '#7a1420'), ('#f2ede0', '#b3202a'), ('#e8641e', '#fff4d8'), ('#5a2a86', '#ffd86a'), ('#141416', '#d8b45a'), ('#e8f0f2', '#0f6a8a'), ('#7a4a24', '#f6e2b8'), ('#d8428a', '#ffffff'), ('#2a9aa8', '#fff2c0')]
WORDS = ['BRISA', 'LUMA', 'NORTE', 'ALBA', 'ZESTA', 'KOMA', 'PICO', 'VERDEO', 'ORLO', 'TINTO', 'SOLARA', 'MIRO', 'HAVN', 'DUNE', 'OATLY FIELDS', 'CORAL', 'NIMBUS', 'QUILL']; WORDS[14] = 'OATFIELD'
KIND = ['LEMON TEA', 'APPLE RINGS', 'KIWI BARS', 'LIME CRISPS', 'AVOCADO DIP', 'CROISSANTS', 'CARROT CAKE', 'ONION SOUP', 'POMEGRANATE', 'BURGER BUNS']; PILL = ['PAIN RELIEF', 'COLD & FLU', 'VITAMIN C', 'ALLERGY', 'ANTACID', 'PLASTERS', 'SLEEP AID', 'EYE DROPS', 'IRON + B12', 'THROAT']
def label(style, i):
    r = random.Random(i * 31 + len(style)); bg, fg = PAL[(i * 5 + 2) % len(PAL)]
    if style == 'pack':
        w, h = 300, 420; im = Image.new('RGB', (w, h), bg); d = ImageDraw.Draw(im); k = i % 4
        if k == 0: d.ellipse((-60, h * .42, w + 60, h * 1.3), fill=fg)
        elif k == 1: d.polygon([(0, h * .55), (w, h * .38), (w, h), (0, h)], fill=fg)
        elif k == 2: d.rectangle((0, h * .44, w, h * .86), fill=fg)
        else: d.ellipse((w * .1, h * .4, w * .9, h * .4 + w * .8), fill=fg)
        if PIC: p = PIC[(i * 3) % len(PIC)].resize((230, 230)); im.paste(p, (35, 175), p)
        t = WORDS[i % len(WORDS)]; f = font(74 if len(t) < 6 else 54, i % 3); b = d.textbbox((0, 0), t, font=f); d.text(((w - b[2]) / 2, 46), t, font=f, fill=fg); t = KIND[(i * 3) % len(KIND)]; f = font(30, 0); b = d.textbbox((0, 0), t, font=f); d.text(((w - b[2]) / 2, 128), t, font=f, fill=fg)
        d.rectangle((14, h - 40, 86, h - 14), fill='#ffffff'); [d.line((18 + x * 4, h - 36, 18 + x * 4, h - 18), fill='#111', width=1 + (x * 7 + i) % 3) for x in range(16)]
    elif style == 'can':
        w, h = 640, 300; im = Image.new('RGB', (w, h), bg); d = ImageDraw.Draw(im)
        for q in (0, 1):
            x = q * 320
            if i % 3 == 0: d.polygon([(x, 200), (x + 320, 90), (x + 320, 140), (x, 250)], fill=fg)
            elif i % 3 == 1: d.ellipse((x + 90, 60, x + 230, 200), fill=fg)
            else: d.rectangle((x, 215, x + 320, 240), fill=fg)
            t = WORDS[(i + 5) % len(WORDS)]; f = font(62 if len(t) < 6 else 46, 0); b = d.textbbox((0, 0), t, font=f); d.text((x + 160 - b[2] / 2, 110), t, font=f, fill=fg if i % 3 != 1 else bg, stroke_width=3 if i % 3 == 0 else 0, stroke_fill=bg)
    elif style == 'pill':
        w, h = 420, 240; im = Image.new('RGB', (w, h), '#f6f7f8'); d = ImageDraw.Draw(im); c = ['#1c7ac8', '#d23a3a', '#2a9a5a', '#e88a1e', '#6a4ab0', '#0f8a9a'][i % 6]
        d.rectangle((0, 0, w, 62), fill=c) if i % 2 else d.polygon([(w * .62, 0), (w, 0), (w, h), (w * .8, h)], fill=c); t = PILL[i % len(PILL)]; d.text((20, 84), t, font=font(44, 2), fill='#1a2430'); d.text((20, 140), f'{(i % 4 + 1) * 100} mg  ·  {(i % 3 + 1) * 12} tablets', font=font(24), fill='#4a5866'); d.rectangle((20, 186, 170, 196), fill=c); d.text((20, 14), WORDS[(i + 3) % len(WORDS)], font=font(32), fill='#ffffff' if i % 2 else c)
    elif style == 'spine':
        w, h = 90, 620; c = ['#7a1a22', '#1c2f56', '#214a34', '#e8dcc0', '#2a2a2e', '#b8862e', '#d8d4cc', '#5a2f1c', '#c84a2a', '#3a6a8a', '#8a8f5a', '#4a2a52'][i % 12]; f2 = '#e8c97a' if i % 12 not in (3, 6) else '#22242a'; im = Image.new('RGB', (w, h), c); d = ImageDraw.Draw(im)
        for y in ([40, 48, 560, 568] if i % 3 else [90, 520]): d.rectangle((0, y, w, y + 4), fill=f2)
        T = ['THE LONG SHORE', 'ATLAS OF RIVERS', 'NIGHT TRAINS', 'COOKING BY EAR', 'A HISTORY OF GLASS', 'SALT', 'THE LAST FERRY', 'BIRDS OF THE COAST', 'MODERN HOUSES', 'WINTER LIGHT', 'COLLECTED POEMS', 'THE CLOCKMAKER'][(i * 7) % 12]; t = Image.new('RGBA', (460, 74), (0, 0, 0, 0)); f = font(44 if len(T) < 14 else 34, i % 3); b = ImageDraw.Draw(t).textbbox((0, 0), T, font=f); ImageDraw.Draw(t).text(((460 - b[2]) / 2, (74 - b[3]) / 2), T, font=f, fill=f2); t = t.rotate(-90, expand=True); im.paste(t, (8, 80), t)
    p = f'{TMP}/{style}{i}.png'; im.save(p); return p

# ---- Things -------------------------------------------------------------------------------------------------------------------------------------------
MATS, MESH = {}, {}
def mat(name, col=(1, 1, 1), rough=.4, img=None, metal=0):
    k = (name, img, tuple(col)); m = MATS.get(k)
    if m: return m
    m = MATS[k] = bpy.data.materials.new(name); m.use_nodes = True; p = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); p.inputs['Base Color'].default_value = (*col, 1); p.inputs['Roughness'].default_value = rough; p.inputs['Metallic'].default_value = metal
    if img: t = m.node_tree.nodes.new('ShaderNodeTexImage'); t.image = bpy.data.images.load(img, check_existing=True); m.node_tree.links.new(t.outputs[0], p.inputs['Base Color'])
    return m
def mesh(name, V, F, U=None, mi=None, mats=(), smooth=False):
    me = bpy.data.meshes.new(name); me.from_pydata(V, [], F); u = me.uv_layers.new(name='uv')
    for q in mats: me.materials.append(q)
    for i, p in enumerate(me.polygons):
        p.material_index = mi[i] if mi else 0; p.use_smooth = smooth
        for j, l in enumerate(p.loop_indices): u.data[l].uv = U[i][j] if U else (0, 0)
    me.update(); return me
def box(w, h, d, front, side, b=.0):         # front at -y
    x, V = w / 2, []; V = [(-x, -d / 2, 0), (x, -d / 2, 0), (x, d / 2, 0), (-x, d / 2, 0), (-x, -d / 2, h), (x, -d / 2, h), (x, d / 2, h), (-x, d / 2, h)]
    return mesh('box', V, [(0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7), (4, 5, 6, 7)], [[(0, 0), (1, 0), (1, 1), (0, 1)]] * 5, [0, 1, 1, 1, 1], (front, side))
def lathe(prof, mats, n=24, lab=None):        # prof: (r, z, material); lab: the band of the profile with the label round it
    V, F, U, M = [], [], [], []; z0, z1 = (prof[lab][1], prof[lab + 1][1]) if lab is not None else (0, 1)
    for r, z, _ in prof: V += [(math.sin(i / n * math.tau) * r, -math.cos(i / n * math.tau) * r, z) for i in range(n)]
    for k in range(len(prof) - 1):
        for i in range(n):
            j = (i + 1) % n; F.append((k * n + i, k * n + j, (k + 1) * n + j, (k + 1) * n + i)); a, b = (i / n + .25) % 1, (i / n + .25) % 1 + 1 / n; U.append([(a, 0), (b, 0), (b, 1), (a, 1)]); M.append(prof[k][2])
    return mesh('lathe', V, F, U, M, mats, True)
def rgb(h): return tuple(((int(h[i:i + 2], 16) / 255 + .055) / 1.055) ** 2.4 if int(h[i:i + 2], 16) > 10 else int(h[i:i + 2], 16) / 255 / 12.92 for i in (1, 3, 5))
def dims(me): V = [v.co for v in me.vertices]; return [min(v[i] for v in V) for i in range(3)], [max(v[i] for v in V) for i in range(3)]
def real(name):                               # a downloaded model, as its separate things, each standing on the shelf with its front this way
    if name in MESH: return MESH[name]
    old = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f'{SRC}/{name}/{name}.gltf'); ms = [o for o in bpy.data.objects if o not in old and o.type == 'MESH']; bpy.ops.object.select_all(action='DESELECT')
    for o in ms: o.data = o.data.copy(); o.data.transform(o.matrix_world); o.parent = None; o.matrix_world = Matrix.Identity(4); o.select_set(True)
    bpy.context.view_layer.objects.active = ms[0]
    if len(ms) > 1: bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active; bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.separate(type='LOOSE'); bpy.ops.object.mode_set(mode='OBJECT'); P = [q for q in bpy.context.selected_objects if q.type == 'MESH']; groups = []
    for q in sorted(P, key=lambda q: dims(q.data)[0][0]):         # (pieces that overlap sideways are one thing)
        a, b = dims(q.data)[0][0], dims(q.data)[1][0]; g = next((g for g in groups if a < g[1] - .002 and b > g[0] + .002), None)
        if g: g[0] = min(g[0], a); g[1] = max(g[1], b); g[2].append(q)
        else: groups.append([a, b, [q]])
    out = []
    for g in groups:
        bpy.ops.object.select_all(action='DESELECT'); [q.select_set(True) for q in g[2]]; bpy.context.view_layer.objects.active = g[2][0]
        if len(g[2]) > 1: bpy.ops.object.join()
        q = bpy.context.view_layer.objects.active; lo, hi = dims(q.data); q.data.transform(Matrix.Translation((-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2])))
        if hi[2] - lo[2] > .03: out.append(q.data)
        bpy.data.objects.remove(q)
    for q in set(bpy.data.objects) - old: bpy.data.objects.remove(q)
    MESH[name] = out; return out
def fit(me, h): k = h / (dims(me)[1][2] or 1); m = me.copy(); m.transform(Matrix.Scale(k, 4)); return m
def turned(me): m = me.copy(); m.transform(Matrix.Rotation(math.pi / 2, 4, 'Z')); return m
GLASS = ['#1f3a1c', '#4a1c0c', '#a8a27a', '#101114', '#3a0c14', '#b8ccd4', '#7a5618']
def pack(i): w = .14 + .02 * (i % 4); return box(w, w * 1.4 + .02 * (i % 3), .06, mat('p', img=label('pack', i), rough=.35), mat('ps', rgb(PAL[(i * 5 + 2) % len(PAL)][0]), .4))
def can(i, tall=False): r, h = (.033, .122) if not tall else (.037, .11); return lathe([(.001, 0, 0), (r * .85, 0, 0), (r, .006, 1), (r, h - .008, 0), (r * .86, h, 0), (r * .8, h - .004, 0), (.001, h - .004, 0)], (mat('alu', (.75, .76, .78), .25, metal=1), mat('c', img=label('can', i), rough=.28)), lab=2)
def soda(i): r = .034; c = rgb(['#2a0c06', '#e87a12', '#1e8a34', '#d8e8ea', '#c8203a', '#f0d020'][i % 6]); return lathe([(.001, 0, 0), (r * .8, 0, 0), (r, .012, 0), (r, .07, 1), (r, .15, 0), (r * .96, .17, 0), (r * .45, .215, 2), (r * .45, .235, 2), (.001, .235, 2)], (mat('pop', c, .12), mat('sl', img=label('can', i + 3), rough=.3), mat('cap', rgb(PAL[i % 12][0]), .4)), lab=3)
def bottle(i): r, h, n = [(.037, .3, .014), (.036, .29, .013), (.044, .27, .016), (.04, .31, .012)][i % 4]; g = mat('gl', rgb(GLASS[i % 7]), .08); return lathe([(.001, 0, 0), (r * .9, 0, 0), (r, .01, 0), (r, h * .2, 1), (r, h * .5, 0), (r * .97, h * .6, 0), (r * .6, h * .72, 0), (n, h * .8, 0), (n, h * .86, 2), (n * 1.1, h, 2), (.001, h, 2)], (g, mat('wl', img=label('can', i + 9), rough=.6), mat('foil', rgb(['#8a1420', '#c9a24a', '#161618', '#1c3a6a'][i % 4]), .35)), lab=3)
def milk(i): return box(.075, .2 + .02 * (i % 2), .075, mat('p', img=label('pack', i + 4), rough=.4), mat('ps', (.8, .8, .78), .5))
def pill(i): return box(.12 + .02 * (i % 3), .065 + .012 * (i % 3), .05, mat('pi', img=label('pill', i), rough=.4), mat('pw', (.85, .86, .87), .45))
def book(i, r): w, h = r.uniform(.022, .05), r.uniform(.21, .31); m = box(w, h, .17, mat('sp', img=label('spine', i), rough=.55), mat('bk', rgb(['#7a1a22', '#1c2f56', '#214a34', '#e8dcc0', '#2a2a2e', '#b8862e', '#d8d4cc', '#5a2f1c', '#c84a2a', '#3a6a8a', '#8a8f5a', '#4a2a52'][i % 12]), .6)); return m
def jumper(i):                                # a pile of folded clothes
    c = [rgb(x) for x in ('#d8d2c4', '#2a3a5a', '#7a2a2a', '#3a4a3a', '#c89a6a', '#1c1c20', '#8a9aa8', '#e8e4da', '#5a4a6a', '#b85a3a')]; V, F, M, U = [], [], [], []; z = 0; mats = [mat('cl%d' % k, c[k], .95) for k in range(10)]; n = 14
    for k in range(6):
        h = .034 + .006 * ((i + k) % 3); o = len(V); w = .125 + .004 * ((i * 3 + k) % 3)
        for a in range(n + 1):
            t = a / n; x = -w + 2 * w * t; e = math.sqrt(max(0, 1 - abs(2 * t - 1) ** 6)); s = .004 * math.sin(t * 9 + k + i)
            for y, zz in ((-.12 + (1 - e) * .02, 0), (-.135 + (1 - e) * .03, .5), (-.12 + (1 - e) * .02, 1), (.1, 1)): V.append((x, y, z + h * (.5 + (zz - .5) * (e * .96)) + s))
        for a in range(n):
            for b in range(3): q = o + a * 4 + b; F.append((q, q + 4, q + 5, q + 1)); M.append((i * 3 + k // 2) % 10); U.append([(0, 0)] * 4)
        z += h
    return mesh('cloth', V, F, U, M, mats, True)

# ---- The bays: for each shelf from the bottom, what is on it: (thing, how many side by side) ---------------------------------------------------------------
def R3(n, k=0, h=None): m = real(n); m = m[k % len(m)] if m else None; return fit(m, h) if h and m else m
def bay(name):
    r = random.Random(3)
    if name == 'goods': return [
        [(R3('multi_cleaner_5_litre', 0), 2), (R3('all_purpose_cleaner'), 3), (R3('drain_cleaner', 0, .19), 2), (R3('bleach_bottle'), 4), (R3('multi_cleaner_bottle'), 4)],
        [(pack(1), 3), (pack(3), 2), (pack(6), 3), (pack(8), 2)],
        [(R3('long_life_food', 1), 4), (R3('russian_food_cans_01', 0, .09), 3), (can(2, True), 4), (R3('long_life_food', 2), 3), (can(7, True), 4), (R3('russian_food_cans_01', 2, .1), 3)],
        [(pack(10), 2), (pack(4), 3), (R3('long_life_food', 3), 4), (pack(7), 3)]]
    if name == 'drinks': return [[(R3('plastic_bottle_gallon'), 3), (milk(1), 4), (milk(3), 4), (milk(6), 4)], [(soda(0), 5), (soda(1), 4), (soda(2), 5), (soda(4), 5)], [(can(0), 5), (can(1), 5), (can(4), 5), (can(9), 6)], [(soda(3), 5), (soda(5), 5), (can(11), 4), (soda(8), 6)]]
    if name == 'wines': return [[(bottle(0), 4), (bottle(3), 4), (bottle(6), 4), (bottle(8), 4)], [(bottle(2), 4), (bottle(9), 4), (bottle(5), 4), (bottle(10), 4)], [(R3('wine_bottles_01', 0), 4), (R3('wine_bottles_01', 1), 4), (R3('wine_bottles_01', 2), 4), (R3('wine_bottles_01', 3), 4)], [(bottle(12), 4), (bottle(1), 4), (bottle(7), 4), (bottle(11), 4)]]
    if name == 'pharm': return [[(pack(8), 2), (R3('medical_box', 0), 1), (R3('leather_cleaner_can'), 4), (pack(20), 3)], [(pill(0), 2), (pill(1), 2), (pill(2), 3), (pill(3), 3)], [(pill(4), 3), (pill(5), 2), (pill(6), 2), (pill(7), 3)], [(pill(8), 2), (R3('multi_cleaner_bottle', 0, .2), 4), (pill(9), 3), (pill(11), 2)]]
    if name == 'parts': return [[(R3('metal_jerrycan', 0, .37), 2), (R3('small_lpg_tank', 0, .37) if os.path.isdir(f'{SRC}/small_lpg_tank') else R3('oil_tin'), 1), (R3('plastic_jerrycan', 0, .32), 2)], [(R3('oil_tin'), 4), (R3('multi_cleaner_5_litre'), 3), (R3('ammo_box', 0, .22), 2), (R3('cleaner_tin_01', 0, .2), 2)], [(R3('spray_paint_bottles', 0), 5), (R3('lubricant_spray'), 6), (R3('spray_paint_bottles', 1), 5), (R3('cleaner_tin_01'), 4)], [(R3('cardboard_box_01', 0, .3), 2), (R3('metal_toolbox', 0, .3), 1), (R3('cardboard_box_01', 0, .24), 2)]]
    if name == 'folded': return [[(jumper(i + k * 2), 1) for i in range(5)] for k in range(4)]
    if name == 'books':
        out = []
        for k in range(4):
            L, x = [], 0
            while x < 1.5: b = book(r.randrange(1000), r); w = dims(b)[1][0] * 2; L.append((b, 1)); x += w + .002
            out.append(L)
        return out
STACK = {'pharm': 3, 'goods': 2, 'drinks': 2, 'parts': 2}
def bake(name):
    sc = reset(); MATS.clear(); MESH.clear(); rows = bay(name); objs = []
    back = bpy.data.materials.new('back'); back.use_nodes = True; next(n for n in back.node_tree.nodes if n.type == 'BSDF_PRINCIPLED').inputs['Base Color'].default_value = (.62, .63, .64, 1) if name in ('goods', 'pharm', 'drinks', 'folded') else (.12, .075, .045, 1) if name in ('wines', 'books') else (.2, .21, .22, 1)
    P = bpy.data.objects.new('back', mesh('back', [(-2, .24, -1), (4, .24, -1), (4, .24, 3), (-2, .24, 3)], [(0, 1, 2, 3)], mats=(back,))); sc.collection.objects.link(P)
    for k in range(-1, 5):                    # (the shelves themselves are real boards in the room; here, for their shade on the goods)
        B = bpy.data.objects.new('s', box(6, .02, .36, back, back)); B.location = (.8, .08, k * ROW - .02); sc.collection.objects.link(B)
    for k, L in enumerate(rows):
        L = [(m, n) for m, n in L if m]; tw = sum((dims(m)[1][0] - dims(m)[0][0]) * n for m, n in L); num = sum(n for _, n in L); gap = max(.0008, (W - tw) / num); x = gap / 2; squeeze = min(1, (W - .0008 * num) / tw); print(name, 'shelf', k, 'full', round(tw / W, 2), 'gap', round(gap, 4))
        for m, n in L:
            lo, hi = dims(m); w, h, d = (hi[0] - lo[0]) * squeeze, hi[2], hi[1] - lo[1]
            for i in range(n):
                missing = R.random() < .06 and name not in ('books', 'folded')
                for deep in range(1 if name in ('books', 'folded') else 3):
                    if deep == 0 and missing: continue
                    for up in range(STACK.get(name, 1) if h < .13 else 1):
                        y = -.1 + d / 2 + deep * (d + .008) + (R.uniform(0, .012) if name != 'books' else R.uniform(0, .02))
                        if y > .22: continue
                        for wrap in (0, W, -W):
                            o = bpy.data.objects.new('i', m); sc.collection.objects.link(o); R2 = random.Random(hash((k, x, deep, up)) & 0xffff); a = R2.uniform(-.09, .09) if name not in ('books', 'folded', 'pharm') else R2.uniform(-.015, .015)
                            o.matrix_world = Matrix.Translation((x + w / 2 + wrap - (lo[0] + hi[0]) / 2, y - (lo[1] + hi[1]) / 2, k * ROW + up * (h + .001))) @ Matrix.Rotation(a, 4, 'Z') @ Matrix.Diagonal((squeeze, 1, 1, 1)); objs.append(o)
                x += w + gap
    cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = 'ORTHO'; cam.data.ortho_scale = H; cam.location = (W / 2, -4, H / 2); cam.rotation_euler = (math.pi / 2, 0, 0)
    sc.cycles.max_bounces = 2; sc.cycles.pixel_filter_type = 'BOX'; sc.render.resolution_y = PX; sc.render.resolution_x = round(PX * W / H); sc.view_settings.view_transform = 'Raw'; sc.render.image_settings.file_format = 'OPEN_EXR'; sc.render.image_settings.color_depth = '32'
    made = {}
    for m in {m for o in bpy.data.objects if o.type == 'MESH' for m in o.data.materials if m}:
        nt = m.node_tree; p = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); made[m] = (nt, p, next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL' and n.is_active_output))
    def source(nt, s):
        if s.is_linked: return s.links[0].from_socket
        n = nt.nodes.new('ShaderNodeRGB'); v = s.default_value; n.outputs[0].default_value = tuple(v) if hasattr(v, '__len__') and len(v) == 4 else (v, v, v, 1); return n.outputs[0]
    def draw(kind, samples):
        for m, (nt, p, out) in made.items():
            e = nt.nodes.new('ShaderNodeEmission')
            if kind == 'col': ao = nt.nodes.new('ShaderNodeAmbientOcclusion'); ao.samples = 8; ao.inputs['Distance'].default_value = .22; nt.links.new(source(nt, p.inputs['Base Color']), ao.inputs['Color']); nt.links.new(ao.outputs['Color'], e.inputs[0])
            elif kind == 'rgh': nt.links.new(source(nt, p.inputs['Roughness']), e.inputs[0])
            else: nt.links.new(source(nt, p.inputs['Normal']) if p.inputs['Normal'].is_linked else nt.nodes.new('ShaderNodeNewGeometry').outputs['Normal'], e.inputs[0])
            nt.links.new(e.outputs[0], out.inputs['Surface'])
        f = f'{TMP}/{kind}.exr'; sc.cycles.samples = samples; sc.render.filepath = f; bpy.ops.render.render(write_still=True)
        im = bpy.data.images.load(f); im.colorspace_settings.name = 'Non-Color'; w, h = im.size; a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(h, w, 4)[::-1, :, :3]
    col, rgh, nor = draw('col', 24), draw('rgh', 8)[..., 0], draw('nor', 12)
    n = np.stack([nor[..., 0], nor[..., 2], np.maximum(-nor[..., 1], .12)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); s = lambda a: Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype('uint8')).resize((PX, PX), Image.LANCZOS)
    s(np.clip(col, 0, 1) ** (1 / 2.2)).save(f'{OUT}/shelf_{name}_diff.webp', quality=84, method=6); s(n * .5 + .5).save(f'{OUT}/shelf_{name}_nor.webp', quality=82, method=6); s(rgh).resize((512, 512)).save(f'{OUT}/shelf_{name}_rough.webp', quality=65, method=6)
    print(name, 'colour', col.reshape(-1, 3).mean(0).round(3), {k: os.path.getsize(f'{OUT}/shelf_{name}_{k}.webp') // 1024 for k in ('diff', 'nor', 'rough')}, 'KB', flush=True)
pictures()
for n in WANT or ['goods', 'drinks', 'wines', 'pharm', 'parts', 'folded', 'books']: bake(n)
