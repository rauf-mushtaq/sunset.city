#!/usr/bin/env python3
"""The light and the reflections inside the rooms you walk into: photographed panoramas of real rooms (Poly Haven, CC0), one for each sort of place.

  python3 tools/rooms/env.py <folder with the .hdr files> assets/rooms

Only light and reflections come from them (they are never seen themselves), so 512 pixels across is plenty. One WebP each: the colours in the top half, and in the bottom
half how many times (as a power of two) each part is brighter than a picture can hold; src/roomlight.js multiplies them together again. The average is made 1 and
the cast of the room's own paint is halved, so a green gym does not turn everybody green.
"""
import sys, os
import numpy as np
from PIL import Image
sky = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../sky/make.py')).read(); ns = {'np': np}; exec(sky[sky.index('def read_hdr'):sky.index('def blur')], ns)
ROOMS = {'shop': 'phone_shop', 'hall': 'ballroom', 'nave': 'old_room', 'home': 'reading_room', 'office': 'poly_haven_studio', 'cafe': 'comfy_cafe', 'bar': 'billiard_hall', 'gym': 'gym_01', 'works': 'autoshop_01'}
W, H, RANGE, TOP = 512, 256, 6.0, 40
src, out = sys.argv[1], sys.argv[2]
for name, f in ROOMS.items():
    a = ns['read_hdr'](f'{src}/{f}.hdr'); k = a.shape[1] // W; a = a[:H * k, :W * k].reshape(H, k, W, k, 3).mean((1, 3))
    w = np.cos((np.arange(H) + .5) / H * np.pi - np.pi / 2)[:, None, None]; m = (a * w).sum((0, 1)) / (w.sum() * W); a = a / m.mean()
    cast = (a * w).sum((0, 1)) / (w.sum() * W); a = a / cast ** .5; g = a @ np.array([.3, .5, .2]); a = g[..., None] + (a - g[..., None]) * .85
    t = a.max(2); a = np.maximum(a * np.minimum(1, TOP / np.maximum(t, 1e-6))[..., None], 0); t = a.max(2)
    for _ in range(2): t = np.maximum.reduce([t, np.roll(t, 1, 1), np.roll(t, -1, 1), np.vstack([t[:1], t[:-1]]), np.vstack([t[1:], t[-1:]])])
    e = np.clip(np.ceil(np.log2(np.maximum(t, 1)) / RANGE * 255), 0, 255); c = np.clip(a / np.exp2(e / 255 * RANGE)[..., None], 0, 1); c = np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)
    im = np.concatenate([np.round(c * 255), np.repeat(e[..., None], 3, 2)]).astype(np.uint8); p = f'{out}/env_{name}.webp'; Image.fromarray(im).save(p, quality=90, method=6); print(name, os.path.getsize(p) // 1024, 'KB', 'brightest', round(float(a.max()), 1))
