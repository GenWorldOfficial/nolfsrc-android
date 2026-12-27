# nolfsrc-android: notes for Claude Code

*The Operative: No One Lives Forever* (2000), running natively on Android, Windows and
Linux from its own source. A fan project of GenWorldOfficial's (Terence), who plays every
build himself on an AYN Thor, an AYN Odin 3 and a Windows 11 PC.

**Multiplayer bots are in the releases since 1.0.32. How they work, what was found out for
them, and what is open are in [`docs/BOTS.md`](docs/BOTS.md). Read it before you change them.**

## Rules

- **Release tags start with `native-`,** like `native-1.0.32`, never with `v`: a `v` tag starts the
  original project's build, which adds its own files to the release.
- **Never push to `master`,** nor merge into it. It is locked on purpose.
- **Work on a branch of its own** (`bots` for bots). `android-port` is what gets released: nothing
  goes there until Terence says so.
- **His own game folders are read-only.** Read them, copy them, never change them. Test in
  copies (`dev/` does).
- **No game files in the repository or in anything given out:** no `.REZ`, levels, models,
  textures, sounds. Players bring their own copy.
- **Never commit** the signing key, its password or lineage, `native/media/` (his logo) or
  `dev/local.sh`. They are in `.gitignore`: keep it so. The repository is public.
- **Ask before** publishing anything, deleting anything of his, or doing what cannot be undone.
- He liked these as they are, so do not retune them in passing: how shots push bodies, how
  long enemies stagger, and the kick, which makes people stumble and never launches them.
- **Commit and push each step that works,** as `Terence <genworldmedia90@gmail.com>`.
- **Every build he gets has a new number** in `VERSION` (one line, `1.0.26`), and an entry
  in `CHANGELOG.md`.
- **Tell him in plain words:** what changed, how to use and tune it, what was tested and
  what was not. Short, exact steps. He knows C# well and is learning C++, and likes values
  he can tune without a rebuild (console variables).

## Building and testing

`dev/README.md` has the setup, from an empty WSL on. Then:

    dev/build.sh test       the Linux build: minutes the first time, seconds after
    dev/play.sh             play it in a window
    dev/record.sh ...       play by script, and film it; dev/frames.sh makes pictures: look at them
    dev/mp.sh ...           a multiplayer game of one to three copies, by script
    dev/build.sh windows    nolf.exe and its installer; android: the APK; all

- Frame rates mean nothing on a hidden screen, where the processor draws. Measure in a real
  window, on Windows best of all, and on the handhelds.
- Android's version code is the number of commits: commit before a build that is given out.
- Code to test with (logging, forced values) is marked `//TESTONLY` and removed before a commit.
  `git grep TESTONLY` must find nothing but this file.
- `nolf.log` in the folder the game runs in says where it crashed. "unresolved" there means
  a function missing from `native/host/bridge_*.cpp`'s lists.

## How it is put together

| | |
|---|---|
| `src/game/ObjectDLL` | the server's half of the game: players, enemies, weapons, rules (`libnolf_object`) |
| `src/game/ClientShellDLL` | the client's half: moving the player, the view, menus, effects (`libnolf_cshell`) |
| `src/engine` | the LithTech engine, reconstructed (`libnolf_engine`) |
| `src/modern` | **our additions:** `object/` server, `cshell/` client, `render/` the renderer, `cres/` texts for menus |
| `native/plat`, `native/host` | the platform layer, and the bridge between it and the game |

- **The game's code has 32-bit pointers, even in 64-bit builds.** The four images are loaded
  low in memory by `native/host/image.cpp`. A new `plat_` function needs an `IMPORT()` in
  `native/host/bridge_plat.cpp`, or the game stops when it is called.
- **Files of the original change only inside `#ifdef NOLF_NATIVE`** (or `NOLFSRC_MODERN`),
  with the original's lines kept for the `#else`: other builds of this source must stay as
  they were. Our own files go to `src/modern`, whole within `#ifdef NOLF_NATIVE`. Keep each
  file's line endings and encoding (many are latin-1: do not save them as UTF-8).
- New `.cpp` files in `src/modern/*/` are found by CMake at the next build. A build in which a
  function of ours is missing stops (`native/tools/check_links.sh`).
- **In single player, client and server are one process** and share things through `plat_`
  functions. **In multiplayer they are not:** use messages (`src/game/Shared/MsgIDs.h`).
- A change to messages or to what both sides must agree on: raise `P6_NATIVE_SHELL`, so that
  versions that do not fit refuse each other.
- Distances: a person is about 106 units tall. Up is +y, the world is left-handed.
- Each feature has an item number (M-P5-38, M-P6-18, ...) in its comments and in
  `docs/MODERN.md`; its variables are in `docs/VARIABLES.md` too. In `docs/MODERN.md`'s tables a row
  needs as many cells as the ones beside it. Bots take M-P6-19 and on.

## Files worth knowing

| | |
|---|---|
| Tactical multiplayer | `src/modern/p6_mode.h`, `p6_shape.h`, `object/p6_tactical.cpp`, `cshell/p6_tactical.cpp` |
| Third person, and how others are posed | `src/modern/cshell/p5_third.cpp` |
| Prone, slide, dive | `src/modern/cshell/p5_stance.cpp` |
| Leaning; the kick | `src/modern/{cshell,object}/p5_lean.cpp`, `p5_kick.cpp` |
| Bullets that fly; debris | `src/modern/{object,cshell}/p5_shots.cpp`, `cshell/p5_debris.cpp` |
| Menus for hosting | `src/game/ClientShellDLL/FolderHost*.cpp`, `FolderMulti.cpp` |
| Players on the server | `src/game/ObjectDLL/PlayerObj.cpp`, `GameServerShell.cpp` |
