/* Wat de msvcrt-versie van mingw-w64 mist en de toolkit nodig heeft. */
#pragma once
#ifndef RC_INVOKED
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <time.h>
#ifndef TIME_UTC
#define TIME_UTC 1
static inline int timespec_get(struct timespec* ts, int base)
{
    FILETIME ft; GetSystemTimePreciseAsFileTime(&ft);
    unsigned long long t = ((unsigned long long)ft.dwHighDateTime << 32 | ft.dwLowDateTime) - 116444736000000000ull;
    ts->tv_sec = (time_t)(t / 10000000ull); ts->tv_nsec = (long)(t % 10000000ull) * 100;
    return base;
}
#endif
/* Windows 10 1607 en later; opgezocht zodat een oudere Windows gewoon verder gaat. */
static inline HRESULT compat_SetThreadDescription(HANDLE h, PCWSTR n)
{
    typedef HRESULT(WINAPI* F)(HANDLE, PCWSTR);
    F f = (F)(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetThreadDescription");
    return f ? f(h, n) : (HRESULT)0x80004001L;
}
static inline HRESULT compat_GetThreadDescription(HANDLE h, PWSTR* n)
{
    typedef HRESULT(WINAPI* F)(HANDLE, PWSTR*);
    F f = (F)(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetThreadDescription");
    *n = 0; return f ? f(h, n) : (HRESULT)0x80004001L;
}
#define SetThreadDescription compat_SetThreadDescription
#define GetThreadDescription compat_GetThreadDescription
static inline LONG compat_ReadAcquire(LONG const volatile* p) { return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
static inline void compat_WriteRelease(LONG volatile* p, LONG v) { __atomic_store_n(p, v, __ATOMIC_RELEASE); }
#define ReadAcquire compat_ReadAcquire
#define WriteRelease compat_WriteRelease
#endif
