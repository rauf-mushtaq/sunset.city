// More of Sunset City's interiors (rooms.mjs has the tools and the first five): places to rob (a liquor store, a diner, a jeweller's, an office,
// someone's house), and the fronts: what each kind of place looks like from the street, put on the city's walls (SunsetCityDoors.cpp).
//
// A front is in the numbers of its room's door: x = 0 is the building's wall and the inside of the room's front wall, x goes in, y across
// with 0 in the middle of the doorway, z up from the pavement. The doorway is y -48 to 48, z 0 to 212, and its outside face is x = -20 in the
// front and in the room alike, so what is seen through the one is where the other is. Its parts:
//   leaf   the door itself, shut (x -18 to -13.5), on its own: it turns inwards about its hinge (the spot "leaf"), and the room has it too
//   dark   what is behind the door's glass while it is shut
//   the spot "sign" is where the name goes (the text faces the street; its radius is the letters' height)
// What can be taken is in pieces or things of its own ("take0", "take1", ... in the order of the room's spots of the kinds in TAKES), so it can go
// when you take it.
import { Room, F, fpt, shell, entryDoor, windowIn, doorway, panelLight, downlight, hangLamp, stockedShelf, extinguisher, chillerRun, glowAt, rad, lux, DRINK, FOOD } from './rooms.mjs';

export const TAKES = ['case', 'loot', 'safe'];

// ------------------------------------------------------------------------------------------------------------------ the liquor store

function liquor() {
  const R = new Room('liquor', 'LIQUOR STORE', { w: 760, d: 900, h: 290, ev: 7.0, wb: 3900, kind: 'liquor' });
  const W = 380, holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', -200, { frame: 'black_matte' }));
  holes.front.push(windowIn(R, 'front', -110, 350, 60, 250, { frame: 'black_matte', sill: false, nits: 1900 }));
  shell(R, { floor: 'concrete', ceiling: 'ceiling_dark', walls: { front: 'brick', back: 'plaster_grey', left: 'plaster_grey', right: 'brick' }, holes, skirting: 'black_matte' });
  R.box('floor_bits', [4, -270, 0], [120, -130, 1.2], 'mat');
  // wine along the left wall in wooden racks, spirits down the middle, cold beer across the back
  for (let i = 0; i < 6; i++) stockedShelf(R, 'shelf_display', 215 + i * 111, -W + 20, 90, [DRINK, DRINK, DRINK, DRINK, DRINK, DRINK], { rows: 2, gaps: 0.05, topClear: 40 });
  for (let i = 0; i < 3; i++) {
    stockedShelf(R, 'shelf_steel', 400 + i * 111, -105, -90, [DRINK, DRINK, DRINK, DRINK, null], { tags: true });
    stockedShelf(R, 'shelf_steel', 400 + i * 111, -55, 90, [DRINK, ['bottle', 'fizz'], DRINK, DRINK, null], { tags: true });
  }
  chillerRun(R, F(R.d, 0, 180), -W + 8, W - 8, [DRINK, ['bottle', 'jug'], DRINK, DRINK]);
  // crates and barrels
  for (const [x, y, n] of [[760, 235, 3], [715, 285, 2]]) for (let k = 0; k < n; k++) R.prop('crate', x, y, k * 26.4, 8 * k);
  R.prop('barrel', 640, W - 34, 0, 20); R.prop('barrel', 575, W - 34, 0, 80); R.prop('barrel', 608, W - 60, 88, 50, { solid: false });
  R.prop('chalkboard', 175, -60, 0, 150);
  // the counter by the window, the till, and the good bottles behind it
  const cf = F(260, 160, -90);
  R.fb('counter', cf, [-55, -120, 0], [-3, 120, 8], 'black_matte');
  R.fb('counter', cf, [-55, -120, 8], [0, 120, 98], 'panels');
  R.fb('counter', cf, [-58, -124, 98], [4, 124, 103], 'door_wood');
  R.fb('counter', cf, [2, -124, 16], [4.4, 124, 20], 'chrome');
  R.fblock(cf, [-58, -124, 0], [4, 124, 103], 1);
  R.fprop('register', cf, -30, 45, 103, 180);
  for (let i = 0; i < 5; i++) R.fprop('cigarettes', cf, -10, -90 + i * 6.5, 103, 0);
  R.fprop('wine_red', cf, -14, -20, 103, 0); R.fprop('fizz', cf, -18, -32, 103, 20);
  for (let i = 0; i < 2; i++) stockedShelf(R, 'shelf_display', 205 + i * 111, W - 20, -90, [null, ['cigarettes'], DRINK, DRINK, DRINK, DRINK], { rows: 2, topClear: 40 });
  // a lit bar across the top of the wall behind, warm
  R.box('neon', [150, W - 6, 232], [372, W, 236], 'black_matte');
  R.glow([152, W - 7, 233], [370, W - 6, 235], [1, 0.45, 0.12], 2600);
  R.lamp({ type: 'rect', at: [260, W - 12, 234], look: [260, W - 100, 120], lm: 900, k: 2200, reach: 420, w: 210, h: 4 });
  R.prop('camera', 40, W - 22, R.h - 26, -40, { solid: false });
  extinguisher(R, F(0, 0, 0), -135);
  R.prop('fire_alarm', 1.4, -290, 150, 0);
  R.prop('clock', R.d - 74, -W + 2.4, 235, 90);
  R.prop('wet_sign', 700, -190, 0, 40);
  for (const [x, y] of [[300, -260], [560, -260], [300, 0], [560, 40], [780, -120], [780, 180]]) hangLamp(R, 'pendant', x, y, { lm: 1500, k: 2700, type: 'point', reach: 800, shadow: y === 0 });
  panelLight(R, 260, 200, { lm: 2600, k: 3000, shadow: true });
  R.spot('counter', 260, 105, { yaw: 90, r: 75 });
  R.spot('clerk', 260, 288, { yaw: -90, r: 40 });
  R.shot('in', [70, -200, 165], [700, 80, 110]);
  R.shot('counter', [560, 20, 170], [230, 330, 110]);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ the diner

function diner() {
  const R = new Room('diner', 'DINER', { w: 960, d: 860, h: 310, ev: 7.4, wb: 4200, kind: 'diner' });
  const W = 480, holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', 0, { frame: 'chrome' }));
  holes.front.push(windowIn(R, 'front', -460, -90, 80, 250, { frame: 'chrome', sill: false, nits: 2300 }));
  holes.front.push(windowIn(R, 'front', 90, 460, 80, 250, { frame: 'chrome', sill: false, nits: 2300 }));
  holes.right.push(windowIn(R, 'right', 160, 500, 110, 250, { frame: 'chrome', sill: false, nits: 2000 }));
  shell(R, { floor: 'marble', ceiling: 'ceiling', walls: { front: 'paint_cream', back: 'tiles_white', left: 'paint_cream', right: 'paint_cream' }, holes, skirting: 'black_gloss' });
  // the chequered floor, a teal band and a chrome strip round the walls
  for (let i = 0; i * 48 < R.d; i++) for (let j = 0; j * 48 < R.w; j++) if ((i + j) % 2) R.box('tiles', [i * 48, -W + j * 48, 0], [Math.min(R.d, i * 48 + 48), Math.min(W, -W + j * 48 + 48), 0.25], 'black_gloss');
  R.box('band', [0, -W, 9], [R.d, -W + 1.2, 78], 'paint_teal'); R.box('band', [0, W - 1.2, 9], [R.d, W, 78], 'paint_teal');
  R.box('band', [0, -W, 78], [R.d, -W + 2.2, 82], 'chrome'); R.box('band', [0, W - 2.2, 78], [R.d, W, 82], 'chrome');
  // the counter across the back: teal panels, chrome ribs, a pale top, a chrome foot rail
  const CX = 560;
  R.box('counter', [CX + 8, -W + 90, 0], [CX + 62, W - 150, 12], 'black_matte');
  R.box('counter', [CX, -W + 90, 12], [CX + 62, W - 150, 98], 'paint_teal');
  for (let y = -W + 96; y < W - 152; y += 32) R.box('counter', [CX - 1.5, y, 14], [CX, y + 3, 96], 'chrome');
  R.box('counter', [CX - 14, -W + 84, 98], [CX + 66, W - 144, 103], 'fridge_white');
  R.box('counter', [CX - 15.5, -W + 82.5, 97.5], [CX - 14, W - 142.5, 103.5], 'chrome');
  R.cyl('counter', [CX - 16, (90 - 150) / 2, 20], R.w - 250, 2, 'chrome', { axis: 'y', n: 12 });
  R.block([CX - 14, -W + 84, 0], [CX + 66, W - 144, 103], 1);
  for (let i = 0; i < 6; i++) R.prop('bar_stool', CX - 46, -330 + i * 95, 0, 90 + i * 13);
  for (const y of [-300, -110, 80]) { R.prop('jug', CX + 10, y, 103, 0, { solid: false }); R.prop('box_salt', CX + 8, y + 14, 103, 0, { solid: false, scale: 0.7 }); }
  R.prop('cake_carrot', CX + 26, -200, 103, 0, { solid: false }); R.prop('cake_berry', CX + 26, -20, 103, 0, { solid: false });
  R.prop('register', CX + 30, 250, 103, 0, { solid: false });
  R.prop('croissant', CX + 20, 170, 103, 20, { solid: false }); R.prop('croissant', CX + 28, 184, 103, -30, { solid: false });
  // behind it: the cooker, the worktop, shelves of cups and tins, the hatch to the kitchen
  R.box('back', [R.d - 62, -W, 0], [R.d, -70, 90], 'steel'); R.box('back', [R.d - 64, -W, 90], [R.d, -70, 94], 'steel');
  R.block([R.d - 64, -W, 0], [R.d, -70, 94], 1);
  R.prop('stove', R.d - 34, -40, 0, 180); R.prop('stove', R.d - 34, 13, 0, 180);
  R.box('back', [R.d - 62, 42, 0], [R.d, W - 140, 90], 'steel'); R.box('back', [R.d - 64, 42, 90], [R.d, W - 140, 94], 'steel');
  R.block([R.d - 64, 42, 0], [R.d, W - 140, 94], 1);
  R.box('back', [R.d - 60, -90, 178], [R.d, 60, 196], 'steel'); R.box('back', [R.d - 34, -50, 196], [R.d, 20, R.h], 'steel');
  R.prop('kettle', R.d - 30, 90, 94, 160); R.prop('microwave', R.d - 25, 160, 94, 180); R.prop('tea_set', R.d - 32, 250, 94, 90, { solid: false });
  R.prop('board', R.d - 30, -130, 94, 0); R.prop('buns', R.d - 30, -130, 98, 90, { solid: false }); R.prop('bowl', R.d - 30, -200, 94, 0);
  for (const z of [150, 185]) {
    R.box('back', [R.d - 26, -W + 20, z], [R.d, -110, z + 2.5], 'chrome');
    R.box('back', [R.d - 26, 90, z], [R.d, W - 150, z + 2.5], 'chrome');
  }
  for (let i = 0; i < 12; i++) R.prop(FOOD[i % FOOD.length], R.d - 13, -440 + i * 27, 152.5, 180, { solid: false });
  for (let i = 0; i < 9; i++) R.prop(i % 3 ? 'can_milk' : 'jug', R.d - 13, 105 + i * 25, 152.5, 180, { solid: false });
  R.box('door2', [R.d - 3, W - 125, 0], [R.d, W - 35, 208], 'steel'); R.box('door2', [R.d - 4, W - 95, 130], [R.d - 3, W - 65, 175], 'black_gloss');
  // the booths: red benches back to back along the front windows and the right wall, pale tables with a chrome edge
  const seat = (x0, x1, y0, y1, back) => {
    R.box('booths', [x0, y0, 0], [x1, y1, 14], 'black_matte');
    R.box('booths', [x0, y0, 14], [x1, y1, 46], 'leather_red');
    if (back === 'y0') R.box('booths', [x0, y0 - 10, 0], [x1, y0, 105], 'leather_red'); else R.box('booths', [x0, y1, 0], [x1, y1 + 10, 105], 'leather_red');
    if (back === 'y0') R.box('booths', [x0, y0 - 10, 105], [x1, y0, 108], 'chrome'); else R.box('booths', [x0, y1, 105], [x1, y1 + 10, 108], 'chrome');
    R.block([x0, y0 - 10, 0], [x1, y1 + 10, 105], 1);
  };
  const table = (x0, x1, y) => {
    R.box('booths', [x0, y - 34, 72], [x1, y + 34, 76], 'fridge_white'); R.box('booths', [x0 - 1, y - 35, 72.5], [x1 + 1, y + 35, 75.5], 'chrome');
    R.cyl('booths', [(x0 + x1) / 2, y, 37], 72, 4, 'chrome', { n: 16 }); R.cyl('booths', [(x0 + x1) / 2, y, 1.5], 3, 24, 'chrome', { n: 24 });
    R.block([x0, y - 34, 0], [x1, y + 34, 76], 1);
    const m = (x0 + x1) / 2;
    R.prop('box_salt', x0 + 16, y + 8, 76, 0, { solid: false, scale: 0.7 }); R.prop('bottle', x0 + 14, y - 8, 76, 0, { solid: false, scale: 0.6 });
    hangLamp(R, 'pendant', m, y, { lm: 900, k: 2800, type: 'point', reach: 600, shadow: false });
  };
  for (const s of [-1, 1]) for (const y of [s * 180, s * 390]) {
    seat(14, 134, y - 82, y - 42, 'y0'); seat(14, 134, y + 42, y + 82, 'y1'); table(20, 130, y);
  }
  seat(230, 350, W - 176, W - 136, 'y0'); seat(230, 350, W - 52, W - 12, 'y1'); table(236, 346, W - 94);
  seat(400, 520, W - 176, W - 136, 'y0'); seat(400, 520, W - 52, W - 12, 'y1'); table(406, 516, W - 94);
  // a jukebox on the left wall, the menu board, pictures, a clock
  const jf = F(330, -W, 90);
  R.fb('jukebox', jf, [0, -42, 0], [48, 42, 92], 'paint_red'); R.fb('jukebox', jf, [0, -36, 92], [42, 36, 145], 'panels'); R.fb('jukebox', jf, [48, -34, 14], [49.5, 34, 58], 'chrome');
  R.fb('jukebox', jf, [0, -44, 0], [50, -40, 150], 'chrome'); R.fb('jukebox', jf, [0, 40, 0], [50, 44, 150], 'chrome'); R.fb('jukebox', jf, [0, -44, 146], [50, 44, 150], 'chrome');
  R.fglow(jf, [48.2, -39, 62], [49, 39, 66], [1, 0.25, 0.5], 1800); R.fglow(jf, [42.2, -34, 96], [42.6, 34, 140], [1, 0.7, 0.3], 500); R.fglow(jf, [50, -43, 4], [50.5, -41, 144], [0.2, 0.8, 1], 1600); R.fglow(jf, [50, 41, 4], [50.5, 43, 144], [0.2, 0.8, 1], 1600);
  R.fblock(jf, [0, -44, 0], [50, 44, 150], 1);
  R.lamp({ type: 'point', at: fpt(jf, 75, 0, 90), lm: 350, k: 3000, reach: 260 });
  R.prop('chalkboard', 480, -W + 70, 0, 60);
  R.prop('picture_a', 200, -W + 2.4, 165, 90); R.prop('picture_b', 440, -W + 2.4, 175, 90); R.prop('clock', R.d - 2.4, -20, 245, 180, { scale: 1.4 });
  // a pink strip of light round the top of the back wall
  R.glow([R.d - 1.6, -W + 4, 268], [R.d - 0.4, W - 4, 271], [1, 0.22, 0.42], 2200);
  R.lamp({ type: 'rect', at: [R.d - 6, 0, 270], look: [R.d - 200, 0, 150], lm: 700, k: 2000, reach: 420, w: 900, h: 4 });
  R.prop('fan', 430, 150, R.h - 51.6, 0, { solid: false }); R.prop('fan', 430, -150, R.h - 51.6, 30, { solid: false });
  for (const y of [-300, 0, 300]) { panelLight(R, 300, y, { lm: 3000, k: 3500, shadow: y === 0 }); panelLight(R, 700, y, { lm: 3200, k: 3800 }); }
  R.spot('till', CX - 55, 250, { yaw: 0, r: 75 });
  R.spot('clerk', CX + 105, 240, { yaw: 180, r: 40 });
  R.shot('in', [60, -20, 165], [700, 60, 105]);
  R.shot('counter', [330, 300, 165], [700, -60, 110]);
  R.shot('booths', [500, -60, 170], [60, 330, 70]);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ the jeweller's

function jeweller() {
  const R = new Room('jeweller', 'JEWELLER', { w: 800, d: 860, h: 340, ev: 6.5, wb: 4750, kind: 'jeweller' });
  const W = 400, D = R.d, still = { solid: false };
  const front = F(0, 0, 0), back = F(D, 0, 180), left = F(0, -W, 90), right = F(0, W, -90);          // (on them: left ly = -x, right ly = x, back ly = -y)
  const holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', 0, { frame: 'black_gloss' }));
  for (const s of [-1, 1]) holes.front.push(windowIn(R, 'front', s < 0 ? -192 : 62, s < 0 ? -62 : 192, 84, 224, { frame: 'black_gloss', sill: false, nits: 900, light: 0.5 }));
  shell(R, { floor: 'grout', floorTop: -2.1, ceiling: 'plaster_ivory', walls: { front: 'lacquer_ivory', back: 'lacquer_ivory', left: 'lacquer_ivory', right: 'lacquer_ivory' }, holes, skirting: false });
  // the floor: grey marble in slabs, two black bands with brass lines let into it; a rug where people wait
  R.prop('jfloor', D / 2, 0, -2.05, 0, still); R.prop('jrug', 345, 0, 0.1, 90, still);

  // the ceiling: lower round the edge, a recess in the middle with its light out of sight, a cornice, and the chandelier from its rose
  const Z = 324;
  R.box('soffit', [0, -W, Z], [90, W, R.h], 'plaster_ivory'); R.box('soffit', [770, -W, Z], [D, W, R.h], 'plaster_ivory');
  R.box('soffit', [90, -W, Z], [770, -298, R.h], 'plaster_ivory'); R.box('soffit', [90, 298, Z], [770, W, R.h], 'plaster_ivory');
  R.prop('jcornice', D / 2, 0, Z - 15, 0, still); R.prop('jcove', 430, 0, Z, 0, still);
  for (const s of [-1, 1]) {
    R.lamp({ type: 'rect', at: [430, s * 296.4, Z + 5], look: [430, s * 262, R.h], lm: 5200, k: 3600, reach: 520, w: 660, h: 2, shadow: true });
    R.lamp({ type: 'rect', at: [430 + s * 338.4, 0, Z + 5], look: [430 + s * 304, 0, R.h], lm: 4600, k: 3600, reach: 520, w: 580, h: 2, shadow: true });
    R.glow([96, Math.min(s * 295.2, s * 296.2), Z + 3.2], [764, Math.max(s * 295.2, s * 296.2), Z + 4], [1, 0.9, 0.76], 700);
  }
  R.prop('jrose', 330, 0, R.h - 6.6, 0, still);
  const C = 0.66, cz = R.h - 6.4 - 174.5 * C;
  R.prop('jchandelier', 330, 0, cz, 12, { scale: C, solid: false });
  for (let i = 0; i < 6; i++) { const a = (i + 0.5) / 6 * Math.PI * 2; R.lamp({ type: 'point', at: [330 + 38 * Math.cos(a), 38 * Math.sin(a), cz + 97 * C], lm: 1050, k: 3100, reach: 1000, soft: 1.6, shadow: true }); }
  const down = (x, y, look, lm, cone, o = {}) => {          // a small lamp let into the lower ceiling, turned at something
    const h = o.h ?? Z;
    R.cyl('lights', [x, y, h - 0.5], 1.0, 4.6, 'brass', { n: 28 });
    R.glow([x - 2.2, y - 2.2, h - 1.3], [x + 2.2, y + 2.2, h - 1.05], [1, 0.93, 0.82], 5200);
    R.lamp({ type: 'spot', at: [x, y, h - 2.4], look, lm, k: o.k ?? 3700, reach: 700, cone, soft: 2.2, shadow: o.shadow ?? true });
  };

  // the walls: a black marble foot, panels of silk between fluted pilasters, lamps on those
  const foot = (f, a, b) => { R.fb('trim', f, [0, a, 0], [1.7, b, 14.5], 'marble_black'); R.fb('trim', f, [0, a, 14.5], [1.9, b, 15.2], 'brass'); };
  foot(left, -D, 0); foot(right, 0, D); foot(front, -W, -57); foot(front, 57, W); foot(back, -W, -230); foot(back, 230, W);
  const tall = { off: 0, scale: [1, 1, 1.1] };
  const lampOn = (f, ly) => {
    R.hang('jpilaster', f, ly, 0, tall); R.hang('jsconce', f, ly, 196, { off: 3.4 });
    R.lamp({ type: 'point', at: fpt(f, 14, ly, 214), lm: 260, k: 2900, reach: 420, soft: 3.4, shadow: true });
  };
  for (const [f, s] of [[left, -1], [right, 1]]) {
    for (const [x, n] of [[107, 160], [330, 190], [560, 190], [772, 160]]) R.hang('jpanel_' + n, f, s * x, 22, { off: 0 });
    lampOn(f, s * 215); lampOn(f, s * 445); lampOn(f, s * 675);
  }
  for (const s of [-1, 1]) { R.hang('jpanel_160', front, s * 308, 22, { off: 0 }); R.hang('jpilaster', front, s * 211, 0, tall); R.hang('jpanel_160', back, s * 316, 22, { off: 0 }); }

  // the cases: a cabinet, what is laid out in it, what is taken, its glass (pieces that break) and the splinters it leaves; its light hidden under
  // the edge you lean on, and two small lamps over it
  let n = 0;
  const kase = (x, y, yaw, len, what) => {
    const f = F(x, y, yaw), k = n++, G = `glass${k}`, H = len / 2;          // (local +x is the customer's side)
    R.fprop('jcase_' + len, f, -0.85, 0, 0, 0, still);
    R.fprop('jd_' + what, f, 0, 0, 86, 0, still); R.fprop('jw_' + what, f, 0, 0, 86, 0, { take: k, solid: false });
    R.fprop('jshards_' + len, f, 0, 0, 86.3, 0, { take: 200 + k, solid: false });
    for (const e of [29.1, -29.7]) R.fb(G, f, [e, -H + 1.1, 84.6], [e + 0.6, H - 1.1, 111.6], 'glass_clear');
    for (const e of [-H + 0.3, H - 0.9]) R.fb(G, f, [-28.9, e, 84.6], [28.9, e + 0.6, 111.6], 'glass_clear');
    R.fb(G, f, [-29, -H + 1, 111.7], [29, H - 1, 112.3], 'glass_clear');
    R.fglow(f, [27.7, -H + 3, 110.0], [28.7, H - 3, 110.35], [1, 0.96, 0.88], 2400);
    R.lamp({ type: 'rect', at: fpt(f, 27.6, 0, 109.6), look: fpt(f, -8, 0, 84), lm: 900, k: 4100, reach: 150, w: len - 8, h: 1.2, shadow: true });
    for (const e of [-len * 0.27, len * 0.27]) { const p = fpt(f, 46, e), q = fpt(f, -2, e * 0.92, 86); down(p[0], p[1], q, 1500, 22, { h: Math.abs(p[1]) > 298 || p[0] > 770 ? Z : R.h, k: 4000 }); }
    R.fblock(f, [-30, -H, 0], [31, H, 113], 1);
    const s = fpt(f, 75, 0);
    R.spot('case', s[0], s[1], { yaw: yaw + 180, r: 62 });
    return f;
  };
  const c0 = kase(330, -W + 34, 90, 190, 'engage'), c1 = kase(560, -W + 34, 90, 190, 'stones');
  const c2 = kase(330, W - 34, -90, 190, 'times'), c3 = kase(560, W - 34, -90, 190, 'gold');
  const c4 = kase(640, 0, 180, 220, 'high');
  // on them
  R.fprop('jmirror', c0, -14, 62, 112.3, 24, { take: 100, solid: false }); R.fprop('jcardholder', c0, 2, -78, 112.3, 8, { take: 100, solid: false });
  R.fprop('jgifts', c1, -14, 58, 112.3, -6, { take: 101, solid: false });
  R.fprop('jtray_look', c2, 4, -40, 112.3, 10, { take: 102, solid: false });
  R.fprop('jbag_green', c3, -13, -64, 112.3, 16, { take: 103, solid: false }); R.fprop('jbag_ivory', c3, -15, -34, 112.3, -12, { take: 103, solid: false });
  R.fprop('jtray_look', c4, -2, 34, 112.3, 178, { take: 104, solid: false }); R.fprop('jmirror', c4, 4, 84, 112.3, -22, { take: 104, solid: false });
  R.fprop('pinpad', c4, 6, -78, 112.3, 10, { take: 104, solid: false }); R.fprop('jbell', c4, 14, -52, 112.3, 0, { take: 104, solid: false }); R.fprop('jcardholder', c4, 12, -26, 112.3, -6, { take: 104, solid: false });

  // lit cases on the walls over two of them, big photographs over the other two and by the door
  const vitrine = (f, ly, what) => {
    const z = 134;
    R.hang('jvitrine', f, ly, z, { off: 1.8 }); R.fprop(what, f, 1.8 + 11.2, ly, z + 3.5, 0, still);
    R.fb('vitrines', f, [20.6, ly - 71.8, z + 3.2], [21.2, ly + 71.8, z + 82.8], 'glass_clear'); R.fb('vitrines', f, [3.8, ly - 71.6, z + 43.1], [20.4, ly + 71.6, z + 43.7], 'glass_clear');
    R.fglow(f, [19.8, ly - 71, z + 81.2], [21.0 - 0.6, ly + 71, z + 81.5], [1, 0.96, 0.88], 2400);
    R.lamp({ type: 'rect', at: fpt(f, 19.6, ly, z + 80.9), look: fpt(f, 8, ly, z + 8), lm: 1500, k: 4000, reach: 190, w: 140, h: 1.4, shadow: true });
    R.fb('vitrines', f, [19.4, ly - 71.6, z + 42.4], [20.6, ly + 71.6, z + 43.9], 'steel_brushed'); R.fglow(f, [19.7, ly - 70, z + 42.0], [20.4, ly + 70, z + 42.4], [1, 0.96, 0.88], 1800);
    R.lamp({ type: 'rect', at: fpt(f, 20, ly, z + 41.6), look: fpt(f, 8, ly, z + 6), lm: 800, k: 4000, reach: 120, w: 140, h: 1, shadow: true });
  };
  vitrine(left, -330, 'jn_wallneck'); vitrine(right, 330, 'jn_wallwatch');
  const photo = (key, f, ly, z) => {
    R.hang(key, f, ly, z, { off: 0.7 });
    const p = fpt(f, 74, ly); down(p[0], p[1], fpt(f, 0, ly, z + 46), 1500, 30, { h: Math.abs(p[1]) > 298 && p[0] > 90 && p[0] < 770 ? Z : p[0] < 90 || p[0] > 770 ? Z : R.h, k: 3800 });
  };
  photo('jphoto_neck', left, -560, 150); photo('jphoto_gold', right, 560, 150); photo('jphoto_pearl', left, -107, 116); photo('jphoto_ruby', right, 107, 116);

  // the back wall: three lit bays with the finest pieces, the name over them
  R.hang('jniche', back, 0, 0, { off: 0 }); R.fprop('jn_niche', back, 18.5, 0, 66, 0, still); R.hang('jheader', back, 0, 257, { off: 0 });
  R.block([D - 36, -230, 0], [D, 230, 256], 1);
  for (const [a, b] of [[-226.6, -79.4], [-73.6, 78.4], [79.6, 226.6]]) {
    const m = (a + b) / 2;
    R.fb('niche_glass', back, [5.4, a, 159.5], [30, b, 160.1], 'glass_clear');
    R.fglow(back, [28.4, a + 1, 247.0], [30.4, b - 1, 247.4], [1, 0.95, 0.86], 2400);
    R.lamp({ type: 'rect', at: fpt(back, 29.2, m, 246.4), look: fpt(back, 14, m, 60), lm: 4300, k: 3800, reach: 420, w: b - a - 4, h: 2, shadow: true });
    // a second light under the glass shelf's front edge, for what stands below
    R.fb('niche_glass', back, [30, a, 158.9], [31.2, b, 160.3], 'steel_brushed'); R.fglow(back, [30.2, a + 2, 158.5], [31, b - 2, 158.9], [1, 0.95, 0.86], 2000);
    R.lamp({ type: 'rect', at: fpt(back, 30.6, m, 158), look: fpt(back, 15, m, 78), lm: 1900, k: 3800, reach: 260, w: b - a - 6, h: 1.2, shadow: true });
  }
  { const s = [D - 64, 0]; for (const y of [-130, 0, 130]) down(s[0], y, [D - 8, y, 282], 700, 34, { h: Z, k: 3300, shadow: y === 0 }); }          // (on the name)

  // the windows' cabinets, their goods to the street; flowers by the door; seats
  for (const s of [-1, 1]) {
    R.hang('jwindow', front, s * 127, 0, { off: 0 }); R.fprop('jn_window', front, 17, s * 127, 86.4, 0, still); R.fblock(front, [0, s * 127 - 68, 0], [40, s * 127 + 68, 95], 1);
    down(26, s * 127, [16, s * 127, 96], 900, 40, { k: 4000 });
    R.prop('jplinth', 62, s * (W - 44), 0.1, 0); R.prop('jtulips', 62, s * (W - 44), 90.1, s * 64, { scale: 1.12, solid: false });
    down(84, s * (W - 58), [60, s * (W - 44), 120], 1100, 28, { k: 3700 });
  }
  R.prop('ottoman', 200, -230, 0, 0); R.prop('ottoman', 200, 230, 0, 0);
  R.prop('barmchair', 772, 318, 0.1, 208); R.prop('bplanter', 804, -346, 0.1, 0); R.prop('bpalm', 804, -346, 50.5 - 33.8 * 0.8 + 1, 40, { scale: 0.8, solid: false });
  for (const s of [-1, 1]) down(748, s * 318, [772, s * 318, 0], 1700, 44, { k: 3700 });

  for (const [x, y] of [[175, -130], [175, 130], [470, -150], [470, 150], [740, -100], [740, 100]]) down(x, y, [x, y, 0], 1500, 48, { h: R.h, k: 3700, shadow: x < 200 || x > 700 });          // (where people stand)

  // what a building has to have, and what a jeweller has more of
  R.prop('camera', 40, W - 22, Z - 26, -40, still); R.prop('camera', D - 60, -W + 22, Z - 26, 140, still);
  R.hang('fdome', F(430, 0, 0), 0, R.h - 9, { off: 90 }); R.prop('fdome', 215, 262, R.h - 9, 0, still); R.prop('fdome', 690, -262, R.h - 9, 0, still);
  R.hang('fkeypad', front, -66 + 2, 134, { off: 1.9, scale: 1 }); R.hang('fpull', front, 66 - 2, 120, { off: 0.1 }); R.hang('fexit', front, 0, 236, { off: 0.1 }); R.hang('fstrobe', back, -266, 262, { off: 0.1 });
  for (const [x, y] of [[150, 0], [480, 0], [640, -190], [640, 190]]) R.prop('fsprinkler', x, y, R.h - 4.2, 0, still);
  R.prop('fsmoke', 215, 0, R.h - 5.4, 0, still); R.prop('fsmoke', 560, 0, R.h - 5.4, 0, still);
  for (const [x, y] of [[215, -190], [215, 190], [480, -190], [480, 190]]) R.prop('fspeaker', x, y, R.h - 1.4, 0, still);
  for (const [f, ly] of [[left, -30], [left, -842], [right, 30], [right, 842]]) R.hang('fsocket', f, ly, 30, { off: 0.1 });
  extinguisher(R, left, -826);

  // where people have stood
  for (const [x, y, w, a] of [[330, -290, 160, 20], [560, 290, 160, 200], [180, 0, 190, 90], [735, 0, 170, 30]]) R.mark('scuffs_floor', F(x, y, a), 0, 0, 0, w, w * 0.7, { up: true, deep: 6 });

  R.spot('clerk', 735, 0, { yaw: 180, r: 40 });
  // who is there: another who works there, and people looking
  R.person('Idle_Counter', 735, -84, 172, { staff: true, z: 0.1 });
  R.person('Idle_Browse', 372, -303, -93, { z: 0.1 }); R.person('Idle_Think', 520, 292, 84, { z: 0.1 });

  R.shot('in', [60, 0, 165], [700, 0, 128]);
  R.shot('case', [420, -240, 165], [330, -W + 20, 90]);
  R.shot('back', [480, 180, 160], [840, -60, 130]);
  R.shot('left', [470, 210, 165], [300, -400, 120]);
  R.shot('right', [180, -170, 165], [470, 400, 125]);
  R.shot('high', [560, -34, 150], [650, 10, 92], 62);
  R.shot('door', [560, 60, 168], [0, -60, 140]);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ an office

function safeBox(R, P, f, k) {
  // a steel safe (local +x is its front): the box, its door a piece of its own (take), what is inside behind it
  R.fb(P, f, [0, -32, 0], [4, 32, 84], 'paint_dark'); R.fb(P, f, [4, -32, 0], [50, -27, 84], 'paint_dark'); R.fb(P, f, [4, 27, 0], [50, 32, 84], 'paint_dark');
  R.fb(P, f, [4, -27, 0], [50, 27, 6], 'paint_dark'); R.fb(P, f, [4, -27, 78], [50, 27, 84], 'paint_dark'); R.fb(P, f, [4, -27, 42], [44, 27, 43.5], 'steel');
  const D = `take${k}`;
  for (let i = 0; i < 4; i++) for (let j = 0; j < 3; j++) R.fb(D, f, [18, -22 + i * 11, 6 + j * 3], [34, -13 + i * 11, 8.8 + j * 3], 'cash');
  for (let i = 0; i < 3; i++) R.fb(D, f, [16, -18 + i * 13, 43.5], [36, -9 + i * 13, 48], 'gold');
  const L = `glass${k}`;          // (its door goes when it is open, as a case's glass does)
  R.fb(L, f, [48, -28, 4], [54, 28, 80], 'paint_grey'); R.fc(L, f, [56, -8, 48], 4, 6, 'chrome', { axis: 'x', n: 24 }); R.fc(L, f, [58.5, -8, 48], 1, 4.4, 'black_gloss', { axis: 'x', n: 24 });
  R.fb(L, f, [54, 10, 40], [58, 13, 56], 'chrome');
  R.fblock(f, [0, -32, 0], [58, 32, 84], 1);
}

function office() {
  const R = new Room('office', 'OFFICE', { w: 960, d: 1050, h: 290, ev: 7.4, wb: 4800, kind: 'office' });
  const W = 480, holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', -330, { frame: 'steel' }));
  holes.front.push(windowIn(R, 'front', -190, 440, 90, 250, { frame: 'steel', sill: false, nits: 2300, blinds: 0.35 }));
  holes.right.push(windowIn(R, 'right', 160, 560, 90, 250, { frame: 'steel', sill: false, nits: 2300, blinds: 0.5 }));
  shell(R, { floor: 'mat', ceiling: 'ceiling', walls: { front: 'stucco', back: 'stucco', left: 'stucco_sage', right: 'stucco' }, holes, skirting: 'paint_grey' });
  for (let x = 30; x < R.d; x += 60) R.box('trim', [x - 0.8, -W, R.h - 0.6], [x + 0.8, W, R.h], 'tbar');
  for (let y = -W + 30; y < W; y += 60) R.box('trim', [0, y - 0.8, R.h - 0.6], [R.d, y + 0.8, R.h], 'tbar');
  // desks in a row, face to face: pale tops, grey legs, a screen between, a laptop, papers, a lamp, a chair
  let take = 0;
  const desk = (x, y, yaw, taken) => {
    const f = F(x, y, yaw);          // (local +x is the side you sit at)
    R.fb('desks', f, [-40, -80, 71], [40, 80, 74.6], 'kitchen_wood');
    for (const e of [-77, 73]) R.fb('desks', f, [-36, e, 0], [36, e + 4, 71], 'steel');
    R.fb('desks', f, [-43, -78, 60], [-41, 78, 118], 'metal_blue');
    R.fb('desks', f, [-30, 36, 8], [34, 72, 70], 'paint_grey'); for (const z of [28, 49]) R.fb('desks', f, [34, 37, z], [34.4, 71, z + 0.8], 'black_matte');
    R.fblock(f, [-43, -80, 0], [40, 80, 118], 1);
    const p = { solid: false };
    if (taken) { p.take = take++; const s = fpt(f, 88, -30); R.spot('loot', s[0], s[1], { yaw: yaw + 180, r: 60 }); }
    R.fprop('laptop', f, -6, -18, 74.6, 0, { ...p, scale: 0.62 });
    R.fprop('notebook', f, 14, 32, 74.6, 84, { solid: false, scale: 0.6 }); R.fprop('stationery', f, -26, 58, 74.6, 0, { solid: false });
    R.fprop('desk_lamp', f, -20, -62, 74.6, 35, { solid: false, scale: 0.75 });
    if (!taken) R.fprop('green_chair', f, 72, -8, 0, 180 + 12);
  };
  desk(400, -120, 180, true); desk(484, -120, 0, false); desk(400, 60, 180, false); desk(484, 60, 0, true);
  // the manager's corner behind glass: a big desk, bookcases, the safe
  const PX = 730;
  for (const [a, b] of [[-W, -W + 330], [-W + 430, 0]]) {
    R.box('partition', [PX, a, 0], [PX + 6, b, 10], 'steel'); R.box('partition', [PX, a, 252], [PX + 6, b, 258], 'steel');
    for (let y = a; y < b; y += 110) R.box('partition', [PX, y, 10], [PX + 6, y + 5, 252], 'steel');
    R.box('partition', [PX, b - 5, 10], [PX + 6, b, 252], 'steel');
    R.box('partition_glass', [PX + 2, a, 10], [PX + 3.5, b, 252], 'glass');
    R.block([PX, a, 0], [PX + 6, b, 258], 1);
  }
  R.box('partition', [PX, -W, 258], [PX + 6, 6, R.h], 'stucco');
  R.box('partition', [PX, 0, 0], [R.d, 6, R.h], 'stucco'); R.block([PX, 0, 0], [R.d, 6, R.h], 0);
  R.box('floor_bits', [790, -400, 0], [1000, -110, 1.1], 'rug');
  R.box('desks', [842, -340, 71], [932, -160, 75.6], 'door_wood'); R.box('desks', [846, -336, 0], [928, -300, 71], 'panels'); R.box('desks', [846, -200, 0], [928, -164, 71], 'panels'); R.box('desks', [846, -300, 30], [850, -200, 71], 'panels');
  R.block([842, -340, 0], [932, -160, 76], 1);
  R.prop('laptop', 890, -240, 75.6, 0, { solid: false, scale: 0.62, take: take }); take++; R.spot('loot', 975, -310, { yaw: 150, r: 55 });
  R.prop('books', 870, -300, 75.6, 100, { solid: false, scale: 0.6 }); R.prop('desk_lamp', 868, -190, 75.6, 20, { solid: false, scale: 0.8 });
  R.prop('green_chair', 965, -235, 0, 180);
  R.prop('bookcase', R.d - 32, -390, 0, 180);
  safeBox(R, 'safe', F(R.d, -70, 180), take); { const p = fpt(F(R.d, -70, 180), 105, 0); R.spot('safe', p[0], p[1], { yaw: 0, r: 60 }); take++; }
  R.prop('gold_vase', R.d - 28, -84, 84, 0, { solid: false }); R.prop('books', R.d - 26, -58, 84, 180, { solid: false, scale: 0.6 });
  R.prop('picture_b', R.d - 1.5, -230, 165, 180);
  hangLamp(R, 'pendant', 890, -250, { lm: 1300, k: 3000, type: 'point', reach: 700 });
  // a meeting table on the other side, a screen on the wall, filing, plants, a sofa by the window for those who wait
  R.box('meeting', [780, 170, 71], [1000, 330, 75], 'kitchen_wood'); for (const x of [800, 974]) R.box('meeting', [x, 230, 0], [x + 6, 270, 71], 'steel');
  R.block([780, 170, 0], [1000, 330, 75], 1);
  for (const [x, y, a] of [[830, 130, 90], [930, 130, 80], [830, 372, -90], [930, 372, -100]]) R.prop('dining_chair', x, y, 0, a);
  R.box('meeting', [R.d - 6, 170, 110], [R.d - 1, 330, 200], 'black_gloss');
  R.glow([R.d - 6.4, 174, 114], [R.d - 6, 326, 196], [0.3, 0.55, 0.9], 130);
  R.prop('jug', 890, 250, 75, 0, { solid: false }); R.prop('notebook', 850, 215, 75, 90, { solid: false, scale: 0.6 });
  for (const x of [300, 420, 540]) R.prop('drawers', x, -W + 26, 0, 90, { scale: [1, 0.95, 0.7] });
  R.prop('plant_big', 620, -W + 45, 0, 40); R.prop('plant_mid', 650, W - 50, 0, 0); R.prop('plant_big', R.d - 45, W - 50, 0, 0);
  R.prop('sofa', 60, 250, 0, 0); R.prop('coffee_table', 165, 250, 0, 90); R.prop('books', 165, 230, 39, 0, { solid: false, scale: 0.5 }); R.prop('plant_small', 165, 280, 39, 0, { solid: false });
  // the front desk by the door
  R.box('reception', [215, -400, 0], [275, -250, 105], 'panels'); R.box('reception', [208, -406, 105], [282, -244, 110], 'marble'); R.block([208, -406, 0], [282, -244, 110], 1);
  R.prop('vase', 245, -270, 110, 0, { solid: false }); R.prop('stationery', 250, -360, 110, 90, { solid: false });
  R.prop('clock', 1 + 1.4, -430, 200, 0); R.prop('fire_alarm', 1.4, -230, 150, 0); extinguisher(R, F(0, 0, 0), -255);
  R.prop('camera', 40, W - 22, R.h - 26, -40, { solid: false });
  for (const x of [200, 480]) for (const y of [-330, -30, 270]) panelLight(R, x, y, { lm: 4200, k: 4200, shadow: y === -30 });
  panelLight(R, 890, 250, { lm: 4200, k: 4000, shadow: true }); panelLight(R, 890, -300, { lm: 2600, k: 3500 });
  R.shot('in', [60, -330, 165], [700, 60, 100]);
  R.shot('desks', [640, 250, 175], [380, -140, 80]);
  R.shot('safe', [780, -400, 170], [1040, -60, 60]);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ someone's house

function house() {
  const R = new Room('house', 'SOMEONE\'S HOUSE', { w: 1000, d: 1100, h: 275, ev: 5.8, wb: 4100, kind: 'house' });
  const W = 500, holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', -60, { frame: 'paint_white' }));
  holes.front.push(windowIn(R, 'front', 130, 440, 70, 225, { blinds: 0.3 }));
  holes.front.push(windowIn(R, 'front', -440, -190, 70, 225, { blinds: 0.6 }));
  holes.right.push(windowIn(R, 'right', 200, 480, 70, 225, {}));
  shell(R, { floor: 'parquet', ceiling: 'ceiling', walls: { front: 'stucco_warm', back: 'stucco_warm', left: 'stucco_sage', right: 'stucco_warm' }, holes });
  // the bedroom (back left) and the kitchen (back right), each through a doorway
  const PX = 640;
  const seg = [[-W, -240], [-145, 150], [245, W]];
  for (const [a, b] of seg) { R.box('partition', [PX, a, 0], [PX + 20, b, R.h], 'stucco_warm'); R.block([PX, a, 0], [PX + 20, b, R.h], 0); }
  for (const [a, b] of [[-240, -145], [150, 245]]) R.box('partition', [PX, a, 212], [PX + 20, b, R.h], 'stucco_warm');
  doorway(R, 'partition', F(PX + 20, 0, 0), -240, -145, { t: 20, leaf: 'door_wood' }); doorway(R, 'partition', F(PX + 20, 0, 0), 150, 245, { t: 20 });
  R.box('partition', [PX + 20, 0, 0], [R.d, 20, R.h], 'stucco_warm'); R.block([PX + 20, 0, 0], [R.d, 20, R.h], 0);
  let take = 0;
  const loot = (x, y, yaw, r = 55) => { R.spot('loot', x, y, { yaw, r }); return take++; };
  // the living room: a big sofa to the television, a fireplace, a grandfather clock, bookcases
  R.box('floor_bits', [230, 150, 0], [520, 420, 1.0], 'rug');
  R.prop('sofa_big', 560, 285, 0, 180); R.prop('pillows', 575, 340, 40, 180, { solid: false, scale: 0.8 });
  R.prop('round_table', 380, 285, 0, 0, { scale: 0.85 }); R.prop('books', 380, 270, 41.5, 40, { solid: false, scale: 0.55 }); R.prop('plant_small', 400, 310, 41.5, 0, { solid: false });
  R.prop('sideboard', 28, 285, 0, 0, { scale: [1, 0.8, 0.9] });
  { const t = loot(100, 285, 180); R.prop('tv_old', 30, 285, 61.2, 0, { solid: false, scale: 1.25, take: t }); }
  R.prop('boombox', 28, 370, 61.2, 0, { solid: false, scale: 0.6 });
  R.prop('lounge_chair', 230, 90, 0, 60); R.prop('side_table', 300, 60, 0, 0); R.prop('desk_lamp', 300, 60, 55, 80, { solid: false, scale: 0.8 });
  { const a = glowAt('desk_lamp', 300, 60, 55, 80); R.lamp({ type: 'spot', at: a, look: [a[0], a[1] + 20, 0], lm: 420, k: 2700, reach: 450, cone: 60, shadow: true }); }
  R.prop('grandfather_clock', PX - 24, 60, 0, 180);
  R.prop('picture_c', PX - 1.4, 330, 175, 180, { scale: 1.3 });
  const ff = F(400, -W, 90);          // the fireplace on the left wall
  R.fb('hearth', ff, [0, -85, 0], [34, -48, 112], 'brick'); R.fb('hearth', ff, [0, 48, 0], [34, 85, 112], 'brick'); R.fb('hearth', ff, [0, -85, 82], [34, 85, 112], 'brick');
  R.fb('hearth', ff, [0, -48, 0], [3, 48, 82], 'black_matte'); R.fb('hearth', ff, [0, -100, 0], [60, 100, 4], 'marble'); R.fb('hearth', ff, [0, -96, 112], [42, 96, 119], 'door_wood');
  R.fb('hearth', ff, [0, -60, 119], [22, 60, R.h], 'brick');
  for (let i = 0; i < 4; i++) R.fc('hearth', ff, [16, 0, 9 + i * 6], 46 - i * 7, 4, 'door_wood', { axis: 'y', n: 10 });
  R.fglow(ff, [8, -22, 30], [24, 22, 33], [1, 0.35, 0.06], 1500); R.lamp({ type: 'point', at: fpt(ff, 30, 0, 36), lm: 500, k: 1900, reach: 420, shadow: false });
  R.fblock(ff, [0, -100, 0], [42, 100, R.h], 1);
  { const p = fpt(ff, 30, -60, 119), q = fpt(ff, 90, 40); const t = loot(q[0], q[1], -90); R.fprop('gold_vase', ff, 32, 40, 119, 0, { solid: false, scale: 1.4, take: t }); R.fprop('gold_vase', ff, 32, 62, 119, 0, { solid: false, scale: 1.1, take: t }); R.prop('clock', p[0], p[1], p[2], 90, { solid: false, scale: 0.7 }); }
  R.prop('bookcase', 180, -W + 32, 0, 90);
  R.prop('armchair', 350, -330, 0, -60); R.prop('ottoman', 450, -310, 0, 0, { scale: 0.8 });
  R.prop('plant_big', 60, -W + 50, 0, 30); R.prop('plant_mid', 60, 440, 0, 0);
  R.box('floor_bits', [10, -120, 0], [130, 0, 1.1], 'mat');
  R.prop('picture_a', 1, 60, 140, 0);
  // the kitchen: units along the back and right walls, a table
  const kf = F(R.d, 260, 180);
  R.fb('kitchen', kf, [0, -240, 0], [55, 200, 10], 'black_matte'); R.fb('kitchen', kf, [0, -240, 10], [58, 200, 88], 'fridge_white'); R.fb('kitchen', kf, [0, -240, 88], [62, 200, 92], 'marble');
  for (let y = -240; y < 195; y += 55) { R.fb('kitchen', kf, [58, y + 0.4, 11], [60, y + 54.6, 87], 'paint_teal'); R.fc('kitchen', kf, [61.5, y + 27, 80], 14, 0.6, 'chrome', { axis: 'y' }); }
  R.fb('kitchen', kf, [0, -240, 92], [1.2, 200, 150], 'tiles_white');
  for (let y = -240; y < 195; y += 55) { R.fb('kitchen', kf, [0, y + 0.4, 150], [33, y + 54.6, 222], 'paint_teal'); R.fc('kitchen', kf, [34, y + 27, 156], 12, 0.6, 'chrome', { axis: 'y' }); }
  R.fblock(kf, [0, -240, 0], [62, 200, 92], 1);
  R.fb('kitchen', kf, [14, -40, 92], [50, 20, 92.4], 'steel'); R.fc('kitchen', kf, [8, -10, 107], 30, 1.2, 'chrome'); R.fc('kitchen', kf, [17, -10, 121], 18, 1.0, 'chrome', { axis: 'x' });
  R.fprop('kettle', kf, 28, -110, 92, 20, { solid: false }); R.fprop('microwave', kf, 24, 90, 92, 0, { solid: false }); R.fprop('board', kf, 28, -180, 92, 0, { solid: false }); R.fprop('bowl', kf, 30, 150, 92, 0, { solid: false });
  R.prop('table_long', 800, 340, 0, 0, { scale: [0.7, 0.85, 0.86] }); for (const [x, y, a] of [[735, 300, 0], [735, 390, 0], [868, 300, 180], [868, 390, 180]]) R.prop('dining_chair', x, y, 0, a);
  R.prop('vase', 800, 340, 75.6, 0, { solid: false, scale: 0.7 }); hangLamp(R, 'pendant', 800, 330, { lm: 1100, k: 2800, type: 'point', reach: 800 });
  R.fglow(kf, [26, -236, 149.4], [30, 196, 149.9], [1, 0.88, 0.7], 900); R.lamp({ type: 'rect', at: fpt(kf, 28, -20, 148), look: fpt(kf, 34, -20, 0), lm: 900, k: 3000, reach: 300, w: 3, h: 420 });
  // the bedroom: the bed, drawers with a jewellery box, a wardrobe with the safe beside it
  R.prop('bed', R.d - 104, -250, 0, 180); R.prop('pillows', R.d - 62, -250, 46, 180, { solid: false, scale: 0.9 });
  R.prop('nightstand', R.d - 23, -140, 0, 180); R.prop('nightstand', R.d - 23, -360, 0, 180); R.prop('desk_lamp', R.d - 22, -132, 70, 210, { solid: false, scale: 0.8 });
  { const a = glowAt('desk_lamp', R.d - 22, -132, 70, 210); R.lamp({ type: 'spot', at: a, look: [a[0] - 40, a[1] - 20, 0], lm: 380, k: 2700, reach: 450, cone: 60, shadow: true }); }
  R.prop('alarm_clock', R.d - 20, -352, 70, 190, { solid: false });
  R.prop('drawers', 760, -W + 26, 0, 90, { scale: [1, 1, 0.62] });
  { const t = loot(760, -W + 100, -90), P = `take${t}`; R.box(P, [738, -W + 12, 116.8], [782, -W + 38, 128], 'door_wood'); R.box(P, [741, -W + 15, 128], [779, -W + 35, 128.4], 'velvet');
    for (let i = 0; i < 9; i++) R.box(P, [744 + i * 4, -W + 18 + (i % 3) * 5, 128.4], [746 + i * 4, -W + 21 + (i % 3) * 5, 130], ['gold', 'gem_red', 'silver', 'gem_blue'][i % 4]); }
  R.prop('mirror', PX + 21.4, -330, 95, 0);
  safeBox(R, 'safe', F(R.d - 190, -20 + 20, -90), take); { const p = fpt(F(R.d - 190, 0, -90), 105, 0); R.spot('safe', p[0], p[1], { yaw: 90, r: 55 }); take++; }
  R.prop('plant_small', R.d - 190, -28, 84, 0, { solid: false });
  R.box('floor_bits', [780, -400, 0], [980, -90, 1.0], 'rug');
  R.prop('picture_b', R.d - 1.4, -250, 170, 180);
  hangLamp(R, 'chandelier_small', 850, -230, { lm: 2000, k: 2700, type: 'point', reach: 900 });
  for (const [x, y] of [[150, -60], [150, 300], [450, 120], [450, 400], [200, -330], [520, -200], [560, -400]]) downlight(R, x, y, { lm: 520, k: 2900, shadow: x === 150 });
  for (const [x, y] of [[760, 110], [960, 420], [960, 130], [740, 440]]) downlight(R, x, y, { lm: 900, k: 3200 });
  for (const [x, y] of [[740, -400], [740, -80], [1000, -420]]) downlight(R, x, y, { lm: 700, k: 2900 });
  R.prop('fire_alarm', 1.4, -130, 150, 0);
  R.shot('in', [60, -60, 162], [560, 200, 80]);
  R.shot('living', [150, 440, 165], [560, -200, 80]);
  R.shot('kitchen', [690, 60, 165], [1050, 400, 90]);
  R.shot('bedroom', [690, -60, 165], [1000, -400, 70]);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ the fronts

const X0 = 20;          // (how far into the wall a front's sides go, so no gap shows where the wall is not quite flat)

// The door: a frame of `s` round a pane, or a solid leaf with panels. Shut: x -18 to -13.5, hinged at y 46.
function leaf(R, o) {
  const x0 = -18, x1 = -13.5, a = -46, b = 46, H = 210, P = 'leaf';
  if (o.glass) {
    const st = o.stile ?? 9;
    R.box(P, [x0, a, 1], [x1, a + st, H], o.s); R.box(P, [x0, b - st, 1], [x1, b, H], o.s);
    R.box(P, [x0, a + st, 1], [x1, b - st, 1 + (o.kick ?? 24)], o.s); R.box(P, [x0, a + st, H - 12], [x1, b - st, H], o.s);
    if (o.mid) R.box(P, [x0, a + st, 98], [x1, b - st, 106], o.s);
    R.box(P, [-16.2, a + st, 1 + (o.kick ?? 24)], [-15.4, b - st, H - 12], 'glass');
  } else {
    R.box(P, [x0, a, 1], [x1, b, H], o.s);
    for (const [z0, z1] of o.panels || [[18, 92], [112, 196]]) for (const [p, q] of o.one ? [[-34, 34]] : [[-36, -4], [4, 36]]) {
      R.box(P, [x0 - 0.9, p, z0], [x0, q, z1], o.s2 || o.s); R.box(P, [x1, p, z0], [x1 + 0.9, q, z1], o.s2 || o.s);
    }
  }
  const h = o.handle || 'chrome';
  if (o.bar) for (const x of [x0 - 5, x1 + 5]) { R.cyl(P, [x, -36, 110], 70, 1.3, h, { n: 12 }); for (const z of [80, 140]) R.cyl(P, [(x + (x < -16 ? x0 : x1)) / 2, -36, z], 5, 0.8, h, { axis: 'x', n: 8 }); }
  else for (const x of [x0 - 1.4, x1 + 1.4]) {
    R.box(P, [Math.min(x, x < -16 ? x0 : x1), -41, 94], [Math.max(x, x < -16 ? x0 : x1), -36, 112], h);
    R.cyl(P, [x + (x < -16 ? -3 : 3), -38.5, 104], 5, 1, h, { axis: 'x', n: 10 }); R.cyl(P, [x + (x < -16 ? -5.5 : 5.5), -33.5, 104], 12, 1, h, { axis: 'y', n: 10 });
  }
  R.spot('leaf', x1, b, { r: 1 });
}
// The doorway: its lining back to the wall, the step, and what is behind the door's glass while it is shut.
function frame(R, s, o = {}) {
  const f = o.front ?? -38, wd = o.wd ?? 9, H = 212;
  R.box('front', [f, -48 - wd, 0], [X0, -48, H + wd], s); R.box('front', [f, 48, 0], [X0, 48 + wd, H + wd], s); R.box('front', [f, -48, H], [X0, 48, H + wd], s);
  if (o.over !== false) R.box('front', [f + 4, -48 - wd, H + wd], [X0, 48 + wd, 263], s);          // (over the door, up to the sign board)
  R.box('dark', [-9, -48, 0], [-7, 48, H], o.dark || 'glass_dark');
  R.box('front', [f - 4, -48 - wd, -12], [-7, 48 + wd, 0.6], o.step || 'marble');
}
// Bays either side of the door, from the frame out to the pilasters: riser, window (dark, or a lit display with things in it), and what is over them.
function bay(R, y0, y1, o) {
  const z0 = o.z0 ?? 52, z1 = o.z1 ?? 236, f = o.f ?? -34, fr = o.s;
  if (z0 > 0) R.box('front', [f, y0, -12], [X0, y1, z0], o.riser || fr);
  R.box('front', [f - 2, y0, z0], [X0, y1, z0 + 4], o.sill || fr);
  R.box('front', [f, y0, z1], [X0, y1, o.top ?? 262], fr);
  const n = o.n ?? Math.max(1, Math.round((y1 - y0) / 95));
  for (let i = 0; i <= n; i++) { const y = y0 + (y1 - y0 - 4) * i / n; R.box('front', [f + 2, y, z0 + 4], [f + 7, y + 4, z1], o.bars || fr); }
  if (o.transom) R.box('front', [f + 2, y0, o.transom], [f + 7, y1, o.transom + 4], o.bars || fr);
  if (!o.display) { R.box('front', [f + 4, y0, z0 + 4], [f + 5, y1, z1], 'glass_dark'); if (o.behind) o.behind(y0, y1, f + 5); return; }
  // a shallow lit case behind clear glass
  R.box('front', [f + 4, y0, z0 + 4], [f + 4.8, y1, z1], 'glass');
  R.box('front', [2, y0, z0 + 4], [X0, y1, z1], o.back || 'panels');
  R.box('front', [f + 7, y0, z1 - 3], [2, y1, z1], 'paint_white');
  R.glow([f + 10, y0 + 4, z1 - 3.6], [f + 14, y1 - 4, z1 - 3], o.warm || [1, 0.85, 0.65], 5000);
  o.display(y0, y1, z0 + 4, f + 8);
}
function fascia(R, half, s, o = {}) {
  const z0 = o.z0 ?? 262, z1 = o.z1 ?? 322, f = o.f ?? -42;
  R.box('front', [f, -half, z0], [X0, half, z1], s);
  R.box('front', [f - 4, -half - 3, z1], [X0, half + 3, z1 + 7], o.cap || s); R.box('front', [f - 1.5, -half, z0], [f, half, z0 + 3], o.line || 'gold'); R.box('front', [f - 1.5, -half, z1 - 3], [f, half, z1], o.line || 'gold');
  R.spot('sign', f - 0.6, 0, { z: (z0 + z1) / 2, yaw: 180, r: o.text ?? 34 });
}
const pilasters = (R, half, s, o = {}) => { for (const e of [-half, half - (o.wd ?? 20)]) {
  R.box('front', [-40, e, -12], [X0, e + (o.wd ?? 20), o.z1 ?? 262], s);
  R.box('front', [-43, e - 2, -12], [X0, e + (o.wd ?? 20) + 2, 22], s); R.box('front', [-43, e - 2, (o.z1 ?? 262) - 14], [X0, e + (o.wd ?? 20) + 2, o.z1 ?? 262], s);
} };
// An awning with a striped edge.
function awning(R, half, s1, s2, o = {}) {
  const x0 = -130, z = 256;
  R.box('awning', [x0, -half, z - 2], [-36, half, z + 1], s1);
  for (let y = -half, i = 0; y < half - 0.5; y += 22, i++) {
    R.box('awning', [x0, y, z + 1], [-36, Math.min(half, y + 22), z + 2], i % 2 ? s1 : s2);
    R.box('awning', [x0 - 1.5, y, z - 22], [x0, Math.min(half, y + 22), z + 2], i % 2 ? s1 : s2);
  }
  for (const y of [-half + 6, half - 8]) R.box('awning', [x0 + 4, y, z - 5], [-36, y + 2, z - 2], 'steel');
}
const block = (R, half, x = -40) => { R.block([x, -half, 0], [X0, -48, 330], 1); R.block([x, 48, 0], [X0, half, 330], 1); R.block([x, -48, 212], [X0, 48, 330], 1); R.block([-20, -48, 0], [X0, 48, 212], 1); };
function mk(kind, half, fn) {
  const R = new Room('front_' + kind, kind, { w: half * 2, d: 60, h: 330, ev: 12, kind, front: true });
  fn(R, half); block(R, half);
  R.shot('street', [-420, -150, 165], [0, 10, 150], 80);
  return R;
}
const row = (R, keys, x, y0, y1, z, gap = 3) => { let y = y0 + 6, i = 0; while (i < 80) { const k = keys[i++ % keys.length], s = R.sizeOf(k); if (y + s[1] > y1 - 5) break; R.prop(k, x, y + s[1] / 2, z, 180 + (R.rand() - 0.5) * 10, { solid: false }); y += s[1] + gap; } };

export function designMore() { return [liquor(), diner(), jeweller(), office(), house()]; }

export function designFronts() {
  return [
    mk('shop', 235, (R, h) => {
      pilasters(R, h, 'paint_green'); frame(R, 'paint_green'); leaf(R, { glass: true, s: 'paint_green', handle: 'gold' });
      const d = (y0, y1, z, x) => { row(R, ['can_tomatoes', 'can_beans', 'box_salt', 'milk'], x + 10, y0, y1, z); R.box('front', [x, y0 + 4, z + 62], [2, y1 - 4, z + 64], 'glass'); row(R, ['cleaner', 'jug', 'bleach', 'cleaner_pink'], x + 12, y0, y1, z + 64, 6); R.prop('crate_low', x + 17, (y0 + y1) / 2, z + 24, 0, { solid: false, scale: 0.8 }); };
      for (const [a, b] of [[-h + 20, -57], [57, h - 20]]) bay(R, a, b, { s: 'paint_green', riser: 'panels', display: d, back: 'paint_cream' });
      fascia(R, h, 'paint_green'); awning(R, h - 4, 'paint_green', 'paint_cream');
    }),
    mk('home', 130, R => {
      // an apartment house's door: a stone surround, a dark door, a lantern each side, the bells
      frame(R, 'stucco_warm', { wd: 34, front: -44, over: false }); leaf(R, { s: 'paint_navy', handle: 'gold' });
      R.box('front', [-52, -92, 246], [X0, 92, 258], 'stucco_warm'); R.box('front', [-58, -98, 258], [X0, 98, 268], 'stucco_warm');
      for (const y of [-82, 48]) { R.box('front', [-48, y, -12], [X0, y + 34, 20], 'stucco_warm'); }
      R.box('front', [-30, -130, -12], [X0, -82, 330], 'brick'); R.box('front', [-30, 82, -12], [X0, 130, 330], 'brick'); R.box('front', [-30, -82, 268], [X0, 82, 330], 'brick');
      R.box('front', [-46, -62, 118], [-44, -52, 146], 'steel'); for (let i = 0; i < 4; i++) R.box('front', [-46.8, -59, 121 + i * 6], [-46, -55, 124 + i * 6], 'black_gloss');
      for (const y of [-104, 104]) { R.box('front', [-42, y - 8, 178], [-30, y + 8, 214], 'black_matte'); R.glow([-42.6, y - 5, 182], [-41.8, y + 5, 210], [1, 0.75, 0.42], 2600); R.box('front', [-44, y - 10, 214], [-30, y + 10, 217], 'black_matte'); }
      R.spot('sign', -44.6, 0, { z: 232, yaw: 180, r: 15 });
    }),
    mk('gym', 250, (R, h) => {
      R.box('front', [-34, -h, -12], [X0, -170, 330], 'brick'); R.box('front', [-34, 170, -12], [X0, h, 330], 'brick');
      frame(R, 'black_matte'); leaf(R, { glass: true, s: 'black_matte', bar: true, mid: true });
      for (const [a, b] of [[-170, -57], [57, 170]]) bay(R, a, b, { s: 'black_matte', z0: 30, transom: 180, behind: (y0, y1, x) => { R.box('front', [x - 1.6, y0 + 14, 60], [x - 1.1, y1 - 14, 160], a < 0 ? 'paint_red' : 'paint_cream'); R.box('front', [x - 1.8, y0 + 26, 100], [x - 1.6, y1 - 26, 118], 'black_matte'); } });
      fascia(R, h, 'paint_red', { line: 'black_matte', cap: 'black_matte' });
    }),
    mk('garage', 260, (R, h) => {
      // a roller shutter beside a steel door
      R.box('front', [-34, -h, -12], [X0, -57, 262], 'plaster_grey');
      frame(R, 'paint_grey'); leaf(R, { s: 'metal_blue', one: true, panels: [[150, 190]], s2: 'black_gloss' });
      R.box('front', [-34, 57, -12], [X0, 72, 262], 'plaster_grey'); R.box('front', [-34, h - 14, -12], [X0, h, 262], 'plaster_grey');
      R.box('front', [-16, 72, 0], [X0, h - 14, 235], 'shutter'); R.box('front', [-34, 72, 235], [X0, h - 14, 262], 'black_matte'); R.box('front', [-20, 72, -12], [-6, h - 14, 4], 'black_matte');
      R.box('front', [-36, -200, 60], [-34, -90, 190], 'glass_dark'); for (const y of [-200, -147, -94]) R.box('front', [-38, y, 56], [-34, y + 4, 194], 'steel'); for (const z of [56, 123, 190]) R.box('front', [-38, -200, z], [-34, -90, z + 4], 'steel');
      fascia(R, h, 'paint_navy', { line: 'paint_yellow', cap: 'steel' });
      for (const y of [72, h - 18]) { R.box('front', [-46, y, -12], [-34, y + 4, 90], 'paint_yellow'); }
    }),
    mk('bank', 290, (R, h) => {
      // pale stone: four half columns, tall dark windows, bronze doors, a deep cornice
      R.box('front', [-24, -h, -12], [X0, -57, 330], 'marble'); R.box('front', [-24, 57, -12], [X0, h, 330], 'marble'); R.box('front', [-24, -57, 221], [X0, 57, 330], 'marble');
      frame(R, 'marble', { front: -46, wd: 12, over: false }); leaf(R, { glass: true, s: 'paint_dark', bar: true, handle: 'gold', kick: 40 });
      for (const y of [-h + 26, -92, 92, h - 26]) { R.cyl('front', [-34, y, 131], 238, 17, 'marble', { n: 28 }); R.box('front', [-58, y - 23, -12], [-10, y + 23, 14], 'marble'); R.box('front', [-56, y - 21, 248], [-10, y + 21, 262], 'marble'); }
      for (const s of [-1, 1]) { const a = s < 0 ? -h + 60 : 122, b = s < 0 ? -122 : h - 60; R.box('front', [-27, a, 40], [-24, b, 232], 'glass_dark'); for (let y = a; y <= b - 2; y += (b - a - 4) / 2) R.box('front', [-30, y, 36], [-24, y + 4, 236], 'paint_dark'); for (const z of [36, 160, 232]) R.box('front', [-30, a, z], [-24, b, z + 4], 'paint_dark'); }
      fascia(R, h, 'paint_dark', { f: -60, line: 'gold', cap: 'marble', z0: 264, text: 36 });
    }),
    mk('liquor', 225, (R, h) => {
      pilasters(R, h, 'black_matte'); frame(R, 'black_matte'); leaf(R, { glass: true, s: 'black_matte', bar: true, handle: 'steel' });
      const d = (y0, y1, z, x) => { for (const [i, dz] of [0, 58, 116].entries()) { if (dz) R.box('front', [x, y0 + 4, z + dz - 2], [2, y1 - 4, z + dz], 'glass'); row(R, i % 2 ? ['wine_white', 'fizz', 'wine_rose'] : ['wine_red', 'wine_rose', 'fizz', 'wine_white'], x + 10, y0, y1, z + dz, 5); } };
      for (const [a, b] of [[-h + 20, -57], [57, h - 20]]) bay(R, a, b, { s: 'black_matte', riser: 'brick', display: d, back: 'velvet', warm: [1, 0.6, 0.25] });
      fascia(R, h, 'black_matte', { line: 'paint_red' }); R.glow([-43.6, -h + 8, 254], [-42.4, h - 8, 257], [1, 0.12, 0.08], 6000);
    }),
    mk('diner', 270, (R, h) => {
      // chrome and teal, wide windows with a red edge
      R.box('front', [-38, -h, -12], [X0, -h + 16, 262], 'chrome'); R.box('front', [-38, h - 16, -12], [X0, h, 262], 'chrome');
      frame(R, 'chrome'); leaf(R, { glass: true, s: 'paint_red', bar: true });
      for (const [a, b] of [[-h + 16, -57], [57, h - 16]]) { bay(R, a, b, { s: 'chrome', riser: 'paint_teal', z0: 74, z1: 240, n: 2 }); for (const z of [14, 34, 54]) R.box('front', [-36, a, z], [-34, b, z + 5], 'chrome'); }
      fascia(R, h, 'paint_teal', { line: 'chrome', cap: 'chrome', text: 38 }); awning(R, h - 6, 'paint_red', 'fridge_white');
      R.glow([-44, -h + 6, 325], [-43, h - 6, 328], [1, 0.2, 0.4], 6000);
    }),
    mk('jeweller', 215, (R, h) => {
      pilasters(R, h, 'black_gloss', { wd: 24 }); frame(R, 'black_gloss'); leaf(R, { glass: true, s: 'black_gloss', bar: true, handle: 'gold' });
      const d = (y0, y1, z, x) => { R.box('front', [x, y0 + 4, z], [2, y1 - 4, z + 16], 'velvet'); const m = (y0 + y1) / 2; R.prop('bust', x + 13, m, z + 16, 180, { solid: false, scale: 0.8 }); for (const o of [-32, 32]) { R.box('front', [x + 4, m + o - 9, z + 16], [x + 22, m + o + 9, z + 34], 'velvet'); R.prop('gold_vase', x + 13, m + o, z + 34, 0, { solid: false }); } R.box('front', [x, y0 + 4, z + 88], [2, y1 - 4, z + 90], 'glass'); for (let i = -2; i <= 2; i++) R.prop('gold_vase', x + 12, m + i * 19, z + 90, i * 40, { solid: false, scale: 0.8 }); };
      for (const [a, b] of [[-h + 24, -57], [57, h - 24]]) bay(R, a, b, { s: 'black_gloss', riser: 'marble', z0: 80, z1: 224, n: 1, bars: 'gold', display: d, back: 'velvet' });
      fascia(R, h, 'black_gloss', { text: 30 });
    }),
    mk('office', 250, (R, h) => {
      R.box('front', [-36, -h, -12], [X0, -h + 12, 330], 'steel'); R.box('front', [-36, h - 12, -12], [X0, h, 330], 'steel');
      frame(R, 'steel'); leaf(R, { glass: true, s: 'steel', bar: true, stile: 6, kick: 12 });
      for (const [a, b] of [[-h + 12, -57], [57, h - 12]]) bay(R, a, b, { s: 'steel', z0: 4, z1: 256, transom: 212, n: 2 });
      R.box('front', [-120, -90, 236], [-30, 90, 246], 'steel'); R.glow([-116, -80, 235.4], [-60, 80, 236], [1, 1, 1], 2500);
      fascia(R, h, 'paint_dark', { line: 'steel', cap: 'steel' });
    }),
    mk('house', 150, R => {
      // a wooden house's porch: weatherboards, a panelled door, a small roof on posts, a letter box
      for (let z = -12; z < 326; z += 17) for (const [a, b] of [[-150, -62], [62, 150]]) R.box('front', [-24, a, z], [X0, b, z + 15.6], 'paint_cream');
      for (let z = 226; z < 326; z += 17) R.box('front', [-24, -62, z], [X0, 62, z + 15.6], 'paint_cream');
      for (const [a, b] of [[-150, -62], [62, 150]]) R.box('front', [-22.6, a, -12], [X0, b, 330], 'paint_grey');
      R.box('front', [-22.6, -62, 226], [X0, 62, 330], 'paint_grey');
      frame(R, 'paint_white', { wd: 14, front: -30, step: 'panels', over: false }); leaf(R, { s: 'paint_red', handle: 'gold' });
      R.box('front', [-110, -86, 246], [-24, 86, 254], 'paint_white'); R.box('front', [-118, -94, 254], [-24, 94, 262], 'paint_dark'); R.box('front', [-100, -80, 262], [-24, 80, 270], 'paint_dark');
      for (const y of [-84, 74]) { R.box('front', [-108, y, -12], [-98, y + 10, 246], 'paint_white'); }
      R.box('front', [-34, 92, 100], [-24, 122, 122], 'black_matte'); R.box('front', [-34, -110, 170], [-24, -96, 196], 'black_matte'); R.glow([-34.6, -108, 173], [-33.8, -98, 193], [1, 0.75, 0.42], 2600);
      R.spot('sign', -31, 0, { z: 234, yaw: 180, r: 13 });
    }),
    mk('narrow', 78, R => {
      // any place, where the wall has room for no more than its door
      frame(R, 'stucco_warm', { wd: 30, front: -40, over: false }); leaf(R, { glass: true, s: 'door_wood', mid: true, handle: 'gold' });
      R.box('front', [-46, -78, 238], [X0, 78, 276], 'paint_navy'); R.box('front', [-50, -81, 276], [X0, 81, 282], 'stucco_warm');
      R.spot('sign', -46.6, 0, { z: 257, yaw: 180, r: 17 });
    }),
  ];
}
