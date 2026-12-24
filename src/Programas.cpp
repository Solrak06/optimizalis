// Programas.cpp - Desinstalar de verdad: el desinstalador oficial y despues todo lo que deja.
#include "Programas.hpp"

#include "Analisis.hpp"
#include "Borrado.hpp"
#include "Guarda.hpp"
#include "Indice.hpp"
#include "Registro.hpp"

#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cwctype>
#include <map>
#include <set>

namespace opt {
// Con que se reconoce cada resto de un programa
struct Trace {
    WVec terms;                 // nombres (minúsculas) que deben aparecer en el nombre del archivo/clave
    WVec dirs;                  // carpetas de instalación (norm)
    std::set<wstring> exes;     // ejecutables del programa (minúsculas, con .exe)
    bool hasProg = false;       // se conoce la entrada de "Programas y características"
};

static bool genericWord(const wstring& w) {
    static const std::set<wstring> s = {
        L"setup", L"install", L"installer", L"uninstall", L"update", L"updater", L"launcher", L"program", L"programs",
        L"app", L"apps", L"application", L"game", L"games", L"tool", L"tools", L"client", L"service", L"helper",
        L"common", L"shared", L"bin", L"runtime", L"driver", L"drivers", L"plugin", L"plugins", L"data", L"config",
        L"cache", L"logs", L"temp", L"user", L"users", L"software", L"edition", L"free", L"beta", L"home", L"studio",
        L"player", L"manager", L"viewer", L"editor", L"desktop", L"online", L"system", L"windows", L"microsoft",
        L"x64", L"x86", L"64-bit", L"32-bit", L"version", L"current", L"files", L"local", L"roaming", L"default"};
    return s.count(w) > 0;
}
// "Playnite 10.32 (x64)" -> "playnite"
static wstring cleanName(const wstring& name) {
    wstring s = lower(name);
    size_t k = s.find(L" (");
    if (k != wstring::npos) s = s.substr(0, k);
    k = s.find(L" - ");
    if (k != wstring::npos) s = s.substr(0, k);
    WVec ws; wstring cur;
    for (wchar_t c : s) { if (c == L' ') { if (!cur.empty()) ws.push_back(cur); cur.clear(); } else cur += c; }
    if (!cur.empty()) ws.push_back(cur);
    while (!ws.empty()) {
        const wstring& w = ws.back();
        bool ver = iswdigit(w[0]) || (w.size() > 1 && w[0] == L'v' && iswdigit(w[1]));
        if (ver || w == L"x64" || w == L"x86" || w == L"64-bit" || w == L"32-bit") ws.pop_back(); else break;
    }
    wstring r;
    for (auto& w : ws) { if (!r.empty()) r += L' '; r += w; }
    return r;
}
static void addTerm(Trace& t, const wstring& raw) {
    wstring w = lower(trim(raw)), why;
    if (w.size() < 4 || genericWord(w) || !validTerm(w, why)) return;
    if (std::find(t.terms.begin(), t.terms.end(), w) == t.terms.end()) t.terms.push_back(w);
}
static bool termMatch(const Trace& t, const wstring& lowerName) {
    for (auto& w : t.terms) if (contains(lowerName, w)) return true;
    return false;
}
// El nombre (sin extensión) es exactamente uno de los términos: "Playnite", "Playnite.lnk"
static bool termExact(const Trace& t, const wstring& name) {
    wstring b = alnum(name), e = alnum(extOf(name));
    if (!e.empty() && b.size() > e.size() && endsWith(b, e)) b = b.substr(0, b.size() - e.size());
    for (auto& w : t.terms) if (b == alnum(w)) return true;
    return false;
}
// El texto (ruta, comando) apunta dentro de una carpeta del programa
static bool refersTo(const Trace& t, const wstring& text) {
    if (t.dirs.empty() || text.empty()) return false;
    wstring s = norm(expandEnv(text));
    for (auto& d : t.dirs) {
        size_t k = s.find(d);
        while (k != wstring::npos) {
            size_t e = k + d.size();
            if (e == s.size() || s[e] == L'\\' || s[e] == L'"' || s[e] == L' ' || s[e] == L',') return true;
            k = s.find(d, k + 1);
        }
    }
    return false;
}
static bool exeExact(const Trace& t, const wstring& name) { return t.exes.count(lower(name)) > 0; }

// Carpetas donde un resto con el nombre exacto del programa es claramente suyo (no son archivos personales)
bool appZone(const wstring& n) {
    for (const wstring& r : {P.local, P.roaming, P.localLow, P.programData, P.pf, P.pf86, P.smUser, P.smAll, P.temp})
        if (!r.empty() && insideStrict(n, norm(r))) return true;
    return false;
}

// La carpeta de un programa solo sirve de huella si no es una de las grandes
static bool esencialPara(const wstring& d) {
    const wstring n = norm(d);
    for (const wstring& e : {P.windir, P.profile, P.appdata, P.local, P.roaming, P.localLow, P.programData, P.pf, P.pf86, P.temp, P.desktop, P.documents, P.downloads, P.pictures, P.music, P.videos,
                             P.users, P.publicDir, P.smUser, P.smAll, P.exeDir, join(P.local, L"Programs"), join(P.pf, L"Common Files"), join(P.pf86, L"Common Files")})
        if (!e.empty() && inside(norm(e), n)) return true;
    return inside(n, norm(P.windir));
}
static void addDir(Trace& t, const wstring& dir) {
    wstring d = stripSlash(trim(dir));
    if (d.size() <= 3 || esencialPara(d)) return;  // Program Files, AppData…: no sirve como huella
    wstring n = norm(d);
    if (std::find(t.dirs.begin(), t.dirs.end(), n) == t.dirs.end()) t.dirs.push_back(n);
}

static Trace buildTrace(const wstring& termIn, const Uninst* u) {
    Trace t;
    wstring term = lower(trim(termIn));
    if (!term.empty()) t.terms.push_back(term);  // lo que escribió el usuario siempre cuenta
    if (!u) return t;
    t.hasProg = true;
    addTerm(t, cleanName(u->name));
    wstring loc = u->location;
    if (loc.empty() && !u->icon.empty()) {
        wstring ic = exeFromCommand(u->icon);
        size_t comma = ic.find(L',');
        if (comma != wstring::npos) ic = ic.substr(0, comma);
        if (ic.find(L'\\') != wstring::npos) loc = parentOf(ic);
    }
    if (loc.empty()) {
        wstring un = exeFromCommand(u->uninstall);
        wstring nl = lower(nameOf(un));
        if (un.find(L'\\') != wstring::npos && nl != L"msiexec.exe" && nl != L"rundll32.exe") loc = parentOf(un);
    }
    if (!loc.empty()) {
        addDir(t, loc);
        if (!t.dirs.empty()) addTerm(t, nameOf(stripSlash(loc)));
    }
    wstring key = u->key;
    if (endsWith(lower(key), L"_is1")) key = key.substr(0, key.size() - 4);
    if (!key.empty() && key[0] != L'{') addTerm(t, key);
    // Ejecutables del programa (se leen ANTES de desinstalar, después ya no existen)
    for (auto& d : t.dirs) {
        WVec kids; listDir(d, kids);
        for (auto& k : kids) if (extOf(k) == L".exe") t.exes.insert(lower(nameOf(k)));
        for (auto& k : kids) {
            if (!isDirPath(k)) continue;
            WVec sub; listDir(k, sub);
            for (auto& s : sub) if (extOf(s) == L".exe") t.exes.insert(lower(nameOf(s)));
        }
    }
    wstring ic = exeFromCommand(u->icon);
    if (endsWith(lower(ic), L".exe")) t.exes.insert(lower(nameOf(ic)));
    for (auto it = t.exes.begin(); it != t.exes.end();) {
        wstring n = *it;
        if (startsWith(n, L"unins") || n == L"uninstall.exe" || n == L"uninst.exe" || n == L"update.exe" || n == L"setup.exe")
            it = t.exes.erase(it);
        else ++it;
    }
    return t;
}

// --- Ejecutar el desinstalador oficial y esperar a que termine (también los procesos hijos) ---
static uint64_t procCreated(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return 0;
    FILETIME c, e, k, u; uint64_t r = 0;
    if (GetProcessTimes(h, &c, &e, &k, &u)) r = ftToU(c);
    CloseHandle(h);
    return r;
}
static bool startUninstaller(const wstring& cmdIn, DWORD& pid, wstring& err) {
    wstring cmd = trim(expandEnv(cmdIn));
    STARTUPINFOW si{}; si.cb = sizeof(si); PROCESS_INFORMATION pi{};
    std::vector<wchar_t> b(cmd.begin(), cmd.end()); b.push_back(0);
    if (CreateProcessW(nullptr, b.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        pid = pi.dwProcessId; CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
        return true;
    }
    DWORD e = GetLastError();
    if (e != ERROR_ELEVATION_REQUIRED) { err = errMsg(e); return false; }
    // Pide permisos de administrador (UAC)
    wstring exe = exeFromCommand(cmd), args;
    size_t k = lower(cmd).find(lower(exe));
    if (k != wstring::npos) {
        size_t end = k + exe.size();
        if (end < cmd.size() && cmd[end] == L'"') ++end;
        args = trim(cmd.substr(end));
    }
    SHELLEXECUTEINFOW sei{}; sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    sei.lpVerb = L"runas"; sei.lpFile = exe.c_str(); sei.lpParameters = args.empty() ? nullptr : args.c_str();
    sei.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&sei) || !sei.hProcess) { err = L"No se concedieron permisos de administrador"; return false; }
    pid = GetProcessId(sei.hProcess);
    CloseHandle(sei.hProcess);
    return true;
}
// Espera a que terminen el desinstalador y todo lo que lance (Inno Setup y NSIS se copian a Temp y siguen desde allí)
static void waitProcessTree(DWORD root, uint64_t since) {
    std::set<DWORD> tree = {root}, seenDead;
    for (;;) {
        if (g_work.stop) return;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return;
        std::vector<std::pair<DWORD, DWORD>> all;  // pid, padre
        PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) do all.push_back({pe.th32ProcessID, pe.th32ParentProcessID}); while (Process32NextW(snap, &pe));
        CloseHandle(snap);
        bool grew = true;
        while (grew) {
            grew = false;
            for (auto& p : all)
                if (!tree.count(p.first) && !seenDead.count(p.first) && tree.count(p.second) && procCreated(p.first) >= since) {
                    tree.insert(p.first); grew = true;
                }
        }
        std::set<DWORD> present;
        for (auto& p : all) present.insert(p.first);
        for (DWORD id : tree) if (!present.count(id)) seenDead.insert(id);  // muertos: siguen en "tree" para reconocer a sus hijos
        bool anyLive = false;
        for (DWORD id : tree) if (!seenDead.count(id)) { anyLive = true; break; }
        if (!anyLive) return;
        Sleep(400);
    }
}
static bool stillInstalled(const Uninst& u) {
    if (!regKeyExists(u.hive, u.sub, u.view)) return false;
    return uninstallerExists(u);
}

// --- Accesos directos (.lnk) que apuntan al programa aunque su nombre sea distinto ---
wstring lnkTarget(const wstring& path) {
    wstring r;
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&sl))) return r;
    IPersistFile* pf = nullptr;
    if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void**)&pf))) {
        if (SUCCEEDED(pf->Load(path.c_str(), STGM_READ))) {
            wchar_t b[MAX_PATH * 2] = {0};
            if (SUCCEEDED(sl->GetPath(b, MAX_PATH * 2, nullptr, SLGP_RAWPATH))) r = b;
            if (r.empty()) { wchar_t a[1024] = {0}; if (SUCCEEDED(sl->GetArguments(a, 1024))) r = a; }
        }
        pf->Release();
    }
    sl->Release();
    return r;
}
static void searchShortcuts(Category& c, const Trace& t, std::set<wstring>& seen) {
    if (t.dirs.empty() && t.exes.empty()) return;
    wstring pubDesk = join(P.publicDir, L"Desktop");
    wstring quick = join(P.roaming, L"Microsoft\\Internet Explorer\\Quick Launch");
    for (const wstring& root : {P.desktop, pubDesk, P.smUser, P.smAll, quick}) {
        if (!isDirPath(root)) continue;
        walk(root, [&](const wstring& p, const WIN32_FIND_DATAW& fd, int) -> bool {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return true;
            if (lower(extOf(p)) != L".lnk") return true;
            wstring tg = lnkTarget(p);
            if (refersTo(t, tg) || (!tg.empty() && exeExact(t, nameOf(tg)) && !exists(expandEnv(tg)))) {
                if (!seen.insert(norm(p)).second) return true;
                Item* it = addPathItem(c, p, L"Acceso directo: abre " + shorten(tg, 70), Modo::RESTOS, true);
                if (it && it->blocked.empty()) it->strong = true;
            }
            return true;
        });
    }
}

// --- Tareas programadas (actualizadores, arranques ocultos) ---
static WVec csvRow(const wstring& line) {
    WVec v; wstring cur; bool q = false;
    for (size_t i = 0; i < line.size(); ++i) {
        wchar_t ch = line[i];
        if (q) { if (ch == L'"') { if (i + 1 < line.size() && line[i + 1] == L'"') { cur += L'"'; ++i; } else q = false; } else cur += ch; }
        else if (ch == L'"') q = true;
        else if (ch == L',') { v.push_back(cur); cur.clear(); }
        else cur += ch;
    }
    v.push_back(cur);
    return v;
}
static void searchTasks(Category& c, const Trace& t, std::set<wstring>& seen) {
    std::string raw;
    if (!runCapture(L"schtasks.exe /query /fo csv /v /nh", raw, 60000) || raw.empty()) return;
    int n = MultiByteToWideChar(CP_OEMCP, 0, raw.data(), (int)raw.size(), nullptr, 0);
    wstring all(n, L'\0');
    MultiByteToWideChar(CP_OEMCP, 0, raw.data(), (int)raw.size(), &all[0], n);
    size_t pos = 0;
    while (pos < all.size()) {
        size_t e = all.find(L'\n', pos);
        wstring line = all.substr(pos, e == wstring::npos ? wstring::npos : e - pos);
        pos = e == wstring::npos ? all.size() : e + 1;
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        WVec f = csvRow(line);
        if (f.size() < 9) continue;
        wstring name = f[1], run = f[8];
        if (name.empty() || name[0] != L'\\') continue;
        wstring ln = lower(name);
        if (startsWith(ln, L"\\microsoft\\")) continue;
        bool byDir = refersTo(t, run);
        if (!byDir && !termMatch(t, lower(nameOf(name)))) continue;
        if (!seen.insert(L"task:" + ln).second) continue;
        Item it; it.kind = Kind::Task; it.path = name; it.modo = Modo::RESTOS;
        it.note = L"Tarea programada: " + shorten(run, 90);
        it.strong = byDir && t.hasProg;
        c.items.push_back(it);
    }
}
bool deleteTask(Item& it, DelResult& r) {
    CreateDirectoryW(backupDir().c_str(), nullptr);
    static int counter = 0;
    wstring file = join(backupDir(), stamp(true) + L"_tarea" + std::to_wstring(++counter) + L".xml");
    std::string xml;
    if (!runCapture(L"schtasks.exe /query /xml /tn \"" + it.path + L"\"", xml, 20000) || xml.find("<Task") == std::string::npos) {
        r.err(it.path, L"No se pudo hacer copia de la tarea; por seguridad no se toca");
        return false;
    }
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, xml.data(), (DWORD)xml.size(), &w, nullptr); CloseHandle(h); }
    DWORD code = 1;
    if (!runHidden(L"schtasks.exe /delete /f /tn \"" + it.path + L"\"", 30000, code) || code != 0) {
        r.err(it.path, g_admin ? L"No se pudo eliminar la tarea" : L"No se pudo eliminar la tarea (prueba elevando permisos)");
        return false;
    }
    logLine(L"TAREA      " + it.path + L"  (copia: " + file + L")");
    return true;
}

// --- Registro ---
static void enumValues(HKEY root, REGSAM view, const wstring& sub,
                       const std::function<void(const wstring&, const wstring&)>& fn) {
    HKEY h;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ | view, &h) != ERROR_SUCCESS) return;
    DWORD maxName = 0, maxData = 0;
    RegQueryInfoKeyW(h, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &maxName, &maxData, nullptr, nullptr);
    std::vector<wchar_t> name(maxName + 2);
    std::vector<BYTE> data(maxData + 4);
    for (DWORD i = 0;; ++i) {
        DWORD nl = maxName + 1, dl = maxData + 2, type = 0;
        LONG e = RegEnumValueW(h, i, name.data(), &nl, nullptr, &type, data.data(), &dl);
        if (e == ERROR_NO_MORE_ITEMS) break;
        if (e != ERROR_SUCCESS) continue;
        wstring vn(name.data(), nl), vd;
        if (type == REG_SZ || type == REG_EXPAND_SZ) { data[dl] = 0; data[dl + 1] = 0; vd = (const wchar_t*)data.data(); }
        fn(vn, vd);
    }
    RegCloseKey(h);
}
static wstring regDefault(HKEY root, REGSAM view, const wstring& sub) {
    HKEY h; wstring r;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ | view, &h) != ERROR_SUCCESS) return r;
    r = regStr(h, L"");
    RegCloseKey(h);
    return r;
}
static wstring regValueStr(HKEY root, REGSAM view, const wstring& sub, const wchar_t* val) {
    HKEY h; wstring r;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ | view, &h) != ERROR_SUCCESS) return r;
    r = regStr(h, val);
    RegCloseKey(h);
    return r;
}

static void searchRegistry(Category& c, const Trace& t, const Uninst* prog, bool progGone, std::set<wstring>& seen) {
    auto addKey = [&](HKEY h, REGSAM view, const wstring& sub, const wstring& note, bool prot, bool strong) {
        wstring disp = regDisplay(h, view, sub);
        if (!seen.insert(lower(disp)).second) return;
        Item it; it.kind = Kind::RegKey; it.hive = h; it.view = view; it.subkey = sub; it.path = disp; it.note = note;
        if (prot) it.blocked = L"Clave esencial del registro";
        else if (const wstring no = revisarRegistro(h, sub, L"", false); !no.empty()) it.blocked = no;
        else if (h == HKEY_LOCAL_MACHINE && !g_admin) it.note += L". Hace falta ser administrador";
        it.strong = strong && !prot;
        c.items.push_back(it);
    };
    auto addVal = [&](HKEY h, REGSAM view, const wstring& sub, const wstring& vn, const wstring& note, bool strong) {
        Item it; it.kind = Kind::RegValue; it.hive = h; it.view = view; it.subkey = sub; it.valueName = vn;
        it.path = regDisplay(h, view, sub) + L"\\" + vn;
        if (!seen.insert(lower(it.path)).second) return;
        it.note = note;
        if (h == HKEY_LOCAL_MACHINE && !g_admin) it.note += L". Hace falta ser administrador";
        it.strong = strong;
        c.items.push_back(it);
    };
    const bool sure = t.hasProg && progGone;

    // 1. Configuración: HKCU/HKLM\Software\<programa> y Software\<fabricante>\<programa>
    struct Root { HKEY h; wstring sub; REGSAM view; };
    std::vector<Root> roots = {{HKEY_CURRENT_USER, L"Software", 0},
                               {HKEY_LOCAL_MACHINE, L"SOFTWARE", KEY_WOW64_64KEY},
                               {HKEY_LOCAL_MACHINE, L"SOFTWARE", KEY_WOW64_32KEY}};
    for (auto& r : roots) {
        if (g_work.stop) return;
        for (auto& n1 : regEnumKeys(r.h, r.sub, r.view)) {
            wstring l1 = lower(n1);
            bool prot = regNameProtected(l1);
            if (termMatch(t, l1)) { addKey(r.h, r.view, r.sub + L"\\" + n1, L"Su configuración, en el registro", prot, sure && termExact(t, n1)); continue; }
            if (prot) continue;
            for (auto& n2 : regEnumKeys(r.h, r.sub + L"\\" + n1, r.view))
                if (termMatch(t, lower(n2)))
                    addKey(r.h, r.view, r.sub + L"\\" + n1 + L"\\" + n2, L"Configuración en el registro (fabricante: " + n1 + L")",
                           regNameProtected(lower(n2)), sure && termExact(t, n2));
        }
    }
    // 2. Entrada de "Programas y características"
    for (auto& u : readUninstall()) {
        bool own = prog && u.hive == prog->hive && u.view == prog->view && lower(u.sub) == lower(prog->sub);
        if (!own && !termMatch(t, lower(u.name)) && !refersTo(t, u.location)) continue;
        wstring note = L"Entrada de \"Programas y características\": " + u.name;
        bool alive = uninstallerExists(u);
        if (alive) note += L". Parece que sigue instalado";
        addKey(u.hive, u.view, u.sub, note, u.sysComp, own && !alive);
    }
    // 3. Arranque automático (Run, RunOnce) y su lista de aprobados del Administrador de tareas
    struct RR { HKEY h; REGSAM view; } rr[] = {{HKEY_CURRENT_USER, 0}, {HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY}, {HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY}};
    std::set<wstring> runNames;
    for (auto& r : rr) {
        for (const wchar_t* sub : {L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\RunOnce"}) {
            enumValues(r.h, r.view, sub, [&](const wstring& vn, const wstring& vd) {
                bool byDir = refersTo(t, vd);
                if (byDir || termMatch(t, lower(vn)) || termMatch(t, lower(vd))) {
                    runNames.insert(lower(vn));
                    addVal(r.h, r.view, sub, vn, L"Arranque automático: " + shorten(vd, 90), sure && byDir);
                }
            });
        }
    }
    for (auto& r : rr) {
        for (const wchar_t* sub : {L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run",
                                   L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run32"}) {
            enumValues(r.h, r.view, sub, [&](const wstring& vn, const wstring&) {
                if (runNames.count(lower(vn)) || termMatch(t, lower(vn)))
                    addVal(r.h, r.view, sub, vn, L"Estado de inicio automático (Administrador de tareas)", sure);
            });
        }
    }
    if (g_work.stop) return;
    // 4. Protocolos y tipos de archivo (Software\Classes): "playnite://", ProgIDs...
    static const std::set<wstring> classProt = {L"*", L"directory", L"folder", L"drive", L"allfilesystemobjects", L"exefile",
        L"lnkfile", L"http", L"https", L"mailto", L"file", L"clsid", L"interface", L"typelib", L"appid", L"applications",
        L"systemfileassociations", L"local settings", L"wow6432node", L"mime", L"protocols", L"unknown", L"desktopbackground"};
    struct CR { HKEY h; REGSAM view; } cr[] = {{HKEY_CURRENT_USER, 0}, {HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY}};
    for (auto& r : cr) {
        wstring base = r.h == HKEY_CURRENT_USER ? L"Software\\Classes" : L"SOFTWARE\\Classes";
        for (auto& n1 : regEnumKeys(r.h, base, r.view)) {
            if (g_work.stop) return;
            wstring l1 = lower(n1);
            if (l1.empty() || l1[0] == L'.' || classProt.count(l1)) continue;
            wstring sub = base + L"\\" + n1;
            if (termMatch(t, l1)) {
                addKey(r.h, r.view, sub, L"Protocolo o tipo de archivo del programa", false, sure && termExact(t, n1));
                continue;
            }
            if (t.dirs.empty()) continue;
            wstring cmd = regDefault(r.h, r.view, sub + L"\\shell\\open\\command");
            if (cmd.empty()) cmd = regDefault(r.h, r.view, sub + L"\\DefaultIcon");
            if (refersTo(t, cmd)) addKey(r.h, r.view, sub, L"Asociación que abre el programa: " + shorten(cmd, 80), false, sure);
        }
        for (auto& e : t.exes) {
            wstring sub = base + L"\\Applications\\" + e;
            if (regKeyExists(r.h, sub, r.view)) addKey(r.h, r.view, sub, L"Registro de \"Abrir con\" del programa", false, sure);
        }
    }
    // 5. App Paths (para que Windows encuentre el .exe)
    for (auto& r : rr) {
        wstring base = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths";
        for (auto& n1 : regEnumKeys(r.h, base, r.view)) {
            wstring sub = base + L"\\" + n1;
            bool byDir = refersTo(t, regDefault(r.h, r.view, sub));
            if (byDir || exeExact(t, n1) || termMatch(t, lower(n1)))
                addKey(r.h, r.view, sub, L"Ruta de la aplicación (App Paths)", false, sure && (byDir || exeExact(t, n1)));
        }
    }
    // 6. Huellas que Windows guarda de cada .exe ejecutado
    if (!t.dirs.empty()) {
        struct VL { HKEY h; REGSAM view; const wchar_t* sub; const wchar_t* note; bool byData; } vl[] = {
            {HKEY_CURRENT_USER, 0, L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\Shell\\MuiCache", L"Caché de nombres de programas (MuiCache)", false},
            {HKEY_CURRENT_USER, 0, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Compatibility Assistant\\Store", L"Asistente de compatibilidad de programas", false},
            {HKEY_CURRENT_USER, 0, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers", L"Modo de compatibilidad configurado", false},
            {HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers", L"Modo de compatibilidad configurado", false},
            {HKEY_CURRENT_USER, 0, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FeatureUsage\\AppSwitched", L"Historial de uso de la barra de tareas", false},
            {HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, L"SYSTEM\\CurrentControlSet\\Services\\SharedAccess\\Parameters\\FirewallPolicy\\FirewallRules", L"Regla del Firewall de Windows", true}};
        for (auto& v : vl) {
            enumValues(v.h, v.view, v.sub, [&](const wstring& vn, const wstring& vd) {
                if (refersTo(t, v.byData ? vd : vn))
                    addVal(v.h, v.view, v.sub, vn, wstring(v.note) + L": " + shorten(v.byData ? vd : vn, 80), sure);
            });
        }
    }
    // 7. Servicios cuyo ejecutable estaba en la carpeta del programa y ya no existe
    if (!t.dirs.empty()) {
        wstring base = L"SYSTEM\\CurrentControlSet\\Services";
        for (auto& n1 : regEnumKeys(HKEY_LOCAL_MACHINE, base, KEY_WOW64_64KEY)) {
            wstring sub = base + L"\\" + n1;
            wstring img = regValueStr(HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, sub, L"ImagePath");
            if (!refersTo(t, img)) continue;
            wstring exe = exeFromCommand(img);
            if (exists(exe)) continue;  // sigue instalado: lo quita su desinstalador
            addKey(HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, sub, L"Servicio huérfano: " + shorten(img, 80) + L" · se aplica al reiniciar", false, false);
        }
    }
}

bool validTerm(const wstring& termIn, wstring& why) {
    wstring term = lower(trim(termIn));
    if (term.size() < 3) { why = L"Escribe al menos 3 letras para no arrastrar archivos que no tienen nada que ver."; return false; }
    static const std::set<wstring> forbidden = {L"windows", L"microsoft", L"system", L"system32", L"program",
        L"users", L"appdata", L"local", L"roaming", L"temp", L"files", L"data", L"desktop", L"documents", L"exe", L"dll",
        L"program files", L"programdata", L"usuarios"};
    if (forbidden.count(term)) { why = L"Ese término es demasiado genérico y afectaría a Windows."; return false; }
    return true;
}

Category searchProgram(const SearchReq& req, SearchOut& out) {
    const Uninst* prog = req.hasProg ? &req.prog : nullptr;
    wstring term = lower(trim(req.term));
    g_work.stop = false;
    g_work.count = 0;
    out = SearchOut();
    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Category c;
    wstring shown = prog ? prog->name : trim(req.term);
    c.name = L"Restos de \"" + shown + L"\"";
    c.id = "programa", c.icono = "ghost", c.level = LV_REVIEW;
    Trace t = buildTrace(req.term, prog);
    out.terms = t.terms;
    G.ponerAlDia();
    G.quitando(t.dirs);

    WVec drv = fixedDrives(), names;
    if (req.runUninstaller && prog) names.push_back(L"Desinstalador oficial de " + prog->name);
    for (auto& d : drv) names.push_back(L"Unidad " + d.substr(0, 2));
    names.push_back(L"Accesos directos y tareas programadas");
    names.push_back(L"Registro de Windows");
    setSteps(names);
    size_t si = 0;

    if (req.runUninstaller && prog) {
        stepBegin(si);
        { std::lock_guard<std::mutex> l(g_work.m); g_work.current = L"Esperando a que termine el desinstalador…"; }
        DWORD pid = 0; wstring err;
        uint64_t since = nowFT() - 20000000ULL;  // margen de 2 s
        if (startUninstaller(prog->uninstall, pid, err)) {
            logLine(L"DESINSTALA " + prog->name + L"  (" + prog->uninstall + L")");
            waitProcessTree(pid, since);
            if (g_work.stop) { stepEnd(si, 0, 0); if (SUCCEEDED(coHr)) CoUninitialize(); out.uninst = 4; return c; }
            Sleep(1500);  // Windows libera los archivos que el desinstalador acaba de soltar
            out.uninst = stillInstalled(*prog) ? 2 : 1;
        } else {
            out.uninst = 3; out.uninstErr = err;
        }
        stepEnd(si, 0, 0);
        ++si;
    }
    const bool progGone = prog && !stillInstalled(*prog);
    const bool sure = t.hasProg && progGone;
    out.preselect = sure;

    const wstring nWin = norm(P.windir);
    const size_t limit = 5000;
    std::set<wstring> seen;
    for (auto& d : drv) {
        if (g_work.stop) break;
        stepBegin(si);
        size_t before = c.items.size();
        walk(d, [&](const wstring& p, const WIN32_FIND_DATAW& fd, int) -> bool {
            bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            wstring ln = lower(fd.cFileName);
            if (isDir) {
                if (ln == L"system volume information" || ln == L"$recycle.bin") return false;
                if (ln == L"windows" && inside(norm(p), nWin)) return false;
            }
            wstring np = norm(p);
            bool inDir = false;
            for (auto& dd : t.dirs) if (np == dd) { inDir = true; break; }
            if (inDir || termMatch(t, ln)) {
                if (!seen.insert(np).second) return false;
                bool strong = sure && (inDir || (termExact(t, fd.cFileName) && appZone(np)));
                wstring note = inDir ? L"Carpeta de instalación del programa" : isDir ? L"Carpeta" : L"Archivo";
                G.resto(p);
                Item* it = addPathItem(c, p, note, Modo::RESTOS, true);
                if (it && it->isDir && it->blocked.empty() && queHayDentro(p) == L"Dentro hay datos guardados") it->note += L". Ojo: dentro hay datos guardados", it->strong = false;
                if (it && it->blocked.empty()) it->strong = strong;
                if (c.items.size() >= limit) { out.truncated = true; g_work.stop = true; }
                return false;
            }
            return true;
        });
        uint64_t sz = 0; for (size_t k = before; k < c.items.size(); ++k) if (c.items[k].blocked.empty()) sz += c.items[k].size;
        stepEnd(si, c.items.size() - before, sz);
        ++si;
    }
    bool userStop = g_work.stop && !out.truncated;
    if (!userStop) {
        g_work.stop = false;
        stepBegin(si);
        size_t before = c.items.size();
        { std::lock_guard<std::mutex> l(g_work.m); g_work.current = L"Accesos directos…"; }
        searchShortcuts(c, t, seen);
        { std::lock_guard<std::mutex> l(g_work.m); g_work.current = L"Tareas programadas…"; }
        searchTasks(c, t, seen);
        stepEnd(si, c.items.size() - before, 0);
        ++si;
        stepBegin(si);
        before = c.items.size();
        searchRegistry(c, t, prog, progGone, seen);
        stepEnd(si, c.items.size() - before, 0);
    }
    for (auto& it : c.items) {
        // un .lnk encontrado por nombre: si apunta al programa, también es suyo
        if (sure && !it.strong && it.blocked.empty() && it.kind == Kind::Path && !it.isDir && lower(extOf(it.path)) == L".lnk" &&
            refersTo(t, lnkTarget(it.path)))
            { it.strong = true; it.note = L"Acceso directo al programa"; }
        if (!sure || !it.blocked.empty()) it.strong = false;  // con el programa aún instalado no se marca nada
        if (it.strong) { it.note += L". Es suyo seguro"; if (sure) it.selected = true; }
    }
    wstring termsTxt;
    for (auto& w : t.terms) termsTxt += (termsTxt.empty() ? L"\"" : L", \"") + w + L"\"";
    c.desc = L"Rastros encontrados por nombre (" + termsTxt + L")" +
             (t.dirs.empty() ? wstring() : L", por su carpeta de instalación y por sus ejecutables") +
             L", en disco, accesos directos, tareas programadas y registro. " +
             (sure ? L"Lo marcado es suyo con seguridad; revisa el resto antes de borrar."
                   : L"Comprueba que cada elemento pertenece de verdad a ese programa.");
    sortCat(c);
    if (userStop) g_work.stop = true;
    if (SUCCEEDED(coHr)) CoUninitialize();
    return c;
}
// ---------------------------------------------------------------- restos sin dueño
void scanLeftovers(Category& c) {
    auto ins = readUninstall();
    WVec tokens, locs;
    for (auto& u : ins) {
        for (auto& s : {u.name, u.publisher}) {
            wstring a = alnum(s);
            if (a.size() >= 3) tokens.push_back(a);
            for (auto& w : words(s)) if (w.size() >= 4) tokens.push_back(w);
        }
        if (!u.location.empty()) { locs.push_back(norm(u.location)); wstring a = alnum(nameOf(u.location)); if (a.size() >= 3) tokens.push_back(a); }
    }
    for (auto& sm : {P.smUser, P.smAll})
        walk(sm, [&](const wstring& p, const WIN32_FIND_DATAW&, int) {
            wstring n = nameOf(p);
            size_t k = n.find_last_of(L'.');
            if (k != wstring::npos) n = n.substr(0, k);
            wstring a = alnum(n); if (a.size() >= 3) tokens.push_back(a);
            for (auto& w : words(n)) if (w.size() >= 4) tokens.push_back(w);
            return true;
        });
    static const std::set<wstring> wl = {
        L"microsoft", L"windows", L"packages", L"temp", L"programs", L"comms", L"connecteddevicesplatform",
        L"d3dscache", L"crashdumps", L"history", L"inetcache", L"publishers", L"virtualstore",
        L"placeholdertilelogofolder", L"peerdistrepub", L"microsoftedge", L"google", L"mozilla", L"adobe",
        L"apple", L"applecomputer", L"intel", L"nvidia", L"nvidiacorporation", L"amd", L"ati", L"realtek",
        L"packagecache", L"ssh", L"usoshared", L"usoprivate", L"softwaredistribution", L"windowsholographicdevices",
        L"sun", L"oracle", L"java", L"identities", L"squirreltemp", L"npm", L"npmcache", L"pip", L"nuget", L"yarn",
        L"nodegyp", L"pnpm", L"python", L"code", L"jetbrains", L"github", L"githubdesktop", L"git", L"docker",
        L"dockerdesktop", L"steam", L"epicgameslauncher", L"unity", L"nodejs", L"dotnet", L"referenceassemblies",
        L"msbuild", L"commonfiles", L"internetexplorer", L"windowsdefender", L"windowsmail", L"windowsmediaplayer",
        L"windowsnt", L"windowsphotoviewer", L"windowssidebar", L"windowsapps", L"modifiablewindowsapps",
        L"uninstallinformation", L"windowspowershell", L"dell", L"hp", L"hewlettpackard", L"lenovo", L"asus",
        L"acer", L"msi", L"samsung", L"logitech", L"razer", L"corsair", L"steelseries", L"synaptics", L"elan",
        L"waves", L"dolby", L"dts", L"conexant", L"qualcomm", L"mediatek", L"broadcom", L"claude", L"anthropic",
        L"claudecode", L"desktop", L"documents", L"startmenu", L"templates", L"applicationdata",
        L"regid199106commicrosoft", L"onedrive", L"fontcache", L"cache", L"caches", L"logs", L"log", L"crashpad",
        L"electron", L"default", L"allusers", L"public", L"installer", L"downloads", L"winget", L"chocolatey",
        L"scoop", L"tools", L"bin", L"lib", L"vulkan", L"vulkanrt", L"openal", L"directx", L"iisexpress",
        L"microsoftsqlserver", L"windowskits", L"msys64", L"mingw64", L"cygwin", L"gtk", L"ffmpeg",
        L"vmware", L"virtualbox", L"wsl", L"ubuntu", L"pkgs", L"uv", L"cargo", L"rustup", L"go", L"deno",
        L"blender", L"blenderfoundation", L"obsstudio", L"elevenlabs", L"remotion", L"playwright", L"msplaywright"};
    auto matches = [&](const wstring& f) {
        if (f.size() < 3) return true;
        for (auto& t : tokens) {
            if (t.size() < 3) continue;
            if (t.find(f) != wstring::npos) return true;
            if (t.size() >= 4 && f.find(t) != wstring::npos) return true;
        }
        return false;
    };
    struct Root { wstring path; bool binRoot; };
    if (!P.unidades.empty()) ins.clear();  // en una prueba, los programas del ordenador de verdad no cuentan
    std::vector<Root> roots = {{P.local, false}, {P.roaming, false}, {P.localLow, false}, {P.programData, false},
                               {P.pf, true}, {P.pf86, true}, {join(P.local, L"Programs"), true}};
    for (auto& r : roots) {
        WVec kids; listDir(r.path, kids, true);
        for (auto& k : kids) {
            if (g_work.stop) return;
            wstring nm = nameOf(k);
            wstring a = alnum(nm);
            if (nm.empty() || nm[0] == L'.' || nm[0] == L'{') continue;
            if (wl.count(a) || matches(a)) continue;
            wstring nk = norm(k);
            bool used = false;
            for (auto& l : locs) if (inside(l, nk) || inside(nk, l)) { used = true; break; }
            if (used) continue;
            if (!G.revisar(k, Modo::RESTOS).empty()) continue;
            SizeInfo si; medir(k, si, Modo::RESTOS);
            if (si.newest && daysSince(si.newest) < g_set.leftoverDays) continue;
            if (!si.files) continue;
            Item it; it.path = k; it.isDir = true; it.size = si.bytes; it.modo = Modo::RESTOS; it.fecha = si.newest;
            it.keptFiles = si.keptFiles, it.keptBytes = si.keptBytes;
            it.note = L"Solo quedan registros y cachés de un programa que ya no está. Sin cambios desde el " + fmtDate(si.newest);
            c.items.push_back(it);
        }
    }
    for (auto& u : ins) {
        if (u.sysComp || uninstallerExists(u)) continue;
        if (!u.location.empty() && exists(u.location)) continue;
        Item it; it.kind = Kind::RegKey; it.hive = u.hive; it.view = u.view; it.subkey = u.sub;
        it.path = regDisplay(u.hive, u.view, u.sub);
        it.note = u.name + L" sale en la lista de programas, pero ya no está en el disco";
        if (u.hive == HKEY_LOCAL_MACHINE && !g_admin) it.note += L". Hace falta ser administrador";
        c.items.push_back(it);
    }
}
// ---------------------------------------------------------------- accesos rotos
void scanBrokenShortcuts(Category& c) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::set<wstring> vistos;
    for (const wstring& raiz : {P.desktop, join(P.publicDir, L"Desktop"), P.smUser, P.smAll}) {
        if (!isDirPath(raiz)) continue;
        walk(raiz, [&](const wstring& p, const WIN32_FIND_DATAW& fd, int hondo) -> bool {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return raiz != P.desktop || hondo < 2;
            if (extOf(p) != L".lnk" || !vistos.insert(norm(p)).second) return true;
            const wstring t = expandEnv(lnkTarget(p));
            // Solo si se sabe seguro: una ruta de un disco conectado, y ni su archivo ni su carpeta estan
            if (t.size() < 4 || t[1] != L':' || t[2] != L'\\' || GetDriveTypeW(t.substr(0, 3).c_str()) != DRIVE_FIXED || exists(t)) return true;
            addPathItem(c, p, L"Lo que abría ya no está: " + shorten(t, 80), Modo::RESTOS);
            return true;
        });
    }
    if (SUCCEEDED(com)) CoUninitialize();
}

// ---------------------------------------------------------------- los instalados
// Windows apunta cuando se abre cada programa desde el Explorador (UserAssist, con las letras giradas 13 puestos)
static std::map<wstring, std::pair<uint64_t, int>> usos() {
    std::map<wstring, std::pair<uint64_t, int>> m;
    const wstring base = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\UserAssist";
    for (const wstring& g : regEnumKeys(HKEY_CURRENT_USER, base, 0)) {
        HKEY h;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, (base + L"\\" + g + L"\\Count").c_str(), 0, KEY_READ, &h) != ERROR_SUCCESS) continue;
        std::vector<wchar_t> n(32768);
        BYTE d[1024];
        for (DWORD i = 0;; ++i) {
            DWORD nl = (DWORD)n.size(), dl = sizeof(d), tipo = 0;
            const LONG e = RegEnumValueW(h, i, n.data(), &nl, nullptr, &tipo, d, &dl);
            if (e == ERROR_NO_MORE_ITEMS) break;
            if (e != ERROR_SUCCESS || dl < 68) continue;
            wstring r(n.data(), nl);
            for (wchar_t& c : r) if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) { const wchar_t b = c >= L'a' ? L'a' : L'A'; c = b + (c - b + 13) % 26; }
            for (const auto& q : {std::make_pair(L"{6D809377-6AF0-444B-8957-A3773F02200E}", P.pf), std::make_pair(L"{7C5A40EF-A0FB-4BFC-874A-C0F2E0B9FA8E}", P.pf86),
                                  std::make_pair(L"{F38BF404-1D43-42F2-9305-67DE0B28FC23}", P.windir)})
                if (startsWith(r, q.first)) r = q.second + r.substr(wcslen(q.first));
            const uint64_t cuando = *(const uint64_t*)(d + 60);
            auto& u = m[norm(r)];
            u.first = std::max(u.first, cuando);
            u.second += *(const int*)(d + 4);
        }
        RegCloseKey(h);
    }
    return m;
}
std::vector<Programa> programas() {
    const auto u = usos();
    std::vector<Programa> v;
    std::set<wstring> vistos;
    for (const Uninst& q : readUninstall()) {
        if (q.sysComp || q.uninstall.empty() || !uninstallerExists(q)) continue;
        if (!vistos.insert(lower(q.name) + L"|" + lower(q.version)).second) continue;
        const wstring nl = lower(q.name);
        if (contains(nl, L"update for") || contains(nl, L"redistributable") || contains(nl, L"windows software development kit") || (contains(nl, L"runtime") && startsWith(nl, L"microsoft"))) continue;  // piezas que usan otros
        Programa p;
        p.u = q;
        p.bytes = q.bytes;
        wstring loc = q.location;
        if (loc.empty() && !q.icon.empty()) { const wstring ic = exeFromCommand(q.icon); if (ic.find(L'\\') != wstring::npos && !inside(norm(ic), norm(P.windir))) loc = parentOf(ic); }
        if (!loc.empty() && !esencialPara(loc)) {
            const uint32_t c = I.buscarCarpeta(loc);
            if (c && I.dirs[c].bytes) p.bytes = I.dirs[c].bytes, p.medido = true;
            const wstring n = norm(loc);
            for (const auto& w : u) if (inside(w.first, n) && w.second.first > p.usado) p.usado = w.second.first, p.veces = std::max(p.veces, w.second.second);
        }
        v.push_back(p);
    }
    std::sort(v.begin(), v.end(), [](const Programa& a, const Programa& b) { return a.bytes != b.bytes ? a.bytes > b.bytes : lower(a.u.name) < lower(b.u.name); });
    return v;
}
}  // namespace opt
