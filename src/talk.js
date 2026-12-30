// TALKING TO PEOPLE. Every word of it, for both versions of the game: somebody speaks, you click what to say, your character says it, and that is how
// you buy things, open a bank account, get a job, ask the way. Only the writing is here (no imports): the web version plays it with talking.js,
// unreal/tools/talk.mjs makes SunsetCityTalkData.h of it for the Unreal version, tools/voices/lines.mjs has every line of it recorded.
//
// A talk:  name   who is speaking, in the subtitles
//          role   whose voice: tools/voices/cast.json has <role>_m and <role>_f (a man and a woman), and the one who looks it speaks
//          open   where it starts: [when, part], the first whose "when" is true
//          parts  { say, do, ask | go | end }: one of the lines of `say` is said (never the same one twice running), what `do` says happens, and then
//                 the choices of `ask` are put to you, or it goes on to another part, or it is over
//          asks   lists of choices, by name, for parts to share
//          short, full, gone   what they say when you cannot pay, when you cannot carry any more, when you walk away
// A line:    '(how it is said) What is said.'  or  ['when', '(how) What is said.']: one with a "when" that is true is taken before one without
// A choice:  t     what you click, and what you say unless `you` has other words for it
//            if    only offered when this is true
//            do    what it does: 'buy:coffee', 'in:100', 'hire:shop'... (ACTS)
//            re    what they answer (one of these)
//            ask | go | end   and then
// "when":    facts (FACTS) joined by &: 'wanted', '!account', 'cash>=50&!debt'

export const FACTS = [
  'cash', 'bank', 'account', 'checks', 'debt',               // money in hand, in the bank, whether you have an account, pay checks not yet paid in, a loan
  'wanted', 'robbed', 'been', 'bought', 'hp',                // stars; this place: 1 you robbed it once, 2 just now; times you have talked here; bought something in this talk; health
  'here', 'shift', 'shifts', 'fired', 'job',                 // you work here; there is a shift for you now; shifts done here; they sacked you; which job you have (JOBS: 1...)
  'trust', 'member', 'strength', 'watch', 'ring',            // they sell you what is not on the shelves; gym membership; 0 to 10; what you wear
  'late', 'tipped', 'mood',                                  // it is night; you left a tip here; how someone in the street is (0 kind, 1 busy, 2 nervous, 3 looking for trouble)
];

export const ACTS = ['buy', 'open', 'in', 'out', 'checks', 'balance', 'loan', 'repay', 'hire', 'shift', 'quit', 'way', 'sorry', 'tip', 'join', 'lesson', 'trust', 'gift', 'alarm', 'fight', 'flee', 'serve'];

// What can be bought. heal: health; ammo, grenades, vest: what it was in the shop's list before there were conversations; prop: what is put on the counter.
export const GOODS = {
  drink:    { name: 'Cold drink', price: 2, heal: 6, prop: 'can_cola' },
  coffee:   { name: 'Coffee', price: 3, heal: 8, prop: 'cup_paper' },
  candy:    { name: 'Candy bar', price: 2, heal: 5, prop: 'candy_bar' },
  sandwich: { name: 'Sandwich', price: 6, heal: 25, prop: 'sandwich' },
  paper:    { name: 'The Sunset Ledger', price: 1, prop: 'newspaper' },
  aid:      { name: 'First aid kit', price: 250, heal: 100, prop: 'first_aid' },
  rounds:   { name: 'Submachine gun rounds (90)', price: 300, ammo: [2, 90], prop: 'ammo_box' },
  shells:   { name: 'Shotgun shells (18)', price: 250, ammo: [3, 18], prop: 'ammo_box' },
  rockets:  { name: 'Rockets (2)', price: 1500, ammo: [4, 2], prop: 'ammo_crate' },
  grenades: { name: 'Grenades (3)', price: 600, grenades: 3, prop: 'ammo_crate' },
  vest:     { name: 'Body armor', price: 800, vest: 100, prop: 'vest' },
  beer:     { name: 'Beer', price: 4, heal: 3, drunk: 12, prop: 'beer_bottle' },
  whiskey:  { name: 'Whiskey', price: 28, heal: 8, drunk: 45, prop: 'whiskey_bottle' },
  eggs:     { name: 'Eggs, hash browns and coffee', price: 15, heal: 50 },
  pancakes: { name: 'Pancakes', price: 11, heal: 40 },
  burger:   { name: 'Burger and fries', price: 16, heal: 60 },
  pie:      { name: 'Cherry pie', price: 6, heal: 20 },
  refill:   { name: 'Coffee', price: 3, heal: 8 },
  steel:    { name: 'Steel watch', price: 2400, own: 'watch', worth: 1 },
  gold:     { name: 'Gold watch', price: 9500, own: 'watch', worth: 2 },
  band:     { name: 'Gold ring', price: 3800, own: 'ring', worth: 1 },
  diamond:  { name: 'Diamond ring', price: 14000, own: 'ring', worth: 2 },
};

// The jobs that pay by check. pay: a shift's, before what your boss puts on top once you have done a few.
export const JOBS = {
  shop:    { n: 1, title: 'STORE ASSISTANT', place: 'shop', pay: 180 },
  diner:   { n: 2, title: 'WAITING TABLES', place: 'diner', pay: 160 },
  courier: { n: 3, title: 'COURIER', place: 'office', pay: 260 },
};

// Where someone in the street can send you.
export const WAYS = { bank: 'the bank', shop: 'the store', diner: 'the diner', gym: 'the boxing gym', jeweller: "the jeweller's", office: 'the offices', liquor: 'the liquor store' };

const bye = (...l) => ({ say: l, end: true });
const goods = (t, id, re, more) => ({ t, do: 'buy:' + id, re, ask: 'menu', ...more });

export const TALKS = {
  // ---- The corner shop -------------------------------------------------------------------------------------------------------------------------------------
  shop: {
    name: 'STOREKEEPER', role: 'shop',
    open: [['wanted', 'wanted'], ['robbed>1', 'thief'], ['robbed', 'again'], ['fired', 'fired'], ['here&shift', 'boss'], ['here', 'tired'], ['', 'hello']],
    short: ["(kindly) You're a little short. It happens to the best of us.", "(sympathetic) That's not quite enough. Something smaller, maybe?"],
    full: ['(amused) You already have more of those than you can carry.', '(puzzled) What would you do with more? You have no pockets left.'],
    gone: ['(to themselves, puzzled) Okay. Bye, then.'],
    asks: {
      menu: [
        { t: 'Something to eat or drink.', ask: 'food', re: ["(cheerful) Sure. It's all fresh. Mostly.", '(bright) You came to the right place. What do you fancy?'] },
        goods('A first aid kit.', 'aid', ["(concerned) Two hundred and fifty. Do I want to know? No. I don't want to know.", '(calmly) There you go. The big bandages are at the bottom.']),
        { t: "Something that isn't on the shelves.", if: 'trust', ask: 'under', re: ['(lowering the voice) Come closer. What do you need?', '(quietly, checking the door) All right. Quick, before somebody comes in.'] },
        { t: "Something that isn't on the shelves.", if: '!trust', go: 'whisper' },
        { t: 'Are you hiring?', if: '!here&!fired', go: 'hiring' },
        { t: 'Heard anything interesting?', go: 'gossip' },
        { t: "Nothing, thanks. I'm just looking.", if: '!bought', go: 'looking' },
        { t: "That's everything, thanks.", if: 'bought', go: 'bye' },
      ],
      food: [
        goods('A cold drink, please.', 'drink', ['(easily) Two dollars. Ice cold. Anything else?', '(cheerful) Good day for it. Two dollars. Anything else?']),
        goods('A coffee to go.', 'coffee', ['(warmly) Three dollars. Careful, the lid lies. Anything else?', '(friendly) Fresh pot. Well, fresh this morning. Anything else?']),
        goods('A sandwich. Whatever is freshest.', 'sandwich', ['(honest) Then not the egg. Here, take the turkey. Six dollars. Anything else?', '(proudly) Made it myself. Six dollars. Anything else?']),
        goods('A candy bar.', 'candy', ['(conspiratorial) Dinner of champions. Two dollars. Anything else?', "(cheerful) Two dollars. I won't tell your dentist. Anything else?"]),
        goods("Today's paper.", 'paper', ['(dry) One dollar. The crossword is wrong again. Anything else?']),
        { t: 'Something else.', ask: 'menu' },
      ],
      under: [
        goods('Rounds for a submachine gun.', 'rounds', ['(quietly) Ninety. You never got them here. What else?'], { ask: 'under' }),
        goods('Shotgun shells.', 'shells', ['(quietly) Eighteen. Shake the box, they rattle. What else?'], { ask: 'under' }),
        goods('A couple of rockets.', 'rockets', ["(whispering, appalled) Two. I don't want to know. I really, really don't. What else?"], { ask: 'under' }),
        goods('Grenades.', 'grenades', ["(whispering) Three. Mind the pins. My cousin didn't. What else?"], { ask: 'under' }),
        goods('A vest. A good one.', 'vest', ['(low, matter of fact) Good vest, this. The last owner barely wore it. What else?'], { ask: 'under' }),
        { t: "Let's go back to groceries.", ask: 'menu', re: ['(relieved, loud again) Groceries! Yes. My favorite subject.'] },
      ],
    },
    parts: {
      hello: { say: ['(friendly, looking up from the till) Hi there. What would you like?', '(bright, welcoming) Hey, come on in. What can I get you?', '(easy, warm) Afternoon. What are you after?',
        ['been>2', "(pleased) Hey, you again! What'll it be?"], ['been>2', '(teasing) My favorite customer. You are all my favorite customer. What do you need?'],
        ['hp<40', "(shocked, worried) Whoa. You're bleeding on my floor. What do you need?"], ['late', '(tired, friendly) Late one, huh? What can I get you?'],
        ['watch>1', '(whistling softly) Nice watch. What can I get you?']], ask: 'menu' },
      whisper: { say: ['(leaning in, suddenly very quiet) Keep your voice down. Who told you to ask me that?'], ask: [
        { t: 'A friend.', re: ["(suspicious, then a shrug) I don't have any friends. But all right. You have an honest face. What do you need?"], do: 'trust:1', ask: 'under' },
        { t: 'Somebody with money.', re: ['(a slow grin) Now that is somebody I like. What do you need?'], do: 'trust:1', ask: 'under' },
        { t: 'Forget I said anything.', re: ['(relieved) Said what? See? Forgotten. Anything else?'], ask: 'menu' }] },
      hiring: { say: ['(surprised, pleased) As it happens, yes. My last stock boy joined a band. You ever work in a store?'], ask: [
        { t: "I'm a fast learner.", go: 'offer', re: ['(nodding) That makes one of us.'] },
        { t: "I've spent a lot of time in stores.", go: 'offer', re: ['(a pause, then a laugh) Something about the way you said that. Never mind.'] },
        { t: 'Do I have to wear a hat?', go: 'offer', re: ['(laughing) No hat. The hat left with the band.'] }] },
      offer: { say: ["(businesslike, warm) Here's the job. You stack the shelves, you look after the customers, and I write you a check at the end. Deal?"], ask: [
        { t: 'Deal.', do: 'hire:shop', go: 'hired' },
        { t: 'Let me think about it.', re: ["(easygoing) Take your time. The shelves aren't going anywhere. Neither am I."], ask: 'menu' }] },
      hired: { say: ['(delighted) Ha! Welcome aboard. The delivery just came in, if you want to start right now.'], ask: [
        { t: "Let's do it.", do: 'shift:shop', re: ["(cheerful) The boxes are at the back. Lift with your knees. That's all the training there is."], end: true },
        { t: "I'll come back later.", re: ['(easygoing) Any time. The boxes will wait for you. They always do.'], end: true }] },
      boss: { say: ['(cheerful) There you are! The delivery is in. Ready for a shift?', '(hopeful) Tell me you are here to work. My back is killing me.', ['shifts>4', '(fondly) Employee of the month. Of one. Ready for another shift?']], ask: [
        { t: 'Ready when you are.', do: 'shift:shop', re: ['(relieved) You are a lifesaver. Boxes at the back.', '(warmly) Good. You know where everything is by now. Better than me.'], end: true },
        { t: "I'm just here to buy something.", re: ['(mock hurt) And I got my hopes up. Go on, what would you like?'], ask: 'menu' },
        { t: 'I quit.', go: 'quit' }] },
      tired: { say: ["(kindly) You've done plenty for now. Give it a while. What can I get you?", '(easy) No boxes yet. You can be a customer for once. What would you like?'], ask: 'menu' },
      quit: { say: ["(hurt) Quit? I'd just learned your name."], ask: [
        { t: 'Sorry. It has to be this way.', do: 'quit:shop', re: ['(sighing, kind) Well. The door is always open. It has to be, it is a store.'], end: true },
        { t: "I'm joking.", re: ["(relieved, cross) Don't do that! I have a condition. The boxes are at the back."], end: true }] },
      fired: { say: ['(cold) You robbed the store you worked in. My mother asks about you, you know. What do you want?'], ask: [
        { t: 'Just to buy something.', re: ['(stiffly) Fine. Money first.'], ask: 'menu' }, { t: "I'll go.", end: true }] },
      gossip: { say: ["(leaning in, enjoying it) The jeweller has new stones in. The cases are glass. I'm just saying what I see.", "(confiding) They say the bank's vault is fuller than it's ever been. Don't look at me like that, it was in the Ledger.",
        '(amused) There is a coach at the boxing gym who could teach a lamp post to fight.', "(warmly) If you want a proper meal, go to the diner. Tell them I sent you. They'll charge you the same.",
        "(dry) The police get their donuts somewhere else now. I miss the business. I don't miss the police.", '(intrigued) The offices are looking for somebody to carry packages. No questions asked, they said. Which made me want to ask questions.'], ask: 'menu' },
      looking: bye("(easygoing) Look all you like. Looking's free.", '(friendly) No problem. Shout if you need me.', '(cheerful) Take your time.'),
      bye: bye('(warmly) Thanks. Take care out there.', '(cheerful) See you soon. Mind the step.', '(friendly) Have a good one.', ['late', '(kindly) Get home safe.']),
      wanted: { say: ['(terrified whisper) No, no, no. There are police everywhere, and they are looking for somebody who looks exactly like you. Please go.'], ask: [
        { t: 'I was just leaving.', re: ['(whispering) Thank you. Thank you. Go.'], end: true }, { t: "It's a common face.", re: ["(desperate) It really isn't. Please."], end: true }] },
      thief: { say: ["(shaking) You just robbed me! What do you want now? My shoes?"], ask: [
        { t: 'To give it back.', do: 'sorry:500', re: ['(stunned) You are giving it back? Nobody gives it back. All right. We never speak of this.'], end: true },
        { t: 'Nothing. Forget you saw me.', re: ["(frightened) I've already forgotten. I'm very good at it."], end: true }] },
      again: { say: ['(wary, hands flat on the counter) I remember you. What do you want?'], ask: [
        { t: 'To pay back what I took.', do: 'sorry:500', re: ['(a long breath) Well. That took some nerve. More than last time. What can I get you?'], ask: 'menu' },
        { t: 'To buy something. With money. My own.', re: ['(unconvinced) That would be new. Go on, then.'], ask: 'menu' },
        { t: 'Nothing. Sorry.', re: ['(quietly) Yeah. Me too.'], end: true }] },
    },
  },

  // ---- The liquor store ------------------------------------------------------------------------------------------------------------------------------------
  liquor: {
    name: 'CLERK', role: 'liquor',
    open: [['wanted', 'wanted'], ['robbed>1', 'thief'], ['robbed', 'again'], ['', 'hello']],
    short: ["(flat) That's not enough. I can count. It's most of the job.", "(dry) Come back when you're richer."],
    full: ["(dry) You're carrying more of that than I have. Go home."],
    gone: ['(dry) Nice talking to you.'],
    asks: {
      menu: [
        goods('A beer.', 'beer', ['(dry) Four dollars. Drink it at home. Or near home. What else?', '(flat) Four. The cold ones are at the back of the fridge, like everything good in life. What else?']),
        goods('A bottle of whiskey.', 'whiskey', ['(a raised eyebrow) That bad, huh? Twenty-eight. What else?', '(approving) Good year. They are all good years if you pour enough. What else?']),
        goods('Something soft. I have to drive.', 'drink', ['(genuinely surprised) Look at that. A responsible adult. Two dollars. What else?']),
        { t: 'Something stronger. In a box.', ask: 'under', re: ['(looking past you at the door) Out the back, they call that the top shelf. Make it quick.', '(low) Lock the door behind you. Kidding. It is always locked.'] },
        { t: 'Do you ever hire?', go: 'hiring' },
        { t: 'What do people talk about in here?', go: 'gossip' },
        { t: 'Nothing. Bye.', if: '!bought', go: 'looking' },
        { t: "That's it.", if: 'bought', go: 'bye' },
      ],
      under: [
        goods('Submachine gun rounds.', 'rounds', ["(low) Ninety. If anybody asks, it's a gift. What else?"], { ask: 'under' }),
        goods('Shotgun shells.', 'shells', ['(low) Eighteen. For the ducks. Big, slow ducks. What else?'], { ask: 'under' }),
        goods('Rockets.', 'rockets', ['(low, impressed) Two. Do not smoke. I mean it. What else?'], { ask: 'under' }),
        goods('Grenades.', 'grenades', ['(low) Three. They are not returnable. What else?'], { ask: 'under' }),
        goods('Body armor.', 'vest', ['(low) It stops most things. Not regret. What else?'], { ask: 'under' }),
        { t: 'Back to the bottles.', ask: 'menu', re: ['(dry) Back to the medicine, then.'] },
      ],
    },
    parts: {
      hello: { say: ["(dry, gravelly) Evening. You're letting the cold air out. What'll it be?", "(bored) Yeah. What'll it be?", '(flat, not unkind) Help you?', ['been>2', "(almost a smile) You again. What'll it be?"],
        ['hp<40', '(looking you up and down) You need a hospital. Failing that, what can I get you?'], ['bank>50000', '(dry) I hear you are doing well. The good stuff is on the top shelf.']], ask: 'menu' },
      hiring: { say: ["(a snort) I have a cat. The cat does everything. Try the store, or the diner. They like people."], ask: 'menu' },
      gossip: { say: ['(wry) Mostly their ex-wives. And how nobody ever checks the back door of the jeweller.', "(low) Somebody's paying good money for drivers. Nobody says who. That's how you know it's somebody.", "(flat) They talk about the weather. It's hot. That's the whole conversation.",
        '(thoughtful) A man came in here yesterday and paid with a gold watch. I sold him two bottles. I still think about it.'], ask: 'menu' },
      looking: bye('(dry) Riveting. Bye.', '(flat) Tell your friends.'),
      bye: bye('(gruff, kind) Go easy.', '(dry) Enjoy. Slowly.', "(gruff) Don't drive with that open."),
      wanted: { say: ['(very calm) There is a patrol car across the street. I am not going to serve you, and you are not going to be here. Are we clear?'], ask: [
        { t: 'Crystal.', re: ['(calm) Good talk.'], end: true }, { t: 'You could hide me.', re: ["(flat) I could also be a dancer. Go."], end: true }] },
      thief: { say: ['(furious, quiet) You have got some nerve coming back in here.'], ask: [
        { t: 'I brought your money back.', do: 'sorry:500', re: ['(a long stare) Hm. Get out before I start liking you.'], end: true }, { t: 'Wrong door. Sorry.', re: ['(flat) Yeah. It is.'], end: true }] },
      again: { say: ["(cold) I know you. There's a bat under this counter, and it has your name on it. I had it engraved."], ask: [
        { t: "I'm here to pay you back.", do: 'sorry:500', re: ["(grudging) Well, I'll be damned. All right. What'll it be?"], ask: 'menu' },
        { t: "I'll pay this time.", re: ["(grim) You'll pay first. What is it?"], ask: 'menu' }, { t: "I'm leaving.", end: true }] },
    },
  },

  // ---- The diner -------------------------------------------------------------------------------------------------------------------------------------------
  diner: {
    name: 'WAITER', role: 'waiter',
    open: [['wanted', 'wanted'], ['robbed>1', 'thief'], ['robbed', 'again'], ['fired', 'fired'], ['here&shift', 'boss'], ['here', 'tired'], ['', 'hello']],
    short: ["(gently) That's a little more than you've got, hon. How about a coffee?"],
    full: ['(amused) Where are you going to put it?'],
    gone: ['(calling after) Your coffee is getting cold!'],
    asks: {
      menu: [
        goods('Eggs, hash browns and a coffee.', 'eggs', ['(calling it through) Number one! Coming right up. Anything else, hon?', '(approving) Can never go wrong with that. Anything else?']),
        { t: 'Something sweet.', ask: 'sweet', re: ['(warmly) A sweet tooth! Pancakes, or the cherry pie?'] },
        goods('A burger and fries.', 'burger', ['(calling it through) Burger, fries! You look like you need it. Anything else?']),
        goods('Just a coffee.', 'refill', ['(easy) Black as my last marriage. Anything else?', '(kindly) Refills are free. Do not tell the cook. Anything else?']),
        { t: "What's good here?", go: 'good' },
        { t: 'Are you hiring?', if: '!here&!fired', go: 'hiring' },
        { t: 'Keep the change.', if: 'bought&!tipped&cash>=5', do: 'tip:5', re: ["(touched) Well, aren't you sweet.", '(delighted) You just made my whole shift.'], end: true },
        { t: "I'm not hungry after all.", if: '!bought', go: 'looking' },
        { t: "That was great. I'm done.", if: 'bought', go: 'bye' },
      ],
      sweet: [
        goods('The pancakes.', 'pancakes', ['(warmly) Stack of three. The butter is the size of your fist. Anything else?']),
        goods('A slice of the cherry pie.', 'pie', ['(softly, proud) You will think about that pie on your deathbed. In a good way. Anything else?']),
        { t: 'On second thought, no.', ask: 'menu', re: ['(teasing) More for me. What else can I get you?'] },
      ],
    },
    parts: {
      hello: { say: ['(warm, busy) Hey, hon. Sit anywhere you like. What can I get you?', '(cheerful, notepad out) Morning. Or whatever it is. What can I get you?', '(bright) Hi! Coffee is on. What would you like?', ['been>2', '(delighted) Look who it is! The usual?'],
        ['hp<40', '(alarmed, motherly) Oh, honey. Sit down before you fall down. What can I get you?'], ['tipped', "(beaming) My favorite tipper! What'll it be?"], ['late', '(softly) Night owl, huh? Kitchen is still open. What would you like?']], ask: 'menu' },
      good: { say: ['(confiding) The pie. The pie is always good. Do not order the fish.', '(thinking) Honestly? The burger. The cook cries when he makes it.', '(low) Everything but the soup of the day. It has been the soup of the day since Tuesday.'], ask: 'menu' },
      hiring: { say: ["(looking at you with real hope) Can you carry three plates and a grudge?"], ask: [
        { t: 'Two plates. And no grudges.', go: 'offer', re: ["(laughing) We'll work up to it."] }, { t: 'I can carry anything.', go: 'offer', re: ['(impressed) Big words. I like it.'] }] },
      offer: { say: ["(brisk) You take the orders, you bring what they asked for, not what you think they asked for. A check at the end, and the tips are yours. Want it?"], ask: [
        { t: 'I want it.', do: 'hire:diner', go: 'hired' }, { t: 'Let me sleep on it.', re: ['(wry) Sleep. I remember sleep. Anything to eat?'], ask: 'menu' }] },
      hired: { say: ['(thrilled) Then you are hired! We are short one right now, as it happens. Start today?'], ask: [
        { t: 'Hand me an apron.', do: 'shift:diner', re: ['(brightly) Tables are filling up. Go say hello, and write it down!'], end: true }, { t: 'Next time.', re: ['(easy) I will hold you to that.'], end: true }] },
      boss: { say: ['(relieved) Oh, thank goodness. We are packed. Can you take some tables?', ['shifts>4', "(fondly) The regulars ask for you by name now. Got time for a shift?"]], ask: [
        { t: 'On it.', do: 'shift:diner', re: ['(calling over a shoulder) You are an angel!', '(grateful) Apron is where you left it.'], end: true },
        { t: "I'm here to eat.", re: ['(mock outrage) Traitor. What can I get you?'], ask: 'menu' }, { t: 'I quit.', go: 'quit' }] },
      tired: { say: ["(kindly) Off your feet. You've earned it. What can I get you?"], ask: 'menu' },
      quit: { say: ['(sadly) Was it the fish?'], ask: [
        { t: "It wasn't the fish. I'm sorry.", do: 'quit:diner', re: ["(a small smile) You'll be back. Everybody comes back for the pie."], end: true }, { t: 'I take it back.', re: ['(laughing) Good. Because I already said yes to a night off.'], end: true }] },
      fired: { say: ['(cold) You held up your own diner. The cook still sets a place for you. I threw it out. What do you want?'], ask: [
        { t: 'Something to eat.', re: ['(tight) Pay first.'], ask: 'menu' }, { t: 'Nothing.', end: true }] },
      looking: bye('(easy) Come back when you are. The pie waits for no one, though.', '(friendly) No trouble, hon.'),
      bye: bye('(warmly) Come back soon, hon.', '(cheerful) Drive safe!', "(kindly) Look after yourself. Somebody should."),
      wanted: { say: ['(barely moving) There are two officers in the corner booth. Turn around. Walk. Do not run.'], ask: [
        { t: 'Thank you.', re: ['(softly) Go on.'], end: true }, { t: 'And the pie?', re: ['(hissing) Go!'], end: true }] },
      thief: { say: ['(voice breaking) You pointed a gun at me. In my own diner.'], ask: [
        { t: 'Here. All of it. I am sorry.', do: 'sorry:300', re: ['(shaky) I do not know what to say to you. Just go. But thank you.'], end: true }, { t: "I'll go.", end: true }] },
      again: { say: ['(guarded) I know you. What is it this time?'], ask: [
        { t: 'I came to make it right.', do: 'sorry:300', re: ['(a breath, thawing) Sit down, then. Everybody gets one. What can I get you?'], ask: 'menu' },
        { t: 'Breakfast. That is all.', re: ['(eyeing you) Hands on the table the whole time. What will it be?'], ask: 'menu' }, { t: 'Nothing. Bye.', end: true }] },
    },
  },

  // ---- The bank: the tellers ---------------------------------------------------------------------------------------------------------------------------------
  bank: {
    name: 'BANK TELLER', role: 'teller',
    open: [['wanted', 'wanted'], ['robbed>1', 'thief'], ['robbed', 'again'], ['account&checks', 'check'], ['account', 'hello'], ['', 'new']],
    short: ["(tactfully) I'm afraid there isn't quite enough for that.", '(gently) That would leave you with less than nothing. We try to avoid that here.'],
    full: ['(polite) There is nothing more to do there, I think.'],
    gone: ['(politely) Have a pleasant day.'],
    asks: {
      menu: [
        { t: "I'd like to pay in my wages.", if: 'checks', do: 'checks', re: ["(pleased) Lovely. That's all in your account. An honest day's work. We don't see enough of those. Anything else?", '(warmly) There. Every cent of it, safe and sound. Anything else?'], ask: 'menu' },
        { t: "I'd like to put some money in.", if: 'cash', ask: 'in', re: ['(politely) Of course. How much would you like to deposit?'] },
        { t: "I'd like to take some money out.", if: 'bank', ask: 'out', re: ['(politely) Certainly. How much would you like?'] },
        { t: 'How much do I have?', do: 'balance', re: ["(discreetly) I'll write it down for you. These walls are marble, and marble carries. Anything else?"], ask: 'menu' },
        { t: "I'd like to talk about a loan.", re: ["(helpful) You'll want the manager for that. The desk over there, behind the glass. Anything else?"], ask: 'menu' },
        { t: 'How thick is that vault door?', go: 'vault' },
        { t: "That's all, thank you.", go: 'bye' },
      ],
      in: [
        { t: 'A hundred dollars.', if: 'cash>=100', do: 'in:100', re: ['(counting quickly) Twenty, forty, sixty, eighty, a hundred. Done. Anything else?'], ask: 'menu' },
        { t: 'Five hundred.', if: 'cash>=500', do: 'in:500', re: ['(brisk, pleasant) Five hundred, in your account. Anything else?'], ask: 'menu' },
        { t: 'A thousand.', if: 'cash>=1000', do: 'in:1000', re: ['(brisk, pleasant) One thousand. Very good. Anything else?'], ask: 'menu' },
        { t: 'Everything I have on me.', do: 'in:0', re: ['(a tiny pause) Everything. Well. That is certainly the safest place for it. Anything else?', '(counting for a long time) Some of these notes are damp. I will not ask. Anything else?'], ask: 'menu' },
        { t: 'Actually, never mind.', re: ['(politely) Not at all. Anything else?'], ask: 'menu' },
      ],
      out: [
        { t: 'A hundred dollars.', if: 'bank>=100', do: 'out:100', re: ['(pleasantly) There you are. Mind how you go. Anything else?'], ask: 'menu' },
        { t: 'Five hundred.', if: 'bank>=500', do: 'out:500', re: ['(pleasantly) Five hundred. In twenties. Anything else?'], ask: 'menu' },
        { t: 'A thousand.', if: 'bank>=1000', do: 'out:1000', re: ['(pleasantly) One thousand. I have put it in an envelope for you. Anything else?'], ask: 'menu' },
        { t: 'All of it.', do: 'out:0', re: ['(a careful pause) All of it. Is something wrong? No, of course. It is your money. Here you are. Anything else?'], ask: 'menu' },
        { t: 'Actually, leave it there.', re: ['(approving) Very wise. Anything else?'], ask: 'menu' },
      ],
    },
    parts: {
      new: { say: ['(polished, kind) Good afternoon. Do you have an account with us?', ['been', '(polished, kind) Good afternoon. Have you thought any more about that account?']], ask: [
        { t: "Not yet. I'd like to open one.", go: 'opening' },
        { t: 'What would I get?', go: 'perks' },
        { t: 'How thick is that vault door?', go: 'vaultnew' },
        { t: "No. I'm just looking around.", re: ["(pleasantly) By all means. The ceiling is very fine. Please don't touch the pens."], end: true }] },
      perks: { say: ['(proudly) Somewhere safe for your wages, a card for every cash machine in the city, and nobody can take it off you in the street. And a pen. The pen is on a chain.'], ask: [
        { t: 'You had me at the pen.', go: 'opening' }, { t: "I'll think about it.", re: ['(graciously) Take a leaflet.'], end: true }] },
      opening: { say: ['(brightly) Wonderful. I only need your name, and something to start with. Fifty dollars will do nicely.'], ask: [
        { t: "Here's fifty.", do: 'open:50', go: 'opened' }, { t: "I'll come back with it.", re: ['(kindly) We are here until five. We are always here until five.'], end: true }] },
      opened: { say: ["(handing over a card) And there is your card. It works in any cash machine in the city. Please don't write the number on it. Everybody writes the number on it. Now, is there anything else?"], ask: 'menu' },
      hello: { say: ['(polished, warm) Good afternoon. How can I help you today?', '(pleasantly) Welcome back. What can I do for you?', '(courteous) Hello again. What would you like to do?', ['bank>50000', "(noticeably warmer) Ah, good afternoon! Always a pleasure. Can I get you a coffee? We don't have coffee. What can I do for you?"],
        ['hp<40', '(composed, concerned) Good afternoon. You are bleeding on the marble. How can I help?'], ['debt', '(politely) Good afternoon. The manager sends their regards. They always do, to people who owe us money. How can I help?']], ask: 'menu' },
      check: { say: ['(noticing) Good afternoon. Is that a pay check? Let us put that somewhere safe.', '(pleased) Ah, payday. How can I help?'], ask: 'menu' },
      vault: { say: ['(after a very small pause) Thick.', '(smile fading a little) Eleven inches. Of steel. Why do you ask?', '(coolly) Thicker than whatever you are thinking.'], ask: [
        { t: 'No reason.', re: ['(watching you) I see. Anything else?'], ask: 'menu' }, { t: 'My money is in there. I like to know.', re: ['(relaxing) Of course. It is very safe. Anything else?'], ask: 'menu' }] },
      vaultnew: { say: ['(after a very small pause) Eleven inches. Of steel. Do people often ask you to leave places?'], ask: [
        { t: 'Now and then.', re: ['(coolly) Good afternoon.'], end: true }, { t: "Only asking. I'd like an account.", re: ['(relieved) Oh, thank goodness.'], go: 'opening' }] },
      bye: bye('(polished) Thank you. Have a pleasant day.', '(warmly) Goodbye. Mind the revolving silence on your way out.', '(courteous) Always a pleasure.', ['bank>50000', '(very warmly) Goodbye! Do come again. Do. Any time.']),
      wanted: { say: ["(very quietly, lips not moving) There is a button under this desk, and I have already pressed it. If I were you, I'd run."], ask: [
        { t: "I'd better take that advice.", re: ['(quietly) Quickly, please.'], end: true }] },
      thief: { say: ['(white, steady) You are standing exactly where you stood with the gun.'], ask: [
        { t: "I'll use the other window.", re: ['(steady) Get out.'], end: true }, { t: 'I came to give it back.', do: 'sorry:5000', re: ['(utterly lost) I do not have a form for this. There is no form for this. Thank you. Please go.'], end: true }] },
      again: { say: ['(cool, steady) I know your face. Everybody who works here knows your face. There is a picture of it by the kettle.'], ask: [
        { t: "I'd like to make amends.", do: 'sorry:5000', re: ['(a long look, then) Well. That is a start. We will take the picture down. How can I help?'], ask: 'menu' },
        { t: "I'm only here for my money.", if: 'account', re: ['(icily) Then we will both be glad when you have it.'], ask: 'menu' },
        { t: 'Wrong bank. Sorry.', re: ['(cool) Yes. It is.'], end: true }] },
    },
  },

  // ---- The bank: the manager, at the desk --------------------------------------------------------------------------------------------------------------------
  manager: {
    name: 'BANK MANAGER', role: 'manager',
    open: [['wanted', 'wanted'], ['robbed', 'thief'], ['!account', 'stranger'], ['debt', 'debtor'], ['', 'hello']],
    short: ['(smoothly) That is not quite the amount we discussed.'],
    full: ['(smoothly) One thing at a time.'],
    gone: ['(without looking up) Close the gate, would you?'],
    asks: {
      menu: [
        { t: "I'd like a loan.", if: '!debt', go: 'loan' },
        { t: "I'd like to pay off my loan.", if: 'debt', do: 'repay:0', re: ['(genuinely pleased) All of it? Oh, I do like you. That is us square. Anything else?'], ask: 'menu' },
        { t: "I'll pay back a thousand.", if: 'debt>1000', do: 'repay:1000', re: ['(nodding) A thousand off. Slow and steady. Anything else?'], ask: 'menu' },
        { t: 'Do you have any work for me?', go: 'work' },
        { t: 'Nice office.', go: 'office' },
        { t: "That's all.", go: 'bye' },
      ],
    },
    parts: {
      hello: { say: ['(smooth, not getting up) Do sit down. I am the manager. What can I do for you?', '(smooth) Ah. A customer. Sit, sit. What is on your mind?', ['bank>50000', '(standing up at once) What an honor. Please, sit. The good chair. What can I do for you?']], ask: 'menu' },
      stranger: { say: ['(smooth, already bored) You would need an account with us before we can talk. My colleagues at the counter will be delighted.'], end: true },
      debtor: { say: ['(silky) There you are. I was just thinking about you. And about what you owe us.', '(silky) Good to see you. Good for both of us. Have you brought something?'], ask: 'menu' },
      loan: { say: ['(leaning back) And how much did you have in mind?'], ask: [
        { t: 'A thousand dollars.', do: 'loan:1000', go: 'terms' }, { t: 'Five thousand.', do: 'loan:5000', go: 'terms' }, { t: 'Twenty thousand.', if: 'shifts>2', do: 'loan:20000', go: 'terms' },
        { t: 'Twenty thousand.', if: 'shifts<3', re: ['(a small laugh) For somebody with a steady job, perhaps. Work a few shifts first. Let me see some pay checks.'], ask: 'menu' }, { t: 'I changed my mind.', re: ['(smoothly) The wisest words ever spoken at this desk.'], ask: 'menu' }] },
      terms: { say: ['(signing with a flourish) Ten percent on top, whenever you can. I will not come looking for you. I am very busy. But I have people. Anything else?'], ask: 'menu' },
      work: { say: ['(amused) We have two tellers, a guard and a plant. But the store is short of people. So is the diner. And the offices want a courier. Bring us the checks.'], ask: 'menu' },
      office: { say: ['(dry) It is a desk with a fence. But thank you.', '(faintly pleased) The lamp is brass. The plant is not real. Nobody has ever noticed.'], ask: 'menu' },
      bye: bye('(smooth) Always a pleasure to talk about money.', '(already reading) Mind the gate.'),
      wanted: { say: ['(perfectly calm) I would love to talk. I am told the police would too.'], end: true },
      thief: { say: ['(perfectly calm) I never forget a face. Or a gun. We are closed. To you. For ever.'], end: true },
    },
  },

  // ---- The jeweller's ---------------------------------------------------------------------------------------------------------------------------------------
  jeweller: {
    name: 'JEWELLER', role: 'jeweller',
    open: [['wanted', 'wanted'], ['robbed>1', 'thief'], ['robbed', 'again'], ['', 'hello']],
    short: ['(delicately) Perhaps something a little more modest.', '(softly) I am afraid that one is asking for more.'],
    full: ['(gently) You are already wearing something finer. I would not insult you.'],
    gone: ['(softly) Another time, then.'],
    asks: {
      menu: [
        goods('The steel watch.', 'steel', ['(warmly) A quiet choice. It will outlive us both. Shall we look at anything else?']),
        goods('The gold watch.', 'gold', ['(reverent) Forty-one jewels, and every one of them set by hand. It suits you. Anything else?']),
        goods('The gold ring.', 'band', ['(softly) Simple. The hardest thing to make. Anything else?']),
        goods('The diamond ring.', 'diamond', ['(almost a whisper) Oh, very good. Hold it to the light. There. Anything else?']),
        { t: 'Can I sell you something?', go: 'sell' },
        { t: 'How safe are these cases?', go: 'cases' },
        { t: "It's all beautiful. Another day.", if: '!bought', go: 'looking' },
        { t: "That's all. Thank you.", if: 'bought', go: 'bye' },
      ],
    },
    parts: {
      hello: { say: ['(soft, refined) Welcome. Take all the time you like. Is it for somebody special?', ['been', '(soft, pleased) Ah, welcome back. What may I show you?'], ['watch', '(noticing at once) You wear it well. What may I show you today?'], ['hp<40', '(faintly horrified) Good heavens. Do not touch the glass. What may I show you?']], ask: [
        { t: 'For me.', re: ['(approving) The best customers always say that. What catches your eye?'], ask: 'menu' }, { t: 'What do you have?', re: ['(warmly) Watches and rings. Every one of them made by a person, not a machine. What catches your eye?'], ask: 'menu' },
        { t: 'Just looking.', go: 'looking' }] },
      sell: { say: ['(very politely) We only buy from people with receipts. You would be surprised how many people that is not.'], ask: 'menu' },
      cases: { say: ['(the smile staying exactly where it is) Safe enough. Why does everybody ask me that?', '(coolly) The glass is only glass. The police, however, are around the corner.'], ask: 'menu' },
      looking: bye('(softly) Of course. Beauty is free. Only owning it costs.', '(graciously) Please. That is what it is for.'),
      bye: bye('(warmly) Wear it often. They do not like drawers.', '(graciously) It has been a pleasure.'),
      wanted: { say: ['(stepping back) The gate comes down in ten seconds. You will want to be on the other side of it.'], end: true },
      thief: { say: ['(trembling with anger) Forty years I have made those. Forty years. And you used your elbow.'], ask: [
        { t: 'I want to pay for it.', do: 'sorry:8000', re: ['(silent, then) It does not mend the glass. But it mends something. Now leave me be.'], end: true }, { t: "I'll go.", end: true }] },
      again: { say: ['(quietly) I had new glass put in. Thicker. I thought of you while they fitted it.'], ask: [
        { t: 'Let me pay for what I took.', do: 'sorry:8000', re: ['(a long breath) Very well. Then we begin again. What may I show you?'], ask: 'menu' }, { t: "I'm sorry. I'll go.", re: ['(quietly) Yes.'], end: true }] },
    },
  },

  // ---- The boxing gym: the coach ------------------------------------------------------------------------------------------------------------------------------
  gym: {
    name: 'COACH', role: 'coach',
    open: [['wanted', 'wanted'], ['', 'hello']],
    short: ['(gruff) Muscles are free. I am not. Come back with the money.'],
    full: ['(gruff, proud) I have nothing left to teach you. That hurts to say.'],
    gone: ['(shouting) And stay loose!'],
    asks: {
      menu: [
        { t: 'Teach me something.', if: 'strength<10', do: 'lesson:200', re: ['(barking) Chin down. Chin down! There. Now you are only half as easy to hit. Again?', '(barking) From the hip, not the shoulder! Better. My grandmother would have felt that one. Again?', '(growling, pleased) Left. Left. Right. Do not admire it, hit it! Good. Again?'], ask: 'menu' },
        { t: 'Teach me something.', if: 'strength>9', re: ['(quietly proud) There is nothing left. You could teach me. Do not tell anybody I said that.'], ask: 'menu' },
        { t: 'Any advice?', go: 'advice' },
        { t: 'What is it like, being a champion?', go: 'champ' },
        { t: 'Back to the bag, then.', go: 'bye' },
      ],
    },
    parts: {
      hello: { say: ['(hoarse, loud) Hey! You here to train, or to talk?', '(hoarse) Look what the cat dragged in. What do you want?', ['strength>7', '(hoarse, respectful) There is the one they are all scared of. What do you need?'], ['hp<40', '(hoarse, impressed) What does the other guy look like?']], ask: 'menu' },
      advice: { say: ['(growling) Keep moving. Standing still is how you end up on a poster.', '(low) Kick when they come close. Nobody ever expects the kick.', '(growling) The heavy bag for the hands. The speed bag for the eyes. The weights for the mirror.', '(gruff) Eat something. You cannot fight on coffee. I tried. For eleven years.'], ask: 'menu' },
      champ: { say: ['(a long pause, quieter) Loud. And then very quiet. Hit the bag, kid.', '(laughing hoarsely) Expensive.'], ask: 'menu' },
      bye: bye('(barking) Hands up!', '(gruff) That is what I like to hear.', '(shouting) Three more rounds!'),
      wanted: { say: ['(low) There is a back door. I never told you that. Because there is not one. Run.'], end: true },
    },
  },

  // ---- The offices: the front desk, and the courier's job -------------------------------------------------------------------------------------------------------
  office: {
    name: 'OFFICE MANAGER', role: 'office',
    open: [['wanted', 'wanted'], ['robbed', 'thief'], ['fired', 'fired'], ['here&shift', 'boss'], ['here', 'tired'], ['', 'hello']],
    short: ['(crisp) That does not add up.'],
    full: ['(crisp) One delivery at a time.'],
    gone: ['(crisp) Hello? Rude.'],
    asks: {
      menu: [
        { t: "I heard you need a courier.", if: '!here', go: 'hiring' },
        { t: 'What do you actually do here?', go: 'what' },
        { t: 'Can I look around?', go: 'look' },
        { t: 'Wrong floor. Sorry.', go: 'bye' },
      ],
    },
    parts: {
      hello: { say: ['(crisp, not looking up) Deliveries on the left, complaints on the right. Which are you?', '(crisp) Yes? Do you have an appointment?', ['been', '(crisp) You again. Appointment?']], ask: 'menu' },
      what: { say: ['(after a pause) I have been here nine years. I will tell you when I find out.', '(crisp) We move things from one list to another list. It is very important.'], ask: 'menu' },
      look: { say: ['(flat) It is an office. There is a printer. It is broken. That was the tour.'], ask: 'menu' },
      hiring: { say: ['(looking up for the first time) You take a package where it says on the label. You do not open it. You do not shake it. You do not ask me why one of them is warm. Interested?'], ask: [
        { t: 'Very.', do: 'hire:courier', go: 'hired' }, { t: 'Why is one of them warm?', re: ['(sighing) It is lunch. It is somebody\'s lunch. Are you interested or not?'], ask: [
          { t: "I'm in.", do: 'hire:courier', go: 'hired' }, { t: 'Not today.', end: true }] }, { t: 'No, thanks.', re: ['(back to the screen) Suit yourself.'], end: true }] },
      hired: { say: ['(brisk, relieved) Good. Three packages, three addresses, one check. The clock is running as soon as you say so.'], ask: [
        { t: 'Say so.', do: 'shift:courier', re: ['(brisk) Go. The first address is on your phone.'], end: true }, { t: 'Later.', re: ['(brisk) They will be here.'], end: true }] },
      boss: { say: ['(brisk) There you are. Three to go out. Ready?', ['shifts>4', '(almost smiling) Not one lost package. It is making the others look bad. Ready?']], ask: [
        { t: 'Ready.', do: 'shift:courier', re: ['(brisk) The addresses are on your phone. Do not shake them.'], end: true }, { t: 'Not right now.', re: ['(brisk) Then why are you standing there?'], end: true },
        { t: 'I quit.', do: 'quit:courier', re: ['(typing) Noted. Good luck. You will need a new one of these jobs. They are all this job.'], end: true }] },
      tired: { say: ['(crisp) Nothing to send out yet. Come back in a while.'], end: true },
      fired: { say: ['(crisp) You cracked our safe. I would call that a conflict of interest. Goodbye.'], end: true },
      thief: { say: ['(crisp, cold) Security has your picture. It is a good picture. You are holding our safe.'], end: true },
      bye: bye('(crisp) Evidently.', '(crisp) The lift is behind you.'),
      wanted: { say: ['(crisp, whispering) I am going to look at this screen for one minute, and when I look up, you will not be here.'], end: true },
    },
  },

  // ---- Anybody in the street ------------------------------------------------------------------------------------------------------------------------------------
  street: {
    name: '', role: 'street',
    open: [['wanted', 'scared'], ['mood>2', 'tough'], ['mood>1', 'nervous'], ['mood', 'busy'], ['', 'hello']],
    short: ['(gently) You need that more than I do.'],
    full: ['(confused) Okay.'],
    gone: ['(puzzled) Okay. Bye?'],
    asks: {
      menu: [
        { t: 'Can you tell me the way?', ask: 'ways', re: ['(helpful) Sure. Where do you want to go?', '(friendly) I can try. Where to?'] },
        { t: 'I like your jacket.', go: 'nice' },
        { t: 'Heard any news?', go: 'news' },
        { t: 'Could you spare some change?', if: 'cash<100', go: 'change' },
        { t: "You're in my way.", go: 'rude' },
        { t: 'Never mind. Have a good one.', go: 'bye' },
      ],
      ways: [
        { t: 'The bank.', do: 'way:bank', go: 'there' }, { t: 'The store.', do: 'way:shop', go: 'there' }, { t: 'The diner.', do: 'way:diner', go: 'there' }, { t: 'The boxing gym.', do: 'way:gym', go: 'there' },
        { t: "The jeweller's.", do: 'way:jeweller', go: 'there' }, { t: 'The offices.', do: 'way:office', go: 'there' }, { t: 'The liquor store.', do: 'way:liquor', go: 'there' },
      ],
    },
    parts: {
      hello: { say: ['(friendly) Hi! Are you lost?', '(open, curious) Hey. Do I know you?', '(cheerful) Morning! Nice day for it.', '(friendly) Hi there. Everything okay?', ['watch>1', '(impressed) Wow. That is a watch. Hi.'], ['hp<40', '(alarmed) Oh my God, are you all right? Should I call somebody?'], ['late', '(friendly) Hey. Late to be out, isn\'t it?']], ask: 'menu' },
      busy: { say: ['(in a hurry) Yeah? What is it?', '(distracted) Sorry, I am late. What?', '(checking the time) Make it quick.'], ask: 'menu' },
      nervous: { say: ['(on edge) Can I help you?', '(nervous) Please, I do not want any trouble.', '(clutching a bag) What? What do you want?'], ask: 'menu' },
      tough: { say: ['(looking for trouble) What are you looking at?', '(cold) You got a problem?', '(slow, mocking) Can I help you with something, sweetheart?'], ask: [
        { t: 'Nothing. Easy.', re: ['(sneering) That is what I thought.'], end: true }, { t: 'Just asking the way.', re: ['(a grunt) Do I look like a map? Fine. Where?'], ask: 'ways' },
        { t: 'Not much, from here.', re: ['(quiet, dangerous) Oh, you are going to wish you had not said that.'], do: 'fight', end: true }] },
      there: { say: ["(pointing) That way. You can't miss it. People do, but you can't.", '(thinking, pointing) Down there, then keep going until you are sure you have gone too far. It is just after that.', '(helpful) Easy. I will put it on your phone. There.', '(pointing) That way. If you get to the water, you have gone wrong. Or on holiday.'], end: true },
      nice: { say: ['(delighted) Thank you! It was a gift. From me.', '(suspicious, then flattered) Thanks. What do you want?', '(laughing) This? I have had it since school.', '(touched) You know what, I needed that today.'], ask: 'menu' },
      news: { say: ['(excited) Somebody jumped off the bridge in a car. And drove away!', '(lowering the voice) They say the bank has moved everything into the one vault. Seems silly to me.', '(gossiping) My neighbor works at the diner. She says never, ever order the fish.', '(shrugging) It is hot, the traffic is terrible, and everybody is running for mayor.', '(worried) There are more police about than there used to be. I do not know if that is good or bad.', '(brightly) The store is looking for people, if you need work. They pay by check, like it is the old days.'], ask: 'menu' },
      change: { say: ['(kindly) Here. Get yourself something to eat.', '(gently) I have been there. Take it.'], do: 'gift:5', end: true },
      rude: { say: ['(offended) Excuse me?', '(deeply unimpressed) Wow. Okay.', '(hurt) What did I ever do to you?'], ask: [
        { t: 'Sorry. Long day.', re: ['(softening) Yeah. Me too.', '(a sigh) It is all right. We all have them.'], end: true }, { t: 'You heard me.', re: ['(walking off) Have a terrible life.', '(shaking their head) This city, I swear.'], end: true },
        { t: 'Do something about it.', re: ['(squaring up) All right. You asked for it.', "(scared, backing off) You're crazy!"], do: 'fight', end: true }] },
      scared: { say: ["(terrified) Don't hurt me! Please!", '(shouting) Help! Somebody! Over here!', '(backing away) You are the one they are looking for!'], do: 'flee', end: true },
      bye: bye('(friendly) You too!', '(cheerful) Take care.', '(easy) See you around.', '(amused) Okay. Weird, but okay.'),
    },
  },
};

// ---- Work: what the customers say on a shift ---------------------------------------------------------------------------------------------------------------------
// At the till in the shop: what they put down, and what you answer. right: the answer that keeps the customer (and your boss) happy.
export const CUSTOMERS = [
  { say: '(friendly) Just these, please.', asks: [{ t: 'That is eleven dollars, please.', right: 1, re: '(pleased) There you go. Keep the change!' }, { t: 'Are you sure you need the ice cream?', re: '(hurt) I was. I am not now.' }] },
  { say: '(sheepish, young voice) Uh, six beers, please. I am definitely twenty-one.', asks: [{ t: 'Can I see some ID?', right: 1, re: '(deflated) I left it in my other life. Never mind.' }, { t: 'Sure. Here you go.', re: '(amazed, whispering) It worked!' }] },
  { say: '(cross) This milk was bad. I want my money back.', asks: [{ t: 'Of course. I am so sorry about that.', right: 1, re: '(surprised) Oh. Well. Thank you. I was ready for a fight.' }, { t: 'It was fine when it left.', re: '(furious) I am never coming back here!' }] },
  { say: '(vague) Do you have the thing? For the sink? The little round thing?', asks: [{ t: 'A plug. Aisle two, at the bottom.', right: 1, re: '(overjoyed) A plug! That is the word! You are a genius.' }, { t: 'The what?', re: '(sadly) Never mind. I will use a sock.' }] },
  { say: '(hushed, urgent) Is somebody following me? Do not look.', asks: [{ t: 'Nobody. You are safe. That is four dollars.', right: 1, re: '(relieved) Good. Good. It must have been my own reflection. Again.' }, { t: 'Yes. The person behind you.', re: '(a small scream) I knew it!' }] },
  { say: '(bright) Do you take coupons? I have forty.', asks: [{ t: 'Let us go through them together.', right: 1, re: '(delighted) I like you! The last one cried.' }, { t: 'No.', re: '(icy) I will be writing to somebody.' }] },
  { say: '(tired) Long shift. Coffee. Whatever is left.', asks: [{ t: 'It is on the house. Fresh pot.', right: 1, re: '(moved) You have no idea what that means to me.' }, { t: 'That will be nine dollars.', re: '(bitterly) Of course it will.' }] },
  { say: '(chatty) And then she says to me, she says, that is not your dog. And I said...', asks: [{ t: 'No! And then what?', right: 1, re: '(thrilled) And then it was not my dog! Oh, you are easy to talk to.' }, { t: 'There is a line behind you.', re: '(offended) There is nobody behind me.' }] },
];

// In the diner: what each table orders. want: the dish to bring them.
export const ORDERS = [
  { say: '(hungry) The burger and fries. And do not be shy with the fries.', want: 'burger', good: '(blissful) Oh, that is exactly right.', bad: '(puzzled) That is not what I ordered. That is not even close.' },
  { say: '(sweetly) The pancakes for me, please. With a lot of syrup.', want: 'pancakes', good: '(delighted) Look at the size of that butter!', bad: '(politely) I think this belongs to somebody else.' },
  { say: '(sleepy) Eggs. Hash browns. Coffee. In that order. No, coffee first.', want: 'eggs', good: '(grateful) You saved a life today.', bad: '(sleepily) This is not eggs. I am tired, not blind.' },
  { say: '(guilty) Just the pie. It is not breakfast if nobody sees.', want: 'pie', good: '(whispering) Nobody saw. Thank you.', bad: '(sadly) I only wanted the pie.' },
  { say: '(brisk) Just a coffee. Black. I have a meeting.', want: 'refill', good: '(brisk) Fast. I like fast.', bad: '(brisk) No. Coffee. It is one word.' },
  { say: '(undecided) What is she having? No. The fish? No. The pancakes. Final answer.', want: 'pancakes', good: '(relieved) I made the right choice.', bad: '(deflated) I should have had the fish.' },
];

// At the doors, for the courier: what whoever opens says.
export const DOORSTEPS = ['(delighted) It is here! I have been waiting for this for six weeks!', '(muffled, through a door) Leave it on the step! And you never saw me!', '(suspicious) I did not order anything. Did I? Oh. I did.', '(cheerful) Thank you! Is it warm? It is warm. Good.', '(flat) It has been shaken.', '(hushed) Were you followed?'];

// Your boss at the end of a shift, with the check: well done, or not.
export const PAYDAY = {
  shop: { good: ["(warmly) Not bad at all. Here's your check. Take it to the bank before you spend it.", '(delighted) The shelves have never looked like that. Here is your check.'], poor: ["(kindly) Well. It is a start. Here's your check. We will work on the talking."] },
  diner: { good: ['(beaming) They loved you. Here is your check, and the tips are all yours.', '(impressed) Not one plate dropped. Here is your check.'], poor: ['(gently) Next time, write it down, hon. Here is your check.'] },
  courier: { good: ['(crisp, nearly warm) On time, and nobody died. Your check.', '(crisp) Efficient. I am unsettled. Your check.'], poor: ['(crisp) Late. But here. Your check. It is a smaller check.'] },
};

// ---- What people shout, and what they say as you go by ---------------------------------------------------------------------------------------------------------------
export const SHOUTS = {
  bumped: ['(annoyed) Hey! Watch it!', '(startled) Whoa! Excuse you!', '(sarcastic) No, please. After you.', '(irritated) I am walking here!'],
  gun: ["(screaming) They've got a gun!", '(terrified) Oh my God! Run!', '(panicking) Get down! Get down!', '(begging) Please, please do not shoot!'],
  nearly: ['(furious) Are you blind?', '(shaken, shouting) This is a sidewalk!', '(yelling) Learn to drive!'],
  crime: ['(shouting) Somebody call the police!', '(appalled) I saw that! I saw what you did!', '(shouting) Stop! Thief!'],
  fight: ['(aggressive) You want some?', '(shouting) Come on, then!', '(growling) Big mistake!'],
  down: ['(in pain, weak) Somebody help me.', '(groaning) My leg. My leg!', '(weak) Why?'],
  hello: ['(friendly) Morning.', '(cheerful) Hey there.', '(easy) How are you doing?', '(warm) Nice day.'],
};

// ---- Reading it (both the generator and the web version use these) --------------------------------------------------------------------------------------------------------
// '(how) What is said.' -> { how, text }
export function line(l) { const s = Array.isArray(l) ? l[1] : l, m = /^\(([^)]*)\)\s*(.*)$/s.exec(s); return { when: Array.isArray(l) ? l[0] : '', how: m ? m[1] : '', text: m ? m[2] : s }; }

// 'cash>=50&!debt' -> [{ fact, op, n }]
export function when(s) {
  if (!s) return [];
  return s.split('&').map(p => {
    const m = /^(!?)([a-z]+)(?:(>=|<=|>|<|=)(\d+))?$/.exec(p.trim());
    if (!m || !FACTS.includes(m[2]) || (m[1] && m[3])) throw new Error('not a condition: ' + s);
    return m[3] ? { fact: m[2], op: m[3], n: +m[4] } : m[1] ? { fact: m[2], op: '<', n: 1 } : { fact: m[2], op: '>=', n: 1 };
  });
}
export function holds(s, facts) {
  return when(s).every(c => { const v = facts[c.fact] || 0; return c.op === '>=' ? v >= c.n : c.op === '<=' ? v <= c.n : c.op === '>' ? v > c.n : c.op === '<' ? v < c.n : v === c.n; });
}

// Every line anyone says here, for the recorder: { role, text, how }. role 'you' is the player (recorded as the man and as the woman), the others are
// <role>_m and <role>_f; a line of the street's is said by each of the voices there are for it.
export function spokenHere() {
  const out = [], add = (role, l) => { const x = line(l); if (x.text) out.push({ role, text: x.text, how: x.how }); };
  const you = c => add('you', c.you || c.t);
  for (const T of Object.values(TALKS)) {
    const asked = (list, seen) => { for (const c of list) { you(c); for (const l of c.re || []) add(T.role, l); if (Array.isArray(c.ask)) asked(c.ask, seen); } };
    for (const k of ['short', 'full', 'gone']) for (const l of T[k]) add(T.role, l);
    for (const list of Object.values(T.asks)) asked(list);
    for (const p of Object.values(T.parts)) { for (const l of p.say) add(T.role, l); if (Array.isArray(p.ask)) asked(p.ask); }
  }
  for (const c of CUSTOMERS) { add('street', c.say); for (const a of c.asks) { add('you', a.t); add('street', a.re); } }
  for (const o of ORDERS) { add('street', o.say); add('street', o.good); add('street', o.bad); }
  for (const l of DOORSTEPS) add('street', l);
  for (const [j, p] of Object.entries(PAYDAY)) for (const l of [...p.good, ...p.poor]) add(TALKS[JOBS[j].place].role, l);
  for (const l of Object.values(SHOUTS)) for (const t of l) add('street', t);
  const seen = new Set();
  return out.filter(x => { const k = x.role + '|' + x.text; if (seen.has(k)) return false; seen.add(k); return true; });
}
