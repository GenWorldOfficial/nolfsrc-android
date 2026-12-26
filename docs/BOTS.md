# Multiplayer bots

Matches for one who plays alone: up to 15 bots and the player, on the machine that hosts.
They move as players do, dives and all, and a menu sets them up. **Experimental: on the
`bots` branch, in no release until it is ready.**

**State: all five steps done (1.0.30); of step 2 what they cost on the Thor is open.** Keep this line, the steps' ticks and "Found out" current.

## The steps

Each ends with a build to play, a number in `VERSION`, and a push.

### 1. One bot

He spawns, walks about one map, shoots, dies and comes back. `001ThePad_DM`, tactical
deathmatch (`NetGameType` 4).

- [x] **1.1 A player without a connection.** Way A below. `NetBots` (0) says how many, 0 to 15.
      They join, are on the score list, go to the next level, and leave.
- [x] **1.2 He is there:** at a spawn point, with a name on the score list, seen by the host
      and by a guest (`PLAYERS=2 dev/mp.sh`). He leaves without a trace when the level ends.
      Each has a figure of his own and the default weapon in hand. He stands still.
- [x] **1.3 He can be hit** where he is seen, dies, counts as a frag, and comes back
      after `NetBotRespawn` seconds (3).
- [x] **1.4 He moves:** towards a point, on the floor, not through walls, down stairs. Look at
      it from the host's side and a guest's: smooth, with the legs going the right way.
- [x] **1.5 He goes round the map** between spawn points and weapons, by whatever is simplest
      (straight lines with a clear way): real routes are step 2.
- [x] **1.6 He shoots** at whom he sees: turns to him, with a delay and a spread, reloads.
- [x] **1.7 Checks:** ten minutes without a crash; games without bots as they were; a guest
      who joins late and one who leaves.

### 2. Everywhere, and fifteen of them
- [x] Routes made by the game itself for each map, kept in a file; jumps, ladders, doors. (Lifts: none
      to ride, see "Routes".)
- [x] 15 bots on every map.
- [ ] What they cost on an AYN Thor: only he can measure that. (AYN Odin 3: 15 bots in several modes, a
      steady 60 frames a second, 32 degrees Celsius, the fan stays off.)

### 3. As players fight
- [x] Prone, slide, dives, leaning, the kick, in tactical games; crouching in all.
- [x] Dodging, cover, weapons he likes, hearing.

### 4. The menu
- [x] Done (1.0.29): "The menu (tried)" below.

How many (1 to 15), and whether they make room for people who join; difficulty (aim,
reaction, aggression); how often they dive, slide, lean, lie down; each one's name, figure,
team and weapon; presets: Easy, Normal, Hard, Acrobat. Under Host and Host tactical game.

### 5. Teams
- [x] Done (1.0.30): "Teams (tried)" below.

H.A.R.M. vs. UNITY with its intelligence items, Team Elimination, and following a player.

### Later, perhaps
Bullets that fly (M-P5-38) in matches with nobody but bots. They are for single player now,
because client and server share them through memory (`src/modern/shots.h`); with the host
alone in the game that holds here too.

## Found out

Read from the code, not tried yet, except where it says so.

### What a player is

- `CGameServerShell::OnClientEnterWorld` (`GameServerShell.cpp`) makes a `CPlayerObj` for an
  `HCLIENT`; `m_aClients` has the handles, and `GetFirstNetPlayer`/`GetNextNetPlayer` go through
  it. Scores, rounds and shots (`P6Tac_Shot`) all use those two: who is in the list takes part.
- `CPlayerObj` uses its `m_hClient` in some 90 places: to send it messages, for its id, and for
  its keys (`IsCommandOn`). Many functions return at once without one.
- Everybody hears of a player by `MID_PLAYER_ADDED` (name, client id, object, frags, team) and
  of a frag by `MID_PLAYER_FRAGGED` (`CDestructible::ProcessPlayerDeath`), both by client id.
- The game shows 16 players at most (`MAX_MULTI_PLAYERS_DISPLAY`); its arrays hold 128.

### Three ways to have one without a person

- **A. A client in the engine without a connection: done so (1.1), and it works.** A `Client`
  whose `m_pConnection` is null: the engine sends nothing to one of those, so no made-up
  `NetConnection` is needed. All of `CPlayerObj` works as it is: ids, names, messages to
  nowhere. And a bot can press keys: `si_IsCommandOn` reads `m_CommandStates` of the `Client`.
  See "The client of a bot".
- **B. A `CPlayerObj` without a client.** Every one of the 90 places needs a look, and ids
  must be made up. More work, and easy to miss one.
- **C. Copies of the game as clients.** Works at once, but 15 of them is too much for any
  handheld. Useful as a comparison: `PLAYERS=3 dev/mp.sh`.

### The client of a bot (tried)

- `src/engine/server/smgr.cpp`, at its end: `bot_Add`, `bot_Remove`, `sm_UpdateBot`. The game's
  half gets them by `plat_BotEngine()` (`src/modern/bots.h`).
- The engine waits for two things before a client is in the world, at each level anew: that he
  has all files (`sm_PrepClientEnterWorld`), and his answer to the list of them (`m_Unknown3BC`
  3, `sm_UpdateClientState2`). For a bot both are taken as said.
- The engine does not write him updates of the world: a sound written to a client is kept until he
  says it has ended, which a bot never would. But an update also keeps the objects around a client
  awake, so `sm_UpdateBot` does that part, around `m_Position` (`SetClientViewPos`, which
  `CPlayerObj::Update` sets once he has respawned). Not seen at work yet: that wants a door beside a
  lone bot.
- `KickClient` does nothing to him, for it closes the connection. `NetBots` is how he goes.
- What a client does by the game's handshake and `MID_PLAYER_MULTIPLAYER_INIT`, `P6Bots_Update`
  does for him, once in each level: `FinishHandshake`, `CPlayerObj::P6BotInit` (name, figure,
  skins), `SendPlayerInfoMsgToClients`, `Respawn`.
- When a level has ended he is always `ReadyToExit`, or all would wait for him.
- `NetMaxPlayers` counts connections, so bots take nobody's place; the 16 of the score list they do.
- The console does not open in multiplayer: `NetBots` is for the menu (step 4), the command line or `autoexec.cfg`
  until there is a menu (step 4).

### Coming in (tried)

- Two things a client does when told, the server does for a bot: turn the way the start point
  looks (`Respawn`), and take the weapon in hand (`ChangeWeapon`).
- Start points hang above the floor, up to 314 units (001ThePad). The original looks for people
  around the point itself, so it takes one for free while somebody stands under it. People walk
  away; bots stood on heads and inside each other. With bots in the game `IsPositionOccupied`
  looks at the floor below (`P6Bots_Floor`).
- 001ThePad has some 15 places for 16 players, and the original kills who stands on the one it picks. With
  bots in the game one comes in beside it (`P6Bots_Place`).
- `MoveObjectToFloor` stops on people, and on one's own hit box, which is still where one was: who
  drew his own start point again at a new round hung a head's height up. A client falls; a bot has
  no gravity yet. `P6Bots_ToFloor` sees to it, for people too where there are bots.
- Two test games must not start in the same second: both unpack `/tmp/cres.dll`.

### Moving

- A player's movement is made by **his own client** (`CMoveMgr`, `src/game/ClientShellDLL`): the
  server is told where he is and pulls its object there (`CPlayerObj::UpdateMovement`). For a
  bot the server must move him: gravity, steps, sliding along walls, jumping, water, ladders.
  Single player's enemies are moved on the server (`AIHumanStrategy`, `MoveObject`): a model
  for how.
- His speeds must be the players' own, prone and slides included (`P5Stance_Speed`).

### Moving a bot (tried)

- `object/p6_botmove.cpp`, `CPlayerObj::P6BotMove`. The server's physics are the client's: with
  `FLAG_GRAVITY` and a speed over the floor set at each update, he slides along walls, climbs
  stairs and falls. The keys he "holds" (`BotEngine::Keys`) and `P6Tac_Body` make the legs go.
- `P6BotMove_Walk` walks a straight line in thought, by rays each 24 units: at the shins, the
  head and across; the floor below; no drop over 250; no liquid (bots drowned in the pool of
  `001ThePad_DM`); up to 60 high he jumps. Rays must leave volumes out (`OT_CONTAINER`), or they
  stop at the water's face and take it for a floor.
- He goes to start points and pickups he can walk to straight, or where there is room and he has
  not been. In a minute on seven maps: none through a wall, none stuck for long, 50 to 110
  different squares of 200 units each. That is how he goes where no route is known, and when he
  dodges; the rest is by routes.

### Routes (tried)

- `object/p6_botnav.cpp`. From all start points and pickups it stands a person on a grid of 64
  units and tries eight ways on from each spot (`Walks`, `Leaps`); in doorways and passages the
  grid is 32; ladders get a column of spots each 40 units (`Ladder`). Last, `Parts` and `Stitch`
  look for ways between parts that came out apart. A level that would need more than 60000 spots
  (Great Wall) is begun again with a grid of 128.
- 4 ms of work in each update, only while there are bots: 1 to 17 seconds for most levels, 35 for the largest. Bots
  go straight ways meanwhile. Then it is kept in `Routes/<number>.way`, beside `Save`; the number is made
  from the ladders, doors and start points of the level. **Change `c_nMagic` with anything that changes
  the ways,** or old files are used on. To start afresh, delete the folder.
- **A ray exactly in the plane of a wall's edge hits what is not there.** Levels are built on lines
  of 16, 32 and 64, and the grid lay on them: on Stasi 60 in 100 places could be reached, and 83
  with the grid 0.37 units off (`c_fOff`).
- What a person can do, and so what counts as a way: steps of 32, jumps onto 82, falls of 250, leaps
  of 150 (185 to lower ground).
- Doors that move count as open. `AtDoor` presses the use key at those that want one, and the others
  open by their triggers. Doors that begin open (`DF_STARTOPEN`) and locked ones count as walls.
- One search (A*) goes on at a time, 6000 spots in an update. If there is no way to a place, the search
  knows every spot he can get to, and picks one of those. He asks for the next route 10 spots before the end.
- Where a bot gets nowhere, that way is dear for 40 seconds, and closed after four times
  (`P6BotNav_Failed`), but not if somebody stood in it. Bots who meet keep to the right. Who is wedged
  in for 10 seconds is put on the nearest spot.
- **What it costs** (this PC, Linux, 15 bots): about 0.03 ms for each bot in an update once the routes are
  known, so half a millisecond of 16.7, and up to five times that while they are worked out; the longest single
  update 9 ms. A search takes under 0.3 ms. What drawing 16 people costs was not measured: a hidden screen says
  nothing about it.
- All 37 levels were played by 15 bots who shoot, half a minute each: none went through a wall, none had
  to be freed. How many of a level's places can be reached from each other: over 90 in 100 on 15, 60 to 90
  on 18, fewer on Castle (46), 06Storm (44, not looked into), Cloud-City (19) and Zipper (11).
- A shot told of while a level loads was lit through a light grid that was not there, and the game
  crashed (`ClientCommonLT::GetPointShade`): seen once, at a change of level. It says "no world" now.
- **There is no lift to ride.** The only one in the 37 levels (Abduction, `Door14`) goes up in a shaft
  that is closed at the top.
- **Not reached:** the other islands of Cloud-City, and likely Zipper's (zip cords, a gadget), the other fort of Castle (its
  drawbridges come down only when somebody works them), the upper floor of Abduction from below.

### Seeing and shooting (tried)

- `object/p6_botfight.cpp`, `CPlayerObj::P6BotFire`. Shots go from the eyes, as a person's do in
  a tactical game, and to the target itself: going where he looks, they were behind anyone who
  ran, and `NetBotSpread` 0 hit 15 in 100. Now 0 hits about 24 in 100, 3 about 15, 12 about 2, at
  a middle distance of 1100; the rest is the weapon's own spread.
- `CWeapon::Fire` fills an empty clip by itself; a bot waits out the 2 seconds a reload takes.
- Without ammunition he goes to where things lie. He uses guns only: no grenades or gadgets.
- **Rounds began before the host was in.** Bots are there at once, so round 1 began while he read
  his briefing, `EverybodyAgain` respawned him before `MultiplayerInit`, the game took him for a
  single player, autosaved, and crashed saving a bot (or another guest: no bot is needed for it).
  Now nobody is respawned who has not come (`P6HasCome`), and with bots a first round waits for a
  person.
- In `01Constructionsite_AM` the teams hardly met: one starts a floor above the other, and no
  straight way leads there. With routes they do, by the ladder.
- **Eleven minutes** (Linux): 15 bots with a guest, about 350 frags and a change of level by the
  frag limit; and 8 bots by rounds, ten rounds. No crash, memory steady. Rounds of 60 seconds
  mostly end by the clock. A guest who joins late is shot at like anybody, and one who leaves is
  gone from the list; without bots a game is as it was. Not tried: Windows, Android, handhelds.
- Tests: a crash there leaves a save in `run/mp1/Save`, which shifts the main menu by a line, and
  `dev/mp.sh` then quits the game. Delete it.

### Fighting (tried)

- **How he holds himself:** `object/p6_botstance.cpp` does on the server what `cshell/p5_stance.cpp`
  and `p5_lean.cpp` do for a person, with the same speeds and times, and hands it to
  `CPlayerObj::P6BotMove` (`BotPose`), which sets what `CP_BODY`, `CP_LEAN` and the Duck key would.
  A slide or dive begins only at a run and where the way is clear for all of it, by
  `P6BotMove_Walk`: nobody dives off a roof.
- **The middle of him moves** with how low he is (53, 31.5 or 14 over the floor). Everything about ways
  counts from where it would be if he stood (`P6BotStance_Stood`), or he "falls" off his route by lying down.
- `CAnimatorPlayer::SetDims` made whoever lay 31.5 high again with the next animation, and he hung 17
  over the floor. Mended for bots; where a person is, his own client says.
- **Until 1.0.27 bots hardly saw who lay down:** they looked for him 40 units under the floor.
- **Plans** (`p6_botfight.cpp`): for some seconds each he goes to and fro, kneels, lies (over 700 away) or
  takes cover. Hit or aimed at he may dive; after somebody he slides; within 82 he kicks. How much
  he likes the one or the other, and which weapon, is his own and the same in every game (`Likes`).
- **Cover** (`p6_botwits.cpp`): 16 ways, up to six distances, by rays from the enemy's eyes. Three kinds:
  behind something low (he gets up to shoot), round a corner (the edge is found by halving; he stands 17
  behind it and leans out), or just out of sight, to reload. One bot looks for it in an update.
- **Hearing:** shots as far as `AIFireSndRadius` of the weapon, 350 with a silencer, running steps 700; half as far
  through a wall, and a tenth of the distance off. Walking, crouching and crawling are silent.
- He uses guns only, still: no grenades, rockets or gadgets.
- **Standing about:** at first half of them stood still in a fight on small maps, behind cover where they were
  seen, or lying too long. Now a quarter to a third, and nearly all of that lying, kneeling or behind cover.
- All 37 levels, 27 seconds each with 15 bots: no crash, none through a wall, none had to be freed. 15 bots cost
  0.3 ms of an update (this PC, Linux); once a level, as they all come in, one of 60 ms.

### The menu (tried)

- Host > Bots, and Escape > Bots in a game one hosts: `cshell/p6_botmenu.cpp`, two pages. Host
  tactical game opens the same Host page, so it needs nothing of its own. The pages' layouts are in
  `src/modern/data/ATTRIBUTES/LAYOUT.txt.patch`; `native/tools/gamedata.py` puts them into the program.
- Everything in it is a console variable of the host's, told to his server every second
  (`cshell/p6_bots.cpp`), names before `NetBots`: so a change in the middle of a game counts at once.
  A bot whose name, figure or team changes leaves and comes in again as the other, with no frags.
- A preset is not kept anywhere: it sets the sliders, and the page shows the one they are at, or
  "Your own".
- Who they are unless said otherwise is in `src/modern/p6_botwho.h`, for the server and the menu.
  A figure that does not exist, or an empty name, is the usual one; an unknown weapon is none.
- 1 in the "how often" variables (100 % in the menu) is step 3 as it was. In 50 seconds with 12 bots on
  ThePad: Easy 14 kills, Normal 58, Hard 92; with all moves at 0 nobody lay, slid, dived, leaned or kicked.
- A bot's own weapon comes with what a player's first weapon has in it; when that is shot he goes on
  with the default one, and looks for more.
- A text in `cres/*.rc` goes through a formatter: a percent sign is `%%`.

### Teams (tried)

- **The briefcase is not carried.** In all 18 team maps each side has one `Intelligence`, photograph only
  (`PhotoOnly`), for the other team (`PlayerTeamFilter`; 1 is UNITY, 2 H.A.R.M.). A photograph with the
  camera glasses gives `NetIntelScore` points on the spot; the thing vanishes and is back after 30 seconds.
  For a bot: stand still, look at it from up to 450 away for 1.2 seconds, then the message the glasses send
  (`Gadget`). He does not put glasses on, so nobody sees him do it but by his standing there.
- **Who does what** (`object/p6_botteam.cpp`), by his place in the team, always the same: first those who
  follow people (`NetBotsFollow` each), then of every three one runs for the briefcase and
  shoots on the way without stopping, one goes for it but fights whom he meets, and one guards their own, from post to post
  within sight of it. While the case is away they walk about.
- **By rounds:** in threes, one ahead and two after him; who sees an enemy calls those of his team within 3000.
  After 40 % of a round (20 to 90 seconds) they get to know where the nearest enemy is, every three
  seconds. So do bots in Last One Standing.
- **Following:** up to 230 behind, then he stands and looks about; on again at 380. Who bumps into him makes
  him step aside. Until a person is past the briefing, and while he is dead, they do as the others.
- Fighting comes before all of it but for the runners (`BotWish::bFights`); what they hear does not lead them off, but for guards near
  the case.
- **An errand** (`BotWish::bErrand`) is a far place by route. When its end moves he goes on for three spots
  and gets a new route from there. If there is no way he walks about, and asks again after 8, 16, ... 64 seconds.
- **Mended on the way, from step 2:** on large maps spots are 96 apart, and a short cut over nine of them was longer
  than the 900 at which he takes himself for carried off: he dropped the route, asked again, and stood there for good.
- **The maps,** 8 peaceful bots, up to 100 seconds each: photographs by them on 13 of the 18. Not on Cloud-City, Zipper and
  06Storm (no way there without a zip cord, it seems: on Storm a hook lies by the start), Castle (its drawbridges),
  and Protect_The_King (they stand before a door that something else than the use key opens). There they fight and guard.
- With shooting, 12 bots, three minutes: 3 photographs and 42 frags on 01Constructionsite; none and 51 on Stasi, where two
  equal sides hold each other in the middle. Before there were runners: one on the first, none on the second.
- **Eleven minutes** (Linux): H.A.R.M. vs. UNITY with 14 bots, a guest, two followers each, and a change of level; and nine bots in
  Team Elimination: no crash, memory levels off. Rounds of 60 seconds all ended by the clock there (the
  walk across takes 20, and the host stood still); of 300, the one that was watched to its end was won. 15 bots cost 0.25 ms of an update.
- People find the camera glasses lying about (Storm has them by the start). Bots need none.

### How he is seen: the dive comes nearly for free

Ten times a second the server tells everybody how each player holds himself (`SendBodies`,
`src/modern/object/p6_tactical.cpp`): stance, run, way, lean, pitch, which way his head lies,
the kick. Clients pose him by that alone (`P5Others_*`, `p5_third.cpp`), and shots meet the same
shape (`p6_shape.h`). So a bot who dives has only to:

- set `m_nP6Body`, `m_nP6Lean`, `m_nP6Pitch`, `m_nP6Head` as a client's `CP_BODY` would
  (`P6Tac_Body`), at the right times (`p5_stance.cpp` has the lengths of dive and slide),
- and be moved as the dive goes.

That is for tactical games. In the original's two modes nobody dives, so bots should not.

### Brains

Single player's enemies (`CAI...`) cannot simply be let loose: they are other objects than
players, and go by things laid out by hand (`AINode`, `AIVolume`). No multiplayer map has a
single `AINode`. What can be learned from: aim and spread (`UpdateFiring`), seeing and hearing
(`AISense`), and paths through volumes (`AIPathMgr`).

### The maps

37 multiplayer levels. All have spawn points (10 to 66 mentions of `GameStartPoint`). 17 mention
`AIVolume` in their files, 20 do not. Not needed: routes are made from the walls and floors.

With: 001ThePad, 002Rebar, 004Lotsabrick, 007ClubDead, 008Inc2001, 009SerpentClaw (DM);
01Constructionsite, 02Blizzard, 03Marrakech, 04CityInRuins, 05Beaujolais, 06Storm, GreatWall,
Oasis, OrbitalDecay, Stasi, Treetop Assault (only a few) (AM).

Without: 003ChillKill, 005Unity, 006Highlands, Abduction, Checkmate, FastLane, Guerilla_Night,
Guns & Hockeypucks, Mudtown, Ruination, Ruins, SpaceCruiser, Subway (DM); 07Hydro, Abduction,
Castle, Cloud-City, ColdColdGround, Protect_The_King, Zipper (AM).

So routes are made for all: see "Routes".

### Where our own files should go

`src/modern/object/p6_bots.cpp/.h` (who they are, what they want), `p6_botmove.cpp` (moving),
`p6_botnav.cpp` (routes), `p6_botfight.cpp` (what he does about others), `p6_botstance.cpp` (how he
holds himself), `p6_botwits.cpp` (who is where, hearing, cover), `p6_botteam.cpp` (what he does for his team), and `src/modern/cshell/p6_botmenu.cpp` in step 4.
