/* EBOOT.elf maken uit EBOOT.BIN van het eigen spel, met de RPCS3 die al op de pc staat (rpcs3.exe --decrypt, zonder venster).
 * Zo zitten er in dit project geen sleutels. */
#pragma once
#include <windows.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <deque>
#include <string>
#include <vector>
namespace elf {
typedef std::wstring W;
enum Fout { GOED, GESTOPT, GEEN_RPCS3, TE_OUD, STAAT_OPEN, MISLUKT };
inline bool er(const W& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

/* pas sinds 2022 kan RPCS3 dit zonder venster; dan staat deze hulptekst erin */
inline bool kan(const W& exe)
{
    static const char m[] = "Decrypt PS3 binaries"; const size_t l = sizeof m - 1; bool r = false;
    HANDLE h = CreateFileW(exe.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0); if (h == INVALID_HANDLE_VALUE) return false;
    std::vector<char> b((4u << 20) + l); size_t oud = 0; DWORD n;
    while (!r && ReadFile(h, b.data() + oud, 4u << 20, &n, 0) && n) { const size_t t = oud + n; r = std::search(b.begin(), b.begin() + t, m, m + l) != b.begin() + t; oud = std::min(l, t); memmove(b.data(), b.data() + t - oud, oud); }
    CloseHandle(h); return r;
}
/* breedte eerst, en nooit eindeloos */
inline void zoek_in(const W& begin, int diep, int hoogstens, std::vector<W>& uit, std::atomic<bool>& stop)
{
    std::deque<std::pair<W, int>> q; if (begin.size() > 1) q.push_back({ begin, 0 });
    while (!q.empty() && hoogstens-- > 0 && !stop) {
        const auto m = q.front(); q.pop_front(); if (er(m.first + L"\\rpcs3.exe")) uit.push_back(m.first + L"\\rpcs3.exe"); if (m.second >= diep) continue;
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((m.first + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue;
        do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_SYSTEM)) && f.cFileName[0] != '.' && f.cFileName[0] != '$' && lstrcmpiW(f.cFileName, L"Windows") && lstrcmpiW(f.cFileName, L"dev_hdd0")) q.push_back({ m.first + L"\\" + f.cFileName, m.second + 1 }); while (FindNextFileW(h, &f));
        FindClose(h);
    }
}
/* alle RPCS3's op de gewone plekken, de nieuwste eerst */
inline std::vector<W> zoek(const std::vector<W>& bij, std::atomic<bool>& stop)
{
    std::vector<W> v; for (W m : bij) for (int i = 0; i < 12 && m.size() > 2; i++) { zoek_in(m, 0, 1, v, stop); zoek_in(m + L"\\rpcs3", 0, 1, v, stop); const size_t k = m.find_last_of(L'\\'); if (k == W::npos) break; m.resize(k); }     /* veel mensen zetten hun spellen bij RPCS3 */
    const struct { const KNOWNFOLDERID* id; const wchar_t* onder; int diep; } p[] = { { &FOLDERID_Desktop, L"", 3 }, { &FOLDERID_Documents, L"", 3 }, { &FOLDERID_Downloads, L"", 3 }, { &FOLDERID_ProgramFiles, L"", 2 }, { &FOLDERID_ProgramFilesX86, L"", 2 }, { &FOLDERID_LocalAppData, L"\\Programs", 2 }, { &FOLDERID_RoamingAppData, L"\\emudeck\\Emulators", 1 } };
    for (auto& k : p) { PWSTR s = 0; if (SUCCEEDED(SHGetKnownFolderPath(*k.id, 0, 0, &s)) && s) zoek_in(W(s) + k.onder, k.diep, 3000, v, stop); CoTaskMemFree(s); }
    wchar_t st[] = L"A:"; const DWORD d = GetLogicalDrives(); for (int i = 2; i < 26; i++) if (d >> i & 1) { st[0] = (wchar_t)(L'A' + i); if (GetDriveTypeW((W(st) + L"\\").c_str()) == DRIVE_FIXED) zoek_in(st, 3, 6000, v, stop); }
    std::vector<std::pair<uint64_t, W>> t; for (auto& e : v) { WIN32_FILE_ATTRIBUTE_DATA a; bool al = false; for (auto& o : t) al |= !lstrcmpiW(o.second.c_str(), e.c_str()); if (!al && GetFileAttributesExW(e.c_str(), GetFileExInfoStandard, &a)) t.push_back({ (uint64_t)a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime, e }); }
    std::stable_sort(t.begin(), t.end(), [](auto& a, auto& b) { return a.first > b.first; }); v.clear(); for (auto& e : t) v.push_back(e.second); return v;
}
inline bool draait() { bool r = false; HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e; e.dwSize = sizeof e; if (h == INVALID_HANDLE_VALUE) return false; for (BOOL k = Process32FirstW(h, &e); k && !r; k = Process32NextW(h, &e)) r = !lstrcmpiW(e.szExeFile, L"rpcs3.exe"); CloseHandle(h); return r; }

/* werk = eigen tijdelijke map: het spel van de speler wordt alleen gelezen. Het resultaat is werk\EBOOT.elf. */
inline Fout een(const W& exe, const W& bin, const W& werk, std::atomic<bool>& stop)
{
    const W b = werk + L"\\EBOOT.BIN", u = werk + L"\\EBOOT.elf", map = exe.substr(0, exe.find_last_of(L'\\')); CreateDirectoryW(werk.c_str(), 0); DeleteFileW(u.c_str()); SetFileAttributesW(b.c_str(), FILE_ATTRIBUTE_NORMAL);
    if (!CopyFileW(bin.c_str(), b.c_str(), FALSE)) return MISLUKT; SetFileAttributesW(b.c_str(), FILE_ATTRIBUTE_NORMAL);
    SECURITY_ATTRIBUTES sa = { sizeof sa, 0, TRUE }; HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, 0);
    STARTUPINFOW si = { sizeof si }; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; si.hStdInput = si.hStdOutput = si.hStdError = nul; PROCESS_INFORMATION pi; W c = L"\"" + exe + L"\" --decrypt \"" + b + L"\"";
    const HANDLE taak = CreateJobObjectW(0, 0); JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {}; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(taak, JobObjectExtendedLimitInformation, &li, sizeof li);
    const UINT oud = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX); Fout r = MISLUKT;
    if (CreateProcessW(exe.c_str(), &c[0], 0, 0, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, 0, map.c_str(), &si, &pi)) {
        AssignProcessToJobObject(taak, pi.hProcess); ResumeThread(pi.hThread); CloseHandle(pi.hThread);
        for (int i = 0; i < 900 && !stop && WaitForSingleObject(pi.hProcess, 100) == WAIT_TIMEOUT; i++) {}      /* hoogstens anderhalve minuut */
        if (WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT) { TerminateJobObject(taak, 9); WaitForSingleObject(pi.hProcess, 5000); }
        CloseHandle(pi.hProcess); if (stop) r = GESTOPT; else if (er(u)) r = GOED;
    }
    SetErrorMode(oud); CloseHandle(taak); if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul); DeleteFileW(b.c_str()); return r;
}
inline Fout omzetten(const W& keus, const std::vector<W>& bij, const W& bin, const W& werk, std::atomic<bool>& stop, bool eigen = false)
{
    std::vector<W> v; if (!keus.empty()) v.push_back(keus); else v = zoek(bij, stop); if (stop) return GESTOPT; if (v.empty()) return GEEN_RPCS3;
    v.erase(std::remove_if(v.begin(), v.end(), [](const W& e) { return !kan(e); }), v.end()); if (v.empty()) return TE_OUD;
    if (!eigen && draait()) return STAAT_OPEN; Fout r = MISLUKT; for (size_t i = 0; i < v.size() && i < 4 && r == MISLUKT; i++) r = een(v[i], bin, werk, stop); return r;
}
}
