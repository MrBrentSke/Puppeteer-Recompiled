/*
 * Puppeteer (BCES00935) - titelspecifieke systeemfuncties voor de pc-port.
 *
 *  1. cellFiberPpuUtilWorkerControl*   fibers, elk op een eigen PPU-thread
 *  2. cellSpursJobQueue{Open,Close,...} jobs draaien direct bij het pushen
 *  3. func_00020670                     'segs'-bestanden uitpakken op de pc
 *
 * De toolkit (ps3recomp-ce) blijft ongewijzigd.
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <map>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <thread>

#include "ps3emu/ps3types.h"
#include "ps3emu/error_codes.h"
#include "../../ce/runtime/syscalls/sys_ppu_thread.h"
#include "../../ce/runtime/spu/spu_workload.h"
#include "../../ce/runtime/spu/spu_interp.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

extern "C" {
extern uint8_t* vm_base;
extern spu_lifted_entry_fn g_spu_job_fallback;
extern uint32_t g_spu_job_fallback_base;
void ps3_hle_register_ctx(uint32_t nid, const char* name, void (*fn)(ppu_context*));
}

void puppeteer_register_jobs();   /* puppeteer_jobs.cpp */
void puppeteer_kernproef();       /* puppeteer_jobs.cpp */

namespace {

inline uint32_t rd32(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
inline uint16_t rd16(uint32_t ea) { uint16_t v; memcpy(&v, vm_base + ea, 2); return __builtin_bswap16(v); }
inline uint64_t rd64(uint32_t ea) { uint64_t v; memcpy(&v, vm_base + ea, 8); return __builtin_bswap64(v); }
inline void wr32(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
inline uint32_t arg(ppu_context* c, int n) { return (uint32_t)c->gpr[3 + n]; }
inline void ret(ppu_context* c, uint32_t v) { c->gpr[3] = (uint64_t)(int64_t)(int32_t)v; }

bool trace()
{
    static const bool t = getenv("PUP_TRACE") != nullptr;
    return t;
}

/* ------------------------------------------------------------------ fibers
 * Op de PS3 delen twee werkthreads ("_fiberRuntime") een lijst fibers, en
 * blokkeert een fiber in een SPURS-functie dan gaat de werkthread verder met
 * een andere. Hier krijgt elke fiber een eigen PPU-thread: blokkeren kan dan
 * nooit een andere fiber ophouden. Dat kan omdat dit spel buiten de
 * WorkerControl-functies geen enkele fiberfunctie importeert (geen Self,
 * Yield, WaitSignal of SendSignal). */
constexpr uint32_t FIBER_INVAL = 0x80760002, FIBER_AGAIN = 0x80760001,
                   FIBER_STAT = 0x8076000F, FIBER_ALIGN = 0x80760010, FIBER_NULL = 0x80760011;

struct Control { bool shutdown = false; };
std::mutex              g_fm;
std::condition_variable g_fcv;
std::map<uint32_t, Control>  g_controls;   /* op EA van de guest-struct */
std::map<uint32_t, uint64_t> g_fibers;     /* fiber-EA -> thread-id */

uint32_t bad_ptr(uint32_t ea, uint32_t align)
{
    if (!ea) return FIBER_NULL;
    return ea % align ? FIBER_ALIGN : 0;
}

void wc_attr_init(ppu_context* c)
{
    if (uint32_t e = bad_ptr(arg(c, 0), 8)) return ret(c, e);
    memset(vm_base + arg(c, 0), 0, 384);
    ret(c, 0);
}

void wc_init(ppu_context* c)
{
    if (uint32_t e = bad_ptr(arg(c, 0), 128)) return ret(c, e);
    std::lock_guard<std::mutex> l(g_fm);
    g_controls[arg(c, 0)] = Control{};
    ret(c, 0);
}

/* De werkthreads zelf hebben niets te doen; ze wachten op Shutdown. */
void wc_run(ppu_context* c)
{
    if (uint32_t e = bad_ptr(arg(c, 0), 128)) return ret(c, e);
    const uint32_t ea = arg(c, 0);
    std::unique_lock<std::mutex> l(g_fm);
    if (!g_controls.count(ea)) return ret(c, FIBER_STAT);
    g_fcv.wait(l, [&] { auto i = g_controls.find(ea); return i == g_controls.end() || i->second.shutdown; });
    ret(c, 0);
}

void wc_shutdown(ppu_context* c)
{
    std::lock_guard<std::mutex> l(g_fm);
    auto i = g_controls.find(arg(c, 0));
    if (i == g_controls.end()) return ret(c, FIBER_STAT);
    i->second.shutdown = true;
    g_fcv.notify_all();
    ret(c, 0);
}

void wc_finalize(ppu_context* c)
{
    std::lock_guard<std::mutex> l(g_fm);
    g_controls.erase(arg(c, 0));
    g_fcv.notify_all();
    ret(c, 0);
}

void wc_wakeup(ppu_context* c) { ret(c, 0); }

bool fiber_join(ppu_context* c, uint32_t fiber, uint32_t status_ea)
{
    uint64_t tid;
    {
        std::lock_guard<std::mutex> l(g_fm);
        auto i = g_fibers.find(fiber);
        if (i == g_fibers.end()) return false;
        tid = i->second;
        g_fibers.erase(i);
    }
    ppu_context j = *c;
    j.gpr[3] = tid;
    j.gpr[4] = 0;
    const int64_t rc = sys_ppu_thread_join(&j);
    if (rc) fprintf(stderr, "[fiber] join fiber=0x%08X tid=%llu -> 0x%llX\n", fiber,
                    (unsigned long long)tid, (unsigned long long)rc);
    if (status_ea) wr32(status_ea, 0);
    return true;
}

/* control, fiber, entry(OPD), arg, prio, stack, stackgrootte, attr */
void wc_create(ppu_context* c)
{
    const uint32_t control = arg(c, 0), fiber = arg(c, 1), entry = arg(c, 2), stack = arg(c, 5);
    if (uint32_t e = bad_ptr(control, 128)) return ret(c, e);
    if (uint32_t e = bad_ptr(fiber, 128)) return ret(c, e);
    if (!entry || !stack) return ret(c, FIBER_NULL);
    fiber_join(c, fiber, 0);                 /* hergebruikte fiber: de oude eerst opruimen */

    ppu_context n = *c;                      /* thread_create(tid*, entry, arg, prio, stack, vlaggen, naam) */
    const uint32_t tid_ea = fiber;           /* de guest-struct is ondoorzichtig: hier past het id in */
    n.gpr[3] = tid_ea;
    n.gpr[4] = entry;
    n.gpr[5] = c->gpr[6];
    n.gpr[6] = 1000;                         /* zelfde prioriteit als _fiberRuntime */
    n.gpr[7] = arg(c, 6) < 0x10000 ? 0x10000 : arg(c, 6);
    n.gpr[8] = 1;                            /* joinable */
    n.gpr[9] = 0;
    if (sys_ppu_thread_create(&n)) return ret(c, FIBER_AGAIN);
    {
        std::lock_guard<std::mutex> l(g_fm);
        g_fibers[fiber] = rd64(tid_ea);
    }
    if (trace()) fprintf(stderr, "[fiber] create fiber=0x%08X entry=0x%08X arg=0x%llX tid=%llu\n", fiber, entry,
                         (unsigned long long)c->gpr[6], (unsigned long long)rd64(tid_ea));
    ret(c, 0);
}

void wc_join(ppu_context* c) { ret(c, fiber_join(c, arg(c, 1), arg(c, 2)) ? 0 : FIBER_INVAL); }

/* ---------------------------------------------------------------- jobqueue
 * Net als _cellSpursJobQueuePort2PushJobBody in de toolkit draait een job
 * meteen, op de thread die hem pusht. De semafoor telt afgeronde jobs. */
constexpr uint32_t JQ_NULL = 0x80410A11, JQ_ALIGN = 0x80410A10;
constexpr uint32_t JOB_RETURN_LS = 0x3FF00;
constexpr int      JOB_INTERP_IMAGE = 0x7AFF;   /* = g_spu_job_fallback_image */
constexpr uint32_t JOB_BASE = 0x4000;           /* boven de plek van de SPURS-kernel */

std::mutex              g_sm;
std::condition_variable g_scv;

void sem_add(uint32_t ea, uint32_t n)
{
    { std::lock_guard<std::mutex> l(g_sm); wr32(ea, rd32(ea) + n); }
    g_scv.notify_all();
}

void jq_open(ppu_context* c)                 /* jq, handle* */
{
    static std::atomic<uint32_t> next{1};
    if (!arg(c, 0) || !arg(c, 1)) return ret(c, JQ_NULL);
    wr32(arg(c, 1), next++);
    ret(c, 0);
}
void jq_close(ppu_context* c) { ret(c, 0); }

void jq_sem_init(ppu_context* c)             /* sem, jq */
{
    if (!arg(c, 0)) return ret(c, JQ_NULL);
    std::lock_guard<std::mutex> l(g_sm);
    memset(vm_base + arg(c, 0), 0, 128);
    ret(c, 0);
}

void jq_sem_acquire(ppu_context* c)          /* sem, aantal */
{
    const uint32_t ea = arg(c, 0), n = arg(c, 1);
    if (!ea) return ret(c, JQ_NULL);
    std::unique_lock<std::mutex> l(g_sm);
    g_scv.wait(l, [&] { return rd32(ea) >= n; });
    wr32(ea, rd32(ea) - n);
    ret(c, 0);
}

void job_interp(spu_context* ctx)
{
    spu_interp_run_until(ctx, JOB_BASE, JOB_RETURN_LS);
    if (ctx->pc != JOB_RETURN_LS) {
        static std::atomic<int> n{0};
        if (n++ < 20) {
            fprintf(stderr, "[spu-job] ONGEWOON EINDE pc=0x%05X stop=0x%X status=0x%X r0=0x%05X (in job: 0x%05X) sp=0x%05X r3..r8=",
                    ctx->pc, ctx->stop_code, ctx->status, ctx->gpr[0]._u32[0], ctx->gpr[0]._u32[0] - JOB_BASE, ctx->gpr[1]._u32[0]);
            for (int r = 3; r < 9; r++) fprintf(stderr, " %08X", ctx->gpr[r]._u32[0]);
            fprintf(stderr, " r82..84= %08X %08X %08X\n", ctx->gpr[82]._u32[0], ctx->gpr[83]._u32[0], ctx->gpr[84]._u32[0]);
        }
    }
}

void jq_push2(ppu_context* c)                /* jq, handle, job, desc-grootte, tag, ?, sem */
{
    const uint32_t job = arg(c, 2), desc = arg(c, 3), sem = arg(c, 6);
    if (!arg(c, 0) || !job) return ret(c, JQ_NULL);
    if (job & 15) return ret(c, JQ_ALIGN);
    const uint32_t bin = (uint32_t)(rd64(job) & ~1ull), size = (uint32_t)rd16(job + 8) << 4;
    int lifted = 0;
    if (bin && size) {
        lifted = spu_workload_dispatch_job(vm_base + bin, size, job, desc);
        if (!lifted) spu_run_spurs_job(job_interp, JOB_INTERP_IMAGE, job, desc);
    }
    static std::atomic<unsigned> n{0};
    const unsigned k = ++n;
    if (trace() || k <= 6)
        fprintf(stderr, "[jobqueue] push #%u job=0x%08X bin=0x%08X+%u sem=0x%08X %s\n", k, job, bin, size, sem,
                lifted ? "omgezet" : "interpreter");
    if (sem) sem_add(sem, 1);
    ret(c, 0);
}

/* Losse SPURS-jobs zonder ELF-kop (geluid, "soc-job") die nog niet omgezet zijn,
 * draaien via de interpreter: zie g_spu_job_fallback (patch op de toolkit). */

void env_default(const char* name, const char* value)
{
    if (getenv(name)) return;
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 0);
#endif
}

struct Register {
    Register()
    {
        /* De geluidsjob stuurt zijn antwoord zelf (sys_spu_thread_throw_event).
         * De extra kunstmatige melding van de toolkit draagt antwoord 0 en
         * verschuift alle antwoorden een plaats: uit, tenzij iemand hem zet. */
        env_default("SPURS_JC_DONE_EVENTS", "0");
        /* De 3D-taken (EDGE) over meerdere kernen verdelen, zoals de SPU's dat doen. */
        const unsigned draden = std::thread::hardware_concurrency();
        env_default("SPURS_JC_THREAD_PAR", draden >= 8 ? "5" : draden >= 4 ? "3" : "2");
        /* Taken die op elkaar wachten: langer kijken voor ze gaan slapen, als er kernen genoeg zijn. */
        if (draden >= 8) env_default("SPU_LLAR_YIELD_US", "3000");
        /* De nauwkeurige SPURS-wachtrij, met de argumenten zoals de SDK ze heeft. */
        env_default("SPURS_QUEUE_LIBSRE", "2");
        /* De user-handler wacht (MLAA) op werk van de hoofddraad: hij moet dus op een
         * eigen draad draaien, zoals op de PS3. Anders loopt het af en toe vast. */
        env_default("GCM_HANDLER_THREAD", "1");
        /* "Beeld klaar" pas melden als het beeld klaar is, niet bij de aanvraag: het
         * spel wacht er elk beeld op en liep anders 1700 beelden vooruit. */
        env_default("GCM_FLIPCB_ONTICK", "1");
        env_default("GCM_FLIP_STATUS_STRICT", "1");
        /* De videochip wacht op een sein van de SPU voor hij het bijgewerkte beeld
         * (MLAA) leest. Hooguit 5 s, zodat een sein dat nooit komt niets vastzet. */
        env_default("GCM_SEMA_ACQUIRE", "1");
        env_default("GCM_SEMA_ACQUIRE_MS", "5000");
        /* Een SPU-taak die op werk wacht nooit stilzetten: na 30 s zonder werk kwam die taak nooit meer terug en hing het spel
         * (twee taken in Act 4, Curtain 3). */
        env_default("SPU_DMA_REPEAT_SECS", "4000000");
        /* SPU-taken vullen gaten in de commandolijst. Niet na 50 ms overslaan. */
        env_default("GCM_PARK_GRACE_MS", "5000");
        /* De menu-draden delen onderdelen en rekenen op de volgorde van de PS3. */
        env_default("PS3_SERIAL_THREADS", "GuiSetup");
        /* De SPU meet de helderheid op een klein beeld (96x64) van de videochip. */
        env_default("RSX_SMALL_RT_WRITEBACK", "1");
        /* Bij het wisselen van level kan een laatste tekening nog wijzen naar geheugen dat al iets anders bevat. */
        env_default("RSX_FP_SANITY", "1");
        g_spu_job_fallback = job_interp;
        g_spu_job_fallback_base = JOB_BASE;
        puppeteer_register_jobs(); puppeteer_kernproef();
        ps3_hle_register_ctx(0x68BA4568, "_cellFiberPpuUtilWorkerControlAttributeInitialize", wc_attr_init);
        ps3_hle_register_ctx(0xF2CCAD4F, "cellFiberPpuUtilWorkerControlInitializeWithAttribute", wc_init);
        ps3_hle_register_ctx(0x1E7A247A, "cellFiberPpuUtilWorkerControlRunFibers", wc_run);
        ps3_hle_register_ctx(0xBFCA88D3, "cellFiberPpuUtilWorkerControlCreateFiber", wc_create);
        ps3_hle_register_ctx(0x3B417F82, "cellFiberPpuUtilWorkerControlJoinFiber", wc_join);
        ps3_hle_register_ctx(0xC04E2438, "cellFiberPpuUtilWorkerControlShutdown", wc_shutdown);
        ps3_hle_register_ctx(0xBABF714B, "cellFiberPpuUtilWorkerControlWakeup", wc_wakeup);
        ps3_hle_register_ctx(0xA27C95CA, "cellFiberPpuUtilWorkerControlFinalize", wc_finalize);
        ps3_hle_register_ctx(0xFF7A7BD2, "cellSpursJobQueueOpen", jq_open);
        ps3_hle_register_ctx(0x29C2ACC5, "cellSpursJobQueueClose", jq_close);
        ps3_hle_register_ctx(0x36D0A53C, "_cellSpursJobQueuePushJob2Body", jq_push2);
        ps3_hle_register_ctx(0x677027AF, "cellSpursJobQueueSemaphoreInitialize", jq_sem_init);
        ps3_hle_register_ctx(0x6C93EA18, "cellSpursJobQueueSemaphoreAcquire", jq_sem_acquire);
    }
} g_register;

} // namespace

/* ------------------------------------------------------------------- segs
 * int decompress_segs(buffer, buffergrootte, ?, bestandsgrootte), in dezelfde buffer. Het spel zet dit in een
 * wachtrij voor de EDGE-zlib-taken op de SPU's en wacht dan tot het klaar is.
 * Hier pakt de pc het meteen uit. Formaat (big-endian):
 *   "segs" u8 versie u8 type(5) u16 aantal u32 uitgepakt u32 ingepakt
 *   aantal x { u16 ingepakt, u16 uitgepakt (0 = 64K), u32 offset | 1 als gecomprimeerd } */
void func_00020670(ppu_context* c)
{
    const uint32_t src = arg(c, 0), cap = arg(c, 1), src_size = arg(c, 3), dst = src;
    const uint32_t count = rd16(src + 6), full = rd32(src + 8);
    if (memcmp(vm_base + src, "segs", 4) || vm_base[src + 5] != 5 || full > cap || src_size > cap) {
        fprintf(stderr, "[segs] ONGELDIG src=0x%08X dst=0x%08X grootte=%u bestand=%u\n", src, dst, full, src_size);
        c->gpr[3] = (uint64_t)-1;
        return;
    }
    /* Uitvoer overschrijft invoer: eerst een kopie van het ingepakte bestand. */
    const std::vector<uint8_t> file(vm_base + src, vm_base + src + src_size);
    auto h16 = [&](size_t o) { return (uint32_t)file[o] << 8 | file[o + 1]; };
    auto h32 = [&](size_t o) { return h16(o) << 16 | h16(o + 2); };
    uint32_t out = 0;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t e = 16 + 8 * i;
        if (e + 8 > src_size) { c->gpr[3] = (uint64_t)-1; return; }
        const uint32_t zs = h16(e) ? h16(e) : 65536, us = h16(e + 2) ? h16(e + 2) : 65536;
        const uint32_t off = h32(e + 4), at = off & ~1u;
        const uint8_t* in = file.data() + at;
        bool ok = out + us <= full && at + ((off & 1) ? zs : us) <= src_size;
        if (ok && (off & 1))
            ok = stbi_zlib_decode_noheader_buffer((char*)vm_base + dst + out, (int)us, (const char*)in, (int)zs) == (int)us;
        else if (ok)
            memcpy(vm_base + dst + out, in, us);
        if (!ok) {
            fprintf(stderr, "[segs] FOUT in deel %u/%u src=0x%08X\n", i, count, src);
            c->gpr[3] = (uint64_t)-1;
            return;
        }
        out += us;
    }
    fprintf(stderr, "[segs] 0x%08X -> 0x%08X: %u delen, %u bytes (r5=0x%X)%s\n", src, dst, count, out, arg(c, 2), out == full ? "" : " (GROOTTE KLOPT NIET)");
    c->gpr[3] = 0;
}

/* ------------------------------------------------------ setjmp/longjmp (Lua)
 * Alleen luaD_rawrunprotected (0x46C560) gebruikt setjmp (0x48C258), en alleen luaD_throw longjmp (0x48C37C).
 * De omgezette longjmp zet de registers terug maar keert op de pc gewoon terug naar luaD_throw, dat daarna
 * exit(1) doet. Een C++-uitzondering ruimt de tussenliggende pc-functies op en komt uit waar setjmp stond. */
struct GuestLongJmp { uint32_t buf; };
extern "C" int* ps3_ppu_dispatch_depth_slot(void);
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
void func_0048C37C_lifted(ppu_context*);
void func_0046C560_lifted(ppu_context*);

void func_0048C37C(ppu_context* c)
{
    const uint32_t buf = (arg(c, 0) + 15) & ~15u, L = (uint32_t)c->gpr[31];
    static std::atomic<int> n{0};
    if (n++ < 200) {
        /* lua_State: top op +8; een waarde is 8 bytes (inhoud, soort); soort 4 = tekst, tekens op +16. */
        const uint32_t top = rd32(L + 8), v = top ? rd32(top - 8) : 0, t = top ? rd32(top - 4) : 0;
        fprintf(stderr, "[lua] fout %d opgevangen: %.300s\n", (int)(int32_t)c->gpr[28], t == 4 && v ? (const char*)vm_base + v + 16 : "(geen tekst)");
    }
    func_0048C37C_lifted(c); /* registers van het moment van setjmp */
    throw GuestLongJmp{buf};
}

void func_0046C560(ppu_context* c)
{
    const uint32_t frame = (uint32_t)c->gpr[1] - 0x2C0, buf = (frame + 0x74 + 15) & ~15u;
    const int depth = *ps3_ppu_dispatch_depth_slot();
    try {
        func_0046C560_lifted(c);
    } catch (const GuestLongJmp& j) {
        if (j.buf != buf) throw;
        *ps3_ppu_dispatch_depth_slot() = depth;
        g_trampoline_fn = nullptr;
        /* 0x46C5CC: errorJmp terugzetten, status teruggeven */
        wr32(rd32(frame + 0x2A8 + 4) + 0x60, rd32(frame + 0x70));
        c->gpr[3] = (uint64_t)(int64_t)(int32_t)rd32(frame + 0x294);
        c->lr = rd32(frame + 0x2D0 + 4);
        c->gpr[1] = (uint64_t)frame + 0x2C0;
    }
}
