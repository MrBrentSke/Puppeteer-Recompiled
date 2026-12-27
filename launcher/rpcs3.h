/* RPCS3 (rpcs3.net, GPL-2.0) ophalen bij de makers zelf: de nieuwste uitgave van github.com/RPCS3/rpcs3-binaries-win. Wij verspreiden het dus niet.
 * De controlesom van de makers moet kloppen. Alleen rpcs3.exe en de dll's ernaast worden uitgepakt, in een tijdelijke map. */
#pragma once
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "sha256.h"
extern "C" {
#include "7z/7z.h"
#include "7z/7zAlloc.h"
#include "7z/7zCrc.h"
}
namespace rpcs3 {
typedef std::wstring W;
enum Fout { GOED, GESTOPT, GEEN_NET, KLOPT_NIET, SCHRIJF };
#ifndef RPCS3_BRON                     /* alleen een proefversie van de launcher wijst naar een eigen server */
#define RPCS3_BRON "https://api.github.com/repos/RPCS3/rpcs3-binaries-win/releases/latest"
#define RPCS3_BEGIN "https://github.com/RPCS3/rpcs3-binaries-win/releases/download/"
#endif

struct Net { HINTERNET h = 0; ~Net() { if (h) WinHttpCloseHandle(h); } };
inline Fout haal(const std::string& adres, size_t hoogstens, std::string& uit, std::atomic<int>* deel, std::atomic<bool>& stop)
{
    const W a(adres.begin(), adres.end()); URL_COMPONENTS u = { sizeof u }; wchar_t host[256], pad[2048]; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = pad; u.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(a.c_str(), 0, 0, &u)) return GEEN_NET; Net s, c, r; const wchar_t* wie = L"Puppeteer-Recompiled-Launcher";
    s.h = WinHttpOpen(wie, 4 /* automatische proxy */, 0, 0, 0); if (!s.h) s.h = WinHttpOpen(wie, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, 0, 0, 0); if (!s.h) return GEEN_NET; WinHttpSetTimeouts(s.h, 15000, 15000, 20000, 20000);
    c.h = WinHttpConnect(s.h, host, u.nPort, 0); if (!c.h) return GEEN_NET; r.h = WinHttpOpenRequest(c.h, L"GET", pad, 0, 0, 0, u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0); if (!r.h) return GEEN_NET;
    if (!WinHttpSendRequest(r.h, L"Accept: */*", (DWORD)-1, 0, 0, 0, 0) || !WinHttpReceiveResponse(r.h, 0)) return stop ? GESTOPT : GEEN_NET;
    DWORD code = 0, n = sizeof code, lang = 0; WinHttpQueryHeaders(r.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &n, 0); if (code != 200) return GEEN_NET; n = sizeof lang; WinHttpQueryHeaders(r.h, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, 0, &lang, &n, 0);
    if (lang > hoogstens) return KLOPT_NIET; uit.clear(); uit.reserve(lang); std::vector<char> b(1 << 16);
    for (;;) { if (stop) return GESTOPT; if (!WinHttpReadData(r.h, b.data(), (DWORD)b.size(), &n)) return GEEN_NET; if (!n) break; if (uit.size() + n > hoogstens) return KLOPT_NIET; uit.append(b.data(), n); if (deel && lang) *deel = (int)(uit.size() * 1000ull / lang); }
    return lang && uit.size() != lang ? GEEN_NET : GOED;
}
/* uit het antwoord van GitHub: het adres van het pakket en zijn controlesom */
inline bool kies(const std::string& j, std::string& adres, std::string& som)
{
    const std::string k = "\"browser_download_url\""; size_t vorig = 0; int best = -1;
    for (size_t p = j.find(k); p != std::string::npos; p = j.find(k, p + 1)) {
        const size_t a = j.find('"', p + k.size()), e = a == std::string::npos ? a : j.find('"', a + 1); if (e == std::string::npos) break; const std::string u = j.substr(a + 1, e - a - 1); const std::string deel = j.substr(vorig, p - vorig); vorig = e;
        if (u.compare(0, sizeof RPCS3_BEGIN - 1, RPCS3_BEGIN) || u.size() < 3 || u.compare(u.size() - 3, 3, ".7z") || u.find("aarch64") != std::string::npos || u.find("arm64") != std::string::npos) continue;
        const int w = (u.find("win64") != std::string::npos) + (u.find("msvc") != std::string::npos); if (w <= best) continue; best = w; adres = u; som.clear();
        const size_t d = deel.rfind("\"sha256:"); if (d != std::string::npos) som = deel.substr(d + 8, 64);
    }
    auto goed = [](const std::string& s) { return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == std::string::npos; }; if (best < 0) return false;
    if (!goed(som)) { size_t b = j.find("\"body\""); if (b != std::string::npos && (b = j.find('"', b + 6)) != std::string::npos) som = j.substr(b + 1, 64); }      /* de makers zetten hem ook in de tekst */
    return goed(som);
}
/* een 7z uit het geheugen lezen */
struct Bron { ISeekInStream s; const std::string* d; size_t p; };
inline SRes b_lees(ISeekInStreamPtr p, void* b, size_t* n) { Bron* z = (Bron*)p; *n = std::min(*n, z->d->size() - z->p); memcpy(b, z->d->data() + z->p, *n); z->p += *n; return SZ_OK; }
inline SRes b_zoek(ISeekInStreamPtr p, Int64* o, ESzSeek w) { Bron* z = (Bron*)p; const Int64 v = (w == SZ_SEEK_SET ? 0 : w == SZ_SEEK_CUR ? (Int64)z->p : (Int64)z->d->size()) + *o; if (v < 0 || (UInt64)v > z->d->size()) return SZ_ERROR_READ; z->p = (size_t)v; *o = v; return SZ_OK; }
inline void* g_neem(ISzAllocPtr, size_t n) { return n ? malloc(n) : 0; }
inline void g_geef(ISzAllocPtr, void* p) { free(p); }
inline Fout uitpakken(const std::string& d, const W& map, std::atomic<bool>& stop)
{
    static const ISzAlloc al = { g_neem, g_geef }; Bron b = { { b_lees, b_zoek }, &d, 0 }; CLookToRead2 l; LookToRead2_CreateVTable(&l, False); std::vector<Byte> buf(1 << 18); l.buf = buf.data(); l.bufSize = buf.size(); l.realStream = &b.s; LookToRead2_INIT(&l)
    CrcGenerateTable(); CSzArEx a; SzArEx_Init(&a); Byte* uit = 0; size_t groot = 0; UInt32 blok = 0xFFFFFFFF; Fout r = SzArEx_Open(&a, &l.vt, &al, &al) == SZ_OK ? GOED : KLOPT_NIET; bool exe = false;
    for (UInt32 i = 0; r == GOED && i < a.NumFiles; i++) {
        if (stop) { r = GESTOPT; break; } if (SzArEx_IsDir(&a, i)) continue; const size_t n = SzArEx_GetFileNameUtf16(&a, i, 0); if (n < 5 || n > 200) continue; std::vector<UInt16> t(n); SzArEx_GetFileNameUtf16(&a, i, t.data()); const W naam(t.begin(), t.end() - 1);
        if (naam.find_first_of(L"/\\:") != W::npos) continue; const W e = naam.substr(naam.size() - 4); const bool is = !lstrcmpiW(naam.c_str(), L"rpcs3.exe"); if (!is && lstrcmpiW(e.c_str(), L".dll")) continue;
        size_t o = 0, m = 0; if (SzArEx_Extract(&a, &l.vt, i, &blok, &uit, &groot, &o, &m, &al, &al) != SZ_OK) { r = KLOPT_NIET; break; }
        HANDLE h = CreateFileW((map + L"\\" + naam).c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); DWORD w = 0; const bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, uit + o, (DWORD)m, &w, 0) && w == m; if (h != INVALID_HANDLE_VALUE) CloseHandle(h); if (!ok) r = SCHRIJF; exe |= is;
    }
    ISzAlloc_Free(&al, uit); SzArEx_Free(&a, &al); return r == GOED && !exe ? KLOPT_NIET : r;
}
inline void weg(const W& map)          /* onze eigen tijdelijke map, met wat RPCS3 er zelf bij zet */
{
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((map + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do { const W n = f.cFileName, p = map + L"\\" + n; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveDirectoryW(p.c_str()); else DeleteFileW(p.c_str()); } else if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) weg(p); else { SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(p.c_str()); } } while (FindNextFileW(h, &f));
    FindClose(h); RemoveDirectoryW(map.c_str());
}
inline Fout ophalen(const W& map, std::atomic<int>& deel, std::atomic<bool>& stop)
{
    std::string j, adres, som, d; Fout r = haal(RPCS3_BRON, 4u << 20, j, 0, stop); if (r != GOED) return r; if (!kies(j, adres, som)) return KLOPT_NIET;
    r = haal(adres, 400u << 20, d, &deel, stop); if (r != GOED) return r; if (sha256_hex(d.data(), d.size()) != som) return KLOPT_NIET;
    weg(map); if (!CreateDirectoryW(map.c_str(), 0)) return SCHRIJF; r = uitpakken(d, map, stop); if (r != GOED) weg(map); return r;
}
/* RPCS3 heeft dit van Microsoft nodig; bijna elke spelpc heeft het al */
inline bool heeft_vc() { wchar_t s[MAX_PATH]; GetSystemDirectoryW(s, MAX_PATH); for (const wchar_t* n : { L"\\msvcp140.dll", L"\\msvcp140_1.dll", L"\\vcruntime140.dll", L"\\vcruntime140_1.dll" }) if (GetFileAttributesW((W(s) + n).c_str()) == INVALID_FILE_ATTRIBUTES) return false; return true; }
}
