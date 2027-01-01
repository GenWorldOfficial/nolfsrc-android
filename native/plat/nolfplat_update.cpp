// nolfplat_update.cpp -- M-P1-43 (MODERN.md): looks for a newer version on this
// project's releases page, and puts it in the place of this one if the player
// wants it. For Windows and Linux; Android has Updater.java.
//
// Who can change the page cannot change the game: NOLF-Update.txt, which says
// what there is, is signed (packaging/update.sh) with the key the apps are
// signed with, which is not on the page. What is downloaded has to be as long
// and have the SHA-256 it says there. It is never older than what is here, and
// it is always from this project's own page: the list has names, no addresses.
// Nothing is changed before all of that is so.

#include "nolfplat_update.h"

#if !defined(__ANDROID__)

#include "nolfplat.h"
#ifndef UPDATE_KEY                                      // (native/tests/update.sh has one of its own)
#include "update_key.h"
#endif
#include <SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <vector>
#ifdef _WIN32
#include "../windows/winsys.h"
#else
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

std::string plat_ExeDir();                              // nolfplat_modules.cpp

namespace {

#ifdef _WIN32
const char* const SYSTEM = "windows";
#else
const char* const SYSTEM = "linux";
#endif
const char* const PAGE = "https://github.com/GenWorldOfficial/nolfsrc-android/releases";
const char* const LIST = "NOLF-Update.txt";
enum { MOST_LIST = 16 << 10, MOST_FILE = 1 << 30 };

// ---- SHA-256 (FIPS 180-4) ----------------------------------------------------

struct Sha
{
    uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    uint8_t  b[64];
    uint64_t n = 0;
    static uint32_t R(uint32_t x, int k) { return x >> k | x << (32 - k); }
    void Block(const uint8_t* p)
    {
        static const uint32_t K[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
            0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
            0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
            0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
            0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
            0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
        uint32_t w[64], v[8];
        for (int i = 0; i < 16; i++)
            w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
        for (int i = 16; i < 64; i++)
            w[i] = w[i - 16] + w[i - 7] + (R(w[i - 15], 7) ^ R(w[i - 15], 18) ^ w[i - 15] >> 3) + (R(w[i - 2], 17) ^ R(w[i - 2], 19) ^ w[i - 2] >> 10);
        memcpy(v, h, sizeof(v));
        for (int i = 0; i < 64; i++)
        {
            uint32_t a = v[7] + (R(v[4], 6) ^ R(v[4], 11) ^ R(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
            uint32_t c = (R(v[0], 2) ^ R(v[0], 13) ^ R(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            memmove(v + 1, v, 28);
            v[4] += a;
            v[0] = a + c;
        }
        for (int i = 0; i < 8; i++)
            h[i] += v[i];
    }
    void Add(const void* pFrom, size_t k)
    {
        const uint8_t* p = (const uint8_t*)pFrom;
        for (; k; k--)
        {
            b[n++ & 63] = *p++;
            if (!(n & 63))
                Block(b);
        }
    }
    void End(uint8_t* pTo)
    {
        const uint64_t nBits = n * 8;
        uint8_t c = 0x80;
        Add(&c, 1);
        for (c = 0; (n & 63) != 56; )
            Add(&c, 1);
        for (int i = 7; i >= 0; i--)
            c = (uint8_t)(nBits >> (i * 8)), Add(&c, 1);
        for (int i = 0; i < 32; i++)
            pTo[i] = (uint8_t)(h[i / 4] >> (24 - i % 4 * 8));
    }
};

std::string Hex(const uint8_t* p, int n)
{
    std::string s;
    for (int i = 0; i < n; i++)
        s += "0123456789abcdef"[p[i] >> 4], s += "0123456789abcdef"[p[i] & 15];
    return s;
}
int Digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
bool UnHex(const std::string& s, uint8_t* p, size_t n)
{
    if (s.size() != n * 2)
        return false;
    for (size_t i = 0; i < n; i++)
    {
        const int a = Digit(s[i * 2]), b = Digit(s[i * 2 + 1]);
        if (a < 0 || b < 0)
            return false;
        p[i] = (uint8_t)(a << 4 | b);
    }
    return true;
}

// ---- RSA: whether a signature is this key's (PKCS #1 v1.5, SHA-256, e = 65537) ----
// Only looked at with what everybody may know, so it need not take the same time each time.

enum { BYTES = 512, WORDS = BYTES / 4 };
struct Big { uint32_t w[WORDS]; };                      // the lowest first

Big From(const uint8_t* p)
{
    Big b;
    for (int i = 0; i < WORDS; i++)
    {
        const uint8_t* q = p + BYTES - 4 - i * 4;
        b.w[i] = (uint32_t)q[0] << 24 | q[1] << 16 | q[2] << 8 | q[3];
    }
    return b;
}
bool Less(const Big& a, const Big& b)
{
    for (int i = WORDS - 1; i >= 0; i--)
        if (a.w[i] != b.w[i])
            return a.w[i] < b.w[i];
    return false;
}
void Minus(Big& a, const Big& b)
{
    uint64_t c = 0;
    for (int i = 0; i < WORDS; i++)
    {
        c = (uint64_t)a.w[i] - b.w[i] - c;
        a.w[i] = (uint32_t)c;
        c = c >> 63;
    }
}
// Montgomery's: a * b / 2^4096 mod m
Big Times(const Big& a, const Big& b, const Big& m, uint32_t nInv)
{
    uint32_t t[WORDS + 2] = {};
    for (int i = 0; i < WORDS; i++)
    {
        uint64_t c = 0;
        for (int j = 0; j < WORDS; j++)
            c += (uint64_t)a.w[j] * b.w[i] + t[j], t[j] = (uint32_t)c, c >>= 32;
        c += t[WORDS]; t[WORDS] = (uint32_t)c; t[WORDS + 1] = (uint32_t)(c >> 32);
        const uint32_t k = t[0] * nInv;
        c = ((uint64_t)k * m.w[0] + t[0]) >> 32;
        for (int j = 1; j < WORDS; j++)
            c += (uint64_t)k * m.w[j] + t[j], t[j - 1] = (uint32_t)c, c >>= 32;
        c += t[WORDS]; t[WORDS - 1] = (uint32_t)c;
        t[WORDS] = t[WORDS + 1] + (uint32_t)(c >> 32);
    }
    Big r;
    memcpy(r.w, t, sizeof(r.w));
    if (t[WORDS] || !Less(r, m))
        Minus(r, m);
    return r;
}

bool Signed(const std::string& text, const std::string& signature)
{
    static const uint8_t s_aKind[] = { 0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20 };
    uint8_t aKey[BYTES], aSig[BYTES], aWant[BYTES], aHash[32];
    if (!UnHex(UPDATE_KEY, aKey, BYTES) || !UnHex(signature, aSig, BYTES))
        return false;
    const Big m = From(aKey), s = From(aSig);
    if (!Less(s, m))
        return false;
    uint32_t nInv = 1;                                  // -1 / m mod 2^32
    for (int i = 0; i < 5; i++)
        nInv *= 2 - m.w[0] * nInv;
    nInv = 0u - nInv;
    Big r = {};                                         // 2^8192 mod m
    r.w[0] = 1;
    for (int i = 0; i < BYTES * 16; i++)
    {
        const uint32_t nTop = r.w[WORDS - 1] >> 31;
        for (int j = WORDS - 1; j > 0; j--)
            r.w[j] = r.w[j] << 1 | r.w[j - 1] >> 31;
        r.w[0] <<= 1;
        if (nTop || !Less(r, m))
            Minus(r, m);
    }
    const Big a = Times(s, r, m, nInv);
    Big x = a, one = {};
    one.w[0] = 1;
    for (int i = 0; i < 16; i++)
        x = Times(x, x, m, nInv);
    x = Times(Times(x, a, m, nInv), one, m, nInv);
    // all of it has to be as it is to be, not only the end
    Sha h;
    h.Add(text.data(), text.size());
    h.End(aHash);
    memset(aWant, 0xff, sizeof(aWant));
    aWant[0] = 0; aWant[1] = 1;
    aWant[BYTES - 32 - sizeof(s_aKind) - 1] = 0;
    memcpy(aWant + BYTES - 32 - sizeof(s_aKind), s_aKind, sizeof(s_aKind));
    memcpy(aWant + BYTES - 32, aHash, 32);
    const Big want = From(aWant);
    return !memcmp(x.w, want.w, sizeof(x.w));
}

// ---- the list ----------------------------------------------------------------

// "1.0.98" as a number to compare; 0: that is none
uint64_t Number(const std::string& s)
{
    uint64_t n = 0;
    int nParts = 0;
    size_t i = 0;
    while (i < s.size())
    {
        uint64_t k = 0;
        size_t i0 = i;
        for (; i < s.size() && s[i] >= '0' && s[i] <= '9' && i - i0 < 6; i++)
            k = k * 10 + (uint64_t)(s[i] - '0');
        if (i == i0 || ++nParts > 3 || (i < s.size() && (s[i] != '.' || i + 1 == s.size())))
            return 0;
        n = n << 20 | k;
        i++;
    }
    return nParts == 3 ? n : 0;
}
bool FileName(const std::string& s)
{
    if (s.empty() || s.size() > 60 || s[0] == '.' || s[0] == '-')
        return false;
    for (char c : s)
        if (!isalnum((unsigned char)c) && c != '.' && c != '-' && c != '_')
            return false;
    return true;
}

// What the list says there is for this system; false: nothing newer, or not to be trusted
bool Read(const std::string& list, const char* pMine, const char* pSystem, UpdateInfo* p, std::string* pWhy)
{
    const size_t nAt = list.rfind("\nsignature ");
    if (list.size() > MOST_LIST || nAt == std::string::npos || list.compare(0, 14, "NOLF update 1\n") != 0 || list[list.size() - 1] != '\n')
        return *pWhy = "the list is not one", false;
    const std::string text = list.substr(0, nAt + 1);
    if (!Signed(text, list.substr(nAt + 11, list.size() - nAt - 12)))
        return *pWhy = "the list is not signed with this project's key", false;
    UpdateInfo u;
    for (size_t i = 14; i < text.size(); )
    {
        const size_t e = text.find('\n', i);
        const std::string l = text.substr(i, e - i);
        i = e + 1;
        char sys[20], file[80], hash[80];
        unsigned long long n;
        if (!l.compare(0, 8, "version "))
            u.version = l.substr(8);
        else if (!l.compare(0, 7, "online "))
            u.online = l.substr(7);
        else if (!l.compare(0, 5, "note "))
            u.note = l.substr(5, 120);
        else if (sscanf(l.c_str(), "file %19s %79s %llu %79s", sys, file, &n, hash) == 4 && !strcmp(sys, pSystem))
        {
            uint8_t a[32];
            if (!FileName(file) || !n || n > MOST_FILE || !UnHex(hash, a, 32))
                return *pWhy = "the list makes no sense", false;
            u.file = file; u.nSize = (uint32_t)n; u.hash = hash;
        }
    }
    const uint64_t nNew = Number(u.version), nMine = Number(pMine), nOnline = Number(u.online);
    if (!nNew || !nMine || u.file.empty())
        return *pWhy = "the list has nothing for this system", false;
    if (nNew <= nMine)
        return *pWhy = "this is the newest", false;
    u.bNeeded = nOnline && nMine < nOnline;
    *p = u;
    return true;
}

// ---- getting it --------------------------------------------------------------

SDL_atomic_t s_State, s_Percent, s_Stop;
UpdateInfo   s_Info;
std::string  s_Why, s_Mine, s_Exe;
bool         s_bQuiet;

// (for a test. What comes from there has to be signed all the same)
std::string Page() { const char* p = getenv("NOLF_UPDATE_PAGE"); return p && *p ? p : PAGE; }
std::string Folder() { return plat_ExeDir() + "/update"; }
long long Size(const std::string& path) { struct stat s; return stat(path.c_str(), &s) == 0 ? (long long)s.st_size : -1; }

bool Progress(uint64_t n)                               // false: enough
{
    if (s_Info.nSize && SDL_AtomicGet(&s_State) == UPDATE_LOADING)
        SDL_AtomicSet(&s_Percent, (int)(n * 100 / s_Info.nSize > 100 ? 100 : n * 100 / s_Info.nSize));
    return !SDL_AtomicGet(&s_Stop);
}

#ifdef _WIN32
bool Fetch(const std::string& url, const std::string& to, uint32_t nMost) { return win_Fetch(url.c_str(), to.c_str(), nMost, Progress); }
#else
// The system's own curl or wget, as everybody has one and it knows whom to
// trust; without what a launcher such as Steam's puts before its libraries.
int Spawn(std::vector<std::string> a, pid_t* pPid)
{
    std::vector<char*> argv, env;
    for (std::string& s : a)
        argv.push_back(&s[0]);
    argv.push_back(NULL);
    for (char** e = environ; *e; e++)
        if (strncmp(*e, "LD_LIBRARY_PATH=", 16) && strncmp(*e, "LD_PRELOAD=", 11))
            env.push_back(*e);
    env.push_back(NULL);
    return posix_spawnp(pPid, argv[0], NULL, NULL, argv.data(), env.data());
}
int Wait(pid_t pid, const std::string& to, uint32_t nMost)
{
    for (;;)
    {
        int r = 0;
        const pid_t p = waitpid(pid, &r, WNOHANG);
        if (p == pid)
            return WIFEXITED(r) ? WEXITSTATUS(r) : 255;
        if (p < 0 && errno != EINTR)
            return 255;
        const long long n = to.empty() ? 0 : Size(to);
        if (!to.empty() && (!Progress(n < 0 ? 0 : (uint64_t)n) || n > (long long)nMost))
        {
            kill(pid, SIGKILL);
            waitpid(pid, &r, 0);
            return 255;
        }
        usleep(50000);
    }
}
bool Fetch(const std::string& url, const std::string& to, uint32_t nMost)
{
    const bool bTest = getenv("NOLF_UPDATE_PAGE") != NULL;
    const std::string only = bTest ? "=http,https" : "=https";
    pid_t pid;
    remove(to.c_str());
    int r = 127;
    // (a connection that breaks is taken up again where it did, a few times)
    for (int i = 0; i < 6; i++)
    {
        if (Spawn({ "curl", "-q", "-f", "-s", "-L", "--proto", only, "--proto-redir", only, "--max-redirs", "5", "--connect-timeout", "6",
                    "--speed-limit", "500", "--speed-time", "20", "--max-filesize", std::to_string(nMost), "-C", "-", "-o", to, "--", url }, &pid) != 0)
            break;
        r = Wait(pid, to, nMost);
        if (r != 18 && r != 28 && r != 52 && r != 55 && r != 56 && r != 92)
            break;
        if (Size(to) <= 0)
            remove(to.c_str());
    }
    if (r == 127 && Spawn({ "wget", "--no-config", "-q", "-T", "15", "-t", "1", "-O", to, "--", url }, &pid) == 0)
        r = Wait(pid, to, nMost);
    return r == 0 && Size(to) >= 0 && Size(to) <= (long long)nMost;
}
#endif

int Setting(const char* pName, int nElse)
{
    int n = nElse, k;
    const size_t nName = strlen(pName);
    if (FILE* f = fopen(plat_Path("autoexec.cfg").c_str(), "rb"))
    {
        char l[512];
        while (fgets(l, sizeof(l), f))
            if (l[0] == '"' && !strncasecmp(l + 1, pName, nName) && sscanf(l + 1 + nName, "\" \"%d", &k) == 1)
                n = k;
        fclose(f);
    }
    return n;
}

int SDLCALL LookThread(void*)
{
    std::string why = "no answer", list;
    const std::string to = Folder() + "/" + LIST;
    mkdir(Folder().c_str(), 0755);
    if (Fetch(Page() + "/latest/download/" + LIST, to, MOST_LIST))
        if (FILE* f = fopen(to.c_str(), "rb"))
        {
            char b[4096];
            for (size_t n; list.size() <= MOST_LIST && (n = fread(b, 1, sizeof(b), f)) > 0; )
                list.append(b, n);
            fclose(f);
        }
    remove(to.c_str());
    UpdateInfo u;
    bool bThere = !list.empty() && Read(list, s_Mine.c_str(), SYSTEM, &u, &why);
    if (bThere && s_bQuiet && !u.bNeeded)
        if (FILE* f = fopen(plat_Path("update.cfg").c_str(), "r"))
        {
            char v[40] = "";
            long long t = 0, now = (long long)time(NULL);
            if (fscanf(f, "%39s %lld", v, &t) == 2 && u.version == v && now >= t && now - t < 86400)
                bThere = false, why = "put off until tomorrow";
            fclose(f);
        }
    if (bThere)
        plat_Log("nolf: version %s is there%s", u.version.c_str(), u.bNeeded ? ", and needed to play online" : "");
    else
        plat_Log("nolf: no newer version: %s", why.c_str());
    s_Info = u;
    s_Why = why;
    SDL_AtomicSet(&s_State, bThere ? UPDATE_THERE : UPDATE_NONE);
    return 0;
}

bool Good(const std::string& path)                      // what was downloaded is what the list says
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    Sha h;
    std::vector<uint8_t> b(1 << 16);
    uint8_t a[32];
    for (size_t n; (n = fread(b.data(), 1, b.size(), f)) > 0; )
        h.Add(b.data(), n);
    const bool bRead = !ferror(f) && h.n == s_Info.nSize;
    fclose(f);
    h.End(a);
    return bRead && Hex(a, 32) == s_Info.hash;
}

std::string File() { return Folder() + "/" + s_Info.file; }

void Fail(const char* pWhy)
{
    plat_Log("nolf: no update: %s", pWhy);
    s_Why = pWhy;
    remove(File().c_str());
    SDL_AtomicSet(&s_State, UPDATE_FAILED);
}

int SDLCALL LoadThread(void*)
{
    mkdir(Folder().c_str(), 0755);
    if (FILE* f = fopen((Folder() + "/try").c_str(), "wb"))
        fclose(f), remove((Folder() + "/try").c_str());
    else
        return Fail("the game's folder cannot be written to"), 0;
    if (!Fetch(Page() + "/download/native-" + s_Info.version + "/" + s_Info.file, File(), s_Info.nSize))
        return Fail("the download did not finish"), 0;
    if (!Good(File()))
        return Fail("the download is not what it should be"), 0;
    plat_Log("nolf: version %s is here, and as it should be", s_Info.version.c_str());
    SDL_AtomicSet(&s_State, UPDATE_READY);
    return 0;
}

void Start(int (SDLCALL *fn)(void*), UpdateState eWhile, UpdateState eElse)
{
    SDL_AtomicSet(&s_Stop, 0);
    SDL_AtomicSet(&s_State, eWhile);
    if (SDL_Thread* t = SDL_CreateThread(fn, "update", NULL))
        SDL_DetachThread(t);
    else
        SDL_AtomicSet(&s_State, eElse);
}

} // namespace

void update_Look(const char* pVersion, bool bQuiet)
{
    s_Mine = pVersion;
    s_bQuiet = bQuiet;
    // (what the last one came in)
    remove((Folder() + "/NOLF-Windows-Setup.exe").c_str());
    remove((Folder() + "/NOLF-Linux-Installer.run").c_str());
    if (Setting("UpdateCheck", 1) != 0)
        Start(LookThread, UPDATE_LOOKING, UPDATE_NONE);
}
UpdateState update_State() { return (UpdateState)SDL_AtomicGet(&s_State); }
const UpdateInfo& update_Info() { return s_Info; }
int update_Percent() { return SDL_AtomicGet(&s_Percent); }
std::string update_Why() { return s_Why; }
void update_Stop() { SDL_AtomicSet(&s_Stop, 1); }
void update_Load()
{
    SDL_AtomicSet(&s_Percent, 0);
    Start(LoadThread, UPDATE_LOADING, UPDATE_FAILED);
}
void update_Later()
{
    if (FILE* f = fopen(plat_Path("update.cfg").c_str(), "w"))
    {
        fprintf(f, "%s %lld\n", s_Info.version.c_str(), (long long)time(NULL));
        fclose(f);
    }
}

bool update_Install(bool bStart)
{
#ifdef _WIN32
    // nobody changes it between here and its start: it is held
    void* pHeld = win_Hold(File().c_str());
    if (!pHeld || !Good(File()))
        return Fail("the download is not what it should be"), false;
    std::string dir = plat_ExeDir(), file = File();
    for (char& c : dir)
        c = c == '/' ? '\\' : c;
    for (char& c : file)
        c = c == '/' ? '\\' : c;
    if (!win_Start(("\"" + file + "\" /S /UPDATE" + (bStart ? " /START" : "") + " /D=" + dir).c_str()))
        return Fail("the installer did not start"), false;
    plat_Log("nolf: the installer of version %s goes on from here", s_Info.version.c_str());
    return true;
#else
    if (!Good(File()))
        return Fail("the download is not what it should be"), false;
    pid_t pid;
    s_Exe = plat_ExeDir();                              // (its file is another one afterwards)
    if (Spawn({ "bash", File(), "--dir", plat_ExeDir(), "--update" }, &pid) != 0 || Wait(pid, "", 0) != 0)
        return Fail("the installer did not finish"), false;
    remove(File().c_str());
    plat_Log("nolf: version %s is installed", s_Info.version.c_str());
    return true;
#endif
}
void update_Restart(const char* pArg)
{
#ifndef _WIN32                                          // (there the installer does)
    const std::string exe = s_Exe + "/nolf";
    fflush(NULL);
    execl(exe.c_str(), exe.c_str(), pArg, (char*)NULL);
#endif
}

int update_Now(const char* pVersion)
{
    s_Mine = pVersion;
    SDL_AtomicSet(&s_State, UPDATE_LOOKING);
    LookThread(NULL);
    if (update_State() != UPDATE_THERE)
        return 0;
    SDL_AtomicSet(&s_State, UPDATE_LOADING);
    LoadThread(NULL);
    return update_State() == UPDATE_READY && update_Install(false) ? 0 : 1;
}

// For native/tests/update_test.cpp
bool update_TestRead(const std::string& list, const char* pMine, const char* pSystem, UpdateInfo* p, std::string* pWhy) { return Read(list, pMine, pSystem, p, pWhy); }

#endif // !__ANDROID__
