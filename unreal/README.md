# Sunset City on Unreal Engine 5 (built on Epic's City Sample)

This is a fresh start. The earlier Unreal version, which built its own city from boxes, is gone. This version uses **Epic's City Sample** as the city. City Sample is the free city from *The Matrix Awakens* demo, and the game puts **Sunset City's crime game on top of it**.

City Sample supplies the graphics: about 4 km² of Nanite buildings down to the brickwork, Lumen lighting traced through the real geometry, thousands of MetaHuman pedestrians and traffic cars (Mass AI), and drivable cars with Chaos physics. Sunset City adds a plugin, `Plugins/SunsetCityGame`. It adds no assets and changes none of City Sample's own files:

- **A wanted level** of one to five stars. You raise it with gunfire people hear, by shooting at the police and with hold-ups.
- **Police cars come after you.**
  - They are City Sample's own drivable cars, with a light bar whose red and blue lamps flash and light up the street and buildings, plus a siren that is heard in 3D.
  - They follow the way you went (anywhere you went, a car can go). They feel their way round what is in the way, back out when stuck, and turn round when you are behind them.
  - At one star they try to arrest you: stand still next to one that has pulled up and you are **busted**. From two stars they shoot.
  - **Officers on foot**: a car that stops near you while you are on foot lets out up to two officers with pistols. They are City Sample's own people (looks copied from the crowd you have walked past, see *People* below), their clothes turned navy, moved by Sunset City's own walk, run, aim and flinch. At one star they run in to arrest you; from two they keep their distance and shoot. They follow where they last saw you, then the way you went, and walk back to their car when you drive off or the chase is over. Hurting one is two stars; killing one is three.
  - They only shoot when they can see you, so **never through a wall**. Each shot first checks for a clear line from the car to you.
  - You lose them by staying out of their sight long enough.
  - Shoot a police car eight times and it is out of action, which earns another star.
- **A pistol.**
  - Left mouse fires, right mouse aims (the camera comes in) and R reloads. It works only on foot.
  - Shots have a tracer, a muzzle flash that lights the street, a gunshot with an echo off the buildings, and they push physics objects.
- **Hold-ups.** With a gun out, face any shop front or cash machine and press E, then stay close for seven seconds. The alarm goes off after two. Each place can be held up once every five minutes.
- **The shop.** With your fists (no gun out), E at a shop front opens the shop over the paused game: rounds, grenades, body armour (it takes two thirds of each hit until it is used up) and a first aid kit. It will not serve you while the police are after you.
- **Jobs** (J, the phone), one at a time, for money: two hold-ups in five minutes; get three stars and lose them; take down a marked, armed person nearby; get a car to a marked spot in three minutes. Being busted or wasted ends the job.
- **PEOPLE** (P): **play as anyone you have seen.** As you walk down the street, the game copies the looks of the people near you (a couple a second, each person once, up to 48). In PEOPLE, pick one of them by name (*Tall woman in a hoodie and jeans*), or *Become the person you are looking at*, and you look like them; you move as before. *Back to how you were* takes it off. The look you chose is kept for the next game. The same looks are the police officers', the shop clerks' and the bank teller's, so the people you meet are all different.
- **Find a place** (J, the first line): the nearest bank, jeweller's, shop, liquor store, diner, gym... with how far each is. Pick one and the radar shows the way. Every neighbourhood has one of each: the first wall wide enough for a bank is a bank. The near ones are on the radar by a letter as well ($ a bank, J a jeweller's, S a shop, L a liquor store, D a diner).
- **A radar** (bottom left; up is where the camera looks). It shows the way you came, police cars (flashing), officers on foot, armed people fighting you, the job's mark, your waypoint and where the game began. **B** marks the spot you are looking at (up to 300 m) as the waypoint; B again clears it.
- **A car radio** (N), with music made by code as it plays, like the web version's three stations: SUNSET FM (synthwave), LOW TIDE (lo-fi) and NIGHT SHIFT (deep house). It plays in a car and fades out on foot.
- **Controller vibration** for shots, hits, explosions and being busted (`sc.Rumble 0` turns it off).
- **Money** is kept between games. Being busted or wasted costs some of it.
- **Busted or wasted**: after a slow-motion moment, the screen goes dark. You see the custody desk with your charges (from what raised the wanted level), the days held and the fine, or the hospital and its bill. Then you are let out where the game began. Each arrest makes the fine and the wait a little longer. After a few seconds, Enter, Space or Cross skips it.
- **A HUD**: money, wanted stars (they blink while the police cannot see you), health, rounds, a crosshair, the hold-up and arrest bars, BUSTED and WASTED. F1 shows the keys; **M** opens SETTINGS (the graphics, and every key, City Sample's own too).
- **Graphics presets for an RTX 40 or 50 series card.** F10 switches between them, and the choice is remembered.

  | Preset | What it does |
  |---|---|
  | **PS5** (the default) | What a game like this does on a PS5, **aimed at a steady 30 frames a second or more** on a PC with a card of that sort (about an RTX 3060 or 4060). The same ray-traced light and Nanite at full detail; shadows, effects and foliage at High. The share of the screen that is drawn goes up and down by itself (1440 lines when there is time to spare, down to about 720 in a busy street; Unreal's dynamic resolution) and TSR brings it up to the screen's size. V-sync on, 60 at the most, and less of the city loaded in any one frame so that driving does not catch. If the game still stays under 30, it takes detail off one step at a time (far things, the shadows' sharpness, reflections in rough surfaces) and gives it back when there is room: the log says when. |
  | **Ultra** | Lumen through **hardware ray tracing with hit lighting**, so glass, wet streets and car paint reflect real lit surfaces. Virtual shadow maps, Nanite at full detail, a longer view distance. Drawn from about 1080 lines and brought up to the screen's size by TSR (on a 1080p screen, full resolution; on an 8 GB card, about 940 lines). |
  | **Cinematic** | Ultra at full resolution with Cinematic settings, plus **MegaLights** (ray-traced shadows from every street lamp) where the engine has it. |
  | **Fast** | For when the frame rate matters more: drawn from about 860 lines (810 on an 8 GB card). |

  Over all of them sits a light look: a little bloom, a vignette and a warm grade. Nothing that softens the picture: no motion blur, depth of field, lens fringe or film grain. (How much of the screen is drawn comes from its height, so a bigger screen is drawn from a smaller share of it, never under half; the log says which: *drawn at N% of an N-line screen*.)

> **Where it stands: written without a Windows machine, so check it as you go.**
>
> - There is no Unreal Engine, City Sample or Windows where this is written, so the C++ has been compiled only on your PC, by the build step of `SunsetCity.bat`. Each time something new is added, expect a compile error or two on the first build; send the report (on the desktop) and it gets fixed.
> - Written but not yet seen working on a real PC (and, for the newest of these, not yet compiled): the radar, the shop and jobs menus, the radio and vibration, the armed animation (where the gun sits in the hand, how the upper body blends), your own motion-capture import, the SETTINGS screen (M) and changing City Sample's own keys, the low-memory settings for 8 GB cards, finding the newest plugin files on GitHub, the custody and hospital screen (and being moved back to where the game began while it is dark), the officers on foot (how they walk round things, the navy of their clothes, and where the pistol sits), the interiors (the rooms in Unreal's own light, the shop's clerk, the gym, the garage and the bank, what a building is taken to be, and the wait for a room's materials the first time), the fronts on the buildings (how well they sit on City Sample's walls), walking through a door (the view through it, the camera, and the light going from the street's to the room's), the five newer rooms and what can be robbed in them, and the moves on City Sample's people (how they look over City Sample's own walking, where the gun sits in the hand, the left hand on the gun, aiming, a hostage held in front). Not yet compiled or seen at all: the people (copying the crowd's looks, wearing one in PEOPLE and keeping it between games, the officers, clerks and teller as City Sample's people with Sunset City's own walk, run, aim, hands up and flinch, and the PEOPLE menu scrolling). None of the moves' Unreal C++ has been compiled yet (their arithmetic is tested here, without Unreal).
> - Things about City Sample and Lyra that were assumed and still need seeing: that City Sample's drivable cars are blueprints whose names end in `_Sandbox` with Chaos vehicle movement (and drive with no driver once `SetRequiresControllerForInputs(false)` is called), that the player character has a `hand_r` bone, that City Sample's own keys leave the ones used here free, and that the people of City Sample's crowd near the camera are characters built of parts (a body as the character's mesh, the clothes, face and hair following its pose) on a skeleton with the usual bone names (the officers, the clerks and PEOPLE need that; until someone the moves fit has been seen there are no officers on foot, only the cars, and no clerk behind the counter).
> - What *is* tested by a machine is the one-click script's own steps, on a made-up City Sample folder and a stand-in engine (`Tests/oneclick-tests.ps1`), here and on a real Windows machine in the `windows-oneclick` workflow.

## What is in it besides the wanted level

- **Weapons and fighting** (on foot): fists, pistol, submachine gun, shotgun, rocket launcher, knife, grenades, kicks, ducking, hostages. Your punches, kicks and knife, and how you hold, aim, draw, fire and reload each weapon, are Sunset City's own moves (see *Moves* below). Every weapon has its own skin: the pistol gold with walnut grips, the submachine gun arctic camouflage, the shotgun desert camouflage, the rocket launcher woodland camouflage with a sand-coloured rocket (gone from the tube once fired, back when reloaded), the knife patterned steel. Lyra's pistol, rifle and shotgun models are copied in from the Lyra sample (the script does that if you have it) and wear those skins (`sc.GunSkins 0` for Lyra's own look); the rocket launcher, and any gun Lyra's models are missing for, is a detailed model the game builds itself: barrels, tubes and the rocket turned round, slides, frames, grips and stocks cut from side outlines with rounded edges, and sights, screws, rails and ports, with the paint worn back to bare metal on the edges and dark bores. The police officers carry the same pistol model, made by the game.
- **People** near you can be hurt, knocked down or killed, and about one in nine carries a pistol and fights back.
- **Settings** (M): the graphics, and controls you can change.
- **A PS5 or PS4 controller** works on its own, by USB or Bluetooth, with vibration, the light bar and (PS5) the adaptive triggers: nothing else to install (see below).
- **Doors that open, on every building:** the city's buildings get real fronts as you go about (a shop's window and awning, a bank's columns, a diner, a jeweller's, an office, a house's porch), and behind each front is the place it looks like: ten kinds of room, made from Poly Haven's free models and textures. You put a hand on the door, it swings open, and you walk through: no fade and no teleport (see *Inside* below).
- **Two towns outside the city,** a taxi ride away (J): **Palmera Key**, an island with a beach, pastel hotels, a promenade and a pier with a big wheel, and **Coyote Wells**, a desert town on a highway. Every building in them can be gone into (see *Out of the city*).
- **More places to rob:** besides the shops and the banks, a liquor store, a diner, a jeweller's cases, an office's desks and safe, and someone's house.
- **Kept between games:** money, the gun in hand, ammunition, grenades and body armour, the radio station, and how many times you have been arrested or taken to hospital.

## What it does not do (yet)

- **Much of the web game is not here yet:** story missions and gangs, races, clothes, helicopters, boats and motorbikes, the big map (there is a radar and a waypoint), weather and time of day, and the police-chase gadgets. Helicopters, boats and motorbikes need models City Sample does not have.
- **Ten rooms, not a city of them:** every bank has the same bank inside, every diner the same diner, and a room is not the shape of the building it is in. The rooms are built out of sight under the city; you see into one through its door as it opens, but not through the shop window in the street.
- **The two towns are small,** a few streets each, and reached by taxi, not by driving there. They are made up for this game: no map or place of GTA's is copied. No traffic drives in them (the parked cars are City Sample's), and swimming is being put back on the sand.
- **The crowd:** City Sample's far-away people are Mass crowd agents, not actors, so only the ones near the camera can be hurt, and their reactions are simple.
- **Animation is not GTA-quality:** on you, City Sample's own walking and running with Sunset City's moves over them (made from key poses and from videos: about fifty, see *Moves*), not motion capture of a whole body moving through them. The fingers do not close round a grip, and there is no death animation yet.
- **The police cars look like ordinary cars with a light bar.** City Sample's cars have no police livery. They may drive on pavements, since they follow your trail.
- **Collision only exists where City Sample has loaded the city,** which is near you, so police far away might see through a building for a moment.
- **Sound** is made by code (gunshots, sirens, the radio's music): no recordings or voices.
- **The touchpad is only a button** (its click is Create), and the PS5 controller's speaker, microphone and finer haptics are not used. The light bar and adaptive triggers only work when the game reads the controller itself: through DS4Windows or Steam it is an Xbox controller to the game, with vibration only.
- **It runs through the Unreal editor** (the script starts it); there is no packaged game.
- **It is a Windows game, not a PS5 one (yet).** See *Towards a PS5 build* below for what is ready for one and what only Sony and Epic can give.

## Getting it: one double-click (Windows)

You need:

- Windows 10 or 11.
- **An RTX 40 or 50 series card** (any DirectX 12 card with ray tracing works; the presets are made for these).
- **32 GB of memory** (64 GB for the big city).
- **About 250 GB free on a fast SSD**: City Sample is about 100 GB, Unreal about 60, and the rest is the compiled shaders and build.

Then:

1. On the PC, open the game's site, tap **UNREAL ENGINE** in the menu and download **`SunsetCity.bat`** (it is `unreal/SunsetCity.bat` here). Double-click it. If Windows says *"Windows protected your PC"*, click **More info**, then **Run anyway**.
2. It does whatever is missing, in order, and says what it is doing:
   - **Visual Studio Build Tools 2022**, the C++ compiler, about 8 GB. It installs by itself after one **Yes**.
   - **Unreal Engine 5.5 or later**, through the **Epic Games Launcher**. The window says what to click (sign in, Unreal Engine, Library, + next to Engine Versions, Install) and waits.
   - **City Sample**, from **Fab**: it is free. A page for it opens.
     1. Click **Add to My Library**.
     2. In the launcher, go to Unreal Engine, then Library, then **Fab Library**, then City Sample, then **Create Project**.
     3. Keep the suggested folder and pick your newest engine version.

     It is about 100 GB and can take hours. The window finds it when it is there, and waits for the download to finish. If you already have City Sample somewhere else, **drag its `.uproject` onto `SunsetCity.bat`**.

     With more than one City Sample on the PC (an older one for an earlier Unreal, say), it uses the newest: the one made for the newest Unreal. The window says where the others are. To use another one, drag its `.uproject` onto Sunset City: that one is used from then on. The first start in a City Sample it has not run before opens in a window with the engine's log beside it, while the shaders are prepared.

     With more than one Unreal on the PC, it uses the one City Sample was made for (its `.uproject` names it, like 5.9), else the newest. It looks in the launcher's list, the registry, and the `UE_*` folders in `Program Files\Epic Games` (on every drive), in an `Epic Games` folder at the top of a drive, and next to any engine it knows of. If it still picks the wrong one, **drag the engine's folder** (like `C:\Program Files\Epic Games\UE_5.9`) **onto Sunset City**: that one is used from then on. The window and the report list every engine it found.
   - **The plugin**: it copies `SunsetCityGame` into City Sample's `Plugins` folder and switches it on in the `.uproject` (keeping a copy of the original as `.uproject.before-sunset-city`). It also switches ray tracing on in `Config/DefaultEngine.ini`; it says which settings changed.
   - **The interiors**: about 350 MB of models and textures from **Poly Haven** (all CC0: free for anything, nothing to sign or accept), each checked against its size and checksum. Then the editor imports them into City Sample once, without opening a window: **10 to 30 minutes** the first time, nothing after that unless the rooms change. It writes what it made to `Saved\SunsetCityInteriors.txt` in the project. If this step fails, the game still starts, without the rooms.
   - **The build** (`CitySampleEditor` with the plugin): 10 to 40 minutes the first time. After that it only rebuilds when the plugin changes. If Windows runs out of memory for the compiler (error C3859, "the paging file is too small"), which can happen with many files compiling at once, it builds the rest again two at a time, by putting a `BuildConfiguration.xml` in City Sample's `Saved\UnrealBuildTool` folder (City Sample's builds only; delete it to go back to the usual). If even that runs out, it says how to let Windows make the paging file bigger.
   - **Gun models and animations**, copied from Epic's free **Lyra Starter Game** if it is on the PC (see *Gun models and animations* below: without it the game builds its own gun models).
   - **A checkup**: what the game has (Lyra's models and animations, the rooms) and what your last game said about them (City Sample's `Saved\Logs`). It is kept in `C:\SunsetCity\checkup.txt`; **if anything is missing, the window says what in yellow and puts the details in `Sunset City - send this to Claude.txt` on the desktop** (and on the clipboard) to paste into the chat. The game says the same on screen a few seconds after it starts.
   - A **"Sunset City"** icon on the desktop.
   - **The game**: City Sample's small city with the game on top, full screen. **The first start compiles City Sample's shaders and can take an hour or more**, looking stuck. After that it starts in a minute or two.
3. **After that:** the desktop icon fetches any new version of the plugin, rebuilds if it changed, and starts the game.
4. The window, and the game's first screen, say which **version** of Sunset City was built (`Saved\SunsetCityVersion.txt`), so an old build is easy to spot; the checkup also says if the last game was an older one, or did not run Sunset City's part at all.
5. **If a step fails**, everything needed to fix it (the step, the error lines, the end of the build log, the engine and project) goes into **`Sunset City - send this to Claude.txt` on the desktop** and onto the clipboard. Paste it into the chat. When the fix is in, double-click again and it carries on. (Each run first moves the last run's file to `C:\SunsetCity\last report.txt`, so the one on the desktop is always from the newest run.)

Options (on `SunsetCity.bat` or the script):

| Option | What it does |
|---|---|
| `-Big` | The big city. |
| `-Rebuild` | Builds even if nothing changed. |
| `-NoPlay` | Sets up without starting the game. |
| `-Project <path>` | Uses a City Sample the script does not find. |

Everything of the script's own goes in `C:\SunsetCity`: `state.json`, `build.log`, `interiors.log`, `checkup.txt` and the downloaded plugin.

### Gun models and animations (Lyra)

City Sample has no guns or armed animations, so they come from Epic's free **Lyra Starter Game** (about 10 GB). The script copies what the game needs out of it (the pistol, rifle and shotgun models, the mannequin, and the fire, reload, aim, idle and jog animations) into City Sample. To get it:

1. In the **Epic Games Launcher**: **Unreal Engine**, **Library**, **Fab Library** (search for *Lyra Starter Game*; if it is not there, add it from Fab first: it is free).
2. **Create Project**: put it in the **same folder City Sample is in** (for example `C:\UnrealProjects`), with the same engine version. No need to open it.
3. Double-click **Sunset City** again: it finds it (next to City Sample, in `Documents\Unreal Projects`, in a folder named *Unreal*, *Projects*, *Epic* or *Games* at the top of a drive, among the projects Unreal has opened, or anywhere in the first five folder levels of a drive, under any project name) and copies the files in. If it still says Lyra was not found, **drag Lyra's `.uproject` file onto the Sunset City icon**: it is remembered from then on.

It picks each file by what it is as well as by its name (a gun must be a skeletal mesh, not one of Lyra's blueprints with a similar name), and lists them in `Saved\SunsetCityLyra.txt` in the City Sample folder. The game logs each one as it loads it (`Sunset City: Lyra ...` in `Saved\Logs\CitySample.log`), and the checkup puts those lines in the desktop file.

### Moves

Every move on you is a text file in the plugin's `Moves` folder: which way each part of the body points (the hips, chest, head, arms, hands, legs and feet), frame by frame. Some were made from phone videos of someone doing them, the rest from key poses written out by hand.

**From key poses** (`tools/make_moves.py`, with `tools/make_moves_book.py` holding the moves themselves): each move is a few key poses (where the hands, the feet and the weapon are, which way the hips, chest and head turn) and how long each takes. The script reaches each hand and foot to its spot with the arm or leg bent naturally, eases from one key to the next, and writes the file. It says if a hand or foot falls short of where it was put. These are its moves:

| Moves | What they are |
|---|---|
| `Punch_Jab`, `Punch_Cross`, `Punch_HookLeft`, `Punch_Uppercut`, `Punch_Body`, `Punch_OneTwo` | Punches from a boxer's stance (left mouse with your fists; also the gym's punch bag), with the hips and the back foot turning into them. |
| `Kick_Roundhouse`, `Kick_Side`, `Kick_Low`, `Kick_Push` | Kicks (Q), the hands kept up by the chin. |
| `Stab_Thrust`, `Stab_Slash`, `Stab_Backhand`, `Stab_Overhead` | The knife. |
| `Hold_Pistol`, `Hold_SMG`, `Hold_Shotgun`, `Hold_Rocket`, `Hold_Knife`, `Hold_Fists` | Each weapon held: low and ready while you walk, raised where the camera looks while you aim (right mouse) or shoot. The pistol is held two-handed when aimed; the submachine gun, the shotgun (at port arms) and the launcher (on the shoulder when aimed) in both hands all the time. The fists go up into a guard while you aim. |
| `Hold_HostagePistol`, `Hold_HostageKnife`, `Hold_HostageHands` | Someone held as a shield: the left arm round their neck, the pistol or knife in the right hand. |
| `EquipPistol_Draw`, `EquipRifle_Sling`, `EquipShotgun_Back`, `EquipRocket_Back`, `EquipKnife_Draw` | Each weapon drawn: from the hip, the sling, over the back, the belt. |
| `ReloadPistol_Mag`, `ReloadRifle_Mag`, `ReloadShotgun_Shells`, `ReloadRocket_Tube` | Each gun reloaded, played as long as that gun's reload takes: magazines out and in, three shells and the pump, a rocket into the tube. |
| `FireShotgun_Pump`, `FireRocket_Blast` | The shotgun's pump after each shot, the launcher's kick. (The pistol and submachine gun kick in the hand.) |
| `Throw_Overhand`, `Throw_Lob`, `Throw_Under` | A grenade thrown with the left hand. |
| `Hit_Chest`, `Hit_Head`, `Hit_Gut`, `Hit_Left`, `Hit_Right` | Flinches when you are hurt: the chest and head only, so a gun stays where it is aimed. An officer hit flinches where the shot landed. |
| `Idle_Stand`, `Walk_Street`, `Run_Jog` | How the police officers, the clerks and the teller stand, walk and run: cycles that go round (the last frame is the first), the walk and the run played at the speed they move so their feet do not slide, turned to a side or played backwards when they step sideways or back. |
| `Idle_Counter`, `HandsUp_Scared` | A clerk or teller at the till, leaning on the counter now and then; hands up, trembling, while the till is emptied. |

**From animation clips** (`tools/clip_to_move.py`): motion-captured clips from the animation library of Higgsfield's 3D rigging, put on a plain figure made for it. The tool takes any rigged figure's `.glb` with an animation in it, keeps only which way each part of the body points (nothing of the figure), and writes a move file that fits any character.

| Moves | What they are |
|---|---|
| `Punch_JabGuard`, `Punch_LeadHook`, `Punch_Rising`, `Punch_Elbow`, `Punch_Combo` | A jab, a hook, an uppercut, an elbow, and several punches one after another, each of which lands. Picked among with the ones above. |
| `Kick_High`, `Kick_Spin`, `Kick_Spartan`, `Kick_StepKnee` | A high kick, a jumping kick spinning right round, a front kick with the sole, a step in and a knee. |
| `Leap_Up`, `Leap_Run` | Jumping: from standing, and on the run. A gun stays up while you do. |
| `Vault_Over` | Over something low, a hand on it, or up onto it if it is wide: anything from knee to chest high with room to land beyond. |
| `Roll_Front`, `Dive_Roll` | Away from trouble: jump while you aim (or duck) and move, and you roll; at a run, you dive into it. You are half as likely to be hit while it lasts. |
| `Run_Shoot`, `Walk_Shoot` | The legs of someone running or walking with a gun up, turned whichever way you go: while you aim and move. |
| `EquipPistol_QuickDraw` | The pistol snatched from the hip. |
| `Run_Sprint` | Running flat out (with a gun out too, but not while aiming); the police run like that when they are after you. |

A punch, a kick or the knife hurts when the fist, the foot or the blade gets there, not when the button is pressed: the game works out when from how far forward it reaches, or the file says (`blows`).

**From videos** (`tools/video_to_move.py`): it finds the body in each frame with Google's MediaPipe pose tracker and keeps only which way each part points. Nothing of the picture is kept, and the frames it reads are deleted as it goes.

| Moves | What they are |
|---|---|
| `Kick_Front`, `Kick_Front2`, `Kick_Knee` | Kicks, picked among with the ones above. |
| `Punch_Hook` | A punch, picked among with the ones above. |
| `Stab_Lunge` | The knife: a step in and a lunge. |
| `PistolAim` | A gun held by one hand, for a gun with no hold of its own. |
| `Jump`, `SpinKick_1`, `SpinKick_2` | Kept but not used: the jumps now come from the clips above, and the spinning kicks lean over too far in places (the person was half out of the picture). |

The part of a name before `_` says what it is for: there is a choice of moves for `Kick`, `Punch` and `Stab` (not the same one twice running), so another kick only needs to be called `Kick_Something`. Names the game asks for: `Kick`, `Punch`, `Stab`, `Throw`, `Hit`, `EquipPistol`, `EquipRifle`, `EquipShotgun`, `EquipRocket`, `EquipKnife`, `ReloadPistol`, `ReloadRifle`, `ReloadShotgun`, `ReloadRocket`, `FireShotgun`, `FireRocket`, and the holds above by their full names (`RifleAim` and `PistolAim` stand in for a gun without one).

How it plays: while a move plays or a weapon is out, your character's animation is Sunset City's own (`SunsetCityBodyAnim`). City Sample's animation keeps running underneath on a hidden copy of the body, so you still walk and run as before, and each move turns your character's own bones to point the way the move says. That is worked out from where the joints are, not from how the bones were set up, so the same move fits any of City Sample's people. A whole-body move (a punch, a kick, the knife) turns you to where the camera looks and keeps you standing until it is done; a draw, a reload, a shot or a throw moves only the upper body, so you can walk while it plays. The gun is put in your hand from the hand itself, the barrel along the knuckles, and the left hand is then reached onto the gun wherever the aim and the kick of the shot have put it (the arm bent to fit your character's own arm), except while a move has the arms. A new weapon's hold blends in over a quarter of a second. Lyra is no longer needed for any of this: its animations were made for Lyra's mannequin, and on City Sample's people they twisted the arms.

A move file's lines: `move` (its name), `fps`, `mode` (`full` the whole body, `upper` the spine, head and arms over walking, `torso` the spine and head only, `hold` a weapon held: the first frame aimed, the second low and ready), `aim` (0 to 1: how far it turns to where the camera looks; a hold 1 unless it says), `ready` (a hold's ready frame: `right` the right arm only, `arms` both arms, `none` nothing, shown only while aiming), `lefthand` (where the left hand holds the gun: the palm's spot, then which way its knuckles and its index finger's side point, in the gun's own frame, x along the barrel, y right, z up, from the right palm), `loop` and `stride` (a walk or a run: it goes round, and how far the body goes in one time round, in leg lengths), `travel` (a roll: how far forward it has gone at each frame, in leg lengths), `blows` (when each blow lands, in seconds), `frames`, `parts`, then one `f` line per frame.

To change a made move or add one: edit `tools/make_moves_book.py` and run `python unreal/tools/make_moves.py` (it writes every move into the `Moves` folder; `--check` only says whether the files are up to date, as the tests do). `python unreal/tools/preview_moves.py some_folder Punch_Jab Hold_SMG` draws them as stick figures on a made-up body (needs g++ and `pip install matplotlib pillow`): a sheet of frames from the side (a hold from the front, the side and behind), and a GIF of each, the left hand's spot on the gun in green.

To film more: the whole body in the picture all the time, side-on or at an angle rather than straight at the camera, plain light, one move per video with a still moment before and after. Then, with Python, `pip install mediapipe numpy pillow` and ffmpeg: `python unreal\tools\video_to_move.py my_video.mov Kick_Low --from 1.2 --to 2.4 --preview kick.gif` (the times are where the move starts and ends; the GIF is a stick figure to check it by).

## In the game

| | Keys (the defaults) |
|---|---|
| Walk, look, drive | City Sample's own: WASD or the left stick, the mouse or the right stick, **C** in and out of a car, **X** the drone |
| Shoot / aim | **Left mouse** / **right mouse** (R2 / L2) |
| Reload, kick, grenade | **R**, **Q**, **G** (Square, Circle, R1) |
| Weapons | **1**-**5**, **0**; mouse wheel (d-pad left / right) |
| Duck, hostage | **Left Ctrl**, **T** (R3, d-pad down) |
| Jump, climb over something low; aiming on the move, roll | **Space** (Cross) |
| At a building: go in (fists) or hold it up (a gun out); inside: use what you are standing at | **E** facing its door (d-pad up) |
| Jobs and the taxi, waypoint, radio, PEOPLE | **J**, **B**, **N**, **P** (no controller buttons to start with: give them some in SETTINGS) |
| Graphics preset | **F10** or **9** (or in SETTINGS) |
| The keys | **F1** or **H** |
| **SETTINGS** (the graphics, and changing any key) | **M** (or F2), or hold **Create** on the controller for a second; **M** again closes it |

### People

City Sample's people in the street are each built of parts: a body, and on it clothes, shoes, a face and hair. While you are on foot outside, every second or so the game copies how the two nearest people it has not looked at lately look: copies of their parts and of the colours the game gave them, not put in the world. Each different person is kept once, up to 48, named in a few words from their parts' names (*Short man in a jacket and jeans*, or *Person 7* when the names say nothing). The log says each one (`Sunset City: a look kept`).

- **PEOPLE** (**P**): *Become the person you are looking at* copies whoever is in the middle of the screen (up to 40 m away) and puts their look on you; or pick anyone already seen. Your own parts are hidden and theirs follow your body, so you walk, run, fight and hold guns as before. *Back to how you were* takes it off. The look you wear is written to `Saved\SunsetCityLook.txt` in the City Sample folder and put on again when the next game starts (an asset that is gone by then is left off).
- **The police on foot, the shop clerks and the bank's teller** each wear one of those looks at random, so no two are alike: the officers' clothes navy, a clerk's red, the teller's a dark suit (where a material has a colour to set). They move by Sunset City's own moves (`Idle_Stand`, `Walk_Street`, `Run_Jog`, `Hold_Pistol`, `Idle_Counter`, `HandsUp_Scared`, the `Hit_` flinches), so they need nothing of Lyra's. Their pistol is the game's own model, and their shots come out of its muzzle.
- Someone whose body the moves do not fit (the log says so) can still be worn by you, but is not used for the police or the clerks. Until someone who fits has been seen, there are no officers on foot (only the cars) and no one behind the counter (it works the same). Walk down a busy street first.

### Out of the city

**J**, then a taxi. On foot, outside, with no police after you and no job under way: the screen goes dark while the town is loaded and built (the first time, Unreal also gets its materials ready, which can take a minute or two), and you get out there. The way back, from the same menu, is free and puts you where you got in.

| Town | What is there |
|---|---|
| **Palmera Key** ($40) | An island: hotels and shops in pastel colours along a sea road, a promenade with palms, a wide beach (parasols, sunbeds, towels, volleyball, lifeguards' huts), and a wooden pier with stalls, a hall with a diner and a shop, and a big wheel turning at its end. Behind them a back street and houses with gardens. You can wade in up to your chest; out of your depth, or off the pier, you swim back. The surf is heard. |
| **Coyote Wells** ($60) | A desert town on a highway: a gas station, a diner, a motel with a pool, a wooden main street, a water tower, a wind pump, cactus and red rock all round. The wind is heard. |

Every building there has a door, with the place that belongs behind it: every kind of room in the table below is in both towns, so there is as much to rob or to buy. People walk about with the looks of those you have seen in the city's streets (so walk down a city street first), and the police come if you give them cause. Busted or wasted out there, you are let out in the city.

They are designed in `tools/interiors/areas.mjs` and only in the world while you are in one. `sc.TownPeople` sets how many people walk about.

### Inside

City Sample's buildings are shells: their doors do not open and there is nothing behind them. So as you go about, wherever a wall by the street is flat enough, Sunset City puts a **front** on it: a shop window with a door, an awning and a sign, a bank's columns, a diner, a jeweller's, a liquor store, an office's glass, an apartment house's steps, a house's porch, a gym, a garage's shutter. What is behind the door is what the front says it is. What a front is comes from what the building's own parts are called when they say (a name with *bank* in it makes a bank, *garage* a garage, *deli* or *store* a shop: `SunsetCityPlaces.h`), else it is one of the kinds the neighbourhood (250 m round) has none of yet, a bank first, and after that from a mix that makes sense along a street. They are kept in `Saved\SunsetCityDoors.txt`, so a street stays as you left it.

Walk up to a door on foot and press **E** (the bottom of the screen says what it is). You step up to it, put a hand on it, it swings open with the room showing beyond, and you walk through, the camera after you. Going out is the same the other way round. **At a wall with no door, E puts one there**, so any building can be gone into; if there is no room for one it says so (a step, a car or a window in the way). If a building has come up as the wrong kind, its for-sale or membership menu has *It is not a ...: say what this place is*, and what you say is kept. Not while the police are after you, or holding a hostage.

People in a room have a soft light of their own from over the camera's shoulder (`sc.FaceLight`, 1; 0 leaves them to the lamps in the ceiling), and the street in a room's windows is a picture taken as you walk up, without its traffic (`sc.Street`).

The first time you go up to a kind of place after the rooms were made, the door can take up to half a minute to open (*Getting the room ready*) while Unreal readies its materials for the graphics card. A part whose material did not come in is painted the colour of its wall or floor instead, and the checkup says so. `sc.DoorView 0` in the console swaps the live view through an opening door for a plain glow, and `sc.Fronts` is how many fronts are up at once round you (32; 0 for none): both are lighter on a slow graphics card. If the rooms were set up by an older version and there are no fronts yet, the screen fades to go in, as before.

| Room | What you can do |
|---|---|
| **Corner shop** | The counter: buy (fists), or hold up the till (a gun out: the clerk puts their hands up, and the police come as for any hold-up). |
| **Apartment** ($25,000) | Yours once bought (one at a time; buying another takes its place). The bed: sleep, for full health, and the game is saved. The fridge: some health back. After the cells or the hospital you are let out at its door. **H** on the radar. |
| **Boxing gym** ($1,500, for every gym) | The heavy bags, the speed bag and the weights: five seconds of training is one level of strength, up to ten, once a minute. Each level makes punches and kicks 8% harder. |
| **Garage** ($15,000) | Get out of a car by its door and go in, and the car is kept inside (one car). The space by the car: drive it back out. **G** on the radar. |
| **Bank** | Walk in, with or without a gun out. The teller's open window: with no gun, the teller only talks; with a gun out, hold up the bank: twelve seconds at the window (the alarm goes off after two), $8,000 to $25,000, three stars. Each bank once every ten minutes. |
| **Liquor store** | The counter: buy (fists), or hold up the till (a gun out). |
| **Diner** | The till: a hot meal for $15, some health back; with a gun out, hold it up. |
| **Jeweller's** | Five glass cases, $1,500 to $4,800 each. Smashing the first sets off the alarm: two stars at once, so decide how many are worth staying for. |
| **Office** | Desks and a cabinet to go through, and a safe: nine seconds at the dial, $4,500 to $13,000. A silent alarm nearly always goes off when a safe opens, and now and then for a drawer. |
| **Someone's house** | Break in and take what is worth taking; there is a safe here too. A neighbour may call the police. |

A place that has been robbed is as it was again ten minutes later. What you own, the gym membership and your strength are kept between games.

**If the rooms are missing** (E at a door opens the shop's menu instead, or the street is there instead of a room): double-click Sunset City and send the desktop file the checkup writes (it has what `Saved\SunsetCityInteriors.txt` and `C:\SunsetCity\interiors.log` say). If the editor could not make them, the script does not spend another half hour trying with the same files: it tries again when a fix comes (or with `-Rebuild`).

**SETTINGS (M)** pauses the game and is one page. **Graphics** (Fast, PS5, Ultra, Cinematic: left and right change it), the names of the controller's buttons (PlayStation or Xbox), then each of the game's actions with its key and its controller button: pick one with up and down (the arrows or the d-pad), press Enter or Cross, then press a key or a button, and it goes where it belongs (a key under KEY, a button under CONTROLLER; a key or button another action had is taken from it). Then *City Sample's own controls* (walking, driving, the car door, the drone, read from its input mapping contexts) on a page of their own, *Put everything back as it came*, and *Done*. M or Circle closes it (Backspace or Circle goes back from City Sample's page; M and F2 cannot be given to anything else). Everything is saved in `Saved\Config\Windows\GameUserSettings.ini` (section `[SunsetCity.Controls]`). City Sample's own are changed in memory while the game runs, made again each time it starts, and taken back out when it stops, so City Sample's files are never changed.

**A PS5 (or PS4) controller:** plug it in by USB, or pair it with Windows by Bluetooth (Settings, Bluetooth & devices, Add device; hold Create and the PS button until the light flashes), and play: the game reads it itself. Unreal on Windows only hears Xbox (XInput) controllers, so the game's plugin reads a PS5 DualSense, DualSense Edge or PS4 DualShock 4 straight from Windows (`SunsetCityPadHid.cpp`: its sticks, triggers, d-pad and every button, the same report layouts SDL and Linux read) and hands them to Unreal as an ordinary controller, so City Sample's own controls and SETTINGS work as they do with an Xbox controller; the vibration goes back to its motors. The light bar shows how things stand: sunset orange, warm white in a room, a slow red pulse when you are badly hurt, and red and blue flashes while the police want you (dimmer while none of them can see you); the five little lights under the touchpad count your stars. A PS5 controller's **adaptive triggers** push back like what is in your hands: R2 clicks like a pistol's trigger, buzzes for the submachine gun and is a heavy pull for the shotgun and the rocket launcher (slack while reloading or out of rounds); L2 gives a little when you aim a gun; in a car both are light pedals, the brake firmer. In menus, paused and in the cells they are plain, and they are put back to plain when the game closes (if the game crashes, switch the controller off and on). The reports are the ones Linux's own driver sends (`SunsetCityPadHid.cpp`, checked byte by byte by `Tests/cpp/pad_test.cpp`), but this part has not yet been felt on a real controller. It looks for the controller every three seconds, so it can be plugged in at any time, and the game says "Controller: PS5 controller connected (USB)" (or gone) at the bottom of the screen. The touchpad's click works as Create. Pick PlayStation on the first line of SETTINGS to see the buttons by their PlayStation names.

**Towards a PS5 build.** What is already done with a PS5 in mind: every part of the game can be played with the controller alone (SETTINGS, the shop, the jobs, the custody screen); the buttons can be shown by their PlayStation names; the HUD keeps inside the TV's safe area (Unreal's `r.DebugSafeZone.TitleRatio`, or what the console reports, moves it in from the edges); the picture is drawn from a set number of lines and brought up to the screen by TSR, the way console games hold their frame rate; and off Windows the light bar and triggers go to Unreal's own controller code (its light-colour and trigger "device properties", which the PS5's own input code takes), so nothing of the controller part needs Windows. What only Sony and Epic can give: a PS5 build needs Sony's development kit, SDK and a licence (register as a developer at PlayStation Partners, partners.playstation.net, and sign the agreements; Sony lends dev and test kits to new partners), and then Epic's PS5 support for Unreal, which Epic gives to approved PlayStation developers. Until then the plugin is allowed on Windows only (`"PlatformAllowList": [ "Win64" ]` in `SunsetCityGame.uplugin`): add `"PS5"` there once you have it. On a dev kit, expect to set the graphics for the console (Fast is the place to start: ray-traced hit lighting and MegaLights are PC settings), and to package the game rather than run it in the editor.

If DS4Windows or Steam is already passing the controller on as an Xbox controller (or an Xbox controller is plugged in), the game reads that one instead and leaves the PS controller alone, so nothing is pressed twice; you no longer need either. (If DS4Windows is set to *hide* the controller, close DS4Windows, or the game cannot see it.) The checkup (`C:\SunsetCity\checkup.txt`) shows what the game found, in its "Sunset City: controller:" lines.

(Built and tested here without Windows or a controller: the report reading against the layouts above, the Windows part compiled and linked with MinGW against Windows' own headers, and the Unreal side compiled against stand-ins for Unreal's headers. The first real test is your controller.)

Console commands (open the console with `` ` ``):

| Command | What it does |
|---|---|
| `sc.Wanted 3` | Sets the stars. |
| `sc.Money 5000` | Adds money. |
| `sc.MaxCops 6` | The most police cars at once. |
| `sc.MaxOfficers 8` | The most police officers on foot at once (0: none). |
| `sc.Looks 0` | No more looks copied from the street (the ones already copied stay). |
| `sc.TownPeople 16` | How many people walk about in the towns outside the city (10 unless you say; 0 to 24). |
| `sc.Rumble 0` | No controller vibration. |
| `sc.GunSkins 0` | Lyra's gun models as Lyra made them, not in Sunset City's skins (from the next change of weapon). |
| `sc.GunModel 0` | No weapon shown in your hand. |
| `sc.PoliceCar /Game/Some/Folder/BP_Car.BP_Car_C` | Picks a different police car. |
| `sc.Enable 0` | Plain City Sample. |
| `sc.AnyMap 1` | Starts the game on other maps too. |

## By hand

1. Get City Sample from Fab into a project, as above.
2. Copy `Plugins/SunsetCityGame` into the project's `Plugins` folder.
3. Open the `.uproject`. Say yes to building the missing module, or build `CitySampleEditor` in Visual Studio.
4. Play `Small_City_LVL`, in the editor or with `UnrealEditor.exe CitySample.uproject /Game/Map/Small_City_LVL -game`.

For the ray-traced presets, check that **Project Settings > Rendering** has **Support Hardware Ray Tracing** and **Use Hardware Ray Tracing when available** on.

## The files

| File | What it is |
|---|---|
| `SunsetCity.bat` | The one file to download. It fetches `tools/SunsetCity.ps1` fresh each time and runs it. |
| `tools/SunsetCity.ps1` | The one-click script, for Windows PowerShell 5.1. |
| `Plugins/SunsetCityGame` | The plugin. `files.txt` lists its files for the script to download. |
| `SunsetCitySubsystem` | Starts the game on City Sample's cities. |
| `SunsetCityDirector` | The game: player, wanted level, police cars, hold-ups, the custody and hospital screen, what is kept between games. |
| `SunsetCityOfficers` | The police on foot. |
| `SunsetCityPeople`, `SunsetCityLookText.h` | People's looks: copied from the crowd, worn by the officers, the clerks and the teller (with Sunset City's own animation for them, `USunsetPersonAnim` in `SunsetCityBodyAnim`) and by you (PEOPLE), and kept as text in `Saved\SunsetCityLook.txt` (plain C++). |
| `SunsetCityCombat` | The weapons, people who are hurt or fight back, grenades, rockets, hostages. |
| `SunsetCityGuns`, `SunsetCityGunMesh.h` | The weapon in your hand: each one's model built as a mesh (the rocket launcher always; Unreal's procedural mesh component) and its skin, a material made as the game runs (camouflage, wood grain, worn edges), on Lyra's models too. The models are plain C++. |
| `SunsetCityLyra`, `SunsetCityArmedAnim` | Lyra's gun models and animations, and their animation while a gun is in hand. |
| `SunsetCityBody`, `SunsetCityBodyAnim`, `SunsetCityMoves.h` | Sunset City's moves on you: which one plays when, your animation while one plays or a gun is out (City Sample's own underneath), and the arithmetic that turns a skeleton's bones to a move (plain C++). |
| `Plugins/SunsetCityGame/Moves` | The moves, one text file each (see *Moves*). |
| `tools/video_to_move.py` | Makes a move from a video. |
| `tools/clip_to_move.py` | Makes a move from an animation clip (a rigged figure's `.glb`). |
| `tools/make_moves.py`, `tools/make_moves_book.py`, `tools/preview_moves.py` | Make the moves from key poses, and draw them as stick figures to check them by. |
| `SunsetCityBinds` | SETTINGS (M): the graphics and the changeable controls. |
| `SunsetCityInteriors`, `SunsetCityRooms.h` | The rooms: what a building is (`SunsetCityPlaces.h`, from its parts' names, or what you said), building a room from `SunsetCityInteriorData.h`, the clerk and the teller, buying, sleeping, training, the kept car. |
| `SunsetCityDoors`, `SunsetCityDoorPath.h` | The fronts on the city's buildings, and walking through a door: finding a wall for one, the leaf, the view through it, your walk and the camera's (`SunsetCityDoorPath.h`, plain C++). |
| `SunsetCityRobbery` | The jeweller's cases, the desks and safes, and what goes from a house. |
| `SunsetCityAreas`, `SunsetCityAreaData.h` | The two towns outside the city: the taxi, building a town from the data, the people walking about in it, the sea. |
| `Plugins/SunsetCityGame/Interiors` | `downloads.txt` (the Poly Haven files, with sizes and checksums), `interiors.json` (each room's walls and floors and the models in it) and `sunset_interiors.py`, the editor import the script runs. |
| `tools/interiors` | Where the rooms are designed: `rooms.mjs` and `rooms2.mjs` (every room and front, light and thing in them; `rooms.mjs` writes `interiors.json`, `SunsetCityInteriorData.h` and `SunsetCityAreaData.h`), `areas.mjs` and `areakit.mjs` (the two towns), `catalog.mjs` (finds the files on Poly Haven) and `preview.mjs` (draws the rooms in a browser, to look at them without Unreal). |
| `SunsetCityStreet` | The shop menu, jobs, the radar and waypoint, controller vibration. |
| `SunsetCityRadio` | The car radio's music, made by code. |
| `SunsetCityGraphics` | The presets and the look. |
| `SunsetCityHud` | The HUD (Slate). |
| `SunsetCitySynth` | The siren and gunshots, made by code. |
| `Tests/oneclick-tests.ps1` | The script's tests. |
| `Tests/cpp` | The radio's music, the PS controller's reports, the moves, the weapons' models and what a building is, compiled and run without Unreal (stand-in headers where Unreal's are needed), for `tests/unrealcode.mjs`. |

The script's tests are `powershell -File unreal\Tests\oneclick-tests.ps1` on Windows. On a made-up City Sample folder they check:

- finding City Sample;
- the ray-tracing settings (set once, inside the right section, other settings kept, a second run changes nothing);
- the `.uproject` (plugin added once, the rest kept, the original copied);
- the plugin's files (`files.txt` matches the folder, old source and moves removed, what was built kept);
- the interiors' list of files (only Poly Haven files, each with a size and checksum; a file from anywhere else, or a name that leaves its folder, is refused before anything is downloaded);
- with a stand-in engine, the whole run: it builds once, does not build again when nothing changed, builds again when the DLL is gone, and a failed build leaves the report with the compiler's error in it.

Without Unreal, `node tests/unrealcode.mjs` (part of `npm test`) checks the plugin's C++ in these ways:

- No local, parameter or loop variable in a member function has the name of one of its class's members. Unreal's build treats that as an error, and it is the mistake most likely to slip into code that is never compiled here.
- Each `.cpp` includes the header of every Unreal class it uses whole (calls through, casts to, spawns). Unreal compiles a changed file on its own, so a class only forward-declared in a header stops the build there.
- The radio's code is compiled with warnings as errors against stand-in headers, and each station is played for a minute and a half: never silent for long, never past full scale, and quiet when off.
- The weapons' models (`SunsetCityGunMesh.h`) are compiled and checked: every part is a closed mesh facing outwards, each weapon is held by its grip, shoots from the end of its barrel, and has a skin of its own; the rocket launcher is a tube with a rocket in it.
- What a building is (`SunsetCityPlaces.h`) is compiled and checked: a bank's parts make a bank and a garage's a garage, names that say nothing (or say two kinds as much) leave it to the player, a word inside another (*embankment*, *atmosphere*) does not count, and the WHAT IS THIS PLACE? menu has every kind once, the guess first.
- Holding a steady frame rate (`SunsetCitySteady.h`) is compiled with warnings as errors and played on made-up games, fast, slow and in between: steps come off only when it is too slow, no more than it takes, and the picture does not keep changing.
- Walking through a door (`SunsetCityDoorPath.h`) is compiled with warnings as errors and walked, in and out: the leaf is clear of you before you reach it, you never go through it or the frame, and the camera follows through the doorway and never backwards.
- The moves' arithmetic (`SunsetCityMoves.h`) is compiled with warnings as errors and poses a made-up skeleton, its bones' own axes turned at random: each part points where the move says (arms, legs, hands, the chest half-turned when aiming), a foot stays on the floor, the left hand reaches its spot on the gun, and every move in the `Moves` folder is read and posed without a joint lost or a bone stretched. Every weapon has its hold, draw and reload, the game asks for each move by a name that is there, and the made moves are what `make_moves.py` makes now.

`node tests/interiors.mjs` checks the interiors: the import's geometry (its own self-test, in plain Python), that `interiors.json` and `SunsetCityInteriorData.h` are what `rooms.mjs` makes, that every model and texture is in `downloads.txt` and nothing else is, that each room has a floor, a way out, lights, and somewhere to stand that is not inside the furniture, that the game handles every spot in the rooms, that everything that can be robbed is there to be seen and goes when it is taken, that each front has a door of its own with nothing else across the doorway, and that the generated header compiles.

`node tests/towns.mjs` checks the two towns: a walker goes out from where the taxi stops, over the ground, the slopes and the steps, and must get to every door and never out of the town; the rounds people walk go through nothing; the parked cars have room; every kind of room is in each town; every model is one that is made or downloaded.

The rest of the C++ is only compiled on your PC.

Sources for City Sample:

- [City Sample on Fab](https://www.fab.com/listings/4898e707-7855-404b-af0e-a505ee690e68)
- [Epic's City Sample documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/city-sample-project-unreal-engine-demonstration)
- [Epic: City Sample gets a major update](https://www.unrealengine.com/learning/city-sample-gets-a-major-update-with-pcg-and-unreal-mcp-workflows)
