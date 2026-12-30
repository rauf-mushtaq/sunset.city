// SUNSET CITY: HOMECOMING. Every word of the story, who says it and where it happens. Only the writing is here: story.js plays it, voice.js speaks it, and
// tools/voice/build.py reads this same file to make the voices (so nothing in here may need the game: no imports).
//
// You are Ace. You left Sunset City five years ago, the night your brother Nico went off the Harbour Bridge with the police behind him, and you have been
// driving for crews up north ever since. Then the man who raised you both leaves you a message.
//
//   Chapter 1  HOME AGAIN    the garage has burned; the men who burned it; an old man in a cathedral; money to rebuild; somebody who knows your number.
//   Chapter 2  STREETS       four gangs, each with its own boss, its own initiation and its own perk. Then they come for the diner, and somebody watches.
//   Chapter 3  BIG SCORES    Crane's ledger, an honest detective, Crane's jewellers, his casino, his bank, and what a friend did.
//   Chapter 4  WINGS         learning to fly, stealing Crane's jet, and the lighthouse.
//   Chapter 5  THE CROWN     every cop in the city after you; Pops; Nico; an election; Crane.
//
// How a conversation is written (`intro`, `outro`, a step's `talk` or `lines`): a list of
//   [who, words, more]        somebody says something. more: ph (on the phone), if (only when a choice was made that way: ['dez', 'stay'])
//   { cine: id }              one of the videos below (CINES). Until its file is there, its lines are simply spoken where you stand
//   { choice: {...} }         a question for you, and what you answer is remembered (set) and changes what people say later, and how it ends
const S = (who, text, more) => (more ? [who, text, more] : [who, text]);
const P = (who, text, more) => [who, text, { ph: true, ...more }];
const cine = id => ({ cine: id });

export const CHAPTERS = { 1: 'HOME AGAIN', 2: 'STREETS', 3: 'BIG SCORES', 4: 'WINGS', 5: 'THE CROWN' };

// ---- The people -------------------------------------------------------------------------------------------------------------------------------------------
// key: the person model they are drawn with (people.js, folk.js); col: the colour of their name in the subtitles.
export const CAST = {
  you:     { name: 'ACE', col: '#ffffff' },
  dez:     { name: 'DEZ', col: '#ffb347', key: 'denim' },
  lu:      { name: 'MAMA LU', col: '#ff8fb8', key: 'ped_f2' },
  pops:    { name: 'POPS', col: '#ffd27a', key: 'ped_m3' },
  nico:    { name: 'NICO', col: '#c9a7ff', key: 'street' },
  caller:  { name: 'UNKNOWN NUMBER', col: '#c9a7ff', key: 'street', mark: '?' },          // (it is Nico, but you do not know that yet)
  wire:    { name: 'WIRE', col: '#7fe3ff', key: 'hoodie' },
  juno:    { name: 'JUNO', col: '#9dffb8', key: 'ped_f3' },
  reyes:   { name: 'DET. REYES', col: '#8fd0ff', key: 'ped_f1' },
  vance:   { name: 'DET. VANCE', col: '#9fb0ff', key: 'cop_vest' },
  crane:   { name: 'SILAS CRANE', col: '#d0d0d0', key: 'agent' },
  thug:    { name: 'THUG', col: '#ff7a6a' },
  news:    { name: 'SUNSET FM', col: '#ffe9a8' },
  rufus:   { name: 'KING RUFUS', col: '#f2c230', key: 'street' },
  admiral: { name: 'THE ADMIRAL', col: '#4fb0ff', key: 'agent' },
  snake:   { name: 'SNAKE', col: '#7dff5a', key: 'hoodie' },
  preacher:{ name: 'PREACHER', col: '#ff9a3a', key: 'denim' },
};

// ---- The gangs --------------------------------------------------------------------------------------------------------------------------------------------
// turf: where they hold (x, z, radius); hq: their boss's corner; key: what their people wear; perk: what membership gives you (main.js reads perk()).
export const GANGS = {
  kings:     { name: 'OLD TOWN KINGS', short: 'KINGS', col: '#f2c230', boss: 'rufus', hq: 'kings', turf: [-450, 640, 360], key: 'street', perk: 'cars', perkText: 'CAR THIEVES: nobody ever reports a car you take' },
  syndicate: { name: 'DOCKSIDE SYNDICATE', short: 'SYNDICATE', col: '#4fb0ff', boss: 'admiral', hq: 'syndicate', turf: [650, -40, 260], key: 'leather', perk: 'loot', perkText: 'FENCES: 30% more from every robbery' },
  vipers:    { name: 'BASIN VIPERS', short: 'VIPERS', col: '#7dff5a', boss: 'snake', hq: 'vipers', turf: [1060, 150, 260], key: 'tee', perk: 'tough', perkText: 'HARD AS NAILS: you take a third less damage' },
  saints:    { name: 'DESERT SAINTS', short: 'SAINTS', col: '#ff9a3a', boss: 'preacher', hq: 'saints', turf: [5900, 3300, 600], key: 'hoodie', perk: 'ghost', perkText: 'GHOSTS: the police lose you twice as fast, one star less' },
};

// ---- The places (x, z: the spot is found on the pavement nearest, when you come near) -----------------------------------------------------------------------
const AX = 5400;                                                                             // (the airfield: world.js AIRFIELD.x; tests/story.mjs checks they agree)
export const PLACES = {
  garage: [-372, 590, "Pops's garage, Old Town"], diner: [192, 300, "Mama Lu's diner"], docks: [560, 80, 'the warehouses at the docks'], cathedral: [-455, 545, 'the cathedral in Old Town'],
  kings: [-552, 760, "the Kings' corner"], syndicate: [742, -96, "the Syndicate's wharf"], vipers: [1092, 192, "the Vipers' block"], saints: [AX + 534, 3290, 'the airfield gate'],
  vturf: [1012, 260, "the Vipers' corner"], wheel: [552, -372, 'the Big Wheel'], stadium: [718, 736, 'the stadium'], tower: [-18, 196, 'Sunset Tower'],
  airfield: [AX + 40, 3296, 'Dry Lake Airfield'], stadiumCar: [548, 900, 'the stadium car park'], east: [1450, -200, 'the east side'],
  lighthouse: [-3140, -1800, 'North Point Light'], harbour: [-3080, 620, 'the harbour at Port Meridian'],
};

// ---- The videos --------------------------------------------------------------------------------------------------------------------------------------------
// file: in assets/cine, once it has been made (until then the lines are spoken by the people standing there). lines: what is said in it, each with the second
// it starts (at) for the subtitles. Nobody's face is ever shown as yours: you choose who you are.
export const CINES = {
  open: { title: 'the garage burns', lines: [P('pops', "Ace? It's Pops.", { at: 0.6 }), P('pops', "They're coming back, and I'm too old to stop them on my own. Come home, kid.", { at: 2.3 })] },
  crews: { title: 'the four crews', lines: [
    S('lu', 'Four crews run these streets, and every one of them hates Crane for a reason of its own.'),
    S('lu', "The Old Town Kings. They'll have your car before you've locked it. Crane bulldozed their clubhouse."),
    S('lu', 'The Dockside Syndicate. The Admiral will sell you anything, including your own watch. Crane wants their wharf.'),
    S('lu', "The Basin Vipers. They fight for every corner, because corners are all they've got."),
    S('lu', "And out past the airfield, the Desert Saints. Nobody has ever caught one. I'm not sure anybody has seen one twice.")] },
  grey: { title: 'the one in the grey coat', lines: [
    S('lu', 'Across the street. The one in the gray coat. He never moved. He just stood there, watching you.'), S('you', "He's getting into a car.")] },
  overheard: { title: 'what Reyes wanted heard', lines: [
    S('crane', 'You lost my ledger, Vance. My ledger. I am eleven days from being mayor.'), S('vance', "It's Ace. The driver. Back from up north."),
    S('crane', 'And the other one?'), S('vance', 'Still thinks you saved his life.'), S('crane', "Five years he's believed it. See that he goes on believing it.")] },
  confession: { title: 'the back door', lines: [
    S('dez', "It started as two hundred. You know how it goes. No, you don't, do you? You always knew when to drive away."),
    S('dez', "They said the place would be empty. They said all I had to do was leave the back door off the latch. It's a building, Ace! It's bricks! He told me he'd be at Lu's that night."),
    S('you', "He was upstairs. He's your father."), S('dez', "You think I don't know? Every night, I hear him coughing.")] },
  jet: { title: 'low over the city', lines: [S('news', "If you looked up this evening: yes, that was a jet. And no, we don't know either.")] },
  lighthouse: { title: 'North Point Light', lines: [S('caller', "That's close enough."), S('you', 'I know that voice.'), S('caller', 'You should. I taught you to drive.')] },
  manhunt: { title: 'live from City Hall', lines: [
    S('crane', 'Somebody burned Old Town. Homes. Families. I weep for them. And I give you my word: we will find this driver.'),
    S('news', 'Police say the suspect is armed, dangerous, and goes by the name of Ace.')] },
  broadcast: { title: 'every screen in the city', lines: [
    S('vance', 'Crane paid me. The bridge, the fires, the brother, all of it.'), S('crane', 'Turn it off. Turn it off!'), S('news', 'We appear to be having some technical... Is this real?')] },
  tower: { title: 'the top of the tower', lines: [
    S('crane', 'Do you know what this place was before me? Damp. Damp, and poor, and in my way.'), S('you', 'It was home.'), S('crane', "I'd have put your name on a bench.")] },
  home_law: { title: 'home', lines: [S('lu', "Detective Reyes sent a cake. The basement's empty. She's got the big office now.")] },
  home_own: { title: 'home', lines: [S('lu', 'Somebody paid off every mortgage in Old Town last night. In new banknotes. They smell of gasoline.'), S('you', 'Strange.')] },
};

// ---- The missions ------------------------------------------------------------------------------------------------------------------------------------------
// id, ch (chapter), title, who (the one waiting at the marker), at (the place), after (missions done first), gang (a gang's initiation: joining it),
// needGang (only once you are in a gang), intro / outro (talk), steps, pay, give (something of yours to keep), end (the last one).
export const MISSIONS = [
  // ===== Chapter 1: HOME AGAIN =====
  { id: 'homecoming', ch: 1, title: 'HOMECOMING', who: 'dez', at: 'garage', after: [], pay: 1500,
    intro: [cine('open'),
      S('dez', 'Five years. No calls, no postcards. And you turn up the week the garage burns down.'), S('you', 'Pops left me a message. Where is he?'),
      S('dez', 'Alive. He was asleep upstairs when it went up. A fireman carried him out over his shoulder. Pops complained the whole way down.'), S('you', 'That sounds like him. Who did it?'),
      S('dez', 'Men in a gray van. Same as the bakery, the laundromat, the tire place. Everybody who got a letter from Crane Development, and said no.'), S('you', 'Silas Crane.'),
      S('dez', "He's running for mayor now. His face is on every bus. A Better Sunset, it says. He wants Old Town flat, so he can stand his glass towers on it."), S('you', 'And the police?'),
      S('dez', 'Ask Mama Lu about the police. Get some wheels, Ace. You still remember how to drive?'), S('you', "It's the only thing I ever remembered.")],
    steps: [{ do: 'board', what: 'car', text: 'Get a car: walk up to one and press F.' },
      { do: 'goto', at: 'diner', drive: true, meet: 'lu', text: "Drive to Mama Lu's diner downtown.",
        talk: [S('lu', 'Well. Look what the wind dragged in. You got thin, honey.'), S('you', 'You got a new sign.'), S('lu', "Don't you charm me. Five years, Ace. I kept your stool."),
          S('you', "This time I'm staying. Who burned down the garage, Lu?"),
          S('lu', "You didn't hear it from me. Three of Crane's hired men drink by the docks every night. They pay in new banknotes, and they smell of gasoline."),
          S('lu', "But you listen. There's a detective called Vance. People who complain about Crane get to meet him. Then they stop complaining."), S('you', "Then I won't complain.")] }],
    outro: [P('caller', "You should have stayed away, Ace. Get back in your car, and keep driving. I won't ask twice."), S('you', 'Who is this?')] },
  { id: 'torch', ch: 1, title: 'TORCH SONG', who: 'lu', at: 'diner', after: ['homecoming'], pay: 3000,
    intro: [S('lu', 'Those boys are down at the old warehouses right now. Celebrating, I hear.'), S('you', 'Celebrating what?'), S('lu', "Next week's fire."),
      S('you', "Then I'd better go and congratulate them."), S('lu', 'Ace. I only just got you back.')],
    steps: [{ do: 'goto', at: 'docks', text: 'Go to the warehouses at the docks.' },
      { do: 'say', lines: [S('thug', "Look who it is. The old mechanic's stray."), S('you', 'Which one of you lit the match?'), S('thug', 'What if it was all of us?'), S('you', 'That saves me some time.')] },
      { do: 'fight', at: 'docks', n: 3, kinds: ['bruiser', 'armed', 'bruiser'], key: 'ped_m2', text: 'Beat the men who burned the garage.' },
      { do: 'say', lines: [S('you', "One of them's running. The gray van!")] },
      { do: 'chase', at: 'docks', hp: 90, speed: 21, model: 'van', color: 0x8a8e94, text: "The driver is getting away in the grey van: ram it until it's wrecked." }],
    outro: [S('you', "There's a Crane Development check in the glovebox. And a list. Twelve addresses. The garage is crossed out."), P('dez', "What's next on it?"), S('you', 'The diner.')] },
  { id: 'sanctuary', ch: 1, title: 'SANCTUARY', who: 'pops', at: 'cathedral', after: ['torch'], pay: 1500,
    intro: [S('pops', 'You took your time.'), S('you', 'One message in five years, Pops.'), S('pops', "One garage in five years. We're even. Come here, kid."),
      S('pops', 'The doctors wanted to keep me in. The priest here makes better coffee, and asks fewer questions.'), S('you', "Dez says you were asleep upstairs. You're never upstairs."),
      S('pops', "That night, I was. Somebody told Crane's men the place was empty. Somebody left the back door off the latch. I've been trying not to think about who."),
      S('pops', "There's a stone in there with your brother's name on it. I put flowers on it for you. You never asked me to."), S('you', 'Nico died because I drove away.'),
      S('pops', "Nico died because somebody told the police which bridge you'd take. That's not the same thing."), S('you', "Pops. Get inside. Those men aren't here to pray.")],
    steps: [{ do: 'say', lines: [S('thug', 'Crane says the old man signs tonight.'), S('you', 'Tell Crane to bring his own pen.')] },
      { do: 'fight', at: 'cathedral', n: 4, kinds: ['bruiser', 'armed', 'bruiser', 'armed'], key: 'agent', text: "Keep Crane's men away from Pops." }],
    outro: [S('pops', 'You still hit like a gearbox.'), S('you', 'You still talk like an exhaust.'), S('pops', "Rebuild it, Ace. The garage. As long as it's standing, they haven't won.")] },
  { id: 'corner', ch: 1, title: 'A REFUND', who: 'dez', at: 'garage', after: ['sanctuary'], pay: 1000,
    intro: [S('dez', "Forty thousand. That's what it costs to put walls round a hole."), S('you', 'What will the bank give us?'), S('dez', "The bank laughed, Ace. Out loud. They've got a Crane poster in the window."),
      S('dez', 'But the corner store sold out to Crane last month. And he keeps his petty cash in its safe.'), S('you', "Then it isn't stealing."), S('dez', 'What is it?'), S('you', 'A refund.')],
    steps: [{ do: 'rob', kind: 'shop', min: 1000, text: 'Rob a convenience store (a 24H SHOP sign): take the till and crack the safe.' },
      { do: 'lose', text: 'Lose the police.' },
      { do: 'goto', at: 'garage', meet: 'dez', text: 'Take the money back to Dez at the garage.',
        talk: [S('dez', "That's a floor, and most of a door. Where did you learn to be calm like that?"), S('you', 'Up north. You drive for people who yell, you learn to be quiet.'),
          S('dez', 'And Nico? Do you ever...'), S('you', 'Every day, Dez.'), S('dez', 'Yeah. Me too.'),
          S('dez', 'Crane has half the police. We need people, Ace. We need a crew.'), S('you', 'Lu will know who.')] }] },
  // ===== Chapter 2: STREETS =====
  { id: 'sides', ch: 2, title: 'PICK A SIDE', who: 'lu', at: 'diner', after: ['corner'], pay: 0,
    intro: [cine('crews'), S('you', 'And I join one.'), S('lu', "You prove yourself to one. The other three won't be sending you a birthday card.")],
    steps: [], outro: [] },
  { id: 'g_kings', ch: 2, title: 'JOYRIDE', who: 'rufus', at: 'kings', gang: 'kings', after: ['sides'], pay: 4000,
    intro: [S('rufus', "Lu sent you? Lu only sends me people who can drive, or people she's angry with. Which are you?"), S('you', 'Both.'),
      S('rufus', "Ha! There's a car outside the stadium with my name on it. Well. It'll have my name on it when you get here. Three minutes."), S('you', "And if I'm late?"), S('rufus', "Then it's a very long walk home.")],
    steps: [{ do: 'goto', at: 'stadium', text: 'Go to the stadium.' }, { do: 'board', what: 'car', text: 'Take any car.' },
      { do: 'goto', at: 'kings', drive: true, limit: 180, text: "Bring the car to the Kings' corner in Old Town." }],
    outro: [S('rufus', 'Two scratches. I can live with two scratches. Welcome to the Kings.'), S('rufus', 'From now on, when you take a car, nobody in this city saw a thing.')] },
  { id: 'g_syndicate', ch: 2, title: 'SHAKEDOWN', who: 'admiral', at: 'syndicate', gang: 'syndicate', after: ['sides'], pay: 5000,
    intro: [S('admiral', 'I commanded a ship once. Now I command a car park, with a view.'), S('admiral', "I don't need muscle. I need somebody who can walk into a shop, and walk out richer."), S('you', 'Which shop?'),
      S('admiral', 'A pawnbroker who has forgotten who lent him the money. He keeps a pistol under the counter. Do mind it.')],
    steps: [{ do: 'rob', kind: 'pawn', min: 2000, text: 'Rob a pawn shop (a PAWN SHOP sign).' }, { do: 'lose', text: 'Lose the police.' },
      { do: 'goto', at: 'syndicate', text: 'Bring the Admiral his cut, at the wharf.' }],
    outro: [S('admiral', 'No alarm, no bodies, no crumbs. You have a light touch.'), S('admiral', "You're Syndicate now. My fences will pay you properly for whatever you... find.")] },
  { id: 'g_vipers', ch: 2, title: 'TURF WAR', who: 'snake', at: 'vipers', gang: 'vipers', after: ['sides'], pay: 4000,
    intro: [S('snake', 'See that corner? My mother sold flowers on it. Now five Kings are standing on it, eating chips.'), S('you', 'You want them gone.'), S('snake', 'I want them sorry. Chips and all.')],
    steps: [{ do: 'goto', at: 'vturf', text: 'Go to the corner the Kings have taken.' },
      { do: 'fight', at: 'vturf', n: 5, kinds: ['bruiser', 'armed', 'bruiser', 'enforcer', 'armed'], key: 'street', text: "Beat the Kings off the Vipers' corner." }],
    outro: [S('snake', 'My mother would have liked you. She liked nobody.'), S('snake', "You're a Viper. We don't bruise easy. Now, neither will you.")] },
  { id: 'g_saints', ch: 2, title: 'GHOST RIDER', who: 'preacher', at: 'saints', gang: 'saints', after: ['sides'], pay: 4000,
    intro: [S('preacher', 'Out here, a soul is worth exactly as much as its disappearing.'), S('you', 'Is that scripture?'), S('preacher', "It's experience."),
      S('preacher', 'Light up the police. Let them see your face. Then take it away from them.')],
    steps: [{ do: 'wanted', stars: 2, text: 'The police are coming.' }, { do: 'lose', text: 'Lose the police: get out of sight and stay there.' },
      { do: 'goto', at: 'saints', text: 'Go back to Preacher at the airfield gate.' }],
    outro: [S('preacher', "Like smoke through a fence. You're a Saint."), S('preacher', "The law has a short memory for our kind. You'll see.")] },
  { id: 'firesale', ch: 2, title: 'FIRE SALE', who: 'lu', at: 'diner', needGang: true, after: ['sides'], pay: 5000,
    intro: [S('lu', "That list you found. It's tonight, Ace. The diner is tonight."), S('you', 'Who else knows?'), S('lu', 'You, me, and thirty years of cooking.'), S('you', 'Go home, Lu.'), S('lu', 'I am home.')],
    steps: [{ do: 'say', lines: [S('thug', 'There it is. Burn it down!'), S('lu', 'I have a frying pan, and I am not afraid of prison!')] },
      { do: 'fight', at: 'diner', waves: [3, 4], kinds: ['bruiser', 'armed', 'bruiser', 'enforcer', 'armed', 'bruiser', 'armed'], key: 'ped_m2', text: "Don't let them burn the diner." },
      { do: 'say', lines: [cine('grey')] },
      { do: 'tail', at: 'diner', near: 0, far: 150, secs: 50, speed: 24, model: 'saloon', color: 0x55585e, text: 'Get a car and keep up with the man in grey.' }],
    outro: [S('you', 'He took the bridge flat out, with no lights. Nobody drives like that.'), P('lu', 'You do.'), S('you', 'No. I was taught to.')] },
  // ===== Chapter 3: BIG SCORES =====
  { id: 'ledger', ch: 3, title: 'PAPER TRAIL', who: 'wire', at: 'wheel', needGang: true, after: ['firesale'], pay: 6000,
    intro: [S('wire', "Stop there. Closer. No, not that close. You're Ace. I'm Wire. I read people's email."), S('you', 'Whose?'), S('wire', "Everybody's. Crane's is the only one that's ever frightened me."),
      S('wire', "Detective Vance keeps a ledger. Real paper, because he isn't stupid. Every judge, every cop, every councilman that Crane ever bought."),
      S('wire', 'It crosses town tonight in a black sedan, and it leaves from the stadium.'), S('you', 'You want me to take it off him.'),
      S('wire', "I want you to wreck it. Paper survives a crash. Trust me, I've done the math.")],
    steps: [{ do: 'goto', at: 'stadiumCar', drive: true, limit: 150, text: 'Get to the stadium car park before the courier leaves.' },
      { do: 'chase', at: 'stadiumCar', hp: 110, speed: 23, model: 'saloon', color: 0x0c0c0e, text: "Wreck the courier's black saloon." },
      { do: 'say', lines: [P('wire', "It's in the trunk, under the spare tire. People are so predictable.")] },
      { do: 'goto', at: 'wheel', meet: 'wire', text: 'Take the ledger to Wire at the Big Wheel.',
        talk: [S('wire', 'Oh, this is beautiful. Names, dates, amounts. He even puts a little line through his sevens.'), S('you', 'Is it enough?'),
          S('wire', "To embarrass Crane? Yes. To stop him? No. He'd sue the paper for being paper."),
          S('wire', "But there's something odd. Somebody has torn some pages out. Five years ago. One week in October."), S('you', 'The week my brother went off the Harbour Bridge.'),
          S('wire', "Oh. I'm sorry. I'm... I'll keep looking.")] }] },
  { id: 'reyes', ch: 3, title: 'THE GOOD COP', who: 'reyes', at: 'stadiumCar', after: ['ledger'], pay: 6000,
    intro: [S('reyes', "Don't run. If I wanted you in a cell, I'd have brought a louder car."), S('you', 'Detective.'),
      S('reyes', 'Reyes. They gave me the office in the basement. I asked one question about Vance, and now I count parking tickets.'), S('you', 'What was the question?'),
      S('reyes', "How does a man on a detective's salary own a boat?"),
      S('reyes', "He's meeting somebody tonight. He knows my car. He doesn't know yours. Follow him. Don't lose him, and don't let him see you.")],
    steps: [{ do: 'board', what: 'car', text: 'Get a car Vance does not know: any car.' },
      { do: 'tail', at: 'stadium', near: 14, far: 150, secs: 60, speed: 13, model: 'suv', color: 0x1a2a4a, text: 'Follow Vance from the stadium. Not too close, and not too far.' },
      { do: 'say', lines: [cine('overheard')] }],
    outro: [S('you', 'Reyes. What other one?'), P('reyes', "I was hoping you'd tell me.")] },
  { id: 'ice', ch: 3, title: 'ICE COLD', who: 'wire', at: 'wheel', after: ['reyes'], pay: 8000,
    intro: [S('wire', "I've been through Vance's handwriting all night. I dream in sevens now."),
      S('wire', 'Crane washes his money through the diamond showrooms downtown. Hit one hard enough, and his insurers start reading the small print.'), S('you', 'Three guards. Cameras.'),
      S('wire', "I'll do the cameras. You do the guards. Smash fast, grab everything, run. You'll be fine. Probably."), S('you', 'You always say probably.'), S('wire', "I'm always honest.")],
    steps: [{ do: 'rob', kind: 'jeweller', min: 25000, text: 'Rob a Diamond Jeweller: take at least $25,000.' }, { do: 'lose', text: 'Lose the police.' }],
    outro: [P('wire', 'His insurers just called him. He threw the phone so hard that I lost the microphone.')] },
  { id: 'highroller', ch: 3, title: 'HIGH ROLLER', who: 'lu', at: 'diner', after: ['ice'], pay: 10000,
    intro: [S('lu', "Crane owns the casinos, honey. Every chip on those tables is somebody's rent."), S('you', 'I need the vault.'),
      S('lu', "Then you need the pit boss. He carries the key card, and he's scared of everything except Crane."), S('you', 'I can work on that.'),
      S('lu', "And Ace? While you're in there, look for a drawer marked friends. That's where they keep the debts.")],
    steps: [{ do: 'rob', kind: 'casino', min: 30000, text: "Rob a casino: take at least $30,000. The pit boss has the vault's key card." }, { do: 'lose', text: 'Lose the police.' }],
    outro: [S('you', 'Lu. I found the drawer.'), P('lu', 'And?'), S('you', 'Eighty thousand dollars. Marked paid in full, the night of the fire.'), P('lu', 'Whose name is on it?'), S('you', 'Dez.')] },
  { id: 'marker', ch: 3, title: 'PAID IN FULL', who: 'dez', at: 'garage', after: ['highroller'], pay: 4000,
    intro: [S('you', 'Eighty thousand dollars, Dez.'), S('dez', 'Where did you get that?'), S('you', "Crane's casino. Paid in full. The night of the fire."), cine('confession'),
      { choice: { set: 'dez', q: 'DEZ LET THEM IN. WHAT DO YOU DO?', opts: [['stay', 'FORGIVE HIM', 'He stays, and he builds it back up'], ['out', 'TELL HIM TO GO', 'Out of Old Town, tonight']] } },
      S('you', "Then you're going to build it back up. Every brick. And you're going to tell him yourself.", { if: ['dez', 'stay'] }), S('dez', "He'll never speak to me again.", { if: ['dez', 'stay'] }),
      S('you', "He'll yell. Yelling's good.", { if: ['dez', 'stay'] }),
      S('you', 'Get out of Old Town, Dez. Tonight. Before I think of something better.', { if: ['dez', 'out'] }), S('dez', "Ace. You're all I've got.", { if: ['dez', 'out'] }),
      S('you', 'Then you should have thought about that at the back door.', { if: ['dez', 'out'] }),
      S('thug', 'How touching. Mister Crane would like his investment back.')],
    steps: [{ do: 'fight', at: 'garage', n: 5, kinds: ['bruiser', 'armed', 'enforcer', 'armed', 'bruiser'], key: 'agent', text: "Crane's men have come for Dez. Stop them." }],
    outro: [S('dez', "They came for me too. I suppose that means I'm fired.", { if: ['dez', 'stay'] }), S('you', "Run, Dez. And don't look back. I know how that feels.", { if: ['dez', 'out'] })] },
  { id: 'vault', ch: 3, title: 'THE VAULT', who: 'wire', at: 'wheel', after: ['marker'], pay: 15000,
    intro: [S('wire', "I heard about Dez. I'm sorry. I'm bad at sorry, so I brought you a bank."),
      S('wire', 'After the casino, Crane moved everything. Campaign money, bribe money, all of it, into the bank vaults. Fourteen doors.'), S('you', "I'll need something bigger than a drill."),
      S('wire', "There's a rocket launcher in the trunk of your car. I'm not asking. I'm just observing.")],
    steps: [{ do: 'rob', kind: 'bank', min: 50000, text: 'Rob a bank: take at least $50,000. A rocket opens a vault.' }, { do: 'lose', text: 'Lose the police.' }],
    outro: [P('wire', 'That was his election, Ace. You just drove off with his election.'), S('you', "There's an envelope in the last box. Torn pages. In Vance's handwriting."), P('wire', 'October?'), S('you', 'October.'),
      P('wire', "Don't read it while you're driving.")] },
  // ===== Chapter 4: WINGS =====
  { id: 'wings', ch: 4, title: 'LEARNING TO FLY', who: 'juno', at: 'airfield', after: ['vault'], pay: 5000,
    intro: [S('juno', "You're Ace. You walk like a driver. Eyes down, no altitude."), S('you', 'Wire says you fly.'), S('juno', 'I flew for Crane for two years. Then I looked in one of the boxes.'), S('you', 'What was in it?'),
      S('juno', "Somebody's house. Keys, photographs, a child's shoes. He keeps what he clears out. He likes to look at it."),
      S('juno', "His money leaves from this airfield. So you're going to learn to fly. Take the little propeller plane through every ring, then put her down. Gently. She's older than both of us.")],
    steps: [{ do: 'board', what: 'prop', lend: true, text: 'Get in the light aircraft on the apron.' },
      { do: 'rings', pts: [[AX, 2150, 60], [AX - 400, 1750, 110], [AX - 900, 2250, 150], [AX - 1000, 3300, 150], [AX - 600, 4400, 110], [AX, 4900, 70]], r: 22, text: 'Fly through the rings. (W throttle up, SPACE pull up, A/D bank.)' },
      { do: 'land', text: 'Land on the runway and come to a stop.' }],
    outro: [S('juno', 'You only scared me twice. My first husband never got it under five.')] },
  { id: 'jet', ch: 4, title: 'RED EYE', who: 'juno', at: 'airfield', after: ['wings'], pay: 20000, give: 'plane:jet',
    intro: [S('juno', "That's Crane's jet on the apron, with its hold full of money. He flies tonight."), S('you', "Not in that, he doesn't."),
      S('juno', 'Take it low over the city, so all his people look up. Then bring it home.'), S('you', "That's showing off."), S('juno', "That's advertising.")],
    steps: [{ do: 'board', what: 'jet', text: "Steal Crane's business jet on the apron." },
      { do: 'rings', pts: [[AX, 2050, 90], [3200, 1500, 280], [1200, 600, 330], [0, 0, 380], [-600, 700, 340], [1500, 1800, 300], [AX - 600, 4300, 120]], r: 34, text: 'Fly over the city, through the rings.' },
      { do: 'land', text: 'Bring the jet back down on the runway.' }],
    outro: [cine('jet'), S('juno', "She's yours. And Ace, there was a phone in the cockpit. It hasn't stopped ringing since you landed."), P('caller', 'You fly like you drive. Too fast into the turn.'), S('you', 'Who are you?'),
      P('caller', 'North Point Light. Come alone. And bring the pages.')] },
  { id: 'grave', ch: 4, title: "DEAD MAN'S NUMBER", who: 'caller', at: 'lighthouse', after: ['jet'], pay: 5000,
    intro: [cine('lighthouse'), S('nico', 'Hello, Ace.'), S('you', 'Nico. I buried you.'), S('nico', "You buried a box. You didn't even come to watch."),
      S('nico', "I went off the Harbour Bridge with the police behind me, because my own blood told them where we'd be. Crane pulled me out of the water. Crane paid for my face."),
      S('you', 'I never told anybody. I waited at the other end of that bridge until it got light.'), S('nico', 'Liar!')],
    steps: [{ do: 'fight', at: 'lighthouse', n: 1, kinds: ['enforcer'], as: 'nico', text: 'Make Nico listen.' },
      { do: 'goto', at: 'lighthouse', meet: 'nico', text: 'Talk to Nico.',
        talk: [S('nico', 'Go on, then. Finish it.'), S('you', "Read it, Nico. October. Vance's handwriting."),
          S('nico', "Harbour Bridge, nine o'clock. Two cars, two drivers. From Silas Crane: twenty thousand."), S('nico', 'He told me it was you. He sat on my hospital bed, and he told me it was you.'),
          S('you', 'With both of us gone, he thought Pops would sell.'), S('nico', "And when Pops didn't, he sent me back with a match."),
          S('nico', "I lit it, Ace. The garage. I didn't know he was upstairs. I stood across the street, and I heard him yell, and I went in. Who do you think carried him out?"),
          S('you', 'Pops said it was a fireman.'), S('nico', 'Pops was being polite.'),
          { choice: { set: 'nico', q: 'YOUR BROTHER BURNED DOWN YOUR HOME. AND HE IS ALIVE.', opts: [['trust', 'COME HOME', 'He is still your brother'], ['walk', 'WALK AWAY', 'Not yet. Maybe not ever']] } },
          S('you', 'Come home.', { if: ['nico', 'trust'] }), S('nico', "Not yet. He still thinks I'm his. That's worth something.", { if: ['nico', 'trust'] }),
          S('you', 'You burned our home down, Nico.', { if: ['nico', 'walk'] }), S('nico', "I know. I'll pay for it. Just not today.", { if: ['nico', 'walk'] })] }] },
  // ===== Chapter 5: THE CROWN =====
  { id: 'burned', ch: 5, title: 'BURNED', who: 'lu', at: 'diner', after: ['grave'], pay: 3000,
    intro: [cine('manhunt'), S('lu', "That's you on the television, honey. They used a terrible photograph."), S('you', 'He actually cried.'), S('lu', "They're coming up the street. Back door. Go, honey, go!")],
    steps: [{ do: 'wanted', stars: 4, text: 'Every unit is after you.' }, { do: 'lose', text: 'Lose the police.' }],
    outro: [P('lu', "You're alive. Good. Now sit down, if you can. Vance has taken Pops.")] },
  { id: 'detective', ch: 5, title: 'DIRTY DETECTIVE', who: 'reyes', at: 'stadiumCar', after: ['burned'], pay: 12000,
    intro: [S('reyes', 'Vance walked into the cathedral with six men, and walked out with your Pops. He says the old man burned down his own garage, for the insurance.'), S('you', 'Where is he?'),
      S('reyes', "Not at the station. That's what worries me. He's at the stadium, with the lights off."), S('you', "You're a police officer."), S('reyes', "I'm off duty. I'm also looking at my shoes. Go.")],
    steps: [{ do: 'goto', at: 'stadium', text: 'Find Vance at the stadium.' },
      { do: 'fight', at: 'stadium', n: 5, kinds: ['enforcer', 'armed', 'armed', 'enforcer', 'bruiser'], key: 'agent', text: "Take out Vance's men." },
      { do: 'say', lines: [S('vance', "You're a driver. You drive. That's all you people ever do."), S('you', "Then you'd better start running.")] },
      { do: 'chase', at: 'stadium', hp: 150, speed: 25, model: 'suv', color: 0x1a2a4a, text: 'Vance is running: wreck his car.' },
      { do: 'say', lines: [S('vance', 'All right! All right! Crane paid me. The bridge, the fires, the brother, all of it!'), S('you', "Say it again. Slower. There's a detective on the phone."), P('reyes', 'Got it. Every word. Morning, Vance.')] },
      { do: 'goto', at: 'garage', meet: 'pops', text: 'Pops is safe. Go and see him at the garage.',
        talk: [S('pops', "He wanted me to sign a confession. I told him I'd left my glasses in the fire."), S('you', "Pops. There's something about that night. The fireman."),
          S('pops', "I know my own boy's arms, Ace. I was only waiting for one of you to say it.")] }] },
  { id: 'brothers', ch: 5, title: 'BLOOD', who: 'wire', at: 'wheel', after: ['detective'], pay: 10000,
    intro: [S('wire', "I've got Nico's phone on my screen. It stopped moving an hour ago. Port Meridian. In the harbour."), S('you', 'In it?'),
      S('wire', "Beside it. Crane found out whose side he's on. They'll wait for the tide, and then... Ace, just drive.")],
    steps: [{ do: 'goto', at: 'harbour', drive: true, limit: 420, text: 'Get to the harbour at Port Meridian, west over the water, before the tide turns.' },
      { do: 'fight', at: 'harbour', waves: [4, 4], kinds: ['armed', 'bruiser', 'enforcer', 'armed', 'enforcer', 'armed', 'bruiser', 'enforcer'], key: 'agent', text: 'Get Nico out.' },
      { do: 'goto', at: 'harbour', meet: 'nico', text: 'Talk to Nico.',
        talk: [S('nico', 'You took your time.'), S('you', "That's what Pops said."), S('nico', "Crane's having his victory party tonight. He's going to read out a confession, live on television. Yours. I was supposed to get you to sign it."),
          S('you', 'And?'), S('nico', "I signed it for you. I've always been good at signatures."), S('you', 'Nico.'), S('nico', 'I signed it Silas Crane.')] }] },
  { id: 'election', ch: 5, title: 'A BETTER SUNSET', who: 'wire', at: 'wheel', after: ['brothers'], pay: 10000,
    intro: [S('wire', 'Crane has bought every screen in the city for his victory speech. So I bought three small boxes.'),
      S('wire', "One at the stadium, one at the docks, one under the Big Wheel. When he smiles, I play Vance's confession. With subtitles."), S('you', 'How long have we got?'),
      S('wire', "Until he's finished thanking his mother. Four minutes.")],
    steps: [{ do: 'drops', at: ['wheel', 'docks', 'stadium'], hold: 3, limit: 240, text: "Plant Wire's boxes: stop at each one." }],
    outro: [P('wire', "And... he's smiling. Three. Two. One."), cine('broadcast')] },
  { id: 'crown', ch: 5, title: 'THE CROWN', who: 'nico', at: 'garage', after: ['election'], pay: 50000, end: true,
    intro: [S('nico', "The whole city's out in the street. He's locked himself in the tower, with everybody he can still afford."), S('you', 'And Pops?'),
      S('nico', "Making coffee. He hasn't yelled at me yet. It's terrible."), S('you', 'Are you coming?'), S('nico', "You drive. I'll navigate. Like we used to."), S('nico', 'And this time, we both cross the bridge.')],
    steps: [{ do: 'goto', at: 'tower', text: 'Go to Sunset Tower.' },
      { do: 'say', lines: [cine('tower')] },
      { do: 'fight', at: 'tower', waves: [4, 4], kinds: ['enforcer', 'armed', 'enforcer', 'armed', 'bruiser', 'enforcer', 'armed', 'enforcer'], key: 'agent', text: "Get through Crane's security." },
      { do: 'say', lines: [S('you', "That's his car. He's running!")] },
      { do: 'chase', at: 'tower', hp: 190, speed: 27, model: 'sports', color: 0xd8d8dc, text: 'Crane is fleeing in his car: wreck it.' },
      { do: 'say', lines: [S('crane', "How much? There's always a number. Name it!"),
        { choice: { set: 'crane', q: 'SILAS CRANE IS YOURS. WHAT HAPPENS TO HIM?', opts: [['law', 'HAND HIM TO REYES', 'Let a judge read the ledger'], ['own', 'TAKE IT ALL AND LET HIM WALK', '$200,000, and he never comes back']] } },
        S('you', 'Eighty thousand. Paid in full.', { if: ['crane', 'law'] }), S('reyes', "Silas Crane, you're under arrest. I've been practicing that in the basement.", { if: ['crane', 'law'] }),
        S('you', 'All of it.', { if: ['crane', 'own'] }), S('crane', "And then I'm free to go?", { if: ['crane', 'own'] }),
        S('you', "Then you're free to walk. Nobody in this city will ever give you a ride.", { if: ['crane', 'own'] })] },
      { do: 'goto', at: 'garage', meet: 'pops', with: ['nico', 'lu', ['dez', { if: ['dez', 'stay'] }]], text: 'Go home.',
        talk: [S('pops', 'Five years away, and you come back and fix everything in a week.'), S('you', 'Not everything. It still needs a roof.'),
          S('nico', "I'm good with ladders.", { if: ['nico', 'trust'] }), S('nico', "I brought a ladder. If you'll have me.", { if: ['nico', 'walk'] }), S('you', 'Hold it steady.', { if: ['nico', 'walk'] }),
          S('dez', "I'll hold the bottom.", { if: ['dez', 'stay'] }), S('pops', "You'll hold your tongue. Then you'll hold the ladder.", { if: ['dez', 'stay'] }),
          S('pops', "There's a postcard from Dez. No address. He's working. Building houses, he says.", { if: ['dez', 'out'] }), S('you', 'Good.', { if: ['dez', 'out'] }), S('pops', "I put it on the fridge. Don't tell him.", { if: ['dez', 'out'] }),
          { cine: 'home_law', if: ['crane', 'law'] }, { cine: 'home_own', if: ['crane', 'own'] },
          S('pops', "Well? Don't just stand there. Somebody pass me a hammer."), S('you', "I'm home, Pops.")] }] },
];

// What each choice gives you besides words: by flag and answer.
export const CHOSEN = { 'crane:own': { pay: 200000 } };

// ---- The news, a little after a mission: SUNSET FM has noticed ------------------------------------------------------------------------------------------------
export const NEWS = {
  torch: [S('news', 'A gray van was found upside down near the docks last night. Police say it was parked badly.')],
  corner: [S('news', 'A corner store has reported the theft of money it says it never had. Detectives are confused.')],
  firesale: [S('news', "Mama Lu's diner will open as usual tomorrow. Lu says the soup tastes a little of smoke, and that it's an improvement.")],
  ledger: [S('news', 'If you have lost a ledger, an anonymous caller would like you to know that it makes wonderful reading.')],
  ice: [S('news', 'Diamonds are forever, says the old song. Downtown today, it was about ninety seconds.')],
  highroller: [S('news', 'They say the house always wins. This morning, the house would like to speak to the manager.')],
  vault: [S('news', 'A bank has asked its customers not to worry. It has also asked if any of them own a rocket launcher.')],
  detective: [S('news', 'A detective has been arrested by a detective. The basement of police headquarters is said to be delighted.')],
  election: [S('news', 'Counting has stopped in the race for mayor. One of the candidates is no longer taking questions.')],
  crown: [S('news', "Silas Crane has moved into smaller premises. There's no view, but the rent is free.", { if: ['crane', 'law'] }),
    S('news', "Silas Crane has left the city, on foot. If you see him, please don't stop.", { if: ['crane', 'own'] })],
};

// ---- What you say while you play (voice.js says one now and then, never the same one twice running) --------------------------------------------------------------
// before: only until that mission is done. after: only once it is.
export const BARKS = {
  steal: ["I'll bring it back. Probably.", 'Sorry! Bit of an emergency.', 'You left the engine running.', 'Nice car. Mine now.'],
  sweet: ['Oh, I like this one.', 'Listen to that engine.', 'Now we are talking.', "Pops would've loved this."],
  crash: ["That'll buff out.", 'I meant to do that.', 'Who put that there?', 'Ow. Ow, ow, ow.'],
  hurt: ["I'm hit!", 'That hurt!', 'Okay. That was rude.', 'Keep moving, Ace. Keep moving.'],
  wanted: ['Here they come.', 'Time to drive.', 'Somebody called it in.', 'Not today, officer.'],
  worse: ["They're really not happy.", 'How many of them are there?', 'I should have stayed up north.', 'More of them. Wonderful.'],
  heli: ["They brought a helicopter. I'm flattered.", 'Get that light off me!'],
  clear: ['Lost them.', 'And breathe.', 'Too slow.', "I think that's the last of them."],
  arrest: ["All right, all right. I'm not going anywhere.", 'You got me.', 'Mind the jacket.', 'Lu is going to be so angry.'],
  ko: ['Not like this.', "I'll just lie down for a minute.", 'Everything hurts.'],
  rob: ['Nobody needs to be a hero.', 'This is a robbery. Sorry about that.', 'Hands where I can see them. Thank you.', "Everybody stay calm. I'm very calm."],
  robbed: ['Keep the change.', 'Thank you for your business.', 'And that is my cue.', 'Time to go.'],
  air: ['Woo-hoo!', 'Hold on!', 'This was a better idea on the ground.', "Don't look down. Don't look down."],
  fall: ['Oh no. No, no, no!', 'Bad idea! Bad idea!'],
  won: ['Anybody else?', 'Stay down.', "That's that, then.", 'I did ask nicely.'],
  buy: ["I'll take it.", 'Do I get a receipt?', 'Perfect.', 'Worth every penny. Somebody\'s penny.'],
  reload: ['Reloading.', 'One second!', 'Hold that thought.'],
  hostage: ["Just walk with me. You'll be fine.", 'Nobody do anything silly.'],
  swim: ['Cold! Cold, cold, cold!', 'I just had these cleaned.'],
  idle: ['Five years, and it still smells of salt and gasoline.', 'I should go and see Lu.', 'Where did I park?', { t: "Nico would've liked this.", before: 'grave' }, { t: 'Nico, you maniac.', after: 'grave' }],
};

// ---- Things other people say that are not the story's: the police, the jail ---------------------------------------------------------------------------------------
export const POLICE = {
  stop: ['Turn the engine off, please.', 'License and registration.', 'Do you know how fast you were going?'],
  ticket: ['Drive safely.', 'Slow it down next time.', "I'll let you off with a ticket."],
  chase: ['Pull over!', 'Stop the car!', 'Suspect is not stopping!', 'All units, we have a pursuit.'],
  foot: ['Police! Hands up!', 'Stay where you are!', 'Get on the ground!', 'Drop the weapon!'],
  lost: ['We lost them.', 'Suspect is out of sight. Keep looking.', 'Check that alley.'],
  arrest: ["You're under arrest.", "Hands behind your back. Don't make this harder.", 'Got one in custody.'],
  hostage: ['Let them go!', 'Nobody has to get hurt here.', 'Hold your fire! Hold your fire!'],
};

// ---- For the voices: every spoken line in the script, once ------------------------------------------------------------------------------------------------------
// Returns [{ who, text, ph }]. who is the speaker's voice: 'caller' and 'nico' are one person.
export const speaker = who => (who === 'caller' ? 'nico' : who);
export function spoken() {
  const out = new Map(), add = (who, text, ph) => { const w = speaker(who), k = w + '|' + text, o = out.get(k); if (!o) out.set(k, { who: w, text, ph: !!ph }); else if (!ph) o.ph = false; };
  const walk = l => { for (const x of l || []) { if (Array.isArray(x)) add(x[0], x[1], x[2] && x[2].ph); else if (x.cine) walk(CINES[x.cine].lines); } };
  for (const M of MISSIONS) { walk(M.intro); for (const st of M.steps) { walk(st.talk); walk(st.lines); } walk(M.outro); }
  for (const l of Object.values(NEWS)) walk(l);
  for (const l of Object.values(BARKS)) for (const b of l) add('you', b.t || b);
  for (const l of Object.values(POLICE)) for (const t of l) { add('cop1', t); add('cop2', t); }
  return [...out.values()];
}
