/* Puppeteer Launcher -- zoekt en controleert je eigen spel, regelt de instellingen en start Puppeteer.exe.
 * Hier zit niets van het spel in: geen code, geen beelden, geen sleutels. */
#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
using std::min; using std::max;
#include <gdiplus.h>
#include "iso.h"
#include "elf.h"
#include "rpcs3.h"
#include "sha256.h"
#include "fonts.inc"
namespace G = Gdiplus;
typedef std::wstring W;

/* ---- taal ---- */
static bool g_nl = true;
static const wchar_t* T(const wchar_t* nl, const wchar_t* en) { return g_nl ? nl : en; }

/* ---- bestanden ---- */
static W g_map;                                            /* de map van de launcher: kit, SDL2.dll */
static W g_data;                                           /* waar het gebouwde spel, de instellingen, saves en logs staan: dezelfde map, of de datamap die RecompLauncher geeft */
static bool is_er(const W& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static bool lees_alles(const W& p, std::string& uit)
{
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER n; GetFileSizeEx(h, &n); if (n.QuadPart > 64 << 20) { CloseHandle(h); return false; }
    uit.resize((size_t)n.QuadPart); DWORD k = 0; const BOOL ok = ReadFile(h, &uit[0], (DWORD)uit.size(), &k, 0); CloseHandle(h); return ok && k == uit.size();
}
/* Eerst naast het echte bestand schrijven en dan omwisselen: een halve schrijfbeurt mag niets stukmaken. */
static bool schrijf_alles(const W& p, const std::string& s)
{
    const W t = p + L".nieuw"; HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false;
    DWORD k = 0; const BOOL ok = WriteFile(h, s.data(), (DWORD)s.size(), &k, 0); CloseHandle(h);
    if (!ok || k != s.size() || !MoveFileExW(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(t.c_str()); return false; }
    return true;
}

/* ---- Puppeteer.ini: alleen de regel zelf verandert, de rest blijft staan ---- */
static std::string kaal(std::string s) { while (!s.empty() && strchr(" \t\r\n", s.back())) s.pop_back(); size_t i = 0; while (i < s.size() && strchr(" \t", s[i])) i++; return s.substr(i); }
static std::string ini_lees(const char* naam)
{
    std::string s; if (!lees_alles(g_data + L"\\Puppeteer.ini", s)) return "";
    for (size_t a = 0; a < s.size();) { size_t e = s.find('\n', a); if (e == std::string::npos) e = s.size(); const std::string r = kaal(s.substr(a, e - a)); a = e + 1;
        const size_t q = r.find('='); if (q != std::string::npos && r[0] != '#' && r[0] != ';' && kaal(r.substr(0, q)) == naam) return kaal(r.substr(q + 1)); }
    return "";
}
static bool ini_schrijf(const char* naam, const std::string& w)
{
    const W p = g_data + L"\\Puppeteer.ini"; std::string s, uit; if (is_er(p) && !lees_alles(p, s)) return false;
    const char* nl = s.empty() || s.find("\r\n") != std::string::npos ? "\r\n" : "\n"; bool klaar = false;
    for (size_t a = 0; a < s.size();) { size_t e = s.find('\n', a); if (e == std::string::npos) e = s.size() - 1; const std::string rr = s.substr(a, e + 1 - a), r = kaal(rr); a = e + 1;
        const size_t q = r.find('='); if (q != std::string::npos && r[0] != '#' && r[0] != ';' && kaal(r.substr(0, q)) == naam) { if (!klaar) uit += std::string(naam) + "=" + w + nl; klaar = true; } else uit += rr; }
    if (!klaar) { if (!uit.empty() && uit.back() != '\n') uit += nl; uit += std::string(naam) + "=" + w + nl; }
    return uit == s || schrijf_alles(p, uit);
}

/* ---- het spel zoeken en nakijken ---- */
static const char* const EBOOT_SHA = "97c16981a0f5e123c10e424bbea3c1b301adcba0c649008e3685e9270287b4bf";      /* BCES00935 v01.00 */
struct Spel { W map, elf, bin, titel; int ontbreekt = 0; bool gevonden = false, versie = false, elf_goed = false, exe = false, kit = false, oud = false, snel = false; bool klaar() const { return gevonden && versie && !ontbreekt && elf_goed && exe; } };
static Spel g_spel;
static W ansi_naar_w(const std::string& s) { W w(s.size() + 1, 0); const int n = MultiByteToWideChar(CP_ACP, 0, s.data(), (int)s.size(), &w[0], (int)w.size()); w.resize(n); return w; }
static bool w_naar_ansi(const W& w, std::string& uit)
{
    char b[MAX_PATH * 2]; BOOL fout = FALSE; int n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, w.c_str(), -1, b, sizeof b, 0, &fout);
    if (n && !fout) { uit = b; return true; }
    wchar_t kort[MAX_PATH]; if (!GetShortPathNameW(w.c_str(), kort, MAX_PATH)) return false;      /* rare tekens: dan de korte naam */
    fout = FALSE; n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, kort, -1, b, sizeof b, 0, &fout); if (!n || fout) return false; uit = b; return true;
}
static W sfo_titel(const W& p)                             /* TITLE_ID uit PARAM.SFO */
{
    std::string s; if (!lees_alles(p, s) || s.size() < 20 || memcmp(s.data(), "\0PSF", 4)) return L"";
    auto u32 = [&](size_t o) { uint32_t v = 0; if (o + 4 <= s.size()) memcpy(&v, &s[o], 4); return v; }; auto u16 = [&](size_t o) { uint16_t v = 0; if (o + 2 <= s.size()) memcpy(&v, &s[o], 2); return v; };
    const uint32_t k = u32(8), d = u32(12), n = u32(16);
    for (uint32_t i = 0; i < n && i < 200; i++) { const size_t e = 20 + 16 * i, a = (size_t)k + u16(e), b = (size_t)d + u32(e + 12); if (a >= s.size() || b >= s.size()) break;
        if (!strcmp(s.c_str() + a, "TITLE_ID")) { const std::string t(s.c_str() + b, strnlen(s.c_str() + b, std::min<size_t>(16, s.size() - b))); return W(t.begin(), t.end()); } }
    return L"";
}
static bool elf_goed(const W& p) { std::string s; return lees_alles(p, s) && sha256_hex(s.data(), s.size()) == EBOOT_SHA; }
static int ontbrekend(const W& m)
{
    static const wchar_t* const c[] = { L"11", L"12", L"13", L"21", L"22", L"23", L"31", L"32", L"33", L"41", L"42", L"43", L"51", L"52", L"53", L"61", L"62", L"63", L"71", L"72", L"73", L"74" };
    const W d = m + L"\\USRDIR\\data\\"; int n = 0;
    for (auto x : c) { n += !is_er(d + L"a" + x + L".img.dc"); n += !is_er(d + L"c" + x + L".paz"); }
    for (auto x : { L"dddd.img", L"rou_hed.img.dc", L"sound\\stream\\fs_bgm.sgb", L"sound\\stream\\fs_demo.sgb", L"sound\\stream\\fs_amb_f.sgb", L"sound\\stream\\fs_amb_r.sgb" }) n += !is_er(d + x);
    bool taal = false; for (int i = 0; i < 30 && !taal; i++) { wchar_t b[8]; wsprintfW(b, L"%02d", i); taal = is_er(d + b + L"\\other.img.dc"); }
    return n + !taal;
}
static void zoek_spel()                                    /* zelfde volgorde als Puppeteer.exe zelf */
{
    Spel s; const W b = g_map + L"\\..", eigen = g_data + L"\\EBOOT.elf"; const W vast = ansi_naar_w(ini_lees("SPELMAP"));
    for (const W& p : { vast, g_data + L"\\disc", g_map + L"\\disc", b + L"\\disc", g_map, b, g_map + L"\\disc\\PS3_GAME", b + L"\\disc\\PS3_GAME", g_map + L"\\PS3_GAME", b + L"\\PS3_GAME" })
        if (!p.empty() && is_er(p + L"\\USRDIR\\data\\dddd.img")) { s.map = p; s.gevonden = true; break; }
    if (s.gevonden) {
        s.titel = sfo_titel(s.map + L"\\PARAM.SFO"); s.versie = s.titel.empty() || s.titel == L"BCES00935"; s.ontbreekt = ontbrekend(s.map);
        for (const W& p : { eigen, g_map + L"\\EBOOT.elf", b + L"\\EBOOT.elf", s.map + L"\\USRDIR\\EBOOT.elf", s.map + L"\\..\\EBOOT.elf" }) if (is_er(p)) { s.elf = p; s.elf_goed = elf_goed(p); if (s.elf_goed) break; }
        if (const W p = s.map + L"\\USRDIR\\EBOOT.BIN"; is_er(p)) s.bin = p;
        s.versie |= s.elf_goed;                            /* precies dezelfde code: dan is een andere uitgave ook goed */
    }
    /* Puppeteer.exe wordt hier gemaakt uit het eigen spel (map kit). Het .txt-bestand ernaast zegt met welk bouwpakket. */
    s.kit = is_er(g_map + L"\\kit\\build_game.py") && is_er(g_map + L"\\kit\\python\\python.exe"); s.exe = is_er(g_data + L"\\Puppeteer.exe"); std::string stempel, kit;
    if (s.exe && s.kit && lees_alles(g_data + L"\\Puppeteer.exe.txt", stempel) && lees_alles(g_map + L"\\kit\\kit.txt", kit)) { const std::string k = kaal(kit); s.oud = k.size() > 7 && stempel.find(k) == std::string::npos;
        /* de vorige keer bewaarde stukken passen nog: bijwerken is dan een kwestie van tellen */
        std::string code, deel; if (s.oud && lees_alles(g_map + L"\\kit\\code.txt", code) && lees_alles(g_data + L"\\parts\\parts.json", deel)) s.snel = kaal(code).size() > 7 && deel.find("\"" + kaal(code) + " ") != std::string::npos; }
    g_spel = s;
}
static W zoek_onder(const W& m, int diep)                  /* de gekozen map mag ook erboven liggen */
{
    if (is_er(m + L"\\USRDIR\\data\\dddd.img")) return m;
    if (m.size() > 7 && !lstrcmpiW(m.c_str() + m.size() - 7, L"\\USRDIR") && is_er(m + L"\\data\\dddd.img")) return m.substr(0, m.size() - 7);
    if (diep <= 0) return L"";
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((m + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return L""; W r;
    do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && f.cFileName[0] != '.') r = zoek_onder(m + L"\\" + f.cFileName, diep - 1); while (r.empty() && FindNextFileW(h, &f));
    FindClose(h); return r;
}

/* ---- toestand ---- */
enum Scherm { HOOFD, KIEZEN, BEZIG, BOUWEN };
static Scherm g_scherm = HOOFD; static W g_melding; static bool g_fout, g_gecrasht; static HWND g_w; static HANDLE g_proces;
static float g_open = 0, g_doel = 1; static bool g_start_na; static DWORD g_vorig; static float g_tijd;
static std::atomic<int> g_iso_deel{ 0 }, g_iso_klaar{ 0 }; static std::atomic<bool> g_iso_stop{ false }; static HANDLE g_iso_draad; static W g_iso_pad, g_iso_doel; static iso::Fout g_iso_fout;
static void meld(const W& t, bool fout = false) { g_melding = t; g_fout = fout; }
static void ga_na() { g_scherm = g_spel.klaar() ? HOOFD : KIEZEN; }
static std::atomic<int> g_elf_klaar{ 0 }; static HANDLE g_elf_draad; static elf::Fout g_elf_fout; static W g_elf_keus, g_elf_bin; static bool g_elf_bezig, g_geen_rpcs3, g_info, g_haal, g_geen_vc; static rpcs3::Fout g_haal_fout; static std::atomic<int> g_haal_deel{ -1 };      /* -1: nu niet aan het ophalen */
static bool onthoud_map(const W& m) { std::string a; if (!w_naar_ansi(m, a) || !ini_schrijf("SPELMAP", a)) { meld(T(L"Ik kan je keuze niet bewaren in Puppeteer.ini.", L"I can't save your choice in Puppeteer.ini."), true); return false; } return true; }

static W kies(bool map, const wchar_t* titel, const wchar_t* soort, const wchar_t* filter)
{
    IFileOpenDialog* d = 0; W r; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, 0, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, (void**)&d))) return r;
    DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_FORCEFILESYSTEM | (map ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST)); d->SetTitle(titel);
    if (!map) { const COMDLG_FILTERSPEC f[] = { { soort, filter } }; d->SetFileTypes(1, f); }
    IShellItem* i = 0; if (SUCCEEDED(d->Show(g_w)) && SUCCEEDED(d->GetResult(&i))) { PWSTR p = 0; if (SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) { r = p; CoTaskMemFree(p); } i->Release(); }
    d->Release(); return r;
}
/* ---- EBOOT.BIN van de speler omzetten met zijn eigen RPCS3 ---- */
static W elf_werk() { return g_data + L"\\eboot-tijdelijk"; }
static W haal_map() { return g_data + L"\\rpcs3-tijdelijk"; }
static void elf_doe()
{
    g_haal_fout = rpcs3::GOED;
    if (g_haal) {
        g_haal_deel = 0; g_haal_fout = rpcs3::ophalen(haal_map(), g_haal_deel, g_iso_stop); g_haal_deel = -1; g_elf_keus = haal_map() + L"\\rpcs3.exe";
        if (g_haal_fout == rpcs3::GOED) g_elf_fout = elf::omzetten(g_elf_keus, {}, g_elf_bin, elf_werk(), g_iso_stop, true); else g_elf_fout = g_haal_fout == rpcs3::GESTOPT ? elf::GESTOPT : elf::MISLUKT;
        rpcs3::weg(haal_map()); if (g_elf_fout != elf::GOED) { DeleteFileW((elf_werk() + L"\\EBOOT.elf").c_str()); RemoveDirectoryW(elf_werk().c_str()); }
        return;
    }
    std::vector<W> bij = { g_data, g_map }; if (!g_iso_pad.empty()) bij.insert(bij.begin(), g_iso_pad.substr(0, g_iso_pad.find_last_of(L'\\'))); if (!g_spel.map.empty()) bij.insert(bij.begin(), g_spel.map);
    g_elf_fout = elf::omzetten(g_elf_keus, bij, g_elf_bin, elf_werk(), g_iso_stop);
    if (g_elf_fout != elf::GOED) { DeleteFileW((elf_werk() + L"\\EBOOT.elf").c_str()); RemoveDirectoryW(elf_werk().c_str()); }
}
static DWORD WINAPI elf_draad(LPVOID) { elf_doe(); g_elf_klaar = 1; return 0; }
/* Welke uitgave is dit? Alleen nummers en controlesommen, niets van het spel zelf. Zo kan een speler helpen met een andere versie. */
static void schrijf_info(const std::string& e)
{
    auto b = [&](size_t o, int n) { uint64_t v = 0; for (int i = 0; i < n && o + i < e.size(); i++) v = v << 8 | (uint8_t)e[o + i]; return v; };
    std::string t = "Puppeteer: Recompiled - which version is this?\r\nThis file holds only numbers, nothing of the game itself.\r\n\r\ntitle " + std::string(g_spel.titel.begin(), g_spel.titel.end()) + "\r\nsize " + std::to_string(e.size()) + "\r\nsha256 " + sha256_hex(e.data(), e.size()) + "\r\n";
    if (e.size() > 64 && !memcmp(e.data(), "\x7f" "ELF", 4)) { const uint64_t ph = b(32, 8), n = b(56, 2); for (uint64_t i = 0; i < n && i < 16; i++) { const uint64_t p = ph + i * 56, van = b(p + 8, 8), l = b(p + 32, 8); if (van > e.size() || l > e.size() - van) break; char r[160]; snprintf(r, sizeof r, "part %d type %llx at %llx size %llx ", (int)i, (unsigned long long)b(p, 4), (unsigned long long)b(p + 16, 8), (unsigned long long)l); t += r + sha256_hex(e.data() + van, (size_t)l) + "\r\n"; } }
    g_info = schrijf_alles(g_data + L"\\version-info.txt", t);
}
/* het resultaat overnemen: 0 goed, 1 andere versie, 2 kan niet schrijven */
static int elf_neem()
{
    const W u = elf_werk() + L"\\EBOOT.elf", d = g_data + L"\\EBOOT.elf"; std::string e; int r = 1;
    if (lees_alles(u, e)) { if (sha256_hex(e.data(), e.size()) == EBOOT_SHA) { if (is_er(d) && !elf_goed(d)) MoveFileExW(d.c_str(), (g_data + L"\\EBOOT-oud.elf").c_str(), MOVEFILE_REPLACE_EXISTING); r = MoveFileExW(u.c_str(), d.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) ? 0 : 2; } else schrijf_info(e); }
    DeleteFileW(u.c_str()); RemoveDirectoryW(elf_werk().c_str()); return r;
}
static void start_elf(const W& rpcs3, const W& bin, bool haal = false)
{
    if (g_elf_draad || bin.empty()) return; g_elf_keus = rpcs3; g_elf_bin = bin; g_haal = haal; g_elf_klaar = 0; g_iso_stop = false; g_geen_rpcs3 = g_info = g_geen_vc = false; g_melding.clear(); g_elf_bezig = true; g_scherm = BEZIG;
    g_elf_draad = CreateThread(0, 0, elf_draad, 0, 0, 0); if (!g_elf_draad) { g_elf_bezig = false; g_scherm = KIEZEN; meld(T(L"Dat lukt nu niet. Probeer het nog eens.", L"That doesn't work right now. Please try again."), true); }
}
static void elf_af()
{
    WaitForSingleObject(g_elf_draad, INFINITE); CloseHandle(g_elf_draad); g_elf_draad = 0; g_elf_klaar = 0; g_elf_bezig = false; W m; bool f = true;
    switch (g_elf_fout) {
    case elf::GOED: { const int r = elf_neem(); if (r == 1 && g_spel.versie) m = T(L"Deze kopie is veranderd of heeft een update. Alleen het origineel van de schijf werkt (versie 1.00).", L"This copy has been changed or updated. Only the original from the disc works (version 1.00)."); else if (r == 1) m = T(L"Deze uitgave van het spel werkt nog niet, alleen de Europese schijf (BCES00935, versie 1.00).", L"This edition of the game doesn't work yet, only the European disc (BCES00935, version 1.00)."); else if (r) m = T(L"Ik kan niet in deze map schrijven.", L"I can't write to this folder."); break; }
    case elf::GESTOPT: m = T(L"Gestopt.", L"Stopped."); f = false; break;
    case elf::GEEN_RPCS3: g_geen_rpcs3 = true; m = T(L"De code op je schijf is versleuteld. Het gratis programma RPCS3 kan hem openen. Zal ik dat ophalen bij de makers? Daarna ruim ik het weer op.", L"The code on your disc is encrypted. The free program RPCS3 can open it. Shall I get it from its makers? I'll remove it again afterwards."); break;
    case elf::TE_OUD: g_geen_rpcs3 = true; m = T(L"Je RPCS3 is hier te oud voor. Zal ik even de nieuwste ophalen bij de makers? Je eigen RPCS3 blijft zoals hij is.", L"Your RPCS3 is too old for this. Shall I get the newest one from its makers? Your own RPCS3 stays as it is."); break;
    case elf::STAAT_OPEN: m = T(L"RPCS3 staat nog open. Sluit het en probeer opnieuw.", L"RPCS3 is still open. Close it and try again."); break;
    default: g_geen_rpcs3 = true;
        if (g_haal_fout == rpcs3::GEEN_NET) m = T(L"Ik kan RPCS3 nu niet ophalen. Kijk je internet na en probeer opnieuw, of download het zelf.", L"I can't get RPCS3 right now. Check your internet and try again, or download it yourself.");
        else if (g_haal_fout == rpcs3::KLOPT_NIET) m = T(L"De download van RPCS3 klopte niet, dus ik gebruik hem niet. Probeer opnieuw, of download het zelf.", L"The download of RPCS3 wasn't right, so I won't use it. Try again, or download it yourself.");
        else if (g_haal_fout == rpcs3::SCHRIJF) m = T(L"Ik kan RPCS3 niet uitpakken. Is je schijf vol, of mag ik hier niet schrijven?", L"I can't unpack RPCS3. Is your drive full, or can't I write here?");
        else if (!rpcs3::heeft_vc()) { g_geen_vc = true; m = T(L"RPCS3 heeft Visual C++ van Microsoft nodig, en dat ontbreekt op je pc. Installeer het (gratis) en probeer opnieuw.", L"RPCS3 needs Microsoft's Visual C++, which is missing on your PC. Install it (free) and try again."); }
        else if (g_haal) m = T(L"RPCS3 kon EBOOT.BIN niet openen. Je virusscanner houdt het misschien tegen.", L"RPCS3 couldn't open EBOOT.BIN. Your virus scanner may be blocking it.");
        else m = T(L"Jouw RPCS3 kon EBOOT.BIN niet openen. Zal ik een verse ophalen bij de makers? Je eigen RPCS3 blijft zoals hij is.", L"Your RPCS3 couldn't open EBOOT.BIN. Shall I get a fresh one from its makers? Your own RPCS3 stays as it is.");
    }
    if (!g_spel.versie && g_elf_fout != elf::GOED && g_elf_fout != elf::GESTOPT) { g_geen_rpcs3 = false; m = T(L"Deze uitgave van het spel werkt nog niet, alleen de Europese schijf (BCES00935, versie 1.00).", L"This edition of the game doesn't work yet, only the European disc (BCES00935, version 1.00)."); }
    zoek_spel(); ga_na(); if (!m.empty()) meld(m, f);
}
/* na het kiezen van een spel gaat het vanzelf verder */
static void gekozen() { g_geen_rpcs3 = g_info = false; zoek_spel(); ga_na(); if (g_spel.gevonden && !g_spel.elf_goed && !g_spel.bin.empty()) start_elf(L"", g_spel.bin); }
static void kies_map()
{
    const W m = kies(true, T(L"Kies de map met je eigen spel", L"Choose the folder with your own game"), 0, 0); if (m.empty()) return;
    const W s = zoek_onder(m, 3);
    if (s.empty()) return meld(T(L"In die map vind ik geen Puppeteer. Kies de map waar PS3_GAME of USRDIR in zit.", L"I can't find Puppeteer in that folder. Choose the folder that contains PS3_GAME or USRDIR."), true);
    if (!onthoud_map(s)) return;
    g_melding.clear(); gekozen();
}
static DWORD WINAPI iso_draad(LPVOID) { g_iso_fout = iso::uitpakken(g_iso_pad, g_iso_doel, g_iso_deel, g_iso_stop); g_iso_klaar = 1; return 0; }
static W pkg_titel(const W& p)                             /* het nummer staat leesbaar vooraan in een pkg */
{
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return L""; char b[0x60] = {}; DWORD n = 0; ReadFile(h, b, sizeof b, &n, 0); CloseHandle(h);
    if (n < sizeof b || memcmp(b, "\x7fPKG", 4)) return L""; W t; for (int i = 0x37; i < 0x40; i++) if (isalnum((unsigned char)b[i])) t += (wchar_t)b[i]; return t.empty() ? L"PSN" : t;
}
static void kies_iso()
{
    const W p = kies(false, T(L"Kies de ISO van je eigen spel", L"Choose the ISO of your own game"), L"ISO", L"*.iso;*.pkg"); if (p.empty()) return;
    if (const W i = pkg_titel(p); !i.empty()) return meld(W(T(L"Dit is een pkg, de digitale versie (", L"This is a pkg, the digital version (")) + i + T(L"). Die werkt nog niet, alleen de Europese schijf. Wil je helpen? Installeer hem in RPCS3 en kies dan hier de map van het spel.", L"). It doesn't work yet, only the European disc. Want to help? Install it in RPCS3, then choose the game's folder here."), true);
    g_iso_doel = g_data + L"\\disc"; for (int i = 2; is_er(g_iso_doel); i++) g_iso_doel = g_data + L"\\disc-" + std::to_wstring(i);     /* nooit over iets bestaands heen */
    g_iso_pad = p; g_iso_deel = 0; g_iso_klaar = 0; g_iso_stop = false; g_melding.clear(); g_scherm = BEZIG; g_iso_draad = CreateThread(0, 0, iso_draad, 0, 0, 0);
    if (!g_iso_draad) { g_scherm = KIEZEN; meld(T(L"Uitpakken lukt nu niet. Probeer het nog eens.", L"Can't unpack right now. Please try again."), true); }
}
static void iso_af()
{
    WaitForSingleObject(g_iso_draad, INFINITE); CloseHandle(g_iso_draad); g_iso_draad = 0; g_iso_klaar = 0;
    switch (g_iso_fout) {
    case iso::GOED: onthoud_map(g_iso_doel); break;
    case iso::GESTOPT: meld(T(L"Uitpakken gestopt.", L"Unpacking stopped.")); break;
    case iso::GEEN_PLAATS: meld(T(L"Er is niet genoeg plaats op je schijf om het spel uit te pakken.", L"There is not enough disk space to unpack the game."), true); break;
    case iso::GEEN_SPEL: meld(T(L"In deze ISO zit geen Puppeteer.", L"This ISO does not contain Puppeteer."), true); break;
    case iso::VERSLEUTELD: meld(T(L"Deze ISO is versleuteld. Zet het sleutelbestand van je schijf ernaast (zelfde naam, maar .dkey of .key) en kies hem opnieuw.", L"This ISO is encrypted. Put your disc's key file next to it (same name, but .dkey or .key) and choose it again."), true); break;
    case iso::FOUTE_SLEUTEL: meld(T(L"Het sleutelbestand naast deze ISO hoort niet bij deze schijf.", L"The key file next to this ISO doesn't belong to this disc."), true); break;
    default: meld(T(L"Uitpakken is mislukt. Misschien is de ISO beschadigd of de schijf vol.", L"Unpacking failed. The ISO may be damaged or the disk full."), true);
    }
    if (g_iso_fout == iso::GOED) return gekozen(); zoek_spel(); ga_na();
}
static void kies_elf()
{
    const W p = kies(false, T(L"Kies rpcs3.exe, of een EBOOT.elf die je al hebt", L"Choose rpcs3.exe, or an EBOOT.elf you already have"), L"rpcs3.exe, EBOOT.elf", L"*.exe;*.elf"); if (p.empty()) return;
    if (p.size() > 4 && !lstrcmpiW(p.c_str() + p.size() - 4, L".exe")) return start_elf(p, g_spel.bin);
    if (!elf_goed(p)) return meld(T(L"Dat is niet de juiste EBOOT.elf. Hij moet van de Europese versie 1.00 komen.", L"That is not the right EBOOT.elf. It must come from the European version 1.00."), true);
    const W d = g_data + L"\\EBOOT.elf"; if (is_er(d) && lstrcmpiW(d.c_str(), p.c_str())) MoveFileExW(d.c_str(), (g_data + L"\\EBOOT-oud.elf").c_str(), MOVEFILE_REPLACE_EXISTING);
    if (lstrcmpiW(d.c_str(), p.c_str()) && !CopyFileW(p.c_str(), d.c_str(), TRUE)) return meld(T(L"Ik kan EBOOT.elf niet naar deze map kopi\u00ebren.", L"I can't copy EBOOT.elf to this folder."), true);
    g_melding.clear(); zoek_spel(); ga_na();
}
/* ---- het spel maken: kit\\build_game.py doet het werk en zegt hoever het is ("progress 0.42 tekst" of "error tekst") ---- */
static HANDLE g_bouw_taak, g_bouw_proces, g_bouw_draad, g_bouw_pijp; static CRITICAL_SECTION g_slot; static std::string g_bouw_fout; static std::atomic<int> g_bouw_deel{ 0 }, g_bouw_min{ -1 }, g_bouw_stap{ 0 }, g_bouw_klaar{ 0 }; static bool g_bouw_stop; static DWORD g_bouw_start;
static void bouw_regel(const std::string& r)
{
    if (!r.compare(0, 9, "progress ")) {
        g_bouw_deel = (int)(atof(r.c_str() + 9) * 1000); const size_t a = r.find(", about "); g_bouw_min = a == std::string::npos ? -1 : atoi(r.c_str() + a + 8);
        g_bouw_stap = r.find("Checking") != std::string::npos ? 0 : r.find("Translating") != std::string::npos ? 1 : r.find("Building") != std::string::npos ? 2 : 3;
    } else if (!r.compare(0, 6, "error ")) { EnterCriticalSection(&g_slot); g_bouw_fout = r.substr(6); LeaveCriticalSection(&g_slot); }
}
static DWORD WINAPI bouw_draad(LPVOID)
{
    HANDLE log = CreateFileW((g_data + L"\\Puppeteer-build-log.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
    std::string r; char b[1024]; DWORD n, k; while (ReadFile(g_bouw_pijp, b, sizeof b, &n, 0) && n) { if (log != INVALID_HANDLE_VALUE) WriteFile(log, b, n, &k, 0); for (DWORD i = 0; i < n; i++) if (b[i] == '\n') { bouw_regel(kaal(r)); r.clear(); } else r += b[i]; }
    if (log != INVALID_HANDLE_VALUE) CloseHandle(log); WaitForSingleObject(g_bouw_proces, INFINITE); g_bouw_klaar = 1; return 0;
}
static W bouw_opdracht() { return L"\"" + g_map + L"\\kit\\python\\python.exe\" -I -B -X utf8 \"" + g_map + L"\\kit\\build_game.py\" --elf \"" + g_spel.elf + L"\" --out \"" + g_data + L"\\Puppeteer.exe\" --work \"" + g_data + L"\\build\""; }
static void bouw()
{
    if (g_bouw_proces || !g_spel.elf_goed || !g_spel.kit) return;
    g_melding.clear(); g_bouw_fout.clear(); g_bouw_deel = 0; g_bouw_min = -1; g_bouw_stap = 0; g_bouw_klaar = 0; g_bouw_stop = false; g_bouw_start = GetTickCount();
    SECURITY_ATTRIBUTES sa = { sizeof sa, 0, TRUE }; HANDLE uit = 0; if (!CreatePipe(&g_bouw_pijp, &uit, &sa, 0)) return; SetHandleInformation(g_bouw_pijp, HANDLE_FLAG_INHERIT, 0);
    HANDLE niets = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, 0);
    /* alles in een taak: stopt de launcher, dan stoppen de compilers ook */
    g_bouw_taak = CreateJobObjectW(0, 0); JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {}; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(g_bouw_taak, JobObjectExtendedLimitInformation, &li, sizeof li);
    STARTUPINFOW si = { sizeof si }; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = niets; si.hStdOutput = si.hStdError = uit; PROCESS_INFORMATION pi; const W py = g_map + L"\\kit\\python\\python.exe";
    W c = bouw_opdracht();
    const BOOL ok = CreateProcessW(py.c_str(), &c[0], 0, 0, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, 0, g_map.c_str(), &si, &pi); CloseHandle(uit); CloseHandle(niets);
    if (!ok) { CloseHandle(g_bouw_pijp); CloseHandle(g_bouw_taak); g_bouw_taak = 0; return meld(T(L"Het bouwen start niet. Misschien houdt je virusscanner het tegen.", L"Building won't start. Your virus scanner may be blocking it."), true); }
    AssignProcessToJobObject(g_bouw_taak, pi.hProcess); ResumeThread(pi.hThread); CloseHandle(pi.hThread); g_bouw_proces = pi.hProcess; g_scherm = BOUWEN;
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);     /* niet in slaap vallen onder het bouwen */
    g_bouw_draad = CreateThread(0, 0, bouw_draad, 0, 0, 0);
}
static void bouw_stop() { if (g_bouw_proces) { g_bouw_stop = true; TerminateJobObject(g_bouw_taak, 9); } }
static void bouw_af()
{
    WaitForSingleObject(g_bouw_draad, INFINITE); DWORD c = 1; GetExitCodeProcess(g_bouw_proces, &c); CloseHandle(g_bouw_draad); CloseHandle(g_bouw_proces); CloseHandle(g_bouw_pijp); CloseHandle(g_bouw_taak); g_bouw_draad = g_bouw_proces = g_bouw_pijp = g_bouw_taak = 0; g_bouw_klaar = 0;
    SetThreadExecutionState(ES_CONTINUOUS); zoek_spel();
    if (g_bouw_stop) meld(T(L"Gestopt. De volgende keer gaat het verder waar het was.", L"Stopped. Next time it continues where it was."));
    else if (!c && g_spel.exe) { meld(T(L"Je spel is klaar. Veel plezier!", L"Your game is ready. Have fun!")); FLASHWINFO f = { sizeof f, g_w, FLASHW_ALL | FLASHW_TIMERNOFG, 3, 0 }; FlashWindowEx(&f); }
    else {
        EnterCriticalSection(&g_slot); const std::string f = g_bouw_fout; LeaveCriticalSection(&g_slot);
        if (f.find("Not enough disk") != std::string::npos || f.find("No space left") != std::string::npos) meld(T(L"Er is niet genoeg plaats op je schijf. Maak minstens 3 GB vrij en probeer opnieuw.", L"There is not enough disk space. Free up at least 3 GB and try again."), true);
        else if (f.find("Permission denied") != std::string::npos || f.find("WinError 5") != std::string::npos) meld(T(L"Windows of je virusscanner houdt het bouwen tegen. Zet deze map op een gewone plek, bijvoorbeeld in Documenten.", L"Windows or your virus scanner is blocking the build. Put this folder in a normal place, such as Documents."), true);
        else { meld(T(L"Het bouwen is mislukt. Probeer het nog eens; het gaat verder waar het was.", L"Building failed. Try again; it continues where it was."), true); g_gecrasht = false; }
    }
    if (g_spel.exe && !g_spel.oud && !g_fout) ga_na(); else g_scherm = KIEZEN;
}
/* Vlak voor het spelen: de lijst met tekenprogramma's uit het eigen spel halen (effects/make_effects.py, minder dan een tel).
 * Het spel zet ze dan bij het opstarten klaar; zonder lijst hapert het beeld telkens als er een nieuw effect in beeld komt. */
static void voor_start()
{
    if (!GetEnvironmentVariableW(L"RSX_HITCH_LOG", 0, 0)) SetEnvironmentVariableW(L"RSX_HITCH_LOG", L"50"); if (!GetEnvironmentVariableW(L"RSX_GPU_TIME", 0, 0)) SetEnvironmentVariableW(L"RSX_GPU_TIME", L"1");      /* voor het logboek: haperingen en de tijd van de videokaart */
    /* een spel van voor 0.1.5 liet soms een beeld een tik te laat door; zo doet het dat veel minder tot de speler bijwerkt */
    if (g_spel.oud && !GetEnvironmentVariableW(L"PS3RECOMP_GCM_FLIP_PACING", 0, 0)) SetEnvironmentVariableW(L"PS3RECOMP_GCM_FLIP_PACING", L"adaptive"); else if (!g_spel.oud) SetEnvironmentVariableW(L"PS3RECOMP_GCM_FLIP_PACING", 0);
    const W py = g_map + L"\\kit\\python\\python.exe", m = g_map + L"\\effects", uit = g_data + L"\\shaders"; std::string wil, is; if (!is_er(py) || g_spel.map.empty() || !lees_alles(m + L"\\version.txt", wil)) return;
    if (lees_alles(uit + L"\\effects.txt", is) && kaal(is) == kaal(wil) && is_er(uit + L"\\guest_programs.bin")) return;
    W c = L"\"" + py + L"\" -I -B -X utf8 \"" + m + L"\\make_effects.py\" --data \"" + g_spel.map + L"\\USRDIR\\data\" --elf \"" + (g_spel.elf.empty() ? g_data + L"\\EBOOT.elf" : g_spel.elf) + L"\" --out \"" + uit + L"\"";
    STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; if (!CreateProcessW(py.c_str(), &c[0], 0, 0, FALSE, CREATE_NO_WINDOW, 0, g_data.c_str(), &si, &pi)) return;
    if (WaitForSingleObject(pi.hProcess, 30000) == WAIT_TIMEOUT) TerminateProcess(pi.hProcess, 1); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}
static void start_spel()
{
    voor_start();
    STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; W c = L"\"" + g_data + L"\\Puppeteer.exe\"";
    if (!CreateProcessW((g_data + L"\\Puppeteer.exe").c_str(), &c[0], 0, 0, FALSE, 0, 0, g_data.c_str(), &si, &pi)) { g_doel = 1; return meld(T(L"Puppeteer.exe start niet. Misschien houdt je virusscanner hem tegen.", L"Puppeteer.exe won't start. Your virus scanner may be blocking it."), true); }
    AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); g_proces = pi.hProcess; ShowWindow(g_w, SW_HIDE);
}
static void speel() { if (!g_spel.klaar() || g_start_na || g_proces) return; zoek_spel(); if (!g_spel.klaar()) return ga_na(); g_melding.clear(); g_gecrasht = false; g_start_na = true; g_doel = 0; }
static void spel_af()
{
    DWORD c = 0; GetExitCodeProcess(g_proces, &c); CloseHandle(g_proces); g_proces = 0; g_gecrasht = c == 3 || c >= 0x80000000u;     /* 3 = de eigen foutmelding van het spel */
    if (g_gecrasht) meld(T(L"Het spel is met een fout gestopt.", L"The game stopped with an error."), true);
    g_open = 0; g_doel = 1; zoek_spel(); ga_na(); g_vorig = GetTickCount(); ShowWindow(g_w, SW_SHOW); SetForegroundWindow(g_w);
}

/* ---- instellingen ---- */
struct Keuze { const char* w; const wchar_t *nl, *en; };
struct Instel { const char* naam; const wchar_t *nl, *en; int vast; std::vector<Keuze> k; int nu = 0; };
static std::vector<Instel> g_ins = {
    { "RESOLUTIE", L"Resolutie", L"Resolution", 1, { { "720p", L"720p (PS3)", L"720p (PS3)" }, { "1080p", L"1080p", L"1080p" }, { "1440p", L"1440p", L"1440p" }, { "2160p", L"4K", L"4K" } } },
    { "BEELDEN", L"Beelden/seconde", L"Frame rate", 1, { { "30", L"30 (PS3)", L"30 (PS3)" }, { "60", L"60", L"60" } } },
    { "LICHT", L"Theaterlicht", L"Theatre lighting", 1, { { "uit", L"Uit", L"Off" }, { "mooi", L"Mooi", L"Nice" }, { "ultra", L"Ultra", L"Ultra" } } },
    { "RSX_DISPLAY", L"Scherm", L"Display", 0, { { "borderless", L"Volledig", L"Full screen" }, { "windowed", L"Venster", L"Window" } } },
    { "TAAL", L"Menutaal", L"Menu language", 1, { { "en", L"English", L"English" }, { "nl", L"Nederlands", L"Nederlands" } } },
    { "PS3_LANG", L"Taal van het spel", L"Game language", 0, { { "", L"Windows", L"Windows" }, { "en-gb", L"English", L"English" }, { "fr", L"Fran\u00e7ais", L"Fran\u00e7ais" }, { "de", L"Deutsch", L"Deutsch" }, { "es", L"Espa\u00f1ol", L"Espa\u00f1ol" }, { "it", L"Italiano", L"Italiano" }, { "nl", L"Nederlands", L"Nederlands" }, { "pt", L"Portugu\u00eas", L"Portugu\u00eas" }, { "pl", L"Polski", L"Polski" }, { "ru", L"\u0420\u0443\u0441\u0441\u043a\u0438\u0439", L"\u0420\u0443\u0441\u0441\u043a\u0438\u0439" }, { "da", L"Dansk", L"Dansk" }, { "no", L"Norsk", L"Norsk" }, { "sv", L"Svenska", L"Svenska" }, { "fi", L"Suomi", L"Suomi" }, { "tr", L"T\u00fcrk\u00e7e", L"T\u00fcrk\u00e7e" } } },      /* de talen op de Europese schijf */
};
static void lees_ins()
{
    for (auto& i : g_ins) { const std::string v = ini_lees(i.naam); i.nu = i.vast; for (size_t k = 0; k < i.k.size(); k++) if (!_stricmp(v.c_str(), i.k[k].w)) i.nu = (int)k; }
    if (ini_lees("TAAL").empty()) g_ins[4].nu = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_DUTCH;      /* nog niets gekozen: de taal van Windows */
    g_nl = g_ins[4].nu == 1;
}
static void zet(int i, int d)
{
    auto& s = g_ins[i]; const int n = (int)s.k.size(), oud = s.nu; s.nu = (s.nu + d + n) % n;
    if (!ini_schrijf(s.naam, s.k[s.nu].w)) { s.nu = oud; return meld(T(L"Ik kan niet in Puppeteer.ini schrijven.", L"I can't write to Puppeteer.ini."), true); }
    if (i == 4) { g_nl = s.nu == 1; g_melding.clear(); }
}

/* ---- tekenen ---- */
static const int LW = 1000, LH = 620;                      /* maten zonder schermschaal */
static float S = 1; static int PW, PH; static HDC g_dc; static uint32_t* g_px; static std::vector<uint32_t> g_toneel, g_decor; static float g_decor_open = -1;
struct Vlak { float x, y, b, h; std::function<void()> doe; std::function<void(int)> zij; };
static std::vector<Vlak> g_v; static int g_onder = -1, g_fokus = -1; static bool g_toets;
static G::PrivateFontCollection* g_fc[3]; static G::FontFamily* g_ff[3]; static int g_fs[3];
enum { TITEL, TEKST, VET };
static const G::ARGB GOUD = 0xFFF0CD84, CREME = 0xFFF6E9D6, DOF = 0xFFB9A48F, ROOD = 0xFFFF9C86, GROEN = 0xFFA9DD9A;
static inline uint32_t rgb(float r, float g, float b) { auto k = [](float v) { return (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v); }; return 0xFF000000u | k(r) << 16 | k(g) << 8 | k(b); }
static float korrel(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return ((h ^ h >> 16) & 255) / 255.f - .5f; }
static float glad(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static void maak_toneel()
{
    g_toneel.resize(PW * PH); const float vl = 508;
    for (int py = 0; py < PH; py++) for (int px = 0; px < PW; px++) {
        const float x = px / S, y = py / S, n = korrel(px, py) * 3;
        float r, g, b; const float mx = (x - 500) / 500;
        const float bundel = [&] { const float t = (y + 40) / 560, half = 70 + 250 * t, d = fabsf(x - 500) / half; return (1 - glad(.55f, 1.05f, d)) * (1 - .45f * t); }();
        if (y < vl) { const float v = 1 - .75f * fabsf(mx); r = 17 * v + 5; g = 9 * v + 3; b = 26 * v + 9; r += 46 * bundel; g += 34 * bundel; b += 40 * bundel; }
        else {                                             /* houten vloer in perspectief */
            const float z = (y - vl) / (LH - vl), u = (x - 500) / (.55f + .75f * z) / 62; const float naad = fabsf(u - roundf(u)), pl = korrel((int)floorf(u + .5f), 7) * .35f;
            float v = (.5f + .5f * z) * (1 + pl) * (naad < .018f ? .35f : 1) * (1 + .06f * sinf(u * 40 + z * 9)); r = 74 * v; g = 42 * v; b = 27 * v;
            const float e = ((x - 500) / 330) * ((x - 500) / 330) + ((y - 556) / 44) * ((y - 556) / 44), l = 1 - glad(.35f, 1.15f, e); r *= .5f + 1.75f * l; g *= .5f + 1.65f * l; b *= .5f + 1.5f * l;
        }
        g_toneel[py * PW + px] = rgb(r + n, g + n, b + n);
    }
}
/* o = 0 dicht, 1 open. De plooien schuiven in elkaar als het doek opzij gaat. */
static void maak_decor(float o)
{
    g_decor = g_toneel; const float e = 1 - (1 - o) * (1 - o) * (1 - o);
    for (int py = 0; py < PH; py++) {
        const float y = py / S, b = 502 - e * (402 - 26 * glad(250, 620, y) - 10 * sinf(y * .011f)), licht = .62f + .38f * (1 - fabsf(y - 300) / 330);
        for (int px = 0; px < PW; px++) {
            const float x = px / S, q = x < 500 ? x : LW - x; uint32_t& p = g_decor[py * PW + px];
            if (q > b) { const float s = 1 - glad(0, 34, q - b); if (s > 0 && e > .02f) { const float f = 1 - .6f * s; p = rgb((p >> 16 & 255) * f, (p >> 8 & 255) * f, (p & 255) * f); } continue; }
            const float u = q / b, v = .5f + .5f * sinf(6.2832f * (u * 7.5f + .10f * sinf(u * 11) + .012f * sinf(y * .02f))), w = powf(v, 1.5f), rand = glad(0, 9, b - q);
            const float k = (.13f + .87f * w) * licht * (.45f + .55f * u) * (.55f + .45f * rand), n = korrel(px, py) * 4;
            if (y > 598 - 3 * v && y < 611) p = rgb(200 * k + n + 14, 150 * k + n + 8, 66 * k + n); else p = rgb(196 * k + n + 8, 22 * k + n * .5f + 3, 34 * k + n * .5f + 6);
        }
    }
    for (int px = 0; px < PW; px++) {                      /* de kap bovenaan, met gouden rand */
        const float x = px / S, a = fabsf(sinf(x * 3.14159f / 125)), on = 44 + 26 * a, v = .5f + .5f * sinf(x * .3f + 2 * a);
        for (int py = 0; py < PH && py / S < on + 16; py++) {
            const float y = py / S; uint32_t& p = g_decor[py * PW + px]; const float n = korrel(px, py) * 4;
            if (y > on) { const float f = .45f + .55f * (y - on) / 16; p = rgb((p >> 16 & 255) * f, (p >> 8 & 255) * f, (p & 255) * f); }
            else if (y > on - 8) { const float k = .55f + .45f * sinf(x * 1.9f); p = rgb(214 * k + n, 164 * k + n, 78 * k + n); }
            else { const float k = (.22f + .6f * v) * (.4f + .6f * y / on); p = rgb(170 * k + n + 8, 18 * k + 3, 30 * k + 6); }
        }
    }
    g_decor_open = o;
}
static float breed(G::Graphics& g, int f, float z, const W& s) { G::Font fo(g_ff[f], z, g_fs[f], G::UnitPixel); G::RectF r; g.MeasureString(s.c_str(), -1, &fo, G::PointF(0, 0), G::StringFormat::GenericTypographic(), &r); return r.Width; }
/* lijn: 0 links, 1 midden, 2 rechts; y = bovenkant */
static void tekst(G::Graphics& g, int f, float z, float x, float y, const W& s, G::ARGB k, int lijn = 1, bool schaduw = true)
{
    G::Font fo(g_ff[f], z, g_fs[f], G::UnitPixel); G::StringFormat sf(G::StringFormat::GenericTypographic()); sf.SetFormatFlags(sf.GetFormatFlags() | G::StringFormatFlagsNoWrap | G::StringFormatFlagsNoClip);
    if (lijn) x -= breed(g, f, z, s) * (lijn == 1 ? .5f : 1);
    if (schaduw) { G::SolidBrush b(G::Color(170, 8, 2, 6)); g.DrawString(s.c_str(), -1, &fo, G::PointF(x + 1.5f, y + 2), &sf, &b); }
    G::SolidBrush b((G::Color(k))); g.DrawString(s.c_str(), -1, &fo, G::PointF(x, y), &sf, &b);
}
static float alinea(G::Graphics& g, int f, float z, float mx, float y, float br, const W& s, G::ARGB k)      /* geeft de nieuwe y */
{
    W r; for (size_t a = 0; a <= s.size();) { size_t e = s.find(L' ', a); if (e == W::npos) e = s.size(); const W w = s.substr(a, e - a), p = r.empty() ? w : r + L" " + w; if (!r.empty() && breed(g, f, z, p) > br) { tekst(g, f, z, mx, y, r, k); y += z * 1.4f; r = w; } else r = p; a = e + 1; }
    if (!r.empty()) { tekst(g, f, z, mx, y, r, k); y += z * 1.4f; } return y;
}
static void pil(G::Graphics& g, float x, float y, int kant, G::ARGB k) { G::Pen p(G::Color(k), 2.2f); p.SetLineCap(G::LineCapRound, G::LineCapRound, G::DashCapFlat); g.DrawLine(&p, x - kant * 3.f, y - 6, x + kant * 3.f, y); g.DrawLine(&p, x + kant * 3.f, y, x - kant * 3.f, y + 6); }
static void rond(G::GraphicsPath& p, float x, float y, float b, float h, float r) { p.AddArc(x, y, 2 * r, 2 * r, 180, 90); p.AddArc(x + b - 2 * r, y, 2 * r, 2 * r, 270, 90); p.AddArc(x + b - 2 * r, y + h - 2 * r, 2 * r, 2 * r, 0, 90); p.AddArc(x, y + h - 2 * r, 2 * r, 2 * r, 90, 90); p.CloseFigure(); }
static int vlak(float x, float y, float b, float h, std::function<void()> f, std::function<void(int)> z = nullptr) { g_v.push_back({ x, y, b, h, f, z }); return (int)g_v.size() - 1; }
static bool aan(int i) { return g_toets ? i == g_fokus : i == g_onder; }
static void knop(G::Graphics& g, float mx, float y, float b, float h, const W& s, float z, std::function<void()> f, bool groot = false, bool kan = true)
{
    const float x = mx - b / 2; const int i = kan ? vlak(x, y, b, h, f) : -1; const bool a = kan && aan(i); G::GraphicsPath p; rond(p, x, y, b, h, groot ? 10.f : 7.f);
    if (groot && kan) { if (a) { G::GraphicsPath q; rond(q, x - 7, y - 7, b + 14, h + 14, 16); G::SolidBrush gl(G::Color(70, 255, 214, 130)); g.FillPath(&gl, &q); } G::LinearGradientBrush br(G::PointF(0, y - 1), G::PointF(0, y + h + 1), G::Color(a ? 0xFFFFE9B0 : 0xFFF7D993), G::Color(a ? 0xFFDDA94F : 0xFFC58F3D)); g.FillPath(&br, &p); tekst(g, TITEL, z, mx, y + h / 2 - z * .66f, s, 0xFF3A0A12, 1, false); }
    else { G::SolidBrush br(G::Color(a ? 230 : 190, a ? 92 : 52, a ? 24 : 14, a ? 34 : 22)); g.FillPath(&br, &p); G::Pen pn(G::Color(kan ? (a ? 0xFFFFE3A6 : 0xFFC79A55) : 0xFF6B5747), 1.4f); g.DrawPath(&pn, &p); tekst(g, groot ? TITEL : VET, z, mx, y + h / 2 - z * .66f, s, kan ? CREME : 0xFF8C7A6B, 1, false); }
}
static void link(G::Graphics& g, float mx, float y, const W& s, std::function<void()> f) { const float b = breed(g, TEKST, 16, s); const int i = vlak(mx - b / 2 - 8, y - 5, b + 16, 30, f); tekst(g, TEKST, 16, mx, y, s, aan(i) ? 0xFFFFE9B8 : DOF); G::Pen p(G::Color(aan(i) ? 0xFFFFE9B8 : 0xFF7D6A58), 1); g.DrawLine(&p, mx - b / 2, y + 21, mx + b / 2, y + 21); }
static void vink(G::Graphics& g, float x, float y, bool goed) { G::Pen p(G::Color(goed ? GROEN : ROOD), 2.6f); p.SetLineCap(G::LineCapRound, G::LineCapRound, G::DashCapFlat); if (goed) { g.DrawLine(&p, x, y + 9, x + 5, y + 14); g.DrawLine(&p, x + 5, y + 14, x + 15, y + 3); } else { g.DrawLine(&p, x + 2, y + 4, x + 13, y + 15); g.DrawLine(&p, x + 13, y + 4, x + 2, y + 15); } }

static void teken_hoofd(G::Graphics& g)
{
    knop(g, 500, 286, 300, 74, T(L"SPELEN", L"PLAY"), 34, speel, true);
    if (!g_melding.empty()) { tekst(g, VET, 18, 500, 374, g_melding, g_fout ? ROOD : CREME); if (g_gecrasht) link(g, 500, 400, T(L"Logboek tonen", L"Show log file"), [] { ShellExecuteW(0, L"open", L"explorer.exe", (L"/select,\"" + g_data + (GetEnvironmentVariableW(L"RECOMPLAUNCHER", 0, 0) ? L"\\logs\\Puppeteer.log\"" : L"\\Puppeteer-log.txt\"")).c_str(), 0, SW_SHOWNORMAL); }); }
    G::GraphicsPath p; rond(p, 128, 440, 744, 78, 10); G::SolidBrush b(G::Color(176, 16, 5, 12)); g.FillPath(&b, &p); G::Pen pn(G::Color(0x90C79A55), 1); g.DrawPath(&pn, &p);
    for (int i = 0; i < 6; i++) {
        const float mx = 192.5f + i * 123.f; auto& s = g_ins[i]; const int v = vlak(mx - 60, 446, 120, 66, [i] { zet(i, 1); }, [i](int d) { zet(i, d); }); const bool a = aan(v);
        if (a) { G::GraphicsPath q; rond(q, mx - 60, 446, 120, 66, 7); G::SolidBrush h(G::Color(60, 240, 205, 132)); g.FillPath(&h, &q); }
        tekst(g, TEKST, 15, mx, 454, T(s.nl, s.en), a ? CREME : DOF); { const W w = T(s.k[s.nu].nl, s.k[s.nu].en); const float z = breed(g, VET, 18, w) > 92 ? 15.f : 18.f; tekst(g, VET, z, mx, 489 - z / 2, w, GOUD); } pil(g, mx - 54, 492, -1, a ? 0xFFFFE9B8 : 0xFF9C8266); pil(g, mx + 54, 492, 1, a ? 0xFFFFE9B8 : 0xFF9C8266);
    }
    link(g, 500, 532, T(L"Ander spel kiezen", L"Choose another game"), [] { g_melding.clear(); g_scherm = KIEZEN; });
}
static void teken_kiezen(G::Graphics& g)
{
    const Spel& s = g_spel; G::GraphicsPath p; rond(p, 190, 236, 620, 296, 12); G::SolidBrush b(G::Color(190, 16, 5, 12)); g.FillPath(&b, &p); G::Pen pn(G::Color(0x90C79A55), 1); g.DrawPath(&pn, &p);
    if (!s.gevonden) {
        tekst(g, TITEL, 26, 500, 256, T(L"Kies je eigen spel", L"Choose your own game"), GOUD);
        const float y = alinea(g, TEKST, 18, 500, 300, 550, T(L"In deze launcher zit geen spel. Je hebt een kopie nodig van je eigen PS3-schijf van Puppeteer, Europese versie: een ISO, of een map met PS3_GAME. De rest gaat vanzelf.", L"This launcher contains no game. You need a copy of your own PS3 disc of Puppeteer, European version: an ISO, or a folder with PS3_GAME. The rest is automatic."), CREME);
        knop(g, 382, y + 14, 210, 48, T(L"ISO kiezen", L"Choose ISO"), 19, kies_iso); knop(g, 618, y + 14, 210, 48, T(L"Map kiezen", L"Choose folder"), 19, kies_map);
        if (!g_melding.empty()) alinea(g, VET, 17, 500, y + 80, 560, g_melding, g_fout ? ROOD : CREME);
        return;
    }
    tekst(g, TITEL, 24, 500, 250, s.klaar() ? s.oud ? T(L"Nieuwe versie", L"New version") : T(L"Je spel is klaar", L"Your game is ready") : T(L"Bijna klaar", L"Almost there"), GOUD); float y = 292;
    auto regel = [&](bool ok, const W& t) { vink(g, 232, y + 2, ok); tekst(g, TEKST, 18, 260, y, t, ok ? CREME : ROOD, 0); y += 29; };
    regel(s.versie, s.versie ? W(T(L"Puppeteer, Europese versie", L"Puppeteer, European version")) : W(T(L"Dit is versie ", L"This is version ")) + s.titel + T(L", alleen BCES00935 werkt", L", only BCES00935 works"));
    regel(!s.ontbreekt, s.ontbreekt ? W(T(L"Er ontbreken spelbestanden: ", L"Missing game files: ")) + std::to_wstring(s.ontbreekt) : W(T(L"Alle spelbestanden zijn er", L"All game files are there")));
    regel(s.elf_goed, s.elf_goed ? T(L"De code van het spel klopt", L"The game's code is correct") : !s.bin.empty() ? T(L"De code van het spel is nog versleuteld", L"The game's code is still encrypted") : s.elf.empty() ? T(L"EBOOT.BIN ontbreekt in de map van het spel", L"EBOOT.BIN is missing from the game's folder") : T(L"EBOOT.elf is van een andere versie", L"EBOOT.elf is from another version"));
    const bool kan = s.gevonden && s.versie && !s.ontbreekt && s.elf_goed && s.kit, moet = kan && (!s.exe || s.oud);
    if (s.exe || !s.kit || !kan) regel(s.exe && !s.oud, !s.exe ? s.kit ? T(L"Het spel is nog niet gemaakt", L"The game has not been built yet") : T(L"De map \"kit\" ontbreekt: pak de hele download opnieuw uit", L"The \"kit\" folder is missing: unpack the whole download again") : s.oud ? T(L"Er is een nieuwe versie: maak het spel opnieuw", L"There is a new version: build the game again") : T(L"Het spel staat klaar", L"The game is ready"));
    if (moet) { if (!s.oud) { y += 2; alinea(g, TEKST, 16, 500, y, 580, T(L"Nu maakt je pc het spel uit je eigen kopie. Dat gebeurt een keer.", L"Now your PC builds the game from your own copy. This happens once."), DOF); }
        else if (g_melding.empty()) alinea(g, TEKST, 16, 500, y + 2, 580, s.snel ? T(L"Bijwerken duurt nog geen minuut.", L"Updating takes less than a minute.") : T(L"Dit duurt even lang als de eerste keer. Je saves blijven staan.", L"This takes as long as the first time. Your saves stay."), DOF);
        if (!g_melding.empty()) alinea(g, VET, 15, 500, y + (s.oud ? 0 : 24), 590, g_melding, g_fout ? ROOD : CREME);
        knop(g, 500, 462, 300, 58, s.oud ? T(L"BIJWERKEN", L"UPDATE") : T(L"SPEL MAKEN", L"BUILD GAME"), 25, bouw, true);
        if (s.oud) link(g, 500, 546, T(L"Nu niet, gewoon spelen", L"Not now, just play"), [] { g_melding.clear(); g_scherm = HOOFD; }); else link(g, 500, 546, T(L"Andere map kiezen", L"Choose another folder"), kies_map);
        return; }
    y += 4; if (!g_melding.empty()) y = alinea(g, VET, 16, 500, y, 580, g_melding, g_fout ? ROOD : CREME);
    else if (!s.elf_goed && !s.bin.empty()) y = alinea(g, TEKST, 16, 500, y, 580, T(L"RPCS3 op je pc kan hem openen. Dat gaat vanzelf en duurt even.", L"RPCS3 on your PC can open it. That works by itself and takes a moment."), DOF);
    const float ky = 478; if (s.klaar()) { knop(g, 304, ky, 180, 42, T(L"Terug", L"Back"), 18, [] { g_melding.clear(); g_scherm = HOOFD; }); }
    else if (!s.elf_goed && !s.bin.empty() && !g_geen_rpcs3 && !g_info) knop(g, 304, ky, 180, 42, T(L"Openen", L"Open it"), 18, [] { start_elf(L"", g_spel.bin); });
    else if (!s.elf_goed && !g_info) { if (s.bin.empty()) knop(g, 304, ky, 180, 42, T(L"EBOOT.elf kiezen", L"Choose EBOOT.elf"), 18, kies_elf); else knop(g, 304, ky, 180, 42, T(L"RPCS3 ophalen", L"Get RPCS3"), 18, [] { start_elf(L"", g_spel.bin, true); }, true); }
    else knop(g, 304, ky, 180, 42, T(L"Opnieuw kijken", L"Check again"), 18, [] { g_melding.clear(); gekozen(); });
    knop(g, 500, ky, 180, 42, T(L"Andere map", L"Other folder"), 18, kies_map); knop(g, 696, ky, 180, 42, T(L"Andere ISO", L"Other ISO"), 18, kies_iso);
    if (g_geen_rpcs3 && !s.elf_goed) {
        if (g_geen_vc) link(g, 370, 546, T(L"Visual C++ downloaden (Microsoft)", L"Download Visual C++ (Microsoft)"), [] { ShellExecuteW(0, L"open", L"https://aka.ms/vs/17/release/vc_redist.x64.exe", 0, 0, SW_SHOWNORMAL); });
        else link(g, 370, 546, T(L"Over RPCS3 (rpcs3.net)", L"About RPCS3 (rpcs3.net)"), [] { ShellExecuteW(0, L"open", L"https://rpcs3.net/download", 0, 0, SW_SHOWNORMAL); });
        link(g, 640, 546, T(L"Ik heb RPCS3 al: zelf aanwijzen", L"I already have RPCS3: choose it"), kies_elf); }
    else if (g_info && !s.elf_goed) link(g, 500, 546, T(L"Helpen? Stuur version-info.txt (alleen nummers) via GitHub", L"Want to help? Send version-info.txt (numbers only) on GitHub"), [] { ShellExecuteW(0, L"open", L"explorer.exe", (L"/select,\"" + g_data + L"\\version-info.txt\"").c_str(), 0, SW_SHOWNORMAL); ShellExecuteW(0, L"open", L"https://github.com/MrBrentSke/Puppeteer-Recompiled/issues", 0, 0, SW_SHOWNORMAL); });
}
static void teken_bouwen(G::Graphics& g)
{
    G::GraphicsPath p; rond(p, 190, 240, 620, 282, 12); G::SolidBrush b(G::Color(190, 16, 5, 12)); g.FillPath(&b, &p); G::Pen pn(G::Color(0x90C79A55), 1); g.DrawPath(&pn, &p); const int d = g_bouw_deel, m = g_bouw_min, st = g_bouw_stap;
    tekst(g, TITEL, 26, 500, 258, T(L"Je spel wordt gemaakt", L"Building your game"), GOUD);
    static const wchar_t* const nl[] = { L"Je kopie wordt nagekeken", L"De code van het spel wordt vertaald", L"Het spel wordt gebouwd", L"Alles wordt in elkaar gezet" }; static const wchar_t* const en[] = { L"Checking your copy", L"Translating the game's code", L"Building the game", L"Putting it all together" };
    tekst(g, TEKST, 18, 500, 304, T(nl[st], en[st]), CREME);
    G::GraphicsPath q; rond(q, 250, 342, 500, 20, 10); G::SolidBrush o(G::Color(255, 40, 16, 22)); g.FillPath(&o, &q); { G::GraphicsPath v; rond(v, 250, 342, 20 + 480.f * d / 1000, 20, 10); G::LinearGradientBrush gb(G::PointF(250, 0), G::PointF(750, 0), G::Color(0xFFC58F3D), G::Color(0xFFFFE3A0)); g.FillPath(&gb, &v); }
    W t = std::to_wstring(d / 10) + L"%"; if (m > 0) t += m == 1 ? T(L"  \u00b7  nog ongeveer 1 minuut", L"  \u00b7  about 1 minute left") : (W(T(L"  \u00b7  nog ongeveer ", L"  \u00b7  about ")) + std::to_wstring(m) + T(L" minuten", L" minutes left"));
    tekst(g, VET, 18, 500, 374, t, CREME);
    alinea(g, TEKST, 16, 500, 410, 540, T(L"Dit gebeurt een keer en je pc werkt nu hard. Je mag dit venster kleiner maken en iets anders doen.", L"This happens once, and your PC is working hard now. You can minimise this window and do something else."), DOF);
    knop(g, 500, 466, 170, 40, T(L"Stoppen", L"Stop"), 18, bouw_stop);
}
static void teken_bezig(G::Graphics& g)
{
    G::GraphicsPath p; rond(p, 210, 260, 580, 220, 12); G::SolidBrush b(G::Color(190, 16, 5, 12)); g.FillPath(&b, &p); const int d = g_iso_deel;
    if (g_elf_bezig) {
        if (const int h = g_haal_deel; h >= 0) {
            tekst(g, TITEL, 24, 500, 282, T(L"RPCS3 wordt opgehaald", L"Getting RPCS3"), GOUD); tekst(g, TEKST, 17, 500, 322, T(L"Gratis programma van rpcs3.net, van de GitHub van de makers.", L"Free program from rpcs3.net, from its makers' GitHub."), CREME);
            G::GraphicsPath q; rond(q, 270, 362, 460, 18, 9); G::SolidBrush o(G::Color(255, 40, 16, 22)); g.FillPath(&o, &q); if (h > 0) { G::GraphicsPath v; rond(v, 270, 362, 18 + 442.f * h / 1000, 18, 9); G::SolidBrush gb((G::Color(GOUD))); g.FillPath(&gb, &v); }
            tekst(g, VET, 17, 500, 390, std::to_wstring(h / 10) + L"%", CREME); knop(g, 500, 424, 170, 40, T(L"Stoppen", L"Stop"), 18, [] { g_iso_stop = true; }); return;
        }
        tekst(g, TITEL, 24, 500, 282, T(L"Je spel wordt geopend", L"Opening your game"), GOUD); tekst(g, TEKST, 17, 500, 322, T(L"RPCS3 op je pc zet de code om. Dit duurt even.", L"RPCS3 on your PC converts the code. This takes a moment."), CREME);
        G::GraphicsPath q; rond(q, 270, 362, 460, 18, 9); G::SolidBrush o(G::Color(255, 40, 16, 22)); g.FillPath(&o, &q); { const float x = 270 + 340 * (.5f - .5f * cosf(g_tijd * 1.8f)); G::GraphicsPath v; rond(v, x, 362, 120, 18, 9); G::SolidBrush gb((G::Color(GOUD))); g.FillPath(&gb, &v); }
        knop(g, 500, 424, 170, 40, T(L"Stoppen", L"Stop"), 18, [] { g_iso_stop = true; }); return;
    }
    tekst(g, TITEL, 24, 500, 282, T(L"Je spel wordt uitgepakt", L"Unpacking your game"), GOUD); tekst(g, TEKST, 17, 500, 322, T(L"Dit kan een paar minuten duren.", L"This can take a few minutes."), CREME);
    G::GraphicsPath q; rond(q, 270, 362, 460, 18, 9); G::SolidBrush o(G::Color(255, 40, 16, 22)); g.FillPath(&o, &q); if (d > 0) { G::GraphicsPath v; rond(v, 270, 362, 18 + 442.f * d / 1000, 18, 9); G::SolidBrush gb((G::Color(GOUD))); g.FillPath(&gb, &v); }
    tekst(g, VET, 17, 500, 390, std::to_wstring(d / 10) + L"%", CREME); knop(g, 500, 424, 170, 40, T(L"Stoppen", L"Stop"), 18, [] { g_iso_stop = true; });
}
static void teken()
{
    if (fabsf(g_decor_open - g_open) > 1e-4f) maak_decor(g_open);
    memcpy(g_px, g_decor.data(), (size_t)PW * PH * 4); g_v.clear();
    G::Graphics g(g_dc); g.SetSmoothingMode(G::SmoothingModeAntiAlias); g.SetTextRenderingHint(G::TextRenderingHintAntiAlias); g.ScaleTransform(S, S);
    const float a = glad(.55f, 1, g_open);
    if (a > 0) {                                           /* stofjes in de spot */
        for (int i = 0; i < 46; i++) { const float q = korrel(i, 3) + .5f, r = korrel(i, 9) + .5f, t = fmodf(q + g_tijd * (.006f + .012f * r), 1), y = 70 + 430 * (1 - t), h = 50 + 200 * (y / 560), x = 500 + (korrel(i, 21) * 2) * h + 12 * sinf(g_tijd * .5f + i), l = sinf(3.1416f * t) * (.35f + .65f * r) * a; G::SolidBrush b(G::Color((BYTE)(110 * l), 255, 236, 200)); const float z = 1.2f + 1.8f * r; g.FillEllipse(&b, x, y, z, z); }
    }
    if (a >= .99f) {
        tekst(g, TITEL, 74, 500, 92, L"PUPPETEER", GOUD); tekst(g, TEKST, 21, 500, 182, T(L"op pc  \u00b7  onofficieel fanproject van MrBrenske", L"on PC  \u00b7  unofficial fan project by MrBrenske"), CREME);
        if (g_scherm == HOOFD) teken_hoofd(g); else if (g_scherm == KIEZEN) teken_kiezen(g); else if (g_scherm == BOUWEN) teken_bouwen(g); else teken_bezig(g);
        tekst(g, TEKST, 13, 500, 584, T(L"Puppeteer is eigendom van Sony Interactive Entertainment. Dit project is niet verbonden aan Sony.", L"Puppeteer is the property of Sony Interactive Entertainment. This project is not affiliated with Sony."), 0xFFC4B09C);
    }
    const int m = vlak(906, 8, 36, 30, [] { ShowWindow(g_w, SW_MINIMIZE); }), s = vlak(948, 8, 36, 30, [] { PostMessageW(g_w, WM_CLOSE, 0, 0); });
    G::Pen pm(G::Color(aan(m) ? 0xFFFFFFFF : 0xFFE0C9A8), 2), ps(G::Color(aan(s) ? 0xFFFFFFFF : 0xFFE0C9A8), 2); g.DrawLine(&pm, 917.f, 25.f, 931.f, 25.f); g.DrawLine(&ps, 960.f, 17.f, 972.f, 29.f); g.DrawLine(&ps, 972.f, 17.f, 960.f, 29.f);
}
static int raak(int px, int py) { const float x = px / S, y = py / S; for (int i = (int)g_v.size() - 1; i >= 0; i--) { auto& v = g_v[i]; if (x >= v.x && x < v.x + v.b && y >= v.y && y < v.y + v.h) return i; } return -1; }
static void verf() { teken(); HDC d = GetDC(g_w); BitBlt(d, 0, 0, PW, PH, g_dc, 0, 0, SRCCOPY); ReleaseDC(g_w, d); }

static LRESULT CALLBACK venster(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_TIMER: {
        if (g_proces) { if (WaitForSingleObject(g_proces, 0) == WAIT_OBJECT_0) spel_af(); return 0; }
        if (g_iso_klaar) iso_af();
        if (g_elf_klaar) elf_af();
        if (g_bouw_klaar) bouw_af();
        const DWORD n = GetTickCount(); const float dt = std::min(.1f, (n - g_vorig) / 1000.f); g_vorig = n; g_tijd += dt;
        if (g_open < g_doel) g_open = std::min(g_doel, g_open + dt / 1.5f); else if (g_open > g_doel) g_open = std::max(g_doel, g_open - dt / .8f);
        if (g_start_na && g_open <= 0) { g_start_na = false; verf(); start_spel(); return 0; }
        if (!IsIconic(w)) verf(); return 0; }
    case WM_MOUSEMOVE: { TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, w, 0 }; TrackMouseEvent(&t); g_toets = false; g_onder = raak(GET_X_LPARAM(lp), GET_Y_LPARAM(lp)); return 0; }
    case WM_MOUSELEAVE: g_onder = -1; return 0;
    case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT) { SetCursor(LoadCursorW(0, (LPCWSTR)(g_onder >= 0 ? IDC_HAND : IDC_ARROW))); return TRUE; } break;
    case WM_LBUTTONDOWN: {
        const int i = raak(GET_X_LPARAM(lp), GET_Y_LPARAM(lp)); if (i < 0) { ReleaseCapture(); SendMessageW(w, WM_NCLBUTTONDOWN, HTCAPTION, 0); return 0; }     /* naast de knoppen: venster verslepen */
        const Vlak v = g_v[i]; if (v.zij) v.zij(GET_X_LPARAM(lp) / S < v.x + v.b / 3 ? -1 : 1); else v.doe(); return 0; }
    case WM_MOUSEWHEEL: if (g_onder >= 0 && g_onder < (int)g_v.size() && g_v[g_onder].zij) { const auto z = g_v[g_onder].zij; z(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1); } return 0;
    case WM_KEYDOWN: {
        if (wp == VK_ESCAPE) { if (g_scherm == KIEZEN && g_spel.klaar()) { g_melding.clear(); g_scherm = HOOFD; } return 0; }
        const int n = (int)g_v.size(); if (!n || g_open < .99f) return 0; if (!g_toets || g_fokus >= n) { const bool eerst = !g_toets; g_toets = true; g_fokus = std::min(std::max(g_fokus, 0), n - 1); if (eerst && wp != VK_RETURN) return 0; }
        const Vlak v = g_v[g_fokus]; if (v.zij && (wp == VK_LEFT || wp == VK_RIGHT)) { v.zij(wp == VK_LEFT ? -1 : 1); return 0; }
        if (wp == VK_RETURN || wp == VK_SPACE) v.doe(); else if (wp == VK_DOWN || wp == VK_RIGHT || (wp == VK_TAB && !(GetKeyState(VK_SHIFT) & 0x8000))) g_fokus = (g_fokus + 1) % n; else if (wp == VK_UP || wp == VK_LEFT || wp == VK_TAB) g_fokus = (g_fokus + n - 1) % n;
        return 0; }
    case WM_PAINT: { PAINTSTRUCT p; HDC d = BeginPaint(w, &p); BitBlt(d, 0, 0, PW, PH, g_dc, 0, 0, SRCCOPY); EndPaint(w, &p); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_CLOSE: if (g_elf_draad) { g_iso_stop = true; WaitForSingleObject(g_elf_draad, 8000); } if (g_iso_draad) { g_iso_stop = true; WaitForSingleObject(g_iso_draad, 20000); } bouw_stop(); DestroyWindow(w); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
/* ---- zonder venster, voor RecompLauncher en andere launchers ----
 *   --prepare --game=<map of ISO> [--eboot=<rpcs3.exe, EBOOT.elf of EBOOT.BIN>] [--get-rpcs3] [--data=<map>]   zet het spel klaar ("progress 0.4 tekst" en "wrong-input <id> <reden>")
 *   --play [--data=<map>]                                             start het spel meteen en wacht tot het stopt
 * De teksten zijn Engels: de andere launcher toont ze. Afsluitcodes: 20 = kopie weg, 21 = nog niet gebouwd, 22 = start niet. */
static void zeg(const std::string& t) { const std::string r = t + "\n"; DWORD n; const HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE); if (h && h != INVALID_HANDLE_VALUE) WriteFile(h, r.data(), (DWORD)r.size(), &n, 0); }
static W volledig(const W& p) { wchar_t b[2048]; const DWORD n = GetFullPathNameW(p.c_str(), 2048, b, 0); return n && n < 2048 ? W(b) : p; }
static int fout(const std::string& t) { zeg(t); return 1; }
static bool data_klaar()                                   /* de datamap heeft SDL2.dll en de instellingen nodig */
{
    for (size_t i = 3; (i = g_data.find(L'\\', i)) != W::npos; i++) CreateDirectoryW(g_data.substr(0, i).c_str(), 0);
    CreateDirectoryW(g_data.c_str(), 0); if (!is_er(g_data)) return false;
    if (!is_er(g_data + L"\\Puppeteer.ini")) CopyFileW((g_map + L"\\Puppeteer.default.ini").c_str(), (g_data + L"\\Puppeteer.ini").c_str(), TRUE);
    return !lstrcmpiW(volledig(g_data).c_str(), volledig(g_map).c_str()) || CopyFileW((g_map + L"\\SDL2.dll").c_str(), (g_data + L"\\SDL2.dll").c_str(), FALSE) || is_er(g_data + L"\\SDL2.dll");
}
static int zet_klaar(const W& kopie, const W& eboot, bool haal)
{
    zeg("progress 0 Checking your game");
    if (!data_klaar()) return fout("Can't write to the game's data folder. Check that the drive isn't full or read-only.");
    if (!kopie.empty()) {
        const DWORD at = GetFileAttributesW(kopie.c_str()); W m; if (at == INVALID_FILE_ATTRIBUTES) return fout("wrong-input game It isn't there any more. Choose your copy of the game again.");
        if (at & FILE_ATTRIBUTE_DIRECTORY) { m = zoek_onder(kopie, 3); if (m.empty()) return fout("wrong-input game There is no Puppeteer in that folder. Choose the folder that contains PS3_GAME."); }
        else {
            m = g_data + L"\\disc";
            if (!is_er(m + L"\\USRDIR\\data\\dddd.img") || ontbrekend(m)) {
                if (is_er(m)) for (int i = 2; is_er(m); i++) m = g_data + L"\\disc-" + std::to_wstring(i);
                g_iso_pad = kopie; g_iso_doel = m; g_iso_draad = CreateThread(0, 0, iso_draad, 0, 0, 0); if (!g_iso_draad) return fout("Can't unpack right now. Please try again.");
                for (int oud = -1; WaitForSingleObject(g_iso_draad, 500) == WAIT_TIMEOUT;) if (const int d = g_iso_deel; d != oud) { oud = d; char b[64]; snprintf(b, sizeof b, "progress 0 Unpacking your ISO, %d%%", d / 10); zeg(b); }
                CloseHandle(g_iso_draad);
                switch (g_iso_fout) { case iso::GOED: break; case iso::GEEN_PLAATS: return fout("There is not enough disk space to unpack the ISO.");
                    case iso::GEEN_SPEL: return fout("wrong-input game This ISO does not contain Puppeteer."); case iso::VERSLEUTELD: return fout("wrong-input game This ISO is encrypted. Put your disc's key file next to it (same name, but .dkey or .key), or choose a decrypted copy.");
                    case iso::FOUTE_SLEUTEL: return fout("wrong-input game The key file next to this ISO doesn't belong to this disc.");
                    default: return fout("Unpacking failed. The ISO may be damaged or the disk full."); }
            }
        }
        std::string a; if (!w_naar_ansi(volledig(m), a) || !ini_schrijf("SPELMAP", a)) return fout("Can't save the place of your game in Puppeteer.ini.");
    }
    zoek_spel(); W rpcs3, bin = g_spel.bin; const bool exe = eboot.size() > 4 && !lstrcmpiW(eboot.c_str() + eboot.size() - 4, L".exe"); if (exe) rpcs3 = eboot;
    if (!eboot.empty() && !exe) {
        std::string s; if (!lees_alles(eboot, s)) return fout("wrong-input eboot It can't be read. Choose it again.");
        const W d = g_data + L"\\EBOOT.elf"; if (s.size() > 4 && !memcmp(s.data(), "SCE\0", 4)) bin = eboot;
        else if (sha256_hex(s.data(), s.size()) != EBOOT_SHA) return fout("wrong-input eboot This is not the EBOOT.elf of the European disc version 1.00 (BCES00935). Leave this empty: with RPCS3 on your PC it is made for you.");
        else if (lstrcmpiW(volledig(eboot).c_str(), volledig(d).c_str()) && !elf_goed(d) && !CopyFileW(eboot.c_str(), d.c_str(), FALSE)) return fout("Can't copy EBOOT.elf. Check that the drive isn't full.");
        zoek_spel();
    }
    if (g_spel.gevonden && !g_spel.elf_goed && !bin.empty()) {
        zeg("progress 0 Opening your game with RPCS3"); g_elf_keus = rpcs3; g_elf_bin = bin; g_iso_stop = false; g_haal = false; elf_doe();
        if (g_spel.versie && haal && (g_elf_fout == elf::GEEN_RPCS3 || g_elf_fout == elf::TE_OUD || g_elf_fout == elf::STAAT_OPEN || g_elf_fout == elf::MISLUKT)) {
            g_haal = true; g_haal_deel = 0; const HANDLE d = CreateThread(0, 0, elf_draad, 0, 0, 0); if (!d) return fout("Can't start. Try again."); char b[96];
            for (int oud = -2; WaitForSingleObject(d, 500) == WAIT_TIMEOUT;) if (const int h = g_haal_deel; h != oud) { oud = h; if (h >= 0) snprintf(b, sizeof b, "progress 0 Getting RPCS3 from its makers, %d%%", h / 10); zeg(h >= 0 ? b : "progress 0 Opening your game with RPCS3"); }
            CloseHandle(d);
            if (g_haal_fout == rpcs3::GEEN_NET) return fout("Can't get RPCS3 right now. Check your internet and try again, or download it from rpcs3.net and choose rpcs3.exe.");
            if (g_haal_fout == rpcs3::KLOPT_NIET) return fout("The download of RPCS3 wasn't right, so it isn't used. Try again, or download it from rpcs3.net and choose rpcs3.exe.");
            if (g_haal_fout == rpcs3::SCHRIJF) return fout("Can't unpack RPCS3. Check that the drive isn't full.");
        }
        if (g_elf_fout == elf::MISLUKT && !rpcs3::heeft_vc()) return fout("RPCS3 needs Microsoft Visual C++, which is missing on your PC. Install it from https://aka.ms/vs/17/release/vc_redist.x64.exe and try again.");
        if (!g_spel.versie && g_elf_fout != elf::GOED) return fout("wrong-input game This edition of the game doesn't work yet. Only the European disc (BCES00935, version 1.00) does.");
        switch (g_elf_fout) {
        case elf::GOED: if (const int r = elf_neem()) return fout(r == 1 && g_spel.versie ? "wrong-input game This copy has been changed or updated. Only the original from the European disc works (BCES00935, version 1.00)." : r == 1 ? "wrong-input game This edition of the game doesn't work yet. Only the European disc (BCES00935, version 1.00) does." : "Can't write EBOOT.elf. Check that the drive isn't full."); break;
        case elf::GEEN_RPCS3: return fout("wrong-input eboot RPCS3 wasn't found on your PC. It opens the encrypted code of your disc. Turn on \"Get RPCS3 for me\", or choose rpcs3.exe here.");
        case elf::TE_OUD: return fout("wrong-input eboot Your RPCS3 is too old for this. Turn on \"Get RPCS3 for me\", or choose a newer rpcs3.exe here.");
        case elf::STAAT_OPEN: return fout("RPCS3 is still open. Close it and try again.");
        default: return fout("wrong-input eboot RPCS3 couldn't open the game's code. Start RPCS3 once to see if it works, then try again.");
        }
    }
    zoek_spel(); const Spel& s = g_spel;
    if (!s.gevonden) return fout("wrong-input game Your copy of the game isn't there any more. Choose it again.");
    if (!s.versie) return fout("wrong-input game This is another version of the game. Only the European disc (BCES00935) works.");
    if (s.ontbreekt) return fout("wrong-input game Some game files are missing (" + std::to_string(s.ontbreekt) + "). Copy or unpack your disc again.");
    if (!s.elf_goed) return fout("wrong-input game EBOOT.BIN is missing from PS3_GAME/USRDIR. Copy or unpack your disc again.");
    if (!s.kit) return fout("The kit folder of this download is missing. Install the game again.");
    STARTUPINFOW si = { sizeof si }; si.dwFlags = STARTF_USESTDHANDLES; SECURITY_ATTRIBUTES sa = { sizeof sa, 0, TRUE }; HANDLE uit = GetStdHandle(STD_OUTPUT_HANDLE), kind = 0;
    if (!uit || uit == INVALID_HANDLE_VALUE || !DuplicateHandle(GetCurrentProcess(), uit, GetCurrentProcess(), &kind, 0, TRUE, DUPLICATE_SAME_ACCESS)) kind = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, 0);
    si.hStdInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, 0); si.hStdOutput = si.hStdError = kind; PROCESS_INFORMATION pi; W c = bouw_opdracht();
    /* stopt deze stap, dan stoppen de compilers ook */
    const HANDLE taak = CreateJobObjectW(0, 0); JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {}; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(taak, JobObjectExtendedLimitInformation, &li, sizeof li);
    if (!CreateProcessW(0, &c[0], 0, 0, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, 0, g_data.c_str(), &si, &pi)) return fout("Building won't start. Your virus scanner may be blocking it.");
    AssignProcessToJobObject(taak, pi.hProcess); ResumeThread(pi.hThread); SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
    WaitForSingleObject(pi.hProcess, INFINITE); DWORD k = 1; GetExitCodeProcess(pi.hProcess, &k); if (k) zeg("Building failed. Press Set Up again: it continues where it was."); return (int)k;
}
static int speel_meteen()
{
    if (!data_klaar()) return 22; zoek_spel(); if (!g_spel.gevonden) { zeg("Your copy of the game isn't there any more."); return 20; } if (!g_spel.exe) { zeg("The game has not been built yet."); return 21; }
    voor_start(); STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; W c = L"\"" + g_data + L"\\Puppeteer.exe\"";
    if (!CreateProcessW((g_data + L"\\Puppeteer.exe").c_str(), &c[0], 0, 0, FALSE, 0, 0, g_data.c_str(), &si, &pi)) { zeg("Puppeteer.exe won't start. Your virus scanner may be blocking it."); return 22; }
    AllowSetForegroundWindow(pi.dwProcessId); WaitForSingleObject(pi.hProcess, INFINITE); DWORD k = 0; GetExitCodeProcess(pi.hProcess, &k); return (int)k;
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int)
{
    wchar_t b[MAX_PATH]; GetModuleFileNameW(0, b, MAX_PATH); g_map = b; g_map.resize(g_map.find_last_of(L"\\/")); g_data = g_map;
    { wchar_t d[2048]; const DWORD n = GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", d, 2048); if (n && n < 2048) g_data = volledig(d); }
    int na = 0; LPWSTR* av = CommandLineToArgvW(GetCommandLineW(), &na); W kopie, eboot; bool klaar = false, spelen = false, haal = false;
    for (int i = 1; av && i < na; i++) { const W a = av[i]; auto w = [&](const wchar_t* n) { const size_t l = wcslen(n); if (a.compare(0, l, n)) return W(); if (a.size() > l && a[l] == L'=') return volledig(a.substr(l + 1)); return a.size() == l && i + 1 < na ? volledig(av[++i]) : W(); };
        if (a == L"--prepare") klaar = true; else if (a == L"--get-rpcs3") haal = true; else if (a == L"--play") spelen = true; else if (W x = w(L"--game"); !x.empty()) kopie = x; else if (W y = w(L"--eboot"); !y.empty()) eboot = y; else if (W z = w(L"--data"); !z.empty()) g_data = z; }
    while (g_data.size() > 3 && g_data.back() == L'\\') g_data.pop_back();
    if (klaar) return zet_klaar(kopie, eboot, haal); if (spelen) return speel_meteen(); data_klaar();
    CreateMutexW(0, FALSE, L"PuppeteerLauncherMrBrenske"); if (GetLastError() == ERROR_ALREADY_EXISTS) { if (HWND o = FindWindowW(L"PuppeteerLauncher", 0)) { if (IsWindowVisible(o)) { ShowWindow(o, SW_RESTORE); SetForegroundWindow(o); } } return 0; }
    SetProcessDPIAware(); CoInitializeEx(0, COINIT_APARTMENTTHREADED); SetCurrentDirectoryW(g_map.c_str());
    G::GdiplusStartupInput gi; ULONG_PTR gt; G::GdiplusStartup(&gt, &gi, 0);
    const struct { const unsigned char* d; int n; } fd[3] = { { F_TITEL, sizeof F_TITEL }, { F_TEKST, sizeof F_TEKST }, { F_VET, sizeof F_VET } };
    for (int i = 0; i < 3; i++) { g_fc[i] = new G::PrivateFontCollection; g_fc[i]->AddMemoryFont(fd[i].d, fd[i].n); g_ff[i] = new G::FontFamily; int n = 0; g_fc[i]->GetFamilies(1, g_ff[i], &n); if (!n) { delete g_ff[i]; g_ff[i] = new G::FontFamily(i ? L"Segoe UI" : L"Georgia"); } g_fs[i] = 0; for (int s : { 0, 1, 2, 3 }) if (g_ff[i]->IsStyleAvailable(s)) { g_fs[i] = s; break; } }
    HDC sd = GetDC(0); S = GetDeviceCaps(sd, LOGPIXELSX) / 96.f; RECT wr; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wr, 0); S = std::max(.6f, std::min(S, std::min((wr.right - wr.left) / (float)LW, (wr.bottom - wr.top) / (float)LH))); PW = (int)(LW * S); PH = (int)(LH * S);
    BITMAPINFO bi = {}; bi.bmiHeader = { sizeof bi.bmiHeader, PW, -PH, 1, 32, BI_RGB }; g_dc = CreateCompatibleDC(sd); SelectObject(g_dc, CreateDIBSection(sd, &bi, DIB_RGB_COLORS, (void**)&g_px, 0, 0)); ReleaseDC(0, sd); if (!g_px) return 1;
    InitializeCriticalSection(&g_slot); lees_ins(); zoek_spel(); if (g_spel.klaar() && g_spel.oud) g_scherm = KIEZEN; else ga_na(); maak_toneel();
    WNDCLASSW c = {}; c.lpfnWndProc = venster; c.hInstance = hi; c.hIcon = LoadIconW(hi, L"ICOON"); c.lpszClassName = L"PuppeteerLauncher"; RegisterClassW(&c);
    g_w = CreateWindowExW(WS_EX_APPWINDOW, c.lpszClassName, L"Puppeteer Launcher", WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU, wr.left + (wr.right - wr.left - PW) / 2, wr.top + (wr.bottom - wr.top - PH) / 2, PW, PH, 0, 0, hi, 0); if (!g_w) return 1;
    teken(); ShowWindow(g_w, SW_SHOW); g_vorig = GetTickCount(); SetTimer(g_w, 1, 16, 0);
    MSG q; while (GetMessageW(&q, 0, 0, 0) > 0) { TranslateMessage(&q); DispatchMessageW(&q); } return 0;
}
