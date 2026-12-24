// Registro.cpp - Leer el registro de Windows, hacer copias de lo que se quita y llevar el historial.
#include "Registro.hpp"

#include <algorithm>
#include <cwchar>
#include <mutex>

namespace opt {
// ===================================================================
//  Registro de Windows
// ===================================================================
wstring hiveName(HKEY h) { return h == HKEY_LOCAL_MACHINE ? L"HKLM" : L"HKCU"; }
wstring regDisplay(HKEY h, REGSAM view, const wstring& sub) {
    wstring s = sub;
    if (h == HKEY_LOCAL_MACHINE && view == KEY_WOW64_32KEY && startsWith(lower(s), L"software\\"))
        s = s.substr(0, 8) + L"\\WOW6432Node" + s.substr(8);
    return hiveName(h) + L"\\" + s;
}
WVec regEnumKeys(HKEY root, const wstring& sub, REGSAM view) {
    WVec v; HKEY h;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ | view, &h) != ERROR_SUCCESS) return v;
    wchar_t name[512];
    for (DWORD i = 0;; ++i) {
        DWORD len = 512;
        LONG e = RegEnumKeyExW(h, i, name, &len, nullptr, nullptr, nullptr, nullptr);
        if (e == ERROR_NO_MORE_ITEMS) break;
        if (e == ERROR_SUCCESS) v.push_back(wstring(name, len));
        else if (e != ERROR_MORE_DATA) break;
    }
    RegCloseKey(h);
    return v;
}
wstring regStr(HKEY h, const wchar_t* val) {
    DWORD type = 0, sz = 0;
    if (RegQueryValueExW(h, val, nullptr, &type, nullptr, &sz) != ERROR_SUCCESS) return L"";
    if (type != REG_SZ && type != REG_EXPAND_SZ) return L"";
    std::vector<wchar_t> b(sz / 2 + 2, 0);
    if (RegQueryValueExW(h, val, nullptr, &type, (BYTE*)b.data(), &sz) != ERROR_SUCCESS) return L"";
    wstring s(b.data());
    if (type == REG_EXPAND_SZ) s = expandEnv(s);
    return s;
}
DWORD regDword(HKEY h, const wchar_t* val) {
    DWORD type = 0, v = 0, sz = sizeof(v);
    if (RegQueryValueExW(h, val, nullptr, &type, (BYTE*)&v, &sz) != ERROR_SUCCESS || type != REG_DWORD) return 0;
    return v;
}
bool regKeyExists(HKEY root, const wstring& sub, REGSAM view) {
    HKEY h;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ | view, &h) != ERROR_SUCCESS) return false;
    RegCloseKey(h);
    return true;
}
std::vector<Uninst> readUninstall() {
    std::vector<Uninst> v;
    struct R { HKEY h; REGSAM view; } rs[] = {{HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY},
                                              {HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY},
                                              {HKEY_CURRENT_USER, 0}};
    const wstring base = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
    for (auto& r : rs) {
        for (auto& k : regEnumKeys(r.h, base, r.view)) {
            HKEY hk; wstring sub = base + L"\\" + k;
            if (RegOpenKeyExW(r.h, sub.c_str(), 0, KEY_READ | r.view, &hk) != ERROR_SUCCESS) continue;
            Uninst u;
            u.name = regStr(hk, L"DisplayName");
            u.publisher = regStr(hk, L"Publisher");
            u.location = trim(regStr(hk, L"InstallLocation"));
            u.location.erase(std::remove(u.location.begin(), u.location.end(), L'"'), u.location.end());
            u.location = stripSlash(u.location);
            u.uninstall = regStr(hk, L"UninstallString");
            u.icon = regStr(hk, L"DisplayIcon");
            u.version = regStr(hk, L"DisplayVersion");
            u.fecha = regStr(hk, L"InstallDate");
            u.bytes = (uint64_t)regDword(hk, L"EstimatedSize") * 1024;
            u.sysComp = regDword(hk, L"SystemComponent") == 1;
            RegCloseKey(hk);
            if (u.name.empty()) continue;
            u.hive = r.h; u.view = r.view; u.sub = sub; u.key = k;
            v.push_back(u);
        }
    }
    return v;
}
wstring exeFromCommand(wstring cmd) {
    cmd = trim(expandEnv(cmd));
    if (cmd.empty()) return L"";
    if (cmd[0] == L'"') { size_t e = cmd.find(L'"', 1); return e == wstring::npos ? cmd.substr(1) : cmd.substr(1, e - 1); }
    wstring l = lower(cmd);
    size_t k = l.find(L".exe");
    if (k != wstring::npos) return cmd.substr(0, k + 4);
    size_t sp = cmd.find(L' ');
    return sp == wstring::npos ? cmd : cmd.substr(0, sp);
}
bool uninstallerExists(const Uninst& u) {
    wstring exe = exeFromCommand(u.uninstall);
    if (exe.empty() || exe.find(L'\\') == wstring::npos) return true;
    wstring n = lower(nameOf(exe));
    if (n == L"msiexec.exe" || n == L"rundll32.exe" || n == L"cmd.exe" || n == L"powershell.exe" || n == L"wscript.exe")
        return true;
    return exists(exe);
}

// ===================================================================
//  Registro de operaciones, copias del registro y ajustes
// ===================================================================
wstring stamp(bool compact) {
    SYSTEMTIME s; GetLocalTime(&s); wchar_t b[64];
    if (compact) swprintf(b, 64, L"%04u%02u%02u_%02u%02u%02u", (unsigned)s.wYear, (unsigned)s.wMonth, (unsigned)s.wDay, (unsigned)s.wHour, (unsigned)s.wMinute, (unsigned)s.wSecond);
    else swprintf(b, 64, L"%04u-%02u-%02u %02u:%02u:%02u", (unsigned)s.wYear, (unsigned)s.wMonth, (unsigned)s.wDay, (unsigned)s.wHour, (unsigned)s.wMinute, (unsigned)s.wSecond);
    return b;
}
wstring logPath() { return join(P.datos, L"registro_eliminaciones.txt"); }
wstring backupDir() { return join(P.datos, L"copias_registro"); }
static std::mutex g_logMx;
void logLine(const wstring& s) {
    std::lock_guard<std::mutex> l(g_logMx);
    HANDLE h = CreateFileW(logPath().c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER sz{}; GetFileSizeEx(h, &sz);
    std::string u;
    if (sz.QuadPart == 0) u = "\xEF\xBB\xBF";
    u += toUtf8(stamp(false) + L"  " + s + L"\r\n");
    DWORD w; WriteFile(h, u.data(), (DWORD)u.size(), &w, nullptr);
    CloseHandle(h);
}
bool runHidden(const wstring& cmd, DWORD timeoutMs, DWORD& code) {
    STARTUPINFOW si{}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(0);
    if (!CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, timeoutMs);
    code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return true;
}
bool regBackup(HKEY hive, const wstring& sub, REGSAM view, wstring& file) {
    CreateDirectoryW(backupDir().c_str(), nullptr);
    static int counter = 0;
    file = join(backupDir(), stamp(true) + L"_" + std::to_wstring(++counter) + L".reg");
    wstring cmd = L"reg.exe export \"" + hiveName(hive) + L"\\" + sub + L"\" \"" + file + L"\" /y";
    if (view == KEY_WOW64_32KEY) cmd += L" /reg:32";
    else if (view == KEY_WOW64_64KEY) cmd += L" /reg:64";
    DWORD code = 1;
    return runHidden(cmd, 60000, code) && code == 0 && exists(file);
}
bool runCapture(const wstring& cmd, std::string& out, DWORD timeoutMs) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rd, wr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return false;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = wr; si.hStdError = wr;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> b(cmd.begin(), cmd.end()); b.push_back(0);
    if (!CreateProcessW(nullptr, b.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(rd); CloseHandle(wr); return false;
    }
    CloseHandle(wr);
    char buf[8192]; DWORD n; ULONGLONG t0 = GetTickCount64();
    while (ReadFile(rd, buf, sizeof(buf), &n, nullptr) && n) {
        out.append(buf, n);
        if (GetTickCount64() - t0 > timeoutMs) break;
    }
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return true;
}

// Los servicios y controladores de Windows: su ejecutable no se toca nunca
static wstring rutaServicio(const wstring& imagen) {
    wstring r = exeFromCommand(imagen);
    const wstring l = lower(r);
    if (startsWith(l, L"\\??\\")) r = r.substr(4);
    else if (startsWith(l, L"\\systemroot\\")) r = join(P.windir, r.substr(12));
    else if (startsWith(l, L"system32\\")) r = join(P.windir, r);
    return r;
}
static wstring imagenDe(const wstring& sub, DWORD* inicio) {
    HKEY h;
    wstring r;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, sub.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &h) != ERROR_SUCCESS) return r;
    r = regStr(h, L"ImagePath");
    if (inicio) *inicio = regDword(h, L"Start");
    RegCloseKey(h);
    return r;
}
std::vector<std::pair<wstring, wstring>> serviciosConRuta() {
    std::vector<std::pair<wstring, wstring>> v;
    const wstring base = L"SYSTEM\\CurrentControlSet\\Services";
    for (const wstring& n : regEnumKeys(HKEY_LOCAL_MACHINE, base, KEY_WOW64_64KEY)) {
        const wstring r = rutaServicio(imagenDe(base + L"\\" + n, nullptr));
        if (r.size() > 3 && r[1] == L':') v.push_back({n, r});
    }
    return v;
}
bool servicioHuerfano(const wstring& sub) {
    DWORD inicio = 0;
    const wstring imagen = imagenDe(sub, &inicio), r = rutaServicio(imagen);
    if (imagen.empty() || r.size() < 4 || r[1] != L':' || inicio < 2) return false;  // 0 y 1 son de arranque
    return !inside(norm(r), norm(P.windir)) && exists(r.substr(0, 3)) && !exists(r);  // con la unidad sin conectar no se sabe
}
static WVec logLines() {
    WVec out;
    HANDLE h = CreateFileW(logPath().c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return out;
    LARGE_INTEGER sz{}; GetFileSizeEx(h, &sz);
    if (sz.QuadPart <= 0 || sz.QuadPart > 64LL * 1024 * 1024) { CloseHandle(h); return out; }
    std::string data((size_t)sz.QuadPart, '\0');
    DWORD rd = 0; ReadFile(h, &data[0], (DWORD)data.size(), &rd, nullptr);
    CloseHandle(h);
    data.resize(rd);
    if (data.size() >= 3 && (unsigned char)data[0] == 0xEF) data = data.substr(3);
    wstring w = fromUtf8(data);
    size_t a = 0;
    while (a < w.size()) {
        size_t b = w.find(L'\n', a);
        if (b == wstring::npos) b = w.size();
        wstring line = w.substr(a, b - a);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (!line.empty()) out.push_back(line);
        a = b + 1;
    }
    return out;
}

std::vector<LogEntry> readLog(size_t maxLines) {
    std::vector<LogEntry> v;
    WVec lines = logLines();
    for (size_t i = lines.size(); i-- > 0 && v.size() < maxLines;) {
        const wstring& l = lines[i];
        if (l.size() < 21) continue;
        LogEntry e;
        e.when = l.substr(0, 19);
        wstring rest = trim(l.substr(19));
        size_t sp = rest.find(L' ');
        e.action = sp == wstring::npos ? rest : rest.substr(0, sp);
        rest = sp == wstring::npos ? L"" : trim(rest.substr(sp));
        if (e.action == L"INICIO") continue;
        if (e.action == L"ELIMINADO" || e.action == L"REINICIO" || e.action == L"PARCIAL" || e.action == L"PAPELERA") {
            size_t s1 = rest.find(L' ');
            size_t s2 = s1 == wstring::npos ? wstring::npos : rest.find(L' ', s1 + 1);
            if (s2 != wstring::npos) { e.size = rest.substr(0, s2); e.path = trim(rest.substr(s2)); }
            else e.path = rest;
        } else if (e.action == L"RESUMEN") {
            size_t k = rest.find(L" [bytes=");
            e.path = k == wstring::npos ? rest : rest.substr(0, k);
        } else e.path = rest;
        const size_t c = e.path.find(L"  (copia: ");
        if (c != wstring::npos) { e.copia = e.path.substr(c + 10); if (!e.copia.empty()) e.copia.pop_back(); e.path = e.path.substr(0, c); }
        v.push_back(e);
    }
    return v;
}

Total historyStats() {
    Total t;
    for (auto& l : logLines()) {
        const size_t k = l.find(L"RESUMEN");
        if (k == wstring::npos || k > 24) continue;
        ++t.cleanups;
        t.items += (uint64_t)_wtoi64(trim(l.substr(k + 7)).c_str());
        const size_t b = l.find(L"[bytes=");
        const uint64_t v = b == wstring::npos ? 0 : (uint64_t)_wtoi64(l.c_str() + b + 7);
        t.freed += v;
        const wstring mes = l.substr(0, 7);
        if (t.meses.empty() || t.meses.back().first != mes) t.meses.push_back({mes, 0});
        t.meses.back().second += v;
    }
    return t;
}
}  // namespace opt
