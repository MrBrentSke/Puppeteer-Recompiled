/* Een PS3-ISO uitpakken: alleen de map PS3_GAME (ISO 9660, met of zonder Joliet).
 * Een versleutelde ISO kan ook, als de speler het sleutelbestand van zijn schijf ernaast zet: zelfde naam met .dkey of .key. */
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
namespace iso {
enum Fout { GOED, GESTOPT, GEEN_SPEL, VERSLEUTELD, FOUTE_SLEUTEL, GEEN_PLAATS, MISLUKT };
struct Stuk { uint64_t van, n; };
struct Bestand { std::wstring naam; std::vector<Stuk> s; uint64_t n = 0; };
struct Lezer {
    HANDLE h = INVALID_HANDLE_VALUE; uint64_t lang = 0; bool joliet = false; std::vector<Bestand> f; std::vector<std::wstring> d; uint64_t totaal = 0; int teller = 0;
    BCRYPT_ALG_HANDLE alg = 0; BCRYPT_KEY_HANDLE sleutel = 0; std::vector<uint32_t> open; std::vector<uint8_t> tijdelijk;      /* open: eerste en laatste sector van elk stuk dat niet versleuteld is */
    ~Lezer() { if (sleutel) BCryptDestroyKey(sleutel); if (alg) BCryptCloseAlgorithmProvider(alg, 0); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    static uint32_t b32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
    bool zoek_sleutel(const std::wstring& pad)
    {
        uint8_t k[16]; bool er = false; const size_t punt = pad.find_last_of(L'.');
        for (const wchar_t* e : { L".dkey", L".key" }) for (const std::wstring& basis : { pad.substr(0, punt), pad }) { if (er) break; HANDLE f = CreateFileW((basis + e).c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) continue;
            char t[200]; DWORD n = 0; ReadFile(f, t, sizeof t, &n, 0); CloseHandle(f); if (n == 16) { memcpy(k, t, 16); er = true; continue; }
            int c = 0; for (DWORD i = 0; i < n && c < 32; i++) { const char q = t[i]; const int v = q >= '0' && q <= '9' ? q - '0' : q >= 'a' && q <= 'f' ? q - 'a' + 10 : q >= 'A' && q <= 'F' ? q - 'A' + 10 : -1; if (v < 0) { if (c) break; continue; } k[c / 2] = (uint8_t)(c & 1 ? k[c / 2] | v : v << 4); c++; }
            er = c == 32; }
        uint8_t s[2048]; if (!er || !lees(0, s, 2048)) return false; const uint32_t n = b32(s); if (n < 2 || n > 127) return false; for (uint32_t i = 0; i < n * 2; i++) open.push_back(b32(s + 8 + 4 * i));
        return !BCryptOpenAlgorithmProvider(&alg, BCRYPT_AES_ALGORITHM, 0, 0) && !BCryptSetProperty(alg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_CBC, sizeof BCRYPT_CHAIN_MODE_CBC, 0) && !BCryptGenerateSymmetricKey(alg, &sleutel, 0, 0, k, 16, 0);
    }
    bool is_open(uint32_t s) const { for (size_t i = 0; i + 1 < open.size(); i += 2) if (s >= open[i] && s <= open[i + 1]) return true; return false; }
    bool lees(uint64_t van, void* b, uint32_t n)
    {
        if (!sleutel) return lees_ruw(van, b, n); const uint32_t s0 = (uint32_t)(van / 2048), s1 = (uint32_t)((van + n + 2047) / 2048); if (!n) return true;
        tijdelijk.resize((size_t)(s1 - s0) * 2048); if (!lees_ruw(s0 * 2048ull, tijdelijk.data(), (uint32_t)tijdelijk.size())) return false;
        for (uint32_t s = s0; s < s1; s++) if (!is_open(s)) { uint8_t iv[16] = {}; iv[12] = (uint8_t)(s >> 24); iv[13] = (uint8_t)(s >> 16); iv[14] = (uint8_t)(s >> 8); iv[15] = (uint8_t)s; uint8_t* p = &tijdelijk[(size_t)(s - s0) * 2048]; ULONG g = 0; if (BCryptDecrypt(sleutel, p, 2048, 0, iv, 16, p, 2048, &g, 0)) return false; }
        memcpy(b, &tijdelijk[van - s0 * 2048ull], n); return true;
    }
    bool lees_ruw(uint64_t van, void* b, uint32_t n) { LARGE_INTEGER p; p.QuadPart = (LONGLONG)van; DWORD k = 0; return van + n <= lang && SetFilePointerEx(h, p, 0, FILE_BEGIN) && ReadFile(h, b, n, &k, 0) && k == n; }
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
inline Fout probeer(const std::wstring& pad, const std::wstring& doel, std::atomic<int>& deel, std::atomic<bool>& stop, bool met)
{
    Lezer z; z.h = CreateFileW(pad.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0); LARGE_INTEGER l; if (z.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(z.h, &l)) return MISLUKT; z.lang = l.QuadPart;
    if (met && !z.zoek_sleutel(pad)) return VERSLEUTELD;
    uint8_t b[2048], w[34] = {}; bool er = false;
    for (int i = 16; i < 32; i++) { if (!z.lees(i * 2048ull, b, 2048) || memcmp(b + 1, "CD001", 5) || b[0] == 255) break; const bool j = b[0] == 2 && b[88] == '%' && b[89] == '/'; if (b[0] == 1 || j) { memcpy(w, b + 156, 34); z.joliet = j; er = true; if (j) break; } }
    if (!er) return GEEN_SPEL;
    std::vector<Lezer::Item> v; const Lezer::Item* g = nullptr; if (!z.map(Lezer::u32(w + 2), Lezer::u32(w + 10), v)) return VERSLEUTELD; for (auto& i : v) if ((i.vlag & 2) && !lstrcmpiW(i.naam.c_str(), L"PS3_GAME")) g = &i;
    if (!g) return GEEN_SPEL; if (!z.loop(g->lba, g->n, L"", 0)) return VERSLEUTELD;
    bool spel = false; for (auto& f : z.f) { if (!lstrcmpiW(f.naam.c_str(), L"\\USRDIR\\data\\dddd.img")) spel = true; if (!lstrcmpiW(f.naam.c_str(), L"\\USRDIR\\EBOOT.BIN") && f.n >= 4) { char m[4]; if (!z.lees(f.s[0].van, m, 4)) return MISLUKT; if (memcmp(m, "SCE\0", 4)) return VERSLEUTELD; }
        if (!lstrcmpiW(f.naam.c_str(), L"\\PARAM.SFO") && f.n >= 4) { char m[4]; if (!z.lees(f.s[0].van, m, 4)) return MISLUKT; if (memcmp(m, "\0PSF", 4)) return VERSLEUTELD; } }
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
inline Fout uitpakken(const std::wstring& pad, const std::wstring& doel, std::atomic<int>& deel, std::atomic<bool>& stop)
{
    Fout r = probeer(pad, doel, deel, stop, false); if (r != VERSLEUTELD && r != GEEN_SPEL) return r;
    Lezer z; LARGE_INTEGER l; z.h = CreateFileW(pad.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (z.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(z.h, &l)) return MISLUKT; z.lang = l.QuadPart; if (!z.zoek_sleutel(pad)) return r;
    r = probeer(pad, doel, deel, stop, true); return r == VERSLEUTELD ? FOUTE_SLEUTEL : r;
}
}
