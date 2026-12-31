// What the interiors are made of: Poly Haven's models and surfaces (polyhaven.com, all CC0), and our own (names starting sc_: made for these
// rooms, or others' free ones cleaned up: unreal/CREDITS.md says whose), by the names rooms.mjs uses. Ours are kept on this repo's branch
// unreal-assets, at one commit: own.json lists them.
//
//   node unreal/tools/interiors/catalog.mjs fetch <folder>   downloads them into <folder> (as the one-click script will on the PC) and writes
//                                                           Interiors/downloads.txt, the list the one-click script downloads from (pinned: url,
//                                                           size, md5), and tools/interiors/catalog.json for the measuring (sunset_interiors.py measure).
//
// A model: { id: Poly Haven's name, res: '1k' | '2k' (texture size), node: only the parts whose name has this (one item out of a set),
//            turn: degrees more to turn it (its front is glTF +z, Blender's -y, unless it was made facing elsewhere), scale,
//            glow: { part of a material's name: how bright it shines (nits) }, keepGlass: a model whose glass is the thing itself (a bottle);
//            every other model's glass is left out: it comes in as a solid sheet over what is behind it (a clock's face, a picture) }.
//            clear: a model of ours with real glass in it (a display case).
// A surface: { tex: Poly Haven's texture, res, size: metres one copy of it covers (its real size), color: tint, rough / metal: multipliers }
//            or plain values: { color, rough, metal }. Up close: detail (canvas, leather, brushed, grain), detail_bump, marks (fingers and
//            scratches, 0 to 1), dust, wear.
// A mark: { pic, rough, opacity, color }: what is painted or spilt on a wall or a floor (its picture's see-through part says where).
import fs from 'fs';
import path from 'path';
import crypto from 'crypto';
import { fileURLToPath } from 'url';

const here = path.dirname(fileURLToPath(import.meta.url));
export const PLUGIN = path.resolve(here, '../../Plugins/SunsetCityGame');

const m = (id, res = '1k', extra = {}) => ({ id, res, ...extra });
const own = (id, extra = {}) => ({ id: 'sc_' + id, res: 'own', ...extra });
const OWN = JSON.parse(fs.readFileSync(path.join(here, 'own.json'), 'utf8'));          // { base: where they are, files: { path: [bytes, md5] } }

// models the game itself asks for, whatever the rooms use
export const ALWAYS = Object.freeze(['g_pistol_body', 'g_pistol_slide', 'g_pistol_mag', 'g_smg_body', 'g_smg_mag', 'g_smg_bolt', 'g_smg_handle', 'g_shotgun_body',
  'g_shotgun_pump', 'g_shell_shell', 'g_case_case', 'g_rocket_body', 'g_rocket_rocket', 'g_knife_body', 'g_grenade_body', 'g_grenade_pin']);

// ... and pictures: a ball of fire as it rolls up and turns to smoke, 64 moments to a sheet (SunsetCityBlast.cpp reads them)
export const PICTURES = Object.freeze({ fire_ball: 'fire/sc_fire_ball.png', fire_roll: 'fire/sc_fire_roll.png', fire_burst: 'fire/sc_fire_burst.png' });

export const MODELS = {
  // the weapons, in the parts that move (SunsetCityGunParts.h says where each goes); a spent case, a shell
  g_pistol_body: own('g_pistol_body'), g_pistol_slide: own('g_pistol_slide'), g_pistol_mag: own('g_pistol_mag'), g_smg_body: own('g_smg_body'), g_smg_mag: own('g_smg_mag'), g_smg_bolt: own('g_smg_bolt'),
  g_smg_handle: own('g_smg_handle'), g_shotgun_body: own('g_shotgun_body'), g_shotgun_pump: own('g_shotgun_pump'), g_shell_shell: own('g_shell_shell'), g_case_case: own('g_case_case'),
  g_rocket_body: own('g_rocket_body'), g_rocket_rocket: own('g_rocket_rocket'), g_knife_body: own('g_knife_body'), g_grenade_body: own('g_grenade_body'), g_grenade_pin: own('g_grenade_pin'),

  // the bank: a banking hall of 1924 in cream and green marble and bronze, and what is in it
  bfloor: own('bfloor'), bwall_front: own('bwall_front'), bwall_left: own('bwall_left'), bwall_right: own('bwall_right'),
  bwall_back: own('bwall_back'), bcornice: own('bcornice'), bcolumn: own('bcolumn'), bcoffer_a: own('bcoffer_a'), bcoffer_b: own('bcoffer_b'),
  bcoffer_c: own('bcoffer_c'), bcoffer_d: own('bcoffer_d'), bbeams: own('bbeams'), brosette: own('brosette'), bvault: own('bvault'),
  bcounter: own('bcounter', { glow: { GLOW_number: 260, GLOW_lamp: 700 } }), bcounter_glass: own('bcounter_glass', { clear: true }),
  bvaultdoor: own('bvaultdoor'), bcapital: own('bcapital'), bcap_flat: own('bcap_flat'), bmedal: own('bmedal'), bbench: own('bbench'),
  bclock: own('bclock'), bchair_exec: own('bchair_exec'), bchair_captain: own('bchair_captain'), barmchair: own('barmchair'), bdesk: own('bdesk'),
  bfiles: own('bfiles'), bfiles_open: own('bfiles_open'), bprinter: own('bprinter'), btray: own('btray'), btray_clear: own('btray_clear'),
  bcalc: own('bcalc'), bcalendar: own('bcalendar'), bshredder: own('bshredder'), bbin: own('bbin'), bkeys: own('bkeys'), bcooler: own('bcooler'),
  bpalm: own('bpalm'), bplant_white: own('bplant_white'), bbust: own('bbust'), blamp_desk: own('blamp_desk', { glow: { GLOW_bankers_green: 42, GLOW_bankers_white: 170 } }), burn: own('burn'),
  bcarpet: own('bcarpet'), brunner: own('brunner'), bpendant: own('bpendant', { glow: { GLOW_alabaster: 165 } }),
  bsconce: own('bsconce', { glow: { GLOW_cloth: 135 } }), bsofa: own('bsofa'), bwrite: own('bwrite'), bqueue: own('bqueue'),
  bposter_light: own('bposter_light'), bposter_car: own('bposter_car'), bposter_boat: own('bposter_boat'), bposter_home: own('bposter_home'),
  brates: own('brates'), bnotice: own('bnotice'), bleaflets: own('bleaflets'), bnext: own('bnext'), binsured: own('binsured'), btable: own('btable'), bmags: own('bmags'), jplinth: own('jplinth'),
  bmonitor: own('bmonitor', { glow: { GLOW_screen: 95 } }), bmonitor_b: own('bmonitor_b', { glow: { GLOW_screen: 95 } }), bnotes: own('bnotes'), bstamps: own('bstamps'), bpens: own('bpens'),
  batm: own('batm', { glow: { GLOW_cash: 120 } }), bplanter: own('bplanter'), atm: own('atm', { glow: { ATM_BlueScreen: 130 } }), pinpad: own('pinpad'),
  // sockets, switches, air grilles, detectors, exit signs: what every real room has on its walls and ceiling
  fsocket: own('fsocket'), fswitch: own('fswitch'), fdata: own('fdata'), ftherm: own('ftherm'), fgrille: own('fgrille'), fgrille_b: own('fgrille_b'),
  fdiffuser: own('fdiffuser'), fsprinkler: own('fsprinkler'), fsmoke: own('fsmoke'), fexit: own('fexit', { glow: { GLOW_ft_exit: 95 } }),
  femergency: own('femergency'), fpull: own('fpull'), fstrobe: own('fstrobe'), fkeypad: own('fkeypad'), fspeaker: own('fspeaker'),
  fdome: own('fdome'), fstaff: own('fstaff'),
  // the boxing gym's own
  // the jeweller's: cabinets of walnut and brass, what is laid out in them (jd_) and what can be taken (jw_), the walls, the light, the flowers
  jfloor: own('jfloor'), jrug: own('jrug'), jcornice: own('jcornice'), jcove: own('jcove'), jrose: own('jrose'), jchandelier: own('jchandelier'),
  jpanel_160: own('jpanel_160'), jpanel_190: own('jpanel_190'), jpilaster: own('jpilaster'), jsconce: own('jsconce'),
  jcase_190: own('jcase_190'), jcase_220: own('jcase_220'), jvitrine: own('jvitrine'), jniche: own('jniche'), jheader: own('jheader'), jwindow: own('jwindow'),
  jd_engage: own('jd_engage'), jd_stones: own('jd_stones'), jd_times: own('jd_times'), jd_gold: own('jd_gold'), jd_high: own('jd_high'),
  jw_engage: own('jw_engage'), jw_stones: own('jw_stones'), jw_times: own('jw_times'), jw_gold: own('jw_gold'), jw_high: own('jw_high'),
  jn_wallneck: own('jn_wallneck'), jn_wallwatch: own('jn_wallwatch'), jn_niche: own('jn_niche'), jn_window: own('jn_window'),
  jshards_190: own('jshards_190', { clear: true }), jshards_220: own('jshards_220', { clear: true }), jtulips: own('jtulips', { clear: true }),
  jmirror: own('jmirror'), jtray_look: own('jtray_look'), jbell: own('jbell'), jcardholder: own('jcardholder'), jgifts: own('jgifts'), jbag_green: own('jbag_green'), jbag_ivory: own('jbag_ivory'),
  jphoto_neck: own('jphoto_neck'), jphoto_gold: own('jphoto_gold'), jphoto_pearl: own('jphoto_pearl'), jphoto_ruby: own('jphoto_ruby'),
  ring: own('ring'), ring_steps: own('ring_steps'), bag_rail: own('gym_bagrail'), speed_bag: own('gym_speedbag'),
  bag_vintage: own('bag_vintage'), bag_red: own('bag_red'), bag_black: own('bag_black'), bag_taped: own('bag_taped'),
  gloves_hang: own('gloves_hang'), glove_red: own('glove_red'), headgear: own('headgear'), medball: own('medball'), rope_skip: own('rope_skip'), boxing_boot: own('boot'),
  db_rack: own('db_rack'), db_loose: own('db_loose'), rack3: own('rack3'), plates_stack: own('plates_stack'), plate_big: own('plate_big'), plate_small: own('plate_small'),
  kettle_rust: own('kettle_rust'), kettle_black: own('kettle_black'), kettle_red: own('kettle_red'), kettle_white: own('kettle_white'), bench_press: own('bench_press'), bench_incline: own('bench_incline'),
  locker: own('locker'), locker_open: own('locker_open'), bench_hooks: own('bench_hooks'), water_cooler: own('cooler', { clear: true }), sportsbag: own('sportsbag'),
  trophy_a: own('trophy_a'), trophy_b: own('trophy_b'), trophy_c: own('trophy_c'), trophy_gold: own('trophy_gold'), towels_roll: own('towels_roll'), towels_pile: own('towels_pile'),
  wall_fan: own('wallfan'), radiator: own('gym_radiator'), ibeam: own('gym_ibeam'), spit_bucket: own('gym_bucket'), round_timer: own('gym_timer', { glow: { gym_timer_face: 420 } }), gym_board: own('gym_board'), gym_rules: own('gym_rules'), gym_prices: own('gym_prices'),
  sign_exit: own('gym_exit', { glow: { gym_exit_face: 260 } }), sign_danger: own('gym_danger'), first_aid: own('gym_firstaid'),
  duct: own('gym_duct'), duct_band: own('gym_ductband'), air_grille: own('gym_grille'), ring_bell: own('gym_bell'),
  poster_fight1: own('gym_p_fight1'), poster_fight2: own('gym_p_fight2'), poster_fight3: own('gym_p_fight3'), poster_halo: own('gym_p_halo'), poster_gloves: own('gym_p_knuckle'), poster_women: own('gym_p_women'), poster_kids: own('gym_p_kids'),
  photo_corner: own('gym_photo_corner'), photo_gloves: own('gym_photo_gloves'), photo_bags: own('gym_photo_bags'), photo_ring: own('gym_photo_ring'), gym_banner: own('gym_banner'),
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
  steel: { color: [0.62, 0.63, 0.65], metal: 1.0, rough: 0.32, detail: 'brushed', detail_bump: 0.08, marks: 0.35 },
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
  // ---- our own scans (ambientCG, CC0) and what goes with them, at their real size
  gym_brick: s('sc_bricks097', '2k', 2.0, { color: [0.86, 0.84, 0.84], bump: 1.1, dust: 0.12 }),
  gym_brick_white: s('sc_bricks060', '2k', 1.05, { color: [0.86, 0.85, 0.82] }),
  gym_brick_dado: s('sc_paintedbricks001', '2k', 1.55, { color: [0.30, 0.040, 0.030], marks: 0.5 }),
  gym_floor: s('sc_rubber001', '2k', 0.75, { rough: 0.95, marks: 0.35, dust: 0.25 }),
  gym_floor_b: s('sc_rubber001', '2k', 0.75, { color: [0.80, 0.80, 0.82], rough: 0.9, marks: 0.35, dust: 0.35 }),
  gym_ceiling: s('sc_corrugatedsteel007a', '2k', 2.4, { color: [0.115, 0.115, 0.12] }),
  gym_vinyl_red: { color: [0.33, 0.022, 0.018], metal: 0.0, rough: 0.42, detail: 'leather', detail_bump: 0.5, marks: 0.6 },
  gym_vinyl_blue: { color: [0.018, 0.045, 0.17], metal: 0.0, rough: 0.42, detail: 'leather', detail_bump: 0.5, marks: 0.6 },
  gym_vinyl_black: { color: [0.016, 0.016, 0.018], metal: 0.0, rough: 0.45, detail: 'leather', detail_bump: 0.5, marks: 0.6 },
  plywood: s('plywood', '1k', 1.0, { rough: 0.8, marks: 0.4 }),
  diamond: s('sc_diamondplate009', '2k', 0.9, { color: [0.92, 0.94, 0.97] }),
  concrete_wall: s('sc_concrete042a', '2k', 2.4, { lift: 1.5 }),
  plaster_old: s('sc_paintedplaster015', '2k', 2.4),
  plaster_white: s('sc_paintedplaster017', '2k', 3.2, { lift: 1.25 }),
  steel_beam: { color: [0.045, 0.05, 0.055], metal: 0.0, rough: 0.5, detail: 'grain', detail_bump: 0.18, marks: 0.4, dust: 0.3 },
  galvanised: { color: [0.55, 0.57, 0.58], metal: 1.0, rough: 0.42, detail: 'brushed', detail_bump: 0.25, marks: 0.5, dust: 0.2 },
  brass: { color: [0.74, 0.53, 0.24], metal: 1.0, rough: 0.26, detail: 'brushed', detail_bump: 0.12, marks: 0.4 },
  steel_brushed: { color: [0.62, 0.62, 0.62], metal: 1.0, rough: 0.30, detail: 'brushed', detail_bump: 0.4, marks: 0.5 },
  // ---- the jeweller's: veneer, polished stone, suede and velvet (fuzz: how much lighter it is seen along it), precious metals, cut stones
  // (gem: how bright their sparks are, in nits: worked out facet by facet, M_SC_Gem), pearls
  walnut: s('black_walnut_veneer_02', '2k', 1.0, { color: [0.44, 0.38, 0.32], rough: 0.55, marks: 0.25 }),
  marble_black: s('sc_marble006', '2k', 1.6, { rough: 0.32, marks: 0.35 }),
  marble_grey: s('sc_marble012', '2k', 1.8, { color: [1.0, 0.985, 0.945], rough: 0.34, marks: 0.4 }),
  marble_white: s('sc_marble021', '2k', 1.8, { rough: 0.36, marks: 0.35 }),
  lacquer_ivory: { color: [0.70, 0.64, 0.53], metal: 0.0, rough: 0.36, detail: 'grain', detail_bump: 0.05, marks: 0.25 },
  lacquer_green: { color: [0.012, 0.040, 0.030], metal: 0.0, rough: 0.30, detail: 'grain', detail_bump: 0.05, marks: 0.35 },
  // the bank: real stones (each slab and block is cut from its own part of them), bronze, plaster
  marble_cream: s('sc_marble014', '4k', 2.2, { rough: 0.27, marks: 0.45, dust: 0.1 }),
  marble_verde: s('sc_marble009', '4k', 1.9, { rough: 0.26, marks: 0.4 }),
  marble_brown: s('sc_marble008', '2k', 1.7, { rough: 0.28, marks: 0.35 }),
  travertine: s('sc_travertine009', '4k', 2.6, { rough: 0.92, marks: 0.2, dust: 0.1, wear: 0.12 }),
  travertine_b: s('sc_travertine009', '4k', 2.6, { color: [0.90, 0.89, 0.87], rough: 0.95, marks: 0.2, dust: 0.12, wear: 0.12 }),
  grout: { color: [0.24, 0.21, 0.17], metal: 0.0, rough: 0.95, detail: 'grain', detail_bump: 0.6, detail_tile: 8, dust: 0.3 },
  bronze: { color: [0.40, 0.255, 0.125], metal: 1.0, rough: 0.36, detail: 'brushed', detail_bump: 0.1, marks: 0.45, wear: 0.3 },
  bronze_dark: { color: [0.105, 0.075, 0.05], metal: 0.85, rough: 0.48, detail: 'grain', detail_bump: 0.15, marks: 0.45, dust: 0.12, wear: 0.35 },
  gilt: { color: [0.80, 0.57, 0.26], metal: 1.0, rough: 0.42, detail: 'grain', detail_bump: 0.2, marks: 0.25, dust: 0.2, wear: 0.4 },
  plaster_ivory: s('sc_paintedplaster017', '2k', 2.5, { color: [0.98, 0.93, 0.83], rough: 1.0, dust: 0.15, wear: 0.12 }),
  plaster_sage: s('sc_paintedplaster017', '2k', 2.5, { color: [0.36, 0.42, 0.38], rough: 1.0, dust: 0.12, wear: 0.15 }),
  steel_vault: { color: [0.47, 0.475, 0.48], metal: 1.0, rough: 0.37, detail: 'brushed', detail_bump: 0.14, marks: 0.7, dust: 0.05, wear: 0.4, vary: 0.16 },
  steel_dark: { color: [0.27, 0.28, 0.30], metal: 1.0, rough: 0.44, detail: 'brushed', detail_bump: 0.18, marks: 0.6, dust: 0.12, wear: 0.35 },
  blind_green: s('sc_fabric061', '2k', 0.42, { color: [0.075, 0.14, 0.10], rough: 0.9, marks: 0.05, dust: 0.15 }),          // (a window's blind)
  brass_worn: { color: [0.62, 0.43, 0.19], metal: 1.0, rough: 0.34, detail: 'brushed', detail_bump: 0.12, marks: 0.6, wear: 0.4, dust: 0.05 },
  plastic_white: { color: [0.70, 0.69, 0.655], metal: 0.0, rough: 0.42, detail: 'grain', detail_bump: 0.12, detail_tile: 26, marks: 0.35, dust: 0.10, wear: 0.1 },          // (switches, sockets, alarms: a little yellowed)
  plastic_dark: { color: [0.028, 0.029, 0.031], metal: 0.0, rough: 0.52, detail: 'grain', detail_bump: 0.25, detail_tile: 26, marks: 0.3, dust: 0.12 },
  plastic_warm: { color: [0.50, 0.48, 0.43], metal: 0.0, rough: 0.50, detail: 'grain', detail_bump: 0.25, detail_tile: 26, marks: 0.35, dust: 0.12, wear: 0.2 },
  plastic_red: { color: [0.42, 0.022, 0.02], metal: 0.0, rough: 0.42, detail: 'grain', detail_bump: 0.15, detail_tile: 26, marks: 0.3 },
  plastic_blue: { color: [0.02, 0.055, 0.25], metal: 0.0, rough: 0.38, detail: 'grain', detail_bump: 0.15, detail_tile: 26, marks: 0.3 },
  rubber_red: { color: [0.30, 0.05, 0.035], metal: 0.0, rough: 0.85, detail: 'grain', detail_bump: 0.3, detail_tile: 26, dust: 0.1 },
  pencil: { color: [0.62, 0.38, 0.06], metal: 0.0, rough: 0.38, marks: 0.3 },
  earth: { color: [0.045, 0.032, 0.022], metal: 0.0, rough: 0.98, detail: 'grain', detail_bump: 1.0, detail_tile: 5, dust: 0.1 },
  bark: { color: [0.16, 0.095, 0.055], metal: 0.0, rough: 0.95, detail: 'grain', detail_bump: 0.8, detail_tile: 9 },
  glow_led_red: { color: [1.0, 0.06, 0.03], glow: 260 },          // (small figures that light up)
  glass_clear: { color: [0.86, 0.94, 0.91], metal: 0.0, rough: 0.03, alpha: 0.09, marks: 0.3 },
  velvet_red: { color: [0.17, 0.008, 0.012], metal: 0.0, rough: 0.92, detail: 'grain', detail_bump: 0.3, detail_tile: 40, marks: 0.05, wear: 0.25, fuzz: 2.0 },
  suede_ivory: { color: [0.66, 0.60, 0.50], metal: 0.0, rough: 0.92, detail: 'grain', detail_bump: 0.35, detail_tile: 40, marks: 0.05, wear: 0.12, fuzz: 0.35 },
  suede_taupe: { color: [0.235, 0.19, 0.145], metal: 0.0, rough: 0.94, detail: 'grain', detail_bump: 0.35, detail_tile: 40, marks: 0.05, wear: 0.2, fuzz: 0.7 },
  suede_dark: { color: [0.035, 0.034, 0.036], metal: 0.0, rough: 0.94, detail: 'grain', detail_bump: 0.35, detail_tile: 40, marks: 0.05, wear: 0.2, fuzz: 1.2 },
  velvet_green: { color: [0.0055, 0.027, 0.018], metal: 0.0, rough: 0.95, detail: 'grain', detail_bump: 0.3, detail_tile: 40, marks: 0.05, wear: 0.25, fuzz: 1.1 },
  leatherette: { color: [0.70, 0.65, 0.56], metal: 0.0, rough: 0.52, detail: 'leather', detail_bump: 0.3, detail_tile: 14, marks: 0.1 },
  leatherette_green: { color: [0.010, 0.048, 0.034], metal: 0.0, rough: 0.45, detail: 'leather', detail_bump: 0.35, detail_tile: 14, marks: 0.2 },
  rosegold: { color: [0.93, 0.56, 0.42], metal: 1.0, rough: 0.17 },
  steel_watch: { color: [0.60, 0.60, 0.61], metal: 1.0, rough: 0.24, detail: 'brushed', detail_bump: 0.12, marks: 0.2 },
  pearl: { color: [0.80, 0.74, 0.66], metal: 0.0, rough: 0.16 },
  silk_greige: s('sc_fabric061', '2k', 0.42, { color: [1.5, 1.36, 1.14], rough: 0.8, marks: 0.05, fuzz: 0.5 }),          // (the walls' panels)
  frosted: { color: [1.0, 0.86, 0.66], glow: 420 },          // (a small lamp's shade)
  // (what a clear stone shows is the lamps round it: their warm white, which the camera, set for a lamplit room, takes for clear. White here came out blue)
  gem_crystal: { color: [1.0, 0.82, 0.60], metal: 1.0, rough: 0.03, size: 1, gem: 520 },
  gem_diamond: { color: [1.0, 0.86, 0.68], metal: 1.0, rough: 0.02, size: 1, gem: 900 },
  gem_ruby: { color: [0.80, 0.012, 0.045], metal: 1.0, rough: 0.02, size: 1, gem: 420 },
  gem_sapphire: { color: [0.035, 0.10, 0.85], metal: 1.0, rough: 0.02, size: 1, gem: 420 },
  gem_emerald: { color: [0.015, 0.55, 0.19], metal: 1.0, rough: 0.02, size: 1, gem: 380 },
  gem_amethyst: { color: [0.36, 0.08, 0.70], metal: 1.0, rough: 0.02, size: 1, gem: 420 },
};

// What is painted, stained or scuffed on the walls and floors, laid over whatever is there.
export const MARKS = {
  gym_mural: { pic: 'marks/sc_gym_mural.png', rough: 0.62 },
  leak: { pic: 'marks/sc_leak_a.png', rough: 0.8, opacity: 0.75 }, leak_long: { pic: 'marks/sc_leak_b.png', rough: 0.8, opacity: 0.7 },
  grime_low: { pic: 'marks/sc_grime_low.png', rough: 0.85, opacity: 0.8 }, grime_corner: { pic: 'marks/sc_grime_corner.png', rough: 0.85, opacity: 0.75 },
  scuffs: { pic: 'marks/sc_scuffs.png', rough: 0.6, opacity: 0.7 }, scuffs_floor: { pic: 'marks/sc_scuffs_floor.png', rough: 0.75, opacity: 0.6 },
  stain: { pic: 'marks/sc_stain.png', rough: 0.35, opacity: 0.55 }, chalk: { pic: 'marks/sc_chalk.png', rough: 0.9, opacity: 0.6 },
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
  plywood: [0.210, 0.120, 0.052],
  sc_bricks060: [0.722, 0.681, 0.654],
  sc_bricks097: [0.243, 0.153, 0.094],
  sc_carpet016: [0.501, 0.435, 0.294],
  sc_concrete042a: [0.120, 0.110, 0.101],
  sc_fabric030: [0.105, 0.104, 0.106],
  sc_fabric061: [0.267, 0.246, 0.226],
  sc_leather037: [0.126, 0.040, 0.021],
  sc_marble006: [0.012, 0.012, 0.011],
  sc_marble012: [0.418, 0.422, 0.470],
  sc_marble016: [0.048, 0.050, 0.049],
  sc_marble021: [0.900, 0.890, 0.875],
  sc_officeceiling001: [0.909, 0.909, 0.909],
  sc_paintedplaster015: [0.327, 0.326, 0.301],
  sc_paintedplaster017: [0.515, 0.518, 0.498],
  sc_rubber001: [0.011, 0.012, 0.013],
  sc_rubber004: [0.023, 0.025, 0.031],
  sc_terrazzo001: [0.523, 0.503, 0.516],
  sc_terrazzo005: [0.558, 0.526, 0.499],
  sc_tiles107: [0.938, 0.937, 0.935],
  sc_corrugatedsteel007a: [0.450, 0.450, 0.450],
  sc_paintedbricks001: [0.499, 0.499, 0.499],
  sc_diamondplate009: [0.401, 0.401, 0.401],
  black_walnut_veneer_02: [0.340, 0.200, 0.119],
  rosewood_veneer1: [0.155, 0.033, 0.005],
  sc_marble011: [0.111, 0.088, 0.069],
  sc_marble008: [0.154, 0.095, 0.050],
  sc_marble009: [0.014, 0.021, 0.018],
  sc_marble014: [0.614, 0.543, 0.453],
  sc_travertine009: [0.555, 0.485, 0.426],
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
  const ours = rel => { const f = OWN.files[rel]; if (!f) throw new Error('not among our own: ' + rel); out.set(rel, { url: OWN.base + rel, size: f[0], md5: f[1] }); };
  for (const id of new Set(Object.values(MODELS).map(v => v.id).filter(id => id.startsWith('sc_')))) ours(`models/${id}/${id}.glb`);
  for (const sf of Object.values(SURFACES)) if (sf.tex && sf.tex.startsWith('sc_')) for (const rel of Object.values(surfaceMaps(sf))) ours(rel);
  for (const mk of Object.values(MARKS)) ours(mk.pic);
  ours('surfaces/sc_marks/sc_marks_1k.jpg');
  for (const pic of Object.values(PICTURES)) ours(pic);
  for (const md of Object.values(MODELS)) {
    if (md.id.startsWith('sc_')) continue;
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
  for (const sf of Object.values(SURFACES)) if (sf.tex && !sf.tex.startsWith('sc_')) texs.set(sf.tex + '|' + sf.res, sf);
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

// Whether what rooms.mjs made (interiors.json) needs a file.
export function usedFiles(json) {
  const all = new Set(['surfaces/sc_marks/sc_marks_1k.jpg', ...Object.values(json.surfaces).flatMap(s => Object.values(s.maps)), ...Object.values(json.marks).map(m => m.pic), ...Object.values(json.pictures || {})]);
  const ids = new Set(Object.values(json.models).map(m => m.id));
  return rel => all.has(rel) || (rel.startsWith('models/') && ids.has(rel.split('/')[1]));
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
    if (!v.keepGlass && !v.clear) models[k].drop = ['glass'];
    if (v.clear) models[k].clear = true;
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
  const lines = ['# Sunset City interiors: the files the one-click script downloads: Poly Haven\'s (CC0) and our own (unreal/CREDITS.md). Made by unreal/tools/interiors/catalog.mjs.',
    '# path<TAB>url<TAB>bytes<TAB>md5'];
  // (only what the rooms use goes in the list: a model tried and left out is not worth anyone's wait)
  const used = usedFiles(JSON.parse(fs.readFileSync(path.join(PLUGIN, 'Interiors', 'interiors.json'), 'utf8')));
  const listed = files.filter(f => used(f.rel));
  for (const f of listed) lines.push([f.rel, f.url, f.size, f.md5].join('\t'));
  fs.writeFileSync(path.join(PLUGIN, 'Interiors', 'downloads.txt'), lines.join('\n') + '\n');
  console.log(`listed: ${listed.length} files, ${(listed.reduce((a, f) => a + f.size, 0) / 1048576).toFixed(0)} MB; left out: ${[...new Set(files.filter(f => !used(f.rel)).map(f => f.rel.split('/')[1]))].join(' ') || 'nothing'}`);
  fs.writeFileSync(path.join(here, 'catalog.json'), JSON.stringify(catalogJson(), null, 1) + '\n');
  console.log(`${files.length} files, ${(bytes / 1048576).toFixed(0)} MB (${got} downloaded now)`);
}
