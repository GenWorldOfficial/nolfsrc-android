// main.cpp -- the native program's entry: lithtech.exe's WinMain, with the
// command line put back together from the arguments.
//
//   nolf [arguments]         run in the game directory (or NOLF_DIR=<dir>)
//   nolf -vr [arguments]     in a headset, with settings of its own (autoexec-vr.cfg)
//   nolf -flat [arguments]   on the monitor
//   nolf -update             only puts a newer version in its place, if there is one
//
// On Windows `nolf` alone asks which (plat/nolfplat_launcher.cpp).
//
// With no arguments it runs with those in nolfcmds.txt, as the launcher
// does, when the game directory has that file (but for the launcher's display
// settings, which are for Windows' renderers: the game's own menu has them),
// and otherwise with the retail archives that are there.
//
// The game directory is where it is started, or where the program is.
//
// A folder nolfdata beside the program (native/tools/setupdata.py makes it)
// is loaded after the game's own archives. NOLF_ARGS=<arguments> adds to
// what nolfcmds.txt says.

#include "plat/nolfplat_launcher.h"
#ifndef NOLF_VERSION
#define NOLF_VERSION "?"
#endif
#include <windows.h>

#include <stdio.h>
#define SDL_MAIN_HANDLED
#ifdef __ANDROID__
#undef SDL_MAIN_HANDLED
#endif
#include <SDL.h>
#include <algorithm>
#ifdef _WIN32
#include "windows/winsys.h"
#endif
#include <stdlib.h>
#include <dirent.h>
#include <string>
#include <unistd.h>

#if defined(__LP64__) || defined(_WIN64)
#include "host/image.h"
#include "host/low.h"
void bridge_Crt();
void bridge_Plat();
void bridge_Miles();
void bridge_Render();
#endif

// (clang gives WinMain Windows' convention in this target, whatever it says)
extern "C" __attribute__((stdcall)) int WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char* pCmdLine, int nShowCmd);

// the platform layer's (native/plat): a game-directory path in any case
std::string plat_Path(const char* pWin);
void plat_Log(const char* pFormat, ...);
std::string plat_ExeDir();                      // the program's
#include "plat/nolfplat_vr.h"
#include "plat/nolfplat_update.h"
void plat_ForgetPaths();                        // (the working directory changed)

// nolfcmds.txt as one line, without the program's name it may start with.
static std::string ReadCmdFile()
{
    std::string s;
    if (FILE* f = fopen(plat_Path("nolfcmds.txt").c_str(), "rb"))
    {
        int c;
        while ((c = fgetc(f)) != EOF)
            s += c == '\r' || c == '\n' || c == '\t' ? ' ' : (char)c;
        fclose(f);
    }
    size_t b = s.find_first_not_of(' ');
    if (b == std::string::npos)
        return "";
    if (s[b] != '-' && s[b] != '+')
    {
        b = s.find(' ', b);
        if (b == std::string::npos)
            return "";
    }
    return s.substr(b);
}

// Without the settings the launcher made for a renderer and a screen
// ("++screenwidth 640"): the first run takes this screen's size, and then
// autoexec.cfg has what the player chose.
static std::string WithoutDisplay(const std::string& s)
{
    static const char* const s_Names[] = { "++renderdll", "++carddesc", "++renderer", "++screenwidth", "++screenheight",
                                           "++bitdepth", "++windowed" };
    std::string out;
    bool bDrop = false;
    for (size_t i = 0; i < s.size();)
    {
        if (s[i] == ' ')
        {
            i++;
            continue;
        }
        size_t b = i;
        for (bool q = false; i < s.size() && (q || s[i] != ' '); i++)
            if (s[i] == '"')
                q = !q;
        std::string w = s.substr(b, i - b);
        if (bDrop)
        {
            bDrop = false;
            continue;
        }
        for (const char* p : s_Names)
            if (!strcasecmp(p, w.c_str()))
                bDrop = true;
        if (!bDrop)
            out += (out.empty() ? "" : " ") + w;
    }
    return out;
}

// The retail game's archives, those of them that are here: what the launcher
// would have written.
static std::string Archives()
{
    static const char* const s_Names[] = { "nolf.rez", "nolf2.rez", "nolfdll.rez", "nolfl.rez", "custom", "nolfu003.rez",
                                           "nolfcres003.rez", "nolfgoty.rez" };
    std::string s;
    for (const char* p : s_Names)
        if (access(plat_Path(p).c_str(), R_OK) == 0)
            s += std::string(s.empty() ? "" : " ") + "-rez " + p;
    return access(plat_Path("nolf.rez").c_str(), R_OK) == 0 ? s : "";
}

// StenApp's "Thief" mod, the levels that only the PlayStation 2 game had
// (ThiefV1_0.rez, moddb.com/mods/thief-mod): loaded if it lies in the game's
// folder or in its custom folder. Its program files are left alone; what they
// do is in ours (M-P9-01). Last, as what it has replaces the game's.
static std::string Thief(const std::string& cmd)
{
    if (getenv("NOLF_NO_THIEF"))
        return "";
    for (const char* dir : { ".", "custom" })
        if (DIR* d = opendir(plat_Path(dir).c_str()))
        {
            std::string got;
            while (dirent* e = readdir(d))
            {
                std::string n = e->d_name;
                if (n.size() > 9 && !strncasecmp(n.c_str(), "thief", 5) && !strcasecmp(n.c_str() + n.size() - 4, ".rez") && n > got)
                    got = n;
            }
            closedir(d);
            if (!got.empty() && SDL_strcasestr(cmd.c_str(), got.c_str()))
                return "";                      // (the player's own list has it)
            if (!got.empty())
            {
                plat_Log("nolf: with the Thief levels, %s", got.c_str());
                return " -rez \"" + (strcmp(dir, ".") ? std::string(dir) + "/" : std::string()) + got + "\"";
            }
        }
    return "";
}

static bool FirstRun() { return access(plat_Path("autoexec.cfg.before-native").c_str(), F_OK) != 0; }

static void Complain(const char* p)
{
    fprintf(stderr, "nolf: %s\n", p);
#ifdef _WIN32
    win_MessageBox(p);
#elif !defined(__ANDROID__)
    if (getenv("DISPLAY") || getenv("WAYLAND_DISPLAY"))
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "No One Lives Forever", p, NULL);
#endif
}

// The engine writes autoexec.cfg when it ends, and the game directory may be
// the Windows game's: keep the file as it was before the first run here.
static void KeepSettings()
{
    std::string keep = plat_Path("autoexec.cfg.before-native");
    FILE* in = access(keep.c_str(), F_OK) == 0 ? NULL : fopen(plat_Path("autoexec.cfg").c_str(), "rb");
    if (!in)
        return;
    if (FILE* out = fopen(keep.c_str(), "wb"))
    {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
            fwrite(buf, 1, n, out);
        fclose(out);
    }
    fclose(in);
}

// The headset's settings start as the player's own.
static bool StartVR()
{
    if (const char* p = vr_Probe())
    {
        plat_Log("nolf: VR: %s", p);
        Complain(p);
        return false;
    }
    std::string vr = plat_Path("autoexec-vr.cfg");
    if (access(vr.c_str(), F_OK) != 0)
    {
        FILE* in = fopen(plat_Path("autoexec.cfg").c_str(), "rb");
        FILE* out = in ? fopen(vr.c_str(), "wb") : NULL;
        char buf[4096];
        size_t n;
        while (out && (n = fread(buf, 1, sizeof(buf), in)) > 0)
            fwrite(buf, 1, n, out);
        if (out)
            fclose(out);
        if (in)
            fclose(in);
        plat_ForgetPaths();
    }
    vr_Want(true);
    return true;
}
// Its flat picture (menus, movies, what the monitor shows): what the player chose
// for the monitor, in the launcher or before. It is that from the first picture
// on: another size later would start the headset's anew (p1_window.cpp). A full
// screen is a borderless window here: the headset's software needs the focus too.
extern "C" int plat_Handheld();
static int Saved(const char* pName, int nMost);
static std::string VRArgs(const std::string& picture)
{
    // M-P1-30: a headset by itself: Display options' "Window mode", full screen until
    // the player takes another. (Not by Windowed: every start used to set that to 1)
    if (plat_Handheld() == 2)
    {
        // M-P8-34: the menus' and films' picture is as fine as "Resolution" says, as elsewhere
        // (1280x720 whatever it said, before); Automatic: 1080 lines, which our own film has
        int n = Saved("HeadsetWindow", 2), q = Saved("ScreenQuality", 3), h = q == 1 ? 720 : q == 3 ? 1440 : 1080;
        char b[200];
        snprintf(b, sizeof(b), " ++windowed %d ++WindowMode %d ++screenwidth %d ++screenheight %d ++bitdepth 32", n != 0, n, h * 16 / 9, h);
        plat_Log("nolf: window mode: %s", n == 2 ? "borderless" : n == 1 ? "windowed" : "full screen");
        return b;
    }
    SDL_DisplayMode dm = {};
    int w = 0, h = 0, nWindowed = 0, nMode = 1;
    if (sscanf(picture.c_str(), " ++windowed %d ++WindowMode %d ++screenwidth %d ++screenheight %d", &nWindowed, &nMode, &w, &h) != 4)
    {
        w = h = nWindowed = 0;
        if (FILE* f = fopen(plat_Path("autoexec.cfg").c_str(), "rb"))
        {
            char line[512];
            int n;
            while (fgets(line, sizeof(line), f))
            {
                for (char* p = line; *p; p++)
                    *p = (char)tolower((unsigned char)*p);
                if (sscanf(line, "\"screenwidth\" \"%d", &n) == 1)
                    w = n;
                else if (sscanf(line, "\"screenheight\" \"%d", &n) == 1)
                    h = n;
                else if (sscanf(line, "\"windowed\" \"%d", &n) == 1)
                    nWindowed = n;
                else if (sscanf(line, "\"windowmode\" \"%d", &n) == 1)
                    nMode = n;
            }
            fclose(f);
        }
    }
    if (nWindowed != 1)
        nMode = 2;
    if (w >= 1280 && h >= 720)
    {
        if (nWindowed == 1 && nMode == 2 && SDL_InitSubSystem(SDL_INIT_VIDEO) == 0 && SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0)
            w = dm.w, h = dm.h;
        char b[200];
        snprintf(b, sizeof(b), " ++windowed 1 ++WindowMode %d ++screenwidth %d ++screenheight %d ++bitdepth 32", nMode == 2 ? 2 : 1, w, h);
        return b;
    }
    w = 1600, h = 900;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) == 0 && SDL_GetDesktopDisplayMode(0, &dm) == 0 && (dm.w < 1700 || dm.h < 1000))
        w = 1280, h = 720;
    char b[200];
    snprintf(b, sizeof(b), " ++windowed 1 ++WindowMode 1 ++screenwidth %d ++screenheight %d ++bitdepth 32", w, h);
    return b;
}

static std::string DataDir()
{
    std::string beside = plat_Path("nolfdata");         // in the game directory, or
    if (access(beside.c_str(), R_OK) == 0)
        return beside;
    std::string d = plat_ExeDir() + "/nolfdata";
    return access(d.c_str(), R_OK) == 0 ? d : "";
}

// The game, on its own thread in the 64-bit builds: they keep 32-bit
// pointers in it (native/tools/ir32.py), to its stack as well.
#if defined(__LP64__) || defined(_WIN64)
static int RunGame(void* pCmd)
{
    std::string exe = plat_ExeDir() + "/libnolf_engine.so";
    Image* pEngine = image_Open(exe.c_str());
    if (!pEngine)
        return 1;
    typedef int (GAMEABI *Fn)(uint64_t, uint64_t, uint64_t, uint64_t);
    Fn pWinMain = (Fn)image_Symbol(pEngine, "WinMain");
    return pWinMain(low_To(GetModuleHandle(NULL)), 0, (uintptr_t)low_strdup((const char*)pCmd), SW_SHOWNORMAL);
}
static int Run(const char* pCmd)
{
    image_CatchCrashes();
    bridge_Crt();
    bridge_Plat();
    bridge_Miles();
    bridge_Render();
    return image_RunLow(RunGame, (void*)pCmd);
}
#else
static int Run(const char* pCmd) { return WinMain(GetModuleHandle(NULL), NULL, (char*)pCmd, SW_SHOWNORMAL); }
#endif

// M-P1-28: Display options' choice on a device without a launcher
extern "C" int plat_Handheld();
extern "C" void plat_QualitySize(int nQuality, int* w, int* h);
extern "C" void plat_VRQuality(int nQuality);
extern "C" void plat_VRMenuSize(int nPercent);
static int Saved(const char* pName, int nMost)
{
    int n = 0, r = 0;
    const size_t nName = strlen(pName);
    if (FILE* f = fopen(plat_Path("autoexec.cfg").c_str(), "rb"))
    {
        char line[512];
        while (fgets(line, sizeof(line), f))
            if (line[0] == '"' && !strncasecmp(line + 1, pName, nName) && sscanf(line + 1 + nName, "\" \"%d", &n) == 1)
                r = n;
        fclose(f);
    }
    return r >= 0 && r <= nMost ? r : 0;
}
static int Quality() { return plat_Handheld() ? Saved("ScreenQuality", 3) : 0; }

static std::string ScreenArgs()
{
    int w = 1920, h = 1080;
    plat_QualitySize(Quality(), &w, &h);
    char b[200];
    snprintf(b, sizeof(b), " ++windowed 0 ++screenwidth %d ++screenheight %d ++bitdepth 32", w, h);
    return b;
}
#ifdef __ANDROID__
// NolfActivity starts this on SDL's thread, with NOLF_DIR set.
extern "C" int SDL_main(int argc, char** argv)
#else
int main(int argc, char** argv)
#endif
{
    if (const char* dir = getenv("NOLF_DIR"))
        if (chdir(dir) != 0)
        {
            fprintf(stderr, "nolf: cannot enter NOLF_DIR %s\n", dir);
            return 1;
        }
#ifndef __ANDROID__
    SDL_SetMainReady();
    // started from elsewhere (a menu, Steam): where the program is
    if (!getenv("NOLF_DIR") && access(plat_Path("nolf.rez").c_str(), R_OK) != 0 && chdir(plat_ExeDir().c_str()) == 0)
        plat_ForgetPaths();
#endif
    plat_Log("nolf: version %s", NOLF_VERSION);
#ifdef _WIN32
    float fSleep = win_BestTimers();
    _fmode = _O_BINARY;                 // files are as they are, as everywhere else
    // a folder of its own for its temporary files
    {
        char cwd[1024];
        if (getcwd(cwd, sizeof(cwd)))
        {
            std::string t = cwd;
            std::replace(t.begin(), t.end(), '\\', '/');
            t += t.empty() || t[t.size() - 1] != '/' ? "/temp" : "temp";
            mkdir(t.c_str(), 0755);
            setenv("TMPDIR", t.c_str(), 1);
        }
    }
    plat_Log("nolf: a millisecond's sleep takes %.1f", fSleep);
#endif

#ifdef __ANDROID__
    // what the log of a crash is read with (NolfActivity's)
    if (const char* about = getenv("NOLF_ABOUT"))
        plat_Log("nolf: %s", about);
    if (const char* last = getenv("NOLF_LASTRUN"))
        plat_Log("nolf: the last run (nolf-previous.log): %s", last);
#endif

    bool bVR = false;
#ifdef NOLF_QUEST
    bVR = true;                         // (there is nothing else there)
#endif
    std::string picture;                // what the launcher says of it
#ifndef __ANDROID__
    bool bAsked = false;                // M-P1-43: for a newer version
    if (argc > 1 && !strcasecmp(argv[1], "-update"))
        return update_Now(NOLF_VERSION);
    if (argc > 1 && !strcasecmp(argv[1], "-vr"))
    {
        bVR = true;
        argc--;
        argv++;
    }
    else if (argc > 1 && !strcasecmp(argv[1], "-flat"))
    {
        argc--;
        argv++;
    }
#ifdef _WIN32
    else if (argc < 2)
#else
    else if (argc < 2 && getenv("NOLF_LAUNCHER"))
#endif
    {
        LauncherChoice eChoice = plat_Launcher(&picture, NOLF_VERSION);
        if (eChoice == LAUNCH_QUIT)
            return 0;
        bVR = eChoice == LAUNCH_VR;
        bAsked = true;
    }
    if (!bAsked && argc < 2 && plat_UpdatePage(NOLF_VERSION, bVR ? "-vr" : "-flat"))
        return 0;
#endif
    std::string cmd;
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        if (!cmd.empty())
            cmd += ' ';
        if (a.find(' ') != std::string::npos)
            cmd += '"' + a + '"';
        else
            cmd += a;
    }
    if (argc < 2)
    {
        cmd = WithoutDisplay(ReadCmdFile());
        if (cmd.find("-rez") == std::string::npos && !Archives().empty())
            cmd = Archives() + (cmd.empty() ? "" : " ") + cmd;
    }
    if (cmd.empty())
    {
        Complain("The game's own files are not here. Copy the folder of your installed copy of No One Lives Forever "
                 "(NOLF.REZ, NOLF2.REZ and the rest) into this program's folder, or run the installer again.");
        return 1;
    }
#ifdef NOLF_QUEST
    const bool bScreen = false;
#elif defined(__ANDROID__)
    const bool bScreen = true;
#else
    const bool bScreen = (argc < 2 && FirstRun() && !bVR) || plat_Handheld() == 1;
#endif
    KeepSettings();
    if (bVR && !StartVR())
        return 1;
    if (bVR)
    {
        plat_VRQuality(Quality());
        plat_VRMenuSize(Saved("VRMenuSize", 150));
    }
    cmd += Thief(cmd);
    std::string data = DataDir();
    if (!data.empty())
        cmd += " -rez \"" + data + "\"";
    if (!picture.empty() && !bVR)
        cmd += picture;
    else if (bScreen)
        cmd += ScreenArgs();
    if (bVR || plat_Handheld() == 2)    // (the second without the first: for tests elsewhere)
        cmd += VRArgs(picture);
    if (const char* more = getenv("NOLF_ARGS"))
        cmd += std::string(" ") + more;
    int r = Run(cmd.c_str());
#ifdef __ANDROID__
    fflush(NULL);
    _exit(0);                           // the next start is to be a new one
#endif
    if (bVR)
        vr_Leave();
#ifdef _WIN32
    // (Windows would ask each library first, and the headset's may not answer)
    plat_Log("nolf: the end");
    fflush(NULL);
    win_End(r);
#endif
    return r;
}
