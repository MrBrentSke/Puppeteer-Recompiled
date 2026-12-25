#include "dbg_ui.h"
#include "taal.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../ce/libs/font/stb_truetype.h"
#pragma GCC diagnostic pop
#include "dbg_fonts.inc"

namespace ui {
namespace {
constexpr int AW = 1024, AH = 1024;
struct Vert { float p[4], t[4], k[4]; };
struct Stap { int soort; uint32_t tex; uint32_t van, n; bool scherp; float klem[4]; };
struct Teken { float u0, v0, u1, v1, x, y, w, h, stap; };
const rsx_draw_backend* B; uint32_t S; float W, H;
std::vector<Vert> g_v; std::vector<uint32_t> g_i; std::vector<Stap> g_s;
uint32_t g_atlas, g_pijp[2]; uint32_t g_fmt = ~0u; bool g_kapot;
float g_klem[4];
Teken g_t[F_AANTAL][256]; float g_hoog[F_AANTAL];
float g_wit[2], g_cirkel[4], g_vlek[4], g_ico[I_AANTAL][4];

const char* const VS =
"struct VSInput { float4 a0:ATTR0; float4 a1:ATTR1; float4 a2:ATTR2; };\n"
"struct VSOutput { float4 pos:SV_Position; float4 col0:COLOR0; float4 t0:TEXCOORD0; };\n"
"VSOutput main(VSInput input) { VSOutput Out; Out.pos = input.a0; Out.t0 = input.a1; Out.col0 = input.a2; return Out; }\n";
const char* const PS =
"Texture2D rsx_tex0 : register(t0);\n"
"SamplerState rsx_samp[16] : register(s0);\n"
"struct PSInput { float4 position:SV_POSITION; float4 col0:COLOR0; float4 t0:TEXCOORD0; };\n"
"float4 main(PSInput input) : SV_TARGET {\n"
"    float4 c = rsx_tex0.Sample(rsx_samp[0], input.t0.xy);\n"
"    float m = input.t0.z;\n"
"    if (m > 0.5) {\n"
"        if (m < 1.5) c = float4(c.rgb, 1.0);\n"
"        else if (m < 2.5) c = float4(c.rrr, 1.0);\n"
"        else if (m < 3.5) c = float4(c.ggg, 1.0);\n"
"        else if (m < 4.5) c = float4(c.bbb, 1.0);\n"
"        else c = float4(c.aaa, 1.0);\n"
"    }\n"
"    if (input.t0.w > 0.5) { float a = c.a * input.col0.a; return float4(lerp(float3(1,1,1), input.col0.rgb, a), 1.0); }\n"
"    return c * input.col0;\n"
"}\n";

void maak_atlas()
{
    std::vector<uint8_t> a((size_t)AW * AH);
    int px = 4, py = 4, rij = 0;
    auto plek = [&](int w, int h, int& x, int& y) {
        if (px + w + 2 > AW) { px = 2; py += rij + 2; rij = 0; }
        x = px; y = py; px += w + 2; if (h > rij) rij = h;
        return y + h < AH;
    };
    static const struct { const unsigned char* d; float maat; } L[F_AANTAL] = {
        { kCinzelR, 58 }, { kCinzel, 31 }, { kJost, 23 }, { kJostB, 23 }, { kJost, 18 } };
    { int x, y; plek(8, 8, x, y); for (int j = 0; j < 8; j++) memset(&a[(size_t)(y + j) * AW + x], 255, 8); g_wit[0] = (x + 4.0f) / AW; g_wit[1] = (y + 4.0f) / AH; }
    for (int f = 0; f < F_AANTAL; f++) {
        stbtt_fontinfo fi; if (!stbtt_InitFont(&fi, L[f].d, stbtt_GetFontOffsetForIndex(L[f].d, 0))) continue;
        const float s = stbtt_ScaleForPixelHeight(&fi, L[f].maat); int asc, desc, gap;
        stbtt_GetFontVMetrics(&fi, &asc, &desc, &gap); g_hoog[f] = asc * s;
        for (int c = 32; c < 256; c++) {
            Teken& t = g_t[f][c]; int adv, lsb, x0, y0, x1, y1;
            stbtt_GetCodepointHMetrics(&fi, c, &adv, &lsb); t.stap = adv * s;
            stbtt_GetCodepointBitmapBox(&fi, c, s, s, &x0, &y0, &x1, &y1);
            const int w = x1 - x0, h = y1 - y0; if (w <= 0 || h <= 0) continue;
            int x, y; if (!plek(w, h, x, y)) continue;
            stbtt_MakeCodepointBitmap(&fi, &a[(size_t)y * AW + x], w, h, AW, s, s, c);
            t.u0 = (float)x / AW; t.v0 = (float)y / AH; t.u1 = (float)(x + w) / AW; t.v1 = (float)(y + h) / AH;
            t.x = (float)x0; t.y = asc * s + y0; t.w = (float)w; t.h = (float)h;
        }
    }
    auto vorm = [&](int n, float* uv, auto f) {
        int x, y; if (!plek(n, n, x, y)) return;
        for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
            float som = 0; for (int q = 0; q < 16; q++) som += f((i + (q % 4 + 0.5f) / 4) / n * 2 - 1, (j + (q / 4 + 0.5f) / 4) / n * 2 - 1);
            a[(size_t)(y + j) * AW + x + i] = (uint8_t)(som / 16 * 255 + 0.5f); }
        uv[0] = (float)x / AW; uv[1] = (float)y / AH; uv[2] = (float)(x + n) / AW; uv[3] = (float)(y + n) / AH;
    };
    vorm(64, g_cirkel, [](float x, float y) { return x * x + y * y < 0.94f ? 1.0f : 0.0f; });
    vorm(64, g_vlek, [](float x, float y) { const float r = fmaxf(fabsf(x), fabsf(y)); const float t = fminf(1, fmaxf(0, (1 - r) / 0.35f)); return t * t * (3 - 2 * t); });
    auto lijnst = [](float x, float y, float ax, float ay, float bx, float by, float d) {
        const float vx = bx - ax, vy = by - ay; float t = ((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy); t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float ex = x - ax - t * vx, ey = y - ay - t * vy; return ex * ex + ey * ey < d * d; };
    auto ring = [](float x, float y) { const float r = sqrtf(x * x + y * y); return r < 0.97f && r > 0.86f; };
    vorm(48, g_ico[I_KRUIS], [&](float x, float y) { return ring(x, y) || lijnst(x, y, -.4f, -.4f, .4f, .4f, .09f) || lijnst(x, y, -.4f, .4f, .4f, -.4f, .09f) ? 1.0f : 0.0f; });
    vorm(48, g_ico[I_ROND], [&](float x, float y) { const float r = sqrtf(x * x + y * y); return ring(x, y) || (r < .52f && r > .34f) ? 1.0f : 0.0f; });
    vorm(48, g_ico[I_VIERKANT], [&](float x, float y) { const float r = fmaxf(fabsf(x), fabsf(y)); return ring(x, y) || (r < .44f && r > .29f) ? 1.0f : 0.0f; });
    vorm(48, g_ico[I_DRIEHOEK], [&](float x, float y) { return ring(x, y) || lijnst(x, y, 0, -.52f, .47f, .3f, .085f) || lijnst(x, y, .47f, .3f, -.47f, .3f, .085f) || lijnst(x, y, -.47f, .3f, 0, -.52f, .085f) ? 1.0f : 0.0f; });
    std::vector<uint8_t> r((size_t)AW * AH * 4, 255);
    for (size_t i = 0; i < a.size(); i++) r[i * 4 + 3] = a[i];
    g_atlas = B->texture_create(B->user, RSX_BE_FMT_R8G8B8A8, AW, AH, 1, 1, 0xAAE4, 0xA5);
    if (g_atlas) B->texture_upload(B->user, g_atlas, 0, 0, AW, AH, r.data(), AW * 4, AH);
}

uint32_t pijp(int multi, uint32_t fmt)
{
    rsx_be_render_state rs; memset(&rs, 0, sizeof rs);
    rs.alpha_func = 0x207; rs.depth_func = 0x207; rs.color_mask = 0x01010101; rs.eq_rgb = rs.eq_a = 0x8006;
    rs.cull_face = 0x405; rs.front_face = 0x901; rs.blend_enable = 1;
    rs.s_func = rs.bs_func = 0x207; rs.s_fail = rs.s_zfail = rs.s_zpass = rs.bs_fail = rs.bs_zfail = rs.bs_zpass = 0x1E00;
    if (multi) { rs.sf_rgb = 0x306; rs.df_rgb = 0; rs.sf_a = 0; rs.df_a = 1; }
    else { rs.sf_rgb = 0x302; rs.df_rgb = 0x303; rs.sf_a = 0; rs.df_a = 1; }
    rsx_vertex_layout_plan l; memset(&l, 0, sizeof l); memset(l.slot_by_attr, -1, sizeof l.slot_by_attr);
    l.mask = 7; l.stride = 48; l.count = 3; for (int i = 0; i < 3; i++) { l.attrs[i] = (u8)i; l.slot_by_attr[i] = (s8)i; }
    return B->pipeline_create(B->user, VS, PS, &rs, &l, 48, (rsx_be_format)fmt, 1);
}

void stap(int soort, uint32_t tex, bool scherp)
{
    if (!g_s.empty()) { const Stap& l = g_s.back(); if (l.soort == soort && l.tex == tex && l.scherp == scherp && !memcmp(l.klem, g_klem, sizeof g_klem)) return; }
    Stap s{ soort, tex, (uint32_t)g_i.size(), 0, scherp, {} }; memcpy(s.klem, g_klem, sizeof g_klem); g_s.push_back(s);
}
void vier(const float (*xy)[2], const float (*uv)[2], const Kleur* k, float modus, float multi)
{
    const uint32_t b = (uint32_t)g_v.size();
    for (int i = 0; i < 4; i++) g_v.push_back({ { xy[i][0] / 640 - 1, 1 - xy[i][1] / 360, 0.5f, 1 }, { uv[i][0], uv[i][1], modus, multi }, { k[i].r, k[i].g, k[i].b, k[i].a } });
    const uint32_t q[6] = { b, b + 1, b + 2, b, b + 2, b + 3 }; g_i.insert(g_i.end(), q, q + 6); g_s.back().n += 6;
}
void blok(float x, float y, float w, float h, float u0, float v0, float u1, float v1, Kleur a, Kleur b, float modus = 0, float multi = 0)
{
    const float xy[4][2] = { { x, y }, { x + w, y }, { x + w, y + h }, { x, y + h } }, uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
    const Kleur k[4] = { a, b, b, a }; vier(xy, uv, k, modus, multi);
}
uint32_t volgend(const std::string& s, size_t& i)
{
    const uint8_t c = (uint8_t)s[i++];
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0 && i < s.size()) return ((c & 31u) << 6) | ((uint8_t)s[i++] & 63u);
    while (i < s.size() && ((uint8_t)s[i] & 0xC0) == 0x80) i++;
    return '?';
}
}

bool begin(const rsx_draw_backend* be, uint32_t surface, uint32_t w, uint32_t h, uint32_t fmt)
{
    B = be; S = surface; W = (float)w; H = (float)h;
    if (g_kapot) return false;
    if (!g_atlas) maak_atlas();
    if (g_fmt != fmt) { g_pijp[0] = pijp(0, fmt); g_pijp[1] = pijp(1, fmt); g_fmt = fmt; }
    if (!g_atlas || !g_pijp[0]) { g_kapot = true; fprintf(stderr, "[debug] menu kan niet getekend worden (atlas %u, pijp %u)\n", g_atlas, g_pijp[0]); return false; }
    g_v.clear(); g_i.clear(); g_s.clear(); klem(0, 0, 0, 0);
    return true;
}
void klem(float x, float y, float w, float h) { g_klem[0] = x; g_klem[1] = y; g_klem[2] = w; g_klem[3] = h; }
void vlak(float x, float y, float w, float h, Kleur k) { verloop(x, y, w, h, k, k); }
void verloop(float x, float y, float w, float h, Kleur l, Kleur r) { stap(0, g_atlas, false); blok(x, y, w, h, g_wit[0], g_wit[1], g_wit[0], g_wit[1], l, r); }
void rond(float x, float y, float w, float h, float s, Kleur k)
{
    stap(0, g_atlas, false); if (s * 2 > h) s = h / 2; if (s * 2 > w) s = w / 2;
    const float X[4] = { x, x + s, x + w - s, x + w }, Y[4] = { y, y + s, y + h - s, y + h }, m = (g_cirkel[0] + g_cirkel[2]) / 2, n = (g_cirkel[1] + g_cirkel[3]) / 2;
    const float U[4] = { g_cirkel[0], m, m, g_cirkel[2] }, V[4] = { g_cirkel[1], n, n, g_cirkel[3] };
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) if (X[i + 1] > X[i] && Y[j + 1] > Y[j]) blok(X[i], Y[j], X[i + 1] - X[i], Y[j + 1] - Y[j], U[i], V[j], U[i + 1], V[j + 1], k, k);
}
void rand(float x, float y, float w, float h, float d, Kleur k) { vlak(x, y, w, d, k); vlak(x, y + h - d, w, d, k); vlak(x, y + d, d, h - 2 * d, k); vlak(x + w - d, y + d, d, h - 2 * d, k); }
void vermenig(float x, float y, float w, float h, Kleur k)
{
    if (!g_pijp[1]) return;
    stap(1, g_atlas, false); const float s = h * 0.45f, m = (g_vlek[0] + g_vlek[2]) / 2;
    blok(x, y, s, h, g_vlek[0], g_vlek[1], m, g_vlek[3], k, k, 0, 1); blok(x + s, y, w - 2 * s, h, m, g_vlek[1], m, g_vlek[3], k, k, 0, 1); blok(x + w - s, y, s, h, m, g_vlek[1], g_vlek[2], g_vlek[3], k, k, 0, 1);
}
float breed(Font f, const std::string& s0, float z) { const std::string s = taal::t(s0); float b = 0; for (size_t i = 0; i < s.size();) { const uint32_t c = volgend(s, i); if (c < 256) b += g_t[f][c].stap * z; } return b; }
float tekst(Font f, float x, float y, const std::string& s0, Kleur k, Lijn l, float z)
{
    const std::string s = taal::t(s0);
    const float b = breed(f, s, z); if (l == MIDDEN) x -= b / 2; else if (l == RECHTS) x -= b;
    stap(0, g_atlas, false); float p = x;
    for (size_t i = 0; i < s.size();) {
        const uint32_t c = volgend(s, i); if (c >= 256) continue; const Teken& t = g_t[f][c];
        if (t.w > 0) blok(p + t.x * z, y + t.y * z, t.w * z, t.h * z, t.u0, t.v0, t.u1, t.v1, k, k);
        p += t.stap * z;
    }
    return b;
}
void icoon(Icoon i, float x, float y, float m, Kleur k) { stap(0, g_atlas, false); blok(x, y, m, m, g_ico[i][0], g_ico[i][1], g_ico[i][2], g_ico[i][3], k, k); }
void plaatje(uint32_t t, float x, float y, float w, float h, Kanaal k, Kleur tint, bool scherp, float u0, float v0, float u1, float v1) { stap(0, t, scherp); blok(x, y, w, h, u0, v0, u1, v1, tint, tint, (float)k); }
void lijn(float x0, float y0, float x1, float y1, float d, Kleur k)
{
    const float dx = x1 - x0, dy = y1 - y0, n = sqrtf(dx * dx + dy * dy); if (n < 1e-3f) return;
    const float ox = -dy / n * d / 2, oy = dx / n * d / 2; stap(0, g_atlas, false);
    const float xy[4][2] = { { x0 + ox, y0 + oy }, { x1 + ox, y1 + oy }, { x1 - ox, y1 - oy }, { x0 - ox, y0 - oy } }, uv[4][2] = { { g_wit[0], g_wit[1] }, { g_wit[0], g_wit[1] }, { g_wit[0], g_wit[1] }, { g_wit[0], g_wit[1] } };
    const Kleur kk[4] = { k, k, k, k }; vier(xy, uv, kk, 0, 0);
}
void eind()
{
    if (g_s.empty()) return;
    static float nul[(512 + 8) * 4]; static const float fnul[8] = {};
    B->bind_targets(B->user, &S, 1, 0);
    if (B->draw_class) B->draw_class(B->user, RSX_BE_DRAW_NO_DEPTH);
    for (const Stap& s : g_s) {
        if (!s.n) continue;
        /* elke stap krijgt een eigen, dicht stuk hoekpunten */
        const uint32_t eerste = g_i[s.van]; uint32_t laatste = eerste;
        for (uint32_t i = 0; i < s.n; i++) laatste = std::max(laatste, g_i[s.van + i]);
        static std::vector<uint32_t> ix; ix.resize(s.n); for (uint32_t i = 0; i < s.n; i++) ix[i] = g_i[s.van + i] - eerste;
        B->bind_pipeline(B->user, g_pijp[s.soort]);
        B->bind_vs_constants(B->user, nul, sizeof nul);
        B->bind_ps_constants(B->user, fnul, sizeof fnul);
        u32 t[RSX_BE_MAX_TEXTURES] = { s.tex }; rsx_be_sampler_desc sd[RSX_BE_MAX_TEXTURES]; memset(sd, 0, sizeof sd);
        sd[0].min_linear = sd[0].mag_linear = !s.scherp; sd[0].wrap_s = sd[0].wrap_t = sd[0].wrap_r = 3;
        B->bind_textures(B->user, t, sd, 1);
        u32 vt[RSX_BE_MAX_VERTEX_TEXTURES] = {}; rsx_be_sampler_desc vs[RSX_BE_MAX_VERTEX_TEXTURES]; memset(vs, 0, sizeof vs);
        B->bind_vertex_textures(B->user, vt, vs, 0);
        B->set_viewport(B->user, 0, 0, W, H);
        if (s.klem[2] > 0) B->set_scissor(B->user, (u32)(s.klem[0] * W / 1280), (u32)(s.klem[1] * H / 720), (u32)(s.klem[2] * W / 1280), (u32)(s.klem[3] * H / 720));
        else B->set_scissor(B->user, 0, 0, (u32)W, (u32)H);
        B->set_stencil_ref(B->user, 0);
        if (B->set_depth_bias) B->set_depth_bias(B->user, 0, 0, 24);
        B->draw(B->user, RSX_TOPOLOGY_TRIANGLES, &g_v[eerste], laatste - eerste + 1, 48, ix.data(), s.n);
    }
}
}
