/* Alle losse SPURS-jobs van Puppeteer (geluid, EDGE-vormen, zichtbaarheid, deeltjes...),
 * omgezet met spu_lifter.py op LS 0x4000. PUPPETEER_JOBS_INTERP=1 zet ze uit:
 * dan draaien ze weer via de interpreter (om te vergelijken). */
#include <cstdlib>
#include "../../ce/runtime/spu/spu_workload.h"
extern "C" {
void spu_begin_image(int image_id);
extern int g_spu_float_rz_x86;
extern int g_spu_job_based_first, g_spu_job_based_last;
#define J(n) void job_##n##_spu_func_00004000(spu_context*); void job_##n##_spu_recomp_register(void);
#include "puppeteer_jobs.inc"
#undef J
void kern_6FBB80_spu_recomp_register(void);
void spu_overlay_register_region_reloc(uint32_t content_ea, uint32_t span, uint32_t canon, int image_id);
#define W(n, ea, span) void n##_spu_recomp_register(void);
#include "puppeteer_wws.inc"
#undef W
}
void puppeteer_register_jobs()
{
    g_spu_float_rz_x86 = 1;   /* de SPU-code is gebouwd met SPU_FLOAT_RZ_X86 */
    int img = 19;
    g_spu_job_based_first = img;
    if (getenv("PUPPETEER_JOBS_INTERP")) return;
    const bool kern = !getenv("PUPPETEER_KERN_INTERP");
#define J(n) spu_begin_image(img); job_##n##_spu_recomp_register(); \
             spu_workload_register_img(0x##n##ULL, job_##n##_spu_func_00004000, img, "job_" #n); \
             g_spu_job_based_last = img++;
#include "puppeteer_jobs.inc"
#undef J
    /* De 11 modules van de WWS-jobverdeler (EDGE-vormen). Die zet elke module telkens op een
     * andere plek in het SPU-geheugen: een keer omgezet op 0x4000, verplaatsbaar (--reloc). */
    img = 200;
#define W(n, ea, span) spu_begin_image(img); n##_spu_recomp_register(); \
                       spu_overlay_register_region_reloc(ea, span, 0x4000, img++);
#include "puppeteer_wws.inc"
#undef W
    /* Rekenblok dat taak spu_0008 (img 9) zelf ophaalt, 64 keer per beeld in onder meer Act 2 Curtain 3, Act 5
     * Curtain 2 en Act 7: 540.000 stappen per keer door de vertolker. */
    if (kern) { spu_begin_image(img); kern_6FBB80_spu_recomp_register(); }
    if (kern) spu_overlay_register_region_reloc(0x006FBB80u, 0x910u, 0x5980, img++);
    spu_begin_image(0);
}

#ifdef _WIN32
void puppeteer_kernproef() {}
#else
/* PUPPETEER_KERNPROEF=<bestand van SPU_ENTRY_DUMP>: het rekenblok een keer door de vertolker en een keer
 * omgezet, en alles vergelijken. */
#include <cstdio>
#include <cstring>
#include <chrono>
extern "C" { void spu_indirect_branch(spu_context* ctx); }
#include "../../ce/runtime/spu/spu_helpers.h"
#include "../../ce/runtime/spu/spu_interp.h"
void puppeteer_kernproef()
{
    const char* p = getenv("PUPPETEER_KERNPROEF"); FILE* f = p ? fopen(p, "rb") : nullptr; if (!f) return;
    static uint8_t ls[0x40000], g[2048]; const bool ok = fread(ls, 1, sizeof ls, f) == sizeof ls && fread(g, 1, sizeof g, f) == sizeof g; fclose(f); if (!ok) return;
    spu_context* c[2]; double ms[2];
    for (int k = 0; k < 2; k++) {
        spu_context* x = c[k] = (spu_context*)aligned_alloc(4096, (sizeof(spu_context) + 4095) & ~4095ull); memset(x, 0, sizeof *x); spu_context_init(x, 0);
        memcpy(x->ls, ls, sizeof ls); memcpy(x->gpr, g, sizeof g); x->image_id = 9; x->status |= SPU_STATUS_RUNNING;
        const auto t0 = std::chrono::steady_clock::now();
        if (!k) spu_interp_run_until(x, 0x5EEC, 0x3CD0);
        else {
            auto& r = x->resident_code[0]; r.lsa = 0x5980; r.size = 0x910; r.source_ea = 0x6FBB80; r.canon = 0x5980; for (int i = 200; i < 230; i++) { r.image_id = i; if (spu_lifted_lookup(x, 0x5EEC)) break; r.image_id = 0; x->dcache_residency++; }
            fprintf(stderr, "[kernproef] deel %d\n", r.image_id);
            x->drain_ret_pc = 0x3CD0; x->pc = 0x5EEC; x->host_depth++; spu_indirect_branch(x); spu_drain_call(x, 0x3CD0); x->host_depth--;
        }
        ms[k] = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
    int n = 0, r = 0, anders = 0; for (int i = 0; i < 0x40000; i++) { if (c[0]->ls[i] != c[1]->ls[i]) { if (n++ < 5) fprintf(stderr, "[kernproef] LS %05X: %02X / %02X\n", i, c[0]->ls[i], c[1]->ls[i]); } anders += c[0]->ls[i] != ls[i]; }
    for (int i = 0; i < 128; i++) r += memcmp(&c[0]->gpr[i], &c[1]->gpr[i], 16) != 0;
    fprintf(stderr, "[kernproef] vertolker %.2f ms, omgezet %.3f ms; %d bytes geschreven, %d verschillen, %d registers anders\n", ms[0], ms[1], anders, n, r); fflush(stderr);
    exit(0);
}
#endif
