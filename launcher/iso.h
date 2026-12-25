/* Een ontsleutelde PS3-ISO uitpakken: alleen de map PS3_GAME (ISO 9660, met of zonder Joliet). */
#pragma once
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
namespace iso {
enum Fout { GOED, GESTOPT, GEEN_SPEL, VERSLEUTELD, GEEN_PLAATS, MISLUKT };
struct Stuk { uint64_t van, n; };
struct Bestand { std::wstring naam; std::vector<Stuk> s; uint64_t n = 0; };
struct Lezer {
    HANDLE h = INVALID_HANDLE_VALUE; uint64_t lang = 0; bool joliet = false; std::vector<Bestand> f; std::vector<std::wstring> d; uint64_t totaal = 0; int teller = 0;
    ~Lezer() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    bool lees(uint64_t van, void* b, uint32_t n) { LARGE_INTEGER p; p.QuadPart = (LONGLONG)van; DWORD k = 0; return van + n <= lang && SetFilePointerEx(h, p, 0, FILE_BEGIN) && ReadFile(h, b, n, &k, 0) && k == n; }
    static uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
    struct Item { std::wstring naam; uint32_t lba, n; uint8_t vlag; };
    bool map(uint32_t lba, uint32_t n, std::vector<Item>& uit)
    {
        if (!n || n > 16u << 20) return false; std::vector<uint8_t> b(n); if (!lees((uint64_t)lba * 2048, b.data(), n)) return false;
        for (uint32_t o = 0; o + 34 <= n;) { const uint8_t* e = &b[o]; if (!e[0]) { o = (o / 2048 + 1) * 2048; continue; } const uint32_t l = e[0], k = e[32]; if (o + l > n || 33 + k > l) return false; o += l;
            if (k == 1 && e[33] <= 1) continue; Item i; if (joliet) for (uint32_t j = 0; j + 1 < k; j += 2) i.naam += (wchar_t)(e[33 + j] << 8 | e[34 + j]); else i.naam.assign(e + 33, e + 33 + k);
            const size_t v = i.naam.find(L';'); if (v != std::wstring::npos) i.naam.resize(v); while (!i.naam.empty() && (i.naam.back() == L'.' || i.naam.back() == L' ')) i.naam.pop_back();
            if (i.naam.empty() || i.naam.find_first_of(L"\\/:*?\"<>|") != std::wstring::npos) return false;      /* nooit buiten de doelmap schrijven */
            i.lba = u32(e + 2); i.n = u32(e + 10); i.vlag = e[25]; uit.push_back(i); }
        return true;
    }
    bool loop(uint32_t lba, uint32_t n, const std::wstring& pad, int diep)
    {
        std::vector<Item> v; if (diep > 8 || ++teller > 2000 || !map(lba, n, v)) return false; bool vervolg = false;
        for (auto& i : v) { const std::wstring p = pad + L"\\" + i.naam; if (i.vlag & 2) { d.push_back(p); if (!loop(i.lba, i.n, p, diep + 1)) return false; continue; }
            if (!vervolg) { f.push_back({}); f.back().naam = p; } f.back().s.push_back({ (uint64_t)i.lba * 2048, i.n }); f.back().n += i.n; totaal += i.n; vervolg = i.vlag & 0x80; }      /* grote bestanden staan in delen */
        return true;
    }
};
inline Fout uitpakken(const std::wstring& pad, const std::wstring& doel, std::atomic<int>& deel, std::atomic<bool>& stop)
{
    Lezer z; z.h = CreateFileW(pad.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0); LARGE_INTEGER l; if (z.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(z.h, &l)) return MISLUKT; z.lang = l.QuadPart;
    uint8_t b[2048], w[34] = {}; bool er = false;
    for (int i = 16; i < 32; i++) { if (!z.lees(i * 2048ull, b, 2048) || memcmp(b + 1, "CD001", 5) || b[0] == 255) break; const bool j = b[0] == 2 && b[88] == '%' && b[89] == '/'; if (b[0] == 1 || j) { memcpy(w, b + 156, 34); z.joliet = j; er = true; if (j) break; } }
    if (!er) return GEEN_SPEL;
    std::vector<Lezer::Item> v; const Lezer::Item* g = nullptr; if (!z.map(Lezer::u32(w + 2), Lezer::u32(w + 10), v)) return MISLUKT; for (auto& i : v) if ((i.vlag & 2) && !lstrcmpiW(i.naam.c_str(), L"PS3_GAME")) g = &i;
    if (!g) return GEEN_SPEL; if (!z.loop(g->lba, g->n, L"", 0)) return VERSLEUTELD;
    bool spel = false; for (auto& f : z.f) { if (!lstrcmpiW(f.naam.c_str(), L"\\USRDIR\\data\\dddd.img")) spel = true; if (!lstrcmpiW(f.naam.c_str(), L"\\USRDIR\\EBOOT.BIN") && f.n >= 4) { char m[4]; if (!z.lees(f.s[0].van, m, 4)) return MISLUKT; if (memcmp(m, "SCE\0", 4)) return VERSLEUTELD; } }
    if (!spel) return GEEN_SPEL;
    const std::wstring t = doel + L".deel"; ULARGE_INTEGER vrij; const std::wstring boven = doel.substr(0, doel.find_last_of(L'\\')); if (GetDiskFreeSpaceExW(boven.c_str(), &vrij, 0, 0) && vrij.QuadPart < z.totaal + (200ull << 20)) return GEEN_PLAATS;
    Fout r = GOED; uint64_t klaar = 0; std::vector<uint8_t> k(4u << 20); size_t nf = 0, nd = 0; const bool eigen = CreateDirectoryW(t.c_str(), 0) || GetLastError() == ERROR_ALREADY_EXISTS; if (!eigen) return MISLUKT;
    for (; nd < z.d.size(); nd++) CreateDirectoryW((t + z.d[nd]).c_str(), 0);
    for (; nf < z.f.size() && r == GOED; nf++) { HANDLE o = CreateFileW((t + z.f[nf].naam).c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (o == INVALID_HANDLE_VALUE) { r = MISLUKT; break; }
        for (auto& s : z.f[nf].s) for (uint64_t q = 0; q < s.n && r == GOED;) { const uint32_t n = (uint32_t)(s.n - q < k.size() ? s.n - q : k.size()); DWORD g2 = 0; if (stop) r = GESTOPT; else if (!z.lees(s.van + q, k.data(), n) || !WriteFile(o, k.data(), n, &g2, 0) || g2 != n) r = MISLUKT; q += n; klaar += n; deel = (int)(klaar * 1000 / (z.totaal ? z.totaal : 1)); }
        CloseHandle(o); }
    if (r == GOED && MoveFileW(t.c_str(), doel.c_str())) return GOED; if (r == GOED) r = MISLUKT;
    for (size_t i = 0; i < nf; i++) DeleteFileW((t + z.f[i].naam).c_str()); for (size_t i = nd; i-- > 0;) RemoveDirectoryW((t + z.d[i]).c_str()); RemoveDirectoryW(t.c_str());      /* alleen wat we zelf maakten */
    return r;
}
}
