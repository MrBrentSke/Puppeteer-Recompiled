#include "texpak.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include "../../ce/libs/video/rsx_draw_engine.h"
#include "stb_image.h"

namespace texpak {
volatile bool aan = true;
namespace {
struct Deel { const uint8_t* d; uint32_t n, fmt, w, h, lagen, pitch; std::atomic<uint8_t> klaar{0}, gevraagd{0}, gegeven{0}; };
std::unordered_map<uint64_t, Deel*> g_t;
std::vector<uint8_t*> g_png;                      /* eigen beelden blijven in het geheugen */
int g_eigen; std::atomic<int> g_gegeven{0};
std::mutex g_m; std::condition_variable g_cv; std::deque<Deel*> g_q; std::vector<Deel*> g_vooraf;
std::atomic<bool> g_nieuw{false}; uint32_t g_budget;

const uint8_t* open_map(const char* p, size_t& n)
{
#ifdef _WIN32
    HANDLE f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); if (f == INVALID_HANDLE_VALUE) return nullptr;
    LARGE_INTEGER s; GetFileSizeEx(f, &s); n = (size_t)s.QuadPart; HANDLE m = CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL); CloseHandle(f); if (!m) return nullptr;
    const void* v = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); CloseHandle(m); return (const uint8_t*)v;
#else
    const int f = open(p, O_RDONLY); if (f < 0) return nullptr; struct stat s; fstat(f, &s); n = (size_t)s.st_size;
    void* v = mmap(nullptr, n, PROT_READ, MAP_PRIVATE, f, 0); close(f); return v == MAP_FAILED ? nullptr : (const uint8_t*)v;
#endif
}
/* Leest vooraf in, zodat het tekenen nooit op de schijf hoeft te wachten. */
void lader()
{
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    size_t v = 0;
    for (;;) {
        Deel* e = nullptr; bool vraag = false;
        { std::unique_lock<std::mutex> l(g_m);
          while (v < g_vooraf.size() && g_vooraf[v]->klaar) v++;
          if (g_q.empty() && v >= g_vooraf.size()) g_cv.wait(l, [] { return !g_q.empty(); });
          if (!g_q.empty()) { e = g_q.front(); g_q.pop_front(); vraag = true; } else e = g_vooraf[v++]; }
        if (!e->klaar) { volatile uint8_t s = 0; for (uint32_t i = 0; i < e->n; i += 4096) s = (uint8_t)(s + e->d[i]); e->klaar = 1; }
        if (vraag) g_nieuw = true;
    }
}
int vraag(void*, u32 fmt, u32 w, u32 h, u32, const u8* d, u32 span, rsx_texture_standin* uit)
{
    if (!aan || w < 8 || h < 8) return 0;
    uint64_t k; const uint32_t f = fmt & 0x1Fu, bl = ((w + 3) / 4) * ((h + 3) / 4), n = f == 5 ? w * h * 4 : f == 6 ? bl * 8 : bl * 16;
    if (n > span || !sleutel(fmt, w, h, d, k)) return 0;
    const auto it = g_t.find(k); if (it == g_t.end()) return 0; Deel* e = it->second;
    if (!e->klaar) { if (!e->gevraagd.exchange(1)) { std::lock_guard<std::mutex> l(g_m); g_q.push_back(e); g_cv.notify_one(); } return 0; }
    /* Niet te veel tegelijk naar de videokaart: de rest volgt een paar beelden later. */
    if (!e->gegeven) { if (g_budget > (12u << 20)) { g_nieuw = true; return 0; } g_budget += e->n; e->gegeven = 1; g_gegeven++; }
    uit->bytes = e->d; uit->fmt = e->fmt; uit->w = e->w; uit->h = e->h; uit->levels = e->lagen; uit->pitch = e->pitch; uit->flags = e->lagen > 1 ? RSX_STANDIN_OWN_MIPS : 0;
    return 1;
}
void lees_eigen(const std::string& map)
{
    std::error_code c; namespace fs = std::filesystem;
    for (fs::recursive_directory_iterator it(map, c), einde; !c && it != einde; it.increment(c)) {
        const std::string p = it->path().string(), s = it->path().stem().string(); std::string x = it->path().extension().string(); for (auto& q : x) q = (char)tolower(q);
        if (x != ".png" && x != ".jpg" && x != ".tga") continue;
        /* de sleutel: 16 hexadecimale tekens achter elkaar */
        uint64_t k = 0; bool ok = false; for (size_t i = 0; i + 16 <= s.size() && !ok; i++) { size_t j = 0; while (j < 16 && isxdigit((unsigned char)s[i + j])) j++; if (j == 16) { k = strtoull(s.substr(i, 16).c_str(), nullptr, 16); ok = true; } }
        int w, h, nk; uint8_t* r = ok ? stbi_load(p.c_str(), &w, &h, &nk, 4) : nullptr;
        if (!r || w < 1 || h < 1 || w > 8192 || h > 8192) { fprintf(stderr, "[textuur] %s overgeslagen (%s)\n", p.c_str(), !ok ? "geen sleutel in de naam" : "niet te lezen"); if (r) stbi_image_free(r); continue; }
        size_t tot = 0; uint32_t lagen = 0; for (int a = w, b = h;; a = std::max(1, a / 2), b = std::max(1, b / 2)) { tot += (size_t)a * b * 4; lagen++; if (a == 1 && b == 1) break; }
        uint8_t* q = (uint8_t*)malloc(tot); uint8_t* o = q; std::vector<uint8_t> v(r, r + (size_t)w * h * 4), z; stbi_image_free(r); if (!q) return;
        for (int a = w, b = h;;) {
            for (size_t i = 0; i < (size_t)a * b; i++, o += 4) { o[0] = v[i * 4 + 3]; o[1] = v[i * 4]; o[2] = v[i * 4 + 1]; o[3] = v[i * 4 + 2]; }
            if (a == 1 && b == 1) break;
            const int A = std::max(1, a / 2), B = std::max(1, b / 2); z.resize((size_t)A * B * 4);
            for (int y = 0; y < B; y++) for (int X = 0; X < A; X++) for (int t = 0; t < 4; t++) {
                const int x0 = std::min(2 * X, a - 1), x1 = std::min(2 * X + 1, a - 1), y0 = std::min(2 * y, b - 1), y1 = std::min(2 * y + 1, b - 1);
                z[((size_t)y * A + X) * 4 + t] = (uint8_t)((v[((size_t)y0 * a + x0) * 4 + t] + v[((size_t)y0 * a + x1) * 4 + t] + v[((size_t)y1 * a + x0) * 4 + t] + v[((size_t)y1 * a + x1) * 4 + t] + 2) / 4); }
            v.swap(z); a = A; b = B;
        }
        Deel* e = new Deel; e->d = q; e->n = (uint32_t)tot; e->fmt = 0xA5; e->w = (uint32_t)w; e->h = (uint32_t)h; e->lagen = lagen; e->pitch = (uint32_t)w * 4; e->klaar = 1;
        g_png.push_back(q); g_t[k] = e; g_eigen++;
    }
}
}

bool sleutel(uint32_t fmt, uint32_t w, uint32_t h, const uint8_t* d, uint64_t& uit)
{
    const uint32_t f = fmt & 0x1Fu; if ((fmt & 0x80u) == 0 || f < 5 || f > 8 || !d) return false;
    const uint32_t bl = ((w + 3) / 4) * ((h + 3) / 4), n = f == 5 ? w * h * 4 : f == 6 ? bl * 8 : bl * 16;
    uint64_t k = 0x9E3779B97F4A7C15ull ^ ((uint64_t)w << 32 | h) ^ ((uint64_t)n << 17); const uint32_t st = n > 2048 ? (n / 64) & ~7u : 32;
    for (uint32_t i = 0; i < 64 && (uint64_t)i * st + 32 <= n; i++) for (int j = 0; j < 4; j++) { uint64_t v; memcpy(&v, d + (size_t)i * st + 8 * j, 8); k = (k ^ v) * 0xD6E8FEB86659FD93ull; k ^= k >> 32; }
    uit = k; return true;
}
int aantal() { return (int)g_t.size(); }
int eigen() { return g_eigen; }
int in_gebruik() { return g_gegeven; }
void zet(bool a) { aan = a; rsx_draw_engine_texture_standins_changed(); }
void beeld() { static int n; g_budget = 0; if (++n >= 6 && g_nieuw.exchange(false)) { n = 0; rsx_draw_engine_texture_standins_changed(); } }
void begin()
{
    if (const char* e = getenv("TEXTUREN")) aan = strcmp(e, "ps3") != 0;
    std::string map;
#ifdef _WIN32
    char b[MAX_PATH]; const DWORD m = GetModuleFileNameA(NULL, b, sizeof b); if (m && m < sizeof b) { map.assign(b, m); map = map.substr(0, map.find_last_of('\\') + 1); }
#endif
    std::error_code c0; std::vector<std::string> paks;   /* texturen-hd*.pak, op naam */
    for (std::filesystem::directory_iterator it(map.empty() ? "." : map, c0), einde; !c0 && it != einde; it.increment(c0)) {
        const std::string s = it->path().filename().string(); if (s.compare(0, 11, "texturen-hd") == 0 && it->path().extension() == ".pak") paks.push_back(it->path().string()); }
    std::sort(paks.begin(), paks.end());
    for (const auto& naam : paks) {
        size_t n = 0; const uint8_t* p = open_map(naam.c_str(), n); uint32_t c; if (!p || n < 16 || memcmp(p, "PUPTEX1", 8)) { fprintf(stderr, "[textuur] %s is geen texturenpakket\n", naam.c_str()); continue; }
        memcpy(&c, p + 8, 4);
        for (uint32_t i = 0; i < c && 16 + (size_t)(i + 1) * 40 <= n; i++) {
            const uint8_t* q = p + 16 + (size_t)i * 40; uint64_t k, off; uint16_t u[4]; uint32_t v[4]; memcpy(&k, q, 8); memcpy(&off, q + 8, 8); memcpy(u, q + 16, 8); memcpy(v, q + 24, 16);
            if (off > n || v[3] > n - off || g_t.count(k)) continue;
            Deel* e = new Deel; e->d = p + off; e->w = u[2]; e->h = u[3]; e->fmt = v[0]; e->lagen = v[1]; e->pitch = v[2]; e->n = v[3]; g_t[k] = e; g_vooraf.push_back(e);
        }
    }
    const int pak = (int)g_t.size(); lees_eigen(map + "texturen-eigen");
    fprintf(stderr, "[textuur] %d scherpere texturen in het pakket, %d eigen, %s\n", pak, g_eigen, aan ? "aan" : "uit");
    if (g_t.empty()) return;
    std::thread(lader).detach(); rsx_draw_engine_set_texture_standin(vraag, nullptr);
}
}
