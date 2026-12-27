/* Toetsenbord, muis en controllerknoppen.
 *
 * cellPad vraagt bij elke uitlezing wat het toetsenbord en de muis doen (hier_input) en laat de knoppen van
 * een echte controller vertalen (hier_knoppen). De muis stuurt het vliegende vriendje: de rechterstick wordt
 * zo ver geduwd als het nog van de aanwijzer af is, dus alles wat het spel met die stick doet blijft kloppen. */
#include "invoer.h"
#include "beeld.h"
#include "taal.h"
#include "pad_echo.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>
#include "ps3emu/ps3types.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <SDL2/SDL.h>
#endif
extern "C" {
#include "../../ce/libs/input/cellPad.h"
#include "../../ce/libs/video/rsx_host_mouse.h"
extern u16 (*g_pad_host_remap)(u16 knoppen, u8* l2, u8* r2);
}
namespace invoer {
volatile int muis_aan = 1, muis_snel = 5, indeling = 0;
namespace {
enum : uint16_t { SELECT = 1, L3 = 2, R3 = 4, START = 8, OP = 0x10, RE = 0x20, NEER = 0x40, LI = 0x80, L2 = 0x100, R2 = 0x200, L1 = 0x400, R1 = 0x800, DRIE = 0x1000, ROND = 0x2000, KRUIS = 0x4000, VIER = 0x8000 };
/* muis: 1 links, 2 rechts, 4 midden (zoals Windows), 5 en 6 duimknoppen, 0x0A wiel op, 0x0B wiel neer */
enum { M_L = 1, M_R = 2, M_M = 4, W_OP = 0x0A, W_NEER = 0x0B, T_BACK = 0x08, T_TAB = 0x09, T_ENTER = 0x0D, T_SHIFT = 0xA0, T_CTRL = 0xA2, T_ESC = 0x1B, T_SP = 0x20, T_LI = 0x25, T_OP = 0x26, T_RE = 0x27, T_NEER = 0x28 };
/* Fysieke plekken: op een AZERTY-toetsenbord wordt dat vanzelf ZQSD (zie plek()). */
enum { P_W = 0x1011, P_A = 0x101E, P_S = 0x101F, P_D = 0x1020, P_Q = 0x1010, P_E = 0x1012, P_R = 0x1013, P_F = 0x1021, P_1 = 0x1002, P_2 = 0x1003, P_3 = 0x1004, P_4 = 0x1005 };
struct Actie { const char* ini; const char* naam; uint16_t knop; int stick; int std[2]; int oud[2]; };   /* stick: 1-4 lopen l r o n, 5-8 vriendje */
const Actie A[ACTIES] = {
    { "LOPEN_LINKS", "Lopen naar links", 0, 1, { P_A, T_LI }, { T_LI, 0 } },
    { "LOPEN_RECHTS", "Lopen naar rechts", 0, 2, { P_D, T_RE }, { T_RE, 0 } },
    { "OMHOOG", "Omhoog", 0, 3, { P_W, T_OP }, { T_OP, 0 } },
    { "BUKKEN", "Bukken", 0, 4, { P_S, T_NEER }, { T_NEER, 0 } },
    { "SPRINGEN", "Springen (kruisje)", KRUIS, 0, { T_SP, 0 }, { T_SP, 'Z' } },
    { "KNIPPEN", "Knippen (vierkantje)", VIER, 0, { M_L, 0 }, { 'A', 0 } },
    { "ONDERZOEKEN", "Onderzoeken (R2)", R2, 0, { M_R, P_E }, { '2', 0 } },
    { "ROLLEN", "Rollen (L2)", L2, 0, { T_SHIFT, 0 }, { '1', 0 } },
    { "DRIEHOEKJE", "Driehoekje", DRIE, 0, { P_R, 0 }, { 'S', 0 } },
    { "RONDJE", "Rondje", ROND, 0, { P_F, 0 }, { 'X', 0 } },
    { "L1", "L1", L1, 0, { P_Q, 0 }, { 'Q', 0 } },
    { "R1", "R1", R1, 0, { T_CTRL, 0 }, { 'W', 0 } },
    { "HOOFD_VORIG", "Vorig hoofd", LI, 0, { W_OP, P_1 }, { P_3, 0 } },
    { "HOOFD_VOLGEND", "Volgend hoofd", RE, 0, { W_NEER, P_2 }, { P_4, 0 } },
    { "HOOFD_KRACHT", "Kracht van het hoofd", NEER, 0, { M_M, P_3 }, { 'V', 0 } },
    { "VRIENDJE_LINKS", "Vriendje naar links", 0, 5, { 'J', 0 }, { 'J', 0 } },
    { "VRIENDJE_RECHTS", "Vriendje naar rechts", 0, 6, { 'L', 0 }, { 'L', 0 } },
    { "VRIENDJE_OMHOOG", "Vriendje omhoog", 0, 7, { 'I', 0 }, { 'I', 0 } },
    { "VRIENDJE_OMLAAG", "Vriendje omlaag", 0, 8, { 'K', 0 }, { 'K', 0 } },
    { "START", "Pauze, filmpje overslaan (Start)", START, 0, { T_ENTER, 0 }, { T_ENTER, 0 } },
    { "SELECT", "Select", SELECT, 0, { T_TAB, 0 }, { T_TAB, 0 } },
};
const struct { const char* ini; const char* naam; uint16_t bit; const char* kort; } K[KNOPPEN] = {
    { "KRUISJE", "Springen (kruisje)", KRUIS, "Kruisje / A" }, { "VIERKANT", "Knippen (vierkantje)", VIER, "Vierkantje / X" },
    { "DRIEHOEK", "Driehoekje", DRIE, "Driehoekje / Y" }, { "RONDJE", "Rondje", ROND, "Rondje / B" },
    { "R2", "Onderzoeken (R2)", R2, "R2 / RT" }, { "L2", "Rollen (L2)", L2, "L2 / LT" }, { "R1", "R1", R1, "R1 / RB" }, { "L1", "L1", L1, "L1 / LB" },
    { "START", "Pauze (Start)", START, "Start" }, { "SELECT", "Select", SELECT, "Select" }, { "R3", "Rechterstick indrukken", R3, "R3" }, { "L3", "Linkerstick indrukken", L3, "L3" } };

int g_toets[ACTIES][2]; int g_fys[KNOPPEN];          /* g_fys[k]: welke echte knop (index in K) actie k doet */
std::atomic<bool> g_gewijzigd{ false }; std::recursive_mutex g_mx;
std::atomic<int> g_vang{ -1 }, g_vangk{ -1 }; std::atomic<bool> g_los{ false };     /* g_los: eerst alles loslaten */
std::atomic<uint32_t> g_rauw{ 0 }; std::atomic<bool> g_klik{ false };
float g_mx_x = 640, g_mx_y = 360; double g_bewoog = -100; std::mutex g_wmx;
double nu() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

#ifdef _WIN32
int plek(int p) { if (p < 0x1000) return p; const UINT v = MapVirtualKeyA(p & 0xFF, MAPVK_VSC_TO_VK); return v ? (int)v : 0; }
bool toets(int vk) { return vk && vk != W_OP && vk != W_NEER && (GetAsyncKeyState(vk) & 0x8000); }
bool muis_in_venster()
{
    POINT p; HWND h = GetForegroundWindow(); RECT r; if (!GetCursorPos(&p) || !h || !GetClientRect(h, &r) || !ScreenToClient(h, &p)) return false;
    return p.x >= 0 && p.y >= 0 && p.x < r.right && p.y < r.bottom;
}
#else   /* alleen om hier te testen */
int plek(int p) { static const struct { int p, v; } T[] = { { P_W, 'Z' }, { P_A, 'Q' }, { P_S, 'S' }, { P_D, 'D' }, { P_Q, 'A' }, { P_E, 'E' }, { P_R, 'R' }, { P_F, 'F' }, { P_1, '1' }, { P_2, '2' }, { P_3, '3' }, { P_4, '4' } }; for (auto& t : T) if (t.p == p) return t.v; return p; }
bool toets(int vk)
{
    if (vk == M_L || vk == M_R || vk == M_M) { const Uint32 b = SDL_GetMouseState(nullptr, nullptr); return b & SDL_BUTTON(vk == M_L ? 1 : vk == M_R ? 3 : 2); }
    const Uint8* s = SDL_GetKeyboardState(nullptr); if (!s) return false;
    if (vk >= 'A' && vk <= 'Z') return s[SDL_SCANCODE_A + vk - 'A']; if (vk >= '1' && vk <= '9') return s[SDL_SCANCODE_1 + vk - '1'];
    switch (vk) { case T_SP: return s[SDL_SCANCODE_SPACE]; case T_ENTER: return s[SDL_SCANCODE_RETURN]; case T_ESC: return s[SDL_SCANCODE_ESCAPE]; case T_BACK: return s[SDL_SCANCODE_BACKSPACE]; case T_TAB: return s[SDL_SCANCODE_TAB]; case T_SHIFT: return s[SDL_SCANCODE_LSHIFT]; case T_CTRL: return s[SDL_SCANCODE_LCTRL];
    case T_LI: return s[SDL_SCANCODE_LEFT]; case T_RE: return s[SDL_SCANCODE_RIGHT]; case T_OP: return s[SDL_SCANCODE_UP]; case T_NEER: return s[SDL_SCANCODE_DOWN]; } return false;
}
bool muis_in_venster() { return true; }
#endif

const struct { int vk; const char* n; } NAMEN[] = {
    { M_L, "Muis links" }, { M_R, "Muis rechts" }, { M_M, "Muis midden" }, { 5, "Muis duim 1" }, { 6, "Muis duim 2" }, { W_OP, "Muiswiel op" }, { W_NEER, "Muiswiel neer" },
    { T_BACK, "Backspace" }, { T_TAB, "Tab" }, { T_ENTER, "Enter" }, { T_SHIFT, "Shift links" }, { 0xA1, "Shift rechts" }, { T_CTRL, "Ctrl links" }, { 0xA3, "Ctrl rechts" }, { 0xA4, "Alt links" }, { 0xA5, "Alt rechts" }, { 0x14, "Caps Lock" },
    { T_SP, "Spatie" }, { 0x21, "Page Up" }, { 0x22, "Page Down" }, { 0x23, "End" }, { 0x24, "Home" }, { T_LI, "Pijl links" }, { T_OP, "Pijl omhoog" }, { T_RE, "Pijl rechts" }, { T_NEER, "Pijl omlaag" }, { 0x2D, "Insert" }, { 0x2E, "Delete" },
    { 0x60, "Num 0" }, { 0x61, "Num 1" }, { 0x62, "Num 2" }, { 0x63, "Num 3" }, { 0x64, "Num 4" }, { 0x65, "Num 5" }, { 0x66, "Num 6" }, { 0x67, "Num 7" }, { 0x68, "Num 8" }, { 0x69, "Num 9" }, { 0x6A, "Num *" }, { 0x6B, "Num +" }, { 0x6D, "Num -" }, { 0x6E, "Num ." }, { 0x6F, "Num /" } };
std::string vknaam(int vk)
{
    if (!vk) return ""; for (auto& n : NAMEN) if (n.vk == vk) return n.n;
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, (char)vk);
    if (vk >= 0x70 && vk <= 0x7B) return "F" + std::to_string(vk - 0x6F);
#ifdef _WIN32
    const UINT c = MapVirtualKeyA(vk, MAPVK_VK_TO_CHAR) & 0x7F; if (c > 32) return std::string(1, (char)c);
#endif
    return "Toets " + std::to_string(vk);
}
int vkwaarde(const std::string& s)        /* zoals het in het ini-bestand staat */
{
    if (s.empty()) return 0; for (auto& n : NAMEN) if (s == n.n) return n.vk;
    if (s.size() == 1 && ((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= '0' && s[0] <= '9'))) return s[0];
    if (s[0] == 'F' && s.size() > 1) { const int f = atoi(s.c_str() + 1); if (f > 0 && f < 13) return 0x6F + f; }
    if (s[0] == '#') { const int v = atoi(s.c_str() + 1); return v > 0 && v < 255 ? v : 0; } return 0;
}
std::string vkini(int vk) { const std::string n = vknaam(vk); return vk && vkwaarde(n) != vk ? "#" + std::to_string(vk) : n; }
void vul(int soort) { for (int a = 0; a < ACTIES; a++) for (int s = 0; s < 2; s++) g_toets[a][s] = plek(soort == 1 ? A[a].oud[s] : A[a].std[s]); }

/* ---- wat het toetsenbord en de muis nu doen ---- */
struct Vast { uint16_t bits; uint8_t stick; bool neer; } g_vast[ACTIES][2]; bool g_esc, g_back, g_entermenu; uint16_t g_escbit;
PadEcho g_echo;   /* toetsen die Steam van de controller maakt */
int g_wieltik, g_wielkant; double g_wieltot;

void muis_stick(bool level, u8& rx, u8& ry)
{
    static bool was; const bool wil = muis_aan && level; if (wil != was) { rsx_host_mouse_capture(wil); was = wil; }
    int dx = 0, dy = 0; rsx_host_mouse_take_motion(&dx, &dy); if (!wil || !rsx_host_mouse_captured()) return;
    std::lock_guard<std::mutex> l(g_wmx); const double t = nu(); float x, y, e; const bool er = vriendje(x, y, e);
    if (dx || dy) {
        if (t - g_bewoog > 3 && er) { g_mx_x = x; g_mx_y = y; }      /* de aanwijzer begint waar het vriendje is */
        const float s = 0.18f * muis_snel; g_mx_x = std::max(10.0f, std::min(1270.0f, g_mx_x + dx * s)); g_mx_y = std::max(10.0f, std::min(710.0f, g_mx_y + dy * s)); g_bewoog = t;
    }
    if (!er || t - g_bewoog > 3) return;
    const float ux = (g_mx_x - x) / e, uy = (g_mx_y - y) / e, d = sqrtf(ux * ux + uy * uy); if (d < 0.12f) return;
    const float m = (0.2f + 0.8f * std::min(1.0f, d / 1.1f)) * 127.0f / std::max(fabsf(ux), fabsf(uy));
    rx = (u8)std::max(0.0f, std::min(255.0f, 128 + ux * m)); ry = (u8)std::max(0.0f, std::min(255.0f, 128 + uy * m));
}
void vang_poll()
{
    const int a = g_vang; if (a < 0) return; static uint8_t was[256];
    if (g_los) { bool iets = false; for (int v = 1; v < 255; v++) { was[v] = v != 0x10 && v != 0x11 && v != 0x12 && toets(v); iets |= was[v]; } int w = rsx_host_mouse_take_wheel(); (void)w; if (!iets) g_los = false; return; }
    int nieuw = 0; for (int v = 1; v < 255; v++) if (v != 0x10 && v != 0x11 && v != 0x12 && toets(v)) { nieuw = v; break; }
    if (!nieuw) { const int w = rsx_host_mouse_take_wheel(); if (w) nieuw = w > 0 ? W_OP : W_NEER; }
    if (!nieuw) return;
    if (nieuw != T_ESC) {
        std::lock_guard<std::recursive_mutex> l(g_mx);
        for (int b = 0; b < ACTIES; b++) for (int s = 0; s < 2; s++) if (g_toets[b][s] == nieuw) g_toets[b][s] = 0;       /* een toets doet een ding */
        if (g_toets[a][0]) g_toets[a][1] = g_toets[a][0]; g_toets[a][0] = nieuw; indeling = 2; g_gewijzigd = true;
    }
    g_vang = -1; g_los = true;
}
int hier_input(void*, int focus, CellPadHostInput* uit)
{
    const Stand st = stand(); const bool level = st.level && !st.menu;
    if (!focus) { memset(g_vast, 0, sizeof g_vast); g_esc = g_back = false; g_vang = -1; u8 a = 128, b = 128; muis_stick(level, a, b); return 0; }
    if (g_vang >= 0) { rsx_host_mouse_capture(1); vang_poll(); if (g_vang < 0) rsx_host_mouse_capture(0); return 1; }
    if (g_los) { bool iets = false; for (int v = 1; v < 255; v++) if (v != 0x10 && v != 0x11 && v != 0x12 && toets(v)) iets = true; if (iets) return 1; g_los = false; memset(g_vast, 0, sizeof g_vast); }
    /* Wat een toets doet ligt vast op het moment dat hij ingedrukt wordt: in een menu werken de
     * looptoetsen als pijltjes, en de linkermuisknop en Enter als kruisje. */
    int as[9] = {}; uint16_t b = 0; bool iets = false; const double t = nu();
    { const int w = level ? rsx_host_mouse_take_wheel() : 0; if (w && t > g_wieltot) { g_wielkant = w > 0 ? W_OP : W_NEER; g_wieltik = 1; g_wieltot = t + 0.12; } else if (t > g_wieltot - 0.06) g_wieltik = 0; }
    std::lock_guard<std::recursive_mutex> l(g_mx);
    for (int a = 0; a < ACTIES; a++) for (int s = 0; s < 2; s++) {
        const int vk = g_toets[a][s]; Vast& v = g_vast[a][s]; const bool wiel = vk == W_OP || vk == W_NEER, muis = vk == M_L || vk == M_R || vk == M_M || vk == 5 || vk == 6;
        const bool neer = vk && (wiel ? g_wieltik && g_wielkant == vk : muis && !muis_aan ? false : g_echo.toets(vk, toets(vk), t));
        if (neer && !v.neer) {
            v.bits = A[a].knop; v.stick = (uint8_t)A[a].stick;
            if (!level) {
                static const uint16_t D[5] = { 0, LI, RE, OP, NEER }; if (v.stick && v.stick < 5) v.bits |= D[v.stick];
                if (vk == M_L) { const bool in = muis_in_venster(); if (st.menu) { v.bits = 0; if (in) g_klik = true; } else v.bits = in ? KRUIS : 0; } else if (vk == M_R) v.bits = muis_in_venster() ? ROND : 0; else if (vk == T_ENTER && A[a].knop == START) v.bits = KRUIS;
            }
        }
        v.neer = neer; if (neer) { b |= v.bits; as[v.stick] = 1; iets = true; }
    }
    { const bool e = g_echo.toets(T_ESC, toets(T_ESC), t); if (e && !g_esc) g_escbit = level ? START : ROND; g_esc = e; if (e) { b |= g_escbit; iets = true; } }
    { const bool e = g_echo.toets(T_BACK, toets(T_BACK), t); if (e && !level) { b |= ROND; iets = true; } }
    uit->buttons = b; uit->l2 = b & L2 ? 255 : 0; uit->r2 = b & R2 ? 255 : 0;
    if (as[1] != as[2]) uit->lx = as[1] ? 0 : 255; if (as[3] != as[4]) uit->ly = as[3] ? 0 : 255;
    muis_stick(level, uit->rx, uit->ry);
    if (as[5] != as[6]) uit->rx = as[5] ? 0 : 255; if (as[7] != as[8]) uit->ry = as[7] ? 0 : 255;
    if (as[5] || as[6] || as[7] || as[8]) { std::lock_guard<std::mutex> l2(g_wmx); g_bewoog = -100; }
    return iets || uit->rx != 128 || uit->ry != 128;
}
u16 hier_knoppen(u16 b, u8* l2, u8* r2)
{
    const uint32_t neu = b & ~g_rauw.exchange(b); g_echo.pad(b, *l2, *r2, nu());
    if (g_vangk >= 0) {
        if (g_los) { if (!b) g_los = false; }
        else for (int q = 0; q < KNOPPEN; q++) if (neu & K[q].bit) {
            std::lock_guard<std::recursive_mutex> l(g_mx); const int k = g_vangk, oud = g_fys[k]; for (int z = 0; z < KNOPPEN; z++) if (g_fys[z] == q) g_fys[z] = oud;
            g_fys[k] = q; g_vangk = -1; g_los = true; g_gewijzigd = true; break;
        }
        *l2 = *r2 = 0; return 0;
    }
    if (g_los && b) { *l2 = *r2 = 0; return 0; }
    bool anders = false; uint16_t u = b & (OP | RE | NEER | LI);
    for (int k = 0; k < KNOPPEN; k++) { if (g_fys[k] != k) anders = true; if (b & K[g_fys[k]].bit) u |= K[k].bit; }
    if (anders) { const u8 a = *l2, c = *r2; auto w = [&](uint16_t m) -> u8 { for (int k = 0; k < KNOPPEN; k++) if (K[k].bit == m) { const uint16_t f = K[g_fys[k]].bit; return f == L2 ? a : f == R2 ? c : b & f ? 255 : 0; } return 0; }; *l2 = w(L2); *r2 = w(R2); }
    return u;
}
}

void start()
{
    static bool eens; if (eens) return; eens = true;
    auto lees = [](const std::string& n) -> const char* { const char* e = getenv(n.c_str()); return e && *e ? e : nullptr; };
    for (int k = 0; k < KNOPPEN; k++) g_fys[k] = k;
    if (const char* e = lees("MUIS")) muis_aan = strcmp(e, "uit") != 0;
    if (const char* e = lees("MUISSNELHEID")) muis_snel = std::max(1, std::min(15, atoi(e)));
    if (const char* e = lees("INDELING")) indeling = !strcmp(e, "klassiek") ? 1 : !strcmp(e, "eigen") ? 2 : 0;
    vul(indeling == 1 ? 1 : 0);
    if (indeling == 2) for (int a = 0; a < ACTIES; a++) if (const char* e = getenv((std::string("TOETS_") + A[a].ini).c_str())) {
        const std::string s(e); const size_t p = s.find(", "); g_toets[a][0] = vkwaarde(s.substr(0, p)); g_toets[a][1] = p == std::string::npos ? 0 : vkwaarde(s.substr(p + 2)); }
    int f[KNOPPEN]; bool gezien[KNOPPEN] = {}, goed = true;
    for (int k = 0; k < KNOPPEN; k++) { f[k] = k; if (const char* e = lees(std::string("KNOP_") + K[k].ini)) for (int q = 0; q < KNOPPEN; q++) if (!strcmp(e, K[q].ini)) f[k] = q; if (gezien[f[k]]) goed = false; gezien[f[k]] = true; }
    if (goed) memcpy(g_fys, f, sizeof f);
    rsx_host_window_escape_closes(0);
    g_pad_host_remap = hier_knoppen; cellPad_set_host_input(hier_input, nullptr);
    fprintf(stderr, "[invoer] indeling %s, muis %s, snelheid %d\n", indeling == 1 ? "klassiek" : indeling == 2 ? "eigen" : "muis en toetsenbord", muis_aan ? "aan" : "uit", muis_snel);
}
const char* actie_naam(int a) { return A[a].naam; }
std::string actie_toetsen(int a) { std::lock_guard<std::recursive_mutex> l(g_mx); std::string s; for (int k = 0; k < 2; k++) if (g_toets[a][k]) { std::string n = vknaam(g_toets[a][k]); n = n.compare(0, 6, "Toets ") ? taal::t(n) : taal::t("Toets ") + n.substr(6); s += (s.empty() ? std::string() : taal::t("  of  ")) + n; } return s.empty() ? "geen" : s; }
const char* knop_naam(int k) { return K[k].naam; }
std::string knop_waarde(int k) { std::lock_guard<std::recursive_mutex> l(g_mx); return K[g_fys[k]].kort; }
void vang_toets(int a) { g_los = true; g_vang = a; }
void vang_knop(int k) { g_los = true; g_vangk = k; }
bool vangt() { return g_vang >= 0 || g_vangk >= 0; }
bool vangt_knop() { return g_vangk >= 0; }
std::string vang_tekst() { const int a = g_vang, k = g_vangk; return a >= 0 ? A[a].naam : k >= 0 ? K[k].naam : ""; }
void vang_stop() { g_vang = -1; g_vangk = -1; }
void muis_wissel() { muis_aan = !muis_aan; g_gewijzigd = true; }
void muis_stap(int d) { muis_snel = std::max(1, std::min(15, muis_snel + (d > 0 ? 1 : -1))); g_gewijzigd = true; }
void indeling_stap(int) { std::lock_guard<std::recursive_mutex> l(g_mx); indeling = indeling == 0 ? 1 : 0; vul(indeling); g_gewijzigd = true; }
void alles_terug() { std::lock_guard<std::recursive_mutex> l(g_mx); indeling = 0; vul(0); for (int k = 0; k < KNOPPEN; k++) g_fys[k] = k; muis_aan = 1; muis_snel = 5; g_gewijzigd = true; }
void bewaar()
{
    if (!g_gewijzigd.exchange(false)) return;
    std::vector<std::pair<std::string, std::string>> r{ { "MUIS", muis_aan ? "aan" : "uit" }, { "MUISSNELHEID", std::to_string(muis_snel) }, { "INDELING", indeling == 1 ? "klassiek" : indeling == 2 ? "eigen" : "muis" } };
    { std::lock_guard<std::recursive_mutex> l(g_mx);
      if (indeling == 2) for (int a = 0; a < ACTIES; a++) { std::string s = vkini(g_toets[a][0]); if (g_toets[a][1]) s += (s.empty() ? "" : ", ") + vkini(g_toets[a][1]); r.push_back({ std::string("TOETS_") + A[a].ini, s.empty() ? "geen" : s }); }
      for (int k = 0; k < KNOPPEN; k++) if (g_fys[k] != k || getenv((std::string("KNOP_") + K[k].ini).c_str())) r.push_back({ std::string("KNOP_") + K[k].ini, K[g_fys[k]].ini }); }
    beeld::ini_schrijf(r);
}
bool klik() { return g_klik.exchange(false); }
static float ox[2] = { -1, -1 }, oy[2] = { -1, -1 };
void menu_begin(int wie) { ox[wie] = -1; }
bool menu_muis(float& x, float& y, bool& bewoog, int wie)
{
    if (!muis_aan) return false; float px, py, w, h;
#ifdef _WIN32
    POINT p; HWND v = GetForegroundWindow(); RECT r; DWORD pid = 0; GetWindowThreadProcessId(v, &pid);
    if (pid != GetCurrentProcessId() || !GetCursorPos(&p) || !GetClientRect(v, &r) || !ScreenToClient(v, &p)) return false;
    px = (float)p.x; py = (float)p.y; w = (float)r.right; h = (float)r.bottom;
#else
    int a, b; SDL_GetMouseState(&a, &b); px = (float)a; py = (float)b; w = 1280; h = 720;
#endif
    if (w < 1 || h < 1 || px < 0 || py < 0 || px >= w || py >= h) return false;
    const float s = std::min(w / 1280, h / 720); x = (px - (w - 1280 * s) / 2) / s; y = (py - (h - 720 * s) / 2) / s;
    const bool eerst = ox[wie] < 0; bewoog = !eerst && fabsf(px - ox[wie]) + fabsf(py - oy[wie]) > 1.5f; if (bewoog || eerst) { ox[wie] = px; oy[wie] = py; }
    return true;
}
float wijzer(float& x, float& y)
{
    std::lock_guard<std::mutex> l(g_wmx); x = g_mx_x; y = g_mx_y; const double d = nu() - g_bewoog; return !muis_aan || d > 3 ? 0.0f : d < 2 ? 1.0f : (float)(3 - d);
}
}
