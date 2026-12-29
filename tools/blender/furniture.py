# The furniture of the rooms you walk into: real modelled and photo-scanned things (Poly Haven, CC0), made ready for the game in Blender. Each is joined into one
# piece, stood with its feet on the floor and its middle at the origin (hanging things: their top at the origin), thinned to what a room needs with its relief kept
# in the normal map, its pictures made smaller and packed (colour, normal, and shade + roughness + metal in one), and written as assets/rooms/<name>.glb.
#   python tools/blender/furniture.py <folder of downloaded models> <output folder> [names...]      (Python with bpy and Pillow; then gltf-transform draco)
import bpy, sys, os, re, math, json, shutil, tempfile
from PIL import Image
from mathutils import Vector, Matrix
SRC, OUT = sys.argv[1], sys.argv[2]; WANT = sys.argv[3:]
# name: (triangles, texture size[, options])      from: the downloaded model it is part of; keep, drop: the parts of it whose names have these in them; hang: hangs from the ceiling; wall: its back is on a wall (origin at the middle of its back); size: metres along its longest side; turn: degrees
T = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'furniture.json')))

def load(name, px):
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    for c in (bpy.data.meshes, bpy.data.materials, bpy.data.images): [c.remove(x) for x in list(c)]
    # (its pictures made smaller first: a copy of the model's folder)
    d = tempfile.mkdtemp()
    for r, _, fs in os.walk(f'{SRC}/{name}'):
        to = os.path.join(d, os.path.relpath(r, f'{SRC}/{name}')); os.makedirs(to, exist_ok=True)
        for f in fs:
            if f.lower().endswith(('.jpg', '.png')): im = Image.open(f'{r}/{f}'); im = im if im.mode in ('RGB', 'RGBA') else im.convert('RGB'); im.thumbnail((px, px), Image.LANCZOS); im.save(f'{to}/{f}', quality=94)
            else: shutil.copy(f'{r}/{f}', to)
    bpy.ops.import_scene.gltf(filepath=f'{d}/{name}.gltf'); shutil.rmtree(d)
    ms = [o for o in bpy.data.objects if o.type == 'MESH']
    for o in ms: o.data = o.data.copy(); o.data.transform(o.matrix_world); o.parent = None; o.matrix_world = Matrix.Identity(4)
    for o in list(bpy.data.objects):
        if o.type != 'MESH': bpy.data.objects.remove(o)
    return ms
def tris(o): return sum(len(p.vertices) - 2 for p in o.data.polygons)
def one(name, n, px, opt):
    ms = load(opt.get('from', name), px)
    if 'keep' in opt: ms2 = [o for o in ms if any(k in o.name for k in opt['keep'])]; [bpy.data.objects.remove(o) for o in ms if o not in ms2]; ms = ms2
    if 'drop' in opt: bad = [o for o in ms if any(k in o.name for k in opt['drop'])]; ms = [o for o in ms if o not in bad]; [bpy.data.objects.remove(o) for o in bad]
    bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in ms]; bpy.context.view_layer.objects.active = ms[0]
    if len(ms) > 1: bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active; o.name = o.data.name = name
    if tris(o) > n * 1.1:
        bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=.0002); bpy.ops.object.mode_set(mode='OBJECT')
        m = o.modifiers.new('d', 'DECIMATE'); m.ratio = n / tris(o); m.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier='d')
    o.data.transform(Matrix.Rotation(math.radians(opt.get('turn', 0)), 4, 'Z'))
    V = [v.co for v in o.data.vertices]; lo = Vector([min(v[i] for v in V) for i in range(3)]); hi = Vector([max(v[i] for v in V) for i in range(3)])
    s = opt['size'] / max(hi - lo) if 'size' in opt else 1; at = Vector(((lo.x + hi.x) / 2, hi.y if opt.get('wall') else (lo.y + hi.y) / 2, hi.z if opt.get('hang') else (lo.z + hi.z) / 2 if opt.get('wall') else lo.z))
    o.data.transform(Matrix.Scale(s, 4) @ Matrix.Translation(-at)); bpy.ops.object.shade_auto_smooth(angle=math.radians(40)) if opt.get('sharp') else None
    f = f'{OUT}/{name}.glb'
    bpy.ops.export_scene.gltf(filepath=f, export_format='GLB', use_selection=True, export_image_format='WEBP', export_image_quality=80, export_animations=False, export_yup=True, export_tangents=False)
    d = (hi - lo) * s; js = open(SIZES).read(); line = f'  {name}: [{d.x:.3g}, {d.z:.3g}, {d.y:.3g}],'; js = re.sub(rf'\n  {name}: .*', '', js).replace('export const SIZE = {', 'export const SIZE = {\n' + line); open(SIZES, 'w').write(js)      # (and its size for the game)
    print(f'{name}: {tris(o)} triangles, {len(o.data.materials)} materials, {d.x:.2f} wide {d.y:.2f} deep {d.z:.2f} high, {os.path.getsize(f) // 1024} KB', flush=True)
SIZES = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../src/furnkit.js')
os.makedirs(OUT, exist_ok=True)
for name, q in T.items():
    if WANT and name not in WANT: continue
    try: one(name, q[0], q[1], q[2] if len(q) > 2 else {})
    except Exception as e: print(name, 'FAILED', repr(e)[:200], flush=True)
