// Every line anyone says, with who says it and how: writes lines.json from the script and acting.json.  node tools/voices/lines.mjs
import { spoken } from '../../src/script.js';
import * as SC from '../../src/script.js';
import fs from 'fs'; import crypto from 'crypto';
const here=new URL('.',import.meta.url), A=JSON.parse(fs.readFileSync(new URL('acting.json',here)));
const B={steal:'taking a car in a hurry, dry and cheeky',sweet:'pleased, admiring the car, relaxed',crash:'just crashed the car, dry, wincing',hurt:'just been shot, in pain, breathless, urgent',wanted:'driving fast, police behind, cool under pressure',worse:'speaking up over sirens, worried but still joking',heli:'shouting up over a helicopter, wry',clear:'out of breath, relieved, letting the tension go',arrest:'hands up, giving in, sarcastic',ko:'badly hurt, fading, weak',rob:'holding up a shop, calm, firm, almost polite',robbed:'leaving with the money, light and cocky',air:'car in mid air, thrilled, shouting',fall:'falling, panicking, shouting',won:'standing over a beaten man, breathing hard, unimpressed',buy:'at a shop counter, friendly, teasing',reload:'in a gunfight, short and tense',hostage:'holding someone at gunpoint, low and controlled',swim:'just fell in cold water, gasping, teeth chattering',idle:'alone, quiet, thinking out loud'};
const P={stop:'traffic stop, bored and firm',ticket:'handing over a ticket, tired and polite',chase:'shouting over a loudspeaker in a car chase',foot:'shouting with gun drawn, very urgent',lost:'into the radio, frustrated, out of breath',arrest:'handcuffing someone, firm, out of breath',hostage:'shouting, trying to keep everyone calm'};
const how=new Map(Object.entries(A)); const say=t=>t;
for(const [k,l] of Object.entries(SC.BARKS)) for(const b of l){ const t=b.t||b; if(!how.has('you|'+t)) how.set('you|'+t,B[k]); }
for(const [k,l] of Object.entries(SC.POLICE)) for(const t of l){ how.set('cop1|'+t,P[k]); how.set('cop2|'+t,P[k]); }
for(const l of Object.values(SC.NEWS)) for(const x of l) if(!how.has('news|'+x[1])) how.set('news|'+x[1],'local radio newsreader, deadpan, a hint of a smile');
const out=[],miss=[]; const id=(w,t)=>w+'_'+crypto.createHash('sha1').update(w+'|'+t).digest('hex').slice(0,8);
for(const l of spoken()){ const h=how.get(l.who+'|'+l.text)||how.get((l.who==='nico'?'caller':l.who)+'|'+l.text); if(!h) miss.push(l.who+'|'+l.text);
  for(const v of l.who==='you'?['you_m','you_f']:[l.who]) out.push({id:id(v,l.text),voice:v,say:l.text,how:h||'',ph:l.ph,tries:1}); }
// the story's opening first, then the rest of the story, then what is said in play
const first=new Set(Object.values(SC.CINES).flatMap(c=>c.lines.map(x=>x[1]))); out.sort((a,b)=>(first.has(b.say)?1:0)-(first.has(a.say)?1:0));
fs.writeFileSync(new URL('lines.json',here),JSON.stringify(out,null,0).replace(/\},\{/g,'},\n{')); console.log(out.length,'lines',out.reduce((n,l)=>n+l.say.length,0),'letters; missing directions',miss.length,miss.slice(0,12)); console.log(out.slice(0,4));
