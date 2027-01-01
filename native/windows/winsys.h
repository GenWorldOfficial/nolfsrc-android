// winsys.h -- what the Windows build has in place of POSIX (winsys.cpp, the
// one file here that sees the real windows.h: native/include has the game's).
#ifndef NOLF_WINSYS_H
#define NOLF_WINSYS_H

#include <stddef.h>
#include <stdint.h>

// ---- memory
void* win_Map(uintptr_t nAt, size_t nBytes, bool bExec);    // there, or NULL
void  win_Unmap(void* p);
void  win_Protect(void* p, size_t n, bool bWrite, bool bExec);

// ---- threads: fn(pArg) on another stack, which is all committed (the game's
// code does not touch a big frame page by page, as Windows asks)
void win_OnStack(void* pStack, size_t nStack, void (*fn)(void*), void* pArg);
int  win_ThreadId();
// n milliseconds and hardly more: Windows' own Sleep may take 16 for 1.
void win_Sleep(unsigned n);
// Timers at their best, whatever Windows thinks of the window; and how long a
// millisecond's sleep then is, for the log.
float win_BestTimers();
// setjmp and longjmp that only jump: Windows' own unwinds the stack, which it
// cannot through the game's code.
struct alignas(16) WinJump { uint64_t r[10]; uint64_t x[20]; };
extern "C" int  win_SetJump(WinJump* p) __attribute__((returns_twice));
extern "C" void win_Jump(WinJump* p) __attribute__((noreturn));

// ---- the program
bool win_Replace(const char* pFrom, const char* pTo);        // rename, over a file that's there
void win_ExePath(char* pBuf, size_t nBuf);                  // with '/'
void win_MessageBox(const char* pText);
// A crash: told once, with where it was, what called it, and after a 0 what
// may have (pOurs: whether an address is the game's code).
void win_CatchCrashes(void (*fn)(unsigned nCode, uintptr_t nAddress, const uintptr_t* pPC, int nPC, bool bOurs),
                      bool (*pOurs)(uintptr_t n));
bool win_Module(uintptr_t n, char* pBuf, size_t nBuf);      // "name.dll+0x12"
// Where another thread is, and after a 0 what in its stack looks like code; how many
int  win_Where(int nThread, uintptr_t* pAt, int nMost);
// ---- a newer version (nolfplat_update.cpp): a file from the web, up to nMost bytes; a file that
// nobody changes until this program ends; a program that goes on without this one
bool  win_Fetch(const char* pUrl, const char* pTo, uint32_t nMost, bool (*pProgress)(uint64_t));
void* win_Hold(const char* pPath);
bool  win_Start(const char* pCommand);
void win_End(int nCode) __attribute__((noreturn));          // at once: no library is asked

// ---- sockets, with Linux's numbers, which the game's code was built with
extern "C" {
int      win_socket(int nFamily, int nType, int nProtocol);
int      win_close(int s);
int      win_bind(int s, const void* a, int nLen);
int      win_connect(int s, const void* a, int nLen);
int      win_listen(int s, int n);
int      win_accept(int s, void* a, int32_t* pLen);
int      win_recv(int s, void* p, uint32_t n, int nFlags);
int      win_send(int s, const void* p, uint32_t n, int nFlags);
int      win_recvfrom(int s, void* p, uint32_t n, int nFlags, void* a, int32_t* pLen);
int      win_sendto(int s, const void* p, uint32_t n, int nFlags, const void* a, int nLen);
int      win_getsockname(int s, void* a, int32_t* pLen);
int      win_setsockopt(int s, int nLevel, int nOption, const void* p, int nLen);
int      win_shutdown(int s, int nHow);
int      win_ioctl(int s, uint32_t nRequest, uint32_t* pArg);
int      win_select(int n, uint32_t* r, uint32_t* w, uint32_t* e, const int32_t* pTime);   // bits, as Linux's fd_set
int      win_gethostname(char* p, uint32_t n);
uint32_t win_inet_addr(const char* p);
int      win_hostaddrs(const char* pName, uint32_t* pAddrs, int nMost);         // how many
}

#endif
