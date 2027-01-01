# Changelog

What the modern build changes from the retail game: _The Operative: No One
Lives Forever_, Game of the Year Edition, version 1.003.

The legacy build is the retail game rebuilt from source, unchanged, bugs
included; none of this applies to it. [`docs/MODERN.md`](docs/MODERN.md)
covers each change in detail, under its item number (M-P1-01 and so on).
[`docs/RETAIL_BUGS.md`](docs/RETAIL_BUGS.md) describes the retail bugs.

## Unreleased

Since the first public release:

- **The Cassette Runner is locked** until a code is entered in the main menu, and arrives with confetti and a growl. Once found he
  stays. Whoever has not found him still sees him on others. (M-P6-23)
- **Snow is stained by blood.** It soaks in: a soft red stain spreads about what falls there and gets deeper the more it
  is, on drifts too. `BloodSnow 0` leaves only the splats on top, as before. (M-P5-54)
- **On Linux an update goes on where it stopped** when the connection breaks. (M-P1-43)
- **The game updates itself.** When it starts it looks at this project's releases page, and asks before it gets a newer
  version. What it gets has to be signed with this project's key. Game options: "Look for updates". (M-P1-43)
- **The welder is whole.** The lighter's torch had only its tip; its body is there now, folded into the case until it is
  used. (M-P8-42)
- **A gun in the left hand has the left controller's Y for itself:** it reloads and opens that gun, as B does, and the
  menu on the watch does not open. With a gun in each hand, Y drops the left one's
  magazine, or opens it if it is a revolver; your belt loads it. (M-P8-42)
- **Magazines are open above,** with lips, a plate that rises, and cartridges that lie as they do in real ones; the wells
  they go into are hollow. (M-P8-42)
- **The AK-47 has a new handle.** (M-P8-42)
- **Updates have a key of their own,** apart from the one the apps are signed with. 1.0.98 does not know it. (M-P1-43)
- **Online games need 1.0.99 or newer,** the host and everybody who joins. (M-P6-22)
- **New models for the other gadgets:** the three lipsticks, the lighter, the decay powder, the barrette, the
  sunglasses, the camera disabler, the code breaker, the briefcase and the poodle. `NewGuns 0` has the game's own. (M-P8-41)
- **New models for the lasers and gadgets:** the laser pistol and the atomic laser (also the space suit's), the belt
  buckle with the hook, the three perfume bottles and the coin. `NewGuns 0` has the game's own. (M-P8-40)
- **Kicks work from the air.** A kick reaches whoever is in front of the foot or in a cone about where she looks, also
  from a little over his head. Where it lands counts: the head hurts more, the legs less. (M-P5-53)
- **Weapons that are let go of in a headset stay as large as they were in the hand,** all of them. (M-P8-39)
- **Hands in a headset line up.** The right hand is a right one with whatever it draws while the left has a weapon; a
  gadget is in a hand that is where the player's is; the coin's left hand and the P38's right thumb are mended. (M-P8-39)
- **Bodies are heard, and show where they were hit.** They thud as they fall, by what they fall on and how hard;
  punches, kicks and shots at bodies are heard. Punches and kicks leave bruises, worse where one hits twice. Everybody
  can be punched at any time, also while he lies there, dead or not, and with one fist right after the other. (M-P8-38)
- **The knife can be drawn through somebody it is stuck in.** The edge cuts on that way and hurts him, the cut grows
  behind it, and he is pulled along; pulled out, he comes with it a little. (M-P8-38)
- **The knife leaves its marks.** In a headset, slashes and stab wounds are seen where they went in, run down him
  and stay on his body; he bleeds from them, and the blade is bloody and drips. (M-P8-37)
- **Blood stays.** Stains, splashes and pools no longer fade after a few seconds; they are there until the level
  ends. Of very many the oldest fade for the new: 2000 are kept, 1000 on Quest and Android. (M-P5-52)
- **Tactical games from behind her, in a headset.** In one that is not a [VR] game she is seen in third person,
  in full 3D: the sticks move and aim, the head looks about. [VR] games are as they were. (M-P8-36)
- **You see six times as far.** Many levels, most of all multiplayer ones, were cut off or lost in fog close
  by. Options, Performance, Display, View distance: Original, Far (3x) or Farthest (6x). (M-P1-31)
- **Menus and item texts no longer vanish in VR.** When the headset lost its place for a single frame, they
  stayed invisible from then on, though the game was paused behind them. (M-P8-35)
- **Blood, gore and debris cost less, and look the same.** After a long fight, all the stains together take a
  few draws where each took its own, and one that has dried is left alone. (M-P5-51)
- **The intro movies are before you in a headset.** The picture hung where the headset first took you to
  be as the game started, which could be far to a side, until the menu came. (M-P8-34)
- **Menu screen size in VR.** Options, Display: how large the menus and the intro movies are. (M-P8-34)
- **Sharper menus and movies on Quest.** They were 720p whatever you chose. They follow Resolution now, and
  Automatic is 1080p. A change shows at the next start. (M-P8-34)
- **Window mode can be chosen on Quest.** Options, Display, Window mode: Full screen (now the default),
  Windowed or Borderless. It was locked, and every start set it to Windowed. It is kept. (M-P1-30)
- **The menu button works in VR again with Virtual Desktop.** With its setting that emulates Index
  controllers on, the button on the left controller did nothing. (M-P8-33)
- **Android always fills the whole screen.** The picture goes beside the camera too, where phones with a
  hole or notch had black bars all round it, and a "windowed" setting copied from a PC no longer
  counts. (M-P1-29)
- **A resolution choice on Android and Quest.** Options, Display, Resolution: Performance (720p), Quality
  (1080p), Enhanced (1440p) or Automatic. It is kept for the next start. (M-P1-28)
- **The grappling hook is easy to aim in VR.** A dot shows where it points, and turns large and green on
  what it will hold. It also catches what is a little beside your aim. (M-P5-50)
- **The grappling hook reaches three times as far, and holds on to wood and ladders.** Metal, stone and
  everything else it still refuses. She climbs over an edge that is near, or hangs there until you fire or
  jump. It works in VR now, too. (M-P5-50)
- **A kick hits everybody in front of you.** They take it in the stomach: they fold over the foot, fly back
  about a metre and a half and land on their backs, instead of just lying down. `KickForce` sets how far.
  (M-P5-49)
- **With a gun in each hand, the left one is really held.** Her fingers close round its grip at the same
  angle as the right hand's, instead of going through it. (M-P8-32)
- **The new guns no longer slow the game down.** Their shapes stay on the graphics card instead of being
  worked out by the processor for every picture. Multiplayer may run at 90 frames a second instead of 60,
  and the frame rate limit has a 90. (M-P8-31)
- **Look down on a motorcycle or snowmobile** and it is there, with her legs on it. On a flat screen there was
  only the road. It leans and turns as one with the handlebars, in a headset too, and a long gun is not seen twice. `VehicleBody 0` is as it was. (M-P5-48)
- **She climbs ladders** in third person, hand over hand, instead of hanging there with her arms out.
  Shooting on a ladder takes one hand. (M-P5-47)
- **New models for all the regular guns.** The Luger, .38 revolver, Contender, Sterling, AK-47, Dragunov,
  De Lisle, M79, crossbow and speargun join the P38 and the MPL, all made from nothing for this project.
  "New gun models" in the Display options turns them off. (M-P8-30)
- **A new Hampton MPL.** The submachine gun has a new, detailed model, made from nothing for this
  project: a bolt that moves behind its ejection port, a barrel behind the vents, engraving and
  wear. In your hands, on your back, on the floor and with whoever else carries it, on every
  platform. In a headset its silencer sits in line with the barrel. "New gun models" in the
  Display options turns it off. (M-P8-29)
- **You hear your hands at work** in a headset. Drawing a gun and putting it away, the magazine's
  catch, the magazine sliding out, a new one from your waist, the slide or bolt going back and
  forward, a revolver opening and shutting, your hand closing on the fore-end: each has its own
  sound, when you do it. They are cut from the game's own recordings while you play.
  "VR gun handling sounds" in the Game options, or `VRHandlingSounds`. (M-P8-28)
- **Hand to hand with everybody** in a headset: you can walk right up to guards who talk or patrol. Punches, kicks, the
  knife and grabbing also work on guards in a conversation; they used to do nothing there. (M-P8-27)
- **The knife sticks** in a headset. Every stab stays in until you pull it out the way it went in. Draw the edge across
  a throat for a silent kill. Where you stab counts: head and throat kill, the chest is worse than the belly, arms and
  legs hurt least. (M-P8-26)
- **Ragdolls in multiplayer**, in every mode, for players and bots. (M-P5-46)
- **A knife** in a headset, in a sheath on your chest for either hand. Stab, slash, flip the grip with the trigger,
  leave it in somebody and pull it out again, or throw it so that it sticks. It is a new model, made for this
  project. `VRKnife 0` takes it away. (M-P8-25)
- **Bodies hang still from your hand**, in bullet time too. They used to turn round the hand for ever, and thrash
  when time was slow. (M-P5-45)
- **Fists** in a headset: squeeze the grip with nothing in your hand and the fingers close, as far as you squeeze.
  (M-P8-24)
- **Steady empty hands** in a headset: a hand that puts its gun away no longer shakes or shoots forward, and it is
  exactly where your controller is. The left thumb rest no longer switches weapons with the right stick; use the
  watch. (M-P8-23)
- **World size** in a headset: the world, your hands and the guns look 10% larger, and a slider under Options,
  Controls, Controller sets it from 70 to 150. 100 is as it was. (M-P8-22)
- **Guns on motorcycles and snowmobiles.** Keep your gun out while you ride: aim with the mouse or right stick,
  drive with the keys or left stick. In a headset, one hand steers and the other shoots, or hold two guns and drive
  with the stick. Getting on and off is instant, and Jump leaps off at full speed while the bike rolls on.
  `VehicleAction 0` is the original. (M-P5-44)
- **A new P38.** The Walther P38 has a new, detailed model with real steel and wood, in your hands and everybody
  else's. It is public-domain art, "Service Pistol" by Mateusz Sadek (Poly Haven). Options, Performance, Display,
  **New gun models** switches back to the original. (M-P8-21)
- **Guns in either hand** in a headset: any gun can be drawn, held, aimed, fired and reloaded with either
  hand. Throw one up and catch it with either, or hand it over. In single player each hand can have any
  gun, not only pistols. (M-P8-19)
- **Grab enemies alive** in a headset: squeeze a free hand anywhere on one and he goes limp and hangs from it.
  Drag, lift or throw him; he gets up a moment after you let go. (M-P8-20)
- **A kick knocks them down.** Enemies go back a little, fall as ragdolls and get up from where they
  lie. It is 5% stronger too. (M-P5-43)
- **Smoother ragdolls:** a body falls from the pose he was in when he was hit. It used to jump to another
  one first, by up to 40 cm, and could be thrown up by its own joints. (M-P5-43)
- **VR multiplayer.** Multiplayer, **Host VR game** starts a playlist for headsets: deathmatch,
  H.A.R.M. vs. UNITY, last one standing and team elimination, on every map. You aim, reload and
  punch with your own hands, and the others see your arms move. People without a headset, and
  bots, can join. Everybody needs this version. (M-P6-21)
- **Doors swing.** Kick one and it bursts open, into whoever is behind it. Walk into one that is ajar
  and it gives way. In a headset, take hold of it with a free hand and push, pull or slam it. In single
  player and multiplayer. Locked doors stay locked. (M-P5-42)
- **Hands on the handlebars** in a headset: squeeze the grips on a motorcycle or snowmobile and steer
  with them. Turning no longer pulls the bars off the bike, and its front stays out of walls. (M-P8-18)
- **Choosing equipment:** at higher resolutions what you carry filled the page and hid what you could
  choose from. Both are on one page now. (M-P3-27)
- **The Cassette Runner**, a new figure for multiplayer, made from a Ready Player Me avatar (CC BY-NC-SA 4.0): choose
  `CASSETTE,RUNNER` as the player model in Player setup, or as the figure of a bot. Players
  whose version does not know him see a UNITY agent (M-P6-20).
- In VR, cut-scenes, motorcycles, snowmobiles, death and zoomed glasses are in full
  3D around you, and menus and loading screens stand in the world or in a room. Only the
  opening films are a screen. On a vehicle the triggers are throttle and brake (M-P8-17).
- In VR, every magazine you drop stays on the ground, for two minutes or as
  long as you choose under Options, Game, VR magazine cleanup (M-P8-16).
- **The gun in your hand** in a headset (Windows, `nolf -vr`): in the right one, at its
  real size, its handle where the controller's is. Shots go where its sights point. The
  right grip holds it; let go and it falls, squeeze and it is back. The left grip steadies
  it, and what the hands touch is felt in the controllers. Weapons are chosen on the
  watch, or drawn. `VRGunSize`, `VRGunPitch` and others adjust it.
  (M-P8-02, M-P8-06)
- **Punches, and bodies to take hold of** in a headset: a fist or a gun that is swung at
  somebody hits him as hard as it was swung, and a free hand's grip takes hold of a body, to
  drag, lift and throw it. `VRPunch`, `VRPunchSpeed`, `VRGrab`. (M-P8-04)
- **Bodies that fell from balconies** could freeze in the fall and slide along the ground. They
  land, lie still, and can be shot and moved like the others. (M-P5-26)
- **Walking on glass** in third person: her legs stopped as if she were falling. (M-P5-34)
- **Guns you wear** in a headset: a rifle over the right shoulder, a pistol at the right hip. The
  right grip draws them and puts them away. Pulling the right stick down crouches, pressing it
  kicks. `VRHolsters`, `VRHolsterReach`. (M-P8-07)
- **Smoother reloading** in a headset. A magazine slides out of the weapon and into it; it comes
  down in the left hand if that is on the pistol or the magazine, and one that is dropped lands on
  the ground. The revolver takes a speed loader and is flicked shut to the right. A bolt-action
  rifle wants its bolt worked by hand after each shot (`VRManualBolt`). The left hand holds every
  pistol, and is seen to. (M-P8-02, M-P8-03)
- **The left hand holds a long gun alone** in a headset: open the right one and the gun stays, to
  be reloaded with it. `VRLeftHolds`. (M-P8-09)
- **The PlayStation 2 levels.** With StenApp's Thief mod (`ThiefV1_0.rez`,
  [ModDB](https://www.moddb.com/mods/thief-mod)) in the game's folder, its three flashbacks and its
  version of mission 7's third scene are part of the missions, on every version. Single player >
  Custom level starts the flashbacks by themselves. Saved games go on working with and without the
  mod. (M-P9-01)
- **The bare right hand stands still** in a headset. It shook 18 times a second: the wrist of the original animation.
- **The watch's panel is touched with the fingertip**, or a pistol's muzzle, and the dot is there from afar to the
  touch; it does not jump any more as the hand comes near. No shot is fired with the hand at the panel.
- **Quit ends the game**, in a headset too: it asks nothing more of the headset's software from then on, and if
  something holds it up all the same, it is ended after seven seconds and `nolf.log` says where it was.
- **A gun in each hand** in a headset, in single player: the left hand keeps the rifle while the right one draws a
  pistol; another pistol hangs at the left hip and has its own trigger, magazine and aim; pistols go from hand to
  hand. With both hands full a gun that touches the belt is loaded. `VRSecondGun 0` turns this off.
- **The dying fight the fall**: staggering, they make for a wall that is near and put a hand to it, or take hold of
  an edge; it holds them up a moment longer, slides down as they weaken, and leaves blood if it was on the wound.
  As the legs give they hang on by it, snatch at what is in reach, and put their hands out to the floor. One hit
  in the throat holds it and staggers. `RagdollCatch 0` turns this off.
- Bodies that go over backwards no longer kick up their legs, or leave them up a wall.
- **VR at the resolution you choose**: menus, movies and the monitor's picture have the launcher's resolution and
  window from the start, and each eye at least as many lines. At 3840x2160 that is 2160, even where the headset's
  software would do with fewer. (1.0.51 and 1.0.52 kept them to 1600x900.)
- The headings of menus were tiny at 3840x2160 with the text at 100%.
- **Slides and bolts move whenever you pull them** in a headset, not only after a new magazine: a little way
  to look into the barrel, all the way to throw out the round in it, which your pocket has back. **Cartridges
  are seen** on top of magazines, in the barrel, flying and on the ground, with the color of their
  ammunition. B opens a loaded revolver, grenade launcher or single-shot pistol to look, and shuts it. (M-P8-14)
- In a headset, a **borderless** window made the game change to the monitor's resolution while it started, and
  the headset's picture began anew without the intro movies.
- With the Thief mod, Cate's sunglasses in the main menu were inside her head.
- Android: the frame-rate numbers over the picture are off, until "NOLF Controller" turns them on.
- **A launcher on Windows**: on the monitor or in VR, the resolution and the window. It looks like the
  game because it uses the game's own title picture and letters, from your copy. `nolf -flat` and
  `nolf -vr` go past it. (M-P3-26)
- Windows: settings the game keeps in `nolf.reg` were saved the first time only.
- **Smaller text on monitors**, which 4K made very large, and a **Text size** in **Options >
  Interface**. Every menu page's text is on its panel and in line. The HUD's switch and style are in
  **Interface** too now. `UITextScale`, `UIScale`. (M-P3-25)
- **A Quest 3 app**, for the headset by itself (`NOLF-Quest-VR.apk`). Not yet tried on a real one.
  (M-P8-13)
- **Pick things up with the left hand** in a headset: point it at them, roughly, and press X.
  Intelligence, weapons, ammunition; doors and switches too. `VRTakeReach`, `VRTakeDot`. (M-P8-12)
- **The HUD can be turned off** altogether, and is in a headset. **Options > Interface**, or the menu on the
  watch. `ShowHUD`, `VRShowHUD`. (M-P3-24)
- **Point-blank shots hit** in a headset: a gun held to somebody shot through him. And no gun has
  a spread of its own there: shots go where the barrel points. `VRSpread`. (M-P8-11)
- **Pistols make small holes** and tear nothing off (`PistolGore 1`: as before). Bullets are smaller
  and their trails thinner (`BulletSize`). (M-P5-33, M-P5-38)
- **Squares around blood and sparks** are gone: they cut pieces out of what was drawn after them,
  such as the hands in a headset. (M-P5-24)
- **A menu on the watch** in a headset: Y opens what a handheld has on its second screen over the
  left wrist, keyboard and all, to touch or point at. The watch shows health and armor. Y no
  longer shows the objectives; they are a page there. `VRWatch`, `VRWatchSize`. (M-P8-10)
- **Scopes you look through** in a headset: a scope shows what is in front of it, larger, on its
  own glass, and its cross is where the shot goes. The left trigger zooms it in, and the view
  around it stays as it is. `VRScope`, `VRScopeSize`, `VRScopeZoom`. (M-P8-08)
- **Taking hold of the living** in a headset: the grip of a free hand takes an enemy by the wrist
  or by his gun, and a sharp pull brings him down. One who does not know you are there falls when
  you pull his leg away. He cannot shoot while you hold him, and tears himself loose after a few
  seconds. `VRGrabLive`, `VRPull`. (M-P8-07)
- **Smooth turning** in a headset, 120 degrees a second; steps of 45 degrees and the speed are
  in Options > Controls > Controller. With a controller only A skips the intro movies. (M-P8-01)
- **Reloading by hand** in a headset: the reload button drops the magazine, the left hand
  takes a new one at the waist and puts it in, and an empty gun wants its slide pulled.
  Every gun has its own way. B reloads. `VRManualReload 0` leaves it to the button. (M-P8-03)
- **Bots in multiplayer**, the first of them: up to 15 in a game you host. They
  walk about, look for weapons, shoot whom they see, reload, die and come back,
  and count on the score list. Host > Bots sets them up, and Escape > Bots during
  a game: how many, whether they make room for people, Easy, Normal, Hard or
  Acrobat, how often they do each move, and each one's name, figure, team and
  weapon. They find their
  way on every map: up stairs and ladders, over gaps, through doors. In tactical games they fight
  as players do: they lie down, slide, dive aside, lean out from cover and kick.
  They hear shots and running steps; who walks or crouches they do not hear.
  In H.A.R.M. vs. UNITY they photograph the other side's briefcase and guard their
  own; in Team Elimination they go in threes, come when one of them sees somebody,
  and look for who is left when a round gets long. Some follow you
  (`NetBotsFollow`, 1).
  `NetBotMoves 0` turns the moves off, `NetBotHearing 0` their ears. (M-P6-19)
- **Hold to zoom**: zoomed for as long as the button is held, in third person and through
  scopes; next and previous weapon change a scope's step meanwhile. Options > Controls >
  Controller has the old way, a step for each press (`ZoomHold` 0). (M-P5-40)
- **The kick** is 10% stronger. (M-P5-27)
- **Rounds** in a tactical game no longer begin for somebody who is still coming
  in, which could end the game with a crash.
- A shot in the moment a multiplayer level loads could end the game with a crash. Fixed.
- **Bullets fly** in single player, the player's and the enemies': they can be
  seen coming, heard going by, and dodged. Running straight on is no use, for
  enemies aim ahead; turning, diving and sliding are. In bullet time the
  bullet itself is seen, with the air it stirs behind it. (M-P5-38)
- **Debris**: bullets break chips, dust, splinters, shards and sparks off
  what they hit, by what it is made of. (M-P5-39)
- **Tactical multiplayer**: Multiplayer > Host tactical game. Everybody plays in
  third person, with prone, slide, dive, leaning and the kick, and sees the others
  do them. Deathmatch, H.A.R.M. vs. UNITY, Last One Standing and Team Elimination,
  in turn or one of them. Everybody needs this version. (M-P6-18)
- **Multiplayer in the native builds**, between Android, Windows, Linux and
  the Steam Deck: host or join from any of them. The LAN search and the
  internet list work there, and a server can be joined by typing its address
  (Join LAN). (M-P6-15, M-P6-16)
- **The second screen's panel on Android devices with one screen**: a button at
  the right edge opens it over the game, and closes it; the game goes a little
  slower behind it in single player. (M-P5-30) Once a controller has
  been used, a touch no longer brings up the touch controls.
- **Prone, slide and dive**: Duck twice, or the Prone key (P), to lie down and
  crawl, low enough to get under things and out of sight; Duck at a run to
  slide; Duck in the air of a running jump, or Prone at a run, to dive, in any
  direction. She lands on her belly, a side or her back, and stays that way as
  you look around: she rolls over instead. In single player and tactical
  multiplayer. (M-P5-36, M-P5-37)
- **The buttons on a handheld's back** (AYN Odin: M1 and M2) can have any action,
  in Options > Controls. At first: third person, and its shoulders. (M-P7-18)
- **Keys for third person**: First / third person (B) and Swap shoulder (Z), in
  Options > Controls. On a controller, hold the D-pad up, or left. The view is
  remembered. Restore defaults keeps the controller's buttons and the newer
  keys. (M-P5-35)
- **Third person**, over the shoulder: the cheat `mpasscam` turns the camera
  the game was left with into a way to play, in single player. She aims at what
  the reticle is on, steps as far as she goes, leans, and changes shoulders
  with it. Cheats may be typed in capitals. (M-P5-34)
- **Gibs**: the shot that kills takes the arm or leg off, blows pieces out of a
  head or bursts it; explosions take several limbs. (M-P5-33)
- **More gore**: bits fly, walls are splashed and run, heads burst, bodies leave
  trails. Game options has Gore (on, off) and how much. (M-P5-32)
- **Ragdolls hold together** at the hips, stomach and chest instead of wringing like
  a cloth. (M-P5-31)
- **A keyboard on the Android panel**, by touch, to play or type with; and the
  D-pad, A and B work the panel over the game. (M-P7-17)
- **Rumble** for shots, being hit, the kick, reloading, jumping and landing, in
  controllers and in Android handhelds. Options > Controls > Controller sets how
  strong, or off. (M-P7-16)
- **The crosshair while leaning** no longer turns into the "do not shoot" sign
  because of the player's own body. (M-P5-29)
- **Safer multiplayer.** What other players and servers send is checked in
  many more places, and a hosted game takes orders such as pausing, saving
  or changing the options from its host alone. Please update before hosting
  for people you do not know. (M-P6-17)
- **The internet server list asks 333networks** instead of OpenSpy, which
  closed, and tries a second master server when the first does not answer.
  (M-P6-02)
- **The host of a locked server is no longer refused by it** for the missing
  password. (M-P6-10)

- **Sound effects at retail loudness.** OpenMiles played most sounds
  1.5-3 dB louder than Miles 6.0i (its volume curve was approximated, and
  it did not round as Miles does); its volume, master volume and pan now
  match the retail DLL within 0.01 dB, measured. (OpenMiles patch 0002,
  issue #31)
- **An installer for the Mac**, `mac-install.command`, to play the game
  with CrossOver or another Wine. Double-click it with the disc images in
  the game folder; it needs only the Perl every Mac has, and checks the
  folder, the images and every file it writes as the other installers do.
  Not yet tried on a Mac ([`docs/INSTALL.md`](docs/INSTALL.md), "Mac").
- **The crane in A Tenuous Lead no longer drills.** OpenMiles put the loop
  of a compressed (IMA ADPCM) sound in the wrong place, so the crane outside
  the warehouse repeated a 66 ms scrap of its sound while it moved; it now
  loops where Miles does. (OpenMiles patch 0005, issue #31)
- **Cleaner sound effects, brighter dialogue than retail.** OpenMiles
  resampled each sound without a low-pass filter, which added a faint
  mirror image of most effects at 11-22 kHz; it now filters it out. Retail
  Miles avoided it by mixing at 22050 Hz, which also cut the dialogue off
  at 10 kHz; the modern build keeps it to 14 kHz. (OpenMiles patch 0004)
- **Left and right move between the buttons along a menu page's bottom**
  (Back, Start mission, ...), with a controller's d-pad or stick and with
  the arrow keys; before, only up and down reached them. (M-P7-05, issue #27)
- **X on a controller closes a popup** (the text of a picked-up item), as
  the key bound to Activate does: X is the controller's Activate. (M-P5-17,
  issue #28)
- **The briefing room's Union Jack the right way round.** Every UNITY HQ
  level maps the flag mirrored, so it showed inverted; the modern build
  installs the texture mirrored, which turns it back. (M-P4-13, issue #26)
- **Antialiasing on Intel Arc**: menu and HUD text no longer comes out as
  hollow outlines with `d3d9.ren` or `opengl.ren` and Antialiasing on.
- **Models are drawn as `d3d.ren` draws them** with `d3d9.ren` and
  `opengl.ren`: back faces culled, and chrome (bottles, glasses) no longer
  see-through.
- **The hardware cursor shows when a menu opens** during play, without an
  alt-tab.
- **The dedicated server, `NolfServ.exe`**, is built from source and in the
  game directory of every build; `linux-server.sh` runs it with Wine,
  without a display if need be ([`docs/INSTALL.md`](docs/INSTALL.md), "A
  dedicated server"). In the modern build it logs to `modern-server.log`,
  starts unattended from its command line, shows its master server, and has
  four retail bugs fixed. (M-P6-11 to M-P6-14)
- **Crouch toggle.** Game options > "Toggle crouch": one press of Duck
  crouches, the next stands. It works with the keyboard, mouse and
  controller, and in multiplayer. (M-P5-19)
- **Each weapon keeps its ammo.** Switching back to a weapon loads the ammo
  you last used in it, while you have some, instead of always the "best".
  (M-P5-18)
- **Popups close with Activate or the right mouse button**, not only with
  Escape. (M-P5-17)
- **The sunglasses' zoom on wide screens** blacks out the sides, as the
  weapon scopes do. (M-P3-21)
- **Shift+Esc opens the console**, whatever your keyboard layout. (M-P2-15)
- **Frame-rate limit choices:** 60, 120, 144, 240 (the default) or none, in
  Interface options. (M-P1-25)
- **One way to start the game on Linux: `linux-run.sh` opens the launcher**,
  `NOLF.exe`, as the game starts on Windows and Steam. It replaces both the
  old `linux-run.sh`, which skipped the launcher, and `linux-run-launcher.sh`.
  It no longer forces a window: the game starts as Options > Display last
  left it (`./linux-run.sh ++windowed 1` still forces one). The archives no
  longer carry a `nolfcmds.txt`: the launcher writes its own on every Launch.
- **The installers refuse a release copied over another installation.**
  Each archive carries a `SHA256SUMS` of every file of the release and every
  file the installer writes; `linux-install.sh` and `windows-install.bat`
  check the directory against it first, and stop if a file is missing,
  changed or not part of the release.
- **Black side bars beside the menus** on wide screens, instead of the
  menus' green: the main menu and the other menu pages, the splash, pause,
  failure and loading screens. (M-P3-22)
- **The intro movies keep their shape** on wide screens, with black bars,
  instead of being stretched; the Sierra logo, a 2:1 movie, is no longer
  squeezed on a 4:3 screen either. (M-P1-27)
- **Ultra texture detail.** Performance > Display > Texture resolution has
  an Ultra preset above High, which puts every slider at its top: the 357
  textures that High draws at half size (character heads, skyboxes, some
  props) are drawn at full size. (M-P1-26)
- **The Friday and Christmas main menus' Cate moves again, in her own
  outfits**: the casual and winter Cates are the NOLF Modernizer's menu
  models, not the in-game ones, which stood still. (M-P3-11)
- **DirectInput no longer enumerates every device at startup**: only the
  keyboard and mouse are opened, as the controller is read through XInput.
  A Windows 11 startup crash was inside that enumeration. (M-P7-09)
- **Climbing out of water at high frame rates** works again (near the end of
  Morocco you could not get out). (M-P1-23)
- **32-bit textures by default.** (M-P1-24)
- **Water surfaces fill their pools** with `d3d9.ren` and `opengl.ren`; they
  stopped half a wave cell short of every edge (the UNITY fountain).
- **The Intel graphics fix** applies only with `d3d7.ren`, the one renderer
  it is needed for. (M-P1-10)
- **`SetPos` and `GetPos`** console commands. (M-P2-14)
- **Documentation:** [`docs/INSTALL.md`](docs/INSTALL.md),
  [`docs/CONSOLE.md`](docs/CONSOLE.md) and
  [`docs/VARIABLES.md`](docs/VARIABLES.md).

## The modern build, compared with retail

### Graphics and display

- **Wide screens.** Every resolution of at least 640x480 is offered,
  including wide ones, in the game and in the launcher. The field of view
  widens with the screen instead of being cropped (Hor+), and the player's
  weapon keeps its shape. (M-P0-01, M-P1-07, M-P1-14)
- **Window mode:** full screen, a window, or a borderless window at the
  desktop's resolution, in Display options. (M-P1-06, M-P1-22)
- **New renderers.** `d3d9.ren` (Direct3D 9), the default, and `opengl.ren`
  (OpenGL). The original DirectX 7 renderer, with fixes, ships as `d3d7.ren`.
  (M-P0-04, M-P0-05)
- **Antialiasing** (2x, 4x or 8x multisampling) with `d3d9.ren` and
  `opengl.ren`; `VSync` too. (M-P1-18)
- **Texture filtering:** none, bilinear, trilinear, or 2x to 16x anisotropic.
  (M-P1-09)
- **32-bit textures** by default. (M-P1-24)
- **Ultra texture detail**, every texture at its full size. (M-P1-26)
- **Movies keep their shape**, with black bars, on any screen. (M-P1-27)
- **Intel graphics fix** for a black screen underwater and missing screen
  tints with `d3d7.ren`. (M-P1-10)
- **Menus and the HUD at any resolution.** The menus keep their 4:3 layout,
  centred, with black bars at the sides (M-P3-22). The HUD scales with the
  screen (Interface options: HUD size). This covers the splash, loading and
  failure screens, the multiplayer menus, the password dialog, the space-suit
  helmet, the weapon and ammo chooser (which now also shows the previous and
  next weapons), and the main menu's version text. (P3)
- **Cinematics** can be limited to 4:3 with side bars. (M-P3-08)
- **Model shadows** are no longer switched off for good by the first
  cinematic or a loaded game. (M-P5-14)
- **Fonts** draw without black boxes. (M-P3-19)
- **Main menu:** the original or the Game of the Year art, and a winter Cate
  at Christmas and a casual one on Fridays (`NoFunMenus 1` turns these off).
  (M-P3-10, M-P3-11)
- **A frame-rate counter** (Interface options). (M-P3-14)
- **Safer start-up:** a failed screen mode falls back to 800x600x32 rather than
  640x480x16, and the settings that made text draw in black boxes are put
  right. (M-P1-08)

### Frame rate and timing

- **High frame rates.** Single player runs at up to 240 frames a second by
  default (60, 120, 144, 240 or unlimited); multiplayer stays at 60, so
  everyone fires at the same rate. (M-P1-01, M-P1-02, M-P1-23, M-P1-25)
- **The game keeps real time at any frame rate.** In retail, above 100
  frames a second the world ran fast. Animations, physics, particle systems,
  vehicles, and climbing out of water now behave the same at any rate.
  (M-P1-23)
- **A high-resolution clock**, and **faster loading** (the loading screen
  slept 100 ms between frames). (M-P1-05, M-P1-11)
- **Faster 2D drawing** in the menus, scopes and letterbox bars, and on-screen
  messages. (M-P0-03, M-P3-16)

### Controls

- **Raw mouse input:** smooth mouse look with no stutter. "Legacy mouse look"
  in Mouse options brings the retail one back. (M-P1-03, M-P1-04)
- **Crouch toggle** (Game options). (M-P5-19)
- **Quick weapon switch:** next and previous weapon switch at once (Game
  options). (M-P5-12)
- **Step zoom:** one key steps through the zoom levels and back out.
  (M-P5-13)
- **Each weapon keeps its ammo.** (M-P5-18)
- **New default controls:** the mouse wheel switches weapons, the middle
  button steps the zoom, and backquote opens the console. (M-P4-06)
- **Popups close with Activate or the right mouse button.** (M-P5-17)

### Controller

- **Xbox-style (XInput) controllers**, including the Steam Deck's controls
  through Steam Input. They work in the game and in the menus, and are
  rebindable like keys. (P7)
- Analog look and movement, with a speed setting, inverted look and dead
  zones in Options > Controls > Controller. (M-P7-03, M-P7-04, M-P7-06)
- The menus follow the d-pad, A and B; Start opens the menu; A skips
  cutscenes. (M-P7-05)
- DirectInput joysticks are no longer used, and DirectInput no longer
  enumerates the machine's devices at startup (M-P7-09).

### Console and cheats

- **A developer console** (backquote or Shift+Esc, single player). `Help`
  lists the commands. Engine and server commands work in it, and so do cheat
  codes. (P2) See [`docs/CONSOLE.md`](docs/CONSOLE.md).
- **`Cheats`** lists the cheat codes. Six cheats the retail build left out
  work again: `mpclip` (fly through walls, also the way out of a stuck spot),
  `mpteleport`, `mphookmeup`, `mpboyisuck`, `mpbeenthere` and `mpwhoami`.
  (M-P2-09)
- **`SetPos` and `GetPos`.** (M-P2-14)
- **Big head mode** (`BigHeadMode`) and **trigger volumes**
  (`DisplayTriggers`). (M-P2-10, M-P2-11)
- **A log file**, `modern.log`. (M-P2-07)
- **Speed-run helpers:** the mission, level and loading state at fixed
  addresses, for timers. (M-P2-12)

### Sound, music and movies

- **No proprietary middleware.** Miles is replaced by OpenMiles and Bink by
  our own FFmpeg-based player; the intro movies play.
- **Music plays out of the box** on Wine, Proton and the Steam Deck: the game
  directory carries Microsoft's DirectMusic. (M-P4-12)
- **A jukebox** in Options plays any of the game's music themes at any
  intensity. (M-P4-02)

### Game content

- The **Game of the Year** content's text is complete. (M-P4-08)
- A **second cosmonaut style** for multiplayer, and fixed character
  selections. (M-P4-04)
- The skydiving SMG has a name of its own. (M-P4-07)

### Multiplayer

- **The internet server list works again**, through 333networks' master server
  (`MasterServer`). (M-P6-02)
- **Server passwords are checked by the server.** Retail sent the password to
  anyone who asked. (M-P6-10)
- **Names and chat with `%` in them** can no longer crash clients and servers
  (a published LithTech format-string vulnerability). (M-P6-01)
- **Rejoining after a level-change timeout**, and a log of join attempts.
  (M-P6-05, M-P6-06)
- The server list shows compatible servers by default. (M-P6-03)
- The modern build plays with retail 1.003 players and servers. (M-P6-04)
- **The dedicated server** (`NolfServ.exe`, `linux-server.sh`):
  - logs its console to `modern-server.log`; (M-P6-11)
  - starts without its setup wizard with `-nowiz` wherever that is on the
    command line, and takes the level list as `-NetLevel <world>` (or
    `-NetCALevel`) once per world; (M-P6-12)
  - says which master server it reports to, set with `-MasterServer`;
    (M-P6-13)
  - no longer prints console text as a format (a `%` in a player's name),
    overruns its console buffer on a long line, writes past the game's
    option table, or leaks a find handle. (M-P6-14)

### Launcher and installation

- **Installers** for Linux (including the Steam Deck) and Windows copy the
  game's data from your own disc images and check every file. See
  [`docs/INSTALL.md`](docs/INSTALL.md).
- **The launcher starts the game on modern Windows**, and says why when it
  cannot. (M-P1-19)
- **No disc check**, and the Game of the Year archives are found without the
  original installer. A fresh install picks the screen's resolution
  (1280x800 on a Steam Deck). (M-P1-15, M-P1-16, M-P1-17)
- **No warning popups** before the launcher's Display and Advanced dialogs.
  (M-P1-20)
- **The launcher's art keeps its colours** under Wine when it loses focus.
  (M-P1-21)
- **Old settings are upgraded once.** For example, `d3d.ren` becomes
  `d3d9.ren`, and the controller bindings are added. (M-P1-12)

### Bug fixes

These retail bugs are fixed (details in
[`docs/RETAIL_BUGS.md`](docs/RETAIL_BUGS.md)):

- **Ones you can see:**
  - Level particle systems stopped emitting at high frame rates.
  - The world ran fast above 100 frames a second.
  - Enemies could fly off "at faster-than-light speed".
  - The player was stopped by invisible gaps between floor polygons
    (M-P5-05).
  - Model shadows were lost after cinematics.
  - Popups closed only with Escape.
  - The camera disabler made a HUD surface ten thousand icons wide.
- **Crashes:**
  - Doors and switches with no move direction.
  - A zero-length turn to face something.
  - An invalid character style.
  - Long skin and head names in player setup.
  - Window messages during shutdown (M-P1-13).
  - A dozen unchecked pointers, handles and indexes in the engine.
- **Security:**
  - Format strings in names and chat.
  - Server passwords sent in the clear.
  - The server browser trusting an index from the network.
- **Leaks and smaller errors** in the engine:
  - file handles, streams and music paths;
  - stream reads and writes;
  - the compressed-vector codec;
  - a matrix transform;
  - the box-intersect test;
  - the sound filter and reverb lookups;
  - debug messages naming the wrong function or reading a missing
    argument.

In all, 49 of the 51 retail bugs found so far are fixed. The two left alone
are explained in `docs/RETAIL_BUGS.md`.

### Not included

- Controller rumble and on-screen button prompts (M-P7-07, M-P7-08).
- The Modernizer's own art and models: the PlayStation 2 Cate, the LithTech
  tech demo, and its HD font. The game's own files are used where they can
  stand in.
