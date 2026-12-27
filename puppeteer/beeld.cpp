#include "beeld.h"
#include "taal.h"
#include "dbg_studio.h"
#include "licht.h"
#include "texpak.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "ppu_recomp.h"
#include "../../ce/libs/video/rsx_debug_view.h"
#include "../../ce/libs/video/rsx_present_pace.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

extern "C" uint8_t* vm_base;
extern "C" volatile int g_rsx_display_reload;
void func_005E3C1C_lifted(ppu_context*);

#ifndef _WIN32
extern "C" int g_rsx_readback_host;
#endif
namespace beeld {
volatile int aa = AA_KAART; volatile int fps = 30; volatile int tussen_actief = 0;
namespace {
uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); std::atomic_thread_fence(std::memory_order_release); memcpy(vm_base + a, &v, 4); }

/* ---- een stap over het hele beeld ---- */
const char* const VS =
"struct VSInput { float4 a0:ATTR0; float4 a1:ATTR1; };\n"
"struct VSOutput { float4 pos:SV_Position; float4 t0:TEXCOORD0; };\n"
"VSOutput main(VSInput input) { VSOutput Out; Out.pos = input.a0; Out.t0 = input.a1; return Out; }\n";
#define KOP \
"Texture2D rsx_tex0 : register(t0);\n" \
"SamplerState rsx_samp[16] : register(s0);\n" \
"struct PSInput { float4 position:SV_POSITION; float4 t0:TEXCOORD0; };\n"

/* Randverzachting op helderheid: zoek de rand, loop er naar beide kanten langs tot hij ophoudt en
 * schuif het punt zo ver over de rand als bij zijn plek op die trede hoort (de FXAA-aanpak). */
const char* const PS_AA = KOP
"float H(float3 k) { return sqrt(max(dot(k, float3(0.299, 0.587, 0.114)), 0.0)); }   /* op het oog: donkere randen tellen ook */\n"
"float L(float2 p) { return H(rsx_tex0.SampleLevel(rsx_samp[0], p, 0.0).rgb); }\n"
"float4 main(PSInput input) : SV_TARGET {\n"
"    float2 uv = input.t0.xy; uint w, h; rsx_tex0.GetDimensions(w, h); float2 px = 1.0 / float2(w, h);\n"
"    float4 m4 = rsx_tex0.SampleLevel(rsx_samp[0], uv, 0.0); float M = H(m4.rgb);\n"
"    float N = L(uv + float2(0, -px.y)), S = L(uv + float2(0, px.y)), W = L(uv + float2(-px.x, 0)), E = L(uv + float2(px.x, 0));\n"
"    float hi = max(M, max(max(N, S), max(W, E))), lo = min(M, min(min(N, S), min(W, E))), bereik = hi - lo;\n"
"    if (bereik < max(0.035, hi * 0.1)) return m4;\n"
"    float NW = L(uv - px), SE = L(uv + px), NE = L(uv + float2(px.x, -px.y)), SW = L(uv + float2(-px.x, px.y));\n"
"    float hor = abs(NW + SW - 2.0 * W) + 2.0 * abs(N + S - 2.0 * M) + abs(NE + SE - 2.0 * E);\n"
"    float ver = abs(NW + NE - 2.0 * N) + 2.0 * abs(W + E - 2.0 * M) + abs(SW + SE - 2.0 * S);\n"
"    bool isH = hor >= ver; float a = isH ? N : W, b = isH ? S : E; float ga = abs(a - M), gb = abs(b - M);\n"
"    float st = isH ? px.y : px.x; float rand; if (ga >= gb) { st = -st; rand = 0.5 * (a + M); } else rand = 0.5 * (b + M);\n"
"    float drempel = 0.25 * max(ga, gb);\n"
"    float2 p = uv; if (isH) p.y += st * 0.5; else p.x += st * 0.5;\n"
"    float2 langs = isH ? float2(px.x, 0) : float2(0, px.y);\n"
"    float2 p1 = p - langs, p2 = p + langs; float d1 = L(p1) - rand, d2 = L(p2) - rand;\n"
"    bool k1 = abs(d1) >= drempel, k2 = abs(d2) >= drempel;\n"
"    [loop] for (int i = 0; i < 12 && !(k1 && k2); i++) {\n"
"        float q = i < 4 ? 1.0 : (i < 8 ? 2.0 : 4.0);\n"
"        if (!k1) { p1 -= langs * q; d1 = L(p1) - rand; k1 = abs(d1) >= drempel; }\n"
"        if (!k2) { p2 += langs * q; d2 = L(p2) - rand; k2 = abs(d2) >= drempel; }\n"
"    }\n"
"    float a1 = isH ? uv.x - p1.x : uv.y - p1.y, a2 = isH ? p2.x - uv.x : p2.y - uv.y;\n"
"    bool dicht1 = a1 < a2; float af = min(a1, a2), len = a1 + a2; bool mLaag = M < rand;\n"
"    bool goed = ((dicht1 ? d1 : d2) < 0.0) != mLaag; float schuif = goed ? 0.5 - af / len : 0.0;\n"
"    float gem = (2.0 * (N + S + W + E) + NW + NE + SW + SE) / 12.0;\n"
"    float sub = saturate(abs(gem - M) / bereik); sub = sub * sub * (3.0 - 2.0 * sub); schuif = max(schuif, sub * sub * 0.6);\n"
"    float2 uit = uv; if (isH) uit.y += schuif * st; else uit.x += schuif * st;\n"
"    return float4(rsx_tex0.SampleLevel(rsx_samp[0], uit, 0.0).rgb, m4.a);\n"
"}\n";
const char* const PS_KOPIE = KOP
"float4 main(PSInput input) : SV_TARGET { return rsx_tex0.SampleLevel(rsx_samp[0], input.t0.xy, 0.0); }\n";

uint32_t pijp(const rsx_draw_backend* B, const char* ps, uint32_t fmt)
{
    rsx_be_render_state rs; memset(&rs, 0, sizeof rs);
    rs.alpha_func = 0x207; rs.depth_func = 0x207; rs.color_mask = 0x01010101; rs.eq_rgb = rs.eq_a = 0x8006;
    rs.cull_face = 0x405; rs.front_face = 0x901; rs.sf_rgb = rs.sf_a = 1;
    rs.s_func = rs.bs_func = 0x207; rs.s_fail = rs.s_zfail = rs.s_zpass = rs.bs_fail = rs.bs_zfail = rs.bs_zpass = 0x1E00;
    rsx_vertex_layout_plan l; memset(&l, 0, sizeof l); memset(l.slot_by_attr, -1, sizeof l.slot_by_attr);
    l.mask = 3; l.stride = 32; l.count = 2; for (int i = 0; i < 2; i++) { l.attrs[i] = (u8)i; l.slot_by_attr[i] = (s8)i; }
    return B->pipeline_create(B->user, VS, ps, &rs, &l, 32, (rsx_be_format)fmt, 1);
}
void stap(const rsx_draw_backend* B, uint32_t doel, uint32_t w, uint32_t h, uint32_t pijplijn, const uint32_t* tex, int n, const float* cst, uint32_t cst_n)
{
    static float nul[(512 + 8) * 4]; static const float fnul[64] = {};
    static const float v[3][8] = { { -1, 1, .5f, 1, 0, 0, 0, 0 }, { 3, 1, .5f, 1, 2, 0, 0, 0 }, { -1, -3, .5f, 1, 0, 2, 0, 0 } };
    static const uint32_t ix[3] = { 0, 1, 2 };
    B->bind_targets(B->user, &doel, 1, 0);
    if (B->draw_class) B->draw_class(B->user, RSX_BE_DRAW_NO_DEPTH);
    B->bind_pipeline(B->user, pijplijn);
    B->bind_vs_constants(B->user, nul, sizeof nul);
    if (cst) B->bind_ps_constants(B->user, cst, cst_n); else B->bind_ps_constants(B->user, fnul, sizeof fnul);
    u32 t[RSX_BE_MAX_TEXTURES] = {}; rsx_be_sampler_desc sd[RSX_BE_MAX_TEXTURES]; memset(sd, 0, sizeof sd);
    for (int i = 0; i < n; i++) { t[i] = tex[i]; sd[i].min_linear = sd[i].mag_linear = 1; sd[i].wrap_s = sd[i].wrap_t = sd[i].wrap_r = 3; }
    B->bind_textures(B->user, t, sd, (1u << n) - 1);
    u32 vt[RSX_BE_MAX_VERTEX_TEXTURES] = {}; rsx_be_sampler_desc vs[RSX_BE_MAX_VERTEX_TEXTURES]; memset(vs, 0, sizeof vs);
    B->bind_vertex_textures(B->user, vt, vs, 0);
    B->set_viewport(B->user, 0, 0, (float)w, (float)h); B->set_scissor(B->user, 0, 0, w, h);
    B->set_stencil_ref(B->user, 0); if (B->set_depth_bias) B->set_depth_bias(B->user, 0, 0, 24);
    B->draw(B->user, RSX_TOPOLOGY_TRIANGLES, v, 3, 32, ix, 3);
}

/* ---- tussenbeelden: het beeld halverwege twee spelbeelden ----
 * De videokaart zoekt per blokje waar het tussen beeld A en B heen is geschoven, van grof (40x23) naar
 * fijn (320x180), en telkens gezien vanuit het tussenbeeld zelf: A een halve stap terug, B een halve vooruit. */
#define KOP3 \
"Texture2D rsx_tex0 : register(t0); Texture2D rsx_tex1 : register(t1); Texture2D rsx_tex2 : register(t2);\n" \
"SamplerState rsx_samp[16] : register(s0);\n" \
"cbuffer PSConstants : register(b1) { float4 c[4]; };\n" \
"struct PSInput { float4 position:SV_POSITION; float4 t0:TEXCOORD0; };\n"
const char* const PS_KLEIN = KOP3
"float4 main(PSInput input) : SV_TARGET { float2 uv = input.t0.xy, d = c[0].xy * 0.25;\n"
"    return 0.25 * (rsx_tex0.SampleLevel(rsx_samp[0], uv + float2(-d.x, -d.y), 0.0) + rsx_tex0.SampleLevel(rsx_samp[0], uv + float2(d.x, -d.y), 0.0)\n"
"                 + rsx_tex0.SampleLevel(rsx_samp[0], uv + float2(-d.x, d.y), 0.0) + rsx_tex0.SampleLevel(rsx_samp[0], uv + float2(d.x, d.y), 0.0)); }\n";
/* c[0] = 1/maat, 1 = grofste laag, straf; uit: stap in beeldmaten (x, y), kosten */
const char* const PS_ZOEK = KOP3
"static float2 px;\n"
"float kost(float2 p, float2 v) {\n"
"    float s = 0.0; float2 a = p - v * 0.5, b = p + v * 0.5;\n"
"    [unroll] for (int y = -2; y <= 2; y++) [unroll] for (int x = -2; x <= 2; x++) {\n"
"        float2 o = float2(x, y) * px;\n"
"        float3 d = abs(rsx_tex0.SampleLevel(rsx_samp[0], a + o, 0.0).rgb - rsx_tex1.SampleLevel(rsx_samp[1], b + o, 0.0).rgb);\n"
"        s += (d.r + d.g + d.b);\n"
"    }\n"
"    return s / 75.0;\n"
"}\n"
"float4 main(PSInput input) : SV_TARGET {\n"
"    float2 p = input.t0.xy; px = c[0].xy; float2 best = float2(0, 0); float straf = c[0].w;\n"
"    float k0 = kost(p, best) - 0.0015, kb = k0;\n"
"    if (c[0].z > 0.5) {\n"
"        [loop] for (int j = -4; j <= 4; j++) [loop] for (int i = -5; i <= 5; i++) {\n"
"            float2 v = float2(i, j) * px; float k = kost(p, v) + straf * length(float2(i, j)); if (k < kb) { kb = k; best = v; } }\n"
"    } else {\n"
"        uint gw, gh; rsx_tex2.GetDimensions(gw, gh); float2 g = 1.0 / float2(gw, gh);\n"
"        float2 mid = rsx_tex2.SampleLevel(rsx_samp[2], p, 0.0).xy;\n"
"        [loop] for (int i = 0; i < 9; i++) {\n"
"            float2 o = float2(i % 3 - 1, i / 3 - 1); float2 v = rsx_tex2.SampleLevel(rsx_samp[2], p + o * g, 0.0).xy;\n"
"            float k = kost(p, v) + straf * length((v - mid) / px); if (k < kb) { kb = k; best = v; } }\n"
"        float2 start = best;\n"
"        [loop] for (int m = 0; m < 9; m++) { if (m == 4) continue;\n"
"            float2 v = start + float2(m % 3 - 1, m / 3 - 1) * px; float k = kost(p, v) + straf * length((v - mid) / px); if (k < kb) { kb = k; best = v; } }\n"
"        start = best;\n"
"        [loop] for (int n = 0; n < 9; n++) { if (n == 4) continue;\n"
"            float2 v = start + float2(n % 3 - 1, n / 3 - 1) * px * 0.4; float k = kost(p, v) + straf * length((v - mid) / px); if (k < kb) { kb = k; best = v; } }\n"
"    }\n"
"    return float4(best, kb, 1.0);\n"
"}\n";
/* Een punt: hoe slecht past het hele beeld? Bij een beeldwissel is er niets tussen te zetten. */
const char* const PS_KNIP = KOP3
"float4 main(PSInput input) : SV_TARGET {\n"
"    float s = 0.0; [loop] for (int j = 0; j < 9; j++) [loop] for (int i = 0; i < 16; i++) s += max(0.0, rsx_tex0.SampleLevel(rsx_samp[0], float2((i + 0.5) / 16.0, (j + 0.5) / 9.0), 0.0).z);\n"
"    s /= 144.0; return float4(s, saturate((s - 0.035) / 0.02), 0.0, 1.0);\n"
"}\n";
/* t0 = A, t1 = B, t2 = stappen, t3 = knip */
const char* const PS_MAAK = KOP3
"Texture2D rsx_tex3 : register(t3);\n"
"static float2 px;\n"
"float3 A(float2 p) { return rsx_tex0.SampleLevel(rsx_samp[0], p, 0.0).rgb; }\n"
"float3 B(float2 p) { return rsx_tex1.SampleLevel(rsx_samp[1], p, 0.0).rgb; }\n"
"float w3(float3 d) { d = abs(d); return d.r + d.g + d.b; }\n"
"float kost(float2 p, float2 v) {\n"
"    float2 a = p - v * 0.5, b = p + v * 0.5, x = float2(px.x, 0), y = float2(0, px.y);\n"
"    return (w3(A(a) - B(b)) + w3(A(a - x * 1.5 - y * 0.5) - B(b - x * 1.5 - y * 0.5)) + w3(A(a + x * 1.5 + y * 0.5) - B(b + x * 1.5 + y * 0.5))\n"
"          + w3(A(a + x * 0.5 - y * 1.5) - B(b + x * 0.5 - y * 1.5)) + w3(A(a - x * 0.5 + y * 1.5) - B(b - x * 0.5 + y * 1.5))) / 15.0;\n"
"}\n"
"float4 main(PSInput input) : SV_TARGET {\n"
"    float2 p = input.t0.xy; px = c[0].xy; float knip = rsx_tex3.SampleLevel(rsx_samp[3], float2(0.5, 0.5), 0.0).y;\n"
"    float3 b0 = B(p); if (knip >= 1.0) return float4(b0, 1.0);\n"
"    float k0 = kost(p, float2(0, 0)); if (k0 < 0.004) return float4(lerp(A(p), b0, 0.5), 1.0);\n"
"    uint gw, gh; rsx_tex2.GetDimensions(gw, gh); float2 g = 1.0 / float2(gw, gh);\n"
"    float2 vs[6]; float ks[6]; vs[0] = float2(0, 0); ks[0] = k0 - 0.003; float kb = ks[0];\n"
"    vs[1] = rsx_tex2.SampleLevel(rsx_samp[2], p, 0.0).xy; ks[1] = kost(p, vs[1]); kb = min(kb, ks[1]);\n"
"    [loop] for (int i = 0; i < 4; i++) {\n"
"        float2 o = float2(i & 1 ? 1.0 : -1.0, i & 2 ? 1.0 : -1.0) * 1.6;\n"
"        vs[i + 2] = rsx_tex2.SampleLevel(rsx_samp[2], p + o * g, 0.0).xy; ks[i + 2] = kost(p, vs[i + 2]) + 0.001; kb = min(kb, ks[i + 2]); }\n"
"    float3 m = float3(0, 0, 0); float W = 0.0; float scherp = 1.0 / (0.008 + 0.25 * max(kb, 0.0));\n"
"    [loop] for (int n = 0; n < 6; n++) { float w = exp((kb - ks[n]) * scherp); m += w * (A(p - vs[n] * 0.5) + B(p + vs[n] * 0.5)); W += 2.0 * w; }\n"
"    return float4(lerp(m / W, b0, knip), 1.0);\n"
"}\n";

constexpr int LAGEN = 5;
const uint32_t LW[LAGEN] = { 640, 320, 160, 80, 40 }, LH[LAGEN] = { 360, 180, 90, 45, 23 };
struct Tussen {
    uint32_t w = 0, h = 0, fmt = 0, hist[2] = {}, pyr[2][LAGEN] = {}, stroom[LAGEN] = {}, knip = 0, uit = 0;
    uint32_t p_kopie = 0, p_klein = 0, p_zoek = 0, p_knip = 0, p_maak = 0; bool kapot = false; int vol = 0, k = 0;
} T;
bool klaarzetten(const rsx_draw_backend* B, uint32_t w, uint32_t h, uint32_t fmt)
{
    if (T.kapot) return false;
    if (T.uit && T.w == w && T.h == h && T.fmt == fmt) return true;
    auto weg = [&](uint32_t& x) { if (x) B->color_target_release(B->user, x); x = 0; };
    weg(T.hist[0]); weg(T.hist[1]); weg(T.uit);
    auto maak = [&](uint32_t W, uint32_t H, uint32_t f, bool vast) { g_rsx_target_fixed = vast; const uint32_t x = B->color_target_create(B->user, (rsx_be_format)f, W, H, nullptr, 0); g_rsx_target_fixed = 0; return x; };
    if (B->target_class) B->target_class(B->user, 0);
    if (!T.p_zoek) {
        T.p_klein = pijp(B, PS_KLEIN, RSX_BE_FMT_R8G8B8A8); T.p_zoek = pijp(B, PS_ZOEK, RSX_BE_FMT_R16G16B16A16F); T.p_knip = pijp(B, PS_KNIP, RSX_BE_FMT_R16G16B16A16F);
        for (int i = 0; i < LAGEN; i++) { T.pyr[0][i] = maak(LW[i], LH[i], RSX_BE_FMT_R8G8B8A8, true); T.pyr[1][i] = maak(LW[i], LH[i], RSX_BE_FMT_R8G8B8A8, true); if (i) T.stroom[i] = maak(LW[i], LH[i], RSX_BE_FMT_R16G16B16A16F, true); }
        T.knip = maak(1, 1, RSX_BE_FMT_R16G16B16A16F, true);
    }
    if (!T.p_maak || T.fmt != fmt) { T.p_maak = pijp(B, PS_MAAK, fmt); T.p_kopie = pijp(B, PS_KOPIE, fmt); }
    T.hist[0] = maak(w, h, fmt, false); T.hist[1] = maak(w, h, fmt, false); T.uit = maak(w, h, fmt, false);
    T.w = w; T.h = h; T.fmt = fmt; T.vol = 0;
    if (!T.uit || !T.p_maak || !T.p_zoek || !T.knip || !T.p_klein || !T.p_knip) { T.kapot = true; fprintf(stderr, "[beeld] tussenbeelden kunnen niet op deze videokaart\n"); return false; }
    return true;
}
void verklein(const rsx_draw_backend* B, uint32_t bron, int k)
{
    for (int i = 0; i < LAGEN; i++) {
        const uint32_t t = i ? T.pyr[k][i - 1] : bron; const float cst[16] = { 1.0f / LW[i], 1.0f / LH[i] };
        stap(B, T.pyr[k][i], LW[i], LH[i], T.p_klein, &t, 1, cst, sizeof cst);
    }
}
void maak_tussen(const rsx_draw_backend* B, uint32_t a, uint32_t b, int ka)
{
    for (int i = LAGEN - 1; i >= 1; i--) {
        const bool grof = i == LAGEN - 1; const uint32_t t[3] = { T.pyr[ka][i], T.pyr[ka ^ 1][i], grof ? T.pyr[ka][i] : T.stroom[i + 1] };
        const float cst[16] = { 1.0f / LW[i], 1.0f / LH[i], grof ? 1.0f : 0.0f, grof ? 0.0006f : 0.0004f };
        stap(B, T.stroom[i], LW[i], LH[i], T.p_zoek, t, 3, cst, sizeof cst);
    }
    stap(B, T.knip, 1, 1, T.p_knip, &T.stroom[1], 1, nullptr, 0);
    const uint32_t t[4] = { a, b, T.stroom[1], T.knip }; const float cst[16] = { 1.0f / 1280, 1.0f / 720 };
    stap(B, T.uit, T.w, T.h, T.p_maak, t, 4, cst, sizeof cst);
}
#ifndef _WIN32
bool lees_ppm(const char* n, std::vector<uint8_t>& p, uint32_t w, uint32_t h)
{
    FILE* f = fopen(n, "rb"); unsigned a, b; if (!f) return false; std::vector<uint8_t> r((size_t)w * h * 3);
    const bool ok = fscanf(f, "P6 %u %u 255", &a, &b) == 2 && a == w && b == h && fgetc(f) != EOF && fread(r.data(), 1, r.size(), f) == r.size(); fclose(f);
    p.assign((size_t)w * h * 4, 255); for (size_t i = 0; i < (size_t)w * h; i++) memcpy(&p[i * 4], &r[i * 3], 3); return ok;
}
void schrijf_ppm(const rsx_draw_backend* B, uint32_t s, uint32_t w, uint32_t h, const char* n)
{
    std::vector<uint8_t> p((size_t)w * h * 4), r((size_t)w * h * 3); if (B->submit_and_wait) B->submit_and_wait(B->user, RSX_BE_FLUSH_GUEST_REFERENCE);
    B->readback(B->user, s, 0, 0, w, h, p.data(), w * 4); for (size_t i = 0; i < (size_t)w * h; i++) memcpy(&r[i * 3], &p[i * 4], 3);
    if (FILE* f = fopen(n, "wb")) { fprintf(f, "P6\n%u %u\n255\n", w, h); fwrite(r.data(), 1, r.size(), f); fclose(f); }
}
/* /tmp/film: "<spelbeelden> <bestand.mp4>": neemt op zoals het op de pc te zien is, 60 beelden/s met tussenbeelden. */
FILE* g_film; int g_filmn; float g_films = 1;
void film_beeld(const rsx_draw_backend* B, uint32_t s, uint32_t w, uint32_t h)
{
    static std::vector<uint8_t> p; p.resize((size_t)w * h * 4); if (B->submit_and_wait) B->submit_and_wait(B->user, RSX_BE_FLUSH_GUEST_REFERENCE);
    g_rsx_readback_host = 1; B->readback(B->user, s, 0, 0, w, h, p.data(), w * 4); g_rsx_readback_host = 0; fwrite(p.data(), 1, p.size(), g_film);
}
void film_begin(uint32_t w, uint32_t h)
{
    if (g_film) return; { const char* e = getenv("RSX_SCALE"); g_films = e ? (float)atof(e) : 1; w = (uint32_t)(w * g_films); h = (uint32_t)(h * g_films); } FILE* f = fopen("/tmp/film", "r"); if (!f) return; char n[300]; int k = 0; const bool ok = fscanf(f, "%d %299s", &k, n) == 2; fclose(f); remove("/tmp/film"); if (!ok) return;
    char c[900]; snprintf(c, sizeof c, "LD_PRELOAD= ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgba -s %ux%u -r 60 -i - -vf format=yuv420p -c:v libx264 -preset ultrafast -crf 12 %s.deel.mp4 && mv %s.deel.mp4 %s", w, h, n, n, n);
    g_film = popen(c, "w"); g_filmn = k; T.vol = 0;
}
void proef(const rsx_draw_backend* B, uint32_t surf, uint32_t w, uint32_t h, uint32_t fmt)
{
    film_begin(w, h);
    static int opn, nr; if (FILE* f = fopen("/tmp/opn", "r")) { if (fscanf(f, "%d", &opn) != 1) opn = 0; fclose(f); remove("/tmp/opn"); nr = 0; }
    if (opn > 0) { opn--; char n[64]; snprintf(n, sizeof n, "/tmp/rec/%04d.ppm", nr++); schrijf_ppm(B, surf, w, h, n); }
    FILE* f = fopen("/tmp/tb", "r"); if (!f) return; char a[200], b[200], u[200];
    if (klaarzetten(B, w, h, fmt)) {   /* varianten van de shaders uit een bestand proberen */
        auto lees = [&](const char* n, uint32_t& p, uint32_t f2) { FILE* q = fopen(n, "r"); if (!q) return; std::string s; char r[4096]; size_t m; while ((m = fread(r, 1, sizeof r, q)) > 0) s.append(r, m); fclose(q); remove(n);
            const uint32_t v = pijp(B, s.c_str(), f2); fprintf(stderr, "[proef] %s -> %u\n", n, v); if (v) p = v; };
        lees("/tmp/ps_maak.hlsl", T.p_maak, fmt); lees("/tmp/ps_zoek.hlsl", T.p_zoek, RSX_BE_FMT_R16G16B16A16F); }
    if (klaarzetten(B, w, h, fmt)) while (fscanf(f, "%199s %199s %199s", a, b, u) == 3) {
        std::vector<uint8_t> pa, pb; if (!lees_ppm(a, pa, w, h) || !lees_ppm(b, pb, w, h)) continue;
        uint32_t t[2]; for (int i = 0; i < 2; i++) { t[i] = B->texture_create(B->user, RSX_BE_FMT_R8G8B8A8, w, h, 1, 1, 0xAAE4, 0xA5); B->texture_upload(B->user, t[i], 0, 0, w, h, i ? pb.data() : pa.data(), w * 4, h); }
        verklein(B, t[0], 0); verklein(B, t[1], 1); maak_tussen(B, t[0], t[1], 0); schrijf_ppm(B, T.uit, w, h, u); T.vol = 0;
        for (int i = 0; i < 2; i++) B->texture_release(B->user, t[i]);
    }
    fclose(f); remove("/tmp/tb"); fclose(fopen("/tmp/tbklaar", "w"));
}
#endif
double verversing()   /* Hz van het scherm */
{
    static double hz; static double wanneer; const double t = rsx_present_clock(); if (hz > 0 && t < wanneer) return hz; wanneer = t + 5; hz = 60;
#ifdef _WIN32
    DEVMODEW dm; memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm; if (EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 23) hz = dm.dmDisplayFrequency;
#endif
    return hz;
}
}

uint32_t maak_pijp(const rsx_draw_backend* B, const char* ps, uint32_t fmt) { return pijp(B, ps, fmt); }
void doe_stap(const rsx_draw_backend* B, uint32_t doel, uint32_t w, uint32_t h, uint32_t p, const uint32_t* tex, int n, const float* cst, uint32_t cn) { stap(B, doel, w, h, p, tex, n, cst, cn); }

/* ---- instellingen ---- */
static const struct { const char* naam; const char* tekst; float schaal; } MATEN[] = {
    { "720p", "1280 x 720 (PS3)", 1 }, { "1080p", "1920 x 1080", 1.5f }, { "1440p", "2560 x 1440", 2 }, { "2160p", "3840 x 2160 (4K)", 3 } };
static int g_maat; static bool g_vol, g_gewijzigd;
static void zet_env(const char* n, const std::string& v)
{
#ifdef _WIN32
    _putenv_s(n, v.c_str());
#else
    setenv(n, v.c_str(), 1);
#endif
}
static void zet_schaal() { char b[16]; snprintf(b, sizeof b, "%.2f", MATEN[g_maat].schaal); zet_env("RSX_SCALE", b); }
void instellingen()
{
    taal::begin();
    if (const char* e = getenv("LICHT")) licht::stand = !strcmp(e, "ultra") ? 2 : !strcmp(e, "uit") ? 0 : 1;
    licht::start();
    if (const char* e = getenv("RANDEN")) aa = !strcmp(e, "processor") ? AA_SPU : !strcmp(e, "uit") ? AA_UIT : AA_KAART;
    if (const char* e = getenv("BEELDEN")) fps = atoi(e) >= 50 ? 60 : 30;
    if (const char* e = getenv("RESOLUTIE")) { for (int i = 0; i < 4; i++) if (!strncmp(e, MATEN[i].naam, 4)) g_maat = i; if (!getenv("RSX_SCALE")) zet_schaal(); }
    const char* d = getenv("RSX_DISPLAY"); g_vol = d && (!strcmp(d, "borderless") || !strcmp(d, "fullscreen"));
    fprintf(stderr, "[beeld] resolutie %s, %d beelden/s, randen %s, %s\n", MATEN[g_maat].tekst, (int)fps, aa == AA_SPU ? "processor" : aa == AA_UIT ? "uit" : "videokaart", g_vol ? "volledig scherm" : "venster");
#ifdef _WIN32
    texpak::begin();
#endif
}
void licht_veranderd() { g_gewijzigd = true; }
void texturen_wissel() { texpak::zet(!texpak::aan); g_gewijzigd = true; }
const char* maat_tekst() { return MATEN[g_maat].tekst; }
void maat_stap(int d) { const int n = std::max(0, std::min(3, g_maat + d)); if (n == g_maat) return; g_maat = n; zet_schaal(); g_gewijzigd = true; g_rsx_display_reload = 1; }
bool volledig() { return g_vol; }
void volledig_wissel() { g_vol = !g_vol; zet_env("RSX_DISPLAY", g_vol ? "borderless" : "windowed"); g_gewijzigd = true; g_rsx_display_reload = 1; }
void fps_wissel() { fps = fps >= 50 ? 30 : 60; g_gewijzigd = true; }
void aa_stap(int d) { aa = (aa + (d > 0 ? 1 : 2)) % 3; g_gewijzigd = true; }
void bewaar()
{
    if (!g_gewijzigd) return;
    g_gewijzigd = false;
    ini_schrijf({ { "LICHT", licht::stand > 1 ? "ultra" : licht::stand ? "mooi" : "uit" }, { "TEXTUREN", texpak::aan ? "hd" : "ps3" }, { "RESOLUTIE", MATEN[g_maat].naam }, { "BEELDEN", fps >= 50 ? "60" : "30" }, { "RANDEN", aa == AA_SPU ? "processor" : aa == AA_UIT ? "uit" : "videokaart" }, { "RSX_DISPLAY", g_vol ? "borderless" : "windowed" } });
}
void ini_schrijf(const std::vector<std::pair<std::string, std::string>>& w)
{
    std::string pad = "Puppeteer.ini";
#ifdef _WIN32
    char b[MAX_PATH]; const DWORD n = GetModuleFileNameA(NULL, b, sizeof b); if (n && n < sizeof b) { pad.assign(b, n); pad = pad.substr(0, pad.find_last_of('\\') + 1) + "Puppeteer.ini"; }
#endif
    std::vector<std::string> r; if (FILE* f = fopen(pad.c_str(), "r")) { char l[1024]; while (fgets(l, sizeof l, f)) { std::string s(l); while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back(); r.push_back(s); } fclose(f); }
    for (auto& k : w) {
        const std::string v = k.first + "=" + k.second; bool gevonden = false;
        for (int ronde = 0; ronde < 2 && !gevonden; ronde++) for (auto& s : r) if (s.compare(0, k.first.size() + 1 + ronde, (ronde ? "#" : "") + k.first + "=") == 0) { s = v; gevonden = true; break; }
        if (!gevonden) r.push_back(v);
    }
    if (FILE* f = fopen(pad.c_str(), "w")) { for (auto& s : r) fprintf(f, "%s\n", s.c_str()); fclose(f); }
}

/* Net voor het spel een beeld toont: eerst het tussenbeeld, het echte beeld volgt een halve beeldtijd later. */
void voor_tonen(const rsx_draw_backend* B, uint32_t surf, uint32_t w, uint32_t h, uint32_t fmt)
{
    texpak::beeld(); licht::vooraf(B, fmt);
#ifndef _WIN32
    { static bool eerst; if (!eerst) { eerst = true; texpak::begin(); } }
    proef(B, surf, w, h, fmt);
#endif
    static double vorig, duur = 1.0 / 30; const double t = rsx_present_clock(), d = t - vorig; vorig = t;
    if (d > 0.01 && d < 0.2) duur += (d - duur) * 0.15;
    const double hz = verversing();
    static const bool test = getenv("PUPPETEER_TUSSENTEST") != nullptr;
    const bool aan = fps >= 50 && duur > 0.024 && duur < 0.09 && hz * duur > 1.8 && !studio::vang;   /* in de studio draait een model te snel rond voor tussenbeelden */
#ifndef _WIN32
    if (g_film && klaarzetten(B, w, h, fmt)) {
        const int k = T.k ^= 1; verklein(B, surf, k);
        if (T.vol) { maak_tussen(B, T.hist[k ^ 1], surf, k ^ 1); film_beeld(B, T.uit, (uint32_t)(w * g_films), (uint32_t)(h * g_films)); }
        film_beeld(B, surf, (uint32_t)(w * g_films), (uint32_t)(h * g_films)); stap(B, T.hist[k], w, h, T.p_kopie, &surf, 1, nullptr, 0); T.vol = 1;
        if (--g_filmn <= 0) { pclose(g_film); g_film = nullptr; T.vol = 0; }
        return;
    }
#endif
    if (!aan || w < 640 || !klaarzetten(B, w, h, fmt)) { if (tussen_actief) { tussen_actief = 0; rsx_present_pair(0); } T.vol = 0; return; }
    const int k = T.k ^= 1; verklein(B, surf, k);
    if (T.vol && (d < 0.15 || test)) {
        maak_tussen(B, T.hist[k ^ 1], surf, k ^ 1);
        if (!tussen_actief) { tussen_actief = 1; rsx_present_pair(1); static int n; if (n++ < 5) fprintf(stderr, "[beeld] tussenbeelden aan (scherm %.0f Hz, spelbeeld %.1f ms)\n", hz, duur * 1e3); }
        rsx_present_due(0); B->present(B->user, T.uit);
        /* Op een scherm van ongeveer 60 Hz volgt het echte beeld gewoon op de volgende verversing. */
        rsx_present_due(hz * duur * 0.5 < 1.4 ? 0 : t + std::min(duur, 0.066) * 0.5);
    }
    stap(B, T.hist[k], w, h, T.p_kopie, &surf, 1, nullptr, 0); T.vol = 1;
}

namespace {
/* ---- het beeld dat het spel naar de SPU's stuurt ---- */
std::atomic<uint32_t> g_klaar{0};   /* adres van het beeld dat de videokaart al gedaan heeft */
uint32_t naar_spu(const rsx_draw_backend* B, uint32_t surface, uint32_t w, uint32_t h, uint32_t fmt, uint32_t ea)
{
    static uint32_t doel, dw, dh, df, p_aa, p_kopie; static bool kapot;
    if (aa == AA_SPU || kapot) return 0;
    if (doel && (dw != w || dh != h || df != fmt)) { B->color_target_release(B->user, doel); doel = 0; }
    if (!doel) { doel = B->color_target_create(B->user, (rsx_be_format)fmt, w, h, nullptr, 0); dw = w; dh = h; }
    if (df != fmt || !p_aa) { p_aa = pijp(B, PS_AA, fmt); p_kopie = pijp(B, PS_KOPIE, fmt); df = fmt; }
    if (!doel || !p_aa || !p_kopie) { kapot = true; fprintf(stderr, "[beeld] randverzachting op de videokaart kan niet (%u %u %u): terug naar de processor\n", doel, p_aa, p_kopie); return 0; }
    surface = licht::doe(B, surface, w, h, fmt);
    stap(B, doel, w, h, aa == AA_UIT ? p_kopie : p_aa, &surface, 1, nullptr, 0);
    g_klaar = ea;
    static bool gezegd; if (!gezegd) { gezegd = true; fprintf(stderr, "[beeld] randverzachting op de videokaart (%ux%u, adres %08X)\n", w, h, ea); }
    return doel;
}
struct Zet { Zet() { g_rsx_guest_copy = naar_spu;
#ifndef _WIN32
    instellingen();   /* in Windows na het lezen van Puppeteer.ini (windows_start.h) */
#endif
} } g_zet;
}
}

/* edgeMlaaStart(ctx): seint de SPU-taken. Is het beeld al gedaan, dan meteen het klaar-sein geven. */
void func_005E3C1C(ppu_context* c)
{
    using namespace beeld;
    const uint32_t ctx = (uint32_t)c->gpr[3], pr = rd32(ctx + 0x14), in = rd32(pr + 0xC), uit = rd32(pr + 0x10);
    static int n;
    if (n < 6 || getenv("MLAA_LOG")) { n++;
        fprintf(stderr, "[mlaa] in %08X uit %08X maat %08X stap/vlag %08X waarde %u label %08X=%08X klaar %08X=%08X taken %u\n", in, uit, rd32(pr + 0x1C), rd32(pr + 0x20),
                rd32(pr), rd32(pr + 4), rd32(pr + 4) ? rd32(rd32(pr + 4)) : 0, rd32(pr + 8), rd32(rd32(pr + 8)), rd32(ctx)); }
    uint32_t v = in;
    if (g_klaar.compare_exchange_strong(v, 0)) {
        g_rsx_guest_copy_out = uit;
        if (rd32(pr + 4)) wr32(rd32(pr + 4), rd32(pr));
        wr32(rd32(pr + 8), 1);
        return;
    }
    func_005E3C1C_lifted(c);
}
