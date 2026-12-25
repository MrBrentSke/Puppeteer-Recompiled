#include "dbg_studio.h"
#include "dbg_ui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_set>
#ifdef _WIN32
#include <direct.h>
#define MAPMAAK(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MAPMAAK(p) mkdir(p, 0755)
#endif
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../ce/libs/codec/stb_image_write.h"
#pragma GCC diagnostic pop

namespace studio {
bool vang, lagen; int weg_schaduw, weg_licht, weg_nabewerking, weg_decor; uint32_t tekeningen;
std::vector<Groep> groepen; std::vector<Naam> namen; Laag laag[4];
const char* const kLicht[] = { "Studio", "Warm toneel", "Maanlicht", "Van voren", "Tegenlicht" }; const int kAantalLicht = 5;
const char* const kWeergave[] = { "Met licht", "Alleen kleur", "Reli\xC3\xAB" "f (normals)", "Glans" }; const int kAantalWeergave = 4;

Mat maal(const Mat& a, const Mat& b)
{
    Mat r; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { float s = 0; for (int k = 0; k < 4; k++) s += a.m[i][k] * b.m[k][j]; r.m[i][j] = s; } return r;
}
bool omkeer(const Mat& a, Mat& uit)
{
    double m[4][8]; for (int i = 0; i < 4; i++) for (int j = 0; j < 8; j++) m[i][j] = j < 4 ? a.m[i][j] : (j - 4 == i);
    for (int k = 0; k < 4; k++) {
        int p = k; for (int i = k + 1; i < 4; i++) if (fabs(m[i][k]) > fabs(m[p][k])) p = i;
        if (fabs(m[p][k]) < 1e-12) return false;
        if (p != k) for (int j = 0; j < 8; j++) std::swap(m[p][j], m[k][j]);
        const double d = m[k][k]; for (int j = 0; j < 8; j++) m[k][j] /= d;
        for (int i = 0; i < 4; i++) if (i != k) { const double f = m[i][k]; for (int j = 0; j < 8; j++) m[i][j] -= f * m[k][j]; }
    }
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) uit.m[i][j] = (float)m[i][j + 4];
    return true;
}

namespace {
struct Deel {
    std::vector<uint8_t> v; std::vector<uint32_t> ix; std::vector<uint8_t> vs, ps;
    rsx_vertex_layout_plan plan; rsx_topology top; uint32_t nv, nd; int geindexeerd;
    uint32_t tex[RSX_BE_MAX_TEXTURES]; rsx_be_sampler_desc smp[RSX_BE_MAX_TEXTURES]; uint32_t mask;
    uint32_t pijp, fmt[4]; uint32_t stencil; float vw, vh;
    Mat wereld; float mn[3], mx[3]; uint32_t tri;
};
std::vector<Deel> D; int nD; uint32_t g_teller;
Mat g_proj, g_view, g_invP, g_invV; bool g_cam;
/* eigen beeld: 4 lagen + diepte, dubbel zo groot voor gladde randen */
uint32_t R[4], Z, g_rw, g_rh, g_rf[4], g_licht, g_lichtfmt = ~0u;


const char* const VS =
"struct VSInput { float4 a0:ATTR0; };\n"
"struct VSOutput { float4 pos:SV_Position; float4 t0:TEXCOORD0; };\n"
"VSOutput main(VSInput input) { VSOutput Out; Out.pos = float4(input.a0.xy, 0.5, 1.0); Out.t0 = float4(input.a0.zw, 0, 0); return Out; }\n";
const char* const PS =
"Texture2D rsx_tex0 : register(t0);\nTexture2D rsx_tex1 : register(t1);\nTexture2D rsx_tex2 : register(t2);\nTexture2D rsx_tex3 : register(t3);\n"
"SamplerState rsx_samp[16] : register(s0);\n"
"cbuffer PSConstants : register(b1) { float4 c[16]; };\n"
"struct PSInput { float4 position:SV_POSITION; float4 t0:TEXCOORD0; };\n"
"float4 punt(float2 uv) {\n"
"    float4 n4 = rsx_tex1.SampleLevel(rsx_samp[1], uv, 0.0);\n"
"    float dek = step(0.02, n4.x + n4.y + n4.z);\n"
"    float3 kleur = rsx_tex3.SampleLevel(rsx_samp[3], uv, 0.0).rgb;\n"
"    float4 gl = rsx_tex2.SampleLevel(rsx_samp[2], uv, 0.0);\n"
"    float3 n = normalize(n4.xyz * 2.0 - 1.0);\n"
"    float3 uit;\n"
"    if (c[0].x < 0.5) {\n"
"        float3 kl = kleur * kleur;\n"
"        float3 l = c[1].rgb * (0.6 + 0.4 * n.y);\n"
"        float3 s = (float3)0;\n"
"        [unroll] for (int i = 0; i < 3; i++) {\n"
"            float3 r = c[2 + i * 2].xyz; float3 lk = c[3 + i * 2].rgb;\n"
"            l += lk * saturate(dot(n, r));\n"
"            float3 h = normalize(r + float3(0, 0, 1));\n"
"            s += lk * pow(saturate(dot(n, h)), 8.0 + 90.0 * gl.z) * (0.05 + gl.w);\n"
"        }\n"
"        float rnd = pow(1.0 - saturate(n.z), 3.0) * c[8].x;\n"
"        uit = sqrt(saturate(kl * l + s * 0.5 + rnd * c[1].rgb * kl));\n"
"    } else if (c[0].x < 1.5) uit = kleur;\n"
"    else if (c[0].x < 2.5) uit = n * 0.5 + 0.5;\n"
"    else uit = gl.www * 0.8 + gl.zzz * 0.2;\n"
"    return float4(uit * dek, dek);\n"
"}\n"
"float4 main(PSInput input) : SV_TARGET {\n"
"    float2 d = c[0].yz * 0.5;\n"
"    float4 s = punt(input.t0.xy + float2(-d.x, -d.y)) + punt(input.t0.xy + float2(d.x, -d.y)) + punt(input.t0.xy + float2(-d.x, d.y)) + punt(input.t0.xy + float2(d.x, d.y));\n"
"    return s * 0.25;\n"
"}\n";

void normaal(float* v) { const float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (l > 0) { v[0] /= l; v[1] /= l; v[2] /= l; } }

}

void richt(const float* c, float r, const Stand& s, Mat& P, Mat& V, float& dicht, float& ver)
{
    const float cy = cosf(s.yaw), sy = sinf(s.yaw), cp = cosf(s.pitch), sp = sinf(s.pitch);
    const Mat ry = { { { cy, 0, -sy, 0 }, { 0, 1, 0, 0 }, { sy, 0, cy, 0 }, { 0, 0, 0, 1 } } }, rx = { { { 1, 0, 0, 0 }, { 0, cp, -sp, 0 }, { 0, sp, cp, 0 }, { 0, 0, 0, 1 } } };
    r = std::max(r, 0.02f); const float af = r * 2.7f * s.afstand, schuif = r * 0.9f * s.afstand;
    const Mat naar = { { { 1, 0, 0, -c[0] }, { 0, 1, 0, -c[1] }, { 0, 0, 1, -c[2] }, { 0, 0, 0, 1 } } };
    V = maal(maal(rx, ry), naar); V.m[0][3] += s.x * schuif; V.m[1][3] += s.y * schuif; V.m[2][3] -= af;
    const float f = 2.6f; dicht = std::max(0.01f, std::min(0.1f, af * 0.1f)); ver = 100;
    P = Mat{}; P.m[0][0] = f * 9 / 16; P.m[1][1] = f; P.m[2][2] = -(ver + dicht) / (ver - dicht); P.m[2][3] = -2 * ver * dicht / (ver - dicht); P.m[3][2] = -1;
}

void camera(const Mat& p, const Mat& v)
{
    g_proj = p; g_view = v; g_cam = omkeer(p, g_invP) && omkeer(v, g_invV);
}

int teken(const rsx_dbg_draw* d)
{
    g_teller++;
    const bool model = d->n_targets == 4 && d->rs->depth_write && d->target_w >= 1280;
    if (model) for (int i = 0; i < 4; i++) laag[i].handle = d->target_handle[i];
    if (vang) {
        if (!model || !g_cam || !g_rsx_dbg_verts || !d->pipeline || (d->topology != RSX_TOPOLOGY_TRIANGLES) || !(d->layout->mask & 1) || d->layout->attrs[0] != 0) return 1;
        if (nD >= 4000) return 1;
        if ((int)D.size() <= nD) D.emplace_back();
        Deel& e = D[nD];
        const float* c = (const float*)d->vs_constants;
        Mat mvp; memcpy(mvp.m, c + 4 * 256, sizeof mvp.m);
        e.wereld = maal(g_invV, maal(g_invP, mvp));
        const float w = e.wereld.m[3][3]; if (!(fabsf(w) > 1e-6f)) return 1;
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) e.wereld.m[i][j] /= w;
        const uint32_t st = d->layout->stride;
        e.v.assign(d->verts, d->verts + (size_t)d->n_verts * st);
        if (d->indexed) e.ix.assign(d->indices, d->indices + d->n_draw); else e.ix.clear();
        e.vs.assign((const uint8_t*)d->vs_constants, (const uint8_t*)d->vs_constants + d->vs_bytes);
        e.ps.assign((const uint8_t*)d->ps_constants, (const uint8_t*)d->ps_constants + d->ps_bytes);
        e.plan = *d->layout; e.top = d->topology; e.nv = d->n_verts; e.nd = d->n_draw; e.geindexeerd = d->indexed;
        memcpy(e.tex, d->textures, sizeof e.tex); memcpy(e.smp, d->samplers, sizeof e.smp); e.mask = d->tex_mask;
        e.pijp = d->pipeline; memcpy(e.fmt, d->target_fmt, sizeof e.fmt); e.stencil = d->stencil_ref; e.vw = d->vw; e.vh = d->vh;
        e.tri = d->n_draw / 3;
        for (int i = 0; i < 3; i++) { e.mn[i] = 1e30f; e.mx[i] = -1e30f; }
        for (uint32_t i = 0; i < e.nv; i++) {
            const float* p = (const float*)(e.v.data() + (size_t)i * st);
            for (int k = 0; k < 3; k++) { const float q = e.wereld.m[k][0] * p[0] + e.wereld.m[k][1] * p[1] + e.wereld.m[k][2] * p[2] + e.wereld.m[k][3]; if (q < e.mn[k]) e.mn[k] = q; if (q > e.mx[k]) e.mx[k] = q; }
        }
        nD++;
        return 1;
    }
    if (model) return weg_decor && d->n_draw > 3 ? 0 : 0;
    if (weg_schaduw && d->n_targets && !d->rs->color_mask && d->rs->depth_write && d->target_w == d->target_h) return 1;
    if (weg_licht && d->target_w >= 1280 && d->rs->blend_enable && d->rs->sf_rgb == 1 && d->rs->df_rgb == 1 && d->rs->depth_test && !d->rs->depth_write) return 1;
    if (weg_nabewerking && d->rs->blend_enable && d->target_w >= 1280 && !d->rs->depth_test && d->rs->sf_rgb == 1 && d->rs->df_rgb == 1) return 1;
    return 0;
}

void beeld_klaar() { g_rsx_dbg_verts = vang; tekeningen = g_teller; g_teller = 0; nD = 0; }

void groepeer(bool los)
{
    groepen.clear();
    for (int i = 0; i < nD; i++) {
        const Deel& e = D[i]; if (e.nv < 3 || !(e.mn[0] <= e.mx[0])) continue;
        auto maat = [](const float* a, const float* b) { return std::max(b[0] - a[0], std::max(b[1] - a[1], b[2] - a[2])); };
        bool samen = false;
        if (!groepen.empty() && !los) {
            Groep& g = groepen.back(); const Deel& v = D[g.tot - 1];
            bool zelfde = true; for (int a = 0; a < 3 && zelfde; a++) for (int b = 0; b < 4; b++) if (fabsf(v.wereld.m[a][b] - e.wereld.m[a][b]) > 0.004f) { zelfde = false; break; }
            float gat = 0; for (int k = 0; k < 3; k++) gat = std::max(gat, std::max(e.mn[k] - g.mx[k], g.mn[k] - e.mx[k]));
            const bool klein = maat(e.mn, e.mx) < 3.0f && maat(g.mn, g.mx) < 4.5f;
            samen = zelfde || (klein && gat < 0.12f);
        }
        if (!samen) { Groep g; g.van = i; g.tot = i; g.driehoeken = 0; for (int k = 0; k < 3; k++) { g.mn[k] = 1e30f; g.mx[k] = -1e30f; g.plek[k] = e.wereld.m[k][3]; } groepen.push_back(g); }
        Groep& g = groepen.back(); g.tot = i + 1; g.driehoeken += e.tri;
        for (int k = 0; k < 3; k++) { g.mn[k] = std::min(g.mn[k], e.mn[k]); g.mx[k] = std::max(g.mx[k], e.mx[k]); }
    }
    if (!los) {
        /* tweede ronde: stukken van dezelfde pop (opeenvolgend, vlakbij, met een gedeelde textuur) */
        auto gat = [](const Groep& a, const Groep& b) { float g = 0; for (int k = 0; k < 3; k++) g = std::max(g, std::max(b.mn[k] - a.mx[k], a.mn[k] - b.mx[k])); return g; };
        auto deelt = [](const Groep& a, const Groep& b) { for (int i = a.van; i < a.tot; i++) for (int j = b.van; j < b.tot; j++) if ((D[i].mask & 1) && D[i].tex[0] == D[j].tex[0]) return true; return false; };
        auto grootte = [](const Groep& a, const Groep& b) { float m = 0; for (int k = 0; k < 3; k++) m = std::max(m, std::max(a.mx[k], b.mx[k]) - std::min(a.mn[k], b.mn[k])); return m; };
        for (size_t i = 0; i < groepen.size(); i++) for (size_t j = i + 1; j < groepen.size() && j <= i + 5;) {
            if ((groepen[i].tot - groepen[i].van > 1 || groepen[j].tot - groepen[j].van > 1) && grootte(groepen[i], groepen[j]) < 7 && gat(groepen[i], groepen[j]) < 0.45f && deelt(groepen[i], groepen[j])) {
                Groep& g = groepen[i]; for (size_t m = i + 1; m <= j; m++) { g.driehoeken += groepen[m].driehoeken; for (int k = 0; k < 3; k++) { g.mn[k] = std::min(g.mn[k], groepen[m].mn[k]); g.mx[k] = std::max(g.mx[k], groepen[m].mx[k]); } }
                g.tot = groepen[j].tot; groepen.erase(groepen.begin() + i + 1, groepen.begin() + j + 1); j = i + 1;
            } else j++;
        }
        /* poppen (veel losse onderdelen) vooraan */
        std::stable_sort(groepen.begin(), groepen.end(), [](const Groep& a, const Groep& b) { auto w = [](const Groep& g) { float m = 0; for (int k = 0; k < 3; k++) m = std::max(m, g.mx[k] - g.mn[k]); const int n = g.tot - g.van; return n >= 6 && m < 8 ? n : 0; }; return w(a) > w(b); });
    }
    for (Groep& g : groepen) {
        float beste = 0.25f;
        for (const Naam& n : namen) {
            if (fabsf(n.p[0]) + fabsf(n.p[1]) + fabsf(n.p[2]) < 0.1f) continue;
            for (int i = g.van; i < g.tot; i++) { const Mat& w = D[i].wereld; const float a = w.m[0][3] - n.p[0], b = w.m[1][3] - n.p[1], c = w.m[2][3] - n.p[2], q = sqrtf(a * a + b * b + c * c); if (q < beste) { beste = q; g.naam = n.naam; } }
        }
    }
}

int dichtst(const Keuze& k)
{
    int beste = -1; float bw = 1e30f;
    for (int i = 0; i < (int)groepen.size(); i++) {
        const Keuze q = keuze(groepen[i]); float a = 0; for (int j = 0; j < 3; j++) a += (q.c[j] - k.c[j]) * (q.c[j] - k.c[j]);
        const float w = sqrtf(a) + 0.7f * fabsf(q.r - k.r) + (q.tex == k.tex ? 0 : 0.15f); if (w < bw) { bw = w; beste = i; }
    }
    return bw < std::max(0.6f, k.r * 0.8f) ? beste : -1;
}
Keuze keuze(const Groep& g)
{
    Keuze k; float r = 0; for (int i = 0; i < 3; i++) { k.c[i] = (g.mn[i] + g.mx[i]) / 2; const float e = (g.mx[i] - g.mn[i]) / 2; r += e * e; } k.r = sqrtf(r);
    k.naam = g.naam; k.driehoeken = g.driehoeken; k.delen = g.tot - g.van; k.tex = D[g.van].tex[0]; return k;
}

bool toon(const rsx_draw_backend* be, uint32_t surface, uint32_t w, uint32_t h, uint32_t fmt, int gi, const Stand& s)
{
    if (gi < 0 || gi >= (int)groepen.size()) return false;
    const Groep& g = groepen[gi]; const Deel& eerste = D[g.van];
    const uint32_t bw = w * 2, bh = h * 2;
    if (!R[0] || g_rw != bw || g_rh != bh || memcmp(g_rf, eerste.fmt, sizeof g_rf)) {
        for (int i = 0; i < 4; i++) { if (R[i]) be->color_target_release(be->user, R[i]); R[i] = be->color_target_create(be->user, (rsx_be_format)eerste.fmt[i], bw, bh, nullptr, 0); }
        if (Z) be->depth_target_release(be->user, Z);
        Z = be->depth_target_create(be->user, bw, bh);
        g_rw = bw; g_rh = bh; memcpy(g_rf, eerste.fmt, sizeof g_rf);
    }
    if (g_lichtfmt != fmt) {
        rsx_be_render_state rs; memset(&rs, 0, sizeof rs);
        rs.alpha_func = 0x207; rs.depth_func = 0x207; rs.color_mask = 0x01010101; rs.eq_rgb = rs.eq_a = 0x8006; rs.cull_face = 0x405; rs.front_face = 0x901;
        rs.blend_enable = 1; rs.sf_rgb = 1; rs.df_rgb = 0x303; rs.sf_a = 0; rs.df_a = 1; rs.s_func = rs.bs_func = 0x207;
        rs.s_fail = rs.s_zfail = rs.s_zpass = rs.bs_fail = rs.bs_zfail = rs.bs_zpass = 0x1E00;
        rsx_vertex_layout_plan l; memset(&l, 0, sizeof l); memset(l.slot_by_attr, -1, sizeof l.slot_by_attr); l.mask = 1; l.stride = 16; l.count = 1; l.slot_by_attr[0] = 0;
        g_licht = be->pipeline_create(be->user, VS, PS, &rs, &l, 16, (rsx_be_format)fmt, 1); g_lichtfmt = fmt;
    }
    if (!R[0] || !Z || !g_licht) return false;
    static const float nul[4] = { 0, 0, 0, 0 };
    for (int i = 0; i < 4; i++) be->clear_color(be->user, R[i], nul);
    be->clear_depth_stencil(be->user, Z, RSX_BE_CLEAR_DEPTH | RSX_BE_CLEAR_STENCIL, 1.0f, 0);
    u32 vt[RSX_BE_MAX_VERTEX_TEXTURES] = {}; rsx_be_sampler_desc vsd[RSX_BE_MAX_VERTEX_TEXTURES]; memset(vsd, 0, sizeof vsd);
    for (int i = g.van; i < g.tot; i++) {
        const Deel& e = D[i];
        be->bind_targets(be->user, R, 4, Z);
        be->bind_pipeline(be->user, e.pijp);
        be->bind_vs_constants(be->user, e.vs.data(), (u32)e.vs.size());
        be->bind_ps_constants(be->user, e.ps.data(), (u32)e.ps.size());
        be->bind_textures(be->user, e.tex, e.smp, e.mask);
        be->bind_vertex_textures(be->user, vt, vsd, 0);
        be->set_viewport(be->user, 0, 0, (float)bw, (float)bh);
        be->set_scissor(be->user, 0, 0, bw, bh);
        be->set_stencil_ref(be->user, e.stencil);
        if (be->set_depth_bias) be->set_depth_bias(be->user, 0, 0, 24);
        if (be->draw_class) be->draw_class(be->user, 0);
        be->draw(be->user, e.top, e.v.data(), e.nv, e.plan.stride, e.geindexeerd ? e.ix.data() : nullptr, e.geindexeerd ? e.nd : 0);
    }
    /* belichten en over het beeld leggen */
    float c[16][4] = {}; c[0][0] = (float)s.weergave; c[0][1] = 1.0f / bw; c[0][2] = 1.0f / bh;
    static const float L[5][8][3] = {   /* omgeving; richting, kleur x3; rand */
        { { .28f, .29f, .32f }, { -.5f, .6f, .65f }, { .95f, .92f, .86f }, { .8f, .15f, .5f }, { .30f, .36f, .48f }, { .1f, .5f, -.9f }, { .55f, .55f, .6f }, { .5f, 0, 0 } },
        { { .16f, .10f, .08f }, { -.3f, .9f, .4f }, { 1.3f, .95f, .55f }, { .7f, -.3f, .6f }, { .55f, .14f, .10f }, { -.8f, .1f, -.3f }, { .5f, .2f, .5f }, { .4f, 0, 0 } },
        { { .06f, .08f, .16f }, { .5f, .8f, .2f }, { .45f, .62f, 1.15f }, { -.7f, .1f, .5f }, { .10f, .10f, .26f }, { 0, .3f, -1 }, { .5f, .7f, 1.2f }, { .6f, 0, 0 } },
        { { .35f, .35f, .35f }, { 0, .1f, 1 }, { .85f, .85f, .85f }, { 0, 1, 0 }, { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 0 }, { 0, 0, 0 } },
        { { .05f, .05f, .07f }, { -.9f, .3f, -.35f }, { 1.6f, 1.2f, .8f }, { .9f, .3f, -.35f }, { .5f, .8f, 1.6f }, { 0, 0, 1 }, { .06f, .06f, .08f }, { .9f, 0, 0 } } };
    const float (*l)[3] = L[s.licht % 5];
    for (int k = 0; k < 8; k++) memcpy(c[1 + k], l[k], 12);
    for (int k = 0; k < 3; k++) normaal(c[2 + 2 * k]);
    be->bind_targets(be->user, &surface, 1, 0);
    if (be->draw_class) be->draw_class(be->user, RSX_BE_DRAW_NO_DEPTH | RSX_BE_DRAW_FULLSCREEN);
    be->bind_pipeline(be->user, g_licht);
    static float leeg[(512 + 8) * 4]; be->bind_vs_constants(be->user, leeg, sizeof leeg);
    be->bind_ps_constants(be->user, c, sizeof c);
    u32 t[RSX_BE_MAX_TEXTURES] = {}; rsx_be_sampler_desc sd[RSX_BE_MAX_TEXTURES]; memset(sd, 0, sizeof sd);
    for (int i = 0; i < 4; i++) { t[i] = be->surface_view ? be->surface_view(be->user, R[i], 0xAAE4, 0xA5) : 0; if (!t[i]) t[i] = R[i]; sd[i].wrap_s = sd[i].wrap_t = sd[i].wrap_r = 3; }
    be->bind_textures(be->user, t, sd, 15); be->bind_vertex_textures(be->user, vt, vsd, 0);
    be->set_viewport(be->user, 0, 0, (float)w, (float)h); be->set_scissor(be->user, 0, 0, w, h); be->set_stencil_ref(be->user, 0);
    static const float vier[4][4] = { { -1, 1, 0, 0 }, { 1, 1, 1, 0 }, { 1, -1, 1, 1 }, { -1, -1, 0, 1 } }; static const uint32_t q[6] = { 0, 1, 2, 0, 2, 3 };
    be->draw(be->user, RSX_TOPOLOGY_TRIANGLES, vier, 4, 16, q, 6);
    return true;
}

void draden(int gi)
{
    if (gi < 0 || gi >= (int)groepen.size()) return;
    const Groep& g = groepen[gi]; int n = 0;
    std::vector<float> p;
    for (int i = g.van; i < g.tot && n < 24000; i++) {
        const Deel& e = D[i]; Mat m; memcpy(m.m, e.vs.data() + 16 * 256, 64); p.assign((size_t)e.nv * 3, 0);
        for (uint32_t k = 0; k < e.nv; k++) {
            const float* v = (const float*)(e.v.data() + (size_t)k * e.plan.stride); float o[4];
            for (int a = 0; a < 4; a++) o[a] = m.m[a][0] * v[0] + m.m[a][1] * v[1] + m.m[a][2] * v[2] + m.m[a][3];
            if (o[3] > 1e-4f) { p[k * 3] = (o[0] / o[3] + 1) * 640; p[k * 3 + 1] = (1 - o[1] / o[3]) * 360; p[k * 3 + 2] = 1; }
        }
        const uint32_t tot = e.nd / 3 * 3;
        for (uint32_t k = 0; k < tot && n < 24000; k += 3) {
            uint32_t q[3]; for (int a = 0; a < 3; a++) q[a] = e.geindexeerd ? e.ix[k + a] : k + a;
            if (q[0] >= e.nv || q[1] >= e.nv || q[2] >= e.nv || !p[q[0] * 3 + 2] || !p[q[1] * 3 + 2] || !p[q[2] * 3 + 2]) continue;
            for (int a = 0; a < 3; a++) { const uint32_t x = q[a], y = q[(a + 1) % 3]; if (x < y || !e.geindexeerd) { ui::lijn(p[x * 3], p[x * 3 + 1], p[y * 3], p[y * 3 + 1], 1.0f, ui::kl(0x7CF0FF, 0.55f)); n++; } }
        }
    }
}

bool schrijf_png(const std::string& pad, int w, int h, const uint8_t* rgba) { return stbi_write_png(pad.c_str(), w, h, 4, rgba, w * 4) != 0; }

namespace {
struct Hoek { float p[3], uv[2], n[3]; };
struct Verzameld { uint32_t tex; std::vector<Hoek> v; };
std::vector<Verzameld> g_verz; std::unordered_set<uint64_t> g_gezien;
uint64_t meng(uint64_t h, int64_t v) { h ^= (uint64_t)v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); return h; }
}
void verzamel(int gi, bool opnieuw)
{
    if (opnieuw) { g_verz.clear(); g_gezien.clear(); }
    if (gi < 0 || gi >= (int)groepen.size()) return;
    const Groep& g = groepen[gi];
    for (int i = g.van; i < g.tot; i++) {
        const Deel& e = D[i]; const int sn = e.plan.slot_by_attr[2], st = e.plan.slot_by_attr[8]; const Mat& w = e.wereld; const uint32_t tex = e.mask & 1 ? e.tex[0] : 0;
        Verzameld* z = nullptr; for (auto& q : g_verz) if (q.tex == tex) z = &q; if (!z) { g_verz.push_back({ tex, {} }); z = &g_verz.back(); }
        for (uint32_t k = 0; k + 2 < e.nd; k += 3) {
            Hoek h[3]; uint64_t s[3]; bool goed = true;
            for (int a = 0; a < 3; a++) {
                const uint32_t ix = e.geindexeerd ? e.ix[k + a] : k + a; if (ix >= e.nv) { goed = false; break; }
                const float* v = (const float*)(e.v.data() + (size_t)ix * e.plan.stride);
                for (int b = 0; b < 3; b++) h[a].p[b] = w.m[b][0] * v[0] + w.m[b][1] * v[1] + w.m[b][2] * v[2] + w.m[b][3];
                h[a].uv[0] = st > 0 ? v[st * 4] : 0; h[a].uv[1] = st > 0 ? -v[st * 4 + 1] : 0;
                if (sn > 0) { const float* n = v + sn * 4; for (int b = 0; b < 3; b++) h[a].n[b] = w.m[b][0] * n[0] + w.m[b][1] * n[1] + w.m[b][2] * n[2]; normaal(h[a].n); } else { h[a].n[0] = h[a].n[1] = 0; h[a].n[2] = 1; }
                s[a] = 7; for (int b = 0; b < 3; b++) s[a] = meng(s[a], llroundf(h[a].p[b] * 400)); for (int b = 0; b < 2; b++) s[a] = meng(s[a], llroundf(h[a].uv[b] * 500));
            }
            if (!goed) continue; uint64_t id = s[0] + s[1] + s[2]; id = meng(id, (int64_t)(s[0] ^ s[1] ^ s[2]));
            if (g_gezien.insert(id).second) z->v.insert(z->v.end(), h, h + 3);
        }
    }
}
uint32_t verzameld() { size_t n = 0; for (auto& z : g_verz) n += z.v.size() / 3; return (uint32_t)n; }

std::string bewaar(const std::string& naam, const std::string& map)
{
    if (!verzameld()) return "";
    MAPMAAK(map.c_str()); std::string basis = naam.empty() ? "model" : naam; char b[600];
    for (char& c : basis) if (!isalnum((unsigned char)c) && c != '_' && c != '-') c = '_';
    std::string dir; for (int k = 1; k < 1000; k++) { snprintf(b, sizeof b, "%s/%s_%02d", map.c_str(), basis.c_str(), k); FILE* f = fopen((std::string(b) + "/model.obj").c_str(), "r"); if (f) { fclose(f); continue; } dir = b; break; }
    MAPMAAK(dir.c_str());
    FILE* o = fopen((dir + "/model.obj").c_str(), "w"); FILE* m = fopen((dir + "/model.mtl").c_str(), "w");
    if (!o || !m) { if (o) fclose(o); if (m) fclose(m); return ""; }
    fprintf(o, "mtllib model.mtl\n"); uint32_t nr = 1; int k = 0;
    static rsx_dbg_texture lijst[4096]; const u32 nt = rsx_dbg_texture_list(lijst, 4096);
    for (auto& z : g_verz) {
        k++; fprintf(m, "newmtl deel%d\nKd 1 1 1\n", k);
        for (u32 i = 0; z.tex && i < nt; i++) if (lijst[i].handle == z.tex && lijst[i].w <= 8192 && lijst[i].h <= 8192) {
            std::vector<uint8_t> px((size_t)lijst[i].w * lijst[i].h * 4); snprintf(b, sizeof b, "%s/kleur_%d.png", dir.c_str(), k);
            if (rsx_dbg_texture_rgba(&lijst[i], px.data()) && schrijf_png(b, (int)lijst[i].w, (int)lijst[i].h, px.data())) fprintf(m, "map_Kd kleur_%d.png\n", k);
            break;
        }
        fprintf(o, "o deel%d\nusemtl deel%d\n", k, k);
        for (auto& h : z.v) fprintf(o, "v %.5f %.5f %.5f\nvt %.5f %.5f\nvn %.4f %.4f %.4f\n", h.p[0], h.p[1], h.p[2], h.uv[0], h.uv[1], h.n[0], h.n[1], h.n[2]);
        for (size_t i = 0; i + 2 < z.v.size(); i += 3, nr += 3) fprintf(o, "f %u/%u/%u %u/%u/%u %u/%u/%u\n", nr, nr, nr, nr + 1, nr + 1, nr + 1, nr + 2, nr + 2, nr + 2);
    }
    fclose(o); fclose(m); return dir;
}
}
