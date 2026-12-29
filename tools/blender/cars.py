# Makes real, modelled cars (Sketchfab, CC Attribution: see CARS and assets/CREDITS.md) into the traffic and the police of the web game, with Blender.
#   python tools/blender/cars.py <folder of the downloaded models, one folder each> <output folder> [names]        (Python with bpy: Blender 4.4 or later)
# Every car comes out in the same parts, front towards +Z (glTF), standing on the ground, its middle at 0: body (the painted panels), trim (bumpers, grille, sills,
# plates), inside (seats, dashboard, steering wheel), glass, lens (over the lamps), tail and head (the lamps), one wheel at the origin, bar_l and bar_r (a police
# car's two halves of light), and far: the whole car again in about a thousand triangles with its colours in the vertices, for the ones down the road.
# The parts that all the cars of this maker share the pictures of (tyres, lamps, interiors, undersides) are moved on to one sheet, so a street full of different cars
# is drawn with one set of materials (then: npx @gltf-transform/cli draco street.glb street.glb --quantize-position 14 --quantize-texcoord 13 --quantize-normal 9): street.glb (all the cars), street_col.webp, street_orm.webp (the sheet), <name>_col.webp (a livery), street.json (the numbers).
import bpy, bmesh, sys, os, re, json, math
import numpy as np
from PIL import Image
from mathutils import Matrix, Vector
SRC, OUT = sys.argv[1], sys.argv[2]; os.makedirs(OUT, exist_ok=True)
CARS = {   # name in the game: (folder, scale, has its own livery)
    'saloon': ('trinity', 1.0), 'suv': ('urban', 1.04), 'hatch': ('ace11', 1.0), 'van': ('conquer', 1.03), 'truck': ('lct', 1.2),
    'saloon2': ('kiri10', 1.0), 'saloon3': ('carter98', 1.0), 'hatch2': ('sigil', 1.0), 'mini': ('compact', 1.0), 'taxi': ('taxi', 1.0), 'muscle': ('phoenix', 1.0), 'wedge': ('cheetah', 1.0), 'panelvan': ('shvan', 1.0),
    'cruiser': ('murphy_cop', 1.02), 'police4x4': ('urban_cop', 1.06),
    'bus': ('packcivil', 1.1),
}
# The sheet: what goes where (left, top, size), in a picture 3072 x 2048.
SW, SH = 3072, 2048; DARK = (2830, 1550, 200)
CELL = {'RB1c_Tire_1k': (0, 0, 1024), 'UCB_Lights_and_Glass_Transperent': (1024, 0, 1024), 'UCB_Lights_and_Glass': (1024, 0, 1024), 'UCB_Interiors_2': (0, 1024, 1024), 'UCB_BOTTOM_LT': (2048, 0, 1024),
        'UCB_BOTTOM': (1024, 1024, 512), 'UCB_BOTTOM_GT': (1536, 1024, 512), 'RO1a_Tire': (1024, 1536, 512), 'UCB_Interior_Trim': (1536, 1536, 512),
        'UCB_Interiors_1': (2048, 1024, 512), 'Numberplates_Misk_U': (2560, 1024, 512), 'optics_tex': (2048, 1536, 512), 'UCB_GenMaskTrim': (2560, 1536, 256)}
col = Image.new('RGB', (SW, SH), (20, 20, 20)); orm = Image.new('RGB', (SW, SH), (255, 170, 0)); have = set(); META = {}; pics = {}

def image_of(m):
    """the base colour picture of a material (its file) and its plain colour"""
    p = next((n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None) if m.use_nodes else None
    if not p: return None, (.5, .5, .5)
    s = p.inputs['Base Color']; seen = [s]
    while seen:
        q = seen.pop()
        for l in q.links:
            n = l.from_node
            if n.type == 'TEX_IMAGE': return os.path.basename(bpy.path.abspath(n.image.filepath)), (1, 1, 1)
            seen += [i for i in n.inputs if i.type == 'RGBA']
    return None, tuple(s.default_value[:3])
def mr_of(m):
    for n in m.node_tree.nodes:
        if n.type == 'SEPARATE_COLOR' and n.inputs[0].links and n.inputs[0].links[0].from_node.type == 'TEX_IMAGE': return os.path.basename(bpy.path.abspath(n.inputs[0].links[0].from_node.image.filepath))
def cell_of(f): return re.sub(r'_baseColor\.\w+$', '', f) if f else None
def put(tex, m, f):
    k = cell_of(f)
    if k not in CELL or CELL[k][:2] in have: return
    x, y, s = CELL[k]; have.add(CELL[k][:2]); a = Image.open(f'{tex}/{f}')
    if 'A' in a.getbands(): a = a.convert('RGBA'); b = Image.new('RGBA', a.size, (24, 24, 26, 255) if 'Number' not in k else (200, 200, 200, 255)); b.alpha_composite(a); a = b
    a = a.convert('RGB').resize((s, s), Image.LANCZOS)
    if 'BOTTOM' in k: g = np.asarray(a, np.float32); a = Image.fromarray(((g * .35 + g.mean(2, keepdims=True) * .65) * .5).astype(np.uint8))          # (undersides and wheel arches: in the dark, and not brown)
    col.paste(a, (x, y)); g = mr_of(m)
    if g: orm.paste(Image.open(f'{tex}/{g}').convert('RGB').resize((s, s), Image.LANCZOS), (x, y))
def pixels(p):
    if p not in pics: a = np.asarray(Image.open(p).convert('RGB').resize((512, 512)), np.float32) / 255; pics[p] = np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4)
    return pics[p]

def turned(q): r = np.where(np.asarray(q.convert('L')).max(1) > 128)[0]; return int(r[0] + r[-1] + 1 - q.height)          # (how far to move a flipped piece for its lettering to stay where it was)
def only(o): bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
def join(obs, name):
    if not obs: return None
    bpy.ops.object.select_all(action='DESELECT')
    for o in obs: o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]
    if len(obs) > 1: bpy.ops.object.join()
    o = bpy.context.active_object; o.name = name; return o
def tris(o): return sum(len(p.vertices) - 2 for p in o.data.polygons)
def lighten(o, n, smooth=40):
    t = tris(o)
    if t <= n: return o
    only(o); w = o.modifiers.new('w', 'WELD'); w.merge_threshold = .0004; bpy.ops.object.modifier_apply(modifier='w'); m = o.modifiers.new('d', 'DECIMATE'); m.ratio = n / tris(o); m.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier='d')
    if o.data.has_custom_normals: bpy.ops.mesh.customdata_custom_splitnormals_clear()
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(smooth)); return o
def copy(o): c = o.copy(); c.data = o.data.copy(); bpy.context.scene.collection.objects.link(c); return c
def box(o): v = np.array([tuple(o.matrix_world @ x.co) for x in o.data.vertices]); return v.min(0), v.max(0)
def to_sheet(o, tex):
    """move its pictures' coordinates on to the sheet"""
    me = o.data; uv = me.uv_layers.active.data; bad = 0
    for p in me.polygons:
        m = me.materials[p.material_index]; f, _ = image_of(m); k = cell_of(f); put(tex, m, f); q = [uv[l].uv.copy() for l in p.loop_indices]
        ou, ov = math.floor(sum(a.x for a in q) / len(q)), math.floor(sum(a.y for a in q) / len(q))
        if k not in CELL: x, y, s = DARK; q = [Vector((.5, .5))] * len(q); ou = ov = 0; missing.add((k, m.name))          # (no picture of its own: plain dark plastic)
        else: x, y, s = CELL[k]
        for l, a in zip(p.loop_indices, q):
            u, v = a.x - ou, a.y - ov
            if not (-.02 < u < 1.02 and -.02 < v < 1.02): bad += 1
            u, v = min(max(u, .002), .998), min(max(v, .002), .998); uv[l].uv = ((x + u * s) / SW, 1 - (y + (1 - v) * s) / SH)
    return bad
def white_corner(o):
    """a livery's picture has places the car does not use: the middle of one (it is made white), for everything on the far car that has its colour in its corners"""
    used = np.zeros((66, 66), bool); uv = o.data.uv_layers.active.data
    for p in o.data.polygons:
        q = np.array([tuple(uv[l].uv) for l in p.loop_indices]) % 1.0; a, b = (q.min(0) * 64).astype(int), (q.max(0) * 64).astype(int) + 1; used[max(a[1] - 1, 0):b[1] + 1, max(a[0] - 1, 0):b[0] + 1] = True
    y, x = np.argwhere(~used[:64, :64])[0]; return (x + .5) / 64, (y + .5) / 64
def painted(o, tex, plain=None, livery=False, white=(0, 0)):
    """for the far one: the colour of each face from its picture into its corners; a livery keeps its picture (its coordinates stay) and everything else points at white"""
    me = o.data; uv = me.uv_layers.active.data; a = me.color_attributes.new('Col', 'FLOAT_COLOR', 'CORNER'); me.color_attributes.active_color = a
    for p in me.polygons:
        if plain: c = plain
        else:
            f, c = image_of(me.materials[p.material_index])
            if f: im = pixels(f'{tex}/{f}'); u = sum(uv[l].uv.x for l in p.loop_indices) / len(p.loop_indices); v = sum(uv[l].uv.y for l in p.loop_indices) / len(p.loop_indices); c = im[int((1 - v % 1) * 511.9), int(u % 1 * 511.9)]
        for l in p.loop_indices: a.data[l].color = (*[float(x) for x in c], 1); uv[l].uv = uv[l].uv if livery else white
    return o

def build(name):
    folder, scale = CARS[name]; tex = f'{SRC}/{folder}/textures'; global missing; missing = set()
    for o in list(bpy.data.objects):
        if not o.name.startswith('OUT_'): bpy.data.objects.remove(o)
    bpy.ops.import_scene.gltf(filepath=f'{SRC}/{folder}/scene.gltf'); obs = [o for o in bpy.data.objects if o.type == 'MESH' and not o.name.startswith('OUT_')]
    if name == 'bus': obs = [o for o in obs if o.name.lower().startswith('citybus')]
    for o in obs: M = o.matrix_world.copy(); o.parent = None; o.data = o.data.copy(); o.data.transform(M); o.matrix_world = Matrix()
    for o in obs:                                                                                   # (one set of coordinates, called the same on every part, or joining mixes them up)
        U = o.data.uv_layers
        while len(U) > 1: U.remove(U[-1])
        if len(U): U[0].name = 'UVMap'
        else: U.new(name='UVMap')
    # Turned so its front is towards -Y (glTF's +Z), on the ground, its middle at 0. (This maker's cars look along +X; the bus stands anywhere: along its length.)
    if name == 'bus':
        b = max(obs, key=lambda o: len(o.data.vertices)); v = np.array([tuple(x.co) for x in b.data.vertices])[:, :2]; c = v.mean(0); w, e = np.linalg.eigh(np.cov((v - c).T)); d = e[:, 1]
        sign = next(o for o in obs if o.name.endswith('glass_0.001')); s = np.array([tuple(x.co) for x in sign.data.vertices])[:, :2].mean(0) - c; d = d if d @ s > 0 else -d; R = Matrix.Rotation(-math.pi / 2 - math.atan2(d[1], d[0]), 4, 'Z')
    else: R = Matrix.Rotation(-math.pi / 2, 4, 'Z')
    for o in obs: o.data.transform(Matrix.Scale(scale, 4) @ R)
    P = {k: [] for k in ('body', 'trim', 'inside', 'glass', 'lens', 'tail', 'head', 'wheel', 'bar')}
    if name == 'bus':
        for o in list(obs):
            if re.search(r'decals|glass_0\.001', o.name): bpy.data.objects.remove(o); obs.remove(o)
        b = max(obs, key=lambda o: len(o.data.vertices)); only(b); w = b.modifiers.new('w', 'WELD'); w.merge_threshold = .0005; bpy.ops.object.modifier_apply(modifier='w'); bpy.ops.mesh.separate(type='LOOSE'); bits = [o for o in bpy.context.selected_objects]
        rest = []
        if os.environ.get('DEBUG'):
            for o in bits: a, b = box(o); print('BIT', len(o.data.vertices), a.round(2), (b - a).round(2))
        for o in bits:                                                                             # (a wheel: round, as high as it is long, on the ground, thin)
            lo, hi = box(o); s = hi - lo
            (P['wheel'] if lo[2] < .35 and hi[2] < 1.15 and s[0] < .8 and abs(s[1] - s[2]) < .12 and s[1] > .12 else rest).append(o)
        P['body'] = rest
        for o in obs:
            if o in bits: continue
            my = (min(box(b)[0][1] for b in rest) + max(box(b)[1][1] for b in rest)) / 2
            if 'optics' in o.name:
                only(o); bpy.ops.mesh.separate(type='LOOSE')
                for q in bpy.context.selected_objects: lo, hi = box(q); (P['tail'] if (lo[1] + hi[1]) / 2 > my else P['head']).append(q)
            else: P['glass'].append(o)
    else:
        for o in obs:
            n = o.name; mt = o.data.materials[0].name; low = re.split(r'_(?:ucb|rb1c|ro1a|carbadges|numberplates)', n.lower())[0]
            if re.search(r'badge|enginebay|hood_inner|suspension|calip', low): bpy.data.objects.remove(o); continue
            if 'lightbar' in low and 'Lights_and_Glass' in mt: k = 'bar'
            elif 'steering' in low or 'interior' in low: k = 'inside'
            elif 'Tire' in mt: k = 'wheel'
            elif 'Transperent' in mt: k = 'lens' if re.search(r'light|blinker|lamp|reverse', low) else 'glass'
            elif re.search(r'brakelight|taillight|backlight', low): k = 'tail'
            elif 'headlight' in low and 'Body' not in mt: k = 'head'          # (the painted covers of lamps that fold away are bodywork)
            elif re.search(r'body', mt, re.I): k = 'body'
            else: k = 'trim'
            P[k].append(o)
    lo = np.min([box(o)[0] for k in ('body', 'trim') for o in P[k]], 0); hi = np.max([box(o)[1] for k in ('body', 'trim') for o in P[k]], 0); g = min(box(o)[0][2] for o in P['wheel'])
    mid = Vector((-(lo[0] + hi[0]) / 2 if name == 'bus' else 0, -(lo[1] + hi[1]) / 2, -g))
    if name != 'bus': mid.x = -float(np.mean([(box(o)[0][0] + box(o)[1][0]) / 2 for o in P['wheel']]))
    for k in P:
        for o in P[k]: o.data.transform(Matrix.Translation(mid))
    # The wheels: where each one is, and one of them (the left front) kept, at the origin.
    W = {}
    for o in P['wheel']:
        a, b = box(o); c = (a + b) / 2; W.setdefault((c[0] > 0, c[1] < 0), []).append(o)
    at = {}
    for k, L in W.items(): a = np.min([box(o)[0] for o in L], 0); b = np.max([box(o)[1] for o in L], 0); at[k] = (a, b)
    fl = at[(True, True)]; wr = float((fl[1][2] - fl[0][2]) / 2); half = float((fl[1][0] - fl[0][0]) / 2)
    wheels = []
    for front in (True, False):
        for left in (False, True): a, b = at[(left, front)]; c = (a + b) / 2; out = max(abs(a[0]), abs(b[0])); wheels.append([round((out - half) * (1 if left else -1), 3), round(-float(c[1]), 3), front])
    keep = join(W[(True, True)], 'wheel'); keep.data.transform(Matrix.Translation(Vector((-float(fl[0][0] + fl[1][0]) / 2, -float(fl[0][1] + fl[1][1]) / 2, -float(fl[0][2] + fl[1][2]) / 2))))
    for k, L in W.items():
        if k != (True, True):
            for o in L: bpy.data.objects.remove(o)
    P['wheel'] = [keep]
    sw = next((np.mean(box(o), 0) for o in P['inside'] if 'steering' in o.name.lower()), None)          # (the middle of the steering wheel)
    livery = bool(image_of(P['body'][0].data.materials[0])[0]); parts = {}
    for k in ('body', 'trim', 'inside', 'glass', 'lens', 'tail', 'head', 'wheel'):
        if P[k]: parts[k] = join(P[k], k)
    if name == 'bus' and 'inside' in parts: del parts['inside']
    # The numbers: the driver's eyes (behind and above the steering wheel), the lamps, the light bar.
    L, Hh = float(hi[1] - lo[1]), float(hi[2] - g); bv = np.array([tuple(x.co) for x in parts['body'].data.vertices]); track = max(abs(w[0]) for w in wheels) + half
    mt = {'wheels': wheels, 'wr': round(wr, 3), 'len': round(L, 3), 'width': round(float(track) * 2 + .06, 3), 'high': round(Hh, 3), 'livery': livery}
    r = lambda o: [round(float(x), 3) for x in ((lambda a, b: [max(abs(a[0]), abs(b[0])) * .82, (a[2] + b[2]) / 2, -(a[1] if o == 'head' else b[1])])(*box(parts[o])))]
    if 'tail' in parts: mt['tail'] = r('tail')
    if 'head' in parts: mt['head'] = r('head')
    if P['bar']:
        b = join(P['bar'], 'bar'); a, c = box(b); mt['bar'] = [round(float(a[2] + c[2]) / 2, 3), round(-float(a[1] + c[1]) / 2, 3), round(float(c[0] - a[0]) / 2, 3)]
        for side, keepit in (('bar_l', lambda x: x > 0), ('bar_r', lambda x: x <= 0)):
            o = copy(b); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm, geom=[f for f in bm.faces if not keepit(f.calc_center_median().x)], context='FACES'); bm.to_mesh(o.data); bm.free(); parts[side] = o
        bpy.data.objects.remove(b)
    mt['eye'] = [.72, 1.95, round(L / 2 - 1.15, 3)] if sw is None else [round(abs(float(sw[0])), 3), round(float(sw[2]) + .33, 3), round(float(-sw[1]) - .52, 3)]          # (half a metre behind it and a third above)
    zc = mt['eye'][2]; top = bv[(np.abs(bv[:, 0]) < .45) & (np.abs(-bv[:, 1] - zc) < .35)]; mt['roof'] = round(float(top[:, 2].max()) if len(top) else Hh, 3); mt['clear'] = round(float(np.percentile(bv[:, 2], 2)), 3)
    # The far one, before the pictures move: the body in most of its triangles, the wheels as drums, glass dark.
    far = []; white = white_corner(parts['body']) if livery else (0, 0)
    f = lighten(copy(parts['body']), 760 if name != 'bus' else 900, 50); far.append(painted(f, tex, (1, 1, 1), livery))
    if 'trim' in parts: far.append(painted(lighten(copy(parts['trim']), 260, 50), tex, white=white))
    far.append(painted(lighten(copy(parts['glass']), 110, 50), tex, (.012, .014, .017), white=white))
    for x, z, _ in wheels: o = copy(parts['wheel']); lighten(o, 74, 50); o.data.transform(Matrix.Rotation(0 if x > 0 else math.pi, 4, 'Z')); o.data.transform(Matrix.Translation(Vector((x, -z, wr)))); far.append(painted(o, tex, white=white))
    # The near one, lightened where it does not show.
    lighten(parts['wheel'], 820)
    if 'trim' in parts: lighten(parts['trim'], 2900)
    if 'inside' in parts: lighten(parts['inside'], 1100)
    parts['body'] = lighten(parts['body'], 6200, 38); bad = {}
    for k, o in parts.items():
        if k == 'body' or name == 'bus' and k in ('wheel', 'glass'): continue
        bad[k] = to_sheet(o, tex)
    parts['far'] = join(far, 'far')
    if livery:                                                                                       # (a livery's own pictures; everything on the far one that is not the body points at the white corner)
        m = parts['body'].data.materials[0]; f, _ = image_of(m); a = Image.open(f'{tex}/{f}').convert('RGB').resize((1024, 1024), Image.LANCZOS)
        if name == 'cruiser': q = a.crop((40, 530, 170, 800)); a.paste(q.transpose(Image.FLIP_TOP_BOTTOM), (40, 530 + turned(q)))          # (its bonnet says POLICE back to front, to be read in a mirror: turned round)
        x, y = int(white[0] * 1024), int((1 - white[1]) * 1024); a.paste((255, 255, 255), (x - 8, y - 8, x + 8, y + 8)); a.save(f'{OUT}/{name}_col.webp', quality=84, method=6)
        if name == 'bus':
            Image.open(f'{tex}/{mr_of(m)}').convert('RGB').resize((512, 512), Image.LANCZOS).save(f'{OUT}/bus_orm.webp', quality=74, method=6); Image.open(f"{tex}/{f.replace('baseColor', 'normal')}").convert('RGB').resize((1024, 1024), Image.LANCZOS).save(f'{OUT}/bus_nor.webp', quality=82, method=6)
    for k, o in parts.items():
        o.data.materials.clear(); o.name = f'OUT_{name}__{k}'
        for c in [c.name for c in o.data.color_attributes if k != 'far']: o.data.color_attributes.remove(o.data.color_attributes[c])
    META[name] = mt; print('CAR', name, {k: tris(o) for k, o in parts.items()}, 'off the sheet', {k: v for k, v in bad.items() if v}, missing or '', {k: mt[k] for k in ('len', 'width', 'high', 'wr', 'eye', 'roof', 'clear')}, 'bar' in mt and mt['bar'])
bpy.ops.wm.read_factory_settings(use_empty=True)
for n in (sys.argv[3:] or CARS): build(n)
for o in list(bpy.data.objects):
    if not o.name.startswith('OUT_'): bpy.data.objects.remove(o)
for o in list(bpy.data.objects): o.name = o.name[4:]
bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.gltf(filepath=f'{OUT}/street.glb', export_format='GLB', export_materials='NONE', export_vertex_color='ACTIVE', export_draco_mesh_compression_enable=True, export_draco_mesh_compression_level=7, export_draco_position_quantization=14, export_draco_texcoord_quantization=13, export_animations=False, export_yup=True)
col.save(f'{OUT}/street_col.webp', quality=84, method=6); orm.resize((SW // 2, SH // 2), Image.LANCZOS).save(f'{OUT}/street_orm.webp', quality=76, method=6)
json.dump(META, open(f'{OUT}/street.json', 'w'), separators=(',', ':'))
print({f: os.path.getsize(f'{OUT}/{f}') // 1024 for f in sorted(os.listdir(OUT))}, 'KB', sorted(have))
