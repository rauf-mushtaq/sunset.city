# Gives the game's people (assets/people/*.glb: Microsoft Rocketbox avatars, MIT) better surfaces, with Blender.
#   python tools/blender/people.py <folder of the full-size textures: <person>/body_color.jpg ...> <output folder> <person>...        (Python with bpy: Blender 4.4 or later)
# Bodies, skeletons and names stay as they are (every animation depends on them); what they are drawn with is made again:
#   - Blender (Cycles) works out the soft shade that lies in the eye sockets, under the chin and the hair, in the folds, between the legs (ambient occlusion), and marks the eyeballs;
#   - the weave of cloth, the pores and the creases in the full-size photographs are turned into relief and added to the normal map;
#   - the shine comes from the original's own measured shine: skin a little oily, cloth dull, leather and buckles brighter, eyes wet.
# Everything is packed back into the .glb as WebP: colour, normal, and one picture for shade (red) and roughness (green).
import bpy, sys, os, io, json, struct
import numpy as np
from PIL import Image
SRC, OUT, WHO = sys.argv[1], sys.argv[2], sys.argv[3:]; HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'assets', 'people'); os.makedirs(OUT, exist_ok=True)
PLAYERS = {'agent', 'street', 'denim', 'hoodie', 'leather', 'tee'}

def glb(path):
    b = open(path, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; j = json.loads(b[20:20 + n]); return j, b[20 + n + 8:]
def view(j, B, i): v = j['bufferViews'][i]; o = v.get('byteOffset', 0); return B[o:o + v['byteLength']]
def arr(im, size=None, mode='RGB'):
    im = im.convert(mode); im = im if size is None or im.size == (size, size) else im.resize((size, size), Image.LANCZOS); return np.asarray(im, np.float32) / 255
def src(path): return Image.open(path).transpose(Image.FLIP_TOP_BOTTOM)                                 # (the game's files hold their pictures the other way up from the originals)
def pic(a, size=None): im = Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)); return im if size is None or im.size == (size, size) else im.resize((size, size), Image.LANCZOS)
def blur(a, s):                                                                                      # (a soft blur, wide or narrow: down and up again with a smooth filter)
    n = a.shape[0]; k = max(8, int(n / s)); im = Image.fromarray(a.astype(np.float32), 'F'); return np.asarray(im.resize((k, k), Image.BOX if k < n else Image.BICUBIC).resize((n, n), Image.BICUBIC), np.float32)

def bakes(path, size=1024):
    """the shade and the eyeballs, in each material's own coordinates"""
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; bpy.ops.import_scene.gltf(filepath=path); me = [o for o in bpy.data.objects if o.type == 'MESH' and len(o.data.vertices) > 500]
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 24; sc.cycles.use_denoising = False; sc.world = bpy.data.worlds.new('w'); sc.world.light_settings.distance = 30 if max(me[0].dimensions) > 10 else .3
    sc.render.bake.margin = 12; sc.render.threads_mode = 'FIXED'; sc.render.threads = 2; out = {}
    for o in me:                                                                                       # (how far each corner belongs to an eyeball, into a colour)
        a = o.data.color_attributes.new('eye', 'FLOAT_COLOR', 'POINT'); g = {v.index for v in o.vertex_groups if v.name in ('Bip01_LEye', 'Bip01_REye')}
        for v in o.data.vertices: e = sum(w.weight for w in v.groups if w.group in g); a.data[v.index].color = (e, e, e, 1)
    mats = {s.material for o in me for s in o.material_slots if s.material}; ims = {}
    for m in mats:
        nt = m.node_tree; im = bpy.data.images.new('b_' + m.name, size, size, float_buffer=True); n = nt.nodes.new('ShaderNodeTexImage'); n.image = im; nt.nodes.active = n; ims[m.name.split('.')[0]] = im
    def bake(kind):
        bpy.ops.object.select_all(action='DESELECT')
        for o in me: o.select_set(True)
        bpy.context.view_layer.objects.active = me[0]; bpy.ops.object.bake(type=kind)
        return {k: np.array(im.pixels[:], np.float32).reshape(size, size, 4)[::-1, :, 0].copy() for k, im in ims.items()}
    out['shade'] = bake('AO')
    for m in mats:
        nt = m.node_tree; e = nt.nodes.new('ShaderNodeEmission'); at = nt.nodes.new('ShaderNodeAttribute'); at.attribute_name = 'eye'; nt.links.new(at.outputs['Color'], e.inputs['Color'])
        nt.links.new(e.outputs[0], next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL').inputs['Surface'])
    out['eye'] = bake('EMIT') if any('Eye' in g.name for o in me for g in o.vertex_groups) else None; return out

def build(who):
    path = f'{HERE}/{who}.glb'; j, B = glb(path); K = bakes(path); big = who in PLAYERS; new = {}; tex = lambda i: j['textures'][i].get('extensions', {}).get('EXT_texture_webp', {}).get('source', j['textures'][i].get('source'))
    old = lambda i: Image.open(io.BytesIO(view(j, B, j['images'][tex(i)]['bufferView'])))
    for m in j['materials']:
        n = m['name']; p = m['pbrMetallicRoughness']; f = lambda k, e='jpg': f'{SRC}/{who}/{n}_{k}.{e}'
        if n == 'opacity':                                                                              # (hair, lashes, straps: cut out of cards)
            if os.path.exists(f('color', 'png')): new[tex(p['baseColorTexture']['index'])] = (src(f('color', 'png')).convert('RGBA').resize((1024 if big else 512,) * 2, Image.LANCZOS), 82)
            continue
        if not os.path.exists(f('color')): print('  no pictures for', who, n); continue
        c = src(f('color')); S = max(c.size); c = arr(c, S); shade = np.clip(np.asarray(Image.fromarray(K['shade'][n], 'F').resize((S, S), Image.BICUBIC)), 0, 1); shade = np.where(shade <= .001, 1, .3 + .7 * shade)
        eye = np.asarray(Image.fromarray(K['eye'][n], 'F').resize((S, S), Image.BICUBIC)) if K['eye'] and n == 'head' else np.zeros((S, S), np.float32); eye = np.clip(eye, 0, 1)
        lum = c @ np.array([.3, .59, .11], np.float32); r, g, b = c[..., 0], c[..., 1], c[..., 2]
        tan = (r > 1.13 * g) & (g > b * .95) & (r - b > .3 * lum) & (r - b < .6) & (lum > (.1 if n == 'head' else .15))          # (skin of any shade is redder than khaki, and lighter than hair)
        skin = np.clip(blur(tan * 1.0, 24) * 1.4 - .2, 0, 1) if n in ('head', 'body') else lum * 0
        # Relief from the photograph: what is fine in it (threads, pores, creases), dark being deep.
        fine = lum - blur(lum, 10 * S / 2048); fine = np.clip(fine, -.12, .12); k = (5.0 * (1 - skin) + 2.2 * skin) * (1 - eye) * S / 2048
        dx, dy = (np.roll(fine, -1, 1) - np.roll(fine, 1, 1)) * k, (np.roll(fine, -1, 0) - np.roll(fine, 1, 0)) * k
        nm = arr(src(f('normal')), S) * 2 - 1; ref = arr(old(m['normalTexture']['index']), 512) * 2 - 1; q = arr(pic(nm * .5 + .5), 512) * 2 - 1
        if (q[..., 1] * ref[..., 1]).sum() < 0: nm[..., 1] *= -1                                         # (the game's normals have green upwards)
        nm[..., 0] -= dx; nm[..., 1] += dy; nm[..., :2] *= (1 - .7 * eye)[..., None]; nm /= np.linalg.norm(nm, axis=2, keepdims=True) + 1e-6
        s = arr(src(f('specular')), S).mean(2) if os.path.exists(f('specular')) else lum * 0 + .2
        rough = (np.clip(.96 - .75 * s, .45, 1)) * (1 - skin) + np.clip(.66 - .55 * s, .36, .72) * skin; rough = rough * (1 - eye) + .1 * eye
        # The colour: a touch of the shade in it (the rest is applied to the light from the sky, by the game), and the eyes in the shade of their lids, not glowing.
        grey = lum[..., None]; col = c * (1 - .35 * (1 - shade))[..., None]; ey = (grey * .45 + c * .55) * (.62 * (.45 + .55 * shade))[..., None]; col = col * (1 - eye[..., None]) + ey * eye[..., None]
        small = n in ('equipment', 'pistol'); cs = 512 if small else 2048 if big else 1024; ns = 512 if small else 1024
        new[tex(p['baseColorTexture']['index'])] = (pic(col, cs), 82); new[tex(m['normalTexture']['index'])] = (pic(nm * .5 + .5, ns), 88)
        orm = np.stack([shade, rough, rough * 0], 2); i = tex(p['metallicRoughnessTexture']['index']); new[i] = (pic(orm, 512), 84); m['occlusionTexture'] = {'index': p['metallicRoughnessTexture']['index'], 'strength': 1.0}
    # The same file with the new pictures in it.
    blobs = []; imv = {im['bufferView']: k for k, im in enumerate(j['images'])}
    for i, v in enumerate(j['bufferViews']):
        b = view(j, B, i)
        if i in imv and imv[i] in new: im, q = new[imv[i]]; o = io.BytesIO(); im.save(o, 'WEBP', quality=q, method=6, alpha_quality=90); b = o.getvalue(); j['images'][imv[i]]['mimeType'] = 'image/webp'
        blobs.append(b)
    off = 0; body = b''
    for v, b in zip(j['bufferViews'], blobs): v['byteOffset'] = off; v['byteLength'] = len(b); pad = b + b'\0' * (-len(b) % 4); body += pad; off += len(pad)
    for t in j['textures']:
        if 'source' in t and j['images'][t['source']]['mimeType'] == 'image/webp': t.setdefault('extensions', {})['EXT_texture_webp'] = {'source': t.pop('source')}
    j['extensionsUsed'] = sorted({*j.get('extensionsUsed', []), 'EXT_texture_webp'}); j['buffers'] = [{'byteLength': len(body)}]
    h = json.dumps(j, separators=(',', ':')).encode(); h += b' ' * (-len(h) % 4)
    open(f'{OUT}/{who}.glb', 'wb').write(struct.pack('<4sII', b'glTF', 2, 12 + 8 + len(h) + 8 + len(body)) + struct.pack('<I4s', len(h), b'JSON') + h + struct.pack('<I4s', len(body), b'BIN\0') + body)
    print('PERSON', who, len(body) // 1024, 'KB', {m['name'] for m in j['materials']}, 'eyes', K['eye'] is not None and round(float(K['eye'].get('head', np.zeros(1)).mean()), 5), 'shade', {k: round(float(v[v > 0].mean()), 2) for k, v in K['shade'].items()}, flush=True)
for w in WHO: build(w)
