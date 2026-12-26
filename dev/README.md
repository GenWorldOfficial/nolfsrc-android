# Setting up a PC to work on this

For Windows 10 or 11, with everything in WSL 2 (Linux inside Windows). On a real Ubuntu 24.04,
begin at step 3. It takes about 5 GB of disk, 3 GB more for Android, and a copy of the game.

## 1. WSL

In PowerShell, as administrator:

    wsl --install -d Ubuntu-24.04

Restart if it asks. Open **Ubuntu** from the Start menu and choose a name and password: that
password is what `sudo` asks for later.

## 2. The Claude app

Install [the desktop app](https://code.claude.com/docs/en/desktop-quickstart), sign in, and open
its **Code** tab. It needs a paid plan. (Rather a terminal? In Ubuntu:
`curl -fsSL https://claude.ai/install.sh | bash`, then `claude` in the project's folder.)

## 3. The source

In Ubuntu. Keep it in Linux's own folders, not under `/mnt/c`, where builds crawl:

    sudo apt update && sudo apt install -y git gh
    gh auth login          # GitHub.com, HTTPS, Yes, Login with a web browser
    gh auth setup-git
    git config --global user.name "Terence"
    git config --global user.email "genworldmedia90@gmail.com"
    git clone -b bots https://github.com/GenWorldOfficial/nolfsrc-android
    cd nolfsrc-android

## 4. What the builds need

    dev/setup.sh           # "dev/setup.sh android" as well, for the APK

## 5. The game

A copy inside Linux: the original is only read. Windows' `C:\` is `/mnt/c/`, `D:\` is `/mnt/d/`:

    cp -r "/mnt/c/path/to/your/NOLF" ~/nolf-game

If it is somewhere else, say so in `dev/local.sh` (`NOLF_GAME`), which stays on your PC.

## 6. Try it

    dev/build.sh test      # some minutes the first time
    dev/play.sh            # the game in a window

## 7. Start with Claude Code

In the app's Code tab, start a session in **WSL: Ubuntu-24.04**
([how](https://code.claude.com/docs/en/desktop-wsl)) and choose the folder `nolfsrc-android`. It reads
`CLAUDE.md` by itself. Then say:

> Read CLAUDE.md and docs/BOTS.md. Check that dev/build.sh test and dev/mp.sh work here. Then tell
> me your plan for step 1.1 before you change anything.

---

# The scripts

| | |
|---|---|
| `setup.sh` | the packages, SDL2's and FFmpeg's source, and for `android` Google's NDK and tools |
| `build.sh` | `test`, `linux`, `windows`, `android` or `all`; what can be given out goes to `~/nolf-dev/release` |
| `play.sh` | the test build in a window |
| `record.sh`, `frames.sh` | plays by script on a hidden screen and films it; pictures of the film |
| `mp.sh` | multiplayer by script: one to three copies on this PC; `HOST="+NetBots 3"` for bots |
| `NetHost.txt` | the hosting options `mp.sh` begins with |

Each begins with how to use it. Everything they make is in `~/nolf-dev`: `film/` has the films, pictures and logs,
`run/` the folders the game runs in, with saves and settings of their own.

**On Windows itself:** make a copy of the game there for tests, name it in `dev/local.sh` as
`NOLF_WIN_TEST`, and `dev/build.sh windows` puts each new `nolf.exe` into it. This is where frame
rates mean something.

**On a handheld:** copy `~/nolf-dev/release/NOLF-Android.apk` to it and open it. Without the release key
(`NOLF_KEYSTORE` in `dev/local.sh`) it is signed as a test build, and Android may refuse to
put it over a released one: then uninstall that first. Saves are in the `NOLF` folder and stay.

**The logo at the start** (`native/media/intro.webm`) is not in the repository. Builds without it work, and
show none.
