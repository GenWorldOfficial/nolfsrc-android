# Multiplayer bots

Matches for one who plays alone: up to 15 bots and the player, on the machine that hosts.
They move as players do, dives and all, and a menu sets them up. **Experimental: on the
`bots` branch, in no release until it is ready.**

**State: step 1 not begun.** Keep this line, the steps' ticks and "Found out" current.

## The steps

Each ends with a build to play, a number in `VERSION`, and a push.

### 1. One bot

He spawns, walks about one map, shoots, dies and comes back. `001ThePad_DM`, tactical
deathmatch (`NetGameType` 4).

- [ ] **1.1 A player without a connection.** Try way A below first: see that a client whose
      packets go nowhere can be made and removed, and that the game's `OnClientEnterWorld`
      takes it. A console variable, `NetBots` (0), for how many.
- [ ] **1.2 He is there:** at a spawn point, with a name on the score list, seen by the host
      and by a guest (`PLAYERS=2 dev/mp.sh`). He leaves without a trace when the level ends.
- [ ] **1.3 He can be hit** where he is seen, dies, counts as a frag, and comes back.
- [ ] **1.4 He moves:** towards a point, on the floor, not through walls, down stairs. Look at
      it from the host's side and a guest's: smooth, with the legs going the right way.
- [ ] **1.5 He goes round the map** between spawn points and weapons, by whatever is simplest
      (straight lines with a clear way): real routes are step 2.
- [ ] **1.6 He shoots** at whom he sees: turns to him, with a delay and a spread, reloads.
- [ ] **1.7 Checks:** ten minutes without a crash; games without bots as they were; a guest
      who joins late and one who leaves.

### 2. Everywhere, and fifteen of them
Routes made by the game itself for each map, kept in a file; jumps, ladders, doors, lifts.
15 bots. Measure what they cost, on the PC and on an AYN Thor: 16 posed figures were
never tried there.

### 3. As players fight
Prone, slide, dives, leaning, the kick; dodging; cover; weapons he likes; hearing.

### 4. The menu
How many (1 to 15), and whether they make room for people who join; difficulty (aim,
reaction, aggression); how often they dive, slide, lean, lie down; each one's name, figure,
team and weapon; presets: Easy, Normal, Hard, Acrobat. Under Host and Host tactical game.

### 5. Teams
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

- **A. A client in the engine without a connection (try this first).** The engine is ours
  too. `sm_AddClientForConnection` (`src/engine/server/smgr.cpp`) makes a `Client` for a
  `NetConnection`; give it one that takes every packet and throws it away. Then all of
  `CPlayerObj` works as it is: ids, names, messages to nowhere. And a bot can press keys:
  `si_IsCommandOn` reads `m_CommandStates` of the `Client`. To look into: what the engine waits
  for from a client before it is in the world (its state, `m_State`, and handshakes such as
  `HasDoneHandshake`), time-outs, and what it spends on updates for 15 of them. The engine's
  files have layouts that must not change: read the notes in them before editing.
- **B. A `CPlayerObj` without a client.** Every one of the 90 places needs a look, and ids
  must be made up. More work, and easy to miss one.
- **C. Copies of the game as clients.** Works at once, but 15 of them is too much for any
  handheld. Useful as a comparison: `PLAYERS=3 dev/mp.sh`.

### Moving

- A player's movement is made by **his own client** (`CMoveMgr`, `src/game/ClientShellDLL`): the
  server is told where he is and pulls its object there (`CPlayerObj::UpdateMovement`). For a
  bot the server must move him: gravity, steps, sliding along walls, jumping, water, ladders.
  Single player's enemies are moved on the server (`AIHumanStrategy`, `MoveObject`): a model
  for how.
- His speeds must be the players' own, prone and slides included (`P5Stance_Speed`).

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
`AIVolume` in their files, 20 do not. Whether those volumes are usable was not looked at.

With: 001ThePad, 002Rebar, 004Lotsabrick, 007ClubDead, 008Inc2001, 009SerpentClaw (DM);
01Constructionsite, 02Blizzard, 03Marrakech, 04CityInRuins, 05Beaujolais, 06Storm, GreatWall,
Oasis, OrbitalDecay, Stasi, Treetop Assault (only a few) (AM).

Without: 003ChillKill, 005Unity, 006Highlands, Abduction, Checkmate, FastLane, Guerilla_Night,
Guns & Hockeypucks, Mudtown, Ruination, Ruins, SpaceCruiser, Subway (DM); 07Hydro, Abduction,
Castle, Cloud-City, ColdColdGround, Protect_The_King, Zipper (AM).

So routes have to be made for all: from the spawn points and weapons outwards, stand a box of
the player's size on the floor step by step (`IntersectSegment` down and ahead), note where one
gets to by walking, dropping or jumping, thin that out to a graph, and keep it in a file
beside the saves. Walls and floors do not change; doors and lifts are looked up as they are.

### Where our own files should go

`src/modern/object/p6_bots.cpp/.h` (who they are, what they want), `p6_botmove.cpp` (moving),
`p6_botnav.cpp` (routes), and `src/modern/cshell/p6_botmenu.cpp` in step 4.
