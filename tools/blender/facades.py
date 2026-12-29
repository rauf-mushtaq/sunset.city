# Turns scanned, modelled building fronts (Poly Haven, CC0) into the flat maps the city's walls are drawn with, with Blender.
#   python tools/blender/facades.py <folder of the downloaded models> <output folder> [apt] [brick]        (Python with bpy: Blender 4.4 or later)
# A front is sixteen bays, four across and four up, each 4 m by 3.5 m, put together from the kit's wall and window modules. It is then looked at square on and
# drawn (Cycles) five times, not as a picture but as measurements: its own colour (with the soft shade in its corners), the direction its surface faces (the
# normal map, brick by brick), its depth (for the parallax: windows really sit back), its roughness, and where there is glass.
#   front_<name>_col.webp (the glass cut out of it in the alpha), _nor.webp, _dep.webp (white: 3 cm proud of the wall and more; black: 27 cm back), _rgh.webp
import bpy, sys, os, math
import numpy as np
from PIL import Image
SRC, OUT = sys.argv[1], sys.argv[2]; os.makedirs(OUT, exist_ok=True)
W, H, PX, PZ = 4, 4, 512, 448                          # bays, and the pixels of one
FRONTS = {   # scan, the modules used (their left edge and foot in the kit's own layout), which one in each bay, wall material made neutral (so the city can paint it)
    'apt':   ('modular_urban_apartments_facade', [(8, 8), (16, 8), (12, 8)], [[0, 1, 0, 1], [0, 1, 0, 1], [0, 1, 0, 1], [0, 1, 0, 1]], 'plaster'),
    'brick': ('modular_factory_facade', [(4, 8), (0, 8)], [[0, 1, 0, 1]] * 4, None),
}

def bake(name):
    scan, mods, grid, neutral = FRONTS[name]
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
    bpy.ops.import_scene.gltf(filepath=f'{SRC}/{scan}/{scan}.gltf'); src = [o for o in bpy.data.objects if o.type == 'MESH']; dep = bpy.context.evaluated_depsgraph_get()
    from mathutils import Matrix, Vector
    parts = []
    for x0, z0 in mods:
        L = []
        for o in src:
            b = [o.matrix_world @ Vector(c) for c in o.bound_box]; cx = sum(p.x for p in b) / 8; cy = sum(p.y for p in b) / 8; cz = sum(p.z for p in b) / 8
            if x0 < cx < x0 + 3 and z0 < cz < z0 + 3 and cy < 1: L.append(o)
        print(name, (x0, z0), [o.name for o in L]); parts.append(L)
    keep = []
    for j in range(-1, H + 1):                                                                    # (a ring of bays round the sixteen, so the edges join up)
        for i in range(-1, W + 1):
            m = grid[j % H][i % W]; x0, z0 = mods[m]
            T = Matrix.Translation((i * 4, 0, j * 3.5)) @ Matrix.Diagonal((4 / 3, 1, 3.5 / 3, 1)) @ Matrix.Translation((-x0, 0, -z0))
            for o in parts[m]: c = bpy.data.objects.new('bay', o.data); sc.collection.objects.link(c); c.matrix_world = T @ o.matrix_world; keep.append(c)
    for o in src: bpy.data.objects.remove(o)
    cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = 'ORTHO'; cam.data.ortho_scale = W * 4; cam.location = (W * 2, -10, H * 1.75); cam.rotation_euler = (math.pi / 2, 0, 0)
    sc.render.engine = 'CYCLES'; sc.cycles.use_denoising = False; sc.cycles.max_bounces = 0; sc.cycles.pixel_filter_type = 'BOX'; sc.render.resolution_x = W * PX; sc.render.resolution_y = H * PZ; sc.render.film_transparent = False
    sc.view_settings.view_transform = 'Raw'; sc.render.image_settings.file_format = 'OPEN_EXR'; sc.render.image_settings.color_depth = '32'
    mats = {m for o in keep for m in o.data.materials}; made = {}
    for m in mats:
        nt = m.node_tree; p = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); out = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL'); made[m] = (nt, p, out)
    def source(nt, sock):
        if sock.is_linked: return sock.links[0].from_socket
        n = nt.nodes.new('ShaderNodeRGB'); v = sock.default_value; n.outputs[0].default_value = tuple(v) if hasattr(v, '__len__') and len(v) == 4 else (v, v, v, 1); return n.outputs[0]
    def draw(kind, samples):
        for m, (nt, p, out) in made.items():
            e = nt.nodes.new('ShaderNodeEmission'); glass = 'glass' in m.name
            if kind == 'col':
                ao = nt.nodes.new('ShaderNodeAmbientOcclusion'); ao.samples = 6; ao.inputs['Distance'].default_value = .35; nt.links.new(source(nt, p.inputs['Base Color']), ao.inputs['Color']); nt.links.new(ao.outputs['Color'], e.inputs[0])
            elif kind == 'rgh': nt.links.new(source(nt, p.inputs['Roughness']), e.inputs[0])
            elif kind == 'gls': e.inputs[0].default_value = (1, 1, 1, 1) if glass else (0, 0, 0, 1)
            elif kind == 'wal': v = 1 if neutral and neutral in m.name else 0; e.inputs[0].default_value = (v, v, v, 1)
            elif kind == 'nor':
                n = source(nt, p.inputs['Normal']) if p.inputs['Normal'].is_linked and not glass else nt.nodes.new('ShaderNodeNewGeometry').outputs['Normal']; nt.links.new(n, e.inputs[0])
            elif kind == 'dep': g = nt.nodes.new('ShaderNodeNewGeometry'); nt.links.new(g.outputs['Position'], e.inputs[0])
            nt.links.new(e.outputs[0], out.inputs['Surface'])
        f = os.path.join(bpy.app.tempdir, kind + '.exr'); sc.cycles.samples = samples; sc.render.filepath = f; bpy.ops.render.render(write_still=True)
        im = bpy.data.images.load(f); im.colorspace_settings.name = 'Non-Color'; w, h = im.size; a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); return a.reshape(h, w, 4)[::-1, :, :3]
    col, rgh, gls, wal = draw('col', 12), draw('rgh', 6)[..., 0], draw('gls', 6)[..., 0], draw('wal', 6)[..., 0]
    nor, pos = draw('nor', 6), draw('dep', 6)
    # The normals: across the wall, up it, out of it. The tint of the plaster is taken out, its light and dark kept.
    n = np.stack([nor[..., 0], nor[..., 2], np.maximum(-nor[..., 1], .05)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True)
    if neutral:
        l = col.mean(-1); mean = l[wal > .9].mean(); col = col * (1 - wal[..., None]) + (np.minimum(l / mean * .68, .96) * wal)[..., None]
    else: col = col * (.27 / col[gls < .1].mean())
    d = np.clip(1 - (pos[..., 1] + .03) / .3, 0, 1)
    s = lambda a: (np.clip(a, 0, 1) * 255 + .5).astype('uint8'); g = lambda a: s(np.clip(a, 0, 1) ** (1 / 2.2))
    print(name, 'normal means', n.reshape(-1, 3).mean(0), 'depth', d.min(), d.mean(), d.max(), 'rough', rgh.mean(), 'glass', gls.mean(), 'colour', col.reshape(-1, 3).mean(0))
    c4 = np.dstack([g(col), 255 - s(gls * .9)])                                                   # (never quite clear, so the colour under the glass is kept)
    Image.fromarray(c4, 'RGBA').save(f'{OUT}/front_{name}_col.webp', quality=82, method=6, alpha_quality=70)
    Image.fromarray(s(n * .5 + .5)).save(f'{OUT}/front_{name}_nor.webp', quality=84, method=6); Image.fromarray(s(d)).save(f'{OUT}/front_{name}_dep.webp', quality=84, method=6); Image.fromarray(s(rgh)).save(f'{OUT}/front_{name}_rgh.webp', quality=60, method=6)
    print({k: os.path.getsize(f'{OUT}/front_{name}_{k}.webp') // 1024 for k in ('col', 'nor', 'dep', 'rgh')}, 'KB')
for n in (sys.argv[3:] or FRONTS): bake(n)
