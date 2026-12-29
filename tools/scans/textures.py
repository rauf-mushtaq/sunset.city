#!/usr/bin/env python3
# Builds assets/scans/: photo-scanned surfaces from Poly Haven (polyhaven.com, CC0), as WebP, for the game's surfaces (src/scans.js swaps each of the
# game's drawn textures for its scan once it has loaded). Run from the repository root:   python3 tools/scans/textures.py [cache-dir]
# Each entry: the game's name -> (Poly Haven asset, which maps). d: the colour, n: the normal map (OpenGL), r: the roughness.
import json, os, sys, urllib.request
import numpy as np
from PIL import Image
SCANS = {
    'grass': ('sparse_grass', 'd'), 'asphalt': ('asphalt_01', 'dnr'), 'concrete': ('concrete_pavement', 'dn'), 'sand': ('coast_sand_01', 'd'),
    'snow': ('snow_02', 'd'), 'rock': ('rock_face_03', 'd'), 'lake': ('mud_cracked_dry_03', 'd'), 'bark': ('bark_brown_02', 'dn'), 'palmbark': ('palm_tree_bark', 'dn'),
    # The walls of the buildings (textures.js facadeBase lays them into the wall of each front, round its windows).
    'wallbrick': ('red_brick_03', 'd'), 'wallplaster': ('painted_plaster_wall', 'd'), 'wallconcrete': ('concrete_wall_008', 'd'), 'wallstone': ('large_sandstone_blocks', 'd'),
}
# Inside (interior.js): one copy of each scan (its real size is in SURF_M there). tone: what colour the scan is brought to on average, and how much of its
# own colour it keeps (a wall is painted the colour the room gives it, so its scan is brought to near white); rough: what its roughness is brought to.
INSIDE = {
    'vinyl': ('granite_tile_03', (212, 208, 201), 0.35, 0.36), 'terrazzo': ('terrazzo_tiles', (204, 200, 193), 0.3, 0.24), 'checker': ('floor_tiles_06', (176, 172, 168), 0.35, 0.3),
    'marble': ('marble_01', (206, 195, 174), 0.6, 0.24), 'granite': ('granite_tile', None, 1, 0.22), 'showroom': ('granite_tile', None, 1, 0.16),
    'rubber': ('rubber_tiles', None, 1, None), 'gymfloor': ('rubber_tiles', None, 1, None), 'flags': ('floor_tiles_02', None, 1, None), 'slab': ('concrete_floor_02', (150, 146, 138), 0.7, None),
    'epoxy': ('painted_concrete_02', (166, 174, 170), 0.5, 0.42), 'oak': ('oak_wood_planks', None, 1, 0.42), 'parquet': ('herringbone_parquet', None, 0.85, 0.36), 'laminate': ('laminate_floor_02', None, 1, 0.4),
    'plaster': ('white_stucco', (236, 234, 229), 0.5, None), 'ashlar': ('marble_01', (216, 209, 196), 0.4, 0.62), 'brick': ('white_sandstone_blocks_02', (224, 219, 210), 0.6, None),
    'concrete': ('concrete_wall_008', None, 0.6, None), 'woodgrain': ('oak_veneer_01', (208, 196, 180), 0.55, 0.45),
}
BIG = {'parquet', 'marble', 'ashlar'}           # (a pattern of many small pieces: twice as fine)
KEYS = {'d': ('Diffuse', 'diff'), 'n': ('nor_gl', 'nor'), 'r': ('Rough', 'rough')}
cache = sys.argv[1] if len(sys.argv) > 1 else '/tmp/phcache'; out = 'assets/scans'; os.makedirs(out, exist_ok=True); os.makedirs(cache, exist_ok=True)
op = urllib.request.build_opener(); op.addheaders = [('User-Agent', 'texture-fetch/1.0')]; urllib.request.install_opener(op)
credits = []
for name, (pid, maps) in SCANS.items():
    files = None
    for m in maps:
        key, tag = KEYS[m]; src = f'{cache}/{pid}_{tag}_1k.jpg'
        if not os.path.exists(src):
            files = files or json.load(urllib.request.urlopen(f'https://api.polyhaven.com/files/{pid}', timeout=30))
            urllib.request.urlretrieve(files[key]['1k']['jpg']['url'], src)
        im = Image.open(src); im = im.convert('L') if m == 'r' else im.convert('RGB')
        im.resize((1024, 1024), Image.LANCZOS).save(f'{out}/{name}_{tag}.webp', 'WEBP', quality=88 if m == 'n' else 82, method=6)
    info = json.load(urllib.request.urlopen(f'https://api.polyhaven.com/info/{pid}', timeout=30))
    credits.append(f"{name}: \"{info['name']}\" ({pid}) by {', '.join(info['authors'])}")
# Neutral detail (interior.js: the furniture, the counters, the gym's machines, coloured each its own way): the scan's grain with its colour taken out
# and its brightness set to 80 %, so a thing's own colour shows through it (the material is made 1.25 times as bright to make up for it). For metal,
# only the scan's wear: where it is scratched and rubbed (the roughness) and its dents (the normals).
from PIL import ImageOps, ImageStat
for name, pid, maps in [('propgrain', 'leather_white', 'dnr'), ('metalwear', 'plate_wear', 'nr')]:
    pid = {'plate_wear': 'blue_metal_plate'}.get(pid, pid)
    for m in maps:
        key, tag = KEYS[m]; src = f'{cache}/{pid}_{tag}_1k.jpg'
        if not os.path.exists(src):
            files = json.load(urllib.request.urlopen(f'https://api.polyhaven.com/files/{pid}', timeout=30)); urllib.request.urlretrieve(files[key]['1k']['jpg']['url'], src)
        im = Image.open(src)
        if m == 'd':
            g = ImageOps.grayscale(im); mean = ImageStat.Stat(g).mean[0]; g = g.point(lambda v: max(0, min(255, round(204 + (v - mean) * 1.6)))); im = g.convert('RGB')
        im = im.convert('L') if m == 'r' else im.convert('RGB')
        im.resize((1024, 1024), Image.LANCZOS).save(f'{out}/{name}_{tag}.webp', 'WEBP', quality=86 if m == 'n' else 80, method=6)
    info = json.load(urllib.request.urlopen(f'https://api.polyhaven.com/info/{pid}', timeout=30)); credits.append(f"{name}: \"{info['name']}\" ({pid}) by {', '.join(info['authors'])}")
# A picture brought to a mean colour (worked out in linear light, highlights rolled off), keeping `sat` of its own colour.
def toned(im, mean, sat):
    a = np.asarray(im, np.float32) / 255; a = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
    g = a @ np.array([0.2126, 0.7152, 0.0722], np.float32); g = g[..., None]; m0 = a.reshape(-1, 3).mean(0)
    a = g + (a - g) * sat
    if mean is not None:
        want = np.array(mean, np.float32) / 255; want = ((want + 0.055) / 1.055) ** 2.4; a = a * (want / a.reshape(-1, 3).mean(0)); a = np.where(a > 0.8, 0.8 + (1 - np.exp(-(a - 0.8) / 0.2)) * 0.2, a)
    a = np.clip(a, 0, 1); return Image.fromarray((np.where(a <= 0.0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - 0.055) * 255 + 0.5).astype(np.uint8))
done = {}
for name, (pid, mean, sat, rough) in INSIDE.items():
    big = name in BIG
    for m in 'dnr':
        key, tag = KEYS[m]; q = '2k' if big else '1k'; src = f'{cache}/{pid}_{tag}_{q}.jpg'
        if not os.path.exists(src):
            files = done.get(pid) or json.load(urllib.request.urlopen(f'https://api.polyhaven.com/files/{pid}', timeout=30)); done[pid] = files
            urllib.request.urlretrieve(files[key][q]['jpg']['url'], src)
        im = Image.open(src); s = 2048 if big and m != 'r' else 1024
        if m == 'd': im = toned(im.convert('RGB'), mean, sat)
        elif m == 'r':
            a = np.asarray(im.convert('L'), np.float32); im = Image.fromarray((np.clip(a * (rough * 255 / a.mean()), 8, 255) if rough else a).astype(np.uint8))
        else:           # (some scans' normals lean one way on the whole: set upright)
            a = np.asarray(im.convert('RGB'), np.float32); a[..., :2] -= a[..., :2].reshape(-1, 2).mean(0) - 128; im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
        im.resize((s, s), Image.LANCZOS).save(f'{out}/in_{name}_{tag}.webp', 'WEBP', quality=84 if m == 'n' else 80, method=6)
    if pid not in [c.split('(')[1].split(')')[0] for c in credits]:
        info = json.load(urllib.request.urlopen(f'https://api.polyhaven.com/info/{pid}', timeout=30)); credits.append(f"in_{name}: \"{info['name']}\" ({pid}) by {', '.join(info['authors'])}")
open(f'{out}/CREDITS.txt', 'w').write('Photo-scanned surfaces from Poly Haven (polyhaven.com/textures), CC0 (public domain):\n' + '\n'.join(credits) + '\n')
print('\n'.join(credits))
