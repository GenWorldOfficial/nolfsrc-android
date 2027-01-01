# No One Lives Forever for Android, Windows and Linux

The spy shooter of 2000, running **natively** on Android handhelds and phones,
on 64-bit Windows, and on Linux and the Steam Deck. No emulator, no Wine.

On top of the original game it adds:

- **New movement:** prone, slide, dives in every direction, leaning, a kick, third person
  and bullet time. [More](#movement)
- **Bullets that fly:** you can see them coming, hear them pass, and dodge them.
  [More](#gunfights)
- **Debris:** bullets knock chips, dust, splinters, glass and sparks off what they hit.
- **Online play** between Android, Windows and Linux, with a **tactical** third person
  playlist. [More](#multiplayer)
- **Bots:** up to 15 of them in any multiplayer game you host. [More](#bots)
- **Controller, touch, gyro, keyboard and mouse,** and you can change the bindings.
  [The defaults](#controls)
- Ragdolls, blood, rumble, and a second screen for the AYN Thor.

Played on the **AYN Thor**, the **AYN Odin 3** and **Windows 11**. The Steam Deck is next.
[What has been tested](#what-has-been-tested)

> **This add-on is not made by or supported by Monolith Productions, or any of its
> affiliates and subsidiaries.**
>
> **No game files are included.** You need your own copy of *The Operative: No One
> Lives Forever*, Game of the Year Edition. All rights to the game are reserved to
> their holders: see [Rights](#rights).

**[Download the latest release](https://github.com/GenWorldOfficial/nolfsrc-android/releases/latest)**

| You have | Take this file |
|---|---|
| An Android 13 or newer phone or handheld (64-bit) | `NOLF-Android.apk` |
| Windows 10 or 11 (64-bit) | `NOLF-Windows-Setup.exe` |
| A Steam Deck or a 64-bit Linux PC | `NOLF-Linux-Installer.run` |

## Install

First find **your game folder**: the one your copy of the game is installed in, with
`NOLF.REZ` in it (about 600 MB). Your game folder is only ever copied, never changed.

### Android

1. On your PC, copy your whole game folder to the device: to its storage or SD card,
   at the top, named `NOLF`. (`Download`, `Games` and `ROMs` work too, as long as
   the folder's name has "NOLF" in it.)
2. Download `NOLF-Android.apk` on the device and open it. If Android asks, allow your
   browser or file app to install apps.
3. Start **No One Lives Forever**. It asks once for access to files: press **Open
   settings**, turn the access on, and go back.
4. The game finds the folder and starts. If it does not, press **Choose the folder**
   and show it where the folder is.

To update, install the new APK over the old one. Saves stay in the `NOLF` folder.

A second icon, **NOLF Controller**, shows what your controller sends, lets you choose
the right stick by hand, turns the second screen on and off, and can write the frame
rate over the game (off, unless you turn it on there).
Some launchers show only one icon for each app: then install
`NOLF-Controller.apk` as well, which opens the same screen.

### Windows

1. Run `NOLF-Windows-Setup.exe`. It is not signed, so Windows may show "Windows
   protected your PC": press **More info**, then **Run anyway**.
2. Choose your game folder, then where to install. It needs about 1.1 GB and no
   administrator.
3. Start **No One Lives Forever (unofficial)** from the desktop or the Start menu. Its launcher
   asks how to play, **on your monitor** or **in VR**, and at what resolution.

It needs a graphics driver with OpenGL ES 3 or OpenGL 4.3, which those for any
graphics card of the last ten years or so have.

### Quest 3 by itself (early test)

`NOLF-Quest-VR.apk` is the VR version below, running on the headset: no PC while you play. **It has
never run on a real headset yet**, only in an emulator with a simulated one.

1. Turn on **developer mode** for the headset (in the Meta Horizon app on your phone; it asks for a
   free developer account), and connect it to the PC with a USB cable. Allow the PC in the headset.
2. Install `NOLF-Quest-VR.apk` with [SideQuest](https://sidequestvr.com) (**Install APK file from
   folder**), or with `adb install -r NOLF-Quest-VR.apk`.
3. Start **No One Lives Forever VR** once (App library, **Unknown sources**). It says that the
   game's files are missing. Close it.
4. On the PC, open the headset's storage and copy your whole game folder, named `NOLF`, into
   `Android/data/org.nolf.vr/files`.
5. Start it again. From then on it goes straight into the game.

Uninstalling the app deletes that folder, **saves too**. If you would rather keep the game at the top
of the headset's storage, put `NOLF` there; the app then asks once for access to files.

It aims at 72 pictures a second. If it is too slow, or you want it sharper, make a text file
`quest.txt` in the `NOLF` folder on the headset: `scale 0.8` draws fewer pixels (1 is what the headset
recommends), `hz 90` asks for 90 pictures a second.

If it does not start or stops, send the file `nolf.log` from that folder.

### VR (Windows, early test)

The first three of five steps: the game around you in 3D, and the gun in your hand at its real
size. Its handle lies where the controller's handle is, so aim with its sights, as with a real one.
The grip holds it: let go and it falls to the floor, squeeze again and it is back in your hand
(ammunition and all). Squeeze your other grip at the front of a long gun, or on the hand that holds a
pistol, to steady it with both.

**Either hand will do.** Every gun works the same in your left hand as in your right: that hand's
trigger fires it, and the other hand loads and steadies it.
- **Throw a gun up and catch it** with either hand. Squeeze the grip as it comes past; the controller ticks
  when it is close enough. A trigger that is already pulled when you catch it does not fire.
- **Hand it over:** take hold of the handle with your other hand too, and let go with the first.
- **On the floor?** Pick it up with either hand. Or squeeze an empty hand anywhere, and it comes back to it.

**You fight with your hands:** a punch lands where your fist does and is as hard as you swing it. A
good one makes him stumble, and a hard one while he is still off balance puts him down. Bodies can
be taken by whatever you get hold of, dragged, lifted (better with two hands) and thrown.

**You have a knife:** it is in a sheath on your chest. Squeeze either grip there to draw it. Turn it over with the
trigger to stab downward. A stab stays in him until you pull it out the way it went in, or let go and leave it there.
Draw the edge across a throat, from behind or while you hold him, and he dies without a sound. The head kills too,
the chest is worse than the belly, and arms and legs hurt least. Throw it and it sticks in people, wood and earth.
Wherever it ends up, an empty hand at the sheath has it back.

**You can grab them alive:** squeeze the grip of a free hand anywhere on an enemy and he goes limp. He hangs
from your hand for as long as you hold him, and cannot shoot. Drag him, lift him (better with two hands) or throw
him. A moment after you let go he gets up again and fights on. Knocked down by a kick, he can be picked up
too. If he dies in your hand, you still have him. A fist that is already closed punches him instead. Friends,
civilians and a few of the main characters cannot be grabbed. `VRGrabLimp 0` brings back the older way: hold him by
the wrist or his gun, and pull him over.

**You wear your guns:** a rifle on your back, and a pistol at your right hip. Reach over either shoulder
or to the hip with an empty hand and squeeze the grip to draw; let go of a gun there to put it away. At
first your back has the gun of key 0 (or the nearest rifle you carry) and the hip your first
pistol. After that each keeps the gun you last put there. Anywhere else a gun you let go of falls.

**You can hold a long gun by its front.** With both hands on a rifle, a submachine gun, a sniper
rifle, the grenade launcher, the crossbow or the spear gun, open the hand at the handle: the gun stays in
the other one and goes where it goes. The free hand can pull the magazine out, fetch a new one
at your waist, push it in and work the bolt. Squeeze its grip at the handle to take it back:
the gun stays exactly where it is. Or pull the trigger of the hand at the front, and the handle slides
into that hand, ready to fire with the next pull.

**Each hand can have its own gun,** any gun. In single player:
- Holding one already? Draw another with your free hand, from a hip or over a shoulder. Each trigger fires
  the gun in its own hand.
- A second pistol hangs at your left hip. If you own only one pistol, you get a matching pair.
- Throw them both and catch them crossed over, if you like.
- Holding a rifle by its front? Draw a pistol with your other hand, and the rifle stays where it is.
- With both hands full, touch a gun to the front of your belt to reload it. **Y** drops the left gun's
  magazine or opens a revolver, **B** does it for the right one.

**The menu is on your watch.** Press **Y** and it opens over the watch on your left hand: weapons,
ammunition, objectives, messages, a keyboard, quick save and load. Touch it with the fingertip of
your right hand (or your pistol's muzzle) and drag to scroll, or point at it and pull the trigger. The game slows down
meanwhile. Y or the ✕ closes it. While your left hand holds a gun, Y reloads that gun instead.
The watch itself shows your health and armor.

**You pick things up with your left hand.** Point it at intelligence, a weapon, ammunition or whatever
else lies about, up to three metres away, and press **X**. You need not look, and roughly is good
enough: the controller ticks when there is something. Keep X down and sweep the hand to take one thing
after the other. Doors, switches and people work the same way, if you point right at them. If your
hand points at nothing, X uses what you look at, as before. `VRTakeDot 1` marks what you would take
with a small dot.

**There is no HUD.** Your watch shows health and armor, and the menu on it the ammunition. If you want
the HUD back, press **HUD is off** at the bottom of that menu, or see **Options > Interface**.

**You reload by hand** (said for a gun in your right hand; in your left it is the other way round):

1. Press **B** (for a gun in your left hand, **Y** works too): the magazine slides out and falls. If your left hand is squeezing the pistol, or
   the magazine itself, it comes down in that hand. (The revolver, the grenade launcher and
   the single-shot pistol open instead. The crossbow and the spear gun skip this step.)
2. Put your left hand at your waist and squeeze its grip: there is the new one.
3. Push it into the gun, still squeezing. It slides in and clicks.
4. If the gun was empty, take its slide or bolt with the left grip, pull it back and let go.
   Or press **B** again.

**The revolver** takes a speed loader. Then flick your right hand to the right to shut it (or press **B**).

**The bolt-action rifle** (De Lisle) wants its bolt worked after every shot: take its handle with
the left grip, lift, pull back, push forward, down. Just pulling and pushing will do.

**Slides and bolts are free.** Take one with your left hand whenever you like, on every gun that has one.
Pull it a little to see whether there is a round in the barrel; pull it all the way and that round flies
out, and the next one comes in from the magazine. You do not lose it: it goes back to your pocket. Take
the magazine out and pull once more, and the gun is empty. An empty pistol's slide stays back: pull it
and let go to close it. Cartridges are seen on top of every magazine. **B** also opens a revolver, the
grenade launcher or the single-shot pistol that is still loaded, and shuts it again.

A round in the barrel stays there, so a gun you reload in time needs no step 4. Rounds left in
a magazine you drop are not lost. Dropped magazines stay on the ground for two minutes; change that
with **VR magazine cleanup** under Options, Game (all the way up, they stay until the level ends).
The lasers need no reloading.

1. Connect the headset to the PC with Virtual Desktop (its OpenXR runtime set to
   VDXR) or SteamVR.
2. Start **No One Lives Forever (unofficial)** from the desktop and choose **In VR**.

The launcher's **Resolution** and **Window mode** count for VR too: menus, movies and what the monitor shows
have that size, and each eye at least as many lines (2160 at 3840 x 2160). Choose a lower one if VR runs
slowly. `nolf.log` says what each eye has.

| | Touch controllers |
|---|---|
| Move, turn | left stick, right stick |
| Fire | the trigger of the hand that holds the gun |
| Zoom a scope in | look through it, and pull the left trigger as far as you like |
| Jump | A |
| Pick up, open, talk | point the left hand at it and press X |
| Reload | B |
| Pull the slide or bolt, any time | left grip on it, and pull back |
| Kick | press the right stick |
| Crouch, and up again | pull the right stick down; twice quickly to lie down |
| Slide | run forward, and pull the right stick down |
| Dive, in any direction | run, press A, and pull the right stick down in the air |
| Hold a gun, drop it, take it back | squeeze either grip, let go, squeeze again |
| Throw a gun, and catch it | let go in a swing; squeeze either grip as it comes past |
| Hold the gun with both hands | the other grip, at the front of the gun, or on the hand that holds it (you feel a tick there) |
| Draw a gun, put it away | squeeze either grip over a shoulder or at your right hip; let go there |
| Draw a second gun | the same with your free hand; a second pistol is at your left hip |
| Reload with both hands full | touch the gun to the front of your belt |
| Other ammunition | right stick up |
| Make a fist | squeeze the grip with nothing in that hand |
| Punch | swing a fist at him; with a gun in it, hit him with that |
| Draw the knife, put it away | squeeze either grip at the sheath on your chest; let go there |
| Stab, and pull it out | push it in point first; pull it back the way it went in |
| Slash, cut a throat | swing its edge past him; draw it across his throat, slowly or fast |
| Turn the knife over in your hand | trigger |
| Leave the knife in somebody, take it back | let go while it is in him; squeeze at its handle and pull |
| Throw the knife, have it back | let go in a swing; squeeze a grip at the empty sheath |
| Grab an enemy | squeeze the grip of a free hand anywhere on him; let go in a swing to throw him |
| Take hold of a body, and throw it | squeeze the grip of a free hand on it, and let go in a swing |
| Bullet time | press the left stick |
| Menu on the watch: weapons, objectives, keyboard, quick save | Y |
| Hand a gun over | take hold of its handle with the other hand too, and let go with the first |
| Ride a motorcycle or snowmobile | X to get on and off; right trigger or left stick forward to go, left trigger to brake |
| Leap off it | A; hold the stick left or right to leap to that side |
| Shoot while riding | hold the gun in one hand and a handlebar in the other: the gun's trigger fires, the free hand's trigger is the throttle. With two guns, drive with the stick |
| Steer it | squeeze the grip of one or both hands on the handlebars and turn them, or use either stick |
| Open a door by hand | squeeze the grip of a free hand on it, then push or pull; let go in a swing to slam it |
| Kick a door open | press the right stick |
| Menu | the menu button |
| In menus | point and pull the trigger; B goes back |
| Skip an intro movie | A |

Cut-scenes, motorcycles and snowmobiles are all around you in 3D. Menus hang in the world, and only the
opening movies are on a flat screen. VR keeps
its own settings (`autoexec-vr.cfg`); the normal game's are not touched. The first step
and holding the gun were played on a Quest 3; reloading by hand, punches, taking hold of
bodies and enemies, and the guns you wear were too; holding a long gun with the left hand alone and
the menu on the watch were too. Picking things up with the left hand has been tested with a
simulated headset only so far.

**Options > Controls > Controller** has **Smooth turning** (No: 45 degrees at each push) and
**Turning speed**, **Grip toggles** (squeeze once to drop, once to take),
**Reload by hand** (No: B does it all),
**World size**, if your hands, the guns and the world look too small or large, **Gun tilt**, if the barrel sits too high or low in your hand, and **Steady aim**. If you like
the red dot, `VRAimDot 1` brings it back.

### Steam Deck and Linux

1. On the Steam Deck, hold the power button and choose **Switch to Desktop**. Copy your
   game folder to it (a USB stick or SD card is fine).
2. Download `NOLF-Linux-Installer.run`. Right-click it, **Properties >
   Permissions**, and turn on **Is executable**. Then double-click it and choose
   **Execute**.
3. Choose your game folder. It installs to `Games/NOLF` in your home folder.
4. On the Steam Deck, say yes to **Add it to Steam**, and find it in Gaming Mode under
   **Non-Steam**. If you are not asked: in Steam, **Games > Add a Non-Steam Game**
   and choose No One Lives Forever. Do **not** turn on Proton for it: it is a Linux
   program.

Or in a terminal:

```sh
bash NOLF-Linux-Installer.run --game "/path/to/your/NOLF folder"
```

It needs a system from 2022 or newer (glibc 2.35: SteamOS 3.5, Ubuntu 22.04, Fedora 36,
Debian 12 and up).

### The PlayStation 2 levels

The PlayStation 2 game had levels that the PC never got: three flashbacks to Cate's days as
a thief. StenApp's **Thief** mod brings them to the PC, and every version here plays them.

1. Get `ThiefV1_0.rez` from [ModDB](https://www.moddb.com/mods/thief-mod).
2. Put it into the folder with `NOLF.REZ`: the `NOLF` folder on your Android device or Quest,
   or the folder this game was installed to on Windows and Linux. (On Windows it can also lie
   beside the installer when you run it.)

That is all. The flashbacks come up in three of the missions, and Single player > Custom level
starts them by themselves. Take the file away to play without them.

## Movement

She keeps her gun on what you aim at through all of it.

| Move | How it works |
|---|---|
| **Prone** | Lies down and crawls: under things, harder to see and to hit. |
| **Slide** | Feet first from a run. It ends in a crouch, or lying if you ask for prone in it. |
| **Dive** | Any way you run: forward, back or to a side. She lands on her belly, her back or her side. |
| **On the ground** | She stays as she fell. Aim elsewhere and she rolls over to it, and can shoot from there. Duck crouches, jump stands up. |
| **Lean** | Around corners, left and right, as in Rainbow Six Siege. |
| **Kick** | Knocks enemies off their feet: they go back a little, fall as a ragdoll, and get up again. Bursts doors open, into whoever is behind them. |
| **Third person** | Over the shoulder, and back, at any time. Swap shoulders with a button. She climbs ladders hand over hand. |
| **Bullet time** | The world slows down, you aim at full speed. A meter refills it. |

## Gunfights

**Bullets fly, in single player.** In the original a bullet hits the moment it is fired.
Here yours and the enemies' travel, and hit what is there when they arrive.

- **Dodging:** change direction, dive or slide. Enemies aim ahead of you, so running
  straight on does not help.
- **Bullet time** shows the bullet itself, with a trail of air behind it.
- **What can be hit** is her body as you see it, so lying down, diving or leaning makes her a
  smaller target.
- **Your own bullets** are more than twice as fast as the enemies'. Aim ahead only of those
  who run far away.

**Debris**, in single player and multiplayer, goes by what is hit: chips and dust from stone
and plaster, splinters from wood, shards from glass, sparks from metal, clods from earth and
snow. The pieces bounce, and lie there for about ten seconds.

To change it, put a line like `EnemyBulletSpeed 4000` in `autoexec.cfg` in the game's folder,
while the game is not running:

| Setting | Default | |
|---|---|---|
| `ProjectileBullets` | 1 | 0: bullets hit at once, as in the original |
| `EnemyBulletSpeed` | 5000 | lower is easier to dodge |
| `BulletSpeed` | 12000 | how fast yours are |
| `BulletTimeBullets` | 0.4 | lower: slower still in bullet time |
| `DebrisAmount` | 1 | 0: the original's; 3: the most. Lower it if long bursts slow the game down |

## Updates

When the game starts it looks for a newer version on this project's releases page. If there is
one it asks: **Update now** gets and installs it, **Not now** asks again tomorrow. Android and the
Quest may ask once whether the app may install updates, and once more before they install. An
update that is not signed with this project's key is not taken. To turn it off: Options > Game >
Look for updates. Versions before 1.0.99 do not have this: install one by hand once.

## Multiplayer

Android, Windows, Linux and the Steam Deck build play with each other, and any of them can
host.

- **Host:** Multiplayer > Host, choose the levels and options, Launch.
- **Same network:** Multiplayer > Join LAN > Find servers.
- **Over the internet:** Multiplayer > Join Internet, or Join LAN > Join address with the
  host's address. The host's router must forward UDP port 27888.
- **Everybody needs version 1.0.99 or newer,** the host too. The original game, and the servers
  that run it, cannot be joined, nor can they join.

### Tactical games

**Multiplayer > Host tactical game.** Everybody plays in third person with leaning, prone,
slide, dive and the kick, and sees the others do them. Shots hit the body you see, so who lies
down or leans is a smaller target.

| Game | |
|---|---|
| **Tactical Deathmatch** | Everybody for himself. |
| **Tactical H.A.R.M. vs. UNITY** | Two teams, and the other one's intelligence to photograph. |
| **Tactical Last One Standing** | Rounds, with one life each. |
| **Tactical Team Elimination** | Rounds, with one life each: the last team standing wins. |

The playlist runs all four in turn; **Game type** picks one of them. Who is out watches the
others until the next round. The rounds to win, the time of a round, the weapon to begin with
and the damage by where a shot hits are in **Game options**.

Deathmatch and H.A.R.M. vs. UNITY as the original has them, in first person, are there too.

### VR multiplayer

**Multiplayer > Host VR game** plays the same four kinds of games in turn, for headsets; **Game type**
picks one of them. You see with your own eyes and fight with your own hands: aim, reload, punch, kick
and open doors. The others see your arms move as you move them. Join as any other game; VR games are
marked **[VR]** in the list. People without a headset can join too, in third person, and so can bots.

A gun in each hand, and taking hold of people and bodies, are in single player only. Weapons and
ammunition that lie about are picked up by walking over them.

### The Cassette Runner

A guest from another game. He is locked until a secret code is entered in the main menu. After that, choose **CASSETTE,RUNNER** as the player model under Player setup, or
as the figure of a bot. He moves and is hit as a UNITY agent is, and players with an older version,
or with the original game, see him as one.

He is made from an avatar created with [Ready Player Me](https://readyplayer.me), changed by GenWorldOfficial
(recoloured, dressed anew, simplified and fitted to the game's skeleton). The figure is licensed under
[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/).

### Bots

Up to 15 bots join any game you host, so you can play alone or fill up a match with friends.

- **Set them up:** Multiplayer > Host > Bots, or Escape > Bots during a game you host. How many,
  how good (Easy, Normal, Hard, Acrobat), how often they do each move, and each one's name,
  figure, team and weapon.
- **They fight as players do:** in tactical games they lie down, slide, dive, lean and kick. They
  hear shots and running steps, but not who walks or crouches.
- **They play for their team:** some go for the briefcase, some guard, some follow you. In Team
  Elimination they go in threes and call the others.

They are new and still experimental. On five maps (Cloud City, Zipper, 06Storm, Castle and Protect
the King) they fight and guard, but do not go for the briefcase.

## Controls

These are the defaults.

| | Controller | Keyboard and mouse |
|---|---|---|
| Move, look | left stick, right stick | W A S D, mouse |
| Fire | right trigger | left button, F |
| Zoom | hold left trigger | hold middle button |
| Zoom a scope in, out | bumpers, while zoomed | wheel, while zoomed; N, M |
| Use, search, open | X | right button, E |
| Jump | A | Space |
| Duck | B | C |
| Reload | Y | R |
| Next, previous weapon | right bumper, left bumper | wheel; Shift, ] |
| A weapon by its number | | 1 to 0 |
| Other ammunition | D-pad up | Ctrl |
| Holster | D-pad down | H |
| Light | D-pad left | L |
| **Prone** | duck twice | P, or C twice |
| **Slide** | duck at a run | C at a run |
| **Dive**, any direction | jump at a run, then duck in the air | P at a run, or Space, then C in the air |
| **Lean** left, right | click the left stick, the right stick | Q, G |
| **Kick** | Y, with a full weapon | R, with a full weapon |
| **Bullet time** | D-pad right | V |
| **First / third person** | M1 on the back, or hold D-pad up | B |
| **Swap shoulder** | M2 on the back, or hold D-pad left | Z |
| Objectives | Back | O |
| Inventory | | I |
| Scores; say, say to the team (multiplayer) | | Tab; T, Y |
| Walk or run, always run | how far the stick is pushed | Enter, Caps Lock |
| Turn around | | Backspace |
| Crosshair on, off | | X |
| Menu | Start | Esc |
| Quick save, quick load | | F6, F9 |

### Change them

**Options > Controls > Configure controls** has the actions, for the keyboard, the mouse and the
controller: choose one, then press what it is to be. Prone, the kick, bullet time, both leans,
third person and swapping shoulders can each have a button of their own there. **Weapon
hotkeys** has the number keys, and **Restore defaults** brings back this table.

Only the menu (Esc, Start) and quick save and load (F6, F9) are not in those lists. A config you
bring along keeps the keys you had.

- **Back buttons (AYN Odin):** M1 and M2 take any action. In the Odin's own settings leave
  both on Default: otherwise they press another button.
- **Touch:** put a finger on the screen and the touch controls appear. A controller's
  button puts them away.
- **Gyro (Android):** turning the device aims, always, beside the right stick. Speed and
  an off switch are in Options > Controls > Controller.
- **Hold to zoom:** let go and it zooms out. To have each press be a step, as it was, turn it
  off in Options > Controls > Controller.
- **Gun handling sounds (VR):** how loud guns are when you draw and reload them. Options > Game >
  VR gun handling sounds.
- **Rumble:** shots, hits, the kick, reloads and jumps. Strength, or off, is in Options >
  Controls > Controller.
- **One screen (AYN Odin):** the button at the right edge opens the panel below over the
  game, and closes it. The game goes a little slower behind it. The D-pad moves around in
  it, A picks, B closes it.
- **Keyboard:** the panel's Keyboard page has a full one, to play or type with by touch.
- **Second screen (AYN Thor):** health, armour, weapons, a row of weapon keys, holster,
  objectives, quick save and load, all by touch.

## What is new

**The port**

- The game's own code, compiled for 64-bit ARM and 64-bit PCs. It keeps the original's
  data layouts, so old saved games load.
- An OpenGL ES 3 renderer made for phone graphics chips: 60 frames a second at
  1920x1080 on a Snapdragon 8 Gen 2 (AYN Thor).
- The game's adaptive music, composed as it plays, on a player written for this port:
  the original needed Windows' DirectMusic.
- Sound, movies, saves, wide screens, and text that grows with the screen.

**The game**

- **[Movement](#movement):** prone, slide, dives, leaning, the kick, third person, bullet time.
- **[Gunfights](#gunfights):** bullets that fly and can be dodged, and debris.
- **[Multiplayer](#multiplayer)** between all the versions, tactical games, and [bots](#bots).
- **New gun models,** for all twelve regular guns, from the Walther P38 to the crossbow and the speargun. Public-domain art or made for
  this project; the originals are one switch away.
- **Guns on motorcycles and snowmobiles,** and a leap off them at full speed. Look down and you see the vehicle and Cate's legs on it.
- **Ragdolls:** enemies stagger, hold the wound, grab at walls to stay up, and fall as they were hit. Bodies stay
  ragdolls: shots, explosions and your feet still move them.
- **Blood:** mist, spray and pools. It follows the game's own Gore setting.
- Many of the original's bugs fixed, from [nolfsrc](https://github.com/nolffan/nolfsrc)'s
  modern build ([changelog](https://github.com/GenWorldOfficial/nolfsrc-android/blob/android-port/CHANGELOG.md)).

Any of it can be turned off or tuned:
[the list of settings](https://github.com/GenWorldOfficial/nolfsrc-android/blob/android-port/docs/VARIABLES.md).

## What has been tested

| | |
|---|---|
| **AYN Thor** | Played. Snapdragon 8 Gen 2, Android 13. |
| **AYN Odin 3** | Played. Snapdragon 8 Elite, Android 15. |
| **Windows** | Played on Windows 11, at 120 frames a second. |
| **Steam Deck** | **Not yet: to be tested soon.** |
| Linux | Played on a PC. |
| Multiplayer | Two and three games on one Linux PC. **Not yet between devices.** |
| VR on Windows | Played on a Quest 3 connected to the PC. Picking things up with the left hand, a gun in each hand, guns in the left hand, and throwing and catching them: only with a simulated headset so far. |
| VR multiplayer, doors and steering by hand | Only with a simulated headset, against a second game on the same PC. **Not yet on a real one.** |
| VR on a Quest 3 by itself | **Not yet.** It starts and draws in Android's emulator with a simulated headset. |

**Bots:** 15 of them in several kinds of games, at a steady 60 frames a second on the Odin 3. Not measured
on the Thor yet.

Bullets that fly, debris, bots and hold to zoom are the newest parts, so they have had the least testing.

Other Android devices have not been tried. If you do, tell us how it went.

The Game of the Year Edition is what it is made for. Bullet time and
bullets that fly are for single player only. Ragdolls are in every mode. Leaning, prone, slide, dive, the kick and third person are for single
player and tactical games.

If it stops working, the file **`nolf.log`** in the game's folder says where. Keep it with
your report.

## Building it

The code is in the [`android-port`](https://github.com/GenWorldOfficial/nolfsrc-android/tree/android-port)
branch. How it works: [`docs/ANDROID.md`](https://github.com/GenWorldOfficial/nolfsrc-android/blob/android-port/docs/ANDROID.md)
and [`native/README.md`](https://github.com/GenWorldOfficial/nolfsrc-android/blob/android-port/native/README.md).
The scripts are `native/android/build.sh`, `native/linux/build.sh` and
`native/windows/build.sh`; the installers are in `packaging/`.

## Rights

**All rights reserved to the respective rights holders.**

- *The Operative: No One Lives Forever*, its name, logo, story, characters, art, sound,
  music, text and source code belong to their owners. The game was developed by **Monolith
  Productions** and published by **Fox Interactive** and **Sierra Entertainment**. This
  project claims none of it and gives no licence to any of it.
- The game's code is built from Monolith's *No One Lives Forever Source Code v1.003*
  (2001), under the terms in [`src/MONOLITH-README.txt`](src/MONOLITH-README.txt),
  section IV.
- The engine is the reconstruction by [nolffan/nolfsrc](https://github.com/nolffan/nolfsrc),
  which this is a fork of. Thank you to everyone who worked on it.
- SDL 2 (zlib licence), FFmpeg's Bink, VP9 and Vorbis decoders (LGPL 2.1 or later), minimp3 (CC0), zlib,
  the pistol model by Mateusz Sadek (CC0), the Ready Player Me avatar the Cassette Runner is made from
  ([CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)),
  stb_truetype (MIT or public domain) and the Roboto typeface (SIL Open Font License 1.1)
  belong to their authors.
- All other names and trademarks belong to their owners, and are used only to say what this
  works with.

This is a free fan project, made by [GenWorldOfficial](https://github.com/GenWorldOfficial).
It is not for sale, and must not be sold. The full notice is
[`NOTICE.txt`](NOTICE.txt); what is whose, file by file, is in
[`docs/LICENSE-NOTES.md`](docs/LICENSE-NOTES.md). If you hold rights in any of this and want
something changed or taken down, please write to GenWorldOfficial on GitHub.

---

*Below is the README of the project this is built on, [nolfsrc](https://github.com/nolffan/nolfsrc).
Its own releases and instructions are for its Windows build, not for the downloads above.*

# No One Lives Forever, built from source

Source code and a build for **The Operative: No One Lives Forever** (Game of
the Year Edition, PC, 2000/2001): every executable and DLL of the game --
the LithTech engine (`lithtech.exe`, `server.dll`, the Direct3D renderer
`d3d.ren`), the `NOLF.exe` launcher, the `NolfServ.exe` dedicated server,
`ltmsg.dll`, `sres.dll` and the three game DLLs -- compiled from the source in this repository with the original
2000-era compilers.

<p align="center">
  <img src="screenshots/01-main-menu.jpg" alt="The main menu" width="49%">
  <img src="screenshots/02-unity-headquarters.jpg" alt="UNITY headquarters" width="49%">
  <img src="screenshots/03-morocco-rooftops.jpg" alt="Misfortune in Morocco: the rooftops of Marrakech" width="49%">
  <img src="screenshots/04-morocco-alley.jpg" alt="Misfortune in Morocco: a guard in an alley, with his shadow" width="49%">
  <img src="screenshots/05-berlin-by-night.jpg" alt="Berlin by Night" width="49%">
  <img src="screenshots/06-plane.jpg" alt="Unexpected Turbulence: on board the plane" width="49%">
  <img src="screenshots/07-fireplace.jpg" alt="The Dive: a room with a fireplace" width="49%">
  <img src="screenshots/08-alpine-village.jpg" alt="Alpine Intrigue: a village in the German Alps" width="49%">
</p>

<p align="center"><sub>The modern build at 1920x1080: the Direct3D 9 renderer with antialiasing, model shadows, 32-bit textures and 16x anisotropic filtering.</sub></p>

The engine source in `src/engine/` is a reconstruction: Monolith never
released it, so it was written to recompile to the retail machine code. The
game code in `src/game/` is Monolith's own NOLF Source Code v1.003 release,
which predates the Game of the Year Edition: the GOTY changes to it,
reconstructed from the retail GOTY game DLLs, are made in place and marked
`GOTY:`, and the modern build's changes sit inside `#ifdef NOLFSRC_MODERN`
blocks. See [`docs/LICENSE-NOTES.md`](docs/LICENSE-NOTES.md) for what is whose.

This project, and its modern build in particular, is not made or supported by
Monolith Productions.

**No game data is included.** The build takes the game's data (and the Miles
and Bink sound/video runtime, the only binaries not built from source) from
the retail Game of the Year Edition, which you need to own; the `rez/`
submodule installs it from images of its two discs. The modern build replaces that runtime with open-source builds from `ext/`: OpenMiles
for Miles, and our own Bink player on FFmpeg.

## Roadmap

1. **Byte-for-byte compatibility, for preservation.** Every binary compiles
   to exactly the machine code that shipped, so this source is a faithful
   record of the game as released. The whole game already builds from this
   source and plays; how much of it already compiles to the retail bytes is
   under [Progress](#progress). The rest is written and working, but not yet
   identical.
2. **Integrate the [NOLF Modernizer](https://haekb.itch.io/nolf-modernizer)
   patch**, so its improvements are part of the source rather than a patch
   applied on top.
3. **Fix the bugs found during reverse engineering.** Rebuilding the engine
   to the exact bytes means reproducing its original bugs as well; once the
   byte-exact version is preserved, the fixes can go on top of it. The bugs
   found so far are listed in [`docs/RETAIL_BUGS.md`](docs/RETAIL_BUGS.md). Fixes go
   behind the `NOLFSRC_MODERN` define and are built by `make modern`, so the
   release build keeps matching the retail one.
4. **Move the renderer from Direct3D 7 to Vulkan**, for native play on every
   platform, without Wine.

## Progress

How much of each binary compiles to exactly the bytes of the retail game
(the Game of the Year Edition, version 1.003). A function counts when our
compiled code is identical to the retail function, with only the addresses
the linker fills in left out of the comparison; the bars measure the share
of each binary's code, by size, those functions make up.

<!-- progress:begin -->
<!-- generated by tools/ratchet.py from progress/summary.json: edit neither by hand; `make progress-update` rewrites both -->

| Binary | | Byte-identical functions | Byte-identical code | | Unwritten | Unplaced |
|---|---|--:|--:|---|--:|--:|
| `lithtech.exe` | the engine | 3,042 / 3,432 | 442,993 / 571,030 bytes | `███████████████░░░░░` 77.5% | 0 | 10 |
| `server.dll` | the server | 2,032 / 2,273 | 213,012 / 249,693 bytes | `█████████████████░░░` 85.3% | 0 | 3 |
| `d3d.ren` | the Direct3D renderer | 750 / 944 | 134,188 / 515,162 bytes | `█████░░░░░░░░░░░░░░░` 26.0% | 0 | 15 |
| `NOLF.exe` | the launcher | 172 / 221 | 34,056 / 35,033 bytes | `███████████████████░` 97.2% | 0 | 0 |
| `NolfServ.exe` | the dedicated server | 326 / 356 | 58,536 / 59,112 bytes | `███████████████████░` 99.0% | 0 | 0 |
| `CShell.dll` | the game: client | 3,715 / 4,928 | 914,920 / 933,114 bytes | `███████████████████░` 98.0% | 0 | 0 |
| `Object.lto` | the game: server objects | 4,886 / 6,919 | 1,240,057 / 1,261,040 bytes | `███████████████████░` 98.3% | 0 | 0 |
| libraries | the shared libraries | 807 / 812 | 96,039 / 98,226 bytes | `███████████████████░` 97.7% | 0 | 0 |
| `CRes.dll` | the game's resources, not in the total | 411 / 411 resources | 704,745 / 704,745 bytes | `████████████████████` 100.0% | 0 | -- |
| `lithtech.exe:rsrc` | the engine's resources, not in the total | 25 / 25 resources | 22,896 / 22,896 bytes | `████████████████████` 100.0% | 0 | -- |
| `server.dll:rsrc` | the server's resources, not in the total | 2 / 2 resources | 760 / 760 bytes | `████████████████████` 100.0% | 0 | -- |
| `d3d.ren:rsrc` | the renderer's resources, not in the total | 1 / 1 resources | 84 / 84 bytes | `████████████████████` 100.0% | 0 | -- |
| `NOLF.exe:rsrc` | the launcher's resources, not in the total | 22 / 22 resources | 417,462 / 417,462 bytes | `████████████████████` 100.0% | 0 | -- |
| `NolfServ.exe:rsrc` | the dedicated server's resources, not in the total | 39 / 39 resources | 48,906 / 48,906 bytes | `████████████████████` 100.0% | 0 | -- |
| `ltmsg.dll:rsrc` | the engine's messages, not in the total | 8 / 8 resources | 3,322 / 3,322 bytes | `████████████████████` 100.0% | 0 | -- |
| `sres.dll:rsrc` | the server's resource DLL, not in the total | no resources | -- | -- | -- | -- |
| **All** | | **15,730 / 19,885** | **3,133,801 / 3,722,410 bytes** | `████████████████░░░░` **84.1%** | **0** | **28** |
<!-- progress:end -->

Every function in that table is recorded in `progress/identical.txt`, and
`make progress` re-scores the current build against the retail binaries and
fails if any of them stops matching. See `progress/README.md` for how the
scoring works and how to run it. The GameSpy library linked into the game
DLLs is third-party middleware and is not scored. Resources are scored
resource by resource and kept out of the total, which counts code; the
resource-only `ltmsg.dll` and `sres.dll` (an empty `DllMain` with no
resources at all, which its row checks ours keeps so) are scored that way
only.

## Build

You need Linux with Docker and the submodules:

1. Fetch them: `git submodule update --init` (or clone with
   `--recurse-submodules`). `toolchains/` is the compilers (about 560 MB,
   see `toolchains/README.md`); `rez/` fetches and installs the retail game
   (see `rez/README.md`); `tools/` is the build's helpers and the
   reconstruction tools and guides; `ext/openmiles` and `ext/ffmpeg` are the
   modern build's open-source middleware (about 130 MB), and
   `ext/nolf1-modernizer` the NOLF Modernizer, two of whose models the
   modern build uses (about 60 MB).
2. Run

```sh
make            # -> out/nolf-legacy-release/ and its -private / -public .tar.gz
                #    (about 3 minutes; the first time, also the docker image
                #    and the retail game's download and install)
make test       # optional: plays two levels under Xvfb with scripted input
make debug      # optional: the same game with symbols and debug logging,
                #    in out/nolf-legacy-debug/
make modern     # optional: the game with the retail bugs fixed, in
                #    out/nolf-modern-release/ (both: docs/BUILDING.md, "Variant builds")
make progress   # optional: how much of it matches the retail binaries
```

`make help` lists the other targets. [`docs/BUILDING.md`](docs/BUILDING.md) explains the build in
detail.

## Play

To play a release download, see [`docs/INSTALL.md`](docs/INSTALL.md). What
the modern build changes is listed in [`CHANGELOG.md`](CHANGELOG.md); its
console commands, cheats and settings are in
[`docs/CONSOLE.md`](docs/CONSOLE.md) and
[`docs/VARIABLES.md`](docs/VARIABLES.md). The rest of this section is about
playing your own build.

`out/nolf-legacy-release/` is a complete game directory. On a Linux machine with Wine
(32-bit support needed):

```sh
out/nolf-legacy-release/linux-run.sh                # the launcher, NOLF.exe: click Launch
```

The game always starts through its launcher, as the retail game does. To go
straight into a level when testing a build, use `build/playtest.sh`
(`make test` and `make shell`; its header has the options).

To play elsewhere, copy `out/nolf-legacy-release-private.tar.gz` (one file), unpack it
and run `nolf-legacy-release/linux-run.sh`. Every variant is packaged the same way:
`out/nolf-legacy-debug-private.tar.gz`, `out/nolf-modern-release-private.tar.gz` and
`out/nolf-modern-debug-private.tar.gz`. `nolf-legacy-release/linux-server.sh` runs a
dedicated server (`NolfServ.exe`; without a display it runs under
`xvfb-run`). The scripts document their options in their headers. Sound needs Wine's audio to work on that machine.

The `-private` archives hold the retail game's data (1.1 GB of it), so they
are for your own machines and for others developing on the build. To give
the game to anyone else, give them the `-public` archive instead
(`out/nolf-modern-release-public.tar.gz`, about 5 MB): the same directory
without anything from the discs, and three scripts that copy it out of their
own disc images of the Game of the Year Edition (Europe). An image can be a
plain `.iso` (an own rip), a `.bin` (or its `.cue`), or a `.zip` with
those in it; a `.bin` or `.zip` is converted to a
temporary `.iso` first (about 0.6 GB a disc; on Linux this needs
`python3`). They check each image's SHA-256 and every file they write, so
the result is the `-private` archive's directory, byte for byte:

```sh
nolf-modern-release/linux-install.sh disc1.zip disc2.zip    # Linux, Steam Deck
nolf-modern-release/mac-install.command disc1.zip disc2.zip # a Mac, for CrossOver
```

On Windows, drop both images onto `windows-install.bat` (or put them in the
game folder and double-click it), then start `NOLF.exe`. Each script finds
the images in the game directory or the one above it by itself, and can be
run again: a file already in place is checked and kept. The public archive
is made only if `rez/isos/` has the two `.iso` images (`build/mkinstall.py`).

Music needs more in the release build: it is DirectMusic, which Wine
implements only in part. Its own DirectMusic cannot load the music's styles,
so the game plays in silence apart from the sound effects. The modern build
carries Microsoft's DirectMusic in its game directory and needs nothing
installed, in Wine or in Proton (a Steam Deck included;
`src/modern/directmusic/README.md`). For the release build, install
Microsoft's DirectMusic into the Wine prefix the game runs in
(`linux-run.sh` uses `~/.wine-nolf`):

```sh
WINEPREFIX=~/.wine-nolf winetricks dmband dmcompos dmime dmloader dmscript \
    dmstyle dmsynth dmusic dmusic32 dswave gmdls
```

Not winetricks' `directmusic` verb: it also replaces Wine's DirectSound with
Microsoft's, which the sound effects play through, and they then repeat. If
it is already installed, give DirectSound back to Wine:
`WINEPREFIX=~/.wine-nolf wine reg delete 'HKCU\Software\Wine\DllOverrides' /v dsound /f`.

On a Steam Deck (or any Steam with Proton), the modern build needs no
winetricks or Protontricks: unpack `nolf-modern-release-private.tar.gz` (or the public one, then run
`linux-install.sh`), add its
`NOLF.exe` as a non-Steam game (Desktop Mode, Steam > Games > Add a
Non-Steam Game), and in the shortcut's Properties > Compatibility force a
Proton version. The music plays from the game directory's own DirectMusic.
(Checked under Wine 9.0; the Proton steps are untested here.)

The modern build plays with a controller: an Xbox-style (XInput) pad, which
is also what Steam Input makes of the Steam Deck's controls and of most other
pads. The sticks move and look, the triggers fire and zoom, and the menus
follow the d-pad, A and B; Options > Controls > Controller sets the look
speed and dead zones, and Customize controls binds the buttons like keys
([`docs/MODERN.md`](docs/MODERN.md), P7). So far it is tested with a simulated pad only.

## Contributing

The remaining work is functions that are written but not yet byte-identical,
and functions not written yet. `tools/guides/` explains the method, from reading the
retail machine code to the compiler quirks that decide the last few bytes;
`make progress` (after `make`) shows where things stand and catches a change
that breaks a function that matched before.

## Credits

This project builds on the work of others:

- **Monolith Productions**, for _No One Lives Forever_ and for releasing its
  source code (v1.003, 2001), which `src/game/` and `src/LT2/` are, and the
  _No One Lives Forever 2_ source release, from which much of
  `src/lithshared/` is adapted.
- **NOLF Modernizer** by HeyThereCoffeee (haekb):
  <https://github.com/haekb/nolf1-modernizer>. Most of the modern build's
  fixes and features were found and designed there; `docs/MODERN.md` names
  the Modernizer change behind each one. The seasonal main menus' Cate
  models are its own, used as they are.
- **ChthonVII's Modernizer fork**: <https://github.com/ChthonVII/nolf1-modernizer>.
  It gathers the crouch toggle and Daniel Gibson's fixes, and sorts out what
  the different "Patch 4" releases contain.
- **Daniel Gibson**, for the fixes in
  <https://github.com/haekb/nolf1-modernizer/pull/55>: Shift+Esc for the
  console, closing popups with Activate, each weapon keeping its ammo, and
  the sunglasses' zoom on wide screens.
- **The author of the "crouch toggle" Modernizer** on Mod DB, for the crouch
  toggle.
- **OpenMiles** (<https://github.com/maci0/openmiles>), the open
  reimplementation of the Miles Sound System that the modern build uses in
  place of Miles, with the miniaudio and TinySoundFont libraries it vendors.
- **Mateusz Sadek** and **Poly Haven**, for
  [Service Pistol](https://polyhaven.com/a/service_pistol) (CC0), the new P38.
- **Ready Player Me**, whose avatar the Cassette Runner is made from (CC BY-NC-SA 4.0).
- **FFmpeg** (<https://ffmpeg.org>), on which the modern build's Bink player
  is built; **zlib**; and **Capstone**, which the tools use to read the
  retail machine code.
- **Wine**, **Proton** and **DXVK**, which run the game on Linux and the
  Steam Deck, and **333networks** (<https://333networks.com>), whose master
  server replaces GameSpy's.
- **redump.org**, for the verified disc images the installers check
  against.

The modern build reimplements the Modernizer's changes rather than copying
its code (`docs/MODERN.md`, "Rules for this work"); of its assets, it uses
the two seasonal menu models.

## Layout

| Path | What |
|---|---|
| `src/engine/` | the engine, launcher, dedicated server and resource DLLs (reconstructed source) |
| `src/lithshared/` | the LithTech shared static libraries the engine and game link |
| `src/game/` | Monolith's NOLF Source Code v1.003 (client, server and resource DLLs) |
| `src/LT2/` | the LithTech SDK and shared-library headers from the same release |
| `docs/` | the documentation: installing, building, the modern build's changes, the console, retail bugs, licences |
| `build/` | the build scripts (`all.sh` is the whole build) |
| `tools/` | the build's helpers, the playtest, and the tools for reading the retail code and comparing ours with it (a submodule, [nolffan/tools](https://github.com/nolffan/tools), meant for any reconstruction like this one) |
| `tools/guides/` | how to reconstruct a function so it compiles to the retail bytes: start here to contribute; `14-progress.md` is the scoreboard |
| `progress/` | the record of what is byte-identical so far, and what `make progress` checks against it |
| `docker/` | the build image (Ubuntu 24.04 + Wine) |
| `toolchains/` | the compilers (a submodule) |
| `rez/` | the retail game the build takes its data from: fetches the disc images and installs the game from them (a submodule) |
| `ext/` | upstream open-source projects the modern build uses, one submodule each: `openmiles/` (OpenMiles, for Miles) and `ffmpeg/` (FFmpeg, for Bink), built by `build/ext.sh` with our fixes from `ext/patches/`; and `nolf1-modernizer/` (the NOLF Modernizer, for two menu models) |
| `out/` | everything the build produces |
