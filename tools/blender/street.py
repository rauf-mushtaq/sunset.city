# Turns photo-scanned street models (Poly Haven, CC0) into pieces light enough for a game to draw in their hundreds, with Blender.
#   python tools/blender/street.py <folder of the downloaded models> <output folder> [names...]        (Python with bpy: Blender 4.4 or later)
# For each piece: the parts wanted are taken from the scan, turned and stood on the ground at the origin (front towards +Z in the game), the mesh is cut down to a
# few hundred triangles or a couple of thousand, and the detail that the cutting lost is baked (Cycles) from the full scan into the piece's normal map, so the
# light still falls on every rivet and plank. Its colour, roughness, metalness and shade maps come from the scan. Out comes one .glb a piece: a Draco mesh, one
# physically based material, WebP textures. src/street.js draws them, instanced.
import bpy, sys, os, math, tempfile
import numpy as np
from mathutils import Vector, Matrix

SRC, OUT = sys.argv[1], sys.argv[2]
# name: (scan, the parts it is made of, triangles, texture size, how it is turned about the vertical in degrees, its height in metres or None)
PIECES = {
    'bin':      ('metal_trash_can', ['metal_trash_can', 'metal_trash_can_handle_left', 'metal_trash_can_handle_right', 'metal_trash_can_lid'], 1100, 512, 0, 1.0),
    'binrust':  ('metal_trash_can', ['metal_trash_can_rust', 'metal_trash_can_rust_handle_left', 'metal_trash_can_rust_handle_right', 'metal_trash_can_rust_lid'], 1100, 512, 0, 1.0),
    'trashbag': ('trashbag', None, 420, 512, 0, 0.62),
    'cabinet':  ('utility_box_01', None, 420, 512, 0, 1.35),
    'cabinet2': ('utility_box_02', None, 520, 512, 0, 1.3),
    'planter':  ('planter_box_01', None, 700, 512, 0, 0.55),
    'cafe':     ('outdoor_table_chair_set_01', None, 1800, 512, 0, None),
    'manhole':  ('water_manhole_cover', None, 480, 512, 0, None),
}
want = sys.argv[3:] or [*PIECES, 'lamp', 'signal']

def bounds(o):
    p = np.empty(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get('co', p); p = p.reshape(-1, 3); return p.min(0), p.max(0), p
def tris(o): return sum(len(f.vertices) - 2 for f in o.data.polygons)
def only(o):
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o

def lid_on(can, lid):
    # The scan has the lid leaning against the can: lay it flat (its thinnest direction made the vertical) and put it on top.
    lo, hi, _ = bounds(can); _, _, p = bounds(lid); c = p.mean(0); w, v = np.linalg.eigh(np.cov((p - c).T)); n = Vector(v[:, 0])
    h = (p - c) @ v[:, 0]; n = n if h.max() > -h.min() else -n      # (the handle's side up: the side the points reach further out to)
    R = n.rotation_difference(Vector((0, 0, 1))).to_matrix().to_4x4()
    lid.data.transform(R @ Matrix.Translation(-Vector(c))); l2, h2, _ = bounds(lid)
    lid.data.transform(Matrix.Translation(Vector(((lo[0] + hi[0]) / 2 - (l2[0] + h2[0]) / 2, (lo[1] + hi[1]) / 2 - (l2[1] + h2[1]) / 2, hi[2] - 0.045 - l2[2]))))

def build(name):
    scan, parts, target, size, yaw, height = PIECES[name]
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
    bpy.ops.import_scene.gltf(filepath=f'{SRC}/{scan}/{scan}.gltf')
    obs = [o for o in bpy.data.objects if o.type == 'MESH' and (parts is None or o.name in parts)]
    for o in obs: o.data = o.data.copy(); o.data.transform(o.matrix_world); o.parent = None; o.matrix_world = Matrix()
    for o in list(bpy.data.objects):
        if o not in obs: bpy.data.objects.remove(o)
    lid = next((o for o in obs if o.name.endswith('_lid')), None)
    if lid: lid_on(next(o for o in obs if o.name == parts[0]), lid)
    bpy.ops.object.select_all(action='DESELECT')
    for o in obs: o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]
    if len(obs) > 1: bpy.ops.object.join()
    hi = bpy.context.view_layer.objects.active; hi.name = 'scan'
    a, b, _ = bounds(hi); k = height / (b[2] - a[2]) if height else 1.0
    hi.data.transform(Matrix.Rotation(math.radians(yaw), 4, 'Z') @ Matrix.Scale(k, 4) @ Matrix.Translation(-Vector(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, a[2]))))
    # One material a texture set: parts whose materials show the same pictures are drawn in one go.
    seen = {}; swap = {}
    for i, m in enumerate(hi.data.materials):
        key = tuple(sorted(n.image.filepath for n in m.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image)); swap[i] = seen.setdefault(key, i)
    for f in hi.data.polygons: f.material_index = swap[f.material_index]
    only(hi); bpy.ops.object.material_slot_remove_unused()
    # The light copy.
    lo = hi.copy(); lo.data = hi.data.copy(); lo.name = name; sc.collection.objects.link(lo); only(lo); n0 = tris(lo)
    w = lo.modifiers.new('w', 'WELD'); w.merge_threshold = 0.0004 * k; bpy.ops.object.modifier_apply(modifier='w')
    d = lo.modifiers.new('d', 'DECIMATE'); d.ratio = min(1, target / tris(lo)); d.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier='d')
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(50))
    # Bake: the scan's shape and its own fine normal map together, seen from the light copy.
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 6; sc.cycles.use_denoising = False
    B = sc.render.bake; B.use_selected_to_active = True; B.cage_extrusion = 0.02 * k; B.max_ray_distance = 0.06 * k; B.margin = 6
    baked = []
    for i, m0 in enumerate(list(lo.data.materials)):
        m = m0.copy(); m.name = f'{name}{i or ""}'; lo.data.materials[i] = m; nt = m.node_tree
        img = bpy.data.images.new(f'{name}{i or ""}_nor', size, size, alpha=False); img.colorspace_settings.name = 'Non-Color'; img.generated_color = (.5, .5, 1, 1)
        t = nt.nodes.new('ShaderNodeTexImage'); t.image = img; t.name = 'BAKE'; nt.nodes.active = t; baked.append((m, t, img))
    bpy.ops.object.select_all(action='DESELECT'); hi.select_set(True); lo.select_set(True); bpy.context.view_layer.objects.active = lo
    bpy.ops.object.bake(type='NORMAL', normal_space='TANGENT')
    for m, t, img in baked:
        nt = m.node_tree; nm = next(n for n in nt.nodes if n.type == 'NORMAL_MAP'); nt.links.new(t.outputs[0], nm.inputs['Color'])
    bpy.data.objects.remove(hi)
    for im in list(bpy.data.images):
        if im.size[0] > size: im.scale(size, size)
    only(lo); os.makedirs(OUT, exist_ok=True); f = f'{OUT}/{name}.glb'
    bpy.ops.export_scene.gltf(filepath=f, export_format='GLB', use_selection=True, export_image_format='WEBP', export_image_quality=80, export_draco_mesh_compression_enable=True, export_draco_mesh_compression_level=7, export_draco_position_quantization=12, export_draco_normal_quantization=9, export_draco_texcoord_quantization=12, export_animations=False, export_yup=True)
    a, b, _ = bounds(lo); print(f'PIECE {name}: {n0} -> {tris(lo)} triangles, {len(lo.data.materials)} materials, {os.path.getsize(f) // 1024} KB, {[round(float(v), 2) for v in b - a]} m')

# The street lamp and the traffic light have no free scan: they are modelled here, at their real sizes, as they are made (a flanged, tapering steel pole with its
# anchor bolts and hand hole, a drawn arm, a cast lantern with its lens; a signal head with three visors, a door seam and a backplate).
# (Blender's axes: +X across, -Y is +Z in the game, Z up. The lamp's lens is where the game hangs its light: 8.3 m up, 2.9 m out.)
def mesh(name, fn, *a, **k):
    getattr(bpy.ops.mesh, 'primitive_' + fn)(*a, **k); o = bpy.context.active_object; o.name = name; return o
def tube(points, radii, sides=14):
    c = bpy.data.curves.new('t', 'CURVE'); c.dimensions = '3D'; c.bevel_depth = 1; c.bevel_resolution = sides // 4 - 1; c.use_fill_caps = True; c.resolution_u = 3
    s = c.splines.new('NURBS'); s.points.add(len(points) - 1); s.use_endpoint_u = True; s.order_u = 3
    for p, q, r in zip(s.points, points, radii): p.co = (*q, 1); p.radius = r
    o = bpy.data.objects.new('t', c); bpy.context.scene.collection.objects.link(o); only(o); bpy.ops.object.convert(target='MESH'); return bpy.context.active_object
def paint(o, col, rough, metal):
    m = bpy.data.materials.get(str((col, rough, metal)))
    if not m: m = bpy.data.materials.new(str((col, rough, metal))); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (*col, 1); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    o.data.materials.clear(); o.data.materials.append(m); return o
def soften(o, w, seg=2):
    only(o); m = o.modifiers.new('b', 'BEVEL'); m.width = w; m.segments = seg; m.limit_method = 'ANGLE'; m.angle_limit = math.radians(40); bpy.ops.object.modifier_apply(modifier='b'); return o
def finish(name, obs):
    bpy.ops.object.select_all(action='DESELECT')
    for o in obs: o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]; bpy.ops.object.join(); o = bpy.context.active_object; o.name = name
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True); bpy.ops.object.shade_smooth_by_angle(angle=math.radians(38))
    os.makedirs(OUT, exist_ok=True); f = f'{OUT}/{name}.glb'
    bpy.ops.export_scene.gltf(filepath=f, export_format='GLB', use_selection=True, export_draco_mesh_compression_enable=True, export_draco_mesh_compression_level=7, export_draco_position_quantization=14, export_animations=False, export_yup=True)
    a, b, _ = bounds(o); print(f'PIECE {name}: {tris(o)} triangles, {len(o.data.materials)} materials, {os.path.getsize(f) // 1024} KB, {[round(float(v), 2) for v in b - a]} m')
STEEL, DARK, CAST = ((.34, .35, .36), .42, .85), ((.05, .052, .055), .5, .3), ((.42, .43, .44), .38, .7)
def lamp():
    bpy.ops.wm.read_factory_settings(use_empty=True); obs = []
    obs.append(paint(tube([(0, 0, .02), (0, 0, 3), (0, 0, 6), (0, 0, 8.2)], [.135, .115, .092, .075], 12), *STEEL))
    obs.append(paint(soften(mesh('flange', 'cylinder_add', vertices=8, radius=.27, depth=.045, location=(0, 0, .0225), rotation=(0, 0, math.pi / 8)), .008), *STEEL))
    obs.append(paint(mesh('collar', 'cone_add', vertices=16, radius1=.19, radius2=.135, depth=.16, location=(0, 0, .12)), *STEEL))
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2; x, y = .2 * math.cos(a), .2 * math.sin(a)
        obs.append(paint(mesh('nut', 'cylinder_add', vertices=6, radius=.032, depth=.03, location=(x, y, .06)), *CAST)); obs.append(paint(mesh('bolt', 'cylinder_add', vertices=8, radius=.016, depth=.09, location=(x, y, .08)), *CAST))
    obs.append(paint(soften(mesh('hatch', 'cube_add', size=1, location=(0, -.128, .75), scale=(.1, .02, .26)), .006), *CAST))
    obs.append(paint(tube([(0, 0, 7.55), (0, -.06, 8.35), (0, -.9, 8.62), (0, -2.45, 8.52)], [.055, .052, .046, .034], 8), *STEEL))                    # the arm, and the clamp it is held by
    obs.append(paint(mesh('clamp', 'cylinder_add', vertices=14, radius=.1, depth=.3, location=(0, 0, 7.75)), *CAST))
    h = mesh('lantern', 'uv_sphere_add', segments=16, ring_count=8, radius=1, location=(0, -2.86, 8.44), scale=(.17, .44, .13)); only(h); bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    for v in h.data.vertices:                                                                 # (flat underneath, and narrower towards the arm)
        if v.co.z < -.05: v.co.z = -.05
        if v.co.y > 0: v.co.x *= 1 - .45 * min(1, v.co.y / .44)
    obs.append(paint(h, *CAST))
    obs.append(paint(soften(mesh('cell', 'cylinder_add', vertices=10, radius=.035, depth=.07, location=(0, -2.72, 8.6)), .006), *DARK))                        # the light sensor on top
    finish('lamp', obs)
def signal():
    bpy.ops.wm.read_factory_settings(use_empty=True); obs = []                                # (the lamps face +X, 0.17 m out from the middle, 0.31 m apart: city.js)
    for k in (-1, 0, 1):
        z = k * .31
        obs.append(paint(soften(mesh('section', 'cube_add', size=1, location=(0, 0, z), scale=(.24, .34, .3)), .02, 1), *DARK))
        obs.append(paint(mesh('ring', 'torus_add', major_radius=.135, minor_radius=.014, major_segments=14, minor_segments=4, location=(.125, 0, z), rotation=(0, math.pi / 2, 0)), *DARK))
        v = mesh('visor', 'cylinder_add', vertices=14, radius=.142, depth=.24, end_fill_type='NOTHING', location=(.24, 0, z), rotation=(0, math.pi / 2, 0)); only(v); bpy.ops.object.transform_apply(location=False)
        import bmesh
        b = bmesh.new(); b.from_mesh(v.data); bmesh.ops.delete(b, geom=[f for f in b.faces if f.calc_center_median().z < -.075], context='FACES')
        for q in b.verts:
            if q.co.x > 0: q.co.x -= max(0, .06 - q.co.z) * .55                                # (cut back below, like the real ones)
        b.to_mesh(v.data); b.free(); m = v.modifiers.new('s', 'SOLIDIFY'); m.thickness = .006; bpy.ops.object.modifier_apply(modifier='s'); obs.append(paint(v, *DARK))
    obs.append(paint(soften(mesh('plate', 'cube_add', size=1, location=(-.03, 0, 0), scale=(.012, .56, 1.16)), .004, 1), *DARK))
    obs.append(paint(mesh('hanger', 'cylinder_add', vertices=10, radius=.03, depth=.3, location=(-.04, 0, .6)), *STEEL))
    finish('signal', obs)
for n in want: {'lamp': lamp, 'signal': signal}.get(n, lambda n=n: build(n))()
