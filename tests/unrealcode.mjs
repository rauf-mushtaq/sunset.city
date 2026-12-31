// The Unreal plugin's C++, checked here without Unreal (there is no Unreal Engine or Windows on the build server):
//   1. No local, parameter or loop variable in a member function has the name of a member of its class. Unreal builds with that as an error
//      ("declaration hides class member"), and it is the mistake most likely to slip into code that is never compiled here. (A text check, not
//      a compiler: it reads the headers for each class's fields and the .cpp files for declarations in its member functions.)
//      And none hides another local that is still in reach round it (an error there as well).
//   2. The car radio's music (SunsetCityRadio.cpp is plain C++ on the audio thread) compiles against stand-in Unreal headers (unreal/Tests/cpp/stub)
//      with warnings as errors, and its three stations play: never silent for long, never past full scale, no NaN, quiet when off.
//      Skipped (and said so) when there is no C++ compiler.
//   3. Each .cpp includes the header of every Unreal class it uses whole (Unreal compiles a changed file on its own, so a forward declaration is not
//      enough there). A text check, for the classes the plugin uses.
//   4. The PS5 / PS4 controller reader (SunsetCityPadHid.cpp, plain C++ apart from its Windows calls): the controller's reports, laid out the way the
//      controller sends them, are read back right, and its vibration reports are made right (unreal/Tests/cpp/pad_test.cpp, with g++ or clang++).
//      With MinGW (x86_64-w64-mingw32-g++) there too, its Windows part is also compiled and linked against Windows' own headers and libraries
//      (hid, setupapi), and the Unreal side (SunsetCityPad.cpp, SunsetCityGameModule.cpp) compiled against stand-ins for the few Unreal headers
//      it uses (unreal/Tests/cpp/stub); skipped, and said so, without it.
//   5. The moves made from videos (SunsetCityMoves.h, plain C++): a made-up skeleton posed by them whatever its bones' own axes, and every move in
//      the plugin's Moves folder read and posed; the weapons' parts (SunsetCityGunParts.h) and the left hand's way through each reload
//      (unreal/Tests/cpp/moves_test.cpp).
//   6. The weapons' models and skins (SunsetCityGunMesh.h) compiled and checked (unreal/Tests/cpp/guns_test.cpp).
//   7. What a building is from its parts' names (SunsetCityPlaces.h) compiled and checked (unreal/Tests/cpp/places_test.cpp).
//   8. Telling one person's look from another's, and a few words for it (SunsetCityLookText.h) compiled and checked (unreal/Tests/cpp/look_test.cpp).
//   9. Holding a steady frame rate (SunsetCitySteady.h) compiled and checked (unreal/Tests/cpp/steady_test.cpp).
//  10. Walking through a door with no teleport and no fade (SunsetCityDoorPath.h) compiled and checked (unreal/Tests/cpp/doors_test.cpp).
//  11. The conversations (SunsetCityTalkLogic.h and the table made of src/talk.js) and what an honest life is made of (SunsetCityLife.h: the bank account,
//      pay checks, a loan, wages, how places remember you) compiled and checked (unreal/Tests/cpp/talk_test.cpp and life_test.cpp).
//  12. What a face does (SunsetCityFaceLogic.h: the mouth on what is said, the eyes on who is looked at) compiled and checked (unreal/Tests/cpp/face_test.cpp).
//  13. What being hurt does to someone and what they do about it (SunsetCityHurtLogic.h: a flinch, a fall, limp; hit back, run, cower; block, dodge) compiled
//      and checked (unreal/Tests/cpp/hurt_test.cpp).
//  14. Jumping, falling and landing (SunsetCityJumpLogic.h: which recording, from where in it, how it ends) compiled and checked (unreal/Tests/cpp/jump_test.cpp).
//  15. The game's own people (SunsetCityCast.h: who they are, what each can be, what they wear) compiled and checked against the workshop's list of them
//      (unreal/Tests/cpp/cast_test.cpp).
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { spawn, spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const src = path.join(ROOT, 'unreal/Plugins/SunsetCityGame/Source/SunsetCityGame');
let failed = 0;
const check = (name, ok, info = '') => { if (!ok) failed++; console.log((ok ? '  ok   ' : '  FAIL ') + name + (info && !ok ? '  -> ' + info : '')); };

function shadows() {
  const read = f => fs.readFileSync(f, 'utf8');
  const files = [];
  for (const d of ['Public', 'Private']) for (const f of fs.readdirSync(path.join(src, d))) files.push(path.join(src, d, f));
  // members of each class/struct (fields only): name -> set
  const members = {};
  const strip = s => s.replace(/\/\/.*$/gm, '').replace(/\/\*[\s\S]*?\*\//g, '').replace(/"(?:\\.|[^"\\])*"/g, '""');
  for (const f of files.filter(f => f.endsWith('.h'))) {
    const s = strip(read(f));
    const re = /\b(class|struct)\s+(?:\w+_API\s+)?(\w+)[^;{]*\{/g; let m;
    while ((m = re.exec(s))) {
      let depth = 1, i = re.lastIndex; const start = i;
      while (i < s.length && depth) { if (s[i] === '{') depth++; else if (s[i] === '}') depth--; i++; }
      const body = s.slice(start, i - 1);
      // only depth-0 statements of the body
      let d = 0, flat = '';
      for (const ch of body) { if (ch === '{') d++; if (d === 0) flat += ch; if (ch === '}') d--; }
      const names = members[m[2]] || (members[m[2]] = new Set());
      for (const st of flat.split(';')) {
        const t = st.replace(/UPROPERTY\([^)]*\)/g, '').replace(/\b(public|private|protected):/g, '').trim();
        const tt = t.replace(/\{[^}]*\}/g, ''), paren = tt.indexOf('('), eq = tt.indexOf('=');
        if (!t || (paren >= 0 && (eq < 0 || paren < eq))) continue;     // a function
        if (/^(using|typedef|friend|enum|static constexpr|GENERATED_BODY)/.test(t)) continue;
        for (const part of t.split(',')) { const n = part.replace(/=.*$/s, '').replace(/\[.*$/s, '').trim().match(/(\w+)\s*$/); if (n && !/^\d/.test(n[1])) names.add(n[1]); }
      }
    }
  }
  const inherited = { ASunsetCityDirector: ['Tags', 'Owner', 'Instigator', 'RootComponent', 'Children', 'Layers'] };
  const found = [];
  for (const f of files.filter(f => f.endsWith('.cpp'))) {
    const s = strip(read(f));
    const re = /\b(\w+)::(\w+)\s*\(([^)]*)\)\s*(?:const\s*)?\{/g; let m;
    while ((m = re.exec(s))) {
      const cls = m[1]; const mem = new Set([...(members[cls] || []), ...(inherited[cls] || [])]); if (!mem.size) continue;
      let depth = 1, i = re.lastIndex; const start = i;
      while (i < s.length && depth) { if (s[i] === '{') depth++; else if (s[i] === '}') depth--; i++; }
      const body = m[3] + ';' + s.slice(start, i - 1);
      const decl = /(?:^|[;{(,]|\bfor\s*\()\s*(?:const\s+)?(?:auto|bool|int32|uint8|uint32|float|double|int64|FVector2D|FVector2f|FVector|FRotator|FString|FName|FKey|FLinearColor|FHitResult|FTransform|[AUFTE][A-Z]\w*(?:<[^<>;]*(?:<[^<>;]*>)?[^<>;]*>)?)\s*[*&]*\s+(\w+)\s*(?=[=;:,)\[{(])/gm;
      let d;
      while ((d = decl.exec(body))) {
        if (mem.has(d[1])) { const line = s.slice(0, start).split('\n').length; found.push(`${path.basename(f)}: ${cls}::${m[2]} (near line ${line}) declares "${d[1]}", which is also a member of ${cls}`); }
      }
    }
  }
  return found;
}

console.log('names');
const found = shadows();
check('no local, parameter or loop variable in a member function hides a member of its class', found.length === 0, found.join('\n         '));

// A local (or a parameter, or a variable of a for, an if or a lambda) with the name of another that is still in reach round it. The compiler Unreal
// builds with stops there too ("declaration of 'Way' hides previous local declaration": that is how USunsetPersonAnim's head turning stopped a build).
function hiddenLocals(s) {
  // an equally long text with no comments and nothing inside its quotes
  s = s.replace(/\/\/.*$/gm, m => ' '.repeat(m.length)).replace(/\/\*[\s\S]*?\*\//g, m => m.replace(/[^\n]/g, ' ')).replace(/"(?:\\.|[^"\\\n])*"/g, m => '"' + ' '.repeat(m.length - 2) + '"').replace(/'(?:\\.|[^'\\\n])'/g, m => "'" + ' '.repeat(m.length - 2) + "'");
  const close = new Map(), stack = [];
  for (let i = 0; i < s.length; i++) { const c = s[i]; if (c === '(' || c === '{' || c === '[') stack.push(i); else if (c === ')' || c === '}' || c === ']') { const o = stack.pop(); if (o !== undefined) close.set(o, i); } }
  const skip = i => { while (i < s.length && /\s/.test(s[i])) i++; return i; };
  const statementEnd = i => {          // where the statement that starts at i is over
    i = skip(i);
    if (s[i] === '{') return close.get(i) ?? s.length;
    const w = /^(?:if|for|while|switch)\b\s*(?:constexpr\s*)?/.exec(s.slice(i, i + 30));
    if (w && s[i + w[0].length] === '(') { let e = statementEnd((close.get(i + w[0].length) ?? s.length) + 1); const n = skip(e + 1); if (/^else\b/.test(s.slice(n, n + 5))) e = statementEnd(n + 4); return e; }
    for (; i < s.length; i++) { if (s[i] === '(' || s[i] === '{' || s[i] === '[') i = close.get(i) ?? s.length; else if (s[i] === ';' || s[i] === '}') return i; }
    return i;
  };
  // the brackets round each place, innermost last
  const type = '(?:(?:static|constexpr|const)\\s+)*(?:(?:std|Sunset\\w*)::)?(?:auto|bool|char|int|int32|uint8|uint16|uint32|int64|uint64|float|double|size_t|[AUFTE][A-Z]\\w*|vector|string|array)(?:::[A-Z]\\w*)*(?:<[^<>;(){}]*(?:<[^<>;(){}]*(?:<[^<>;(){}]*>)?[^<>;(){}]*>)?[^<>;(){}]*>)?';
  const re = new RegExp('(?<=[;{}(,]\\s*|\\)\\s*|\\belse\\s+)' + type + '(?:\\s+const)?(?:\\s*[*&]+\\s*(?:const\\s+)?|\\s+)([A-Za-z_]\\w*)\\s*(?=[=;:,)\\[{(])', 'g');
  const at = []; { const st = []; for (let i = 0; i < s.length; i++) { if (close.has(i)) st.push(i); while (st.length && close.get(st[st.length - 1]) < i) st.pop(); at[i] = st[st.length - 1] ?? -1; } }
  const word = i => { let e = i; while (e > 0 && /\s/.test(s[e - 1])) e--; let b = e; while (b > 0 && /\w/.test(s[b - 1])) b--; return s.slice(b, e); };
  const decls = []; let m;
  while ((m = re.exec(s))) {
    const pos = m.index, name = m[1], o = at[pos]; let from = pos, to;
    if (o < 0 || /^(?:return|delete|new|else|operator)$/.test(name)) continue;
    const more = [];
    if (s[o] === '{') {
      const before = s.slice(Math.max(0, o - 160), o); if (/\b(?:struct|class|enum|union|namespace)\b[^;{}()]*$/.test(before)) continue;          // a field, or a whole file's
      const h = pos + m[0].length; if (s[h] === '(' && /^\s*(?:const\s*)?[;{]/.test(s.slice((close.get(h) ?? h) + 1, (close.get(h) ?? h) + 20)) && /^\((?:\s*|\s*(?:const\s+)?[\w:<>]+\s*[&*]*\s+\w+.*)\)/.test(s.slice(h, (close.get(h) ?? h) + 1)) && s.slice((close.get(h) ?? h) + 1).trimStart()[0] === '{') continue;          // a function
      to = close.get(o);
      // and those after it: float A = 1, B = 2;
      for (let i = h; i < to && s[i] !== ';'; i++) { if (s[i] === '(' || s[i] === '{' || s[i] === '[') i = close.get(i) ?? to; else if (s[i] === ',') { const q = /^,\s*[*&]?\s*([A-Za-z_]\w*)\s*(?=[=;,\[{(])/.exec(s.slice(i, i + 80)); if (q) more.push(q[1]); } }
    } else if (s[o] === '(') {
      const k = word(o), end = close.get(o);
      if (/^(?:for|if|while|switch)$/.test(k)) to = statementEnd(end + 1);
      else {          // a function's or a lambda's parameter: as far as its body goes
        const q = /^\s*(?:const|mutable|override|final|noexcept|->\s*[\w:<>*&]+|:\s*[^{;]*(?:\{[^{}]*\}[^{;]*)*)*\s*\{/.exec(s.slice(end + 1, end + 600)); if (!q) continue;
        to = close.get(end + q[0].length);
      }
      if (/^(?:for|if|while|switch)$/.test(k)) for (let i = pos + m[0].length; i < end && s[i] !== ';'; i++) { if (s[i] === '(' || s[i] === '{' || s[i] === '[') i = close.get(i) ?? end; else if (s[i] === ',') { const q = /^,\s*[*&]?\s*([A-Za-z_]\w*)\s*(?=[=;,\[{(])/.exec(s.slice(i, i + 80)); if (q) more.push(q[1]); } }
    } else continue;
    for (const n of [name, ...more]) decls.push({ n, from, to, o });
  }
  const out = [], line = i => s.slice(0, i).split('\n').length;
  for (const a of decls) for (const b of decls) if (a.n === b.n && b.from > a.from && b.from < a.to && a.o !== b.o) out.push(`"${a.n}" of line ${line(b.from)} hides that of line ${line(a.from)}`);
  return [...new Set(out)];
}
{
  const ok = 'void F(int32 A) { float B = 1.f, C = 2.f; for (int32 I = 0; I < 3; I++) { const float D = C; } for (int32 I = 0; I < 3; I++) Use(I); { FVector E(0, 0, 0); } FVector E; auto L = [&](float X) { return X; }; float X = 1.f; }\nvoid G(int32 A) { float B; if (const AActor* It = Get()) { It->Go(); } const AActor* It = nullptr; }';
  const bad = ['void F() { float Way = 1.f; if (Way) { const float Way = 2.f; } }', 'void F(int32 A) { for (int32 I = 0; I < 2; I++) { const bool A = true; } }', 'void F() { float P = 0.f; if (P) { const float Q = 1.f, P = 2.f; } }', 'void F() { int32 I = 0; for (int32 I = 0; I < 2; I++) Go(); }', 'void F() { float X = 1.f; auto L = [&](float X) { return X; }; }', 'void F() { const AActor* It = G(); if (AActor* It = H()) { It->Go(); } }'];
  check('(the check for hidden locals finds them, and only them)', hiddenLocals(ok).length === 0 && bad.every(b => hiddenLocals(b).length === 1), JSON.stringify([hiddenLocals(ok), ...bad.map(hiddenLocals)]));
  const all = [];
  for (const d of ['Public', 'Private']) for (const f of fs.readdirSync(path.join(src, d))) if (/\.(h|cpp)$/.test(f) && !/InteriorData|AreaData/.test(f)) for (const h of hiddenLocals(fs.readFileSync(path.join(src, d, f), 'utf8'))) all.push(`${f}: ${h}`);
  check('no local, parameter or loop variable hides another one round it', all.length === 0, all.join('\n         '));
}

// A TObjectPtr has no IsValid() or Reset() of its own (a TWeakObjectPtr and a TSharedPtr have): IsValid(Ptr), Ptr = nullptr. (That is how
// PlayerPawn.IsValid() stopped a build.) A text check: the fields the plugin's headers declare as one and never as the other.
function objectPtrCalls(headers, cpp) {
  const strip = s => s.replace(/\/\/.*$/gm, '').replace(/\/\*[\s\S]*?\*\//g, ''), one = new Set(), other = new Set();
  for (const h of headers) for (const m of strip(h).matchAll(/\b(\w+)<([^;<>]*(?:<[^;<>]*>)?[^;<>]*)>\s+(\w+(?:\s*=[^,;]*)?(?:\s*,\s*\w+(?:\s*=[^,;]*)?)*)\s*;/g))
    for (const n of m[3].split(',')) (m[1] === 'TObjectPtr' ? one : other).add(n.replace(/=.*$/s, '').trim());
  return [...strip(cpp).matchAll(/(?<![\w.>])(\w+)\.(IsValid|Reset|IsStale)\(/g)].filter(m => one.has(m[1]) && !other.has(m[1])).map(m => m[0] + ')');
}
{
  const h = ['struct A { TObjectPtr<APawn> P, Q = nullptr; TWeakObjectPtr<AActor> W; TArray<TObjectPtr<AActor>> L; };'];
  check('(the check for a TObjectPtr asked IsValid() finds it, and only it)', objectPtrCalls(h, 'if (P.IsValid()) Q.Reset(); if (W.IsValid() && IsValid(P)) L.Reset(); X.P.IsValid();').join() === 'P.IsValid(),Q.Reset()');
  const headers = [], bad = [];
  for (const d of ['Public', 'Private']) for (const f of fs.readdirSync(path.join(src, d))) if (f.endsWith('.h') && !/InteriorData|AreaData/.test(f)) headers.push(fs.readFileSync(path.join(src, d, f), 'utf8'));
  for (const f of fs.readdirSync(path.join(src, 'Private'))) if (f.endsWith('.cpp')) for (const c of objectPtrCalls(headers, fs.readFileSync(path.join(src, 'Private', f), 'utf8'))) bad.push(f + ': ' + c);
  check('no TObjectPtr is asked IsValid() or Reset()', bad.length === 0, bad.join('\n         '));
}

// 3. Each .cpp includes the header of every Unreal class it uses whole (calls through, casts to, spawns, iterates). Unreal compiles a changed file on
//    its own, so a class that only a forward declaration ("class ACharacter;") names is an error there, even if it built before inside a unity file
//    (that is how SunsetCityStreet.cpp stopped a build: Off.Body->GetActorLocation(), with Body a TObjectPtr<ACharacter> and Character.h not included).
//    A text check: the classes below, used through a field of the plugin's headers, a local, a getter, or by name in Cast<>, NewObject<>, etc.
const HEADERS = {
  APawn: ['GameFramework/Pawn.h', 'GameFramework/Character.h'],
  ACharacter: ['GameFramework/Character.h'],
  APlayerController: ['GameFramework/PlayerController.h'],
  APlayerCameraManager: ['Camera/PlayerCameraManager.h'],
  AWorldSettings: ['GameFramework/WorldSettings.h'],
  UWorld: ['Engine/World.h'],
  UCharacterMovementComponent: ['GameFramework/CharacterMovementComponent.h'],
  UChaosVehicleMovementComponent: ['ChaosVehicleMovementComponent.h'],
  USkeletalMeshComponent: ['Components/SkeletalMeshComponent.h'],
  UStaticMeshComponent: ['Components/StaticMeshComponent.h', 'Components/InstancedStaticMeshComponent.h'],
  UInstancedStaticMeshComponent: ['Components/InstancedStaticMeshComponent.h'],
  UCapsuleComponent: ['Components/CapsuleComponent.h'],
  UBoxComponent: ['Components/BoxComponent.h'],
  UPointLightComponent: ['Components/PointLightComponent.h', 'Components/SpotLightComponent.h'],
  USpotLightComponent: ['Components/SpotLightComponent.h'],
  URectLightComponent: ['Components/RectLightComponent.h'],
  UDirectionalLightComponent: ['Components/DirectionalLightComponent.h'],
  USkyLightComponent: ['Components/SkyLightComponent.h'],
  UPostProcessComponent: ['Components/PostProcessComponent.h'],
  UStaticMesh: ['Engine/StaticMesh.h'],
  USkeletalMesh: ['Engine/SkeletalMesh.h'],
  UMaterialInstanceDynamic: ['Materials/MaterialInstanceDynamic.h'],
  UProceduralMeshComponent: ['ProceduralMeshComponent.h'],
  UAnimMontage: ['Animation/AnimMontage.h'],
  UAnimSequenceBase: ['Animation/AnimSequenceBase.h', 'Animation/AnimMontage.h', 'Animation/AnimSequence.h'],
  UAnimInstance: ['Animation/AnimInstance.h'],
};
const GETTERS = { GetCharacterMovement: 'UCharacterMovementComponent', GetMesh: 'USkeletalMeshComponent', GetCapsuleComponent: 'UCapsuleComponent',
  GetAnimInstance: 'UAnimInstance', GetWorld: 'UWorld', GetWorldSettings: 'AWorldSettings', GetFirstPlayerController: 'APlayerController', GetPawn: 'APawn' };

function includes() {
  const strip = s => s.replace(/\/\/.*$/gm, '').replace(/\/\*[\s\S]*?\*\//g, '');
  const strings = s => s.replace(/"(?:\\.|[^"\\])*"/g, '""');
  const all = [];
  for (const d of ['Public', 'Private']) for (const f of fs.readdirSync(path.join(src, d))) all.push(path.join(src, d, f));
  const own = Object.fromEntries(all.filter(f => f.endsWith('.h')).map(f => [path.basename(f), f]));
  const incOf = f => [...strip(fs.readFileSync(f, 'utf8')).matchAll(/#include\s+"([^"]+)"/g)].map(m => m[1]);
  const closure = f => {
    const seen = new Set(), todo = incOf(f);
    while (todo.length) { const i = todo.pop(); if (seen.has(i)) continue; seen.add(i); if (own[i]) todo.push(...incOf(own[i])); }
    return seen;
  };
  // the fields of the plugin's structs and classes, by the header they are in: name -> class (a name with two classes, in the headers a file has, is left out)
  const fieldsOf = {};
  for (const [name, h] of Object.entries(own)) {
    const s = strings(strip(fs.readFileSync(h, 'utf8'))), fields = fieldsOf[name] = [];
    for (const m of s.matchAll(/\b(?:TObjectPtr|TWeakObjectPtr)<\s*(\w+)\s*>\s+(\w+)\s*[;=,{]/g)) fields.push([m[2], m[1]]);
    for (const m of s.matchAll(/\b([AU][A-Z]\w*)\s*\*\s*(\w+)\s*(?:=\s*nullptr\s*)?;/g)) fields.push([m[2], m[1]]);
  }
  const missing = [];
  for (const f of all.filter(f => f.endsWith('.cpp'))) {
    const s = strings(strip(fs.readFileSync(f, 'utf8')));
    const inc = closure(f);
    const fields = {};
    for (const h of inc) for (const [name, cls] of fieldsOf[h] || []) (fields[name] ??= new Set()).add(cls);
    const need = new Map();          // class -> the first place it is used whole
    const use = (cls, at) => { if (HEADERS[cls] && !need.has(cls)) need.set(cls, s.slice(Math.max(0, at - 30), at + 40).replace(/\s+/g, ' ').trim()); };
    for (const m of s.matchAll(/\b(?:Cast|CastChecked|NewObject|SpawnActor|IsA|TObjectIterator|LoadObject|LoadClass|FindComponentByClass|GetComponents)\s*<\s*(\w+)\s*>/g)) use(m[1], m.index);
    for (const m of s.matchAll(/\b(\w+)::StaticClass\(\)/g)) use(m[1], m.index);
    const decls = [...s.matchAll(/\b([AU][A-Z]\w*)\s*\*\s*(\w+)\s*[=:]/g)].map(m => ({ at: m.index, name: m[2], cls: m[1] }));
    for (const m of s.matchAll(/\b(\w+)\s*(?:\(\))?(?:\.Get\(\))?\s*->/g)) {
      const name = m[1];
      if (GETTERS[name] && s.slice(m.index + name.length).trimStart().startsWith('()')) { use(GETTERS[name], m.index); continue; }
      let d = null;
      for (const x of decls) if (x.name === name && x.at < m.index) d = x;
      if (d) use(d.cls, m.index);
      else if (fields[name]?.size === 1) use([...fields[name]][0], m.index);
    }
    for (const [cls, where] of need) if (!HEADERS[cls].some(h => inc.has(h))) missing.push(`${path.basename(f)}: ${cls} needs #include "${HEADERS[cls][0]}"   (${where})`);
  }
  return missing;
}

// The slow part is compiling: every small program is compiled and run side by side with the others, as many at once as there are processors. The parts
// below then only look at how it went (went.<program>.cc: the compiling, .run: the program).
const cxx = ['g++', 'clang++'].find(c => spawnSync(c, ['--version']).status === 0);
const bin = fs.mkdtempSync(path.join(os.tmpdir(), 'sc-uc-'));
const went = {};
const job = (cmd, args, timeout) => new Promise(done => {
  const p = spawn(cmd, args, { stdio: ['ignore', 'pipe', 'pipe'], timeout }), out = [], err = [];
  p.stdout.on('data', d => out.push(d));
  p.stderr.on('data', d => err.push(d));
  p.on('error', error => done({ status: null, error, stdout: '', stderr: String(error) }));
  p.on('close', (status, signal) => done({ status, stdout: Buffer.concat(out).toString(), stderr: Buffer.concat(err).toString() + (signal ? `\nstopped (${signal}) after ${timeout / 1000} s` : '') }));
});
if (cxx) {
  const cpp = f => path.join(ROOT, 'unreal/Tests/cpp', f), inc = ['-I', cpp('stub'), '-I', path.join(src, 'Private'), '-I', path.join(src, 'Public')];
  const movesDir = path.join(ROOT, 'unreal/Plugins/SunsetCityGame/Moves'), moves = fs.readdirSync(movesDir).filter(f => f.endsWith('.txt')).sort();
  const strict = ['-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Wconversion', '-Werror', '-include', cpp('engine_names.h')], loose = ['-std=c++17', '-O2', '-Wall', '-Wextra', '-Wshadow', '-Werror'];
  const programs = [
    ['radio_test', [...loose, '-I', cpp('stub'), '-I', path.join(src, 'Public'), cpp('radio_test.cpp'), path.join(src, 'Private/SunsetCityRadio.cpp')], []],
    ['pad_test', [...loose, ...inc, cpp('pad_test.cpp'), path.join(src, 'Private/SunsetCityPadHid.cpp')], []],
    ['moves_test', [...strict, cpp('moves_test.cpp')], ['--moves', movesDir, ...moves]],
    ['hurt_test', [...strict, cpp('hurt_test.cpp')], moves],
    ['jump_test', [...strict, cpp('jump_test.cpp')], []],
    ['cast_test', [...strict, cpp('cast_test.cpp')], [path.join(ROOT, 'unreal/tools/workshop/people.txt')]],
    ...['guns', 'places', 'steady', 'talk', 'life', 'face', 'doors', 'look'].map(n => [n + '_test', [...strict, cpp(n + '_test.cpp')], []]),
  ];
  const todo = [
    ...programs.map(([name, args, given]) => async () => {
      const exe = path.join(bin, name), cc = await job(cxx, [...args, '-o', exe], 240000);
      went[name] = { cc, run: cc.status === 0 ? await job(exe, given, 120000) : null };
    }),
    // off Windows (a console build), the light bar and triggers go to Unreal's own controller code as device properties: that part, against stand-ins
    async () => { went.pad_other = { cc: await job(cxx, ['-std=c++20', '-fsyntax-only', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', ...inc, path.join(src, 'Private/SunsetCityPad.cpp')], 240000) }; },
    async () => { went.make_moves = { run: await job('python3', [path.join(ROOT, 'unreal/tools/make_moves.py'), '--check'], 240000) }; },
  ];
  const next = async () => { while (todo.length) await todo.shift()(); };
  await Promise.all(Array.from({ length: Math.max(1, os.cpus().length) }, next));
}
fs.rmSync(bin, { recursive: true, force: true });

console.log('includes');
const missing = includes();
check('each .cpp includes the header of every Unreal class it uses whole', missing.length === 0, missing.join('\n         '));
// (Unreal's build stops at a .cpp that has a header of its own name and does not include it before any other)
const late = fs.readdirSync(path.join(src, 'Private')).filter(f => f.endsWith('.cpp') && ['Private', 'Public'].some(d => fs.existsSync(path.join(src, d, f.replace(/cpp$/, 'h')))))
  .filter(f => (/^#include "([^"]+)"/m.exec(fs.readFileSync(path.join(src, 'Private', f), 'utf8')) || [])[1] !== f.replace(/cpp$/, 'h'));
check('and one with a header of its own includes that first', late.length === 0, late.join(' '));

console.log('the car radio');
if (!cxx) console.log('  (skipped: no C++ compiler here)');
else {
  const { cc, run } = went.radio_test;
  check('it compiles with warnings as errors (' + cxx + ')', cc.status === 0, (cc.stderr || '').split('\n').slice(0, 12).join('\n'));
  if (cc.status === 0) {
    process.stdout.write((run.stdout || '').trimEnd().replace(/^/gm, '         ') + '\n');
    check('the three stations play at a steady level, never clip or go silent, and it is quiet when turned down or off', run.status === 0, run.stderr || '');
  }
}
console.log('the PS controller');
if (!cxx) console.log('  (skipped: no C++ compiler here)');
else {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'sc-pad-'));
  const inc = ['-I', path.join(ROOT, 'unreal/Tests/cpp/stub'), '-I', path.join(src, 'Private'), '-I', path.join(src, 'Public')];
  const warn = ['-Wall', '-Wextra', '-Wshadow', '-Werror'];
  const { cc, run } = went.pad_test;
  check('the report reading compiles with warnings as errors (' + cxx + ')', cc.status === 0, (cc.stderr || '').split('\n').slice(0, 12).join('\n'));
  if (cc.status === 0) {
    process.stdout.write((run.stdout || '').trimEnd().replace(/^/gm, '       ') + '\n');
    check('PS5 and PS4 reports, by USB and Bluetooth, are read right, and the vibration, light bar and trigger reports made right', run.status === 0, run.stderr || '');
  }
  const other = went.pad_other.cc;
  check('SunsetCityPad.cpp off Windows (Unreal\'s light-colour and trigger device properties) compiles against stand-ins (' + cxx + ')', other.status === 0, (other.stderr || '').split('\n').slice(0, 12).join('\n'));
  const mingw = 'x86_64-w64-mingw32-g++';
  if (spawnSync(mingw, ['--version']).status !== 0) console.log('  (the Windows part: skipped, no MinGW here; apt install g++-mingw-w64-x86-64 to check it)');
  else {
    const win = spawnSync(mingw, ['-std=c++17', '-O2', ...warn, ...inc, '-o', path.join(dir, 'pad_win_test.exe'), path.join(ROOT, 'unreal/Tests/cpp/pad_win_test.cpp'),
      path.join(src, 'Private/SunsetCityPadHid.cpp'), '-lhid', '-lsetupapi', '-static'], { encoding: 'utf8' });
    check('its Windows part compiles against Windows\' headers and links against hid and setupapi (MinGW)', win.status === 0, (win.stderr || '').split('\n').slice(0, 12).join('\n'));
    for (const f of ['SunsetCityPad.cpp', 'SunsetCityGameModule.cpp']) {
      const ue = spawnSync(mingw, ['-std=c++20', '-fsyntax-only', ...warn, '-Wno-unused-parameter', ...inc, path.join(src, 'Private', f)], { encoding: 'utf8' });
      check(f + ' compiles against the stand-in Unreal headers (MinGW)', ue.status === 0, (ue.stderr || '').split('\n').slice(0, 12).join('\n'));
    }
  }
  fs.rmSync(dir, { recursive: true, force: true });
}

console.log('the moves (made from videos and from key poses)');
if (!cxx) console.log('  (skipped: no C++ compiler here)');
else {
  // SunsetCityMoves.h is plain C++: posing a made-up skeleton (its bones' own axes turned at random) and every move in the plugin's Moves folder
  const { cc, run } = went.moves_test;
  check('it compiles with warnings as errors (' + cxx + ')', cc.status === 0, (cc.stderr || '').split('\n').slice(0, 12).join('\n'));
  if (cc.status === 0) {
    const movesDir = path.join(ROOT, 'unreal/Plugins/SunsetCityGame/Moves');
    const moves = fs.readdirSync(movesDir).filter(f => f.endsWith('.txt')).sort();
    process.stdout.write((run.stdout || '').trimEnd().replace(/^/gm, '       ') + '\n');
    check('the parts of the body point where the move says on any skeleton, and every move in the Moves folder poses', run.status === 0, run.stderr || '');
    check('there are moves for kicks, punches, the knife and holding a gun', ['Kick_', 'Punch_', 'Stab_', 'PistolAim.txt'].every(p => moves.some(m => m.startsWith(p))), moves.join(' '));
    // every move the game asks for by name is there: each weapon held (and someone as a shield), drawn, reloaded and (the pump, the launcher)
    // fired, grenades thrown, hits taken; and the game asks for each of them
    const src = ['SunsetCityBody.cpp', 'SunsetCityCombat.cpp', 'SunsetCityDirector.cpp', 'SunsetCityHurtLogic.h']
      .map(f => fs.readFileSync(path.join(ROOT, 'unreal/Plugins/SunsetCityGame/Source/SunsetCityGame/Private', f), 'utf8')).join('\n');
    const holds = ['Hold_Fists', 'Hold_Pistol', 'Hold_SMG', 'Hold_Shotgun', 'Hold_Rocket', 'Hold_Knife', 'Hold_HostagePistol', 'Hold_HostageKnife', 'Hold_HostageHands'];
    const groups = ['EquipPistol', 'EquipRifle', 'EquipShotgun', 'EquipRocket', 'EquipKnife', 'ReloadPistol', 'ReloadRifle', 'ReloadShotgun', 'ReloadRocket',
      'FireShotgun', 'FireRocket', 'Throw', 'Hit'];
    const missing = holds.filter(h => !moves.includes(h + '.txt')).concat(groups.filter(g => !moves.some(m => m.startsWith(g + '_'))));
    check('each weapon has its hold, its draw and its reload, and there are throws and hits', missing.length === 0, missing.join(' '));
    const unasked = holds.concat(groups).filter(n => !src.includes('TEXT("' + n + '")') && !src.includes('"' + n + '_'));
    check('and the game asks for each of them', unasked.length === 0, unasked.join(' '));
    // the moves made from key poses are made by unreal/tools/make_moves.py: what it would write now is what is in the folder
    const made = went.make_moves.run;
    if (made.error) console.log('  (the made moves not checked: no python3 here)');
    else check('the moves made from key poses are as make_moves.py makes them', made.status === 0, (made.stdout || '') + (made.stderr || ''));
  }
}

console.log('the weapons\' models and skins');
if (!cxx) console.log('  (skipped: no C++ compiler here)');
else {
  // SunsetCityGunMesh.h is plain C++: each weapon a closed mesh facing out, held by its grip, shooting from its barrel's end, in a skin of its own
  const { cc, run } = went.guns_test;
  check('it compiles with warnings as errors (' + cxx + ')', cc.status === 0, (cc.stderr || '').split('\n').slice(0, 12).join('\n'));
  if (cc.status === 0) {
    process.stdout.write((run.stdout || '').split('\n').filter(l => !l.startsWith('  ok')).join('\n').trimEnd().replace(/^/gm, '     ') + '\n');
    check('every weapon is held by its grip, shoots from its barrel, has its own skin, and the rocket launcher is a tube with a rocket in it', run.status === 0, (run.stdout || '').split('\n').filter(l => l.includes('FAIL')).join('\n') + (run.stderr || ''));
  }
}

console.log('what a building is, from its parts\' names');
if (!cxx) console.log('  (skipped: no C++ compiler here)');
else {
  // SunsetCityPlaces.h is plain C++: a bank's parts make a bank, names that say nothing leave it to the player, the menu has every kind once
  const { cc, run } = went.places_test;
  check('it compiles with warnings as errors (' + cxx + ')', cc.status === 0, (cc.stderr || '').split('\n').slice(0, 12).join('\n'));
  if (cc.status === 0) {
    check('a bank\'s parts make a bank and a garage\'s a garage, names that say nothing ask the player, and the menu has every kind once', run.status === 0, (run.stdout || '').split('\n').filter(l => l.includes('FAIL')).join('\n') + (run.stderr || ''));
  }
}

console.log('a steady frame rate');
if (!cxx) console.log('  (skipped: no C++ compiler here)');
else {
  // SunsetCitySteady.h is plain C++: detail comes off a slow game a step at a time, no more than it takes, and does not keep going and coming back
  const { cc, run } = went.steady_test;
  check('it compiles with warnings as errors (' + cxx + ')', cc.status === 0, (cc.stderr || '').split('\n').slice(0, 12).join('\n'));
  if (cc.status === 0) {
    check('a slow game is trimmed until it is over 30 a second, a quick one is left alone, and the picture does not keep changing', run.status === 0, (run.stdout || '').split('\n').filter(l => l.includes('FAIL')).join('\n') + (run.stderr || ''));
  }
}

for (const [what, file, says] of [
  ['the conversations', 'talk_test', 'the table is whole, the right beginning is found, no line is said twice running, and six thousand conversations at random come to an end'],
  ['the bank account, pay checks and what places remember', 'life_test', 'money is never made or lost on its way in and out of the bank, and all of it is kept and read back as it was'],
  ['a face', 'face_test', 'the lips close for a p and round for an o, the mouth runs from sound to sound without a jump, and the eyes are on what they look at'],
  ['being hurt', 'hurt_test', 'the dead stay down and the others get up, there is a move for every jolt and fall, and people hit back, run, cower, block and dodge as they should'],
  ['jumping and landing', 'jump_test', 'the recording that fits the feet is taken, its top is ours, its feet touch the ground when ours do, and each fall ends the way it should'],
  ['the game\'s own people', 'cast_test', 'they are the ones the workshop makes, there is somebody for every job, the same one in the same place, and nobody in two places at once'],
]) {
  console.log(what);
  if (!cxx) { console.log('  (skipped: no C++ compiler here)'); continue; }
  const { cc, run } = went[file];
  check('it compiles with warnings as errors (' + cxx + ')', cc.status === 0, (cc.stderr || '').split('\n').slice(0, 12).join('\n'));
  if (cc.status === 0) check(says, run.status === 0, (run.stdout || '').split('\n').filter(l => l.includes('FAIL')).join('\n') + (run.stderr || ''));
}

console.log('walking through a door');
if (!cxx) console.log('  (skipped: no C++ compiler here)');
else {
  // SunsetCityDoorPath.h is plain C++: up to the door, the leaf out of the way before anyone is in its path, through, and the camera after them
  const { cc, run } = went.doors_test;
  check('it compiles with warnings as errors (' + cxx + ')', cc.status === 0, (cc.stderr || '').split('\n').slice(0, 12).join('\n'));
  if (cc.status === 0) {
    check('you walk up, open it and walk through, in and out, never through the leaf or the frame, and the camera follows through the doorway', run.status === 0, (run.stdout || '').split('\n').filter(l => l.includes('FAIL')).join('\n') + (run.stderr || ''));
  }
}

console.log('a person\'s look, told from another\'s');
if (!cxx) console.log('  (skipped: no C++ compiler here)');
else {
  // SunsetCityLookText.h is plain C++: the same person kept once, a few words for a look
  const { cc, run } = went.look_test;
  check('it compiles with warnings as errors (' + cxx + ')', cc.status === 0, (cc.stderr || '').split('\n').slice(0, 12).join('\n'));
  if (cc.status === 0) {
    check('the same person is kept once, and a look has a few words', run.status === 0, (run.stdout || '').split('\n').filter(l => l.includes('FAIL')).join('\n') + (run.stderr || ''));
  }
}

console.log(failed ? `\n${failed} FAILED` : '\nall passed');
process.exit(failed ? 1 : 0);
