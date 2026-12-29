# Makes a real, modelled car (Sketchfab, CC Attribution: see assets/CREDITS.md) into one you own and drive up close, with Blender: every part stays its own, so the
# game can turn the wheels and the steering wheel, light the lamps and open the doors (src/scancars.js takes it from there).
#   python tools/blender/hero.py <a downloaded model's folder> <out.glb>        (Python with bpy: Blender 4.4 or later)
# Then: npx @gltf-transform/cli draco out.glb out.glb --quantize-position 14 --quantize-texcoord 13 --quantize-normal 10
# What it does: the badges, the engine bay and what is inside the bonnet go; the lamps get materials of their own by what they are (tail_lamp, head_lamp,
# small_lamp), which shine with their own picture; the undersides and arches are put in the dark; the pictures are made smaller; the front is turned to +Z (glTF)
# and the car stands on the ground, its middle at 0.
import bpy, sys, os, re, math
import numpy as np
from mathutils import Matrix, Vector
SRC, OUT = sys.argv[1], sys.argv[2]
SIZE = {'Tire': 1024, 'Interior': 1024, 'Lights': 1024, 'BOTTOM': 512, 'Number': 512, 'Mask': 256, 'Bodymat': 512}
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=f'{SRC}/scene.gltf')
obs = [o for o in bpy.data.objects if o.type == 'MESH']
for o in obs: M = o.matrix_world.copy(); o.parent = None; o.data = o.data.copy(); o.data.transform(M); o.matrix_world = Matrix()
for o in list(bpy.data.objects):
    if o.type != 'MESH': bpy.data.objects.remove(o)
for o in list(obs):
    if re.search(r'badge|enginebay|hood_inner|trunk_inner', o.name, re.I): bpy.data.objects.remove(o); obs.remove(o)
# Front to -Y (glTF's +Z), on the ground, its middle at 0. (This maker's cars look along +X.)
for o in obs: o.data.transform(Matrix.Rotation(-math.pi / 2, 4, 'Z'))
def box(L): v = np.concatenate([np.array([tuple(x.co) for x in o.data.vertices]) for o in L]); return v.min(0), v.max(0)
wheels = [o for o in obs if '_WheelStock' in o.name]; lo, hi = box(obs); wl, wh = box(wheels)
T = Matrix.Translation(Vector((-(wl[0] + wh[0]) / 2, -(lo[1] + hi[1]) / 2, -wl[2])))
for o in obs: o.data.transform(T)
print('HERO length %.3f width %.3f high %.3f' % (hi[1] - lo[1], hi[0] - lo[0], hi[2] - wl[2]))

# The lamps: what each is, in a material of its own that shines with its own picture.
def principled(m): return next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
def picture(m):
    seen = [principled(m).inputs['Base Color']]
    while seen:
        for l in seen.pop().links:
            if l.from_node.type == 'TEX_IMAGE': return l.from_node
            seen += [i for i in l.from_node.inputs if i.type == 'RGBA']
for o in obs:
    m = o.data.materials[0]; n = o.name.lower()
    if 'Transperent' in m.name or 'Lights_and_Glass' not in m.name: continue
    kind = 'tail_lamp' if re.search(r'brake|tail|back', n) else 'head_lamp' if 'headlight' in n else 'small_lamp'; k = bpy.data.materials.get(kind)
    if not k: k = m.copy(); k.name = kind; p = principled(k); t = picture(k); k.node_tree.links.new(t.outputs['Color'], p.inputs['Emission Color']); p.inputs['Emission Strength'].default_value = {'tail_lamp': .55, 'head_lamp': .8, 'small_lamp': .12}[kind]
    o.data.materials[0] = k
# The pictures: smaller, the undersides dark and grey.
for im in bpy.data.images:
    if not im.size[0]: continue
    name = im.name + im.filepath; s = next((v for k, v in SIZE.items() if k in name), 512)
    if im.size[0] > s: im.scale(s, s)
    if 'BOTTOM' in name and 'baseColor' in name:
        a = np.empty(im.size[0] * im.size[1] * 4, np.float32); im.pixels.foreach_get(a); a = a.reshape(-1, 4); a[:, :3] = (a[:, :3] * .35 + a[:, :3].mean(1, keepdims=True) * .65) * .5; im.pixels.foreach_set(a.ravel()); im.update()
    im.pack()
# One object a part, named by what it is.
for o in obs: o.name = re.split(r'_(?:UCB|RB1c|Carbadges|Numberplates|[A-Z][a-z]+\d\d)', o.name.split('_', 1)[1])[0]; o.data.name = o.name
bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.gltf(filepath=OUT, export_format='GLB', export_image_format='WEBP', export_image_quality=82, export_apply=True)
print('PARTS', sorted(o.name for o in obs)); print('MATERIALS', sorted({m.name for o in obs for m in o.data.materials})); print('HERO', os.path.getsize(OUT) // 1024, 'KB', sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in obs), 'triangles')
