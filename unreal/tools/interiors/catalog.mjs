// What the interiors are made of: Poly Haven's models and surfaces (polyhaven.com, all CC0), by the names rooms.mjs uses.
//
//   node unreal/tools/interiors/catalog.mjs fetch <folder>   downloads them into <folder> (as the one-click script will on the PC) and writes
//                                                           Interiors/downloads.txt, the list the one-click script downloads from (pinned: url,
//                                                           size, md5), and tools/interiors/catalog.json for the measuring (sunset_interiors.py measure).
//
// A model: { id: Poly Haven's name, res: '1k' | '2k' (texture size), node: only the parts whose name has this (one item out of a set),
//            turn: degrees more to turn it (its front is glTF +z, Blender's -y, unless it was made facing elsewhere), scale,
//            glow: { part of a material's name: how bright it shines (nits) }, keepGlass: a model whose glass is the thing itself (a bottle);
//            every other model's glass is left out: it comes in as a solid sheet over what is behind it (a clock's face, a picture) }.
// A surface: { tex: Poly Haven's texture, res, size: metres one copy of it covers (its real size), color: tint, rough / metal: multipliers }
//            or plain values: { color, rough, metal }.
import fs from 'fs';
import path from 'path';
import crypto from 'crypto';
import { fileURLToPath } from 'url';

const here = path.dirname(fileURLToPath(import.meta.url));
export const PLUGIN = path.resolve(here, '../../Plugins/SunsetCityGame');

const m = (id, res = '1k', extra = {}) => ({ id, res, ...extra });

export const MODELS = {
  // the shop
  shelf_steel: m('steel_frame_shelves_01', '2k', { scale: 0.1 }),   // (its file is in mm as if cm: ten times too big)
  shelf_steel_narrow: m('steel_frame_shelves_02'),
  shelf_steel_big: m('steel_frame_shelves_03', '2k'),
  shelf_display: m('wooden_display_shelves_01', '1k', { turn: 90 }),          // (made with its open front to the side)
  register: m('CashRegister_01', '2k'),
  milk: m('long_life_food', '1k', { node: 'milk' }),
  can_beans: m('long_life_food', '1k', { node: 'beans' }),
  can_tomatoes: m('long_life_food', '1k', { node: 'tomatoes' }),
  tin_sardines: m('long_life_food', '1k', { node: 'sardines' }),
  tin_fish: m('russian_food_cans_01', '1k', { node: 'can_fish', scale: 2 }),          // (the set is made at half size)
  box_salt: m('russian_food_cans_01', '1k', { node: 'salt_box', scale: 2 }),
  can_milk: m('russian_food_cans_01', '1k', { node: 'can_cond', scale: 2 }),
  wine_red: m('wine_bottles_01', '1k', { node: 'bordeaux', keepGlass: true }),
  wine_white: m('wine_bottles_01', '1k', { node: 'alsace', keepGlass: true }),
  wine_rose: m('wine_bottles_01', '1k', { node: 'burgundy', keepGlass: true }),
  fizz: m('wine_bottles_01', '1k', { node: 'champagne', keepGlass: true }),
  cleaner: m('multi_cleaner_bottle'),
  cleaner_pink: m('all_purpose_cleaner'),
  bleach: m('bleach_bottle'),
  jug: m('plastic_bottle_gallon'),
  cleaner_5l: m('multi_cleaner_5_litre'),
  cigarettes: m('cigarette_pack'),
  cheese: m('CheeseBox_01'),
  croissant: m('croissant'),
  buns: m('hamburger_buns'),
  cake_berry: m('strawberry_chocolate_cake'),
  cake_carrot: m('carrot_cake'),
  lemon: m('lemon'),
  onion: m('yellow_onion'),
  carton: m('cardboard_box_01', '1k'),
  crate: m('plastic_crate_01'),
  crate_low: m('plastic_crate_02'),
  wet_sign: m('WetFloorSign_01'),
  camera: m('security_camera_02'),
  fire_alarm: m('fire_alarm'),
  clock: m('wall_clock'),
  // the apartment
  sofa: m('sofa_02', '2k'),
  armchair: m('modern_arm_chair_01', '2k'),
  lounge_chair: m('mid_century_lounge_chair', '2k'),
  coffee_table: m('modern_coffee_table_01', '2k'),
  side_table: m('side_table_01'),
  sideboard: m('modern_wooden_cabinet', '2k'),
  plant_big: m('potted_plant_01', '2k'),
  plant_mid: m('potted_plant_02', '2k'),
  plant_small: m('potted_plant_04'),
  pillows: m('throw_pillows_01'),
  pendant: m('modern_ceiling_lamp_01', '1k', { glow: { globe: 900 } }),
  desk_lamp: m('desk_lamp_arm_01', '1k', { glow: { light: 3000 } }),
  bed: m('GothicBed_01', '2k'),
  nightstand: m('ClassicNightstand_01'),
  drawers: m('drawer_cabinet'),
  dining_table: m('round_wooden_table_02'),
  dining_chair: m('dining_chair_02'),
  stove: m('electric_stove'),
  microwave: m('vintage_microwave', '1k', { scale: 0.5 }),          // (made a metre wide: half that is a real one)
  kettle: m('vintage_electric_kettle'),
  board: m('wooden_cutting_board'),
  bowl: m('wooden_bowl_01'),
  books: m('book_encyclopedia_set_01'),
  picture_a: m('hanging_picture_frame_01'),
  picture_b: m('hanging_picture_frame_02'),
  picture_c: m('fancy_picture_frame_01'),
  mirror: m('ornate_mirror_01'),
  vase: m('ceramic_vase_02'),
  alarm_clock: m('alarm_clock_01'),
  boombox: m('boombox'),
  // the gym
  bench: m('painted_wooden_bench'),
  stool: m('metal_stool_02'),
  bottle: m('plastic_thermos'),
  lamp_hanging: m('hanging_industrial_lamp', '1k', { glow: { hanging_industrial_lamp: 2500 } }),
  // the garage
  tool_cart: m('tool_cart'),
  tool_chest: m('metal_tool_chest'),
  toolbox: m('metal_toolbox'),
  jerrycan: m('metal_jerrycan'),
  barrel: m('Barrel_01'),
  generator: m('portable_generator'),
  power_box: m('power_box_01'),
  workbench: m('metal_office_desk'),
  drill: m('Drill_01'),
  oil_tin: m('oil_tin'),
  spray_cans: m('spray_paint_bottles'),
  // the jeweller's, the diner, the office, someone's house
  bust: m('marble_bust_01'),
  chandelier: m('Chandelier_03'),
  chandelier_small: m('Chandelier_02'),
  gold_vase: m('brass_vase_03'),
  gold_vase_tall: m('brass_vase_01'),
  green_chair: m('GreenChair_01'),
  bar_stool: m('bar_chair_round_01'),
  chalkboard: m('standing_chalkboard_01'),
  laptop: m('classic_laptop'),
  bookcase: m('wooden_bookshelf_worn'),
  notebook: m('binder_notebook'),
  stationery: m('stationery_supplies'),
  sofa_big: m('sofa_03'),
  grandfather_clock: m('vintage_grandfather_clock_01'),
  table_long: m('dining_table'),
  tv_old: m('Television_01'),
  fan: m('ceiling_fan'),
  tea_set: m('tea_set_01'),
  ottoman: m('Ottoman_01'),
  round_table: m('coffee_table_round_01'),
  // the beach town and the desert town (areas.mjs)
  lifebuoy: m('lifebuoy'),
  sea_buoy: m('ocean_buoy'),
  cafe_set: m('outdoor_table_chair_set_01'),
  picnic_table: m('wooden_picnic_table'),
  street_lamp: m('street_lamp_01', '1k', { glow: { glass: 6000, light: 6000, bulb: 6000 } }),
  bin: m('metal_trash_can'),
  car_covered: m('covered_car'),
  propane: m('propane_tank'),
  shrub_a: m('shrub_03'),
  shrub_b: m('shrub_04'),
  plastic_chair: m('plastic_monobloc_chair_01'),
  hydrant: m('fire_hydrant'),
};

const s = (tex, res, size, extra = {}) => ({ tex, res, size, ...extra });
export const SURFACES = {
  terrazzo: s('terrazzo_tiles', '2k', 2.0),
  parquet: s('herringbone_parquet', '2k', 3.4),
  rubber: s('rubber_tiles', '2k', 2.0),
  concrete: s('hangar_concrete_floor', '2k', 3.0),                 // (2 m really: a little larger hides the repeat)
  ceiling_dark: s('hangar_concrete_floor', '2k', 3.0, { color: [0.32, 0.32, 0.34] }),
  stucco: s('white_stucco', '2k', 2.0),
  stucco_warm: s('white_stucco', '2k', 2.0, { color: [1.0, 0.93, 0.84] }),
  stucco_sage: s('white_stucco', '2k', 2.0, { color: [0.62, 0.68, 0.6] }),
  stucco_navy: s('white_stucco', '2k', 2.0, { color: [0.16, 0.2, 0.3] }),
  ceiling: s('white_stucco', '2k', 3.0, { color: [0.95, 0.95, 0.94] }),
  brick: s('brick_wall_001', '2k', 3.0),
  plaster_grey: s('plastered_wall_04', '2k', 3.2),
  tiles_white: s('long_white_tiles', '1k', 1.27),
  kitchen_wood: s('kitchen_wood', '1k', 0.6),
  panels: s('wooden_panels', '1k', 2.1),
  marble: s('marble_01', '1k', 1.5),
  shutter: s('painted_metal_shutter', '1k', 2.0),
  metal_blue: s('blue_metal_plate', '1k', 2.5),
  leather: s('brown_leather', '1k', 0.4),
  leather_red: s('leather_red_02', '1k', 0.6),
  canvas: s('cotton_jersey', '1k', 0.5, { color: [0.82, 0.8, 0.74] }),
  rug: s('poly_wool_herringbone', '1k', 0.27),
  mat: s('poly_wool_herringbone', '1k', 0.27, { color: [0.22, 0.22, 0.24] }),
  // plain ones
  steel: { color: [0.62, 0.63, 0.65], metal: 1.0, rough: 0.32 },
  chrome: { color: [0.9, 0.9, 0.9], metal: 1.0, rough: 0.12 },
  mirror: { color: [0.94, 0.94, 0.94], metal: 1.0, rough: 0.02 },
  black_gloss: { color: [0.012, 0.012, 0.014], metal: 0.0, rough: 0.12 },
  black_matte: { color: [0.03, 0.03, 0.03], metal: 0.0, rough: 0.7 },
  paint_white: { color: [0.86, 0.86, 0.84], metal: 0.0, rough: 0.45 },
  paint_grey: { color: [0.32, 0.33, 0.34], metal: 0.0, rough: 0.55 },
  paint_dark: { color: [0.06, 0.065, 0.07], metal: 0.0, rough: 0.6 },
  water: { color: [0.25, 0.45, 0.75], metal: 0.0, rough: 0.05 },
  mat_blue: { color: [0.04, 0.1, 0.3], metal: 0.0, rough: 0.55 },
  tbar: { color: [0.82, 0.82, 0.8], metal: 0.3, rough: 0.4 },
  paint_red: { color: [0.55, 0.04, 0.03], metal: 0.0, rough: 0.5 },
  paint_yellow: { color: [0.75, 0.55, 0.05], metal: 0.0, rough: 0.5 },
  rope_red: { color: [0.5, 0.03, 0.03], metal: 0.0, rough: 0.8 },
  rope_white: { color: [0.8, 0.8, 0.78], metal: 0.0, rough: 0.8 },
  rope_blue: { color: [0.03, 0.08, 0.35], metal: 0.0, rough: 0.8 },
  rubber_black: { color: [0.02, 0.02, 0.02], metal: 0.0, rough: 0.85 },
  fridge_white: { color: [0.8, 0.8, 0.78], metal: 0.0, rough: 0.3 },
  door_wood: s('dark_paneled_wood', '1k', 1.4),
  glass: { color: [0.75, 0.85, 0.84], metal: 0.0, rough: 0.03, alpha: 0.16 },          // (see-through: a jeweller's cases)
  glass_dark: { color: [0.02, 0.025, 0.03], metal: 0.0, rough: 0.05 },          // (a shop window by day: dark, and it mirrors the street)
  gold: { color: [0.95, 0.68, 0.26], metal: 1.0, rough: 0.18 },
  silver: { color: [0.93, 0.93, 0.95], metal: 1.0, rough: 0.14 },
  gem_red: { color: [0.5, 0.01, 0.04], metal: 0.0, rough: 0.05 },
  gem_green: { color: [0.01, 0.35, 0.12], metal: 0.0, rough: 0.05 },
  gem_blue: { color: [0.02, 0.07, 0.5], metal: 0.0, rough: 0.05 },
  velvet: { color: [0.02, 0.012, 0.03], metal: 0.0, rough: 0.95 },
  paint_green: { color: [0.02, 0.13, 0.06], metal: 0.0, rough: 0.5 },
  paint_navy: { color: [0.015, 0.03, 0.09], metal: 0.0, rough: 0.45 },
  paint_teal: { color: [0.02, 0.27, 0.28], metal: 0.0, rough: 0.45 },
  paint_pink: { color: [0.75, 0.25, 0.32], metal: 0.0, rough: 0.5 },
  paint_cream: { color: [0.8, 0.7, 0.52], metal: 0.0, rough: 0.55 },
  paint_orange: { color: [0.7, 0.2, 0.03], metal: 0.0, rough: 0.5 },
  cash: { color: [0.22, 0.36, 0.2], metal: 0.0, rough: 0.8 },
  // the beach town and the desert town: the ground, the roads, the roofs (areas.mjs)
  sand_dry: s('aerial_sand', '2k', 11.0, { color: [0.9, 1.0, 0.9], lift: 1.7 }),          // (walked on: footprints and rake lines)
  sand_wet: s('damp_beach_sand', '1k', 4.0, { lift: 1.7 }),
  sand_red: s('red_sand', '2k', 5.0, { lift: 1.6 }),
  asphalt: s('asphalt_02', '2k', 4.0, { color: [0.62, 0.63, 0.68] }),
  asphalt_old: s('asphalt_02', '2k', 4.0),                          // (bleached by the sun)
  pavement: s('concrete_pavement', '1k', 2.6, { color: [0.74, 0.86, 1.0], lift: 1.9 }),
  paving: s('concrete_pavement', '1k', 3.4, { color: [1.0, 0.88, 0.9], lift: 1.9 }),
  boards: s('weathered_planks', '1k', 2.4, { lift: 2.4 }),
  siding: s('weathered_plank_siding', '1k', 2.2, { lift: 2.2 }),
  grass: s('leafy_grass', '1k', 3.0, { color: [0.42, 0.78, 0.34] }),
  roof_clay: s('clay_roof_tiles_02', '1k', 2.5),
  bark_palm: s('palm_bark', '1k', 1.2),
  iron: s('corrugated_iron_02', '1k', 2.7),
  iron_rust: s('corrugated_iron_02', '1k', 2.7, { color: [0.62, 0.34, 0.2] }),
  rock_red: s('rock_face_03', '1k', 6.0, { color: [1.0, 0.56, 0.36] }),
  rock_far: s('rock_face_03', '1k', 90.0, { color: [1.0, 0.52, 0.33] }),          // (a mesa's: big, for a long way off)
  rock_grey: s('rock_face_03', '1k', 3.5, { color: [0.95, 0.92, 0.86] }),
  // stucco in seaside colours
  deco_pink: s('white_stucco', '2k', 2.0, { color: [0.98, 0.56, 0.55] }),
  deco_mint: s('white_stucco', '2k', 2.0, { color: [0.5, 0.86, 0.72] }),
  deco_lemon: s('white_stucco', '2k', 2.0, { color: [1.0, 0.86, 0.47] }),
  deco_sky: s('white_stucco', '2k', 2.0, { color: [0.45, 0.73, 0.92] }),
  deco_coral: s('white_stucco', '2k', 2.0, { color: [1.0, 0.45, 0.31] }),
  deco_lilac: s('white_stucco', '2k', 2.0, { color: [0.72, 0.62, 0.9] }),
  adobe: s('white_stucco', '2k', 2.4, { color: [0.86, 0.58, 0.38] }),
  adobe_pale: s('white_stucco', '2k', 2.4, { color: [0.95, 0.78, 0.58] }),
  // leaves, cloth and paint (double: seen from both sides)
  palm_leaf: { color: [0.075, 0.17, 0.035], metal: 0.0, rough: 0.5, double: true },
  palm_dead: { color: [0.24, 0.16, 0.075], metal: 0.0, rough: 0.8, double: true },
  cactus: { color: [0.1, 0.135, 0.062], metal: 0.0, rough: 0.75, double: true },
  sage: { color: [0.17, 0.18, 0.11], metal: 0.0, rough: 0.85, double: true },
  straw: { color: [0.46, 0.34, 0.15], metal: 0.0, rough: 0.85, double: true },
  cloth_red: { color: [0.72, 0.045, 0.035], metal: 0.0, rough: 0.8, double: true },
  cloth_white: { color: [0.85, 0.84, 0.8], metal: 0.0, rough: 0.8, double: true },
  cloth_blue: { color: [0.03, 0.2, 0.55], metal: 0.0, rough: 0.8, double: true },
  cloth_yellow: { color: [0.9, 0.55, 0.04], metal: 0.0, rough: 0.8, double: true },
  line_white: { color: [0.74, 0.74, 0.7], metal: 0.0, rough: 0.7 },
  line_yellow: { color: [0.8, 0.48, 0.03], metal: 0.0, rough: 0.7 },
  hull_white: { color: [0.88, 0.88, 0.87], metal: 0.0, rough: 0.18 },
  far_green: { color: [0.06, 0.1, 0.03], metal: 0.0, rough: 0.9 },
  sand_red_far: s('red_sand', '2k', 160.0, { lift: 1.6 }),          // (plains a long way off: big, so it does not repeat)
  iron_double: s('corrugated_iron_02', '1k', 2.7, { double: true }),
  wire: { color: [0.02, 0.02, 0.02], metal: 0.0, rough: 0.6, double: true },
  pool_water: { color: [0.03, 0.36, 0.42], metal: 0.0, rough: 0.05 },
  // tubes and lamps that shine (glow: how brightly, in nits)
  neon_pink: { color: [1.0, 0.1, 0.42], metal: 0.0, rough: 0.4, glow: 9000 },
  neon_cyan: { color: [0.06, 0.75, 1.0], metal: 0.0, rough: 0.4, glow: 8000 },
  neon_gold: { color: [1.0, 0.55, 0.12], metal: 0.0, rough: 0.4, glow: 8000 },
  lamp_white: { color: [1.0, 0.95, 0.86], metal: 0.0, rough: 0.4, glow: 7000 },
  sea: { color: [0.01, 0.075, 0.1], metal: 0.0, rough: 0.08 },          // (its own moving water is made by the editor script: SCX_water_X)
};

// Each texture's colour on average (its 1k colour map's pixels averaged, as linear RGB): what the game paints a wall or floor with if its own
// material did not come in with it (SunsetCityInteriors.cpp), so a room is never left grey.
const TONES = {
  terrazzo_tiles: [0.251, 0.153, 0.096], herringbone_parquet: [0.294, 0.163, 0.075], rubber_tiles: [0.014, 0.015, 0.018],
  hangar_concrete_floor: [0.034, 0.03, 0.026], white_stucco: [0.68, 0.651, 0.629], brick_wall_001: [0.138, 0.076, 0.05],
  plastered_wall_04: [0.266, 0.255, 0.244], long_white_tiles: [0.62, 0.577, 0.483], kitchen_wood: [0.164, 0.114, 0.07],
  wooden_panels: [0.079, 0.017, 0.007], marble_01: [0.443, 0.337, 0.194], painted_metal_shutter: [0.216, 0.229, 0.24],
  blue_metal_plate: [0.023, 0.049, 0.074], brown_leather: [0.082, 0.027, 0.005], leather_red_02: [0.079, 0.026, 0.011],
  aerial_sand: [0.352, 0.262, 0.223], damp_beach_sand: [0.152, 0.119, 0.074], red_sand: [0.218, 0.101, 0.061], asphalt_02: [0.116, 0.114, 0.102],
  concrete_pavement: [0.216, 0.178, 0.136], weathered_planks: [0.082, 0.058, 0.044],
  weathered_plank_siding: [0.073, 0.048, 0.033], leafy_grass: [0.32, 0.236, 0.106], clay_roof_tiles_02: [0.311, 0.086, 0.027],
  palm_bark: [0.1, 0.077, 0.06], corrugated_iron_02: [0.1, 0.098, 0.083], rock_face_03: [0.232, 0.145, 0.084],
  cotton_jersey: [0.54, 0.405, 0.337], poly_wool_herringbone: [0.192, 0.179, 0.165], dark_paneled_wood: [0.024, 0.008, 0.006],
};
// A surface's colour on its own (linear RGB), its roughness and how metal it is.
export function surfaceTone(sf) {
  const c = sf.color || [1, 1, 1];
  const t = sf.tex ? TONES[sf.tex] : [1, 1, 1];
  if (!t) throw new Error('no tone for ' + sf.tex);
  return { color: [0, 1, 2].map(i => Math.round(Math.min(0.92, t[i] * c[i] * (sf.lift || 1)) * 1000) / 1000), rough: sf.rough ?? (sf.tex ? 0.7 : 0.6), metal: sf.metal ?? 0 };
}

// The files of a surface's three maps (colour, normal, ambient/rough/metal), as downloaded.
export function surfaceMaps(sf) {
  if (!sf.tex) return {};
  const f = kind => `surfaces/${sf.tex}/${sf.tex}_${kind}_${sf.res}.jpg`;
  return { diff: f('diff'), nor: f('nor_gl'), arm: f('arm') };
}

async function getJson(url) {
  for (let i = 0; ; i++) {
    try { const r = await fetch(url); if (!r.ok) throw new Error(r.status + ' ' + url); return await r.json(); }
    catch (e) { if (i >= 3) throw e; await new Promise(r => setTimeout(r, 1000 * (i + 1))); }
  }
}

async function download(url, out, size) {
  if (fs.existsSync(out) && fs.statSync(out).size === size) return false;
  fs.mkdirSync(path.dirname(out), { recursive: true });
  for (let i = 0; ; i++) {
    try {
      const r = await fetch(url); if (!r.ok) throw new Error(r.status + ' ' + url);
      fs.writeFileSync(out, Buffer.from(await r.arrayBuffer())); return true;
    } catch (e) { if (i >= 3) throw e; await new Promise(r => setTimeout(r, 1000 * (i + 1))); }
  }
}

// Every file to download: [{ rel, url, size, md5 }], from Poly Haven's file lists.
export async function fileList() {
  const out = new Map();
  const models = new Map();
  for (const md of Object.values(MODELS)) {
    const have = models.get(md.id);
    if (!have || have < md.res) models.set(md.id, md.res);
  }
  for (const [id, res] of [...models].sort()) {
    const f = await getJson('https://api.polyhaven.com/files/' + id);
    const g = f.gltf && f.gltf[res];
    if (!g) throw new Error('no ' + res + ' glTF for ' + id);
    const all = { [path.posix.basename(new URL(g.gltf.url).pathname)]: g.gltf, ...g.gltf.include };
    for (const [rel, info] of Object.entries(all)) out.set(`models/${id}/${rel}`, { url: info.url, size: info.size, md5: info.md5 });
  }
  const texs = new Map();
  for (const sf of Object.values(SURFACES)) if (sf.tex) texs.set(sf.tex + '|' + sf.res, sf);
  for (const sf of [...texs.values()].sort((a, b) => a.tex.localeCompare(b.tex))) {
    const f = await getJson('https://api.polyhaven.com/files/' + sf.tex);
    for (const [kind, keys] of [['diff', ['Diffuse', 'coll1', 'Color']], ['nor', ['nor_gl']], ['arm', ['arm']]]) {
      const key = keys.find(k => f[k] && f[k][sf.res] && f[k][sf.res].jpg);
      const e = key && f[key][sf.res].jpg;
      if (!e) throw new Error(`no ${keys[0]} ${sf.res} for ${sf.tex}`);
      out.set(surfaceMaps(sf)[kind], { url: e.url, size: e.size, md5: e.md5 });
    }
  }
  return [...out].map(([rel, v]) => ({ rel, ...v })).sort((a, b) => a.rel.localeCompare(b.rel));
}

export function catalogJson() {
  const models = {};
  for (const [k, v] of Object.entries(MODELS)) {
    models[k] = { id: v.id };
    if (v.node) models[k].node = v.node;
    if (v.turn) models[k].turn = v.turn;
    if (v.front) models[k].front = v.front;
    if (v.scale) models[k].scale = v.scale;
    if (v.glow) models[k].glow = v.glow;
    if (!v.keepGlass) models[k].drop = ['glass'];
  }
  return { models };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const [cmd, dir] = process.argv.slice(2);
  if (cmd !== 'fetch' || !dir) { console.log('node catalog.mjs fetch <folder>'); process.exit(2); }
  const files = await fileList();
  let got = 0, bytes = 0;
  for (const f of files) {
    if (await download(f.url, path.join(dir, f.rel), f.size)) got++;
    const b = fs.readFileSync(path.join(dir, f.rel));
    if (crypto.createHash('md5').update(b).digest('hex') !== f.md5) console.log('  (md5 differs: ' + f.rel + ')');
    bytes += f.size;
  }
  const lines = ['# Sunset City interiors: Poly Haven files (CC0) the one-click script downloads. Made by unreal/tools/interiors/catalog.mjs.',
    '# path<TAB>url<TAB>bytes<TAB>md5'];
  for (const f of files) lines.push([f.rel, f.url, f.size, f.md5].join('\t'));
  fs.writeFileSync(path.join(PLUGIN, 'Interiors', 'downloads.txt'), lines.join('\n') + '\n');
  fs.writeFileSync(path.join(here, 'catalog.json'), JSON.stringify(catalogJson(), null, 1) + '\n');
  console.log(`${files.length} files, ${(bytes / 1048576).toFixed(0)} MB (${got} downloaded now)`);
}
