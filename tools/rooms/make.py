# What is seen through the windows: photographs of real rooms (Poly Haven's CC0 panoramas), packed into two pictures the glass shaders look rooms up in.
#   python tools/rooms/make.py <folder with the 2k .hdr panoramas> <folder with the 1k ones> assets/rooms      (Python with bpy and pillow)
# shops.webp: 16 places a shop front can have behind it (240 by 105 degrees of each, the part seen from the street, looking at its best wall);
# homes.webp: 8 rooms for the windows upstairs (all the way round, small). Each is exposed alike and toned down from high dynamic range.
import bpy, sys, os
import numpy as np
from PIL import Image
BIG, SMALL, OUT = sys.argv[1:4]
# (the order is the one in src/behindglass.js; the number is which way to face: 0..1 round the panorama)
SHOPS = [('phone_shop', .85), ('witsand_woolshop', .75), ('decor_shop', .72), ('gear_store', .62), ('comfy_cafe', .6), ('warm_restaurant', .42), ('warm_bar', .6), ('gym_01', .5),
         ('auto_service', .4), ('billiard_hall', .55), ('newman_cafeteria', .4), ('entrance_hall', .5), ('ballroom', .45), ('autoshop_01', .6), ('lythwood_lounge', .62), ('poly_haven_studio', .6)]
HOMES = [('hotel_room', .55), ('lythwood_room', .7), ('relax_inn_seaview_suite', .62), ('reading_room', .7), ('photo_studio_loft_hall', .4), ('combination_room', .4), ('poly_haven_studio', .6), ('unfinished_office', .5)]
def load(d, n, mid):
    im = bpy.data.images.load(os.path.abspath(f'{d}/{n}.hdr')); w, h = im.size; a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); a = a.reshape(h, w, 4)[::-1, :, :3]
    a = np.roll(a, round((.5 - mid) * w), 1); g = a.mean(2); band = g[h // 4: h * 3 // 4]
    a = a * .3 / np.exp(np.log(band + 1e-4).mean()); grey = a.mean(2, keepdims=True); a = grey + (a - grey) * .82                  # (exposed alike; a little less colour, as lamps look yellower to a camera than to us)
    a = a * (1 + a / 12) / (1 + a); return np.clip(a, 0, 1) ** (1 / 2.2)
def sheet(d, rooms, tw, th, cols, crop, name, q):
    o = Image.new('RGB', (tw * cols, th * ((len(rooms) + cols - 1) // cols)))
    for i, (n, mid) in enumerate(rooms):
        a = load(d, n, mid); h, w = a.shape[:2]
        if crop: a = a[round(h * (.5 - crop[1] / 360)): round(h * (.5 + crop[1] / 360)), round(w * (.5 - crop[0] / 720)): round(w * (.5 + crop[0] / 720))]
        o.paste(Image.fromarray((a * 255 + .5).astype('uint8')).resize((tw, th), Image.LANCZOS), (i % cols * tw, i // cols * th))
    os.makedirs(OUT, exist_ok=True); o.save(f'{OUT}/{name}.webp', quality=q, method=6); print(name, o.size, os.path.getsize(f'{OUT}/{name}.webp') // 1024, 'KB'); return o
sheet(BIG, SHOPS, 1024, 448, 4, (240, 105), 'shops', 82)
sheet(SMALL, HOMES, 512, 256, 2, None, 'homes', 74)
