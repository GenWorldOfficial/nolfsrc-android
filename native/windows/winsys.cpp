// winsys.cpp -- the Windows build's system calls (winsys.h). Built without
// native/include, whose windows.h is the game's own.
#include "winsys.h"

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <timeapi.h>
#include <winhttp.h>

#include <errno.h>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---- memory ---------------------------------------------------------------------------------------

void* win_Map(uintptr_t nAt, size_t nBytes, bool bExec)
{
    return VirtualAlloc((void*)nAt, nBytes, MEM_RESERVE | MEM_COMMIT, bExec ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE);
}
void win_Unmap(void* p) { VirtualFree(p, 0, MEM_RELEASE); }
void win_Protect(void* p, size_t n, bool bWrite, bool bExec)
{
    DWORD nOld;
    VirtualProtect(p, n, bExec ? (bWrite ? PAGE_EXECUTE_READWRITE : PAGE_EXECUTE_READ) : bWrite ? PAGE_READWRITE : PAGE_READONLY,
                   &nOld);
    if (bExec)
        FlushInstructionCache(GetCurrentProcess(), p, n);
}

// ---- threads ----------------------------------------------------------------------------------------

// Windows keeps a stack's limits in the thread's block (gs): they go with
// the stack, as when it changes fibers.
extern "C" void win_SwitchStack(void* pTop, void* pBase, void (*fn)(void*), void* pArg);
__asm__(
    ".text\n"
    ".globl win_SwitchStack\n"
    "win_SwitchStack:\n"
    "    pushq %rbp\n"
    "    movq  %rsp, %rbp\n"
    "    pushq %gs:0x08\n"
    "    pushq %gs:0x10\n"
    "    pushq %gs:0x1478\n"
    "    pushq %rbx\n"
    "    movq  %rcx, %gs:0x08\n"
    "    movq  %rdx, %gs:0x10\n"
    "    movq  %rdx, %gs:0x1478\n"
    "    leaq  -48(%rcx), %rsp\n"
    "    movq  %r9, %rcx\n"
    "    call  *%r8\n"
    "    leaq  -32(%rbp), %rsp\n"
    "    popq  %rbx\n"
    "    popq  %gs:0x1478\n"
    "    popq  %gs:0x10\n"
    "    popq  %gs:0x08\n"
    "    popq  %rbp\n"
    "    ret\n");

__asm__(
    ".globl win_SetJump\n"
    "win_SetJump:\n"
    "    movq (%rsp), %rax\n"
    "    movq %rax, 0(%rcx)\n"
    "    leaq 8(%rsp), %rax\n"
    "    movq %rax, 8(%rcx)\n"
    "    movq %rbp, 16(%rcx)\n"
    "    movq %rbx, 24(%rcx)\n"
    "    movq %rdi, 32(%rcx)\n"
    "    movq %rsi, 40(%rcx)\n"
    "    movq %r12, 48(%rcx)\n"
    "    movq %r13, 56(%rcx)\n"
    "    movq %r14, 64(%rcx)\n"
    "    movq %r15, 72(%rcx)\n"
    "    movaps %xmm6, 80(%rcx)\n"
    "    movaps %xmm7, 96(%rcx)\n"
    "    movaps %xmm8, 112(%rcx)\n"
    "    movaps %xmm9, 128(%rcx)\n"
    "    movaps %xmm10, 144(%rcx)\n"
    "    movaps %xmm11, 160(%rcx)\n"
    "    movaps %xmm12, 176(%rcx)\n"
    "    movaps %xmm13, 192(%rcx)\n"
    "    movaps %xmm14, 208(%rcx)\n"
    "    movaps %xmm15, 224(%rcx)\n"
    "    xorl %eax, %eax\n"
    "    ret\n"
    ".globl win_Jump\n"
    "win_Jump:\n"
    "    movq 16(%rcx), %rbp\n"
    "    movq 24(%rcx), %rbx\n"
    "    movq 32(%rcx), %rdi\n"
    "    movq 40(%rcx), %rsi\n"
    "    movq 48(%rcx), %r12\n"
    "    movq 56(%rcx), %r13\n"
    "    movq 64(%rcx), %r14\n"
    "    movq 72(%rcx), %r15\n"
    "    movaps 80(%rcx), %xmm6\n"
    "    movaps 96(%rcx), %xmm7\n"
    "    movaps 112(%rcx), %xmm8\n"
    "    movaps 128(%rcx), %xmm9\n"
    "    movaps 144(%rcx), %xmm10\n"
    "    movaps 160(%rcx), %xmm11\n"
    "    movaps 176(%rcx), %xmm12\n"
    "    movaps 192(%rcx), %xmm13\n"
    "    movaps 208(%rcx), %xmm14\n"
    "    movaps 224(%rcx), %xmm15\n"
    "    movq 8(%rcx), %rsp\n"
    "    movl $1, %eax\n"
    "    jmpq *0(%rcx)\n");

void win_OnStack(void* pStack, size_t nStack, void (*fn)(void*), void* pArg)
{
    win_SwitchStack((char*)pStack + nStack, pStack, fn, pArg);
}
int win_ThreadId() { return (int)GetCurrentThreadId(); }

// laptops, and PCs with a second GPU in the processor: the fast one, please
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int   AmdPowerXpressRequestHighPerformance = 1;
}

void win_Sleep(unsigned n)
{
    if (!n)
    {
        SwitchToThread();
        return;
    }
    // (one for each thread; Windows 10 1803 has the precise kind)
    static thread_local HANDLE s_h;
    static thread_local bool   s_bTried;
    if (!s_bTried)
    {
        s_bTried = true;
        s_h = CreateWaitableTimerExW(NULL, NULL, 0x2 /* HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
    }
    LARGE_INTEGER t;
    t.QuadPart = -(LONGLONG)n * 10000;
    if (s_h && SetWaitableTimer(s_h, &t, 0, NULL, NULL, FALSE))
        WaitForSingleObject(s_h, INFINITE);
    else
        Sleep(n);
}

float win_BestTimers()
{
    // Windows 11 gives a window that is covered, and "efficient" programs,
    // coarse timers: not this one
    struct { ULONG Version, ControlMask, StateMask; } s = { 1, 0x1 | 0x4, 0 };
    typedef BOOL (WINAPI *Fn)(HANDLE, int, void*, DWORD);
    if (Fn fn = (Fn)(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetProcessInformation"))
        fn(GetCurrentProcess(), 4 /* ProcessPowerThrottling */, &s, sizeof(s));
    timeBeginPeriod(1);
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    win_Sleep(1);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < 5; i++)
        win_Sleep(1);
    QueryPerformanceCounter(&b);
    return (float)((b.QuadPart - a.QuadPart) * 200.0 / f.QuadPart);
}

// ---- the program ---------------------------------------------------------------------------------------

bool win_Replace(const char* pFrom, const char* pTo)
{
    return MoveFileExA(pFrom, pTo, MOVEFILE_REPLACE_EXISTING) != 0;
}

void win_ExePath(char* pBuf, size_t nBuf)
{
    DWORD n = GetModuleFileNameA(NULL, pBuf, (DWORD)nBuf);
    if (!n || n >= nBuf)
        n = 0;
    pBuf[n] = 0;
    for (char* p = pBuf; *p; p++)
        if (*p == '\\')
            *p = '/';
}
void win_MessageBox(const char* pText) { MessageBoxA(NULL, pText, "No One Lives Forever", MB_OK | MB_ICONERROR); }

// ---- a headset (nolfplat_vr.cpp)
extern "C" {
// what the system names as the OpenXR runtime in use
bool win_ActiveRuntime(char* pBuf, size_t nBuf)
{
    DWORD n = (DWORD)nBuf;
    return RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Khronos\\OpenXR\\1", "ActiveRuntime", RRF_RT_REG_SZ, NULL, pBuf, &n) ==
           ERROR_SUCCESS;
}
void* win_LoadRuntime(const char* pPath)
{
    HMODULE h = LoadLibraryExA(pPath, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    return (void*)h;
}
void* win_RuntimeSymbol(void* h, const char* pName) { return (void*)GetProcAddress((HMODULE)h, pName); }
void win_GLContext(void** ppDC, void** ppRC)
{
    HMODULE h = GetModuleHandleA("opengl32.dll");
    typedef void* (WINAPI *Fn)(void);
    Fn pDC = h ? (Fn)(void*)GetProcAddress(h, "wglGetCurrentDC") : NULL;
    Fn pRC = h ? (Fn)(void*)GetProcAddress(h, "wglGetCurrentContext") : NULL;
    *ppDC = pDC ? pDC() : NULL;
    *ppRC = pRC ? pRC() : NULL;
}
}

bool win_Module(uintptr_t n, char* pBuf, size_t nBuf)
{
    HMODULE h;
    char name[MAX_PATH];
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)n, &h) ||
        !GetModuleFileNameA(h, name, sizeof(name)))
        return false;
    const char* p = strrchr(name, '\\');
    snprintf(pBuf, nBuf, "%s+0x%llx", p ? p + 1 : name, (unsigned long long)(n - (uintptr_t)h));
    return true;
}

static void (*s_pCrash)(unsigned, uintptr_t, const uintptr_t*, int, bool);

static bool (*s_pOurs)(uintptr_t);

static LONG CALLBACK OnException(EXCEPTION_POINTERS* e)
{
    // only what ends a program; drivers and libraries use the rest among themselves
    switch (e->ExceptionRecord->ExceptionCode)
    {
    case EXCEPTION_ACCESS_VIOLATION: case EXCEPTION_ILLEGAL_INSTRUCTION: case EXCEPTION_PRIV_INSTRUCTION:
    case EXCEPTION_INT_DIVIDE_BY_ZERO: case EXCEPTION_STACK_OVERFLOW: case EXCEPTION_IN_PAGE_ERROR:
        break;
    default:
        return EXCEPTION_CONTINUE_SEARCH;
    }
    // the game's code is no module of Windows', and nothing in it or in this
    // program catches one: a fault there is the end. In a library it may yet
    // be caught.
    HMODULE h = NULL;
    uintptr_t pc = e->ContextRecord->Rip;
    bool bModule = GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                      (LPCSTR)pc, &h);
    // (but the C library's are its caller's: a pointer to nowhere)
    if (bModule && h != GetModuleHandleA(NULL) && h != GetModuleHandleA("msvcrt.dll"))
        return EXCEPTION_CONTINUE_SEARCH;
    static LONG s_nOnce;
    if (InterlockedExchange(&s_nOnce, 1))
        return EXCEPTION_CONTINUE_SEARCH;
    static uintptr_t at[64];
    int n = 0;
    at[n++] = pc;
    uintptr_t fp = e->ContextRecord->Rbp, sp = e->ContextRecord->Rsp, f[2];
    SIZE_T nGot;
    while (n < 32 && fp >= sp && fp - sp < (16u << 20) && !(fp & 7) &&
           ReadProcessMemory(GetCurrentProcess(), (void*)fp, f, sizeof(f), &nGot) && f[1])
    {
        at[n++] = f[1];
        sp = fp;
        fp = f[0];
    }
    // and what looks like a place of this program's in the stack
    static uintptr_t s[1024];
    SIZE_T nStack = 0;
    for (SIZE_T k = sizeof(s); k >= 64 && !nStack; k /= 2)
        if (!ReadProcessMemory(GetCurrentProcess(), (void*)(e->ContextRecord->Rsp & ~7ull), s, k, &nStack))
            nStack = 0;
    at[n++] = 0;
    uintptr_t us = (uintptr_t)GetModuleHandleA(NULL);
    for (SIZE_T i = 0; i < nStack / 8 && n < 64; i++)
        if ((s[i] > us && s[i] - us < (8u << 20)) || s_pOurs(s[i]))
            at[n++] = s[i];
    uintptr_t nAddress = e->ExceptionRecord->NumberParameters > 1 ? e->ExceptionRecord->ExceptionInformation[1] : 0;
    s_pCrash(e->ExceptionRecord->ExceptionCode, nAddress, at, n, true);
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_CONTINUE_SEARCH;
}

static LONG WINAPI OnUnhandled(EXCEPTION_POINTERS* e)
{
    uintptr_t pc = e->ContextRecord->Rip;
    s_pCrash(e->ExceptionRecord->ExceptionCode, 0, &pc, 1, false);
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_CONTINUE_SEARCH;
}

int win_Where(int nThread, uintptr_t* pAt, int nMost)
{
    HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, nThread);
    if (!h || nMost < 2)
        return 0;
    static CONTEXT c;
    static uintptr_t s[2048];
    SIZE_T nStack = 0;
    int n = 0;
    // (nothing that takes a lock while it is held still: it may have that lock)
    if (SuspendThread(h) == (DWORD)-1)
    {
        CloseHandle(h);
        return 0;
    }
    memset(&c, 0, sizeof(c));
    c.ContextFlags = CONTEXT_FULL;
    BOOL ok = GetThreadContext(h, &c);
    for (SIZE_T k = sizeof(s); ok && k >= 64 && !nStack; k /= 2)
        if (!ReadProcessMemory(GetCurrentProcess(), (void*)(c.Rsp & ~7ull), s, k, &nStack))
            nStack = 0;
    ResumeThread(h);
    CloseHandle(h);
    if (!ok)
        return 0;
    pAt[n++] = c.Rip;
    pAt[n++] = 0;
    for (SIZE_T i = 0; i < nStack / 8 && n < nMost; i++)
    {
        HMODULE m = NULL;
        MEMORY_BASIC_INFORMATION mi;
        bool bCode = s_pOurs && s_pOurs(s[i]);
        if (!bCode && s[i] > 0x10000 && VirtualQuery((void*)s[i], &mi, sizeof(mi)) && mi.State == MEM_COMMIT &&
            (mi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
            bCode = GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                       (LPCSTR)s[i], &m);
        if (bCode)
            pAt[n++] = s[i];
    }
    return n;
}
void win_End(int nCode)
{
    TerminateProcess(GetCurrentProcess(), nCode);
    for (;;)
        Sleep(1000);
}
void win_CatchCrashes(void (*fn)(unsigned, uintptr_t, const uintptr_t*, int, bool), bool (*pOurs)(uintptr_t))
{
    s_pOurs = pOurs;
    s_pCrash = fn;
    AddVectoredExceptionHandler(1, OnException);
    SetUnhandledExceptionFilter(OnUnhandled);
}

// ---- a newer version (nolfplat_update.cpp) ------------------------------------------------------------------

bool win_Fetch(const char* pUrl, const char* pTo, uint32_t nMost, bool (*pProgress)(uint64_t))
{
    wchar_t url[1024], host[256] = L"", path[1024] = L"";
    if (!MultiByteToWideChar(CP_UTF8, 0, pUrl, -1, url, 1024))
        return false;
    URL_COMPONENTS u = {};
    u.dwStructSize = sizeof(u);
    u.lpszHostName = host; u.dwHostNameLength = 256;
    u.lpszUrlPath = path; u.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(url, 0, 0, &u))
        return false;
    bool bGood = false;
    HINTERNET s = WinHttpOpen(L"NOLF", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (s)
        WinHttpSetTimeouts(s, 6000, 6000, 15000, 15000);
    HINTERNET c = s ? WinHttpConnect(s, host, u.nPort, 0) : NULL;
    // (the redirections it follows by itself never go from https to http)
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                         u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : NULL;
    DWORD nStatus = 0, n = sizeof(nStatus);
    if (r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(r, NULL) &&
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &nStatus, &n, NULL) && nStatus == 200)
        if (FILE* f = fopen(pTo, "wb"))
        {
            static char b[1 << 16];
            uint64_t nAll = 0;
            for (;;)
            {
                if (!WinHttpReadData(r, b, sizeof(b), &n))
                    break;
                if (!n)
                {
                    bGood = true;
                    break;
                }
                nAll += n;
                if (nAll > nMost || fwrite(b, 1, n, f) != n || !pProgress(nAll))
                    break;
            }
            bGood = fclose(f) == 0 && bGood;
        }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return bGood;
}
void* win_Hold(const char* pPath)
{
    HANDLE h = CreateFileA(pPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    return h == INVALID_HANDLE_VALUE ? NULL : (void*)h;
}
bool win_Start(const char* pCommand)
{
    char cmd[2048];
    if (strlen(pCommand) >= sizeof(cmd))
        return false;
    strcpy(cmd, pCommand);
    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

// ---- sockets ------------------------------------------------------------------------------------------------
//
// The game has them as small numbers (its fd_set is bits), and reads errno.

enum { FIRST = 3, MOST = 1024 };
static SOCKET s_Sockets[MOST];
static std::mutex s_SocketLock;

static void Startup()
{
    static std::once_flag s_Once;
    std::call_once(s_Once, [] {
        WSADATA d;
        WSAStartup(MAKEWORD(2, 2), &d);
        for (SOCKET& s : s_Sockets)
            s = INVALID_SOCKET;
    });
}
static int Error()
{
    switch (WSAGetLastError())              // Linux's errno
    {
    case WSAEWOULDBLOCK: errno = 11; break;
    case WSAEINTR: errno = 4; break;
    case WSAEBADF: errno = 9; break;
    case WSAEACCES: errno = 13; break;
    case WSAEFAULT: errno = 14; break;
    case WSAEINVAL: errno = 22; break;
    case WSAENOTSOCK: errno = 88; break;
    case WSAEMSGSIZE: errno = 90; break;
    case WSAEADDRINUSE: errno = 98; break;
    case WSAEADDRNOTAVAIL: errno = 99; break;
    case WSAENETDOWN: errno = 100; break;
    case WSAENETUNREACH: errno = 101; break;
    case WSAECONNABORTED: errno = 103; break;
    case WSAECONNRESET: errno = 104; break;
    case WSAENOBUFS: errno = 105; break;
    case WSAEISCONN: errno = 106; break;
    case WSAENOTCONN: errno = 107; break;
    case WSAETIMEDOUT: errno = 110; break;
    case WSAECONNREFUSED: errno = 111; break;
    case WSAEHOSTUNREACH: errno = 113; break;
    case WSAEALREADY: errno = 114; break;
    case WSAEINPROGRESS: errno = 115; break;
    default: errno = 5; break;
    }
    return -1;
}
static SOCKET S(int s) { Startup(); return s >= FIRST && s < MOST ? s_Sockets[s] : INVALID_SOCKET; }
static int Keep(SOCKET n)
{
    if (n == INVALID_SOCKET)
        return Error();
    std::lock_guard<std::mutex> lock(s_SocketLock);
    for (int i = FIRST; i < MOST; i++)
        if (s_Sockets[i] == INVALID_SOCKET)
        {
            s_Sockets[i] = n;
            return i;
        }
    closesocket(n);
    errno = 24;
    return -1;
}
static int R(int n) { return n == SOCKET_ERROR ? Error() : n; }

int win_socket(int nFamily, int nType, int nProtocol)
{
    Startup();
    SOCKET s = socket(nFamily, nType, nProtocol);
    // Windows alone reports a port that nobody listens on as an error of the
    // next packet received (SIO_UDP_CONNRESET); Linux does not
    if (s != INVALID_SOCKET && nType == SOCK_DGRAM)
    {
        BOOL b = FALSE;
        DWORD n;
        WSAIoctl(s, 0x9800000C, &b, sizeof(b), NULL, 0, &n, NULL, NULL);
    }
    return Keep(s);
}
int win_close(int s)
{
    SOCKET n = S(s);
    if (n == INVALID_SOCKET)
        return -1;
    {
        std::lock_guard<std::mutex> lock(s_SocketLock);
        s_Sockets[s] = INVALID_SOCKET;
    }
    return R(closesocket(n));
}
int win_bind(int s, const void* a, int n) { return R(bind(S(s), (const sockaddr*)a, n)); }
int win_connect(int s, const void* a, int n)
{
    int r = connect(S(s), (const sockaddr*)a, n);
    if (r && WSAGetLastError() == WSAEWOULDBLOCK)
    {
        errno = 115;                        // EINPROGRESS, as Linux says it
        return -1;
    }
    return R(r);
}
int win_listen(int s, int n) { return R(listen(S(s), n)); }
int win_accept(int s, void* a, int32_t* p) { return Keep(accept(S(s), (sockaddr*)a, (int*)p)); }
static int Flags(int n) { return n & (MSG_OOB | MSG_PEEK | MSG_DONTROUTE); }    // (the same numbers)
int win_recv(int s, void* p, uint32_t n, int f) { return R(recv(S(s), (char*)p, (int)n, Flags(f))); }
int win_send(int s, const void* p, uint32_t n, int f) { return R(send(S(s), (const char*)p, (int)n, Flags(f))); }
int win_recvfrom(int s, void* p, uint32_t n, int f, void* a, int32_t* pLen)
{
    int r = recvfrom(S(s), (char*)p, (int)n, Flags(f), (sockaddr*)a, (int*)pLen);
    // a packet that does not fit: what fits, as Linux gives it
    if (r == SOCKET_ERROR && WSAGetLastError() == WSAEMSGSIZE)
        return (int)n;
    return R(r);
}
int win_sendto(int s, const void* p, uint32_t n, int f, const void* a, int nLen)
{
    return R(sendto(S(s), (const char*)p, (int)n, Flags(f), (const sockaddr*)a, nLen));
}
int win_getsockname(int s, void* a, int32_t* p) { return R(getsockname(S(s), (sockaddr*)a, (int*)p)); }
int win_setsockopt(int s, int nLevel, int nOption, const void* p, int nLen)
{
    if (nLevel == 1)                        // Linux's SOL_SOCKET and its options
    {
        nLevel = SOL_SOCKET;
        switch (nOption)
        {
        case 2: nOption = SO_REUSEADDR; break;
        case 6: nOption = SO_BROADCAST; break;
        case 7: nOption = SO_SNDBUF; break;
        case 8: nOption = SO_RCVBUF; break;
        case 9: nOption = SO_KEEPALIVE; break;
        case 13: nOption = SO_LINGER; break;
        default: return 0;
        }
    }
    return R(setsockopt(S(s), nLevel, nOption, (const char*)p, nLen));
}
int win_shutdown(int s, int n) { return R(shutdown(S(s), n)); }
int win_ioctl(int s, uint32_t nRequest, uint32_t* pArg)
{
    long c = nRequest == 0x5421 ? (long)FIONBIO : nRequest == 0x541B ? (long)FIONREAD : 0;
    if (!c)
    {
        errno = 22;
        return -1;
    }
    u_long v = *pArg;
    int r = R(ioctlsocket(S(s), c, &v));
    *pArg = (uint32_t)v;
    return r;
}
int win_select(int n, uint32_t* r, uint32_t* w, uint32_t* e, const int32_t* pTime)
{
    uint32_t* in[3] = { r, w, e };
    fd_set set[3];
    int nAny = 0;
    for (int k = 0; k < 3; k++)
    {
        FD_ZERO(&set[k]);
        for (int i = FIRST; in[k] && i < n && i < MOST; i++)
            if ((in[k][i / 32] >> (i & 31) & 1) && S(i) != INVALID_SOCKET)
            {
                FD_SET(S(i), &set[k]);
                nAny++;
            }
    }
    timeval tv = { pTime ? pTime[0] : 0, pTime ? pTime[1] : 0 };
    if (!nAny)                              // Windows calls that an error
    {
        Sleep(pTime ? (DWORD)(tv.tv_sec * 1000 + tv.tv_usec / 1000) : 1);
        for (int k = 0; k < 3; k++)
            if (in[k])
                memset(in[k], 0, 128);
        return 0;
    }
    int nReady = select(0, in[0] ? &set[0] : NULL, in[1] ? &set[1] : NULL, in[2] ? &set[2] : NULL, pTime ? &tv : NULL);
    if (nReady < 0)
        return Error();
    for (int k = 0; k < 3; k++)
        for (int i = 0; in[k] && i < MOST; i++)
            if ((in[k][i / 32] >> (i & 31) & 1) && (i < FIRST || i >= n || S(i) == INVALID_SOCKET || !FD_ISSET(S(i), &set[k])))
                in[k][i / 32] &= ~(1u << (i & 31));
    return nReady;
}
int win_gethostname(char* p, uint32_t n) { Startup(); return R(gethostname(p, (int)n)); }
uint32_t win_inet_addr(const char* p) { return inet_addr(p); }
int win_hostaddrs(const char* pName, uint32_t* pAddrs, int nMost)
{
    Startup();
    hostent* h = gethostbyname(pName);
    int n = 0;
    if (h && h->h_addrtype == AF_INET && h->h_length == 4)
        for (; n < nMost && h->h_addr_list[n]; n++)
            memcpy(&pAddrs[n], h->h_addr_list[n], 4);
    return n;
}
