// Guarda.cpp - Las reglas que impiden borrar algo importante.
#include "Guarda.hpp"

#include "Programas.hpp"
#include "Registro.hpp"

#include <tlhelp32.h>

#include <algorithm>
#include <cctype>
#include <cstring>

namespace opt {
Guarda G;

namespace {
void apuntar(WVec& v, const wstring& p) {
    if (p.empty()) return;
    const wstring n = norm(p);
    if (std::find(v.begin(), v.end(), n) == v.end()) v.push_back(n);
}
wstring primera(const wstring& n, const wstring& raiz) {  // el primer nombre de n por debajo de raiz
    const wstring r = n.substr(raiz.size() + (raiz.back() == L'\\' ? 0 : 1));
    return r.substr(0, r.find(L'\\'));
}
// Bibliotecas de juegos y carpetas donde cada archivo cuenta, aunque se repita
const std::set<wstring>& bibliotecas() {
    static const std::set<wstring> s = {L"steamapps", L"epic games", L"xboxgames", L"riot games", L"gog galaxy", L"gog games", L"battle.net", L"ubisoft game launcher",
        L"ea games", L"origin games", L"windowsapps", L"modifiablewindowsapps", L"wpsystem", L"program files", L"program files (x86)", L"wudownloadcache",
        L"_redist", L"_commonredist", L"commonredist", L"redist"};
    return s;
}
// Windows.old guarda tambien las carpetas de las personas: si ahi queda algo, no es basura
bool conDocumentos(const wstring& viejo) {
    WVec quien;
    listDir(join(viejo, L"Users"), quien, true);
    for (const wstring& q : quien) {
        const wstring n = lower(nameOf(q));
        if (n == L"default" || n == L"public" || n == L"all users" || n == L"default user") continue;
        for (const wchar_t* c : {L"Documents", L"Desktop", L"Downloads", L"Pictures", L"Music", L"Videos", L"OneDrive"}) {
            WVec v;
            listDir(join(q, c), v);
            for (const wstring& k : v) if (lower(nameOf(k)) != L"desktop.ini") return true;
        }
    }
    return false;
}
// Recorre sin parar hasta que `f` encuentra lo que busca
bool alguno(const wstring& dir, const std::function<bool(const wstring&, const WIN32_FIND_DATAW&)>& f, int hondo = 0) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW(lp(join(dir, L"*")).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool si = false;
    WVec dentro;
    do {
        if (isDots(fd.cFileName)) continue;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) si = f(fd.cFileName, fd);
        else if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) dentro.push_back(join(dir, fd.cFileName));
    } while (!si && FindNextFileW(h, &fd));
    FindClose(h);
    for (std::size_t i = 0; i < dentro.size() && !si && hondo < 40; ++i) si = alguno(dentro[i], f, hondo + 1);
    return si;
}
// Rutas escritas en la configuracion de lo que arranca otras cosas (asistentes, editores): solo se guardan las rutas
void rutasDe(const wstring& archivo, std::set<wstring>& r) {
    uint64_t tam = 0, mt = 0;
    DWORD a = 0;
    if (!fileInfo(archivo, tam, mt, a) || !tam || tam > (24u << 20)) return;
    HANDLE h = CreateFileW(lp(archivo).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string b((std::size_t)tam, '\0');
    DWORD leido = 0;
    ReadFile(h, &b[0], (DWORD)tam, &leido, nullptr);
    CloseHandle(h);
    b.resize(leido);
    if (b.find("\"mcpServers\"") != std::string::npos) {  // en estos archivos hay mucho mas: solo cuentan los servidores
        std::string solo;
        for (std::size_t p = b.find("\"mcpServers\""); p != std::string::npos; p = b.find("\"mcpServers\"", p + 1)) {
            std::size_t k = b.find('{', p);
            for (int hondo = 0; k < b.size(); ++k) { solo += b[k]; if (b[k] == '{') ++hondo; else if (b[k] == '}' && --hondo <= 0) break; }
        }
        b.swap(solo);
    } else if (lower(nameOf(archivo)) == L".claude.json") return;
    for (std::size_t i = 1; i + 2 < b.size(); ++i) {
        if (b[i] != ':' || (b[i + 1] != '\\' && b[i + 1] != '/') || !std::isalpha((unsigned char)b[i - 1])) continue;
        std::string q(1, b[i - 1]);
        std::size_t k = i;
        for (; k < b.size() && q.size() < 400 && (unsigned char)b[k] >= 32 && !std::strchr("\"'<>|*?;,", b[k]); ++k) {
            if ((b[k] == '\\' || b[k] == '/') && q.back() == '\\') continue;  // en JSON van dobles
            q += b[k] == '/' ? '\\' : b[k];
        }
        if (q.size() > 6) r.insert(norm(fromUtf8(q)));
        i = k;
    }
}
}  // namespace

bool conGit(const wstring& dir, int hondo) {
    if (exists(join(dir, L".git"))) return true;
    if (hondo >= 3) return false;
    WVec v;
    listDir(dir, v, true);
    for (std::size_t i = 0; i < v.size() && i < 200; ++i) if (conGit(v[i], hondo + 1)) return true;
    return false;
}
// Que ningun programa instalado se llame igual no prueba nada: los juegos y programas portatiles dejan ahi sus partidas y sus
// ajustes. Un resto solo se ofrece si no puede tener nada de valor, sea de quien sea.
wstring noEsDesecho(const wstring& dir) {
    static const std::set<wstring> copias = {L"cache", L"caches", L"code cache", L"gpucache", L"shadercache", L"grshadercache", L"graphitedawncache", L"dawngraphitecache", L"dawnwebgpucache", L"dawncache", L"cacheddata",
        L"temp", L"tmp", L"webcache", L"webcache2", L"component_crx_cache"};
    static const std::set<wstring> apuntes = {L"crashpad", L"crashdumps", L"crashreports", L"crashes", L"logs", L"log"};
    static const std::set<wstring> tipos = {L".log", L".tmp", L".temp", L".dmp", L".mdmp", L".etl", L".pma", L".lock", L".crash", L".stackdump", L".wer"};
    struct Paso { wstring ruta; int clase; };  // 0 suelto, 1 en una cache, 2 entre registros
    std::vector<Paso> pila = {{dir, 0}};
    WIN32_FIND_DATAW fd;
    while (!pila.empty()) {
        const Paso d = pila.back();
        pila.pop_back();
        HANDLE h = FindFirstFileExW(lp(join(d.ruta, L"*")).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (h == INVALID_HANDLE_VALUE) return L"No se puede ver qué hay dentro";
        wstring que;
        do {
            if (isDots(fd.cFileName)) continue;
            const wstring n = lower(fd.cFileName), x = extOf(n);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) que = L"Dentro hay un enlace a otra carpeta";
            else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) pila.push_back({join(d.ruta, fd.cFileName), d.clase ? d.clase : copias.count(n) ? 1 : apuntes.count(n) ? 2 : 0});
            else if (!tipos.count(x) && n != L"desktop.ini" && n != L"thumbs.db" && !(d.clase && x.empty()) && !(d.clase == 2 && (x == L".txt" || x == L".old" || x == L".gz" || n == L"settings.dat")))
                que = L"Puede guardar partidas, ajustes o datos de un programa portátil";
        } while (que.empty() && FindNextFileW(h, &fd));
        FindClose(h);
        if (!que.empty()) return que;
    }
    return L"";
}
wstring queHayDentro(const wstring& dir, bool soloProgramas) {
    static const std::set<wstring> datos = {L".db", L".db3", L".sqlite", L".sqlite3", L".mdb", L".accdb", L".ldb", L".sdf", L".realm", L".fdb", L".sav", L".save", L".savegame", L".sl2", L".rpgsave", L".es3",
        L".doc", L".docx", L".xls", L".xlsx", L".ppt", L".pptx", L".odt", L".ods", L".odp", L".pdf", L".rtf", L".csv", L".psd", L".ai", L".kra", L".xcf", L".blend", L".aep", L".prproj", L".als", L".flp",
        L".dwg", L".fig", L".afdesign", L".afphoto", L".indd", L".rbxl", L".rbxlx", L".bak", L".backup", L".ovpn", L".rdp", L".key", L".dat_old", L".nbt", L".mca"};
    static const std::set<wstring> programas_ = {L".exe", L".dll", L".sys", L".msi", L".com", L".ocx", L".jar"};
    wstring que;
    alguno(dir, [&](const wstring& n, const WIN32_FIND_DATAW& fd) {
        const wstring x = extOf(n);
        if (programas_.count(x)) que = L"Dentro hay un programa";
        else if (soloProgramas) return false;
        else if (datos.count(x)) que = L"Dentro hay datos guardados";
        else if (daysSince(ftToU(fd.ftLastWriteTime)) < 30) que = L"Se ha usado este mes";
        return !que.empty();
    });
    return que;
}

bool vendorProtected(const wstring& firstLower) {
    static const std::set<wstring> s = {
        L"common files", L"internet explorer", L"reference assemblies", L"dotnet", L"msbuild",
        L"modifiablewindowsapps", L"uninstall information", L"windowsapps", L"packages", L"package cache",
        L"regid.1991-06.com.microsoft", L"ssh", L"usoshared", L"usoprivate", L"desktop", L"documents",
        L"start menu", L"templates", L"application data", L"softwaredistribution", L"drivers", L"default",
        L"all users", L"comms", L"intel", L"amd", L"nvidia", L"nvidia corporation", L"realtek", L"dell",
        L"hp", L"hewlett-packard", L"lenovo", L"asus", L"acer", L"synaptics", L"elan", L"waves",
        L"dolby", L"qualcomm", L"mediatek", L"broadcom", L"conexant", L"vmware", L"oracle", L"msi", L"gigabyte", L"samsung", L"logitech", L"logishrd",
        L"malwarebytes", L"avast software", L"avg", L"eset", L"kaspersky lab", L"bitdefender", L"norton", L"mcafee", L"sophos", L"connecteddevicesplatform", L"virtualstore"};
    if (startsWith(firstLower, L"windows") || startsWith(firstLower, L"microsoft")) return true;
    return s.count(firstLower) > 0;
}

void Guarda::init() {
    std::lock_guard<std::mutex> l(mx);
    esenciales.clear(), zonasDuras.clear(), permitidas.clear(), arboles.clear(), quitar.clear(), sueltos.clear(), sonPrograma.clear();
    for (const wstring& p : {P.windir, P.profile, P.appdata, P.local, P.roaming, P.localLow, P.programData, P.pf, P.pf86, P.temp, P.desktop, P.documents, P.downloads,
                             P.pictures, P.music, P.videos, P.onedrive, P.users, P.publicDir, P.smUser, P.smAll, P.exeDir, P.datos})
        apuntar(esenciales, p);
    for (const wchar_t* n : {L"Favorites", L"Contacts", L"Links", L"Saved Games", L"Searches", L"3D Objects", L"OneDrive", L"Desktop", L"Documents", L"Downloads", L"Pictures",
                             L"Music", L"Videos"})
        apuntar(esenciales, join(P.profile, n));
    if (!P.onedrive.empty())
        for (const wchar_t* n : {L"Desktop", L"Escritorio", L"Documents", L"Documentos", L"Pictures", L"Imágenes"}) apuntar(esenciales, join(P.onedrive, n));
    apuntar(esenciales, join(P.local, L"Programs"));
    for (const wstring& sm : {P.smUser, P.smAll})
        for (const wchar_t* n : {L"Startup", L"Administrative Tools", L"Accessibility", L"Accessories", L"System Tools", L"Windows PowerShell", L"Windows Tools", L"Maintenance"})
            apuntar(esenciales, join(sm, n));

    apuntar(zonasDuras, P.windir);
    for (const wstring& u : fixedDrives())
        for (const wchar_t* n : {L"Recovery", L"Boot", L"EFI", L"$WinREAgent", L"Config.Msi", L"Documents and Settings", L"System Volume Information", L"$Recycle.Bin", L"MSOCache", L"WpSystem"})
            apuntar(zonasDuras, join(u, n));
    for (const wstring& p : {P.exeDir, P.datos}) apuntar(zonasDuras, p);
    for (const wstring& b : {P.local, P.roaming, P.localLow, P.programData}) apuntar(zonasDuras, join(b, L"Microsoft"));
    apuntar(zonasDuras, join(P.local, L"Packages"));
    apuntar(zonasDuras, join(P.programData, L"Package Cache"));
    apuntar(zonasDuras, join(P.pf, L"WindowsApps"));
    // Claves, sesiones y memoria de las herramientas: viven en carpetas con punto
    for (const wchar_t* n : {L".ssh", L".gnupg", L".aws", L".azure", L".kube", L".docker", L".config", L".claude", L".codex", L".gemini", L".cursor", L".vscode", L".vscode-insiders", L".android",
                             L".git-credentials", L".gitconfig", L".npmrc", L".wslconfig", L"AppData\\Roaming\\gcloud", L"AppData\\Roaming\\GitHub CLI", L"AppData\\Roaming\\Bitwarden", L"AppData\\Local\\1Password"})
        apuntar(zonasDuras, join(P.profile, n));

    // Dentro de estas (nunca ellas mismas) se puede limpiar aunque esten en una zona protegida
    for (const wstring& p : {join(P.windir, L"Temp"), join(P.windir, L"SoftwareDistribution\\Download"), join(P.windir, L"Minidump"), join(P.windir, L"LiveKernelReports"),
                             join(P.windir, L"Logs\\CBS"), join(P.windir, L"Logs\\DISM"),
                             join(P.windir, L"ServiceProfiles\\NetworkService\\AppData\\Local\\Microsoft\\Windows\\DeliveryOptimization\\Cache"),
                             join(P.programData, L"Microsoft\\Windows\\WER\\ReportArchive"), join(P.programData, L"Microsoft\\Windows\\WER\\ReportQueue"),
                             join(P.local, L"Microsoft\\Windows\\WER"), join(P.local, L"Microsoft\\Windows\\INetCache"), join(P.local, L"CrashDumps"), P.temp}) {
        if (p.empty()) continue;
        apuntar(permitidas, p);
        apuntar(esenciales, p);
    }
    apuntar(esenciales, join(P.local, L"Microsoft\\Windows\\Explorer"));
    if (!P.windir.empty()) sueltos.insert(norm(join(P.windir, L"MEMORY.DMP")));
    for (const wchar_t* n : {L"Windows.old", L"$Windows.~BT", L"$Windows.~WS", L"$GetCurrent", L"$SysReset"}) sueltos.insert(norm(join(P.sysdrive, n)));
}

// Los programas instalados y lo que esta en marcha ahora mismo: programas, servicios y controladores
void Guarda::ponerAlDia() {
    std::map<wstring, wstring> a, p;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W e;
        ZeroMemory(&e, sizeof(e));
        e.dwSize = sizeof(e);
        std::vector<wchar_t> b(32768);
        if (Process32FirstW(s, &e)) do {
                HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
                if (!h) continue;
                DWORD n = (DWORD)b.size();
                if (QueryFullProcessImageNameW(h, 0, b.data(), &n) && n) a[norm(wstring(b.data(), n))] = e.szExeFile;
                CloseHandle(h);
            } while (Process32NextW(s, &e));
        CloseHandle(s);
    }
    for (const auto& q : serviciosConRuta()) a[norm(q.second)] = L"el servicio " + q.first;
    for (const Uninst& u : readUninstall()) {
        const wstring d = stripSlash(trim(u.location));
        if (d.size() > 3 && isDirPath(d)) p[norm(d)] = u.name;
    }
    // Muchos no dicen donde estan: se saca de su icono y su desinstalador, del menu Inicio, de App Paths y del PATH
    auto tambien = [&](wstring exe, const wstring& quien) {
        exe = expandEnv(trim(exe));
        const wstring d = raizDePrograma(isDirPath(exe) ? exe : exe.find(L'\\') == wstring::npos ? L"" : parentOf(exe));
        if (!d.empty()) p.insert({d, quien});
    };
    const bool deMentira = !P.unidades.empty();
    if (!deMentira) {
        for (const Uninst& u : readUninstall()) if (uninstallerExists(u)) tambien(exeFromCommand(u.icon), u.name), tambien(exeFromCommand(u.uninstall), u.name);
        for (const HKEY raiz : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE})
            for (const REGSAM vista : {(REGSAM)KEY_WOW64_64KEY, (REGSAM)KEY_WOW64_32KEY}) {
                const wstring ap = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths";
                for (const wstring& k : regEnumKeys(raiz, ap, vista)) {
                    HKEY h;
                    if (RegOpenKeyExW(raiz, (ap + L"\\" + k).c_str(), 0, KEY_READ | vista, &h) != ERROR_SUCCESS) continue;
                    tambien(exeFromCommand(regStr(h, nullptr)), k);
                    RegCloseKey(h);
                }
            }
        std::vector<wchar_t> b(32768);
        const DWORD n = GetEnvironmentVariableW(L"PATH", b.data(), (DWORD)b.size());
        const wstring path = n < b.size() ? wstring(b.data(), n) : L"";
        for (std::size_t i = 0; i < path.size();) {
            const std::size_t j = std::min(path.find(L';', i), path.size());
            const wstring d = stripSlash(trim(path.substr(i, j - i)));
            if (d.size() > 3 && isDirPath(d)) tambien(d, nameOf(d));
            i = j + 1;
        }
    }
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    for (const wstring& raiz : {P.smUser, P.smAll, P.desktop, join(P.publicDir, L"Desktop")})
        if (isDirPath(raiz))
            walk(raiz, [&](const wstring& f, const WIN32_FIND_DATAW& fd, int hondo) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return raiz != P.desktop || hondo < 1;
                if (extOf(f) == L".lnk") { const wstring t = expandEnv(lnkTarget(f)); if (extOf(t) == L".exe" && exists(t)) tambien(t, nameOf(f).substr(0, nameOf(f).size() - 4)); }
                return true;
            });
    if (SUCCEEDED(com)) CoUninitialize();
    // Un proyecto que arranca otro programa (un servidor de un asistente, una tarea al encender) esta en uso aunque no se edite
    std::set<wstring> q;
    for (const wchar_t* c : {L".claude.json", L".claude\\settings.json", L".codex\\config.toml", L".gemini\\settings.json", L".cursor\\mcp.json"}) rutasDe(join(P.profile, c), q);
    for (const wchar_t* c : {L"Claude\\claude_desktop_config.json", L"Code\\User\\mcp.json", L"Code\\User\\settings.json", L"Cursor\\User\\settings.json", L"Windsurf\\User\\settings.json"}) rutasDe(join(P.roaming, c), q);
    std::lock_guard<std::mutex> l(mx);
    abiertos.swap(a);
    puestos.swap(p);
    lanzadas.swap(q);
    for (const auto& q : siempreAbiertos) abiertos.insert(q);
    for (const auto& q : siemprePuestos) puestos.insert(q);
    sonPrograma.clear();
}
void Guarda::vivo(const wstring& exe, const wstring& nombre) { std::lock_guard<std::mutex> l(mx); abiertos[norm(exe)] = siempreAbiertos[norm(exe)] = nombre; }
void Guarda::instalado(const wstring& dir, const wstring& nombre) { std::lock_guard<std::mutex> l(mx); puestos[norm(dir)] = siemprePuestos[norm(dir)] = nombre; sonPrograma.clear(); }
void Guarda::quitando(const WVec& dirs) {
    std::lock_guard<std::mutex> l(mx);
    quitar.clear(), suyos.clear();
    for (const wstring& d : dirs) apuntar(quitar, d);
}
void Guarda::resto(const wstring& ruta) { std::lock_guard<std::mutex> l(mx); apuntar(suyos, ruta); }
// La carpeta entera de un programa a partir de una de dentro: C:\Program Files\GitHub CLI\bin -> …\GitHub CLI
wstring Guarda::raizDePrograma(const wstring& dir) const {
    const wstring n = norm(dir);
    if (n.size() <= 3 || (!P.windir.empty() && inside(n, norm(P.windir)))) return L"";
    for (const wstring& r : {join(P.local, L"Programs"), P.local, P.roaming, P.localLow, P.programData, P.pf, P.pf86}) {
        const wstring b = norm(r);
        if (b.size() < 3 || !insideStrict(n, b)) continue;
        const wstring una = b + L"\\" + primera(n, b);
        if (std::find(esenciales.begin(), esenciales.end(), una) != esenciales.end()) continue;
        const wstring q = nameOf(una);
        return q == L"microsoft" || q == L"packages" || q == L"common files" || q == L"package cache" ? L"" : una;
    }
    for (const wstring& e : esenciales) if (n == e || insideStrict(e, n)) return L"";
    return n;
}

void Guarda::tuyas(const WVec& dirs) {
    std::lock_guard<std::mutex> l(mx);
    propias.clear();
    for (const wstring& d : dirs) apuntar(propias, d);
}

void Guarda::cache(const wstring& dir) {
    if (dir.empty()) return;
    std::lock_guard<std::mutex> l(mx);
    for (const wstring& n : {norm(dir), norm(rutaReal(dir))}) {
        // Un enlace no convierte en cache una carpeta de verdad importante
        bool mala = n.size() <= 3;
        for (const wstring& e : esenciales) mala = mala || inside(e, n);
        for (const wstring& u : fixedDrives()) mala = mala || n == norm(u);
        mala = mala || (inside(n, norm(P.windir)) && !P.windir.empty());
        if (mala) continue;
        if (std::find(arboles.begin(), arboles.end(), n) == arboles.end()) arboles.push_back(n);
    }
}
bool Guarda::enCache(const wstring& n) {
    for (const wstring& r : arboles) if (inside(n, r)) return true;
    for (const wstring& r : permitidas) if (insideStrict(n, r)) return true;
    return sueltos.count(n) > 0;
}

// Una carpeta con ejecutable y bibliotecas, o de una tienda de juegos: ahi un archivo repetido o enorme es necesario
bool Guarda::dePrograma(const wstring& carpeta) {
    wstring n = norm(carpeta);
    WVec subo;
    bool si = false;
    while (n.size() > 3 && !si) {
        const auto ya = sonPrograma.find(n);
        if (ya != sonPrograma.end()) { si = ya->second; break; }
        bool tope = false;
        for (const wstring& e : esenciales) tope = tope || n == e;
        for (const wstring& u : fixedDrives()) tope = tope || n == norm(u);
        if (tope) break;
        subo.push_back(n);
        si = bibliotecas().count(nameOf(n)) > 0 || puestos.count(n) > 0;
        if (!si && (hasGlob(n, L"unins*.exe") || hasGlob(n, L"uninstall*.exe") || hasGlob(n, L"*.pak") || hasGlob(n, L"*.ucas") || hasGlob(n, L"*.pck") ||
                    (hasGlob(n, L"*.exe") && (hasGlob(n, L"*.dll") || hasGlob(n, L"*_Data") || isDirPath(join(n, L"Engine")) || exists(join(n, L"data.win")))))) si = true;
        n = parentOf(n);
    }
    for (const wstring& q : subo) sonPrograma[q] = si;
    return si;
}

wstring Guarda::mirar(const wstring& n, const wstring& ruta, Modo m, DWORD atributos) {
    // 1. Que sea una ruta normal de un disco de este ordenador
    if (n.size() < 3 || n[1] != L':' || n[2] != L'\\') return L"No es una carpeta de un disco de este ordenador";
    if (n.find(L':', 2) != wstring::npos || n.find_first_of(L"*?\"<>|") != wstring::npos || contains(n, L"\\..\\") || endsWith(n, L"\\..") || contains(n, L"\\.\\") || contains(n, L"\\\\"))
        return L"La ruta no está bien escrita";
    if (n.size() <= 3) return L"Es la raíz de una unidad";
    for (const wstring& u : fixedDrives()) if (n == norm(u)) return L"Es la raíz de una unidad";
    if (contains(n, L"\\system volume information") || contains(n, L"\\$recycle.bin")) return L"Zona reservada del sistema";
    // 2. Lo esencial, y lo que lo contiene
    for (const wstring& e : esenciales) if (n == e) return L"Carpeta esencial del sistema o tuya";
    for (const wstring& e : esenciales) if (insideStrict(e, n)) return L"Contiene carpetas esenciales";
    for (const wstring& e : zonasDuras) if (insideStrict(e, n) && !sueltos.count(n)) return L"Contiene carpetas esenciales";
    for (const wstring& e : propias) if (inside(n, e) || inside(e, n)) return L"Lo has protegido tú";
    const wstring nombre = nameOf(n);
    static const std::set<wstring> malos = {L"pagefile.sys", L"hiberfil.sys", L"swapfile.sys", L"bootmgr", L"bootnxt", L"bootsect.bak", L"ntldr", L"boot.ini", L"dumpstack.log", L"dumpstack.log.tmp", L"bcd"};
    if (malos.count(nombre) || startsWith(nombre, L"ntuser.") || startsWith(nombre, L"usrclass.dat")) return L"Archivo esencial de Windows";
    // 3. Lo que esta en marcha, o tiene dentro algo en marcha
    for (const auto& a : abiertos) if (inside(a.first, n)) return L"Lo está usando " + a.second;
    // 4. Lo que no se borra nunca
    const DWORD at = atributos != INVALID_FILE_ATTRIBUTES ? atributos : attrsOf(ruta);
    const bool hay = at != INVALID_FILE_ATTRIBUTES, dir = hay && (at & FILE_ATTRIBUTE_DIRECTORY);
    if (!dir && intocable(n, m)) return isMediaFile(n) || esImagen(n) ? L"Vídeo, audio o imagen: no se borra nunca" : L"Contraseñas, correo o discos virtuales: no se borra nunca";
    if (hay && !dir && (at & FILE_ATTRIBUTE_SYSTEM) && m != Modo::CACHE) return L"Archivo marcado como de sistema";
    // 5. Cada modo, sus sitios. Lo que no esta en la lista no se puede
    const bool cache_ = enCache(n);
    if (m == Modo::CACHE && sueltos.count(n) && dir && conDocumentos(ruta)) return L"Dentro hay documentos de una cuenta anterior";
    if (m == Modo::CACHE && (nombre == L"cbs.log" || nombre == L"dism.log")) return L"Windows está escribiendo en él";
    if (m == Modo::CACHE && !cache_) return L"No es una caché conocida";
    if (m == Modo::CACHE) {
        if (!enTemporales(n)) return L"";
        // Un proyecto a medias sigue siendo un proyecto aunque este en Temp. (Al analizar ya lo mira el indice: aqui serian miles de carpetas)
        for (wstring d = parentOf(n); enTemporales(d); d = parentOf(d)) if (exists(join(d, L".git"))) return L"Es de un proyecto con su historial de Git";
        return dir && atributos == INVALID_FILE_ATTRIBUTES && conGit(ruta) ? L"Hay dentro un proyecto con su historial de Git" : L"";
    }
    for (const wstring& q : sueltos) if (inside(n, q)) return L"Es de la versión anterior de Windows";
    for (const wstring& h : zonasDuras) if (inside(n, h)) 
            return inside(n, norm(P.windir)) ? L"Es de Windows" : inside(n, norm(P.exeDir)) || inside(n, norm(P.datos)) ? L"Es el propio Optimizalis" : contains(n, L"\\microsoft") || contains(n, L"\\packages") || contains(n, L"\\package cache") || contains(n, L"\\windowsapps") ? L"Lo usan Windows y sus aplicaciones" : L"Guarda tus claves o la configuración de tus programas";
    bool suyo = false;  // del programa que se esta desinstalando
    for (const wstring& q : quitar) suyo = suyo || inside(n, q);
    if (!suyo)
        for (const auto& q : puestos)
            if (inside(n, q.first) || inside(q.first, n)) return L"Es de un programa instalado: " + q.second;
    if (m == Modo::PROYECTO) {
        if (!dir) return L"No es una carpeta que se rehaga sola";
        const wstring que = projectKind(ruta, nombre);
        if (que.empty()) return L"No hay con qué rehacerla";
        for (const wstring& q : lanzadas) if (inside(q, parentOf(n))) return L"Otro programa lo arranca desde ahí";
        return dePrograma(parentOf(n)) ? L"Es una pieza de un programa" : L"";
    }
    // Personal y restos
    for (const wstring& r : {P.pf, P.pf86, P.programData, join(P.local, L"Programs")}) {
        if (r.empty() || !insideStrict(n, norm(r))) continue;
        if (m == Modo::PERSONAL) return L"Carpeta de programas";
        if (vendorProtected(primera(n, norm(r)))) return L"De Windows, Microsoft o tus controladores";
    }
    if (!P.users.empty() && insideStrict(n, norm(P.users)) && !inside(n, norm(P.profile)) && !inside(n, norm(P.publicDir))) return L"Es de otra persona de este ordenador";
    if (dir && conGit(ruta, 0)) return L"Hay dentro un proyecto con su historial de Git";
    if (m == Modo::RESTOS && !suyo && dePrograma(parentOf(n))) return L"Es una pieza de otro programa";
    if (m == Modo::RESTOS && !suyo) {
        const bool acceso = !dir && (extOf(n) == L".lnk" || extOf(n) == L".url");
        if (hay && !dir && !acceso) return L"Solo se quitan carpetas enteras y accesos directos";
        bool sitio = acceso, conNombre = false;
        for (const wstring& r : {P.local, P.roaming, P.localLow, P.programData, P.pf, P.pf86, join(P.local, L"Programs"), P.smUser, P.smAll}) {
            const wstring b = norm(r);
            if (b.size() > 3 && insideStrict(n, b) && std::count(n.begin() + (std::ptrdiff_t)b.size(), n.end(), L'\\') <= 2) sitio = true;
        }
        if (!sitio) return L"No es un sitio donde los programas dejen restos";
        const wstring yo = alnum(nombre);
        for (const auto& q : puestos) conNombre = conNombre || (yo.size() > 2 && alnum(nameOf(q.first)) == yo);
        if (dir && conNombre) return L"Lleva el nombre de un programa instalado";
        for (const wstring& q : suyos) suyo = suyo || inside(n, q);
        if (dir && !suyo) {
            if (const wstring que = queHayDentro(ruta); !que.empty()) return que;
            if (const wstring que = noEsDesecho(ruta); !que.empty()) return que;
        }
    }
    if (m == Modo::PERSONAL) {
        if (inside(n, norm(P.appdata)) && !P.appdata.empty()) return L"Datos de un programa";
        if (!P.profile.empty() && insideStrict(n, norm(P.profile)) && primera(n, norm(P.profile))[0] == L'.') return L"Datos de una herramienta";
        if (!P.sysdrive.empty() && parentOf(n) == norm(P.sysdrive) && !dir) return L"Archivo de la raíz del sistema";
        if (dePrograma(dir ? n : parentOf(n))) return L"Es una pieza de un programa o de un juego";
        if (dir && queHayDentro(ruta, true) == L"Dentro hay un programa") return L"Dentro hay programas o juegos";
    }
    return L"";
}

wstring Guarda::revisar(const wstring& ruta, Modo m, DWORD atributos) {
    const wstring n = norm(ruta);
    // Un punto o un espacio al final hacen que Windows abra otro archivo distinto del escrito
    if (ruta.empty() || ruta.back() == L'.' || ruta.back() == L' ') return L"La ruta no está bien escrita";
    std::lock_guard<std::mutex> l(mx);
    wstring no = mirar(n, ruta, m, atributos);
    if (!no.empty()) return no;
    const wstring real = rutaReal(ruta), nr = norm(real);
    if (nr == n) return L"";
    no = mirar(nr, real, m);
    return no.empty() ? L"" : no + L" (la ruta lleva a " + real + L")";
}

std::vector<std::pair<wstring, wstring>> Guarda::zonas() const {
    std::vector<std::pair<wstring, wstring>> v = {
        {P.windir, L"Windows entero, menos sus temporales y sus registros de errores"},
        {P.programData + L"\\Microsoft", L"Lo que Windows comparte entre cuentas"},
        {P.local + L"\\Packages", L"Las aplicaciones de la Tienda y sus datos"},
        {P.profile + L"\\.ssh", L"Tus claves. Y las de AWS, Docker, GitHub, npm…"},
        {P.exeDir, L"El propio Optimizalis"}};
    return v;
}

// ---------------------------------------------------------------- proyectos
// El indice de Git es la lista de lo que esta guardado: si hay algo de dentro, alguien lo puso ahi a proposito
bool enRepositorio(const wstring& dir) {
    wstring raiz = parentOf(stripSlash(dir)), rel = nameOf(stripSlash(dir));
    for (int i = 0; i < 12 && raiz.size() > 3; ++i) {
        const wstring git = join(raiz, L".git");
        if (exists(git)) {
            if (!isDirPath(git)) return true;  // un submodulo: su indice esta en otro sitio; ante la duda, no se toca
            const wstring indice = join(git, L"index");
            uint64_t tam = 0, mt = 0;
            DWORD at = 0;
            if (!fileInfo(indice, tam, mt, at)) return false;  // recien creado: aun no guarda nada
            if (tam < 12 || tam > (256ULL << 20)) return true;
            HANDLE h = CreateFileW(lp(indice).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE) return true;
            std::string b((std::size_t)tam, '\0');
            DWORD leido = 0;
            const bool bien = ReadFile(h, &b[0], (DWORD)tam, &leido, nullptr) && leido == tam && b.compare(0, 4, "DIRC") == 0;
            CloseHandle(h);
            if (!bien) return true;
            std::string busca = toUtf8(rel) + "/";
            std::replace(busca.begin(), busca.end(), '\\', '/');
            auto u32 = [&](std::size_t i) { return ((uint32_t)(unsigned char)b[i] << 24) | ((uint32_t)(unsigned char)b[i + 1] << 16) | ((uint32_t)(unsigned char)b[i + 2] << 8) | (unsigned char)b[i + 3]; };
            const uint32_t version = u32(4), n_ = u32(8);
            std::size_t p = 12;
            std::string ruta;
            for (uint32_t k = 0; k < n_; ++k) {
                if (p + 62 > b.size()) return true;
                const std::size_t inicio = p;
                const unsigned marcas = ((unsigned char)b[p + 60] << 8) | (unsigned char)b[p + 61];
                p += 62 + ((marcas & 0x4000) && version >= 3 ? 2 : 0);
                if (version == 4) {  // el nombre dice cuanto quita del anterior y que añade
                    std::size_t quita = 0;
                    unsigned char c;
                    if (p >= b.size()) return true;
                    c = (unsigned char)b[p++];
                    quita = c & 127;
                    while ((c & 128) && p < b.size()) c = (unsigned char)b[p++], quita = ((quita + 1) << 7) | (c & 127);
                    const std::size_t fin = b.find('\0', p);
                    if (fin == std::string::npos || quita > ruta.size()) return true;
                    ruta.resize(ruta.size() - quita);
                    ruta.append(b, p, fin - p);
                    p = fin + 1;
                } else {
                    const std::size_t fin = b.find('\0', p);
                    if (fin == std::string::npos) return true;
                    ruta.assign(b, p, fin - p);
                    p = inicio + ((fin - inicio) / 8 + 1) * 8;
                }
                if (ruta.size() >= busca.size() && _strnicmp(ruta.c_str(), busca.c_str(), busca.size()) == 0) return true;
            }
            return false;
        }
        rel = nameOf(raiz) + L"\\" + rel;
        raiz = parentOf(raiz);
    }
    return false;
}

// Si el proyecto dice a Git que no la guarde, es que se genera sola
static bool ignoradaPorGit(const wstring& dir) {
    wstring raiz = parentOf(stripSlash(dir));
    const std::string todo = toUtf8(norm(dir));
    for (int i = 0; i < 6 && raiz.size() > 3; ++i, raiz = parentOf(raiz)) {
        std::string b(65536, '\0');
        DWORD leido = 0;
        HANDLE h = CreateFileW(lp(join(raiz, L".gitignore")).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            ReadFile(h, &b[0], (DWORD)b.size(), &leido, nullptr);
            CloseHandle(h);
        }
        b.resize(leido);
        std::string rel = todo.substr(std::min(todo.size(), toUtf8(norm(raiz)).size() + 1));
        std::replace(rel.begin(), rel.end(), '\\', '/');
        const std::string nombre = rel.substr(rel.rfind('/') + 1);
        for (std::size_t p = 0; p < b.size();) {
            std::size_t f = std::min(b.find('\n', p), b.size());
            std::string l = toUtf8(lower(fromUtf8(b.substr(p, f - p))));
            p = f + 1;
            while (!l.empty() && std::strchr("\r\t *", l.back())) l.pop_back();
            while (!l.empty() && l.back() == '/') l.pop_back();
            if (l.compare(0, 3, "**/") == 0) l = l.substr(3);
            const bool raizSolo = !l.empty() && l[0] == '/';
            if (raizSolo) l = l.substr(1);
            if (!l.empty() && l[0] == '[' && l.size() > 5 && l[3] == ']') l = l.substr(1, 1) + l.substr(4);  // [Bb]in
            if (!l.empty() && (l == rel || (!raizSolo && l == nombre))) return true;
        }
        if (exists(join(raiz, L".git"))) return false;
    }
    return false;
}
wstring projectKind(const wstring& dir, const wstring& n) {
    const wstring par = parentOf(stripSlash(dir));
    auto has = [&](const wchar_t* f) { return exists(join(par, f)); };
    // Dentro de una carpeta con punto de tu perfil (.vscode, .cursor…) es una pieza instalada, no un proyecto tuyo
    const wstring perfil = norm(P.profile), nd = norm(dir);
    if (!perfil.empty() && insideStrict(nd, perfil) && primera(nd, perfil)[0] == L'.' && nameOf(nd) != primera(nd, perfil)) return L"";
    if (contains(nd, L"\\resources\\app") || contains(nd, L"\\extensions\\") || contains(nd, L"\\plugins\\")) return L"";
    wstring que;
    bool puedeSerTuya = false;  // nombres que tambien se usan para guardar cosas a mano
    if (n == L"node_modules") {
        if (has(L"package.json") && (has(L"package-lock.json") || has(L"yarn.lock") || has(L"pnpm-lock.yaml") || has(L"bun.lockb") || has(L"bun.lock") || has(L"npm-shrinkwrap.json")))
            que = L"Dependencias de Node.js: vuelven iguales con npm install";
    } else if (n == L"__pycache__" || n == L".pytest_cache" || n == L".mypy_cache" || n == L".ruff_cache") {
        que = L"Caché de Python";
    } else if ((n == L".next" || n == L".nuxt" || n == L".svelte-kit" || n == L".parcel-cache" || n == L".turbo" || n == L".angular" || n == L".astro") && has(L"package.json")) {
        que = L"Caché de compilación web";
    } else if ((n == L".venv" || n == L"venv" || n == L"env") && exists(join(dir, L"pyvenv.cfg"))) {
        if (has(L"requirements.txt") || has(L"pyproject.toml") || has(L"Pipfile") || has(L"environment.yml") || has(L"uv.lock") || has(L"poetry.lock")) que = L"Entorno de Python: se rehace con su lista de paquetes";
    } else if (n == L"target" && has(L"Cargo.toml")) {
        que = L"Compilación de Rust (cargo build)";
    } else if (n == L"target" && has(L"pom.xml")) {
        que = L"Compilación de Maven";
    } else if (n == L"build" && (has(L"CMakeLists.txt") || has(L"build.gradle") || has(L"build.gradle.kts") || has(L"pubspec.yaml"))) {
        que = L"Carpeta de compilación", puedeSerTuya = true;
    } else if ((n == L"build" || n == L"dist") && (has(L"pyproject.toml") || has(L"setup.py") || (has(L"package.json") && exists(join(par, L".git"))))) {
        que = L"Carpeta de compilación", puedeSerTuya = true;
    } else if ((n == L"bin" || n == L"obj") && (hasGlob(par, L"*.csproj") || hasGlob(par, L"*.vbproj") || hasGlob(par, L"*.fsproj"))) {
        que = L"Compilación de .NET", puedeSerTuya = n == L"bin";
    } else if (n == L".vs" && hasGlob(par, L"*.sln")) {
        que = L"Caché de Visual Studio";
    } else if (n == L".gradle" && (has(L"build.gradle") || has(L"build.gradle.kts") || has(L"settings.gradle") || has(L"settings.gradle.kts"))) {
        que = L"Caché de Gradle del proyecto";
    } else if (startsWith(n, L"cmake-build-") && has(L"CMakeLists.txt")) {
        que = L"Compilación de CMake (CLion)";
    } else if ((n == L"library" || n == L"temp") && exists(join(par, L"ProjectSettings\\ProjectVersion.txt")) && isDirPath(join(par, L"Assets"))) {
        que = L"Caché de un proyecto de Unity: se rehace al abrirlo";
    } else if ((n == L"deriveddatacache" || n == L"intermediate") && hasGlob(par, L"*.uproject")) {
        que = L"Caché de un proyecto de Unreal";
    } else if (n == L".godot" && has(L"project.godot")) {
        que = L"Caché de un proyecto de Godot: se rehace al abrirlo";
    }
    if (que.empty() || exists(join(dir, L".git"))) return L"";
    if (enRepositorio(dir)) return L"";  // alguien la guardo a proposito
    if (puedeSerTuya && !ignoradaPorGit(dir)) return L"";  // «dist» o «build» tambien son nombres de carpetas hechas a mano, o piezas de un programa
    return que;
}

// ----------------------------------------------------------------- registro
bool regNameProtected(const wstring& l) {
    static const std::set<wstring> s = {
        L"microsoft", L"classes", L"policies", L"wow6432node", L"clients", L"registeredapplications",
        L"windows", L"windows nt", L"description", L"setup", L"system", L"hardware", L"sam", L"security",
        L"odbc", L"partner", L"intel", L"realtek", L"nvidia corporation", L"amd", L"ati technologies",
        L"khronos", L"appdatalow", L"default", L"environment", L"control panel", L"keyboard layout",
        L"printers", L"network", L"console", L"volatile environment", L"appevents", L"eudc", L"identities",
        L"software", L"drivers", L"dell", L"lenovo", L"hp", L"asus", L"openssh", L"cryptography", L"google", L"mozilla", L"mozillaplugins"};
    return s.count(l) > 0;
}
wstring revisarRegistro(HKEY hive, const wstring& sub, const wstring& valor, bool esValor) {
    if (hive != HKEY_CURRENT_USER && hive != HKEY_LOCAL_MACHINE) return L"Rama esencial del registro";
    WVec v;
    wstring s = lower(sub), cur;
    if (s.empty() || s.back() == L'\\' || s[0] == L'\\' || contains(s, L"\\\\")) return L"Clave mal escrita";
    for (wchar_t c : s) { if (c == L'\\') v.push_back(cur), cur.clear(); else cur += c; }
    v.push_back(cur);
    auto bajo = [&](const wchar_t* que, std::size_t mas) {  // exactamente «mas» niveles por debajo
        const wstring q = que;
        if (!startsWith(s, q + L"\\")) return false;
        return (std::size_t)std::count(s.begin() + q.size() + 1, s.end(), L'\\') + 1 == mas;
    };
    if (esValor) {
        if (valor.empty()) return L"El valor por defecto no se toca";
        for (const wchar_t* k : {L"software\\microsoft\\windows\\currentversion\\run", L"software\\microsoft\\windows\\currentversion\\runonce",
                                 L"software\\microsoft\\windows\\currentversion\\explorer\\startupapproved\\run", L"software\\microsoft\\windows\\currentversion\\explorer\\startupapproved\\run32",
                                 L"software\\microsoft\\windows\\currentversion\\explorer\\startupapproved\\startupfolder",
                                 L"software\\classes\\local settings\\software\\microsoft\\windows\\shell\\muicache",
                                 L"software\\microsoft\\windows nt\\currentversion\\appcompatflags\\compatibility assistant\\store",
                                 L"software\\microsoft\\windows nt\\currentversion\\appcompatflags\\layers", L"software\\microsoft\\windows\\currentversion\\explorer\\featureusage\\appswitched"})
            if (s == k) return lower(valor) == L"securityhealth" ? L"La seguridad de Windows" : L"";
        if (hive == HKEY_LOCAL_MACHINE && s == L"system\\currentcontrolset\\services\\sharedaccess\\parameters\\firewallpolicy\\firewallrules") return L"";
        return L"Valor que no es de un programa";
    }
    const wstring ult = v.back();
    if (bajo(L"software\\microsoft\\windows\\currentversion\\uninstall", 1) || bajo(L"software\\microsoft\\windows\\currentversion\\app paths", 1)) return L"";
    if (bajo(L"software\\classes\\applications", 1)) return endsWith(ult, L".exe") ? L"" : L"Clave esencial del registro";
    if (bajo(L"software\\classes", 1)) {
        static const std::set<wstring> no = {L"*", L"directory", L"folder", L"drive", L"allfilesystemobjects", L"exefile", L"lnkfile", L"http", L"https", L"mailto", L"file", L"clsid", L"interface",
            L"typelib", L"appid", L"applications", L"systemfileassociations", L"local settings", L"wow6432node", L"mime", L"protocols", L"unknown", L"desktopbackground", L"batfile", L"cmdfile", L"comfile",
            L"dllfile", L"sysfile", L"inifile", L"txtfile", L"regfile", L"msi.package", L"network", L"printers", L"component categories", L"installer", L"media type", L"activatableclasses", L"extensions", L"packagedcom", L"shell.explorer"};
        return ult[0] == L'.' || no.count(ult) || startsWith(ult, L"microsoft.") || startsWith(ult, L"windows") || startsWith(ult, L"ms-") || startsWith(ult, L"appx") ? L"Clave esencial del registro" : L"";
    }
    if (hive == HKEY_LOCAL_MACHINE && bajo(L"system\\currentcontrolset\\services", 1)) return servicioHuerfano(sub) ? L"" : L"Servicio en uso o de Windows";
    // La configuracion de un programa: Software\Programa o Software\Fabricante\Programa
    if (v.size() >= 2 && v.size() <= 3 && v[0] == L"software") {
        for (std::size_t i = 1; i < v.size(); ++i) if (v[i].empty() || regNameProtected(v[i])) return L"Clave esencial del registro";
        return L"";
    }
    return L"Clave esencial del registro";
}
}  // namespace opt
