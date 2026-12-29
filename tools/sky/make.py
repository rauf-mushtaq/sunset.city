#!/usr/bin/env python3
"""Photographic skies for the web game, from Poly Haven's "pure sky" HDRIs (CC0).

  python3 tools/sky/make.py <folder with the 4k .hdr files> assets/sky

A 4096-pixel HDR sky is about 20 MB: too much for a web page. Each one is packed as two WebP pictures: the colours with the brightest parts pulled down
into the range of a normal picture (4096 wide), and a small map of how much each part was pulled down (512 wide). The game's shader (src/sky.js)
multiplies the one by two to the power of the other and has the HDR sky back, sun glow and all, in a few hundred kilobytes. Only what can be seen is
kept: from straight up to 6 degrees under the horizon. It also prints where the sun is and the colours of the horizon, which are in src/tod.js.
"""
import sys, os
import numpy as np
from PIL import Image

SKIES = {  # time of day: (file, the brightest the sun's disc is kept, in times the sky's average)
    'golden': ('evening_road_01_puresky', 60), 'day': ('kloofendal_48d_partly_cloudy_puresky', 80),
    'sunset': ('belfast_sunset_puresky', 60), 'night': ('qwantani_moonrise_puresky', 60),
}
W, LOW, RANGE = 4096, 6.0, 7.0          # width; degrees kept under the horizon; stops the brightness map covers


def read_hdr(path):
    b = open(path, 'rb').read(); i = b.index(b'\n\n') + 2; j = b.index(b'\n', i); t = b[i:j].split(); h, w = int(t[1]), int(t[3])
    d = np.frombuffer(b, np.uint8, offset=j + 1); o = 0; out = np.zeros((h, w, 4), np.uint8)
    for y in range(h):
        assert d[o] == 2 and d[o + 1] == 2; o += 4
        for c in range(4):
            x = 0
            while x < w:
                n = int(d[o]); o += 1
                if n > 128: n -= 128; out[y, x:x + n, c] = d[o]; o += 1
                else: out[y, x:x + n, c] = d[o:o + n]; o += n
                x += n
    return out[..., :3].astype(np.float32) * np.ldexp(1.0, out[..., 3].astype(int) - 136)[..., None].astype(np.float32)


def blur(a, r):
    """Box blur, twice, wrapping round sideways."""
    for _ in range(2):
        p = np.pad(a, ((r, r), (0, 0)), 'edge'); c = np.cumsum(np.vstack([np.zeros((1, p.shape[1]), p.dtype), p]), 0); a = (c[2 * r + 1:] - c[:-2 * r - 1]) / (2 * r + 1)
        p = np.concatenate([a[:, -r:], a, a[:, :r]], 1); c = np.cumsum(np.hstack([np.zeros((p.shape[0], 1), p.dtype), p]), 1); a = (c[:, 2 * r + 1:] - c[:, :-2 * r - 1]) / (2 * r + 1)
    return a


src, out = sys.argv[1], sys.argv[2]; os.makedirs(out, exist_ok=True)
for name, (f, top) in SKIES.items():
    a = read_hdr(f'{src}/{f}.hdr'); H = a.shape[0]; lum = a.max(2)
    y, x = np.unravel_index(np.argmax(blur(np.minimum(lum, lum.max()), 3)), lum.shape)
    sun = (90 - (y + .5) / H * 180, ((x + .5) / a.shape[1] - .5) * 360)
    a = a[:int(round((90 + LOW) / 180 * H))]; up = a[:H // 2]
    a = a / np.minimum(up @ np.array([.2126, .7152, .0722]), 4 * np.median(up.max(2))).mean()          # the average of the sky is 1, whatever the photo's exposure
    m = a.max(2); a = a * np.minimum(1, top / np.maximum(m, 1e-6))[..., None]; m = np.minimum(m, top)
    h = a.shape[0]; gw, gh = 512, int(round(512 * h / W)); k = W // gw
    # How much each part is pulled down: enough for the brightest pixel round about, smooth.
    mm = np.pad(m, ((0, max(0, gh * k - h)), (0, 0)), 'edge')[:gh * k].reshape(gh, k, gw, k).max((1, 3))
    for _ in range(2): mm = np.maximum.reduce([mm, np.roll(mm, 1, 1), np.roll(mm, -1, 1), np.vstack([mm[:1], mm[:-1]]), np.vstack([mm[1:], mm[-1:]])])
    g = blur(np.log2(np.maximum(mm, 1.0)) + .02, 2); g8 = np.clip(np.round(g / RANGE * 255), 0, 255).astype(np.uint8)
    gi = Image.fromarray(g8); gi.save(f'{out}/{name}_gain.webp', lossless=True)
    gf = np.asarray(gi.convert('F').resize((W, h), Image.BILINEAR)) / 255 * RANGE
    c = np.clip(a / np.exp2(gf)[..., None], 0, 1); s = np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)
    s = s + (np.random.default_rng(1).random(s.shape) - .5) / 255 * 1.2          # (a little noise, so a clear sky has no steps in it)
    Image.fromarray((np.clip(s, 0, 1) * 255 + .5).astype(np.uint8)).save(f'{out}/{name}.webp', quality=88, method=6)
    hz = int((90 - 2.5) / 180 * H); band = np.minimum(a[hz - 40:hz + 25], 6).mean(0); az = lambda d: band[int(((sun[1] + d) / 360 + .5) % 1 * W) - 150:][:300].mean(0).round(2).tolist()
    print(name, f'sun {sun[0]:.1f} up, {sun[1]:.1f} round; horizon at the sun {az(0)}, to the side {az(90)}, behind {az(180)}; sky {a[:H // 2].mean((0, 1)).round(2).tolist()}',
          os.path.getsize(f'{out}/{name}.webp') // 1024 + os.path.getsize(f'{out}/{name}_gain.webp') // 1024, 'KB')
