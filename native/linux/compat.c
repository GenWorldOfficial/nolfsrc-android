/* compat.c -- the program for older systems than the one it is built on: a
 * new C library's headers send strtol and sscanf to names only it has. These
 * are those names, and the plain functions behind them.
 *
 * Hidden, all of them: a fmodf that others can see is what the loader gives
 * for the old one asked for below too, and then it calls itself for ever.
 */
#include <stdarg.h>
#include <stdio.h>
#include <sys/random.h>
#pragma GCC visibility push(hidden)
#define LIBC extern __attribute__((visibility("default")))
LIBC long old_strtol(const char*, char**, int) __asm__("strtol");
LIBC unsigned long old_strtoul(const char*, char**, int) __asm__("strtoul");
LIBC long long old_strtoll(const char*, char**, int) __asm__("strtoll");
LIBC unsigned long long old_strtoull(const char*, char**, int) __asm__("strtoull");
LIBC int old_vsscanf(const char*, const char*, va_list) __asm__("__isoc99_vsscanf");
LIBC int old_vfscanf(FILE*, const char*, va_list) __asm__("__isoc99_vfscanf");
long __isoc23_strtol(const char* p, char** e, int b) { return old_strtol(p, e, b); }
unsigned long __isoc23_strtoul(const char* p, char** e, int b) { return old_strtoul(p, e, b); }
long long __isoc23_strtoll(const char* p, char** e, int b) { return old_strtoll(p, e, b); }
unsigned long long __isoc23_strtoull(const char* p, char** e, int b) { return old_strtoull(p, e, b); }
int __isoc23_sscanf(const char* s, const char* f, ...)
{
    va_list a;
    va_start(a, f);
    int n = old_vsscanf(s, f, a);
    va_end(a);
    return n;
}
int __isoc23_fscanf(FILE* s, const char* f, ...)
{
    va_list a;
    va_start(a, f);
    int n = old_vfscanf(s, f, a);
    va_end(a);
    return n;
}
/* fmod, the same: the old one, by its version */
LIBC double old_fmod(double, double);
LIBC float  old_fmodf(float, float);
__asm__(".symver old_fmod, fmod@GLIBC_2.2.5");
__asm__(".symver old_fmodf, fmodf@GLIBC_2.2.5");
double fmod(double x, double y) { return old_fmod(x, y); }
float  fmodf(float x, float y) { return old_fmodf(x, y); }
int __isoc23_vsscanf(const char* s, const char* f, va_list a) { return old_vsscanf(s, f, a); }
unsigned int arc4random(void) { unsigned int n = 0; getrandom(&n, sizeof(n), 0); return n; }
