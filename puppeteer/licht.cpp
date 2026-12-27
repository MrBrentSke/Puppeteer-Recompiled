#include <chrono>
/* Theaterlicht. Het spel tekent eerst vier lagen (kleur, richting, glans, diepte) en telt daar lamp voor lamp het licht bij op.
 * Hier komen, vlak voor de HUD, stappen bij die op dezelfde lagen werken. Van elke lamp met een projectieplaatje lezen we
 * de matrix, plek, kleur en schaduwkaart uit de vaste getallen van zijn eigen programma. */
#include "licht.h"
#include "licht_shaders.inc"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <regex>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
extern "C" __thread int g_rsx_pipe_warm;   /* rsx_draw_engine.c: ook de staat voor een doel op vaste maat */
#else
static __thread int g_rsx_pipe_warm;
#endif
namespace licht {
volatile int stand = 1, level = 0;
namespace {
struct Vorm { int m[4] = { -1, -1, -1, -1 }, plek = -1, kleur = -1, bereik = -1, sterk = -1; bool goed = false; };
struct Lamp { float m[4][4], plek[3], kleur[3], bereik, sterk; uint32_t plaat, schaduw; };
std::map<uint64_t, Vorm> g_vorm; std::vector<Lamp> g_lamp; uint32_t g_beeld, g_tex[4]; float g_tx = 0.414214f, g_ty = 0.232995f;

/* In de tekst van het programma: "plaatje 4 lezen met r[N].xy / r[N].w", en welke vaste getallen r[N].x, .y, .z en .w maakten. */
Vorm ontleed(const char* bron)
{
    Vorm v; const std::string s(bron); std::smatch q;
    static const std::regex pl(R"(rsx_tex\[4\]\.Sample\(rsx_samp\[4\], \(\(r\[(\d+)\]\)\.xyzw\)\.xy / \(\(r\[\d+\]\)\.xyzw\)\.w)");
    if (!std::regex_search(s, q, pl)) return v;
    const std::string n = q[1], voor = s.substr(0, (size_t)q.position(0));
    for (int i = 0; i < 4; i++) {
        const std::regex e(R"(dot\(\(\(r\[\d+\]\)\.xyzw\), \(\(fp_constants\[(\d+)\]\)\.xyzw\)\)\); r\[)" + n + R"(\]\.)" + "xyzw"[i] + " =");
        for (std::sregex_iterator it(voor.begin(), voor.end(), e), einde; it != einde; ++it) v.m[i] = atoi((*it)[1].str().c_str());
        if (v.m[i] < 0 && i == 3) {     /* .w kan via een tussenplek lopen */
            const std::regex d(R"(\(\(r\[(\d+)\]\)\.xxxx\)\); r\[)" + n + R"(\]\.w =)"); std::smatch a;
            if (std::regex_search(voor, a, d)) { const std::regex e2(R"(dot\(\(\(r\[\d+\]\)\.xyzw\), \(\(fp_constants\[(\d+)\]\)\.xyzw\)\)\); r\[)" + a[1].str() + R"(\]\.x =)"); std::smatch b; if (std::regex_search(voor, b, e2)) v.m[3] = atoi(b[1].str().c_str()); }
        }
    }
    auto een = [&](const char* r) { std::smatch a; return std::regex_search(s, a, std::regex(r)) ? atoi(a[1].str().c_str()) : -1; };
    v.plek = een(R"(\(\(\(r\[\d+\]\)\.xyzw\) \+ \(-\(\(fp_constants\[(\d+)\]\)\.xyzw\)\)\))");
    v.kleur = een(R"(\(\(-\(\(r\[\d+\]\)\.xyzw\)\) \+ \(\(fp_constants\[(\d+)\]\)\.xyzw\)\))");
    v.sterk = een(R"(\(\(-\(\(r\[\d+\]\)\.[xyzw]+\)\) \* \(\(fp_constants\[(\d+)\]\)\.xxxx\) \+ \(\(fp_constants\[\1\]\)\.xxxx\)\))");
    v.bereik = een(R"(/ \(\(fp_constants\[(\d+)\]\)\.xxxx\)\.x\))");
    v.goed = v.m[0] >= 0 && v.m[1] >= 0 && v.m[3] >= 0;
    return v;
}
struct Doel { uint32_t w = 0, h = 0, W = 0, H = 0, fmt = 0, half[4] = {}, gloed[6] = {}, op[6] = {}, uit = 0; float schaal = 1; int deler = 0; } D;
int g_deler = [] { const char* e = getenv("LICHT_DEEL"); const int d = e ? atoi(e) : 2; return d < 2 || d > 4 ? 2 : d; }();                      /* het licht wordt op 1/2, 1/3 of 1/4 van het beeld berekend */
enum { P_AO, P_VEEG, P_BUNDEL, P_KLEIN, P_GROOT, P_SAMEN, P_SPIEGEL, P_AANTAL };
const char* const BRON[P_AANTAL] = { S_AO, S_VEEG, S_BUNDEL, S_KLEIN, S_GROOT, S_SAMEN, S_SPIEGEL };
const char* const NAAM[P_AANTAL] = { "ao", "veeg", "bundel", "klein", "groot", "samen", "spiegel" };
uint32_t g_p[P_AANTAL]; bool g_kapot, g_zeg = true;
std::string lees(const std::string& n) { std::string s; if (FILE* f = fopen(n.c_str(), "rb")) { char b[4096]; size_t k; while ((k = fread(b, 1, sizeof b, f)) > 0) s.append(b, k); fclose(f); } return s; }
/* De shaders worden bij het eerste getoonde beeld al gemaakt, op een eigen draad: bij het eerste beeld van een level kostte
 * dat een halve seconde. */
std::thread g_vooraf; uint32_t g_samen_fmt;
bool klaar(const rsx_draw_backend* B, uint32_t w, uint32_t h, uint32_t fmt)
{
    if (g_vooraf.joinable()) g_vooraf.join();
    const char* e = getenv("RSX_SCALE"); const float sc = e && atof(e) > 0 ? (float)atof(e) : 1;
    bool nieuw = !g_p[P_SAMEN];
#ifndef _WIN32
    if (FILE* f = fopen("/tmp/licht/nieuw", "r")) { fclose(f); remove("/tmp/licht/nieuw"); nieuw = true; g_zeg = true; }
#endif
    if (nieuw || g_samen_fmt != fmt) {
        auto bron = [](const char* n, const char* vast) {
#ifndef _WIN32
            const std::string q = lees(std::string("/tmp/licht/") + n + ".hlsl"); if (!q.empty()) return q;     /* proberen zonder opnieuw te bouwen */
#endif
            (void)n; return std::string(vast); };
        const std::string kop = bron("kop", S_KOP);
        for (int i = 0; i < P_AANTAL; i++) { if (!nieuw && i != P_SAMEN) continue; const std::string s = kop + bron(NAAM[i], BRON[i]); const uint32_t p = beeld::maak_pijp(B, s.c_str(), i == P_SAMEN ? fmt : RSX_BE_FMT_R16G16B16A16F); fprintf(stderr, "[licht] %s -> %u\n", NAAM[i], p); if (p) g_p[i] = p; }
        for (uint32_t p : g_p) if (!p) { g_kapot = true; return false; }
        g_samen_fmt = fmt;
    }
    if (D.uit && D.w == w && D.h == h && D.fmt == fmt && D.schaal == sc && D.deler == g_deler) return true;
    auto weg = [&](uint32_t& x) { if (x) B->color_target_release(B->user, x); x = 0; };
    for (auto& x : D.half) weg(x); for (auto& x : D.gloed) weg(x); for (auto& x : D.op) weg(x); weg(D.uit);
    auto maak = [&](uint32_t a, uint32_t b, uint32_t f, bool vast) { g_rsx_target_fixed = vast; const uint32_t x = B->color_target_create(B->user, (rsx_be_format)f, a, b, nullptr, 0); g_rsx_target_fixed = 0; return x; };
    if (B->target_class) B->target_class(B->user, 0);
    D.W = (uint32_t)(w * sc) / g_deler; D.H = (uint32_t)(h * sc) / g_deler; D.deler = g_deler;
    for (auto& x : D.half) x = maak(D.W, D.H, RSX_BE_FMT_R16G16B16A16F, true);
    for (int i = 0; i < 6; i++) { D.gloed[i] = maak(std::max(1u, D.W >> i), std::max(1u, D.H >> i), RSX_BE_FMT_R16G16B16A16F, true); D.op[i] = maak(std::max(1u, D.W >> i), std::max(1u, D.H >> i), RSX_BE_FMT_R16G16B16A16F, true); }
    D.uit = maak(w, h, fmt, false); D.w = w; D.h = h; D.fmt = fmt; D.schaal = sc;
    return D.uit != 0;
}
}
void lens(float tx, float ty) { g_tx = tx; g_ty = ty; }
void vooraf(const rsx_draw_backend* B, uint32_t fmt)
{
    static bool gedaan; if (gedaan || !stand) return; gedaan = true;
    g_vooraf = std::thread([B, fmt] {
        g_rsx_pipe_warm = 1; const auto t = std::chrono::steady_clock::now(); uint32_t p[P_AANTAL];
        for (int i = 0; i < P_AANTAL; i++) if (!(p[i] = beeld::maak_pijp(B, (std::string(S_KOP) + BRON[i]).c_str(), i == P_SAMEN ? fmt : RSX_BE_FMT_R16G16B16A16F))) return;
        memcpy(g_p, p, sizeof p); g_samen_fmt = fmt;
        fprintf(stderr, "[licht] shaders klaar in %.0f ms (vooraf, formaat %u)\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(), fmt);
    });
    atexit([] { if (g_vooraf.joinable()) g_vooraf.detach(); });
}
void start() { g_rsx_dbg_keep_src = 1; }     /* ook als het uit staat: de knop werkt dan meteen */
void teken(const rsx_dbg_draw* d)
{
    if (!stand) return;
    if (d->frame != g_beeld) { g_beeld = d->frame; g_lamp.clear(); g_tex[0] = 0; }
    if (d->n_targets != 1 || d->target_w < 1280 || (d->tex_mask & 15) != 15 || !d->rs->blend_enable || d->rs->depth_write || !d->ps_src || d->ps_bytes < 512) return;
    auto it = g_vorm.find(d->fp_hash);
    if (it == g_vorm.end()) {
        Vorm v; if (strstr(d->ps_src, "rsx_texop0") && strstr(d->ps_src, "rsx_tex[4].Sample")) v = ontleed(d->ps_src);
        it = g_vorm.emplace(d->fp_hash, v).first;
        fprintf(stderr, "[licht] programma %016llx: matrix %d %d %d %d plek %d kleur %d bereik %d sterkte %d\n", (unsigned long long)d->fp_hash, v.m[0], v.m[1], v.m[2], v.m[3], v.plek, v.kleur, v.bereik, v.sterk);
    }
    if (strstr(d->ps_src, "rsx_texop0")) for (int i = 0; i < 4; i++) g_tex[i] = d->textures[i];
    const Vorm& v = it->second; if (!v.goed || g_lamp.size() >= 24) return;
    const float* c = (const float*)d->ps_constants; Lamp l{};
    for (int i = 0; i < 4; i++) if (v.m[i] >= 0) memcpy(l.m[i], c + 4 * v.m[i], 16);
    if (v.plek >= 0) memcpy(l.plek, c + 4 * v.plek, 12);
    /* de echte plek volgt uit de matrix: het punt waar x, y en w alle drie nul zijn */
    { const float *a = l.m[0], *b = l.m[1], *e = l.m[3]; auto det = [](const float* p, const float* q, const float* r, int i, int j, int k) { return p[i] * (q[j] * r[k] - q[k] * r[j]) - p[j] * (q[i] * r[k] - q[k] * r[i]) + p[k] * (q[i] * r[j] - q[j] * r[i]); };
      const float D0 = det(a, b, e, 0, 1, 2); if (fabsf(D0) > 1e-9f) { l.plek[0] = -det(a, b, e, 3, 1, 2) / D0; l.plek[1] = -det(a, b, e, 0, 3, 2) / D0; l.plek[2] = -det(a, b, e, 0, 1, 3) / D0; } }
    for (int i = 0; i < 3; i++) l.kleur[i] = v.kleur >= 0 ? c[4 * v.kleur + i] : 1;
    l.bereik = v.bereik >= 0 ? c[4 * v.bereik] : 0; l.sterk = v.sterk >= 0 ? c[4 * v.sterk] : 1;
    l.plaat = d->textures[4]; l.schaduw = (d->tex_mask >> 6 & 1) && strstr(d->ps_src, "rsx_shadow6") && v.m[2] >= 0 ? d->textures[6] : 0;
    g_lamp.push_back(l);
}
/* Haalt de pc de 30 spelbeelden per seconde niet met dit licht, dan rekent het licht grover (1/3, dan 1/4 van het
 * beeld). Levert dat niets op, dan lag het niet aan het licht en gaat het terug. */
void rem()
{
    static auto vorig = std::chrono::steady_clock::now(); static double som, voor; static int n, wacht = 60, stond; static bool klaar_mee;
    const auto nu = std::chrono::steady_clock::now(); const double ms = std::chrono::duration<double, std::milli>(nu - vorig).count(); vorig = nu;
    static const double hoogst = [] { const char* e = getenv("LICHT_TRAAG"); return e ? atof(e) : 150.0; }();
    if (stond != stand) { if (stond) g_deler = 2; stond = stand; voor = som = 0; n = 0; wacht = 60; klaar_mee = false; }
    if (klaar_mee || ms > hoogst) return; if (wacht > 0) { wacht--; return; }
    som += ms; if (++n < 120) return; const double gem = som / n; som = 0; n = 0;
    if (voor > 0 && gem > voor * 0.95) { g_deler--; klaar_mee = true; fprintf(stderr, "[licht] rem: %.1f -> %.1f ms, helpt niet; terug naar 1/%d\n", voor, gem, g_deler); return; }
    voor = 0; if (gem < 36.0) return;
    if (g_deler >= 4) { klaar_mee = true; fprintf(stderr, "[licht] rem: %.1f ms per spelbeeld op 1/4\n", gem); return; }
    voor = gem; g_deler++; wacht = 45; fprintf(stderr, "[licht] rem: %.1f ms per spelbeeld, licht naar 1/%d\n", gem, g_deler);
}
uint32_t doe(const rsx_draw_backend* B, uint32_t surf, uint32_t w, uint32_t h, uint32_t fmt)
{
    if (!stand || !level || g_kapot || !g_tex[0] || w < 1280) return surf;
    rem(); if (!klaar(B, w, h, fmt)) return surf;
    static float t; t += 1.0f / 30; static float extra[4] = { 1, 1, 1, 1 };
#ifndef _WIN32
    if (FILE* f = fopen("/tmp/licht/sterkte", "r")) { if (fscanf(f, "%f %f %f %f", extra, extra + 1, extra + 2, extra + 3)) {} fclose(f); }
#endif
    float c[20 * 4] = { 1.0f / D.W, 1.0f / D.H, g_tx, g_ty, 99.9f, 0.1f, t, (float)stand, extra[0], extra[1], extra[2], extra[3] };
    auto s = [&](uint32_t doel, uint32_t a, uint32_t b, int p, std::initializer_list<uint32_t> tx) { uint32_t q[8]; int n = 0; for (uint32_t x : tx) q[n++] = x; beeld::doe_stap(B, doel, a, b, g_p[p], q, n, c, sizeof c); };
    const uint32_t diep = g_tex[0], richt = g_tex[1], glans = g_tex[2], kleur = g_tex[3];
    /* 1. hoekschaduw en weerkaatst licht */
    s(D.half[0], D.W, D.H, P_AO, { surf, diep, richt });
    c[12] = 1; c[13] = 0; s(D.half[1], D.W, D.H, P_VEEG, { D.half[0], diep, richt }); c[12] = 0; c[13] = 1; s(D.half[0], D.W, D.H, P_VEEG, { D.half[1], diep, richt });
    /* 2. lichtbundels, lamp voor lamp */
    int van = 1, naar = 2; bool eerste = true; static int gezegd; if (g_zeg) { g_zeg = false; gezegd = 0; } int nr = 0, gedaan = 0;
    for (const Lamp& l : g_lamp) {
        for (int i = 0; i < 4; i++) memcpy(c + 16 + 4 * i, l.m[i], 16);
        /* hoe smal is de spot? de cotangens van zijn halve hoek, uit de matrix */
        float a = 0, b = 0; for (int i = 0; i < 3; i++) { const float q = l.m[0][i] - 0.5f * l.m[3][i]; a += q * q; b += l.m[3][i] * l.m[3][i]; } const float smal = 2 * sqrtf(a / std::max(b, 1e-6f)); c[42] = smal; c[43] = (float)nr++;
        memcpy(c + 32, l.plek, 12); c[35] = l.bereik; memcpy(c + 36, l.kleur, 12); c[39] = l.sterk; c[40] = l.schaduw ? 1 : 0; c[41] = eerste ? 0 : 1;
        const float ver = sqrtf(l.plek[0] * l.plek[0] + l.plek[1] * l.plek[1] + l.plek[2] * l.plek[2]);
        if (l.sterk <= 0.02f || ver < 4 || ver > 60 || (!l.schaduw && smal < 1.25f) || ++gedaan > (stand > 1 ? 12 : 8)) continue;     /* vullicht geeft alleen mist */
        if (gezegd < (int)g_lamp.size()) { gezegd++; fprintf(stderr, "[licht] lamp plek %.1f %.1f %.1f kleur %.2f %.2f %.2f bereik %.1f sterkte %.2f schaduw %u smal %.2f plaat %u\n", l.plek[0], l.plek[1], l.plek[2], l.kleur[0], l.kleur[1], l.kleur[2], l.bereik, l.sterk, l.schaduw, smal, l.plaat); }
        s(D.half[naar], D.W, D.H, P_BUNDEL, { D.half[van], diep, l.plaat, l.schaduw ? l.schaduw : diep }); std::swap(van, naar); eerste = false;
    }
    if (eerste) { c[41] = 0; c[39] = 0; s(D.half[naar], D.W, D.H, P_BUNDEL, { D.half[van], diep, diep, diep }); std::swap(van, naar); }
    c[12] = 1; c[13] = 0; s(D.half[naar], D.W, D.H, P_VEEG, { D.half[van], diep, richt }); std::swap(van, naar); c[12] = 0; c[13] = 1; s(D.half[naar], D.W, D.H, P_VEEG, { D.half[van], diep, richt }); std::swap(van, naar);
    /* 3. weerspiegeling */
    s(D.half[3], D.W, D.H, P_SPIEGEL, { surf, diep, richt, glans, kleur });
    /* 4. gloed: klein maken en weer opbouwen */
    for (int i = 0; i < 6; i++) { c[12] = i ? 0 : 1; const uint32_t a = std::max(1u, D.W >> i), b = std::max(1u, D.H >> i); c[14] = 1.0f / a; c[15] = 1.0f / b; s(D.gloed[i], a, b, P_KLEIN, { i ? D.gloed[i - 1] : surf, i ? D.gloed[i - 1] : D.half[van] }); }
    for (int i = 4; i >= 0; i--) { const uint32_t a = std::max(1u, D.W >> i), b = std::max(1u, D.H >> i); c[14] = 2.0f / a; c[15] = 2.0f / b; s(D.op[i], a, b, P_GROOT, { D.gloed[i], i == 4 ? D.gloed[5] : D.op[i + 1] }); }
    /* 5. alles samen */
    s(D.uit, w, h, P_SAMEN, { surf, diep, D.half[0], D.half[van], D.half[3], D.op[0], D.op[2], kleur });
    return D.uit;
}
}
