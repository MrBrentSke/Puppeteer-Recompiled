/* Debug Mode voor Puppeteer: een eigen menu in het pauzescherm (of F10).
 *
 * Draden: het menu zelf (knoppen, bladzijden, tekenen) draait op de beelddraad, een keer per beeld
 * (nu_tonen). Alles wat het spel verandert gaat als taak naar de speldraad (taak / lua). */
#include <atomic>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "ps3emu/ps3types.h"
#include "../../ce/runtime/syscalls/sys_ppu_thread.h"
#include "dbg_ui.h"
#include "beeld.h"
#include "invoer.h"
#include "taal.h"
#include "licht.h"
#include "texpak.h"
#include "dbg_studio.h"
#include "dbg_params.h"
struct Waarden { const DbgWaarde *begin() const { return kWaarden; } const DbgWaarde *end() const { return kWaarden + kWaardenN; } }; static Waarden g_waarden() { return {}; }
#ifdef _WIN32
#include <windows.h>
#endif

extern "C" uint8_t* vm_base;
extern "C" void ps3_host_quit(const char* why);
extern volatile float g_klok_turbo;                  /* main.cpp */
extern "C" { extern void (*g_fs_open_hook)(const char* path); }
static std::atomic<uint32_t> g_level_open{ 0 };      /* telt hoe vaak het spel een levelbestand uit de cache opende */
static void bestand_open(const char* p)
{
    const char* s = strrchr(p, '/'); if (!s || !strstr(p, "hdd1")) return;
    if (s[1] == 'a' && s[2] >= '1' && s[2] <= '7' && !strcmp(s + 4, ".img")) g_level_open++;   /* opent hem twee keer kort na elkaar: uitpakken en lezen */
}
extern "C" void (*g_pad_filter)(u32 port, s32* len, u16* button);

void func_004742D0_lifted(ppu_context*);  void func_00024030_lifted(ppu_context*);
void func_00097B30_lifted(ppu_context*);  void func_003821BC_lifted(ppu_context*);
void func_00043E20_lifted(ppu_context*);  void func_005BBA24_lifted(ppu_context*);
void func_0037FC08(ppu_context*);         /* script-omgeving kiezen (script, nummer) -> vorige */
void func_00466E50(ppu_context*);         /* luaL_loadbuffer(L, tekst, lengte, naam) */
void func_00465C44(ppu_context*);         /* lua_pcall(L, nargs, nresults, errfunc) */
void func_00464EA4(ppu_context*);         /* lua_gettop */
void func_0059E7C8(ppu_context*); void func_0059E83C(ppu_context*); void func_002840F4(ppu_context*);   /* menuregel: beweging spelen, volgende beweging, menugeluid */
void func_00464EBC(ppu_context*);         /* lua_settop */

namespace {
using namespace ui; using studio::Mat;
constexpr uint32_t KLAD = 0x01A00000, KLAD_MAX = 0x40000;   /* vrij stuk spelgeheugen voor scripttekst */
inline uint32_t rd32(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
inline void wr32(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
inline float rdf(uint32_t ea) { const uint32_t v = rd32(ea); float f; memcpy(&f, &v, 4); return f; }
inline void wrf(uint32_t ea, float f) { uint32_t v; memcpy(&v, &f, 4); wr32(ea, v); }
inline bool ptr_ok(uint32_t p) { return p >= 0x10000 && p < 0x50000000 && !(p & 3); }
double nu() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::string fm(const char* f, ...) { char b[512]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, taal::f(f), a); va_end(a); return b; }

/* ------------------------------------------------------------------ gedeelde stand */
std::mutex g_mx;
std::deque<std::function<void(ppu_context*)>> g_taken;
std::string g_melding; double g_melding_tot; bool g_melding_fout;
std::string g_antwoord[8];                       /* laatste antwoorden van scripts */
std::atomic<bool> g_open{ false }, g_stil{ false }, g_onsterf{ false }, g_vliegen{ false }, g_info{ false }, g_vastehoofden{ false };
std::atomic<int> g_stappen{ 0 }, g_traag{ 1 }, g_snel{ 1 };
std::atomic<uint32_t> g_script{ 0 }, g_laag{ 0 }, g_pauze{ 0 }, g_speler{ 0 };
std::atomic<uint32_t> g_tik{ 0 }, g_scripttik{ 0 };
std::atomic<int> g_sluitpauze{ 0 }, g_vx{ 0 }, g_vy{ 0 };              /* zoveel padlezingen lang "rondje" sturen */

void meld(const std::string& s, bool fout = false) { std::lock_guard<std::mutex> l(g_mx); g_melding = s; g_melding_fout = fout; g_melding_tot = nu() + (fout ? 6 : 3); }
void taak(std::function<void(ppu_context*)> f) { std::lock_guard<std::mutex> l(g_mx); if (g_taken.size() < 200) g_taken.push_back(std::move(f)); }

/* ------------------------------------------------------------------ het spel aanroepen (speldraad) */
uint32_t roep(ppu_context* c, void (*f)(ppu_context*), std::initializer_list<uint32_t> a)
{
    /* Met de echte context, niet met een kopie: lwarx/stwcx. herkennen de draad aan zijn context en
     * blijven anders eeuwig mislukken. */
    const ppu_context oud = *c; c->gpr[1] = (oud.gpr[1] - 0x400) & ~15ull;
    int i = 3; for (uint32_t v : a) c->gpr[i++] = v;
    f(c); const uint32_t r = (uint32_t)c->gpr[3]; *c = oud; return r;
}
bool lua_kan()
{
    const uint32_t s = g_script, l = g_laag;
    return ptr_ok(s) && ptr_ok(l) && ptr_ok(rd32(s + 8));
}
std::string lua_doe(ppu_context* c, const std::string& code, bool& goed)
{
    goed = false;
    if (!lua_kan()) return "er loopt nu geen level";
    if (code.size() + 1 >= KLAD_MAX) return "script te lang";
    const uint32_t s = g_script, L = rd32(s + 8);
    memcpy(vm_base + KLAD + 64, code.c_str(), code.size() + 1); memcpy(vm_base + KLAD, "=debug", 7);
    const uint32_t oud = roep(c, func_0037FC08, { s, rd32(s + 0x10) }), a = rd32(0x79B864), d = rd32(0x79B868);
    wr32(0x79B864, g_laag); wr32(0x79B868, 0);
    const uint32_t top = roep(c, func_00464EA4, { L });
    uint32_t r = roep(c, func_00466E50, { L, KLAD + 64, (uint32_t)code.size(), KLAD });
    if (!r) r = roep(c, func_00465C44, { L, 0, 1, 0 });
    std::string uit; const uint32_t t = rd32(L + 8), v = rd32(t - 8), k = rd32(t - 4);
    if (k == 4) uit = (const char*)vm_base + v + 16;
    else if (k == 3) { float f; memcpy(&f, &v, 4); uit = fm("%g", f); }
    else if (k == 1) uit = v ? "true" : "false";
    roep(c, func_00464EBC, { L, top });
    wr32(0x79B864, a); wr32(0x79B868, d); roep(c, func_0037FC08, { s, oud });
    goed = !r; return uit;
}
/* Script uitvoeren; ok = melding als het lukte ("" = geen), vak = antwoord bewaren in g_antwoord[vak]. */
void lua(const std::string& code, const std::string& ok = "", int vak = -1)
{
    taak([=](ppu_context* c) {
        bool g; const std::string r = lua_doe(c, code, g);
        if (!g) { fprintf(stderr, "[debug] script mislukt: %s\n", r.c_str()); if (vak < 0) meld(r.size() > 90 ? r.substr(0, 90) : r, true); }
        else { if (vak >= 0) { std::lock_guard<std::mutex> l(g_mx); g_antwoord[vak] = r; } if (!ok.empty()) { meld(ok); if (g_stil) g_stappen += 2; } }
    });
}
std::string antwoord(int k) { std::lock_guard<std::mutex> l(g_mx); return g_antwoord[k]; }
void doe_taken(ppu_context* c)
{
    for (int n = 0; n < 50; n++) {
        std::function<void(ppu_context*)> f;
        { std::lock_guard<std::mutex> l(g_mx); if (g_taken.empty()) return; f = std::move(g_taken.front()); g_taken.pop_front(); }
        f(c);
    }
}

/* ------------------------------------------------------------------ vrije camera */
struct Vrij { std::atomic<bool> aan{ false }; float p[3] = {}, yaw = 0, pitch = 0, fov = 45, snel = 1; } g_cam;
std::atomic<bool> g_studiocam{ false }; Mat g_sP, g_sV; float g_sdicht, g_sver; std::mutex g_smx;
struct CamKopie { float dicht, ver; uint32_t ea = 0; float proj[16], vp[16], w[16], fov, fov2; uint32_t gezet[16]; bool heeft = false; } g_ck;
float g_beeldproj[16], g_beeldw[16]; std::mutex g_cammx; bool g_beeldcam;

void cam_lees(uint32_t ea, float* d, int n) { for (int i = 0; i < n; i++) d[i] = rdf(ea + 4 * i); }
void cam_schrijf(uint32_t ea, const float* d, int n) { for (int i = 0; i < n; i++) wrf(ea + 4 * i, d[i]); }

/* Het echte tekenobject (cam + 4) heeft eigen kopieen: wereld +0x10, kijk +0x50, lens +0x90, samen +0xD0,
 * en de lensgetallen (hoek, verhouding, dichtbij, ver) op +0x110. */
void node_zet(uint32_t cam, const float* lens, float hoek, float dicht, float ver)
{
    const uint32_t n = rd32(cam + 4); if (!ptr_ok(n)) return;
    float w[16], vp[16], v[16] = {}; cam_lees(cam + 0xA0, w, 16); cam_lees(cam + 0x60, vp, 16);
    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) v[j * 4 + i] = w[i * 4 + j]; v[12 + i] = -(w[i * 4] * w[12] + w[i * 4 + 1] * w[13] + w[i * 4 + 2] * w[14]); } v[15] = 1;
    cam_schrijf(n + 0x10, w, 16); cam_schrijf(n + 0x50, v, 16); cam_schrijf(n + 0x90, lens, 16); cam_schrijf(n + 0xD0, vp, 16);
    wrf(n + 0x110, hoek); wrf(n + 0x118, dicht); wrf(n + 0x11C, ver);
}
void camera_voor(uint32_t cam)
{
    if (!ptr_ok(cam) || rd32(cam) != 0x6123C8) return;
    float w[16]; cam_lees(cam + 0xA0, w, 16);
    uint32_t ruw[16]; for (int i = 0; i < 16; i++) ruw[i] = rd32(cam + 0xA0 + 4 * i);
    const bool vanmij = g_ck.heeft && g_ck.ea == cam && !memcmp(ruw, g_ck.gezet, sizeof ruw);
    if (!vanmij) { g_ck.ea = cam; g_ck.heeft = false; cam_lees(cam + 0x20, g_ck.proj, 16); cam_lees(cam + 0x60, g_ck.vp, 16); memcpy(g_ck.w, w, sizeof w); g_ck.fov = rdf(cam + 8); g_ck.fov2 = rdf(cam + 0x18); g_ck.dicht = rdf(cam + 0x10); g_ck.ver = rdf(cam + 0x14); }
    if (g_studiocam) {
        Mat P, V; float di, ve; { std::lock_guard<std::mutex> l(g_smx); P = g_sP; V = g_sV; di = g_sdicht; ve = g_sver; }
        float pr[16], n[16] = {}, u[16]; const Mat vp = studio::maal(P, V);
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { pr[j * 4 + i] = P.m[i][j]; u[j * 4 + i] = vp.m[i][j]; }
        for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) n[i * 4 + j] = V.m[i][j]; } n[15] = 1;
        for (int j = 0; j < 3; j++) n[12 + j] = -(V.m[0][j] * V.m[0][3] + V.m[1][j] * V.m[1][3] + V.m[2][j] * V.m[2][3]);
        cam_schrijf(cam + 0x20, pr, 16); cam_schrijf(cam + 0x60, u, 16); cam_schrijf(cam + 0xA0, n, 16); wrf(cam + 8, 2 * atanf(1 / pr[0])); wrf(cam + 0x10, di); wrf(cam + 0x14, ve); node_zet(cam, pr, 2 * atanf(1 / pr[0]), di, ve);
        for (int i = 0; i < 16; i++) g_ck.gezet[i] = rd32(cam + 0xA0 + 4 * i); g_ck.heeft = true;
    } else if (g_cam.aan) {
        wrf(cam + 0x10, g_ck.dicht); wrf(cam + 0x14, g_ck.ver);
        const float cy = cosf(g_cam.yaw), sy = sinf(g_cam.yaw), cp = cosf(g_cam.pitch), sp = sinf(g_cam.pitch);
        const float n[16] = { cy, 0, -sy, 0,  sy * sp, cp, cy * sp, 0,  sy * cp, -sp, cy * cp, 0,  g_cam.p[0], g_cam.p[1], g_cam.p[2], 1 };
        float pr[16]; memcpy(pr, g_ck.proj, sizeof pr); const float f = 1.0f / tanf(g_cam.fov * 0.5f * 3.14159265f / 180), verh = g_ck.proj[5] / g_ck.proj[0];
        pr[0] = f; pr[5] = f * verh;
        Mat P, V = {}; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) P.m[i][j] = pr[j * 4 + i];
        for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) V.m[i][j] = n[i * 4 + j]; V.m[i][3] = -(n[i * 4] * n[12] + n[i * 4 + 1] * n[13] + n[i * 4 + 2] * n[14]); } V.m[3][3] = 1;
        const Mat vp = studio::maal(P, V); float u[16]; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) u[j * 4 + i] = vp.m[i][j];
        cam_schrijf(cam + 0x20, pr, 16); cam_schrijf(cam + 0x60, u, 16); cam_schrijf(cam + 0xA0, n, 16);
        wrf(cam + 8, g_cam.fov * 3.14159265f / 180); node_zet(cam, pr, g_cam.fov * 3.14159265f / 180, g_ck.dicht, g_ck.ver);
        for (int i = 0; i < 16; i++) g_ck.gezet[i] = rd32(cam + 0xA0 + 4 * i);
        g_ck.heeft = true;
    } else if (vanmij) {
        cam_schrijf(cam + 0x20, g_ck.proj, 16); cam_schrijf(cam + 0x60, g_ck.vp, 16); cam_schrijf(cam + 0xA0, g_ck.w, 16); wrf(cam + 8, g_ck.fov); wrf(cam + 0x10, g_ck.dicht); wrf(cam + 0x14, g_ck.ver); node_zet(cam, g_ck.proj, g_ck.fov, g_ck.dicht, g_ck.ver); g_ck.heeft = false;
    }
    std::lock_guard<std::mutex> l(g_cammx); cam_lees(cam + 0x20, g_beeldproj, 16); cam_lees(cam + 0xA0, g_beeldw, 16); g_beeldcam = true;
}
bool beeldcam(Mat& P, Mat& V)
{
    std::lock_guard<std::mutex> l(g_cammx); if (!g_beeldcam) return false;
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) P.m[i][j] = g_beeldproj[j * 4 + i];
    V = Mat{}; const float* n = g_beeldw;
    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) V.m[i][j] = n[i * 4 + j]; V.m[i][3] = -(n[i * 4] * n[12] + n[i * 4 + 1] * n[13] + n[i * 4 + 2] * n[14]); } V.m[3][3] = 1;
    return true;
}
void camera_start()
{
    std::lock_guard<std::mutex> l(g_cammx); const float* w = g_beeldw;
    for (int i = 0; i < 3; i++) g_cam.p[i] = w[12 + i];
    g_cam.yaw = atan2f(w[8], w[10]); g_cam.pitch = -asinf(std::max(-1.0f, std::min(1.0f, w[9])));
    g_cam.fov = 2 * atanf(1.0f / g_beeldproj[0]) * 180 / 3.14159265f;
}

/* ------------------------------------------------------------------ knoppen */
enum { SELECT = 1, L3 = 2, R3 = 4, START = 8, OP = 0x10, RE = 0x20, NEER = 0x40, LI = 0x80, L2 = 0x100, R2 = 0x200, L1 = 0x400, R1 = 0x800, DRIE = 0x1000, ROND = 0x2000, KRUIS = 0x4000, VIER = 0x8000 };
std::atomic<uint32_t> g_knop{ 0 }; std::atomic<uint32_t> g_nieuw{ 0 }; std::atomic<int> g_stick[4];
std::atomic<bool> g_pzkies{ false }; uint32_t g_vorigpad; std::atomic<uint32_t> g_slik{ 0 };

struct Pauze { bool open; int n, plaats, cursor; uint32_t q; uint32_t rij[16]; uint8_t nr[16]; };   /* rij/nr: de zichtbare regels */
std::atomic<int> g_pzdoel{ -1 };                 /* zichtbare regel die gekozen wordt als Debug Mode losgelaten wordt */
Pauze pauze()
{
    Pauze z{}; const uint32_t p = g_pauze;
    if (!ptr_ok(p) || rd32(p) != 0x62CD38) return z;
    const uint32_t soort = rd32(p + 0x64); if (soort > 4) return z;
    const uint32_t m = rd32(p + 0x50 + 4 * soort); if (!ptr_ok(m)) return z; const uint32_t q = rd32(m + 4); if (!ptr_ok(q)) return z;
    const uint32_t a = rd32(q + 0x24), b = rd32(q + 0x28); if (!ptr_ok(a) || b <= a || b - a > 64) return z;
    z.cursor = (int)rd32(q + 0x34); z.open = rd32(q + 0x38) == 0xFFFFFFFFu;
    for (uint32_t i = 0; i < (b - a) / 4; i++) {
        const uint32_t e = rd32(a + 4 * i); if (!ptr_ok(e)) return Pauze{}; const uint32_t f = rd32(e + 4); if (!ptr_ok(f)) return Pauze{};
        if (vm_base[f + 0xB0]) { if ((int)i == z.cursor) z.plaats = z.n; z.rij[z.n] = e; z.nr[z.n] = (uint8_t)i; z.n++; }
    }
    z.q = q; if (!z.n) z.open = false;
    return z;
}
/* Debug Mode gekozen: het spel laat zijn eigen regel los met zijn eigen beweging (7, dan 1), zodat er maar
 * een knop gekozen is. Weg van Debug Mode: het spel kiest de regel waar je heen gaat (5, dan 6). */
void pauze_kies(ppu_context* c)
{
    static bool los; const Pauze z = pauze(); if (!z.open) { los = false; return; }
    const bool wil = g_pzkies || (los && g_open); if (wil == los || rd32(z.q + 0x1C0) != 2 || rd32(z.q + 0x40)) return;
    int naar = z.plaats; if (!wil) { const int d = g_pzdoel.exchange(-1); if (d >= 0 && d < z.n) naar = d; }
    const uint32_t e = z.rij[naar]; if (rd32(e) != 0x62B350) return;
    if (!wil) wr32(z.q + 0x34, z.nr[naar]);
    if (vm_base[z.q + 0x78]) roep(c, func_002840F4, { z.q + 0x78, 0 });
    roep(c, func_0059E7C8, { e, wil ? 7u : 5u }); roep(c, func_0059E83C, { e, wil ? 1u : 6u });
    los = wil;
}
/* Waar de regels van het pauzemenu staan: hoogte van de eerste en afstand, in 1280x720. */
void pauzeplek(int n, float& y0, float& stap) { y0 = n >= 5 ? 294.0f : n == 4 ? 285.0f : 292.0f; stap = n >= 5 ? 59.0f : n == 4 ? 66.0f : 78.0f; }
void open_menu(bool uit_pauze); void studio_begin(); void studio_eind();
void sluit_menu();

void pad_filter(u32 poort, s32*, u16* b)
{
    if (poort != 0) return;
    uint32_t k = (b[2] & 0xFFu) | ((uint32_t)(b[3] & 0xFFu) << 8);
    /* De muis in het pauzemenu: naar de regel onder de aanwijzer lopen, en pas daar klikken. */
    static int doel = -1, puls, vast; static bool klikt; const Pauze pz = pauze();
    if (g_open || !pz.open) { doel = -1; klikt = false; puls = vast = 0; invoer::menu_begin(0); if (!g_open) invoer::klik(); }
    else {
        float x, y, y0, st; bool bw = false; pauzeplek(pz.n, y0, st);
        if (k) { doel = -1; klikt = false; }                         /* toetsen of controller gaan voor */
        const bool er = invoer::menu_muis(x, y, bw, 0); const int rij = er && x > 380 && x < 900 && y > y0 - st / 2 && y < y0 + st * (pz.n + 0.5f) ? (int)floorf((y - y0) / st + 0.5f) : -1;
        if (bw && rij >= 0) doel = rij; if (invoer::klik() && rij >= 0) { doel = rij; klikt = true; }
        if (doel >= 0) {
            const int hier = g_pzkies ? pz.n : pz.plaats; if (puls > 0) puls--;
            if (hier != doel) { if (puls > 4) k = hier < doel ? NEER : OP; else if (!puls) { puls = 8; k = hier < doel ? NEER : OP; } }
            else if (klikt && !puls) { vast = 4; klikt = false; } else if (!klikt && !puls) doel = -1;
        }
        if (vast > 0) { vast--; k = KRUIS; }
        b[2] = (u16)(k & 0xFF); b[3] = (u16)(k >> 8);
    }
    const uint32_t neu = k & ~g_vorigpad; g_vorigpad = k;
    g_slik = g_slik & k;                         /* ingeslikte knoppen tot ze los zijn */
    auto zet = [&](uint32_t m) { b[2] = (u16)(m & 0xFF); b[3] = (u16)((m >> 8) & 0xFF); for (int i = 8; i < 20; i++) b[i] = 0; };
    if (g_open) {
        g_knop = k; g_nieuw |= neu; for (int i = 0; i < 4; i++) g_stick[i] = b[4 + i];
        for (int i = 4; i < 8; i++) b[i] = 128;
        uint32_t stuur = 0; int n = g_sluitpauze; if (n > 0) { g_sluitpauze = n - 1; if (n % 40 > 30) stuur = ROND; }
        zet(stuur); return;
    }
    const Pauze z = pauze();
    if (g_vliegen && !z.open) { g_vx = b[4] - 128; g_vy = 128 - b[5]; b[4] = b[5] = 128; } else g_vx = g_vy = 0;
    if (!z.open) g_pzkies = false;
    else {
        const bool kies = g_pzkies; uint32_t eet = 0;
        const bool stickop = b[7] < 60, stickneer = b[7] > 196; static bool so, sn; const bool nso = stickop && !so, nsn = stickneer && !sn; so = stickop; sn = stickneer;
        const bool op = (neu & OP) || nso, neer = (neu & NEER) || nsn;
        if (kies) {
            if (neu & (KRUIS | START)) { open_menu(true); g_pzkies = false; g_slik = g_slik | k; }
            if (op) { g_pzdoel = z.n - 1; g_pzkies = false; eet = OP; } else if (neer) { g_pzdoel = 0; g_pzkies = false; eet = NEER; }
            eet |= neu & (KRUIS | START);
        } else if (neer && z.plaats == z.n - 1) { g_pzkies = true; eet = NEER; }
        else if (op && z.plaats == 0) { g_pzkies = true; eet = OP; }
        if (eet) { g_slik = g_slik | eet; }
        static bool stickeet; if ((op || neer) && eet) stickeet = true; if (!stickop && !stickneer) stickeet = false; if (stickeet) b[7] = 128;
    }
    if (g_slik) zet(k & ~g_slik);
}

/* ------------------------------------------------------------------ bladzijden */
enum Blz { B_HOOFD, B_KUTARO, B_HOOFDEN, B_TIJD, B_CAMERA, B_STUDIO, B_TEXTUUR, B_LAGEN, B_SPAWN, B_WAARDEN, B_WAARDEN2, B_LEVELS, B_SCRIPT, B_WEERGAVE, B_BEELD, B_BESTURING, B_TOETSEN, B_KNOPPEN, B_AANTAL };
struct Regel { enum { KNOP, SCHAKEL, GETAL, SUB, KOP, TEKST } s; std::string naam, waarde, uitleg; bool aan = false; std::function<void()> doe; std::function<void(int)> stel; };
struct Stapel { Blz b; int keuze, rol; };
std::vector<Stapel> g_st{ { B_HOOFD, 0, 0 } }; std::vector<Regel> g_r; std::string g_titel;
bool g_verberg; int g_hoofd = 20, g_groep; double g_opent; bool g_stilbij = true, g_uitpauze; double g_stilna; int g_stilbeeld; bool g_sluitzo;
int g_model; studio::Stand g_sd; bool g_los; int g_tex, g_texrol; Kanaal g_kan = K_RGB; float g_zoom = 1, g_texx, g_texy; bool g_texgroot, g_texklein; int g_laagnr;
std::string g_scriptnaam = "scrap.lua"; bool g_krachten[4]; bool g_hud = true; bool g_reservekopie;

void ga(Blz b) { g_st.push_back({ b, 0, 0 }); }
Regel knop(const std::string& n, std::function<void()> f, const std::string& u = "") { Regel r; r.s = Regel::KNOP; r.naam = n; r.doe = std::move(f); r.uitleg = u; return r; }
Regel sub(const std::string& n, Blz b, const std::string& u = "") { Regel r; r.s = Regel::SUB; r.naam = n; r.uitleg = u; r.doe = [b] { ga(b); }; return r; }
Regel kop(const std::string& n) { Regel r; r.s = Regel::KOP; r.naam = n; return r; }
Regel tekstr(const std::string& n, const std::string& w = "") { Regel r; r.s = Regel::TEKST; r.naam = n; r.waarde = w; return r; }
Regel schakel(const std::string& n, bool aan, std::function<void()> f, const std::string& u = "") { Regel r; r.s = Regel::SCHAKEL; r.naam = n; r.aan = aan; r.doe = std::move(f); r.uitleg = u; return r; }
Regel getal(const std::string& n, const std::string& w, std::function<void(int)> f, std::function<void()> doe = nullptr, const std::string& u = "") { Regel r; r.s = Regel::GETAL; r.naam = n; r.waarde = w; r.stel = std::move(f); r.doe = std::move(doe); r.uitleg = u; return r; }
Regel schakelaar(const std::string& n, std::atomic<bool>& b, const std::string& u = "") { return schakel(n, b, [&b] { b = !b; }, u); }

float waarde(const char* g, const char* n) { for (const DbgWaarde& w : g_waarden()) if (!strcmp(w.groep, g) && !strcmp(w.naam, n)) return rdf(w.ea + 0x3C); return 0; }
void zetwaarde(const char* g, const char* n, float f) { for (const DbgWaarde& w : g_waarden()) if (!strcmp(w.groep, g) && !strcmp(w.naam, n)) wrf(w.ea + 0x3C, f); }
std::vector<float> g_begin;                       /* de waarden zoals het spel ze had */
void bewaar_begin() { if (!g_begin.empty()) return; for (const DbgWaarde& w : g_waarden()) g_begin.push_back(rdf(w.ea + 0x3C)); }
int zoekwaarde(const char* g, const char* n) { int i = 0; for (const DbgWaarde& w : g_waarden()) { if (!strcmp(w.groep, g) && !strcmp(w.naam, n)) return i; i++; } return -1; }
Regel waarderegel(const std::string& naam, int i, const std::string& u = "")
{
    if (i < 0) return tekstr(naam, "?");
    const uint32_t ea = kWaarden[i].ea + 0x3C; const float v = rdf(ea), b = g_begin.empty() ? v : g_begin[i];
    Regel r = getal(naam, fm("%.6g", v), [ea, b](int d) { const float s = b == 0 ? 0.1f : fabsf(b) * 0.05f; float n = rdf(ea) + d * s; if (fabsf(n) < s * 0.01f) n = 0; wrf(ea, n); }, [ea, b] { wrf(ea, b); meld("Terug naar normaal"); }, u);
    r.aan = v != b; return r;
}

int g_rblz = -1;                                  /* van welke bladzijde g_r is */
void bouw()
{
    g_r.clear(); const Blz b = g_st.back().b; g_rblz = (int)b;
    switch (b) {
    case B_HOOFD:
        g_titel = "Debug Mode";
        g_r.push_back(sub("Beeldkwaliteit", B_BEELD, "Resolutie, 60 beelden per seconde, volledig scherm"));
        g_r.push_back(sub("Besturing", B_BESTURING, "Muis, toetsen en controllerknoppen zelf kiezen"));
        g_r.push_back(getal("Language", taal::engels ? "English" : "Nederlands", [](int) { taal::wissel(); }, [] { taal::wissel(); }, "English / Nederlands"));
        g_r.push_back(sub("Kutaro", B_KUTARO, "Onsterfelijk, krachten, snelheid, springen"));
        g_r.push_back(sub("Hoofden", B_HOOFDEN, "Zet een van de 100 hoofden op"));
        g_r.push_back(sub("Tijd", B_TIJD, "Stilzetten, slow motion, beeld voor beeld"));
        g_r.push_back(sub("Vrije camera", B_CAMERA, "Vlieg zelf door het toneel"));
        g_r.push_back(knop("Studio: model viewer", [] { ga(B_STUDIO); studio_begin(); lua("local n={} local function f(c) local x,y,z=get_pos(c) n[#n+1]=get_name(c)..\" \"..x..\" \"..y..\" \"..z end each_ch(f) each_obj(f) return table.concat(n,\"\\n\")", "", 0); }, "Bekijk elk model los, met eigen lampen")); g_r.back().s = Regel::SUB;
        g_r.push_back(sub("Texture viewer", B_TEXTUUR, "Alle texturen die nu geladen zijn"));
        g_r.push_back(sub("Beeldlagen en weergave", B_WEERGAVE, "Hoe het beeld is opgebouwd; HUD aan en uit"));
        g_r.push_back(sub("Spullen maken", B_SPAWN, "Voorwerpen in het level zetten"));
        g_r.push_back(sub("Levels", B_LEVELS, "Naar de volgende sc\xC3\xA8ne springen"));
        g_r.push_back(sub("Alle spelwaarden", B_WAARDEN, fm("%d waarden van de makers, live aan te passen", kWaardenN)));
        g_r.push_back(sub("Eigen script", B_SCRIPT, "Voer je eigen Lua-script uit"));
        g_r.push_back(schakelaar("Info op het scherm", g_info, "Beelden per seconde, plek, sc\xC3\xA8ne"));
        g_r.push_back(knop("Spel afsluiten", [] { static double t0; if (nu() - t0 < 4) { beeld::bewaar(); invoer::bewaar(); ps3_host_quit("menu"); } else { t0 = nu(); meld("Zeker? Druk nog een keer", true); } }, "Wat je na het laatste opslagpunt deed, ben je kwijt"));
        break;
    case B_BEELD:
        g_titel = "Beeldkwaliteit";
        g_r.push_back(getal("Resolutie", beeld::maat_tekst(), [](int d) { beeld::maat_stap(d); }, [] { beeld::maat_stap(1); }, "Hoger is scherper en vraagt meer van je videokaart"));
        g_r.push_back(getal("Beelden per seconde", beeld::fps >= 50 ? "60" : "30 (PS3)", [](int) { beeld::fps_wissel(); }, [] { beeld::fps_wissel(); }, beeld::fps >= 50 && !beeld::tussen_actief ? "Nu niet actief: het spel haalt er even te weinig" : "Bij 60 maakt je videokaart er beelden tussen; het spel blijft even snel"));
        g_r.push_back(schakel("Volledig scherm", beeld::volledig(), [] { beeld::volledig_wissel(); }));
        g_r.push_back(getal("Theaterlicht", licht::stand > 1 ? "ultra" : licht::stand ? "mooi" : "uit", [](int d) { licht::stand = (licht::stand + (d > 0 ? 1 : 2)) % 3; beeld::licht_veranderd(); }, [] { licht::stand = (licht::stand + 1) % 3; beeld::licht_veranderd(); }, beeld::aa == beeld::AA_SPU && licht::stand ? "Werkt niet samen met gladde randen op de processor" : "Lichtbundels, zachte schaduwen, weerkaatsing en gloed; vraagt videokaart"));
        g_r.push_back(getal("Gladde randen", beeld::aa == beeld::AA_SPU ? "processor (PS3)" : beeld::aa == beeld::AA_UIT ? "uit" : "videokaart", [](int d) { beeld::aa_stap(d); }, [] { beeld::aa_stap(1); }, "Videokaart is het snelst en werkt op elke resolutie"));
        if (texpak::aantal()) g_r.push_back(getal("Texturen", texpak::aan ? "HD" : "PS3", [](int) { beeld::texturen_wissel(); }, [] { beeld::texturen_wissel(); }, fm("%d scherpere en %d eigen texturen, nu %d in gebruik", texpak::aantal() - texpak::eigen(), texpak::eigen(), texpak::in_gebruik())));
        g_r.push_back(tekstr("Wordt onthouden in Puppeteer.ini"));
        break;
    case B_BESTURING:
        g_titel = "Besturing";
        g_r.push_back(schakel("Muis gebruiken", invoer::muis_aan, [] { invoer::muis_wissel(); }, "Het vriendje vliegt naar waar je wijst"));
        g_r.push_back(getal("Snelheid van de muis", fm("%d", (int)invoer::muis_snel), [](int d) { invoer::muis_stap(d); }));
        g_r.push_back(getal("Indeling", invoer::indeling == 2 ? "eigen" : invoer::indeling == 1 ? "klassiek" : "muis en toetsen", [](int d) { invoer::indeling_stap(d); }, [] { invoer::indeling_stap(1); }, "Klassiek: de toetsen van voor de muisbesturing"));
        g_r.push_back(sub("Toetsen en muisknoppen", B_TOETSEN, "Kies zelf welke toets wat doet"));
        g_r.push_back(sub("Controllerknoppen", B_KNOPPEN, "Kies zelf welke knop wat doet"));
        g_r.push_back(knop("Alles terug naar normaal", [] { invoer::alles_terug(); meld("Besturing staat weer normaal"); }));
        g_r.push_back(tekstr("Wordt onthouden in Puppeteer.ini"));
        break;
    case B_TOETSEN:
        g_titel = "Toetsen en muis";
        for (int i = 0; i < invoer::ACTIES; i++) { Regel r = knop(invoer::actie_naam(i), [i] { invoer::vang_toets(i); }, "Kies deze regel en druk dan op de nieuwe toets"); r.waarde = invoer::actie_toetsen(i); g_r.push_back(r); }
        break;
    case B_KNOPPEN:
        g_titel = "Controllerknoppen";
        for (int i = 0; i < invoer::KNOPPEN; i++) { Regel r = knop(invoer::knop_naam(i), [i] { invoer::vang_knop(i); }, "Kies deze regel en druk dan op de nieuwe knop"); r.waarde = invoer::knop_waarde(i); g_r.push_back(r); }
        break;
    case B_KUTARO: {
        g_titel = "Kutaro";
        g_r.push_back(schakelaar("Onsterfelijk", g_onsterf, "Vijanden raken je niet meer; vallen kost nog wel een hoofd"));
        g_r.push_back(schakelaar("Altijd drie hoofden", g_vastehoofden, "Vult je hoofden steeds weer aan"));
        g_r.push_back(schakelaar("Vliegen met de rechterstick", g_vliegen, "Zet Kutaro overal neer, ook in de lucht"));
        g_r.push_back(kop("Krachten"));
        static const char* const N[4] = { "Schild van de ridder", "Bommen van de ninja", "Haak van de piraat", "Kracht van de worstelaar" }; static const char* const K[4] = { "KNIGHT", "NINJA", "PIRATE", "WRESTLER" };
        for (int i = 0; i < 4; i++) g_r.push_back(schakel(N[i], g_krachten[i], [i] { g_krachten[i] = !g_krachten[i]; lua(fm("set_skill(\"%s\",%s) return 1", K[i], g_krachten[i] ? "true" : "false"), g_krachten[i] ? "Kracht gekregen" : "Kracht weg"); }));
        g_r.push_back(kop("Bewegen"));
        g_r.push_back(waarderegel("Loopsnelheid", zoekwaarde("WALK", "WalkMoveSpeed"), "Kruisje = terug naar normaal"));
        g_r.push_back(waarderegel("Snelheid in de lucht", zoekwaarde("JUMP", "AirMoveSpeed"), "Kruisje = terug naar normaal"));
        g_r.push_back(waarderegel("Zwaartekracht bij springen", zoekwaarde("JUMP", "JumpGravity"), "Lager = hoger en langer springen"));
        g_r.push_back(waarderegel("Loopsnelheid zonder hoofd", zoekwaarde("PLAYER_NO_HEAD", "WalkSpeed"), "Kruisje = terug naar normaal"));
        g_r.push_back(waarderegel("Snelheid van de knipschaar", zoekwaarde("AIR_DIR_SLASH", "Speed_First_Lv0"), "Kruisje = terug naar normaal"));
        break; }
    case B_HOOFDEN:
        g_titel = "Hoofden";
        g_r.push_back(getal("Hoofd", fm("%d van 99", g_hoofd), [](int d) { g_hoofd = ((g_hoofd + d - 1) % 99 + 99) % 99 + 1; }, [] { lua(fm("add_head(%d) return 1", g_hoofd), fm("Hoofd %d", g_hoofd)); }, "Links en rechts om te kiezen, kruisje om op te zetten"));
        g_r.push_back(knop("Volgende hoofd meteen opzetten", [] { g_hoofd = g_hoofd % 99 + 1; lua(fm("add_head(%d) return 1", g_hoofd), fm("Hoofd %d", g_hoofd)); }));
        g_r.push_back(knop("Verras me", [] { g_hoofd = 1 + rand() % 99; lua(fm("add_head(%d) return 1", g_hoofd), fm("Hoofd %d", g_hoofd)); }));
        g_r.push_back(kop("Vaste krachten"));
        g_r.push_back(schakelaar("Altijd drie hoofden", g_vastehoofden, "Vult je hoofden steeds weer aan"));
        break;
    case B_TIJD:
        g_titel = "Tijd";
        g_r.push_back(schakel("Spel stilzetten", g_stil, [] { g_stil = !g_stil; }, "Het beeld blijft lopen, het spel staat stil"));
        g_r.push_back(knop("E\xC3\xA9n beeld verder", [] { g_stil = true; g_stappen += 1; }, "Handig om een beweging uit te pluizen"));
        g_r.push_back(knop("Tien beelden verder", [] { g_stil = true; g_stappen += 10; }));
        g_r.push_back(getal("Slow motion", g_traag == 1 ? "uit" : fm("%d keer trager", (int)g_traag), [](int d) { int t = g_traag + d; g_traag = t < 1 ? 1 : t > 16 ? 16 : t; if (g_traag > 1) g_snel = 1; }));
        g_r.push_back(getal("Versnellen", g_snel == 1 ? "uit" : fm("%d keer sneller", (int)g_snel), [](int d) { int t = g_snel + d; g_snel = t < 1 ? 1 : t > 8 ? 8 : t; if (g_snel > 1) g_traag = 1; }, nullptr, "Kost rekenkracht"));
        g_r.push_back(schakel("Stilzetten als dit menu open is", g_stilbij, [] { g_stilbij = !g_stilbij; }));
        break;
    case B_CAMERA:
        g_titel = "Vrije camera";
        g_r.push_back(schakel("Vrije camera", g_cam.aan, [] { if (!g_cam.aan) camera_start(); g_cam.aan = !g_cam.aan; }, "Linkerstick vliegen, rechterstick kijken, L2 en R2 omlaag en omhoog"));
        g_r.push_back(getal("Snelheid", fm("%.1f", g_cam.snel), [](int d) { g_cam.snel = std::max(0.1f, std::min(20.0f, g_cam.snel * (d > 0 ? 1.25f : 0.8f))); }));
        g_r.push_back(getal("Lens", fm("%.0f graden", g_cam.fov), [](int d) { g_cam.fov = std::max(8.0f, std::min(130.0f, g_cam.fov + d * 2)); }));
        g_r.push_back(knop("Camera terug op zijn plek", [] { const bool a = g_cam.aan; g_cam.aan = false; g_stappen += g_stil ? 1 : 0; (void)a; meld("Camera staat weer goed"); }));
        g_r.push_back(schakel("Spel stilzetten", g_stil, [] { g_stil = !g_stil; }));
        g_r.push_back(tekstr("Driehoekje verbergt dit menu"));
        break;
    case B_WEERGAVE:
        g_titel = "Weergave";
        g_r.push_back(schakel("HUD tonen", g_hud, [] { g_hud = !g_hud; lua(fm("set_visible_hud(%s) return 1", g_hud ? "true" : "false"), g_hud ? "HUD aan" : "HUD uit"); }));
        g_r.push_back(sub("Beeldlagen bekijken", B_LAGEN, "Kleur, reli\xC3\xAB" "f, beweging, los van het licht"));
        g_r.push_back(schakel("Schaduwen", !studio::weg_schaduw, [] { studio::weg_schaduw ^= 1; }));
        g_r.push_back(schakel("Lampen", !studio::weg_licht, [] { studio::weg_licht ^= 1; }));
        g_r.push_back(schakel("Gloed", !studio::weg_nabewerking, [] { studio::weg_nabewerking ^= 1; }));
        g_r.push_back(schakelaar("Info op het scherm", g_info));
        break;
    case B_SPAWN:
        g_titel = "Spullen maken";
        g_r.push_back(knop("Maansterren bij Kutaro", [] { lua("local x,y,z=get_pos(get_pc()) for i=-3,3 do entry_item(\"MSP\",x+i*0.6,y+2.5,z) end return 1", "Zeven maansterren"); }));
        g_r.push_back(knop("Grote maanster bij Kutaro", [] { lua("local x,y,z=get_pos(get_pc()) entry_item(\"MSPB100\",x+1.2,y+2,z) return 1", "Grote maanster"); }));
        g_r.push_back(knop("Aardbeving", [] { lua("shake_camera(0.6,1.5) return 1", "Boem!"); }));
        break;
    case B_LEVELS:
        g_titel = "Levels";
        g_r.push_back(tekstr("Nu", antwoord(1)));
        g_r.push_back(knop("Volgende sc\xC3\xA8ne", [] { lua("go_to_next_layer(1) return 1", "Volgende sc\xC3\xA8ne..."); g_sluitzo = true; }, "Kan een stuk van het verhaal overslaan"));
        break;
    case B_WAARDEN: {
        g_titel = "Alle spelwaarden"; int i = 0, n = kWaardenN;
        while (i < n) { int j = i, a = 0; while (j < n && !strcmp(kWaarden[j].groep, kWaarden[i].groep)) { if (!g_begin.empty() && rdf(kWaarden[j].ea + 0x3C) != g_begin[j]) a++; j++; }
            Regel r = knop(kWaarden[i].groep, [i] { g_groep = i; ga(B_WAARDEN2); }); r.s = Regel::SUB; r.waarde = a ? fm("%d veranderd", a) : fm("%d", j - i); g_r.push_back(r); i = j; }
        break; }
    case B_WAARDEN2: {
        g_titel = kWaarden[g_groep].groep; const int n = kWaardenN;
        for (int i = g_groep; i < n && !strcmp(kWaarden[i].groep, kWaarden[g_groep].groep); i++) g_r.push_back(waarderegel(kWaarden[i].naam, i, "Links en rechts: aanpassen. L1 en R1: grote stappen. Kruisje: terug naar normaal"));
        break; }
    case B_SCRIPT:
        g_titel = "Eigen script";
        g_r.push_back(tekstr("Zet een bestand scrap.lua naast Puppeteer.exe."));
        g_r.push_back(knop("scrap.lua uitvoeren", [] {
            FILE* f = fopen(g_scriptnaam.c_str(), "rb"); if (!f) { meld("Geen scrap.lua gevonden", true); return; }
            std::string s; char bb[4096]; size_t k; while ((k = fread(bb, 1, sizeof bb, f)) > 0) s.append(bb, k); fclose(f); lua(s, "Script klaar", 2); }));
        g_r.push_back(tekstr("Antwoord", antwoord(2)));
        break;
    default: g_titel.clear(); break;
    }
}

/* ------------------------------------------------------------------ tekenen */
const Kleur GOUD = kl(0xE8C67A), WIT = kl(0xFFF6E6), DOF = kl(0xCDB9A8), ROOD = kl(0xB01822), DONKER = kl(0x14060A, 0.90f);

void hint(float x, float y, std::initializer_list<std::pair<int, const char*>> h)
{
    for (auto& p : h) {
        if (p.first < I_AANTAL) { icoon((Icoon)p.first, x, y, 24, kl(0xFFC9D6)); x += 30; }
        else { static const char* const T[] = { "L1 R1", "L2 R2", "Sticks", "Start", "Links rechts" }; const char* t = T[p.first - 10]; const float w = breed(F_KLEIN, t) + 14; rond(x, y + 2, w, 21, 6, kl(0xFFC9D6, 0.22f)); tekst(F_KLEIN, x + 7, y + 3, t, kl(0xFFC9D6)); x += w + 8; }
        x += tekst(F_KLEIN, x, y + 3, p.second, DOF) + 22;
    }
}
void paneel(float x, float y, float w, float h)
{
    rond(x - 3, y - 3, w + 6, h + 6, 17, kl(0xE8C67A, 0.55f)); rond(x, y, w, h, 14, kl(0x14060A, 0.97f)); verloop(x + 8, y + 8, w - 16, 62, kl(0x7A0E18, 0.85f), kl(0x3A0810, 0.55f));
    tekst(F_KOP, x + 26, y + 20, g_titel, WIT); vlak(x + 8, y + 70, w - 16, 1.5f, kl(0xE8C67A, 0.7f));
}
void lijst(float x, float y, float w, int zicht)
{
    Stapel& s = g_st.back(); const int n = (int)g_r.size(); const float h = 34;
    if (s.keuze < s.rol) s.rol = s.keuze; if (s.keuze >= s.rol + zicht) s.rol = s.keuze - zicht + 1; if (s.rol > std::max(0, n - zicht)) s.rol = std::max(0, n - zicht); if (s.rol < 0) s.rol = 0;
    for (int i = s.rol; i < n && i < s.rol + zicht; i++) {
        const Regel& r = g_r[i]; const float ry = y + (i - s.rol) * h; const bool k = i == s.keuze;
        if (r.s == Regel::KOP) { tekst(F_KLEIN, x + 14, ry + 9, r.naam, GOUD); vlak(x + 22 + breed(F_KLEIN, r.naam), ry + 19, w - 50 - breed(F_KLEIN, r.naam), 1, kl(0xE8C67A, 0.35f)); continue; }
        if (k) { rond(x, ry, w, h - 2, 8, kl(0xA5131F, 0.95f)); }
        const Kleur kk = k ? WIT : r.s == Regel::TEKST ? DOF : kl(0xEADBCB);
        tekst(k ? F_VET : F_TEKST, x + 14, ry + 4, r.naam, kk);
        if (r.s == Regel::SCHAKEL) { const float sx = x + w - 62; rond(sx, ry + 7, 46, 19, 10, r.aan ? kl(0x4FB36A) : kl(0x4A3A3C)); rond(r.aan ? sx + 28 : sx + 2, ry + 9, 16, 15, 8, WIT); }
        else if (r.s == Regel::SUB) { if (!r.waarde.empty()) tekst(F_KLEIN, x + w - 34, ry + 7, r.waarde, DOF, RECHTS); tekst(F_VET, x + w - 16, ry + 4, ">", k ? WIT : GOUD, RECHTS); }
        else if (!r.waarde.empty()) { const Kleur wk = r.s == Regel::GETAL ? (r.aan ? kl(0x9BE8A8) : GOUD) : DOF; if (r.s == Regel::GETAL && k) { tekst(F_VET, x + w - 16, ry + 4, ">", WIT, RECHTS); const float b = tekst(F_TEKST, x + w - 34, ry + 4, r.waarde, wk, RECHTS); tekst(F_VET, x + w - 42 - b, ry + 4, "<", WIT, RECHTS); } else tekst(F_TEKST, x + w - 16, ry + 4, r.waarde, wk, RECHTS); }
    }
    if (n > zicht) { const float bh = zicht * h, gh = bh * zicht / n; rond(x + w + 7, y, 5, bh, 2.5f, kl(0xE8C67A, 0.15f)); rond(x + w + 7, y + (bh - gh) * s.rol / std::max(1, n - zicht), 5, gh, 2.5f, kl(0xE8C67A, 0.8f)); }
}

int g_tw, g_th;
std::vector<studio::Keuze> g_lijst; int g_lijstna; double g_wacht; int g_rondom = -1, g_rondwacht; studio::Stand g_rondoud;
void studio_begin() { if (g_rondom >= 0) g_sd = g_rondoud; g_lijst.clear(); g_lijstna = 10; g_studiocam = false; g_rondom = -1; }
void studio_eind() { if (g_rondom >= 0) g_sd = g_rondoud; studio::vang = false; g_studiocam = false; g_rondom = -1; }
void studioscherm(const rsx_draw_backend* be, uint32_t surf, uint32_t w, uint32_t h, uint32_t fmt)
{
    studio::groepeer(g_los);
    if (g_lijstna > 0) {
        /* eerst een paar beelden met de gewone camera: alles wat in beeld is komt in de lijst */
        g_studiocam = false; if (!studio::groepen.empty() && --g_lijstna == 0) { g_lijst.clear(); for (auto& q : studio::groepen) g_lijst.push_back(studio::keuze(q)); if (g_model >= (int)g_lijst.size()) g_model = 0; }
    }
    const int n = (int)g_lijst.size(); int nu_groep = -1;
    if (n) {
        if (g_model >= n) g_model = 0; if (g_model < 0) g_model = n - 1; studio::Keuze& k = g_lijst[g_model];
        nu_groep = studio::dichtst(k);
        if (nu_groep >= 0 && !g_stil && g_rondom < 0) { const auto q = studio::keuze(studio::groepen[nu_groep]); for (int i = 0; i < 3; i++) k.c[i] += (q.c[i] - k.c[i]) * 0.3f; }   /* meelopen */
        if (g_rondom >= 0 && --g_rondwacht <= 0) {      /* opslaan: van alle kanten bekijken */
            studio::verzamel(nu_groep, g_rondom == 0); g_rondom++; g_rondwacht = 7;
            if (g_rondom >= 14) { g_rondom = -1; g_sd = g_rondoud; const std::string p = studio::bewaar(k.naam, "studio"); meld(p.empty() ? "Opslaan is niet gelukt" : fm("Opgeslagen in %s (%u driehoeken)", p.c_str(), studio::verzameld()), p.empty()); }
        }
        if (g_rondom >= 0) { g_sd = studio::Stand(); g_sd.licht = g_rondoud.licht; g_sd.grond = g_rondoud.grond; g_sd.afstand = 1.3f; if (g_rondom < 8) { g_sd.yaw = g_rondom * 0.7854f; g_sd.pitch = g_rondom & 1 ? 0.5f : -0.5f; } else if (g_rondom < 12) { g_sd.yaw = g_rondom * 1.5708f; g_sd.pitch = 0; } else { g_sd.yaw = 0.4f; g_sd.pitch = g_rondom == 12 ? 1.5f : -1.5f; } }
        Mat P, V; float di, ve; studio::richt(k.c, k.r, g_sd, P, V, di, ve); { std::lock_guard<std::mutex> l(g_smx); g_sP = P; g_sV = V; g_sdicht = di; g_sver = ve; } g_studiocam = true;
    }
    static const uint32_t G[4][2] = { { 0x2B2F38, 0x0C0D11 }, { 0x4A0A12, 0x120306 }, { 0x8A93A0, 0x4B515C }, { 0x000000, 0x000000 } };
    const uint32_t* g = G[g_sd.grond % 4];
    vlak(0, 0, 1280, 720, kl(g[1])); for (int i = 0; i < 12; i++) rond(320 - i * 26 + 40, 120 - i * 12, 560 + i * 52, 560 + i * 24, 280 + i * 12, kl(g[0], 0.10f));
    eind();
    if (nu_groep >= 0) studio::toon(be, surf, w, h, fmt, nu_groep, g_sd);
    begin(be, surf, w, h, fmt);
    if (nu_groep >= 0 && g_sd.draden) studio::draden(nu_groep);
    if (g_rondom >= 0) { tekst(F_VET, 640, 600, fm("Van alle kanten opnemen... %d%%", g_rondom * 100 / 14), GOUD, MIDDEN); return; }
    if (g_verberg) return;
    tekst(F_KOP, 40, 28, "Studio", WIT);
    if (!n) { tekst(F_TEKST, 640, 340, "Modellen zoeken...", DOF, MIDDEN); }
    else {
        const auto& m = g_lijst[g_model]; const std::string naam = m.naam.empty() ? fm("Model %d", g_model + 1) : m.naam;
        tekst(F_VET, 40, 66, naam, GOUD);
        tekst(F_KLEIN, 40, 94, fm("%d van %d", g_model + 1, n), DOF);
        tekst(F_KLEIN, 40, 116, fm("%u driehoeken in beeld, %d onderdelen", nu_groep >= 0 ? studio::groepen[nu_groep].driehoeken : m.driehoeken, m.delen), DOF);
    }
    tekst(F_KLEIN, 1240, 34, taal::t("Licht: ") + taal::f(studio::kLicht[g_sd.licht]), DOF, RECHTS); tekst(F_KLEIN, 1240, 56, taal::t("Weergave: ") + taal::f(studio::kWeergave[g_sd.weergave]), DOF, RECHTS);
    tekst(F_KLEIN, 1240, 78, g_los ? "Losse onderdelen" : "Hele modellen", DOF, RECHTS); if (g_stil) tekst(F_KLEIN, 1240, 100, "Spel staat stil", DOF, RECHTS);
    vlak(0, 652, 1280, 68, kl(0x000000, 0.55f));
    hint(36, 660, { { 10, "model" }, { 12, "draaien, zoomen" }, { I_VIERKANT, "licht" }, { I_DRIEHOEK, "weergave" }, { 14, "achtergrond" }, { I_KRUIS, "opslaan" }, { I_ROND, "terug" } });
    tekst(F_KLEIN, 36, 690, "D-pad omhoog: draadmodel.  D-pad omlaag: los of heel.  L2: beweging aan of uit.  R2: beginstand.  Start: menu verbergen", kl(0xCDB9A8, 0.75f));
}
void studioknop(uint32_t k, float dt)
{
    if (g_rondom >= 0) return;
    const int n = std::max(1, (int)g_lijst.size()); auto st = [](int i) { const float v = (g_stick[i] - 128) / 127.0f; return fabsf(v) < 0.18f ? 0.0f : v; };
    if (k & R1) { g_model = (g_model + 1) % n; g_sd.x = g_sd.y = 0; } if (k & L1) { g_model = (g_model + n - 1) % n; g_sd.x = g_sd.y = 0; }
    if (k & VIER) g_sd.licht = (g_sd.licht + 1) % studio::kAantalLicht; if (k & DRIE) g_sd.weergave = (g_sd.weergave + 1) % studio::kAantalWeergave;
    if (k & RE) g_sd.grond = (g_sd.grond + 1) % 4; if (k & LI) g_sd.grond = (g_sd.grond + 3) % 4; if (k & OP) g_sd.draden = !g_sd.draden; if (k & NEER) { g_los = !g_los; g_model = 0; studio_begin(); }
    if (k & L2) g_stil = !g_stil; if (k & R2) { const studio::Stand o = g_sd; g_sd = studio::Stand(); g_sd.licht = o.licht; g_sd.weergave = o.weergave; g_sd.grond = o.grond; } if (k & START) g_verberg = !g_verberg;
    if ((k & KRUIS) && !g_lijst.empty()) { g_stil = true; g_rondoud = g_sd; g_rondom = 0; g_rondwacht = 9; }
    g_sd.yaw += st(2) * dt * 2.8f; g_sd.pitch = std::max(-1.5f, std::min(1.5f, g_sd.pitch + st(3) * dt * 2.0f));
    g_sd.afstand = std::max(0.12f, std::min(5.0f, g_sd.afstand * expf(st(1) * dt * 1.6f))); g_sd.x += st(0) * dt * 1.2f;
}

std::vector<rsx_dbg_texture> g_tx;
void textuurlijst()
{
    static std::vector<rsx_dbg_texture> t(4096); const u32 n = rsx_dbg_texture_list(t.data(), 4096); g_tx.assign(t.begin(), t.begin() + n);
    g_tx.erase(std::remove_if(g_tx.begin(), g_tx.end(), [](const rsx_dbg_texture& a) { return a.cubemap || a.depth > 1 || (!g_texklein && (a.w < 32 || a.h < 32)); }), g_tx.end());
    std::sort(g_tx.begin(), g_tx.end(), [](const rsx_dbg_texture& a, const rsx_dbg_texture& b) { if (a.w * a.h != b.w * b.h) return a.w * a.h > b.w * b.h; if (a.location != b.location) return a.location < b.location; return a.offset < b.offset; });
}
const char* const kKan[] = { "Kleur met doorzichtigheid", "Kleur", "Rood", "Groen", "Blauw", "Alpha" };
std::string vorm(uint32_t f) { switch (f & 0x9F) { case 0x86: return "DXT1"; case 0x87: return "DXT3"; case 0x88: return "DXT5"; case 0x85: return "RGBA"; case 0x81: return taal::f("grijs"); default: return fm("soort %02X", f & 0x9F); } }
void ruit(float x, float y, float w, float h, float m) { for (float j = 0; j < h; j += m) for (float i = 0; i < w; i += m) vlak(x + i, y + j, std::min(m, w - i), std::min(m, h - j), ((int)(i / m) + (int)(j / m)) & 1 ? kl(0x3A3A40) : kl(0x26262B)); }
void textuurscherm()
{
    textuurlijst(); const int n = (int)g_tx.size(), K = 8, R = 4; vlak(0, 0, 1280, 720, kl(0x0D0A0D, 0.97f));
    if (g_tex >= n) g_tex = std::max(0, n - 1); if (g_tex < 0) g_tex = 0;
    if (!n) { tekst(F_TEKST, 640, 340, "Geen texturen geladen", DOF, MIDDEN); return; }
    const rsx_dbg_texture& t = g_tx[g_tex];
    if (g_texgroot) {
        const float mw = 1220, mh = 570, z = std::min(mw / t.w, mh / t.h) * g_zoom, w = t.w * z, h = t.h * z, x = 640 - w / 2 + g_texx, y = 330 - h / 2 + g_texy;
        klem(0, 0, 1280, 640); if (g_kan == K_ALLES) ruit(std::max(0.0f, x), std::max(0.0f, y), std::min(1280.0f, x + w) - std::max(0.0f, x), std::min(640.0f, y + h) - std::max(0.0f, y), 20);
        plaatje(t.handle, x, y, w, h, g_kan, kl(0xFFFFFF), z > 3); klem(0, 0, 0, 0);
        if (!g_verberg) { vlak(0, 640, 1280, 80, kl(0x000000, 0.7f)); tekst(F_VET, 36, 648, fm("%u x %u  %s", t.w, t.h, vorm(t.format).c_str()), GOUD); tekst(F_KLEIN, 330, 651, fm("%d van %d, %s", g_tex + 1, n, taal::f(kKan[g_kan])), DOF);
            hint(36, 682, { { 10, "vorige, volgende" }, { 12, "zoomen, schuiven" }, { I_VIERKANT, "kanaal" }, { I_KRUIS, "opslaan als PNG" }, { I_ROND, "terug" } }); }
        return;
    }
    tekst(F_KOP, 40, 26, "Texture viewer", WIT); tekst(F_KLEIN, 1240, 36, fm("%d texturen, %s", n, taal::f(kKan[g_kan])), DOF, RECHTS);
    const int rij = g_tex / K; if (rij < g_texrol) g_texrol = rij; if (rij >= g_texrol + R) g_texrol = rij - R + 1;
    for (int i = g_texrol * K; i < n && i < (g_texrol + R) * K; i++) {
        const float x = 40 + (i % K) * 150, y = 78 + (i / K - g_texrol) * 138; const rsx_dbg_texture& u = g_tx[i]; const float z = std::min(138.0f / u.w, 124.0f / u.h), w = u.w * z, h = u.h * z;
        if (i == g_tex) rond(x - 5, y - 5, 148, 134, 8, ROOD); vlak(x, y, 138, 124, kl(0x1A161B)); plaatje(u.handle, x + (138 - w) / 2, y + (124 - h) / 2, w, h, g_kan, kl(0xFFFFFF));
    }
    vlak(0, 640, 1280, 80, kl(0x000000, 0.7f)); tekst(F_VET, 36, 648, fm("%u x %u  %s", t.w, t.h, vorm(t.format).c_str()), GOUD); tekst(F_KLEIN, 330, 651, fm("%d van %d", g_tex + 1, n), DOF);
    hint(36, 682, { { I_KRUIS, "groot bekijken" }, { I_VIERKANT, "kanaal" }, { I_DRIEHOEK, g_texklein ? "kleine verbergen" : "ook hele kleine" }, { 10, "bladzijde" }, { I_ROND, "terug" } });
}
void textuurknop(uint32_t k, float dt)
{
    const int n = std::max(1, (int)g_tx.size()); auto st = [](int i) { const float v = (g_stick[i] - 128) / 127.0f; return fabsf(v) < 0.18f ? 0.0f : v; };
    if (k & VIER) g_kan = (Kanaal)((g_kan + 1) % 6);
    if (g_texgroot) {
        if (k & (R1 | RE)) { g_tex = (g_tex + 1) % n; g_zoom = 1; g_texx = g_texy = 0; } if (k & (L1 | LI)) { g_tex = (g_tex + n - 1) % n; g_zoom = 1; g_texx = g_texy = 0; }
        if (k & START) g_verberg = !g_verberg;
        g_zoom = std::max(0.2f, std::min(40.0f, g_zoom * expf(-st(1) * dt * 2))); g_texx -= st(2) * dt * 700; g_texy -= st(3) * dt * 700;
        if ((k & KRUIS) && g_tex < (int)g_tx.size()) {
            const rsx_dbg_texture& t = g_tx[g_tex]; std::vector<uint8_t> px((size_t)t.w * t.h * 4); std::error_code e; std::filesystem::create_directories("texturen", e);
            uint64_t sl = 0; const bool eigen = !t.cubemap && t.depth <= 1 && texpak::sleutel(t.format, t.w, t.h, rsx_dbg_texture_bytes(&t), sl);
            const std::string p = eigen ? fm("texturen/%ux%u_%016llX.png", t.w, t.h, (unsigned long long)sl) : fm("texturen/%ux%u_%08X.png", t.w, t.h, t.offset); const bool ok = rsx_dbg_texture_rgba(&t, px.data()) && studio::schrijf_png(p, (int)t.w, (int)t.h, px.data()); meld(ok ? taal::t("Opgeslagen als ") + p : "Deze soort kan ik niet opslaan", !ok);
        }
        return;
    }
    if (k & RE) g_tex++; if (k & LI) g_tex--; if (k & NEER) g_tex += 8; if (k & OP) g_tex -= 8; if (k & R1) g_tex += 32; if (k & L1) g_tex -= 32;
    if (g_tex < 0) g_tex = (k & (OP | L1)) ? 0 : n - 1; if (g_tex >= n) g_tex = (k & (NEER | R1)) ? n - 1 : 0;
    if (k & DRIE) g_texklein = !g_texklein; if (k & KRUIS) { g_texgroot = true; g_zoom = 1; g_texx = g_texy = 0; }
}
void lagenscherm(const rsx_draw_backend* be)
{
    static const char* const N[] = { "Kleur zonder licht", "Reli\xC3\xAB" "f (normals)", "Beweging en glans", "Basislicht" }; static const int V[] = { 3, 1, 2, 0 }; static const Kanaal C[] = { K_RGB, K_RGB, K_RGB, K_RGB };
    const uint32_t s = studio::laag[V[g_laagnr]].handle; vlak(0, 0, 1280, 720, kl(0x000000));
    if (s) { const uint32_t t = be->surface_view ? be->surface_view(be->user, s, 0xAAE4, 0xA5) : s; plaatje(t ? t : s, 0, 0, 1280, 720, C[g_laagnr], kl(0xFFFFFF)); }
    if (g_verberg) return;
    vlak(0, 664, 1280, 56, kl(0x000000, 0.6f)); tekst(F_VET, 36, 676, N[g_laagnr], GOUD); hint(420, 678, { { 14, "andere laag" }, { I_DRIEHOEK, "tekst verbergen" }, { I_ROND, "terug" } });
}

/* ------------------------------------------------------------------ een beeld */
double g_vorigetijd; float g_fps; std::string g_infotekst;
uint32_t herhaal(uint32_t neu, double t)
{
    static uint32_t vast; static double wanneer; static int beelden; const uint32_t k = g_knop & (OP | NEER | LI | RE | L1 | R1);
    if (k != vast) { vast = k; wanneer = t + 0.38; beelden = 0; return neu; }
    if (k && ++beelden > 6 && t >= wanneer) { wanneer = t + 0.055; return neu | k; }
    return neu;
}
void info()
{
    static double volgend; const double t = nu(); if (t > volgend) { volgend = t + 0.5; lua("local x,y,z=get_pos(get_pc()) return string.format(\"%s  %.1f  %.1f  %.1f\",get_currentlayername(),x,y,z)", "", 1); }
    rond(938, 12, 330, 62, 8, kl(0x000000, 0.6f)); tekst(F_KLEIN, 950, 18, fm("%.0f beelden per seconde, %u tekeningen", g_fps, studio::tekeningen), WIT); tekst(F_KLEIN, 950, 42, antwoord(1), DOF);
}
void toon_pauzeknop()
{
    static float z; const Pauze p = pauze(); z = p.open ? std::min(1.0f, z + 0.06f) : 0.0f; if (!p.open || z < 0.35f) return;
    const bool k = g_pzkies; const float a = (z - 0.35f) / 0.65f; float y0, stap; pauzeplek(p.n, y0, stap);
    const float y = y0 + stap * p.n;
    if (k) tekst(F_TITEL, 640, y - 37, "Debug Mode", kl(0xFFFFFF, a), MIDDEN, 1.12f); else tekst(F_TITEL, 640, y - 31, "Debug Mode", kl(0xC93A48, 0.85f * a), MIDDEN, 0.96f);
}
void nu_tonen(const rsx_draw_backend* be, u32 surf, u32 w, u32 h, u32 fmt)
{
    const double t = nu(); const float dt = (float)std::min(0.1, t - g_vorigetijd); g_vorigetijd = t; if (dt > 0) g_fps = g_fps * 0.95f + 0.05f / dt;
    Mat P, V; if (beeldcam(P, V)) { studio::camera(P, V); licht::lens(1 / P.m[0][0], 1 / P.m[1][1]); } licht::level = g_script != 0;
#ifdef _WIN32
    { static bool vorig; const bool f = GetAsyncKeyState(VK_F10) & 0x8000; DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); if (f && !vorig && pid == GetCurrentProcessId()) { if (g_open) sluit_menu(); else open_menu(false); } vorig = f; }
#else
    if (FILE* f = fopen("/tmp/licht/stil", "r")) { int q; if (fscanf(f, "%d", &q) == 1) g_stil = q != 0; fclose(f); remove("/tmp/licht/stil"); }
    if (FILE* f = fopen("/tmp/licht/stand", "r")) { int q; if (fscanf(f, "%d", &q) == 1) licht::stand = q; fclose(f); remove("/tmp/licht/stand"); }
    if (FILE* f = fopen("/tmp/dk", "r")) { unsigned m = 0; if (fscanf(f, "%x", &m) == 1) g_nieuw |= m; fclose(f); remove("/tmp/dk"); }
    if (FILE* f = fopen("/tmp/f10", "r")) { fclose(f); remove("/tmp/f10"); if (g_open) sluit_menu(); else open_menu(false); }
#endif
    if (!begin(be, surf, w, h, fmt)) { studio::beeld_klaar(); return; }
    if (g_open) {
        uint32_t k = herhaal(g_nieuw.exchange(0), t); Blz b = g_st.back().b;
        if (invoer::vangt()) { if (invoer::vangt_knop() && (k & (ROND | START))) invoer::vang_stop(); k = 0; invoer::klik(); }
        else if (b != B_STUDIO && b != B_TEXTUUR && b != B_LAGEN && !g_verberg) {      /* de muis: regel onder de aanwijzer */
            float x, y; bool bw = false; static double rolt; const bool er = invoer::menu_muis(x, y, bw, 1), kl_ = invoer::klik(); const int n = (int)g_r.size(), zicht = std::min(13, std::max(1, n)); Stapel& s = g_st.back();
            const int rij = er && x > 50 && x < 545 && y >= 142 && y < 142 + zicht * 34 ? (int)((y - 142) / 34) : -1;
            if (rij >= 0 && s.rol + rij < n && g_rblz == (int)b) {
                const int i = s.rol + rij; const bool mag = g_r[i].s != Regel::KOP && g_r[i].s != Regel::TEKST;
                if ((bw || kl_) && mag) s.keuze = i; if (kl_ && mag) k |= KRUIS;
                if (t > rolt && n > zicht && (rij == 0 || rij == zicht - 1)) { rolt = t + 0.16; if (rij == 0 && s.rol > 0) { s.rol--; s.keuze = std::min(s.keuze, s.rol + zicht - 1); } if (rij && s.rol + zicht < n) { s.rol++; s.keuze = std::max(s.keuze, s.rol); } }
            }
        } else if (invoer::klik()) k |= KRUIS;
        if (g_sluitzo) { g_sluitzo = false; sluit_menu(); }
        if (g_uitpauze && !pauze().open && g_sluitpauze <= 0 && --g_stilbeeld <= 0 && t > g_stilna) { g_uitpauze = false; if (g_stilbij) g_stil = true; }
        if (g_cam.aan && b != B_STUDIO && b != B_TEXTUUR && b != B_LAGEN) {
            auto st = [](int i) { const float v = (g_stick[i] - 128) / 127.0f; return fabsf(v) < 0.18f ? 0.0f : v; }; const float s = g_cam.snel * 6 * dt;
            g_cam.yaw -= st(0) * dt * 1.6f; g_cam.pitch = std::max(-1.5f, std::min(1.5f, g_cam.pitch - st(1) * dt * 1.2f));
            const float cy = cosf(g_cam.yaw), sy = sinf(g_cam.yaw); g_cam.p[0] += (cy * st(2) + sy * st(3)) * s; g_cam.p[2] += (-sy * st(2) + cy * st(3)) * s;
            if (g_knop & R2) g_cam.p[1] += s; if (g_knop & L2) g_cam.p[1] -= s;
        }
        if (b == B_STUDIO) { if (k & ROND) { g_st.pop_back(); studio_eind(); } else studioknop(k, dt); }
        else if (b == B_TEXTUUR) { if (k & ROND) { if (g_texgroot) g_texgroot = false; else g_st.pop_back(); } else textuurknop(k, dt); }
        else if (b == B_LAGEN) { if (k & ROND) g_st.pop_back(); if (k & RE) g_laagnr = (g_laagnr + 1) % 4; if (k & LI) g_laagnr = (g_laagnr + 3) % 4; if (k & DRIE) g_verberg = !g_verberg; }
        else {
            bouw(); Stapel& s = g_st.back(); const int n = (int)g_r.size(); auto kan = [&](int i) { return g_r[i].s != Regel::KOP && g_r[i].s != Regel::TEKST; };
            if (n) { if (s.keuze >= n) s.keuze = n - 1; for (int q = 0; q < n && !kan(s.keuze); q++) s.keuze = (s.keuze + 1) % n;
                if (k & NEER) { int q = 0; do s.keuze = (s.keuze + 1) % n; while (!kan(s.keuze) && ++q < n); } if (k & OP) { int q = 0; do s.keuze = (s.keuze + n - 1) % n; while (!kan(s.keuze) && ++q < n); } }
            if (g_verberg) { if (k & (DRIE | ROND | START)) g_verberg = false; }
            else if (k & ROND) { if (g_st.size() > 1) g_st.pop_back(); else sluit_menu(); }
            else if (k & START) sluit_menu();
            else if (k & DRIE) g_verberg = true;
            else if (n) { Regel r = g_r[s.keuze];
                if (r.stel && (k & (RE | LI | R1 | L1))) r.stel(k & RE ? 1 : k & LI ? -1 : k & R1 ? 10 : -10);
                else if ((k & KRUIS) && r.doe) r.doe();
                else if ((k & (RE | LI)) && r.s == Regel::SCHAKEL && r.doe) r.doe(); }
        }
    }
    const Blz b = g_open ? g_st.back().b : B_AANTAL; studio::vang = g_open && b == B_STUDIO; studio::lagen = b == B_LAGEN; if (b != B_STUDIO && b != B_TEXTUUR && b != B_LAGEN && !g_open) g_verberg = false;
    if (b == B_STUDIO) { static std::string laatst; const std::string a = antwoord(0); if (a != laatst) { laatst = a; studio::namen.clear(); const char* p = a.c_str(); while (*p) { char nm[128]; studio::Naam q; if (sscanf(p, "%127s %f %f %f", nm, &q.p[0], &q.p[1], &q.p[2]) == 4) { q.naam = nm; studio::namen.push_back(q); } p = strchr(p, '\n'); if (!p) break; p++; } }
        studioscherm(be, surf, w, h, fmt); }
    else if (b == B_TEXTUUR) textuurscherm();
    else if (b == B_LAGEN) lagenscherm(be);
    else if (g_open && !g_verberg) {
        if (g_st.back().b == B_LEVELS) { static double v; if (t > v) { v = t + 0.6; lua("return get_currentlayername()", "", 1); } }
        bouw(); const float a = (float)std::min(1.0, (t - g_opent) * 5), x = 40 - (1 - a) * 60; const int zicht = std::min(13, std::max(1, (int)g_r.size())); const float h2 = 88 + zicht * 34 + 78;
        paneel(x, 60, 520, h2); lijst(x + 14, 60 + 82, 486, zicht); const Stapel& s = g_st.back();
        if (s.keuze < (int)g_r.size()) tekst(F_KLEIN, x + 26, 60 + 90 + zicht * 34, g_r[s.keuze].uitleg, DOF);
        hint(x + 24, 60 + h2 - 38, { { I_KRUIS, "kiezen" }, { I_ROND, "terug" }, { I_DRIEHOEK, "verbergen" }, { 13, "sluiten" } });
    }
    if (!g_open) toon_pauzeknop();
    if (g_open && invoer::vangt()) {
        vlak(0, 0, 1280, 720, kl(0x000000, 0.55f)); rond(380, 290, 520, 130, 16, kl(0xE8C67A, 0.6f)); rond(383, 293, 514, 124, 14, kl(0x14060A, 0.98f));
        tekst(F_VET, 640, 312, invoer::vang_tekst(), GOUD, MIDDEN); tekst(F_TEKST, 640, 346, invoer::vangt_knop() ? "Druk op een knop van je controller" : "Druk op een toets, muisknop of draai aan het wiel", WIT, MIDDEN);
        tekst(F_KLEIN, 640, 382, "Escape: laten zoals het was", DOF, MIDDEN);
    }
    if (!g_open && g_script && !pauze().open) { float x, y; const float a = invoer::wijzer(x, y); if (a > 0) { rond(x - 9, y - 9, 18, 18, 9, kl(0x000000, 0.35f * a)); rond(x - 7, y - 7, 14, 14, 7, kl(0xFFE08A, 0.9f * a)); rond(x - 3, y - 3, 6, 6, 3, kl(0xB4161F, a)); } }
    if (g_info) info();
    { std::lock_guard<std::mutex> l(g_mx); if (t < g_melding_tot) { const float b2 = breed(F_TEKST, g_melding) + 44, a = (float)std::min(1.0, (g_melding_tot - t) * 3); rond(640 - b2 / 2, 598, b2, 40, 12, g_melding_fout ? kl(0x8A1218, 0.95f * a) : kl(0x1E5A34, 0.95f * a)); tekst(F_TEKST, 640, 605, g_melding, kl(0xFFFFFF, a), MIDDEN); } }
    eind(); studio::beeld_klaar();
}
int haak_teken(const rsx_dbg_draw* d)
{
    licht::teken(d);
#ifndef _WIN32
    static FILE* f; static uint32_t b; if (!f && !(d->frame & 3)) { if (FILE* q = fopen("/tmp/cam.req", "r")) { fclose(q); remove("/tmp/cam.req"); f = fopen("/tmp/cam.txt", "w"); b = d->frame + 1; Mat P, V; if (beeldcam(P, V)) { fprintf(f, "P"); for (auto& r : P.m) for (float x : r) fprintf(f, " %.7g", x); fprintf(f, "\nV"); for (auto& r : V.m) for (float x : r) fprintf(f, " %.7g", x); fprintf(f, "\n"); } } }
    if (f && d->frame == b && d->n_targets == 4) { const float* c = (const float*)d->vs_constants + 1024; fprintf(f, "M %u", d->n_verts); for (int i = 0; i < 16; i++) fprintf(f, " %.7g", c[i]); fprintf(f, "\n"); }
    if (f && d->frame > b) { fclose(f); f = nullptr; }
    { static FILE* g; static uint32_t gb; if (!g) if (FILE* q = fopen("/tmp/tr.req", "r")) { fclose(q); remove("/tmp/tr.req"); g = fopen("/tmp/tr.txt", "w"); gb = d->frame + 1; }
      if (g && d->frame == gb) { fprintf(g, "n%d t%ux%u/%.0fx%.0f", d->n_targets, d->target_w, d->target_h, d->vw, d->vh); for (uint32_t i = 0; i < d->n_targets; i++) fprintf(g, " %u:%x", d->target_handle[i], d->target_fmt[i]); fprintf(g, " z%u dt%u dw%u bl%u fp%016llx nd%u tex", d->has_depth, d->rs->depth_test, d->rs->depth_write, d->rs->blend_enable, (unsigned long long)d->fp_hash, d->n_draw); for (int i = 0; i < 16; i++) if (d->tex_mask >> i & 1) fprintf(g, " %d=%u", i, d->textures[i]); fprintf(g, "\n"); }
      if (g && d->frame == gb && d->n_targets == 1 && d->ps_src) { static std::set<uint64_t> al; if (al.insert(d->fp_hash).second) { char nm[80]; snprintf(nm, sizeof nm, "/tmp/sh/%016llx.txt", (unsigned long long)d->fp_hash); if (FILE* q = fopen(nm, "w")) { const float* k = (const float*)d->ps_constants; for (uint32_t i = 0; i < d->ps_bytes / 16 && i < 80; i++) if (k[4*i] || k[4*i+1] || k[4*i+2] || k[4*i+3]) fprintf(q, "c%u %g %g %g %g\n", i, k[4*i], k[4*i+1], k[4*i+2], k[4*i+3]); fprintf(q, "%s\n", d->ps_src); fclose(q); } } }
      if (g && d->frame > gb) { fclose(g); g = nullptr; } }
#endif
    return studio::teken(d);
}

void reservekopie()
{
    if (g_reservekopie) return; g_reservekopie = true;
    /* Een keer per sessie, voor de eerste cheat: de opslag apart zetten. */
    const char* basis = getenv("PS3_SAVEDATA_ROOT"); if (!basis) return; std::error_code e; namespace fs = std::filesystem;
    const fs::path van = fs::path(basis), map = fs::path(std::string(basis) + "-voor-debug"); if (!fs::exists(van, e)) return;
    char dag[32]; const time_t nut = time(nullptr); strftime(dag, sizeof dag, "%Y-%m-%d_%H.%M.%S", localtime(&nut));
    fs::create_directories(map, e); std::vector<fs::path> oud; for (fs::directory_iterator it(map, e), einde; !e && it != einde; it.increment(e)) if (it->is_directory()) oud.push_back(it->path());
    std::sort(oud.begin(), oud.end()); for (size_t i = 0; i + 10 <= oud.size(); i++) { std::error_code w; fs::remove_all(oud[i], w); }   /* de laatste tien bewaren */
    e.clear(); fs::copy(van, map / dag, fs::copy_options::recursive | fs::copy_options::overwrite_existing, e);
    fprintf(stderr, "[debug] kopie van de opslag: %s\n", e ? e.message().c_str() : "gelukt");
}
void open_menu(bool uit_pauze)
{
    if (g_open) return; invoer::menu_begin(1); invoer::klik(); reservekopie(); bewaar_begin(); g_nieuw = 0; g_knop = 0; g_opent = nu(); g_verberg = false;
    const bool pz = uit_pauze || pauze().open; g_uitpauze = pz; g_stilbeeld = 45; g_stilna = nu() + (pz ? 2.5 : 0); if (pz) g_sluitpauze = 40; else if (g_stilbij) g_stil = true;
    g_open = true; fprintf(stderr, "[debug] menu open%s\n", pz ? " vanuit pauze" : "");
}
void sluit_menu() { beeld::bewaar(); invoer::bewaar(); g_open = false; g_stil = false; g_uitpauze = false; g_slik = 0xFFFF; if (g_st.back().b == B_STUDIO) g_st.pop_back(); studio_eind(); }

void tonen(const rsx_draw_backend* be, u32 surf, u32 w, u32 h, u32 fmt) {
    nu_tonen(be, surf, w, h, fmt); beeld::voor_tonen(be, surf, w, h, fmt);
    /* Meekijken bij elke tekening kost rekentijd: alleen als er iets mee gebeurt. */
    bool nodig = licht::stand || g_open || g_info || g_cam.aan || studio::vang || studio::lagen || studio::weg_schaduw || studio::weg_licht || studio::weg_nabewerking || studio::weg_decor;
#ifndef _WIN32
    nodig = true;
#endif
    g_rsx_dbg_draw = nodig ? haak_teken : nullptr;
}
struct Start { Start() {
#ifndef _WIN32
    if (getenv("BRON")) g_rsx_dbg_keep_src = 1;
#endif
 g_fs_open_hook = bestand_open;  g_pad_filter = pad_filter; g_rsx_dbg_present = tonen; g_rsx_dbg_draw = haak_teken; for (auto& s : g_stick) s = 128; } } g_start;

void lua_bestand(ppu_context* c)
{
#ifndef _WIN32   /* alleen om hier te testen */
    if (FILE* f = fopen("/tmp/lua.in", "r")) {
        std::string s; char b[4096]; size_t k; while ((k = fread(b, 1, sizeof b, f)) > 0) s.append(b, k); fclose(f); remove("/tmp/lua.in");
        bool g; const std::string r = lua_doe(c, s, g);
        if ((f = fopen("/tmp/lua.uit~", "w"))) { fprintf(f, "%s%s\n", g ? "ok " : "FOUT ", r.c_str()); fclose(f); rename("/tmp/lua.uit~", "/tmp/lua.uit"); }
    }
#else
    (void)c;
#endif
}
std::atomic<uint32_t> g_sprite{ 0 };             /* het vliegende vriendje; plek op +0x11C */
void bijhouden(ppu_context*)
{
    static uint32_t n, laag; n++;
    if (g_laag != laag) { laag = g_laag; g_sprite = 0; n = 0; }
    if (n % 30 == 5) taak([](ppu_context* c) { bool g; const std::string r = lua_doe(c, "local n=\"\" local function f(c) if get_name(c)==\"pl_sprite\" then n=tostring(c) end end each_ch(f) return n", g); const size_t i = r.rfind(':'); g_sprite = g && i != std::string::npos ? (uint32_t)strtoul(r.c_str() + i + 1, nullptr, 16) : 0; });
    if (g_vliegen) {
        /* De plek blijft staan waar je loslaat, tot je weer duwt of het uitzet. */
        static float px, py; static bool vast; if (pauze().open) vast = false;
        const int x = g_vx, y = g_vy; const bool duw = x * x + y * y > 900;
        if (duw || vast) {
            const float sx = duw ? x * 0.0022f : 0, sy = duw ? y * 0.0022f : 0;
            taak([sx, sy](ppu_context* c) { bool g; const std::string r = lua_doe(c, "local x,y,z=get_pos(get_pc()) return x..\" \"..y", g); if (!g) { vast = false; return; } float a, b; if (sscanf(r.c_str(), "%f %f", &a, &b) != 2) return;
                if (!vast || fabsf(a - px) > 3) { px = a; py = b; vast = true; } px += sx; py += sy; lua_doe(c, fm("local x,y,z=get_pos(get_pc()) set_pos(get_pc(),%f,%f,z) return 1", px, py), g); });
        }
    }
    if (g_onsterf || g_vastehoofden) {
        if (n % 20 == 1) taak([](ppu_context* c) { bool g; const std::string r = lua_doe(c, "return tostring(get_pc())", g); const size_t i = r.rfind(':'); g_speler = g && i != std::string::npos ? (uint32_t)strtoul(r.c_str() + i + 1, nullptr, 16) : 0; });
        if (g_vastehoofden && n % 40 == 5) lua("if get_head_count()<3 then add_head(1) end return 1");
    } else g_speler = 0;
}
}

/* ------------------------------------------------------------------ voor de muis (invoer.cpp) */
namespace invoer {
Stand stand() { return { g_script != 0, g_open || pauze().open }; }
bool vriendje(float& x, float& y, float& eenheid)
{
    const uint32_t s = g_sprite; if (!g_script || !ptr_ok(s) || rd32(s) != 0x0061C8B8) return false;
    Mat P, V; if (!beeldcam(P, V)) return false; const float p[3] = { rdf(s + 0x11C), rdf(s + 0x120), rdf(s + 0x124) }; const Mat M = studio::maal(P, V);
    auto pr = [&](float a, float b, float c, float& sx, float& sy) { float u[4]; for (int i = 0; i < 4; i++) u[i] = M.m[i][0] * a + M.m[i][1] * b + M.m[i][2] * c + M.m[i][3]; if (u[3] < 0.01f) return false; sx = (u[0] / u[3] * 0.5f + 0.5f) * 1280; sy = (0.5f - u[1] / u[3] * 0.5f) * 720; return true; };
    float x2, y2; if (!pr(p[0], p[1], p[2], x, y) || !pr(p[0] + 1, p[1], p[2], x2, y2)) return false; eenheid = fabsf(x2 - x); return eenheid > 4;
}
}

/* ------------------------------------------------------------------ haken in het spel */
void func_004742D0(ppu_context* c) { func_004742D0_lifted(c); }
void func_00024030(ppu_context* c) { func_00024030_lifted(c); }
void func_005BBA24(ppu_context* c) { g_pauze = (uint32_t)c->gpr[3]; func_005BBA24_lifted(c); }

void func_003821BC(ppu_context* c)
{
    g_script = (uint32_t)c->gpr[3]; g_laag = (uint32_t)c->gpr[4]; g_scripttik = (uint32_t)g_tik;
    func_003821BC_lifted(c);
    bijhouden(c); doe_taken(c); lua_bestand(c);
}

void func_00097B30(ppu_context* c)
{
    static int rest;
    if (g_stil) {
        if (g_stappen > 0) g_stappen--;
        else { if (lua_kan()) { doe_taken(c); lua_bestand(c); } return; }
    } else if (g_traag > 1) { if (++rest < g_traag) return; rest = 0; }
    const int keer = g_stil ? 1 : (int)g_snel; const ppu_context begin = *c;
    for (int i = 0; i < keer; i++) {
        if (i) *c = begin;
        g_tik++; func_00097B30_lifted(c); pauze_kies(c);
        const uint32_t s = g_speler; if (g_onsterf && ptr_ok(s) && rdf(s + 0xBC0) < 1.0f) wrf(s + 0xBC0, 1.0f);
    }
    if (g_tik - g_scripttik > 3 && !pauze().open) { g_script = 0; g_laag = 0; }     /* geen level meer */
    /* De logo's bij de start (290 stappen) en het gordijn dat dichtgaat terwijl een level laadt lopen drie keer
     * zo snel, als de pc dat aankan. LADEN=gewoon zet dat uit. */
    { static const char* e = getenv("LADEN"); static const bool uit = e && !strcmp(e, "gewoon"); static uint32_t van, gezien;
      const uint32_t o = g_level_open; if (o != gezien) { gezien = o; if (g_tik - van > 100) van = g_tik; }
      const bool snel = !uit && !g_open && (g_tik < 290 || (gezien && g_tik - van < 110 && !g_script)); g_klok_turbo = snel ? 3.0f : 1.0f; }
#ifndef _WIN32
    { static bool eens; if (!eens) { eens = true; if (getenv("INVOER")) invoer::start(); } }
    { static const bool pr = getenv("PUPPETEER_PROEF") != nullptr; static int n; if (pr && !(n++ % 10)) fprintf(stderr, "[proef] tik %u tekeningen %u script %08X laag %08X\n", (unsigned)g_tik, studio::tekeningen, (unsigned)g_script, (unsigned)g_laag); }
#endif
}

void func_00043E20(ppu_context* c)
{
    const uint32_t cam = (uint32_t)c->gpr[4];
    if (cam) camera_voor(cam);
    func_00043E20_lifted(c);
}
