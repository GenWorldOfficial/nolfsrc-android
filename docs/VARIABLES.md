# Console variables

This file lists the game's console variables: what each one does, its
default, and whether it is new in the modern build. Commands are listed in
[`CONSOLE.md`](CONSOLE.md).

It is not every variable the engine knows. It leaves out internal tuning
values with no visible effect, and most renderer debug switches. `Set` (in the
console) prints every client variable and its current value; `serv
ShowGameVars` prints the server's.

## How variables work

- **Setting one.** Type `Name value` in the console, or put the same line in
  `autoexec.cfg`. On the command line, use `+Name value`.
- **Names are not case-sensitive.** `ShowFramerate` and `ShowFrameRate` are
  the same variable, and so are `LODScale` and `LodScale`.
- **Toggling.** A value of `!` toggles a variable between 0 and 1.
- **What is saved.** The game writes `autoexec.cfg` when you leave an options
  menu and when it quits. It saves only variables marked for saving:
  - those an options menu has set;
  - those set as `+Name value` (in the console, the config, or `++Name value`
    on the command line);
  - those that came from a config file.

  Creating a variable does not mark it, so a value you type without the `+`
  lasts until the game quits. `-Name` removes the mark.
- **Config files.** The game starts from `autoexec.cfg`, or from the file
  named by `-config <file>`. The launcher's "restore defaults" starts from
  `defaults.cfg`. A dedicated server reads `s_autoexec.cfg`.
- **Server variables.** Some variables live on the server. In single player
  the modern console sends every line to the server too, so these work when
  typed there; in retail, prefix them with `serv`.
- **Per-level values.** Each level sets `FarZ`, the fog variables and the
  volumetric fog itself when it loads, so changing them in the console only
  lasts until the next level.

"Modern" in a table means the variable exists, or does something, only in
the modern build.

## Modern build

| Variable | Default | What it does |
|---|---|---|
| `FramerateLimit` | 240 | The most frames a second in single player; 0 is no limit. Multiplayer is held at 90 at most, and loading is never limited. Interface options: "Frame rate limit" (60, 90, 120, 144, 240, unlimited). |
| `ShowFramerate` | 0 | 1 draws a frame-rate counter at the bottom left. Interface options. |
| `UIScale` | 0.5 (native port: 0.75, on a handheld and in a headset 1) | HUD size, times the screen's height ratio (never smaller than retail, at most 4). Interface options: "HUD size". |
| `UITextScale` | 0 (native port: 0.75, on a handheld and in a headset 1) | Text size, times the screen's height ratio (never smaller than retail, at most 4). Read when the game starts. Interface options: "Text size". 0: the retail letters, pixel for pixel. |
| `RestrictCinematicsTo4x3` | 0 | 1 puts black bars beside cinematics on screens wider than 4:3. Interface options. |
| `UseGotyMenu` | 1 | Main-menu art: 1 Game of the Year, 0 the original release's. Interface options. |
| `NoFunMenus` | 0 | 1 always shows the plain main menu. Otherwise it has a winter Cate from 15 to 31 December and a casual Cate on Fridays. |
| `WindowMode` | 1 | Only applies when `Windowed` is 1: 2 is a borderless window at the desktop's resolution, anything else a framed window. Display options: "Window mode". |
| `ScreenQuality` | 0 | Android and Quest: how finely the picture is drawn. 1 Performance (720p), 2 Quality (1080p), 3 Enhanced (1440p), 0 what the device asks for. Display options: "Resolution". |
| `VRTacticalThird` | 1 | VR: tactical games that are not [VR] are in third person. 0: first person, as before 1.0.91. |
| `ViewDistance` | 6 | How many times as far you see as the level was made for, 1 to 10. Advanced display options: "View distance". |
| `VRMenuSize` | 100 | VR: how large the menus and the intro movies are, 40 to 150 percent. Display options: "Menu screen size". |
| `UpdateCheck` | 1 | 0: does not look for a newer version when it starts. Game options: "Look for updates". |
| `HeadsetWindow` | 0 | Quest: the window mode. 0 full screen, 1 windowed, 2 borderless. Display options: "Window mode". |
| `Windowed` | 0 | 1 runs in a window (retail variable; Display options now sets it). |
| `OldMouseLook` | 0 | 1 uses retail's mouse look (DirectInput, re-centring the cursor) instead of raw mouse input. Mouse options: "Legacy mouse look". |
| `NoRawInput` | 0 | 1 keeps the new mouse look but reads the cursor's movement instead of raw input. It is also used automatically when raw input is unavailable. |
| `CrouchToggle` | 0 | 1: one press of Duck crouches, the next stands up (Duck still works as a hold while swimming, on a ladder or on a vehicle). Game options: "Toggle crouch". |
| `LeanToggle` | 1 | 1: one press of Lean left or Lean right leans, the next stands straight; 0: lean while it is held. Game options: "Toggle lean". |
| `LeanDistance`, `LeanAngle`, `LeanTime` | 32, 15, 0.2 | How far one leans (units), how far the view tilts (degrees), and in how many seconds. |
| `BulletTimeSpeed`, `BulletTimeLength` | 0.35, 7 | Bullet time (D-pad right, or V): how fast the game goes on, and how many seconds a full meter lasts. |
| `PanelTimeSpeed` | 0.7 | Android, one screen: how fast the game goes on while the panel is open over it, in single player. 1: no slower. |
| `ReloadKicks`, `KickTime` | 1, 0.8 | Whether Reload kicks when the weapon is full (0: no), and the least seconds between two kicks. |
| `KickForce` | 1 | How far a kick sends people back. 0: they only drop; up to 3. |
| `ZipCordRange` | 3 | How far the grappling hook (zip cord) reaches, times what it did in the original. 0.1 to 10. |
| `ZipCordWood` | 1 | Whether it holds on to wood and ladders. 0: only to the hooks that the levels have for it. |
| `VRScale` | 53.6 | In a headset: how many of the game's units a metre is. More makes the world, hands and guns look smaller; 59 is life-size. Controller options: "World size" (59 is 100). |
| `VRGunSize` | 1 | In a headset: how large the weapon and the hands are, times life. |
| `VRGunPitch`, `VRGunYaw` | 0, 0 | In a headset: degrees the weapon points higher, and farther right, than a real one would in that hand (Controller options: Gun tilt). |
| `VRSteady`, `VRRecoil` | 1, 1 | In a headset: how much of the hand's trembling is taken out of the aim (0: none; Controller options: Steady aim), and how much a shot kicks. The kick is only seen. |
| `VRDropGun`, `VRGripToggle` | 1, 0 | In a headset: 0 and the weapon stays in the hand without the grip. 1 and each squeeze drops it or takes it; 0: it is held while the grip is (Controller options: Grip toggles). |
| `VRGunRight`, `VRGunUp`, `VRGunForward` | 0, 0, 0 | In a headset: centimetres the weapon is moved in the hand. |
| `VRAimDot` | 0 | In a headset: how large a dot is shown where the weapon points; 0 for none. The crosshair's switch turns it off too. |
| `VRManualReload` | 1 | In a headset: 0 and the reload button does it all, with the animation (Controller options: Reload by hand). |
| `VRPunch`, `VRPunchSpeed` | 1, 1.6 | In a headset: how hard fists hit (0: not at all), and from how many metres a second on a swing is a punch. |
| `VRGrab` | 1 | In a headset: 0 and hands take no hold of bodies and doors. |
| `VRGrabLive`, `VRPull` | 1, 1 | In a headset: 0 and hands take hold of bodies only, not of enemies who live; and how far and how fast one must be pulled to fall (0.5: half as much). |
| `VRSteer`, `VRSteerFull` | 1, 30 | In a headset: 0 and only the stick steers vehicles; and how many degrees the handlebars turn (10-60: less is quicker). |
| `VRHolsters`, `VRHolsterReach` | 1, 1 | In a headset: 0 and no weapons hang over the shoulder and at the hip; and how near a hand must come to them (2: twice as far). |
| `VRHipDown`, `VRHipRight` | 0, 0 | In a headset: how many centimetres lower, and farther to the right, the weapon at the hip hangs. |
| `VRGrabLimp` | 1 | In a headset, single player: an enemy you grab goes limp and hangs from your hand. 0: he only stands still, held by the wrist, his gun or a leg, until you pull him over. |
| `VRSecondGun`, `VRTwins` | 1, 1 | In a headset, single player: 0 and there is only one gun at a time, in either hand; 0 and there are not two of the only pistol. |
| `VRMagazineTime` | 120 | In a headset: how many seconds dropped magazines stay on the ground. 600 or more: until the level ends. |
| `NewGuns` | 1 | 0: the guns are drawn with the original game's models (Options, Performance, Display: New gun models). |
| `VRManualBolt` | 1 | In a headset: 0 and the bolt-action rifle works its own bolt after each shot. |
| `VRKnife` | 1 | In a headset: 0 and there is no knife on your chest. |
| `VRKnifeDown`, `VRKnifeRight` | 0 | In a headset: moves the knife's sheath, in centimetres. Minus is up, and left. |
| `VRKnifeSpeed` | 1 | In a headset: how fast you must move the knife to stab and cut. Lower is easier. |
| `VRKnifeAim` | 1 | In a headset: how much a knife throw is helped onto its target. 0 is not at all. |
| `VRCloseUp` | 1 | In a headset: 0 and people keep you as far away as in the original (0.9 m or more). |
| `VRHandlingSounds` | 100 | In a headset: how loud guns are when you draw, reload and work them by hand. 0 is off, 200 twice as loud. |
| `VRScope` | 1 | In a headset: 0 and a scope fills the view when it is zoomed, as on a screen. |
| `VRScopeSize` | 1.5 | In a headset: how large a scope's glass is, 1 being as the weapon has it (to 2.5). |
| `VRScopeZoom`, `VRScopeZoomMost` | 2.5, 0 | In a headset: how much a scope enlarges before the left trigger is pulled, and with it pulled all the way (0: as good as that scope is, 5, 8 or 12). |
| `VRScopeParallax` | 0.35 | In a headset: how exactly the eye must be behind a scope: 1 as with a real one, 0 not at all. |
| `VRLeftHolds` | 1 | In a headset: 0 and a long weapon falls when the right hand lets go, also if the left one is on it. |
| `VRWatch`, `VRWatchSize` | 1, 34 | In a headset: 0 and there is no watch and no menu over it; and how wide that menu is, in centimetres. |
| `VRTakeReach` | 3 | In a headset: how many metres away the left hand can take what it points at (X). 0: X goes by where you look. |
| `VRTakeDot` | 0 | In a headset: how large a dot is shown on what the left hand would take; 0 for none. |
| `VRSpread` | 0 | In a headset: how much of a weapon's own spread there is, 0 to 1. At 0 shots go exactly where the barrel points. |
| `VRTwoHands` | 1 | In a headset: 0 and the left grip never takes hold of the weapon. |
| `VRMuzzleFlash` | 0.35 | In a headset: how large muzzle flashes are; 1 is what the monitor's would be. |
| `VRCuff` | 0.12 | In a headset: how much of her forearms is seen, up to 1. |
| `VRSnapTurn`, `VRTurnSpeed` | 0, 120 | In a headset: how many degrees a push of the right stick turns, or 0 to turn smoothly, at so many degrees a second (Controller options: Smooth turning, Turning speed). |
| `Ragdolls`, `RagdollForce` | 1, 1 | Bodies fall as they are pushed (0: the original death animations), and how hard. |
| `RagdollMuscles`, `RagdollWeight` | 1, 1 | How long the dying stagger and hold their wounds (0: they drop at once), and how heavy bodies are. |
| `RagdollCatch` | 1 | How long the dying hold on to walls and edges to stay up (0: they do not try; at most 3). |
| `DoorPhysics`, `DoorSwing` | 1, 1 | Doors swing: kicked open, pushed, held by hand in a headset (0: as in the original); and how freely (2: twice as long). The server's, in multiplayer. |
| `RagdollLegs` | 1 | How much a falling body holds its legs together (0: they are loose; at most 3). |
| `RagdollSpine` | 1 | How firmly a body's hips, stomach and chest hold together (0: loose, as before 1.0.15; at most 3). |
| `BloodAmount` | 1 | Mist, spray and stains from bullets (0: the original game's only; at most 4). |
| `Bruises` | 1 | Fists and feet leave bruises. 0: they do not. |
| `BodySounds` | 1 | How loud bodies are as they fall and are hit, times. 0: not at all. |
| `BloodStay` | 1 | Blood stays until the level ends. 0: it fades after a while, as before 1.0.92. |
| `BloodStains` | 2000 | How many stains are kept before the oldest fade, 100 to 4000 (1000 on Quest and Android). |
| `BloodSnow` | 1 | How far blood soaks into snow, up to 3. 0: it only lies on top, as before 1.0.101. |
| `CassetteRunner` | 0 | 1: the Cassette Runner was found and can be chosen. |
| `PistolGore` | 0 | 1: pistols tear bodies up as other guns do. 0: small holes, and nothing comes off. |
| `GoreChunks` | 1 | How many bits bullets tear out (0: none; at most 3). |
| `ProjectileBullets` | 1 | Bullets fly (0: they are there at once, as in the original); single player. |
| `BulletSpeed` | 12000 | How fast the player's go, units a second (a person is about 100 units tall). |
| `EnemyBulletSpeed` | 5000 | How fast everybody else's go. |
| `RifleBulletSpeed` | 1.4 | How much faster those of rifles go, times. |
| `BulletTimeBullets` | 0.4 | How fast bullets go in bullet time, times: besides the game's own slower pace. |
| `EnemyBulletLead` | 0.8 | How well enemies aim ahead of who runs (0: at where she is, 1: at where she will be). |
| `EnemyBulletSize` | 5 | How much wider than her body a standing player is to bullets, units. |
| `BulletSize` | 0.6 | How large bullets are, and how thick their streaks and wakes (0.2 to 3). |
| `BulletTrails` | 1 | How bright streaks and wakes are (0: none; at most 2). |
| `DebrisAmount` | 1 | How much bullets break off walls and things (0: the original's; at most 3). |
| `DebrisTime` | 10 | How many seconds pieces lie there. |
| `Gibs` | 1 | How readily limbs and heads come off (0: never; at most 3). |
| `ThirdPerson` | 0 | 1: third person, over the shoulder. First / third person (B) turns it on and off, as does the cheat `mpasscam`. |
| `ThirdPersonBack`, `ThirdPersonSide`, `ThirdPersonUp` | 82, 21, 6 | Third person: how far the camera is behind her, to her side and above her eyes. |
| `ThirdPersonFeet` | 1 | Third person: 0 leaves her feet to the original animations, which slide. |
| `ThirdPersonLeft` | 0 | Third person: 1 puts the camera over her left shoulder. Swap shoulder changes it. |
| `VehicleBody` | 1 | In first person on a flat screen: the motorcycle or snowmobile and her legs are seen below her. 0: only the handlebars, as in the original. |
| `Prone`, `Slide`, `Dive` | 1, 1, 1 | Lying down, the slide and the dive. 0: without it (`Prone` 0: without all three). |
| `CrawlSpeed` | 1 | How fast she crawls. 2: twice as fast. |
| `GyroAim`, `GyroSpeed` | 1, 1.5 | Aiming by turning the handheld (0: off), and how far the view turns for it. |
| `Rumble` | 1 | How strongly shots, hits, kicks, reloads and jumps are felt in the hands, 0 to 1. 0: not at all. |
| `ZoomHold` | 1 | Zoomed for as long as the Zoom button is held; next and previous weapon change a scope's step then. 0: each press is a step, and out after the last. Controller options. |
| `QuickSwitch` | 0 | 1: next/previous weapon switch at once, without confirming. Game options: "Quick weapon switch". |
| `PadLookSpeed` | 1 | Controller: right-stick turn rate (times 180 degrees a second across, 120 up and down). Controller options. |
| `PadInvertY` | 0 | Controller: 1 inverts the right stick's up and down. Controller options. |
| `PadLookDeadZone` | 0.15 | Controller: the right stick's dead zone (0-0.9 of its travel). Controller options. |
| `PadMoveDeadZone` | 0.2 | Controller: the left stick's dead zone. Past three quarters of its travel the player runs. Controller options. |
| `PadLookCurve` | 2 | Controller: right-stick response; the deflection is raised to this power (1 = linear). |
| `VSync` | 0 | `d3d9.ren` and `opengl.ren`: 1 waits for the display's refresh. Read when the renderer starts. |
| `Antialiasing` | 0 | `d3d9.ren` and `opengl.ren`: multisample antialiasing, 0 (off), 2, 4 or 8. Read when the renderer starts. Advanced display options. |
| `EnableScreenTinting` | 1 | 0 draws screen tints with an overlay (the Intel graphics fix). Applies only with `d3d7.ren`. |
| `EnableLightScale` | 1 | 0 turns light scaling off (the Intel graphics fix). Applies only with `d3d7.ren`. |
| `ConsoleBackdrop` | 0 | The developer console's background: 0 or 1 the menus' blank tag, 2 black. |
| `BigHeadMode` | 0 | Heads drawn 1.8 times this size (0 is off). Ignored in multiplayer. Also a server variable; the console passes it on. |
| `DisplayTriggers` | 0 | Server: 1 draws trigger volumes as yellow boxes. |
| `MasterServer` | `master.333networks.com,master.errorist.eu` | The master server, or up to three with commas between them (the next is asked when one does not answer), for the internet server list and for hosted games (`host` or `host:port`; `none` turns it off). |
| `NetJoinAddress` | (empty) | Native builds: the address last typed in Join LAN > Join address. |
| `NetJoinPassword` | (none) | The password `+connect` uses to join a locked server. |
| `ModPatchNum` | 0 | The last modern config version applied (now 1.5); it drives one-time upgrades of an old config. Leave it alone. |
| `FramerateLock` | (gone) | The old on/off limit. An old config's `FramerateLock 0` becomes `FramerateLimit 0` once. |

## Display and window

| Variable | Default | What it does |
|---|---|---|
| `RenderDll` | `d3d9.ren` (modern), `d3d.ren` (retail) | The renderer. The modern build has `d3d9.ren` (default), `opengl.ren` and `d3d7.ren`; a config naming `d3d.ren` gets `d3d9.ren`. |
| `ScreenWidth`, `ScreenHeight` | 640, 480 | The screen mode. |
| `BitDepth` | 16 | The screen's colour depth. |
| `FovX`, `FovY` | 90, 78 | The game camera's field of view, in degrees. The modern build widens the horizontal one for wide screens. |
| `HardwareCursor` | 0 | 1 uses the hardware cursor in menus (`DisableHardwareCursor 1` forbids it). |
| `TripleBuffer` | 0 | `d3d7.ren`: 1 uses two back buffers. |
| `ForceClear` | 0 | 1 clears the whole screen every frame. |
| `LetterBox` | 0 | 1 forces the cinematic letterbox bars on. |
| `ScreenFadeAtLevelStart` | 1 | 0 skips the fade-in when a level starts. |
| `DynamicLoadScreen` | 1 | 0 shows a still loading screen instead of the animated one. |
| `PerformanceLevel` | 1 | The overall detail preset, 0-2. It also sets how many effects (such as gibs) are made. |

## Rendering

| Variable | Default | What it does |
|---|---|---|
| `32BitTextures` | 1 (modern), 0 (retail) | 1 keeps textures at 32 bits instead of 16. Display options: "Texture depth". |
| `Bilinear`, `Trilinear`, `Anisotropic` | 1, 0, 0 | Texture filtering. Advanced display options: "Texture filtering". |
| `MipmapOffset` | 0 | Skips the most detailed mip levels; higher is blurrier. |
| `MaxTextureSize` | 16384 | The largest texture side kept. |
| `GroupOffset1` ... `GroupOffset6` | 0 | Mip levels dropped from the world, weapon, character, prop, effect and sky textures; added to each texture file's own offset (0 or 1), and below 0 the result is 0. Texture resolution's sliders (slider 3 - offset); Low/Medium/High/Ultra set them. |
| `DetailTextures` | 1 | Detail textures on the world. Advanced display options. |
| `LightMap` | 1 | Lightmaps on the world. |
| `DynamicLight` | 1 | Dynamic lights. |
| `FastLight` | 0 | 1 uses cheaper dynamic lighting on the world. |
| `MaxModelLights` | 4 | Dynamic lights per model. |
| `EnvMapEnable` | 0 | Environment maps (chrome) on models. Advanced display options. |
| `EnvMapWorld` | 1 | Environment maps on the world. |
| `DrawPortals` | 1 | Mirrors. Advanced display options. |
| `DrawShadows` | 0 | Model shadows. Advanced display options sets it, together with `MaxModelShadows`. |
| `MaxModelShadows` | 1 | Model shadows on or off. Cinematics turn it off; the modern build turns it back on afterwards. |
| `ModelShadowProj` | 0 | 1 uses projected model shadows. |
| `Saturate` | 0 | 1 doubles the brightness ramps ("saturated" lighting). |
| `LightSaturate` | 1 | Lightmap brightness scale. |
| `ModelLODOffset`, `LodOffset`, `LODScale` | 0, 0, 1 | Model level-of-detail bias and scale. |
| `FarZ` | 10000 | The far clip distance. Each level sets its own. |
| `FogEnable` | 0 | Distance fog. Each level sets it, with `FogR`, `FogG`, `FogB`, `FogNearZ`, `FogFarZ`. |
| `DrawSky` | 1 | 0 hides the sky. |
| `DrawWorld`, `DrawModels`, `DrawGuns`, `DrawSprites`, `DrawParticles`, `DrawPolyGrids`, `DrawLineSystems`, `DrawCanvases`, `DrawWorldModels` | 1 | 0 hides each kind of object (`DrawGuns`: the weapon in your hands). |
| `Wireframe` | 0 | 1 draws everything as wireframe. |
| `LightmapsOnly`, `DrawFlat` | 0 | Debug views: lightmaps only; flat shading. |
| `ShowPolyCounts`, `ShowTextureCounts` | 0 | Print polygon and texture counts. |
| `OptimizeSurfaces` | 0 | `d3d7.ren`: 2D surface optimisation. The modern build sets it to 1 at start-up (text draws in black boxes otherwise). |

## Sound and music

| Variable | Default | What it does |
|---|---|---|
| `SoundEnable`, `MusicEnable` | 1, 1 | Sound and music on or off. Sound options. |
| `SoundVolume` | 70 | Effects volume, 0-100. Sound options. |
| `MusicVolume` | -1100 | Music volume. Sound options. |
| `Sound16Bit` | 1 | Sound quality. Sound options. |
| `SoundFilters` | 0 | Reverb and filters by area. Performance options. |
| `Max3DVoices`, `MaxSWVoices` | 16, 32 | Sound voices. |
| `ReverbLevel` | | Reverb level (the launcher passes it). |
| `DisableSound`, `DisableMusic`, `NoMovies` / `DisableMovies` | 0 | 1 turns sound, music or the intro movies off (the launcher's "Advanced" options). |

## Input

| Variable | Default | What it does |
|---|---|---|
| `MouseSensitivity` | 5 | Mouse sensitivity, 0-10. Mouse options. |
| `MouseInvertY` | 0 | 1 inverts the mouse's up and down. Mouse options. |
| `MouseLook` | 1 | Mouse look. Mouse options. |
| `InputRate` | 20 | Smoothing of input read through DirectInput: the least time between samples, in ms. In the modern build that is the mouse wheel (and the mouse with `OldMouseLook`). Mouse options: "Mouse smoothing" (retail), "Wheel smoothing" (modern). |
| `LookSpring` | 0 | 1 centres the view when you stop looking. Keyboard options. |
| `NormalTurnRate`, `FastTurnRate`, `LookUpRate` | 1.5, 2.3, 2.5 | Keyboard turning and looking speeds. Keyboard options. |
| `VehicleAction` | 1 | 0: motorcycles and snowmobiles as in the original game: no guns on them, and an animation to get on and off. |
| `VehicleTurnRateScale` | 1 | Vehicle steering speed. Mouse and keyboard options. |
| `RunLock` | 1 | Always run (Run then walks). Game options. |
| `JoystickDisable` | 0 | 1 turns DirectInput joysticks off (retail). The modern build uses only its own XInput controller and has no DirectInput joysticks. |
| `CursorCenter` | 1 | Re-centre the cursor every frame (retail mouse look). The modern build sets it to 0 unless `OldMouseLook` is 1. |

## Game and HUD

| Variable | Default | What it does |
|---|---|---|
| `Difficulty` | 1 | 0 easy to 3 very hard. Game options. |
| `Subtitles` | 0 | Subtitles. Game options. |
| `Gore` | 1 | Blood and gore. Game options. |
| `FadeBodies` | 0 | Bodies fade away. Game options. |
| `HeadBob`, `WeaponSway` | 1, 1 | Head bob and weapon sway, 0-1. Game options. |
| `HUDLayout` | 0 | HUD layout. Interface options. |
| `PickupMessageDuration` | 5 | Seconds a pickup message stays. Game options. |
| `ObjectiveMessages` | 1 | Show a message when the objectives change. Game options. |
| `MaxNumMessages` | 5 | Message lines kept on screen. |
| `CrosshairStyle`, `CrosshairColorR/G/B`, `CrosshairAlpha`, `CrosshairDynamic` | | The crosshair. Crosshair options. |
| `ShowHUD`, `VRShowHUD` | 1, 0 | The HUD: health, ammunition, crosshair, messages, timers; the second is for a headset. Subtitles, menus and what a scope or a mask covers stay. Interface options, and the menu on the watch. |
| `DrawInterface` | 1 | 0 hides the whole HUD (for screenshots). |
| `SkipTitle` | 0 | 1 goes straight to the main menu. |
| `Tracers`, `ShellCasings`, `MuzzleLight`, `EnableWeatherFX` | 1 | Effects on or off. Effects options. |
| `DebrisFXLevel` | 2 | Debris amount, 0-2. Effects options. |
| `BulletHoles` | 300 | Bullet marks kept (the modern build makes it at least 100). |
| `BigBlood` | 0 | 1: much more blood (also the `mpexorbitantamounts` cheat). |
| `EnableDamageFX` | 1 | 0 turns damage screen effects off (poison, stun, sleep, burn). |
| `PlayerGravity` | -2000 | The player's gravity. |
| `FallDamageMinHeight`, `FallDamageMaxHeight` | 300, 500 | Falls higher than the first hurt; the damage grows up to the second. |

## Multiplayer

| Variable | Default | What it does |
|---|---|---|
| `NetPlayerName` | Player | Your name. Player setup. |
| `NetPlayerModel`, `NetPlayerSkin`, `NetPlayerHead`, `NetPlayerTeam` | | Your character and team. Player setup. |
| `UpdateRate` | 6 on first run | Server updates a second to ask for (2-60). Player setup: "Connection speed". |
| `CSendRate` | 7 | Your position updates to the server a second. |
| `AutoWeaponSwitch`, `AutoAmmoSwitch` | 1, 1 | Switch to a better weapon or ammo when you pick it up. |
| `IgnoreTaunts` | 0 | 1 neither plays nor sends taunts. |
| `connect` | | `+connect <address>` joins a server at start-up. |
| `NetPort` | 27888 | The port a hosted game uses. Host options. |
| `NetSessionName`, `NetPassword`, `NetUsePassword` | | A hosted game's name and password. Host options. |
| `NetMaxPlayers` | 8 | Players on a hosted game. |
| `NetGameType` | 2 | Hosted game type: 2 deathmatch, 1 co-op assault (H.A.R.M. vs. UNITY). Native builds, tactical: 3 H.A.R.M. vs. UNITY, 4 deathmatch, 5 last one standing, 6 team elimination, 7 all in turn. For headsets: 8 H.A.R.M. vs. UNITY, 9 deathmatch, 10 last one standing, 11 team elimination, 12 all in turn. |
| `NetRounds`, `NetRoundTime` | 5, 180 | Tactical games by rounds: how many win a level, and the seconds of one (0: no limit). Host > Game options. |
| `NetBots` | 0 | Native builds, experimental: how many bots are in a game you host (0-15). Host > Bots, or Escape > Bots in a game you host, sets this and most of the next ones. They walk about, fight, die and come back; they climb ladders, jump and open doors. The first time on a map they need some seconds to find their way; the game keeps it in the folder `Routes`. Set it before hosting (`autoexec.cfg`, or `+NetBots 3`): the console does not open in multiplayer. |
| `NetBotReaction`, `NetBotSpread` | 0.5, 3 | Native builds: how good bots are. Seconds until one shoots at whom he sees, and how many degrees beside him the shots may go. Harder: 0.2 and 1. Easier: 1 and 6. |
| `NetBotMoves` | 1 | Native builds: 0 for bots that do not lie down, slide, dive, lean or kick in tactical games. They still crouch and take cover. |
| `NetBotHearing` | 1 | Native builds: how well bots hear shots and running steps. 0: not at all; 2: twice as far. Walk or crouch and they do not hear you. |
| `NetBotRespawn`, `NetBotShoot` | 3, 1 | Native builds: seconds until a dead bot comes back; 0 for bots that do not shoot. |
| `NetBotsMakeRoom` | 0 | Native builds: 1 and each person who joins takes the place of one bot. |
| `NetBotsFollow` | 1 | Native builds: in team games, how many bots of your team stay with you, and with each other person. 0: none. |
| `NetBotAggression` | 1 | Native builds: 2 and bots come after you, 0 and they keep to cover. |
| `NetBotDives`, `NetBotSlides`, `NetBotLeans`, `NetBotLies`, `NetBotKicks` | 1 | Native builds: how often bots do it in tactical games. 0: never; 2: twice as often; up to 4. |
| `NetBot1Name`, `NetBot1Figure`, `NetBot1Team`, `NetBot1Weapon` | Avery, HARMGUARD,ACTION, 0, Any | Native builds: who the first bot is; `NetBot2Name` and so on for the others, up to 15. Team: 0 either, 1 UNITY, 2 H.A.R.M. Weapon: a gun it always comes in with, such as `Sterling` or `AK47`. |
| `NetEndFrags`, `NetEndTime`, `NetEndScore` | 25, 15, 50 | When a hosted game ends. Host options. |
| `NetFriendlyFire`, `NetWeaponsStay`, `NetHitLocation`, `NetAudioTaunts`, `NetFallDamageScale`, `NetRunSpeed`, `NetRespawnScale` | | A hosted game's rules. Host options. |
| `SendBandwidth` | 0 | Server: the bandwidth to use, set by the host options' connection choice. |
| `Say` | | Server: `serv Say <text>` sends a message from the host. |

## Debugging

| Variable | Default | What it does |
|---|---|---|
| `DebugLevel` | 0 | How much debugging text the engine and game print. |
| `ShowTickCounts` | 0 | Timing counters (also the `ShowTicks` command). |
| `ShowTiming` | 0 | Client and server timing printouts. |
| `ShowConnStats`, `ShowPing`, `ShowThruput` | 0 | Network statistics. |
| `ShowGameTime`, `ShowMemStats`, `ShowFileAccess` | 0 | Print the game time, memory use or every file opened. |
| `InputDebug` | 0 | Print input device activity. |
| `PlayerDims` | 0 | 1 draws the player's bounding box. |
| `CanShowDims` + `ShowDims` | 0 | Server: both 1 draw every object's bounding box. |
| `ShowTriggers` | 0 | Server: print trigger messages (`FilterTriggerMsgs` narrows them). |
| `DamageScale`, `HealScale` | 1, 1 | Server: multiply all damage and healing. |
| `TimeScale` | 1 | Server: game speed. |
| `WorldTime`, `WorldTimeSpeed` | -1, -1 | Server: force the hour of day, and how fast it passes. |
| `UpdateServer` | | See the `UpdateServer` command: 0 freezes the local world. |
| `alwaysfocused` | 0 | 1 keeps the game running while its window is in the background. |
| `HighPriority` | 0 | 1 runs the game at high process priority. |
| `ErrorLog`, `AlwaysFlushLog` | 0 | Write errors to a log file; flush it after every line. |
| `LatencySim`, `DropRate` | 0 | Simulate network lag and packet loss. |

## Variables that do nothing

The engine creates these, but nothing in this source reads them: `MaxFPS`
(the frame-rate limit is `FramerateLimit`), `ShowFrameRate` (the modern
`ShowFramerate`, which is the same variable, does work), `Gamma`,
`ImpactFXLevel`, `ConsoleEnable`, `ModelTransitionMS`, `Software`.
