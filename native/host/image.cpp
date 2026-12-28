// image.cpp -- loading the game's code (image.h).

#include "image.h"
#include "low.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>
#ifndef _WIN32
#include <dlfcn.h>
#include <elf.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <ucontext.h>
#else
#include "../windows/elf.h"
#include "../windows/winsys.h"
#endif
#include <errno.h>
#include <fcntl.h>
#include <mutex>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

void plat_Log(const char* pFormat, ...) __attribute__((format(printf, 1, 2)));
extern volatile unsigned plat_nMoves;       // (nolfplat.h)
extern volatile int      plat_nSoundThread;
extern volatile bool     plat_bWaiting;

struct Image {
    std::string sFile, sName;
    char*       pBase;
    size_t      nSize;
    uint32_t    nLow;               // the lowest address in the file
    std::unordered_map<std::string, uint32_t> symbols;
    std::vector<std::pair<uint32_t, std::string> > names;  // by address, for crash reports
};

static std::vector<Image*> s_Images;
static std::vector<const Import*> s_Imports;
static std::mutex s_Lock;

void image_AddImports(const Import* p) { s_Imports.push_back(p); }

static void* FindImport(const char* pName)
{
    for (const Import* l : s_Imports)
        for (; l->pName; l++)
            if (!strcmp(l->pName, pName))
                return l->pFn;
    return NULL;
}

// The import nothing here provides: named when it is called.
static GAMEABI void Missing()
{
    plat_Log("nolf: the game called a function this build does not have (see the names above)");
    abort();
}

struct Slot { uint32_t p, pad; uint64_t nTarget; };     // tools/mklink.py's nolf_imports, nolf_spares

static Slot* s_pSpares;
static std::unordered_map<void*, uint32_t> s_LowFunctions;

uint32_t image_LowFunction(void* pFn)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    uint32_t& n = s_LowFunctions[pFn];
    if (!n)
    {
        if (!s_pSpares || !s_pSpares->p)
        {
            plat_Log("nolf: no more low functions (mklink.py's SPARES)");
            abort();
        }
        s_pSpares->nTarget = (uint64_t)(uintptr_t)pFn;
        n = s_pSpares->p;
        s_pSpares++;
    }
    return n;
}

static bool Fail(Image* m, int fd, const char* pWhy)
{
    plat_Log("nolf: %s: %s", m->sFile.c_str(), pWhy);
    if (fd >= 0)
        close(fd);
    if (m->pBase)
#ifdef _WIN32
        win_Unmap(m->pBase);
#else
        munmap(m->pBase, m->nSize);
#endif
    delete m;
    return false;
}

#if defined(__x86_64__)
enum { MACHINE = EM_X86_64, REL_RELATIVE = 8, REL_32 = 10, REL_64 = 1, REL_RELATIVE64 = 38 };
#else
enum { MACHINE = EM_AARCH64, REL_RELATIVE = 183, REL_32 = 1, REL_64 = -1, REL_RELATIVE64 = -1 };
#endif

#ifdef _WIN32
static int pread(int fd, void* p, size_t n, long long nAt)
{
    return _lseeki64(fd, nAt, SEEK_SET) < 0 ? -1 : read(fd, p, (unsigned)n);
}
#endif

static bool Load(Image*& m)
{
    int fd = open(m->sFile.c_str(), O_RDONLY | O_CLOEXEC | O_BINARY);
    Elf32_Ehdr eh;
    if (fd < 0 || pread(fd, &eh, sizeof(eh), 0) != sizeof(eh))
        return Fail(m, fd, "cannot be read");
    if (memcmp(eh.e_ident, ELFMAG, SELFMAG) || eh.e_ident[EI_CLASS] != ELFCLASS32 || eh.e_machine != MACHINE ||
        eh.e_phnum > 32)
        return Fail(m, fd, "is not code for this processor");
    Elf32_Phdr ph[32];
    pread(fd, ph, eh.e_phnum * sizeof(ph[0]), eh.e_phoff);
#ifdef _WIN32
    const uint32_t nPage = 4096;
#else
    const uint32_t nPage = (uint32_t)sysconf(_SC_PAGESIZE);
#endif
    uint32_t nLow = 0xffffffff, nHigh = 0;
    for (int i = 0; i < eh.e_phnum; i++)
        if (ph[i].p_type == PT_LOAD)
        {
            nLow = std::min(nLow, ph[i].p_vaddr & ~(nPage - 1));
            nHigh = std::max(nHigh, ph[i].p_vaddr + ph[i].p_memsz);
        }
    m->nLow = nLow;
    m->nSize = (nHigh - nLow + nPage - 1) & ~(size_t)(nPage - 1);
    m->pBase = (char*)low_Map(m->nSize);
    if (!m->pBase)
        return Fail(m, fd, "there is no room for it below 4 GB");
#ifndef _WIN32
    mprotect(m->pBase, m->nSize, PROT_NONE);
#endif
    char* b = m->pBase - nLow;
    const Elf32_Dyn* pDyn = NULL;
    for (int i = 0; i < eh.e_phnum; i++)
    {
        const Elf32_Phdr& p = ph[i];
        if (p.p_type == PT_DYNAMIC)
            pDyn = (const Elf32_Dyn*)(b + p.p_vaddr);
        if (p.p_type != PT_LOAD)
            continue;
#ifdef _WIN32
        // (read, not mapped: the file's pieces are not at Windows' 64 KB steps)
        if (p.p_filesz && pread(fd, b + p.p_vaddr, p.p_filesz, p.p_offset) != (int)p.p_filesz)
            return Fail(m, fd, "cannot be read");
#else
        int nProt = (p.p_flags & PF_R ? PROT_READ : 0) | (p.p_flags & PF_W ? PROT_WRITE : 0) |
                    (p.p_flags & PF_X ? PROT_EXEC : 0);
        uint32_t at = p.p_vaddr & ~(nPage - 1), nSkew = p.p_vaddr - at;
        uint32_t nFile = p.p_filesz + nSkew, nMem = p.p_memsz + nSkew;
        uint32_t nFilePages = (nFile + nPage - 1) & ~(nPage - 1), nMemPages = (nMem + nPage - 1) & ~(nPage - 1);
        if (p.p_filesz && mmap(b + at, nFile, nProt, MAP_PRIVATE | MAP_FIXED, fd, p.p_offset - nSkew) == MAP_FAILED)
            return Fail(m, fd, "cannot be mapped");
        if (nMem > nFile)
        {
            if (p.p_filesz && (nProt & PROT_WRITE))
                memset(b + at + nFile, 0, std::min(nFilePages, nMemPages) - nFile);
            if (nMemPages > nFilePages || !p.p_filesz)
            {
                uint32_t nFrom = p.p_filesz ? nFilePages : 0;
                mprotect(b + at + nFrom, nMemPages - nFrom, nProt);
            }
        }
#endif
    }
    if (!pDyn)
        return Fail(m, fd, "is not a shared library");

    uint32_t nRela = 0, nRelaSize = 0, nSym = 0, nStr = 0, nHash = 0, nInit = 0, nInitSize = 0;
    for (const Elf32_Dyn* d = pDyn; d->d_tag != DT_NULL; d++)
        switch (d->d_tag)
        {
        case DT_RELA: nRela = d->d_un.d_ptr; break;
        case DT_RELASZ: nRelaSize = d->d_un.d_val; break;
        case DT_SYMTAB: nSym = d->d_un.d_ptr; break;
        case DT_STRTAB: nStr = d->d_un.d_ptr; break;
        case DT_HASH: nHash = d->d_un.d_ptr; break;
        case DT_INIT_ARRAY: nInit = d->d_un.d_ptr; break;
        case DT_INIT_ARRAYSZ: nInitSize = d->d_un.d_val; break;
        case DT_PLTRELSZ:
            return Fail(m, fd, "was linked with functions missing");
        }
    const Elf32_Sym* pSym = (const Elf32_Sym*)(b + nSym);
    const char* pStr = b + nStr;
    const Elf32_Rela* r = (const Elf32_Rela*)(b + nRela);
    for (uint32_t i = 0; i < nRelaSize / sizeof(*r); i++)
    {
        int nType = ELF32_R_TYPE(r[i].r_info);
        const Elf32_Sym& s = pSym[ELF32_R_SYM(r[i].r_info)];
        char* at = b + r[i].r_offset;
        uint32_t nBase = (uint32_t)(uintptr_t)b;
        if (nType == REL_RELATIVE)
            *(uint32_t*)at = nBase + r[i].r_addend;
        else if (nType == REL_RELATIVE64)
            *(uint64_t*)at = nBase + r[i].r_addend;
        else if ((nType == REL_32 || nType == REL_64) && s.st_shndx != SHN_UNDEF)
        {
            uint32_t v = nBase + s.st_value + r[i].r_addend;
            if (nType == REL_64)
                *(uint64_t*)at = v;
            else
                *(uint32_t*)at = v;
        }
        else
        {
            char why[256];
            snprintf(why, sizeof(why), "has a relocation of type %d for %s", nType, pStr + s.st_name);
            return Fail(m, fd, why);
        }
    }
#ifdef _WIN32
    for (int i = 0; i < eh.e_phnum; i++)
        if (ph[i].p_type == PT_LOAD && !(ph[i].p_flags & PF_W))
        {
            uint32_t at = ph[i].p_vaddr & ~(nPage - 1);
            win_Protect(b + at, ph[i].p_vaddr + ph[i].p_memsz - at, false, (ph[i].p_flags & PF_X) != 0);
        }
#endif
    uint32_t nSyms = ((const uint32_t*)(b + nHash))[1];
    for (uint32_t i = 1; i < nSyms; i++)
        if (pSym[i].st_shndx != SHN_UNDEF)
            m->symbols[pStr + pSym[i].st_name] = (uint32_t)(uintptr_t)b + pSym[i].st_value;
    close(fd);

    // the platform's functions
    std::string sMissing;
    for (Slot* s = (Slot*)image_Symbol(m, "nolf_imports"); s && s->p; s++)
    {
        const char* pName = (const char*)(uintptr_t)s->p;
        void* p = FindImport(pName);
        if (!p)
            sMissing += std::string(" ") + pName;
        s->nTarget = (uint64_t)(uintptr_t)(p ? p : (void*)Missing);
    }
    if (!sMissing.empty())
        plat_Log("nolf: %s needs what this build does not have:%s", m->sName.c_str(), sMissing.c_str());
    if (!s_pSpares)
        s_pSpares = (Slot*)image_Symbol(m, "nolf_spares");
    static const char* const s_Std[] = { "stdin", "stdout", "stderr" };
    FILE* f[] = { stdin, stdout, stderr };
    for (int i = 0; i < 3; i++)
        if (uint32_t* p = (uint32_t*)image_Symbol(m, s_Std[i]))
            *p = low_To(f[i]);

    {
        std::lock_guard<std::mutex> lock(s_Lock);
        s_Images.push_back(m);
    }
    for (uint32_t i = 0; i < nInitSize / 4; i++)
    {
        uint32_t fn = ((const uint32_t*)(b + nInit))[i];
        if (fn && fn != 0xffffffff)
            ((void (GAMEABI *)())(uintptr_t)fn)();
    }
    return true;
}

Image* image_Open(const char* pFile)
{
    Image* m = new Image;
    m->sFile = pFile;
    m->sName = m->sFile.substr(m->sFile.rfind('/') + 1);     // (npos + 1 is 0)
    m->pBase = NULL;
    m->nSize = 0;
    if (!Load(m))
        return NULL;
    if (getenv("NOLF_IMAGES"))
        plat_Log("nolf: %s at %p", pFile, m->pBase - m->nLow);
    return m;
}

void image_Close(Image* m)
{
    if (void* p = image_Symbol(m, "nolf_image_fini"))
        ((void (GAMEABI *)())p)();
    {
        std::lock_guard<std::mutex> lock(s_Lock);
        s_Images.erase(std::remove(s_Images.begin(), s_Images.end(), m), s_Images.end());
    }
#ifdef _WIN32
    win_Unmap(m->pBase);
#else
    munmap(m->pBase, m->nSize);
#endif
    delete m;
}

void* image_Symbol(Image* m, const char* pName)
{
    std::unordered_map<std::string, uint32_t>::iterator it = m->symbols.find(pName);
    return it == m->symbols.end() ? NULL : (void*)(uintptr_t)it->second;
}

// ---- threads --------------------------------------------------------------------------------------

static pthread_t s_GameThread;
static int       s_nGameThread;             // gettid's

struct RunLow { int (*pFn)(void*); void* pArg; int nResult; };
static void* RunLowMain(void* p)
{
    RunLow* r = (RunLow*)p;
#ifdef _WIN32
    s_nGameThread = win_ThreadId();
#else
    s_nGameThread = (int)syscall(SYS_gettid);
#endif
    r->nResult = r->pFn(r->pArg);
    return NULL;
}

int image_RunLow(int (*pFn)(void*), void* pArg)
{
    const size_t nStack = 16 << 20;
    RunLow r = { pFn, pArg, 1 };
    void* pStack = low_Map(nStack);
#ifdef _WIN32
    // (on this thread, which made nothing yet: Windows wants a window's
    // messages read by the thread that made it, and this one is as good)
    if (!pStack)
    {
        plat_Log("nolf: no stack for the game below 4 GB");
        return 1;
    }
    win_OnStack(pStack, nStack, [](void* p) { RunLowMain(p); }, &r);
    return r.nResult;
#else
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_t t;
    if (!pStack || pthread_attr_setstack(&attr, pStack, nStack) || pthread_create(&t, &attr, RunLowMain, &r))
    {
        plat_Log("nolf: no stack for the game below 4 GB");
        return 1;
    }
    s_GameThread = t;
    pthread_attr_destroy(&attr);
    pthread_join(t, NULL);
    return r.nResult;
#endif
}

// ---- crashes --------------------------------------------------------------------------------------

// The names of an image's functions, from the file's whole symbol table.
static void ReadNames(Image* m)
{
    FILE* f = fopen(m->sFile.c_str(), "rb");
    if (!f)
        return;
    Elf32_Ehdr eh;
    std::vector<Elf32_Shdr> sh;
    if (fread(&eh, sizeof(eh), 1, f) == 1)
    {
        sh.resize(eh.e_shnum);
        fseek(f, eh.e_shoff, SEEK_SET);
        if (fread(sh.data(), sizeof(sh[0]), sh.size(), f) != sh.size())
            sh.clear();
    }
    for (const Elf32_Shdr& s : sh)
        if (s.sh_type == SHT_SYMTAB && s.sh_link < sh.size())
        {
            std::vector<Elf32_Sym> syms(s.sh_size / sizeof(Elf32_Sym));
            std::vector<char> str(sh[s.sh_link].sh_size + 1);
            fseek(f, s.sh_offset, SEEK_SET);
            size_t n = fread(syms.data(), sizeof(syms[0]), syms.size(), f);
            fseek(f, sh[s.sh_link].sh_offset, SEEK_SET);
            if (n != syms.size() || !fread(str.data(), 1, str.size() - 1, f))
                break;
            for (const Elf32_Sym& y : syms)
                if (y.st_shndx != SHN_UNDEF && ELF32_ST_TYPE(y.st_info) == STT_FUNC && y.st_name < str.size())
                    m->names.push_back(std::make_pair((uint32_t)y.st_value, std::string(&str[y.st_name])));
        }
    fclose(f);
    std::sort(m->names.begin(), m->names.end());
}

bool image_Describe(uintptr_t n, char* pBuf, int nBuf)
{
    for (Image* m : s_Images)
        if (n >= (uintptr_t)m->pBase && n < (uintptr_t)m->pBase + m->nSize)
        {
            uint32_t v = (uint32_t)(n - (uintptr_t)m->pBase) + m->nLow;
            if (m->names.empty())
                ReadNames(m);
            size_t i = std::upper_bound(m->names.begin(), m->names.end(), std::make_pair(v, std::string("\x7f"))) -
                       m->names.begin();
            if (i)
                snprintf(pBuf, nBuf, "%s+0x%x  %s+0x%x", m->sName.c_str(), v, m->names[i - 1].second.c_str(),
                         v - m->names[i - 1].first);
            else
                snprintf(pBuf, nBuf, "%s+0x%x", m->sName.c_str(), v);
            return true;
        }
    return false;
}

#ifdef _WIN32

static void OnCrash(unsigned nCode, uintptr_t nAddress, const uintptr_t* pPC, int nPC, bool bOurs)
{
    char buf[512];
    plat_Log("nolf: crashed: exception %08x at address %p, thread %d%s", nCode, (void*)nAddress, win_ThreadId(),
             win_ThreadId() == s_nGameThread ? " (the game's)" : "");
    bool bPerhaps = false;
    for (int i = 0; i < nPC; i++)
    {
        if (!pPC[i])
        {
            bPerhaps = true;
            continue;
        }
        if (!image_Describe(pPC[i], buf, sizeof(buf)) && !win_Module(pPC[i], buf, sizeof(buf)))
            snprintf(buf, sizeof(buf), "%p", (void*)pPC[i]);
        plat_Log(bPerhaps ? "  perhaps %s" : "  %s", buf);
    }
    if (!getenv("NOLF_NOMSGBOX"))
        win_MessageBox("The game has stopped working.\n\nThe file nolf.log in the game's folder says where. "
                       "Please send it along when you report this.");
}
static bool IsGame(uintptr_t n)
{
    for (Image* m : s_Images)
        if (n >= (uintptr_t)m->pBase && n < (uintptr_t)m->pBase + m->nSize)
            return true;
    return false;
}
void image_CatchCrashes() { win_CatchCrashes(OnCrash, IsGame); }

static void LogThread(const char* pWhose, int nThread)
{
    static uintptr_t at[48];
    char buf[512];
    int n = nThread ? win_Where(nThread, at, 48) : 0;
    plat_Log("nolf: %s is at%s", pWhose, n ? "" : " a place it does not say");
    for (int i = 0; i < n; i++)
    {
        if (!at[i])
            continue;
        if (!image_Describe(at[i], buf, sizeof(buf)) && !win_Module(at[i], buf, sizeof(buf)))
            snprintf(buf, sizeof(buf), "%p", (void*)at[i]);
        plat_Log(i ? "  perhaps %s" : "  %s", buf);
    }
}

#else
// Two words of memory that may not be there: a stack that is broken.
static bool Peek(uintptr_t n, uintptr_t* p)
{
    struct iovec to = { p, 2 * sizeof(*p) }, from = { (void*)n, 2 * sizeof(*p) };
    if (process_vm_readv(getpid(), &to, 1, &from, 1, 0) == (ssize_t)(2 * sizeof(*p)))
        return true;
    if (errno != ENOSYS && errno != EPERM)
        return false;
    memcpy(p, (void*)n, 2 * sizeof(*p));    // (a system without it: on trust)
    return true;
}

// Where a thread is, and what called that, and so on: from its signal
// handler, so no more than reading.
struct Where { uintptr_t pc[32]; int n; uintptr_t stack[4096]; int nStack; };
static void Walk(const ucontext_t* u, Where* w)
{
#if defined(__x86_64__)
    uintptr_t pc = (uintptr_t)u->uc_mcontext.gregs[REG_RIP], fp = (uintptr_t)u->uc_mcontext.gregs[REG_RBP],
              sp = (uintptr_t)u->uc_mcontext.gregs[REG_RSP], lr = 0;
#else
    uintptr_t pc = u->uc_mcontext.pc, fp = u->uc_mcontext.regs[29], sp = u->uc_mcontext.sp, lr = u->uc_mcontext.regs[30];
#endif
    const uintptr_t mask = ((uintptr_t)1 << 48) - 1;    // (a return address may be signed)
    const int nMax = sizeof(w->pc) / sizeof(w->pc[0]);
    w->n = 0;
    w->pc[w->n++] = pc;
    for (uintptr_t f[2]; w->n < nMax; sp = fp, fp = f[0])
    {
        // the frames are on the thread's stack; stop when one is not
        if (fp < sp || fp - sp > (16u << 20) || (fp & 7) || !Peek(fp, f) || !f[1])
            break;
        // (a function that calls nothing has no frame: its caller is only in lr)
        if (w->n == 1 && lr && (lr & mask) != (f[1] & mask) && (lr & mask) != pc)
            w->pc[w->n++] = lr & mask;
        if (w->n < nMax)
            w->pc[w->n++] = f[1] & mask;
    }
    // the stack itself, for when that ends at once (in a library built without
    // frame pointers): as much as there is, a page at a time
    w->nStack = 0;
#if defined(__x86_64__)
    sp = (uintptr_t)u->uc_mcontext.gregs[REG_RSP] & ~(uintptr_t)7;
#else
    sp = u->uc_mcontext.sp & ~(uintptr_t)7;
#endif
    while (w->n < 6 && w->nStack < (int)(sizeof(w->stack) / sizeof(w->stack[0])))
    {
        size_t n = std::min<size_t>(4096 - (sp & 4095), sizeof(w->stack) - w->nStack * sizeof(w->stack[0]));
        struct iovec to = { w->stack + w->nStack, n }, from = { (void*)sp, n };
        if (process_vm_readv(getpid(), &to, 1, &from, 1, 0) != (ssize_t)n)
            break;
        w->nStack += n / sizeof(w->stack[0]);
        sp += n;
    }
}

static void LogWhere(const Where& w)
{
    char buf[512];
    for (int i = 0; i < w.n; i++)
    {
        uintptr_t pc = w.pc[i];
        if (!image_Describe(pc, buf, sizeof(buf)))
        {
            Dl_info d;
            if (dladdr((void*)pc, &d) && d.dli_fname)
                snprintf(buf, sizeof(buf), "%s+0x%lx  %s", strrchr(d.dli_fname, '/') ? strrchr(d.dli_fname, '/') + 1 : d.dli_fname,
                         (unsigned long)(pc - (uintptr_t)d.dli_fbase), d.dli_sname ? d.dli_sname : "");
            else
                snprintf(buf, sizeof(buf), "%p", (void*)pc);
        }
        plat_Log("  %s", buf);
    }
    // whatever looks like one of our own places in the stack
    Dl_info us, d;
    if (!w.nStack || !dladdr((void*)&LogWhere, &us))
        return;
    int nTold = 0;
    for (int i = 0; i < w.nStack && nTold < 24; i++)
    {
        uintptr_t pc = w.stack[i] & (((uintptr_t)1 << 48) - 1);
        if (image_Describe(pc, buf, sizeof(buf)))
            ;
        else if (pc > (uintptr_t)us.dli_fbase && dladdr((void*)pc, &d) && d.dli_fbase == us.dli_fbase)
            snprintf(buf, sizeof(buf), "%s+0x%lx", strrchr(d.dli_fname, '/') ? strrchr(d.dli_fname, '/') + 1 : d.dli_fname,
                     (unsigned long)(pc - (uintptr_t)d.dli_fbase));
        else
            continue;
        nTold++;
        plat_Log("  perhaps %s", buf);
    }
}

static struct sigaction s_Before[32];       // whose the signals were (Android's own report)

static void OnCrash(int nSig, siginfo_t* si, void* pv)
{
    if (nSig < 32)
        sigaction(nSig, &s_Before[nSig], NULL);
    alarm(5);                               // (if the report gets stuck, as the game may have)
    plat_Log("nolf: crashed: %s at address %p, thread %d%s", strsignal(nSig), si->si_addr, (int)syscall(SYS_gettid),
             pthread_equal(pthread_self(), s_GameThread) ? " (the game's)" :
             (int)syscall(SYS_gettid) == plat_nSoundThread ? " (the sound's)" : "");
    static Where w;                         // (it is big, and the stack may be what ran out)
    Walk((const ucontext_t*)pv, &w);
    LogWhere(w);
    alarm(0);
    if (si->si_code <= 0)                   // sent, not met: it does not come again by itself
        raise(nSig);
}

// ---- freezes: where the game is when it has not moved for a while

static Where             s_Where;
static std::atomic<bool> s_bWhere;

static void OnWhere(int, siginfo_t*, void* pv)
{
    int e = errno;
    Walk((const ucontext_t*)pv, &s_Where);
    s_bWhere = true;
    errno = e;
}

static void LogThread(const char* pWhose, int nThread)
{
    s_bWhere = false;
    if (!nThread || syscall(SYS_tgkill, getpid(), nThread, SIGUSR2) != 0)
        return;
    for (int i = 0; i < 100 && !s_bWhere; i++)
        usleep(10000);
    plat_Log("nolf: %s is at%s", pWhose, s_bWhere ? "" : " a place it does not say");
    if (s_bWhere)
        LogWhere(s_Where);
}

static std::atomic<bool> s_bAsked;          // SIGUSR1 asks where the game is, on a PC

static void* Watch(void*)
{
    const int STILL = 10;                   // seconds
    unsigned nLast = plat_nMoves;
    int      nStill = 0, nTold = 0;
    for (;;)
    {
        sleep(1);
        if (s_bAsked.exchange(false))
            LogThread("the game", s_nGameThread);
        unsigned n = plat_nMoves;
        if (n != nLast || plat_bWaiting || !n)
        {
            if (nStill >= STILL)
                plat_Log("nolf: it goes on, after %d s", nStill);
            nLast = n;
            nStill = 0;
        }
        else if (++nStill == STILL && nTold < 5)
        {
            nTold++;
            plat_Log("nolf: the game has not moved for %d s", STILL);
            LogThread("the game", s_nGameThread);
            LogThread("the sound", plat_nSoundThread);
        }
    }
}

#ifndef __ANDROID__                         // (Java's there)
static void OnAsked(int) { s_bAsked = true; }
#endif

void image_CatchCrashes()
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = OnCrash;
    sa.sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK;
    static const int s_Sigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP };
    for (int n : s_Sigs)
        sigaction(n, &sa, &s_Before[n]);
    sa.sa_sigaction = OnWhere;
    sigaction(SIGUSR2, &sa, NULL);
#ifndef __ANDROID__
    signal(SIGUSR1, OnAsked);
#endif
    pthread_t t;
    if (!pthread_create(&t, NULL, Watch, NULL))
        pthread_detach(t);
}
#endif

// ---- the end: a game that was told to end does.  Whatever holds it up -- the
// headset's software, a driver -- is told of in nolf.log, once
void image_Ending()
{
    static std::atomic<bool> s_bOnce;
    if (s_bOnce.exchange(true))
        return;
    std::thread([] {
        const int MOST = 7;                 // seconds; a good one is through in one or two
        std::this_thread::sleep_for(std::chrono::seconds(MOST));
        plat_Log("nolf: the game was told to end %d s ago and is still here: ended now", MOST);
        LogThread("the game", s_nGameThread);
#ifdef _WIN32
        win_End(0);
#else
        _exit(0);
#endif
    }).detach();
}
