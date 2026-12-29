# What the bridges are built with (drawbridge.py, archbridge.py): materials from photo-scanned textures (Poly Haven, CC0), and a small set of shapes in the
# game's axes (y up), box-mapped in metres.
import bpy, os, math
from mathutils import Vector

bpy.ops.wm.read_factory_settings(use_empty=True)
P = lambda x, y, z: Vector((x, -z, y))   # (the game's axes: y up, z along the bridge)
TEX = ['']

MATS = {}
def mat(name, col=(1, 1, 1), rough=.6, metal=0., tex=None, tile=2., emit=None, normal=1.):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; b = nt.nodes['Principled BSDF']; MATS[name] = (m, tile)
    b.inputs['Base Color'].default_value = (*col, 1); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    if emit: b.inputs['Emission Color'].default_value = (*emit, 1); b.inputs['Emission Strength'].default_value = 1
    if tex:
        def img(s, data):
            i = bpy.data.images.load(os.path.abspath(f'{TEX[0]}/{tex}_{s}.jpg')); i.scale(512, 512)
            if data: i.colorspace_settings.name = 'Non-Color'
            t = nt.nodes.new('ShaderNodeTexImage'); t.image = i; return t
        d = img('diff', False)
        if col != (1, 1, 1):
            x = nt.nodes.new('ShaderNodeMix'); x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.inputs['Factor'].default_value = 1; x.inputs[7].default_value = (*col, 1); nt.links.new(d.outputs[0], x.inputs[6]); nt.links.new(x.outputs[2], b.inputs['Base Color'])
        else: nt.links.new(d.outputs[0], b.inputs['Base Color'])
        nt.links.new(img('rough', True).outputs[0], b.inputs['Roughness'])
        n = nt.nodes.new('ShaderNodeNormalMap'); n.inputs['Strength'].default_value = normal; nt.links.new(img('nor', True).outputs[0], n.inputs['Color']); nt.links.new(n.outputs[0], b.inputs['Normal'])
def materials(tex):
    TEX[0] = tex
    mat('steel', tex='blue_metal_plate', tile=3.0, metal=.15)
    mat('grate', col=(.62, .66, .7), tex='metal_grate_rusty', tile=.7, metal=.5)
    mat('concrete', tex='concrete_wall_008', tile=4.0)
    mat('tiles', tex='clay_roof_tiles_02', tile=2.2)
    mat('road', (.09, .09, .095), .9, tile=10.); mat('walk', (.5, .49, .47), .85, tile=6.); mat('mark', (.8, .8, .76), .6); mat('marky', (.75, .52, .12), .6)
    mat('dark', (.03, .033, .038), .45, .6); mat('yellow', (.85, .55, .04), .5); mat('black', (.02, .02, .022), .55); mat('white', (.82, .82, .8), .45); mat('red', (.62, .035, .03), .45)
    mat('railing', (.62, .66, .69), .35, .9); mat('glass', (.05, .07, .09), .06, .0, emit=(.0, .0, .0)); mat('lampred', (.4, .01, .01), .3, emit=(1, .04, .02)); mat('lampwarm', (.9, .8, .6), .4, emit=(1, .72, .38))

class B:
    """One object: quads by material, box-mapped in metres."""
    def __init__(s, name): s.name, s.v, s.f, s.m = name, [], [], []
    def quad(s, m, *p): i = len(s.v); s.v += p; s.f.append(tuple(range(i, i + len(p)))); s.m.append(m)
    def box(s, m, x0, x1, y0, y1, z0, z1, top=None):
        # (top: narrower at the top by this much all round)
        t = top or 0; a = [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), (x0 + t, y1, z0 + t), (x1 - t, y1, z0 + t), (x1 - t, y1, z1 - t), (x0 + t, y1, z1 - t)]
        for q in ((0, 1, 2, 3), (7, 6, 5, 4), (4, 5, 1, 0), (5, 6, 2, 1), (6, 7, 3, 2), (7, 4, 0, 3)): s.quad(m, *(a[k] for k in q))
    def hull(s, m, prof, x0, x1):
        """A shape in (z, y), extruded from x0 to x1."""
        n = len(prof); s.quad(m, *((x0, y, z) for z, y in prof)); s.quad(m, *((x1, y, z) for z, y in reversed(prof)))
        for k in range(n): (za, ya), (zb, yb) = prof[k], prof[(k + 1) % n]; s.quad(m, (x0, ya, za), (x1, ya, za), (x1, yb, zb), (x0, yb, zb))
    def tube(s, m, a, b, r, n=8):
        a, b = Vector(a), Vector(b); d = (b - a).normalized(); u = d.orthogonal().normalized(); w = d.cross(u); ring = [(u * math.cos(k / n * math.tau) + w * math.sin(k / n * math.tau)) * r for k in range(n)]
        for k in range(n): p, q = ring[k], ring[(k + 1) % n]; s.quad(m, *(tuple(t) for t in (a + p, a + q, b + q, b + p)))
        s.quad(m, *(tuple(a + p) for p in reversed(ring))); s.quad(m, *(tuple(b + p) for p in ring))
    def done(s, bevel=0., angle=40):
        me = bpy.data.meshes.new(s.name); me.from_pydata([P(*p) for p in s.v], [], s.f); names = sorted(set(s.m)); [me.materials.append(MATS[n][0]) for n in names]
        for f, n in zip(me.polygons, s.m): f.material_index = names.index(n)
        o = bpy.data.objects.new(s.name, me); bpy.context.scene.collection.objects.link(o); bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=.0005); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT')
        if bevel:
            k = o.modifiers.new('b', 'BEVEL'); k.width = bevel; k.segments = 1; k.limit_method = 'ANGLE'; k.angle_limit = math.radians(50); bpy.ops.object.modifier_apply(modifier='b')
        me = o.data; uv = me.uv_layers.new(name='UVMap')
        for f in me.polygons:
            t = MATS[me.materials[f.material_index].name][1]; n = f.normal; ax = max(range(3), key=lambda i: abs(n[i]))
            for li in f.loop_indices:
                c = me.vertices[me.loops[li].vertex_index].co; uv.data[li].uv = ((c.x / t, -c.y / t) if ax == 2 else (c.x / t, c.z / t) if ax == 1 else (-c.y / t, c.z / t))
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(angle)); return o

def export(f):
    os.makedirs(os.path.dirname(f), exist_ok=True); bpy.ops.object.select_all(action='SELECT')
    bpy.ops.export_scene.gltf(filepath=f, export_format='GLB', use_selection=True, export_image_format='WEBP', export_image_quality=82, export_draco_mesh_compression_enable=False, export_animations=False, export_yup=True)
    for o in bpy.data.objects: print(o.name, sum(len(p.vertices) - 2 for p in o.data.polygons), 'triangles', [m.name for m in o.data.materials])
    print(os.path.getsize(f) // 1024, 'KB')
