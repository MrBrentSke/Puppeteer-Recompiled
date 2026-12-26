#include "beeld.h"
#include "invoer.h"
#include "ps3emu/ps3_ftrace.h"
/* Opstarten op Windows: vindt het spel, leest de instellingen, schrijft een logboek en
 * meldt in gewone taal wat er mis is. Wordt alleen door main.cpp ingesloten. */
#include <io.h>
#include <direct.h>
#include <string>

static std::string s_win_map;      /* de map van Puppeteer.exe */
static std::string s_win_log;

static bool win_bestaat(const std::string& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

/* Nederlands als dat in Puppeteer.ini staat of als Windows Nederlands is, anders Engels. */
static const char* win_t(const char* nl, const char* en) { const char* t = getenv("TAAL"); return (t && *t ? !strcmp(t, "nl") : PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_DUTCH) ? nl : en; }
static void win_melding(const std::string& tekst)
{
    fprintf(stderr, "[start] %s\n", tekst.c_str());
    fflush(NULL);
    if (!getenv("PUPPETEER_STIL")) MessageBoxA(NULL, tekst.c_str(), "Puppeteer", MB_OK | MB_ICONWARNING);
}

/* Puppeteer.ini: regels NAAM=WAARDE. Alles met # of ; ervoor telt niet. */
static void win_instellingen(const std::string& pad)
{
    FILE* f = fopen(pad.c_str(), "r");
    if (!f) return;
    char r[512];
    while (fgets(r, sizeof r, f)) {
        char* p = r; while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == ';' || *p == '[' || !*p) continue;
        char* is = strchr(p, '='); if (!is) continue;
        *is = 0; char* w = is + 1;
        for (char* e = is; e > p && (e[-1] == ' ' || e[-1] == '\t'); ) *--e = 0;
        while (*w == ' ' || *w == '\t') w++;
        for (char* e = w + strlen(w); e > w && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' '); ) *--e = 0;
        if (*p && *w && !getenv(p)) { _putenv_s(p, w); fprintf(stderr, "[start] instelling %s=%s\n", p, w); }
    }
    fclose(f);
}

static LONG WINAPI win_crash(EXCEPTION_POINTERS* ep)
{
    HMODULE m = GetModuleHandleA(NULL);
    fprintf(stderr, "[crash] code 0x%08lX op 0x%p (exe + 0x%llX), draad %lu, adres 0x%llX\n",
            ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress,
            (unsigned long long)((uintptr_t)ep->ExceptionRecord->ExceptionAddress - (uintptr_t)m), GetCurrentThreadId(),
            (unsigned long long)(ep->ExceptionRecord->NumberParameters > 1 ? ep->ExceptionRecord->ExceptionInformation[1] : 0));
    void* st[48]; USHORT n = CaptureStackBackTrace(0, 48, st, NULL);
    for (USHORT i = 0; i < n; i++) fprintf(stderr, "  [%u] exe + 0x%llX\n", i, (unsigned long long)((uintptr_t)st[i] - (uintptr_t)m));
    fflush(NULL);
    if (!getenv("PUPPETEER_STIL"))
        MessageBoxA(NULL, (std::string(win_t("Puppeteer is gestopt door een fout.\n\nWat er gebeurde, staat in dit bestand:\n", "Puppeteer stopped because of an error.\n\nThis file tells what happened:\n")) + s_win_log).c_str(),
                    "Puppeteer", MB_OK | MB_ICONERROR);
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}

/* Het logboek gaat per blok naar de schijf en minstens elke seconde. */
static DWORD WINAPI win_logdraad(LPVOID) { for (;;) { Sleep(1000); fflush(stderr); fflush(stdout); } }

/* Slot op het programmagebied (0x10000..0x762000: code, sprongtabellen, vaste gegevens). Het
 * spel hoort daar nooit te schrijven. Bij een speler stond er na 27 minuten nul in de sprongtabel op
 * 0x432004 en liep het spel vast. Een schrijfpoging wordt nu genoteerd (wie, waar) en meteen
 * teruggedraaid: pagina open, een instructie uitvoeren, het origineel terugzetten, pagina dicht. */
extern "C" uint8_t* vm_base;
enum : uint32_t { SLOT_LO = 0x11000u, SLOT_HI = 0x762000u };
static uint8_t* s_slot_kopie;
static CRITICAL_SECTION s_slot_cs;
static volatile LONG s_slot_n;
static __declspec(thread) uint32_t t_slot_van, t_slot_tot;
static LONG CALLBACK win_slot(EXCEPTION_POINTERS* e)
{
    const EXCEPTION_RECORD* r = e->ExceptionRecord;
    if (r->ExceptionCode == EXCEPTION_SINGLE_STEP && t_slot_tot) {
        const uint32_t van = t_slot_van, tot = t_slot_tot;
        t_slot_van = t_slot_tot = 0;
        DWORD o;
        memcpy(vm_base + van, s_slot_kopie + (van - SLOT_LO), tot - van);
        VirtualProtect(vm_base + van, tot - van, PAGE_READONLY, &o);
        LeaveCriticalSection(&s_slot_cs);
        e->ContextRecord->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r->ExceptionInformation[0] != 1) return EXCEPTION_CONTINUE_SEARCH;
    const uintptr_t a = r->ExceptionInformation[1], b = (uintptr_t)vm_base;
    if (!s_slot_kopie || a < b + SLOT_LO || a >= b + SLOT_HI) return EXCEPTION_CONTINUE_SEARCH;
    const uint32_t ea = (uint32_t)(a - b);
    const LONG n = InterlockedIncrement(&s_slot_n);
    if (n <= 40 || (n & 1023) == 0) {
        void* st[16]; const USHORT k = CaptureStackBackTrace(0, 16, st, NULL);
        const uintptr_t exe = (uintptr_t)GetModuleHandleA(NULL);
        char t[600]; int p = snprintf(t, sizeof t, "[slot] #%ld schrijfpoging op 0x%08X tegengehouden, code +0x%llX, draad %lu, stapel:", n, ea,
                                      (unsigned long long)(e->ContextRecord->Rip - exe), GetCurrentThreadId());
        for (USHORT i = 0; i < k && p < 560; i++) p += snprintf(t + p, sizeof t - p, " %llX", (unsigned long long)((uintptr_t)st[i] - exe));
        const uint64_t* sp = (const uint64_t*)e->ContextRecord->Rsp;
        for (int i = 0; i < 160 && p < 580; i++) if (sp[i] > exe && sp[i] < exe + 0x10000000u) p += snprintf(t + p, sizeof t - p, " s%llX", (unsigned long long)(sp[i] - exe));
        fprintf(stderr, "%s\n", t);
    }
    EnterCriticalSection(&s_slot_cs);
    DWORD o;
    t_slot_van = ea & ~4095u; t_slot_tot = t_slot_van + 8192u;      /* een schrijfactie kan over de rand lopen */
    if (t_slot_tot > SLOT_HI) t_slot_tot = SLOT_HI;
    VirtualProtect(vm_base + t_slot_van, t_slot_tot - t_slot_van, PAGE_READWRITE, &o);
    e->ContextRecord->EFlags |= 0x100u;                              /* na een instructie terugkomen */
    return EXCEPTION_CONTINUE_EXECUTION;
}
static DWORD WINAPI win_slotdraad(LPVOID)
{
    while (!vm_base) Sleep(200);
    Sleep(8000);                                                     /* het laden is dan ruim klaar */
    uint8_t* k = (uint8_t*)malloc(SLOT_HI - SLOT_LO);
    if (!k) return 0;
    memcpy(k, vm_base + SLOT_LO, SLOT_HI - SLOT_LO);
    InitializeCriticalSection(&s_slot_cs);
    s_slot_kopie = k;
    AddVectoredExceptionHandler(1, win_slot);
    DWORD o; const BOOL ok = VirtualProtect(vm_base + SLOT_LO, SLOT_HI - SLOT_LO, PAGE_READONLY, &o);
    fprintf(stderr, "[slot] programmagebied %s\n", ok ? "op slot" : "niet op slot");
    if (getenv("PUPPETEER_SLOTTEST")) {                             /* proef: moet geen spoor nalaten */
        const uint32_t voor = *(volatile uint32_t*)(vm_base + 0x432004);
        memset(vm_base + 0x431FF0, 0, 0x3000);
        *(volatile uint32_t*)(vm_base + 0x432004) = 0;
        fprintf(stderr, "[slot] proef: %08X -> %08X, gelijk aan origineel: %s\n", voor, *(volatile uint32_t*)(vm_base + 0x432004),
                memcmp(vm_base + SLOT_LO, k, SLOT_HI - SLOT_LO) ? "NEE" : "ja");
    }
    return 0;
}

/* F9: leg 4 seconden lang vast wie op wie wacht (Puppeteer-meting-1.txt, -2, -3). */
extern "C" { extern volatile int g_rsx_slow_windows; }
static DWORD WINAPI win_meetdraad(LPVOID)
{
    int nr = 0, vanzelf = 0;    /* loopt het 10 seconden lang traag, dan een keer per sessie vanzelf */
    for (;; Sleep(50)) {
        DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        const bool traag = !vanzelf && g_rsx_slow_windows >= 2;
        if (pid != GetCurrentProcessId() || !(traag || (GetAsyncKeyState(VK_F9) & 0x8000))) continue;
        if (traag) vanzelf = 1;
        ps3_ft_state* f = &g_ps3_ft;
        if (f->on == 2) continue;
        if (!f->buf) { f->cap = 1u << 20; f->buf = (ps3_ft_rec*)calloc(f->cap, sizeof(ps3_ft_rec)); if (!f->buf) continue; f->min = 20000; f->merge = 300000; }
        nr = nr % 3 + 1;
        snprintf(f->path, sizeof f->path, "%s\\Puppeteer-meting-%d.txt", s_win_map.c_str(), nr);
        memset(f->buf, 0, f->cap * sizeof(ps3_ft_rec)); memset(f->us, 0, sizeof f->us);
        f->n = f->dropped = 0; f->dumped = 0;
        f->base = f->start = ps3_ft_now(); f->end = f->start + 4000000000ull;
        if (!traag) MessageBeep(MB_OK);
        fprintf(stderr, "[meting] %s: %s\n", traag ? "vanzelf (traag stuk)" : "F9", f->path);
        __atomic_store_n(&f->on, 2, __ATOMIC_RELEASE);
        Sleep(4100); ps3_ft_dump(); if (!traag) MessageBeep(MB_ICONASTERISK);
    }
}

static char* windows_start(const char* arg)
{
    char b[MAX_PATH]; GetModuleFileNameA(NULL, b, sizeof b);
    s_win_map = b; s_win_map.resize(s_win_map.find_last_of("\\/"));
    _chdir(s_win_map.c_str());

    if (!getenv("PUPPETEER_CONSOLE")) {
        /* onder RecompLauncher staan de logboeken in logs, want daar zoekt die ze */
        const bool rl = getenv("RECOMPLAUNCHER") != nullptr; if (rl) CreateDirectoryA((s_win_map + "\\logs").c_str(), NULL);
        s_win_log = s_win_map + (rl ? "\\logs\\Puppeteer.log" : "\\Puppeteer-log.txt");
        MoveFileExA(s_win_log.c_str(), (s_win_map + (rl ? "\\logs\\Puppeteer-vorige.txt" : "\\Puppeteer-log-vorige.txt")).c_str(), MOVEFILE_REPLACE_EXISTING);
        /* stderr en stdout in hetzelfde bestand; een vensterprogramma begint zonder allebei */
        if (freopen(s_win_log.c_str(), "w", stderr) && freopen("NUL", "w", stdout)) _dup2(_fileno(stderr), _fileno(stdout));
        setvbuf(stderr, NULL, _IOFBF, 1 << 16);
        setvbuf(stdout, NULL, _IOFBF, 1 << 16);
        CreateThread(NULL, 0, win_logdraad, NULL, 0, NULL);
    }
    SetUnhandledExceptionFilter(win_crash);
    win_instellingen(s_win_map + "\\Puppeteer.ini");

    /* De omgezette SPU-code gebruikt AVX2 en FMA (elke pc-processor sinds ongeveer 2013-2015). */
    if (!__builtin_cpu_supports("avx2") || !__builtin_cpu_supports("fma")) {
        win_melding(win_t("De processor van deze pc is te oud voor Puppeteer: hij kent AVX2 en FMA niet.", "This PC's processor is too old for Puppeteer: it has no AVX2 and FMA."));
        return nullptr;
    }

    /* Waar staat het spel? Eerst SPELMAP uit Puppeteer.ini, dan de gewone plekken. */
    std::string spel;
    const char* vast = getenv("SPELMAP");
    const std::string boven = s_win_map + "\\..";
    const std::string plekken[] = { vast ? vast : "", s_win_map + "\\disc", boven + "\\disc", s_win_map, boven,
                                    s_win_map + "\\disc\\PS3_GAME", boven + "\\disc\\PS3_GAME", s_win_map + "\\PS3_GAME", boven + "\\PS3_GAME" };
    for (const std::string& p : plekken)
        if (!p.empty() && win_bestaat(p + "\\USRDIR\\data\\dddd.img")) { spel = p; break; }
    if (spel.empty()) {
        win_melding(win_t("Ik vind de spelbestanden niet.\n\nStart Puppeteer Launcher.exe en kies daar je spel, of vul SPELMAP in in Puppeteer.ini.",
                          "I can't find the game files.\n\nStart Puppeteer Launcher.exe and choose your game there, or fill in SPELMAP in Puppeteer.ini."));
        return nullptr;
    }
    std::string elf;
    const std::string elfs[] = { arg ? arg : "", s_win_map + "\\EBOOT.elf", boven + "\\EBOOT.elf", spel + "\\USRDIR\\EBOOT.elf", spel + "\\..\\EBOOT.elf" };
    for (const std::string& p : elfs) if (!p.empty() && win_bestaat(p)) { elf = p; break; }
    if (elf.empty()) {
        win_melding(win_t("Ik vind EBOOT.elf niet.\n\nZet hem in de map van Puppeteer.exe.", "I can't find EBOOT.elf.\n\nPut it in the folder of Puppeteer.exe."));
        return nullptr;
    }
    /* Alles wat het spel zelf schrijft komt in de map "opslag" naast de exe, niets in de spelmap. */
    const std::string op = s_win_map + "\\opslag";
    CreateDirectoryA(op.c_str(), NULL);
    const char* const mappen[][2] = { { "PS3_HDD0_ROOT", "\\hdd0" }, { "PS3_HDD1_ROOT", "\\cache" },
                                      { "PS3_SAVEDATA_ROOT", "\\savedata" }, { "PS3_GAMEDATA_ROOT", "\\gamedata" } };
    for (auto& m : mappen) {
        CreateDirectoryA((op + m[1]).c_str(), NULL);
        if (!getenv(m[0])) _putenv_s(m[0], (op + m[1]).c_str());
    }
    if (!getenv("PS3_VFS_ROOT")) _putenv_s("PS3_VFS_ROOT", spel.c_str());
    if (!getenv("PS3_VERBOSE")) _putenv_s("PS3_VERBOSE", "0");
    if (!getenv("RSX_BACKEND")) _putenv_s("RSX_BACKEND", "d3d12");
    if (!getenv("RSX_PRESENT_STATS")) _putenv_s("RSX_PRESENT_STATS", "1");   /* hoe gelijkmatig de beelden op het scherm komen */
    /* Alle tekenprogramma's van het spel (de lijst uit de map "shaders", opgenomen in elk level) worden bij
     * het opstarten op de achtergrond klaargezet, en wat er klaar is wordt bewaard: niets verschijnt te laat. */
    const std::string sh = op + "\\shaders", lijst = s_win_map + "\\shaders;" + sh;
    CreateDirectoryA(sh.c_str(), NULL);
    if (!getenv("RSX_HITCH_LOG")) _putenv_s("RSX_HITCH_LOG", "90");   /* elke hapering boven 90 ms met de oorzaak in het log */
    if (!getenv("PS3RECOMP_DXBC_CACHE")) _putenv_s("PS3RECOMP_DXBC_CACHE", sh.c_str());
    if (!getenv("PS3RECOMP_SPIRV_CACHE")) _putenv_s("PS3RECOMP_SPIRV_CACHE", sh.c_str());
    if (!getenv("PS3RECOMP_PSO_LIST")) _putenv_s("PS3RECOMP_PSO_LIST", "0");
    if (!getenv("RSX_GUEST_WARM")) _putenv_s("RSX_GUEST_WARM", lijst.c_str());
    beeld::instellingen();
    invoer::start();

    CreateThread(NULL, 0, win_meetdraad, NULL, 0, NULL);
    CreateThread(NULL, 0, win_slotdraad, NULL, 0, NULL);
    MEMORYSTATUSEX ms; ms.dwLength = sizeof ms; GlobalMemoryStatusEx(&ms);
    SYSTEM_INFO si; GetSystemInfo(&si);
    fprintf(stderr, "[start] spel: %s\n[start] elf: %s\n[start] %lu processordraden, %llu MB geheugen, %llu MB vrij\n",
            spel.c_str(), elf.c_str(), si.dwNumberOfProcessors, ms.ullTotalPhys >> 20, ms.ullAvailPhys >> 20);
    return _strdup(elf.c_str());
}
