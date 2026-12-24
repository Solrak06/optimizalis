// Analisis.cpp - Los sitios donde se acumula lo que sobra. Cada linea dice que es y que pasa si se quita.
#include "Analisis.hpp"

#include "Borrado.hpp"
#include "Comprimidos.hpp"
#include "Guarda.hpp"
#include "Indice.hpp"
#include "Programas.hpp"
#include "Registro.hpp"

#include <shellapi.h>

#include <algorithm>
#include <map>
#include <set>

namespace opt {
void medir(const wstring& p, SizeInfo& si, Modo m) {
    const std::uint32_t c = I.hay() ? I.buscarCarpeta(p) : 0;
    if (c) si = I.medir(c, m); else measure(p, si, m);
}
static bool conGitEnIndice(std::uint32_t c, int hondo = 0) {
    if (!c) return false;
    for (std::uint32_t h = I.dirs[c].hijo; h; h = I.dirs[h].hermano)
        if (I.nombre(I.dirs[h].nombre) == L".git" || (hondo < 3 && conGitEnIndice(h, hondo + 1))) return true;
    return false;
}
static bool esCopiaDeSeguridad(const wstring& p) {  // una copia se hace para no perder algo: no se propone, aunque se puede tirar a mano
    const wstring n = norm(p);
    for (const wchar_t* q : {L"backup", L"back-up", L"copia de seguridad", L"copias de seguridad", L"copia_de_seguridad", L"respaldo", L"historial de archivos", L"filehistory"}) if (contains(n, q)) return true;
    return false;
}
Item* addPathItem(Category& c, const wstring& p, const wstring& note, Modo m, bool showBlocked, int minAgeDays, const WIN32_FIND_DATAW* fd) {
    const DWORD a = fd ? fd->dwFileAttributes : attrsOf(p);
    if (a == INVALID_FILE_ATTRIBUTES) return nullptr;
    Item it;
    it.path = p, it.note = note, it.modo = m;
    it.isDir = (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
    it.blocked = G.revisar(p, m, a);
    if (!it.blocked.empty() && !showBlocked) return nullptr;
    SizeInfo si;
    if (it.isDir) medir(p, si, m); else if (fd) medirArchivo(p, fdSize(*fd), ftToU(fd->ftLastWriteTime), a, si, m); else measure(p, si, m);
    it.size = si.bytes, it.fecha = si.newest;
    if (minAgeDays > 0 && si.newest && daysSince(si.newest) < minAgeDays) return nullptr;
    if (it.isDir && m == Modo::CACHE && enTemporales(p) && conGitEnIndice(I.buscarCarpeta(p))) return nullptr;  // un proyecto a medias, aunque este en Temp
    if (it.isDir && si.keptFiles) {
        if (!si.files && it.blocked.empty()) return nullptr;  // solo hay cosas que no se borran
        it.keptFiles = si.keptFiles, it.keptBytes = si.keptBytes;
    }
    c.items.push_back(it);
    return &c.items.back();
}
static void addChildren(Category& c, const wstring& dir, const wstring& note, int minAgeDays = 0) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW(lp(join(dir, L"*")).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return;
    do if (!isDots(fd.cFileName)) addPathItem(c, join(dir, fd.cFileName), note, Modo::CACHE, false, minAgeDays, &fd);
    while (!g_work.stop && FindNextFileW(h, &fd));
    FindClose(h);
}
static void addCache(Category& c, const wstring& dir, const wstring& note) {
    if (!isDirPath(dir)) return;
    for (auto& i : c.items) if (norm(i.path) == norm(dir)) return;
    G.cache(dir);
    Item* it = addPathItem(c, dir, note, Modo::CACHE);
    if (it && !it->size) c.items.pop_back();
}

bool actualizacionPendiente() {
    return regKeyExists(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WindowsUpdate\\Auto Update\\RebootRequired", KEY_WOW64_64KEY) ||
           regKeyExists(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\RebootPending", KEY_WOW64_64KEY);
}

// ------------------------------------------------------- lo que se rehace solo
static void scanBrowsers(Category& c) {
    struct B { wstring base, label; };
    std::vector<B> bs = {
        {join(P.local, L"Google\\Chrome\\User Data"), L"Chrome"},
        {join(P.local, L"Microsoft\\Edge\\User Data"), L"Edge"},
        {join(P.local, L"BraveSoftware\\Brave-Browser\\User Data"), L"Brave"},
        {join(P.local, L"Vivaldi\\User Data"), L"Vivaldi"},
        {join(P.local, L"Chromium\\User Data"), L"Chromium"},
        {join(P.local, L"Yandex\\YandexBrowser\\User Data"), L"Yandex"}};
    const wchar_t* profSubs[] = {L"Cache", L"Code Cache", L"GPUCache", L"Service Worker\\CacheStorage",
                                 L"Service Worker\\ScriptCache", L"DawnCache", L"DawnGraphiteCache",
                                 L"DawnWebGPUCache", L"GrShaderCache"};
    for (auto& b : bs) {
        if (!isDirPath(b.base)) continue;
        WVec kids; listDir(b.base, kids, true);
        for (auto& k : kids) {
            wstring n = nameOf(k);
            if (n == L"Default" || startsWith(n, L"Profile ") || n == L"Guest Profile" || n == L"System Profile")
                for (auto s : profSubs) addCache(c, join(k, s), b.label + L" (" + n + L")");
        }
        for (auto s : {L"ShaderCache", L"GrShaderCache", L"GraphiteDawnCache"})
            addCache(c, join(b.base, s), b.label + L" · caché de gráficos");
    }
    for (auto& o : {join(P.local, L"Opera Software\\Opera Stable"), join(P.local, L"Opera Software\\Opera GX Stable")})
        for (auto s : profSubs) addCache(c, join(o, s), L"Opera");
    WVec profs; listDir(join(P.local, L"Mozilla\\Firefox\\Profiles"), profs, true);
    for (auto& p : profs)
        for (auto s : {L"cache2", L"startupCache", L"thumbnails", L"jumpListCache"})
            addCache(c, join(p, s), L"Firefox");
}


// Discord, Slack, Notion, Claude… son un navegador por dentro. En vez de una lista de nombres se mira si la carpeta es
// de verdad una cache de Chromium: con su indice y con un perfil al lado
std::vector<ZonaCache> cachesDeChromium() {
    std::vector<ZonaCache> r;
    static const std::set<wstring> graficas = {L"gpucache", L"dawncache", L"dawngraphitecache", L"dawnwebgpucache", L"grshadercache", L"shadercache", L"graphitedawncache"};
    for (const wstring& raiz : {P.roaming, P.local}) {
        const std::uint32_t c = I.buscarCarpeta(raiz);
        if (!c) continue;
        struct Paso { std::uint32_t cual; int hondo; wstring programa; };
        std::vector<Paso> pila = {{c, 0, L""}};
        while (!pila.empty()) {
            const Paso p = pila.back();
            pila.pop_back();
            for (std::uint32_t h = I.dirs[p.cual].hijo; h; h = I.dirs[h].hermano) {
                const wstring n = I.nombre(I.dirs[h].nombre), l = lower(n);
                if (I.dirs[h].marcas & (M_ENLACE | M_NUBE)) continue;
                if (!p.hondo && (l == L"microsoft" || l == L"packages" || l == L"google" || l == L"temp" || l == L"mozilla" || l == L"bravesoftware" || l == L"vivaldi" || l == L"chromium" || l == L"yandex" || l == L"opera software")) continue;
                auto tiene = [&](std::uint32_t d, const wchar_t* q) {
                    for (std::uint32_t k = I.dirs[d].hijo; k; k = I.dirs[k].hermano) if (lower(I.nombre(I.dirs[k].nombre)) == q) return true;
                    for (std::uint32_t k = I.dirs[d].primero; k < I.dirs[d].primero + I.dirs[d].cuantos; ++k) if (lower(I.nombre(I.files[k].nombre)) == q) return true;
                    return false;
                };
                const bool nombreDeCache = l == L"cache" || l == L"code cache" || graficas.count(l);
                if (nombreDeCache) {
                    const bool dentro = l == L"cache" ? tiene(h, L"cache_data") || (tiene(h, L"index") && tiene(h, L"data_0")) : l == L"code cache" ? tiene(h, L"js") || tiene(h, L"wasm") : tiene(h, L"index") || tiene(h, L"data_0");
                    const bool perfil = tiene(p.cual, L"local storage") || tiene(p.cual, L"preferences") || tiene(p.cual, L"local state") || tiene(p.cual, L"blob_storage") || tiene(p.cual, L"network");
                    if (dentro && perfil) r.push_back({I.ruta(h), p.programa});
                    continue;
                }
                if (p.hondo < 5) pila.push_back({h, p.hondo + 1, p.programa.empty() ? n : p.programa});
            }
        }
    }
    return r;
}

static void scanAppCaches(Category& c) {
    for (const ZonaCache& z : cachesDeChromium()) addCache(c, z.ruta, z.nota);
    const std::vector<ZonaCache> v = {
        {join(P.local, L"Spotify\\Data"), L"Spotify: canciones escuchadas. Las descargadas no están aquí"}, {join(P.local, L"Spotify\\Browser\\Cache"), L"Spotify"},
        {join(P.roaming, L"Code\\CachedData"), L"VS Code"}, {join(P.roaming, L"Code\\CachedExtensionVSIXs"), L"VS Code: extensiones ya instaladas"}, {join(P.roaming, L"Code\\logs"), L"VS Code: registros"},
        {join(P.roaming, L"Cursor\\CachedData"), L"Cursor"}, {join(P.roaming, L"Cursor\\logs"), L"Cursor: registros"},
        {join(P.local, L"Steam\\htmlcache"), L"Steam: su navegador"}, {join(P.pf86, L"Steam\\appcache\\httpcache"), L"Steam: su tienda"}, {join(P.pf86, L"Steam\\logs"), L"Steam: registros"},
        {join(P.local, L"EpicGamesLauncher\\Saved\\webcache"), L"Epic Games: su tienda"}, {join(P.local, L"EpicGamesLauncher\\Saved\\Logs"), L"Epic Games: registros"},
        {join(P.local, L"Roblox\\logs"), L"Roblox: registros"}, {join(P.local, L"Roblox\\Downloads"), L"Roblox: descargas del instalador"},
        {join(P.roaming, L".minecraft\\logs"), L"Minecraft: registros"}, {join(P.roaming, L".minecraft\\crash-reports"), L"Minecraft: informes de fallos"},
        {join(P.roaming, L"obs-studio\\logs"), L"OBS: registros"}, {join(P.roaming, L"obs-studio\\crashes"), L"OBS: informes de fallos"},
        {join(P.local, L"SquirrelTemp"), L"Restos de actualizaciones de aplicaciones"}};
    for (auto& a : v) addCache(c, a.ruta, a.nota);
    addChildren(c, join(P.local, L"Microsoft\\Windows\\INetCache"), L"Internet de Windows");
    // JetBrains guarda una por programa y version
    WVec jb;
    listDir(join(P.local, L"JetBrains"), jb, true);
    for (auto& k : jb) for (auto s : {L"caches", L"log", L"index"}) addCache(c, join(k, s), nameOf(k) + L": se vuelve a indexar al abrirlo");
}
static void scanGraphics(Category& c) {
    const wchar_t* n = L"Los juegos los rehacen: la primera partida puede ir a tirones";
    for (const wstring& p : {join(P.local, L"D3DSCache"), join(P.local, L"NVIDIA\\DXCache"), join(P.local, L"NVIDIA\\GLCache"), join(P.localLow, L"NVIDIA\\PerDriverVersion\\DXCache"), join(P.programData, L"NVIDIA Corporation\\NV_Cache"),
                             join(P.local, L"AMD\\DxCache"), join(P.local, L"AMD\\DxcCache"), join(P.local, L"AMD\\VkCache"), join(P.local, L"AMD\\GLCache"), join(P.localLow, L"Intel\\ShaderCache")})
        addCache(c, p, n);
    for (const wstring& u : fixedDrives())
        for (const wstring& s : {join(u, L"SteamLibrary\\steamapps\\shadercache"), join(u, L"Program Files (x86)\\Steam\\steamapps\\shadercache")}) addCache(c, s, wstring(L"Steam. ") + n);
}
static void scanDevCaches(Category& c) {
    const std::vector<ZonaCache> v = {
        // _npx no: ahi estan instalados los programas que se abren con npx
        {join(P.local, L"npm-cache\\_cacache"), L"npm"}, {join(P.local, L"npm-cache\\_logs"), L"npm"}, {join(P.roaming, L"npm-cache\\_cacache"), L"npm"}, {join(P.local, L"pip\\cache"), L"pip"}, {join(P.profile, L".cache\\pip"), L"pip"}, {join(P.local, L"uv\\cache"), L"uv"},
        {join(P.local, L"pypoetry\\Cache"), L"Poetry"}, {join(P.local, L"NuGet\\v3-cache"), L"NuGet"}, {join(P.local, L"NuGet\\Cache"), L"NuGet"}, {join(P.local, L"NuGet\\plugins-cache"), L"NuGet"},
        {join(P.local, L"Yarn\\Cache"), L"Yarn"}, {join(P.local, L"pnpm-cache"), L"pnpm"}, {join(P.profile, L".bun\\install\\cache"), L"Bun"}, {join(P.local, L"deno\\gen"), L"Deno"},
        {join(P.profile, L".cargo\\registry\\cache"), L"Cargo"}, {join(P.local, L"go-build"), L"Go"}, {join(P.local, L"electron\\Cache"), L"Electron"}, {join(P.local, L"electron-builder\\Cache"), L"electron-builder"},
        {join(P.local, L"node-gyp\\Cache"), L"node-gyp"}, {join(P.local, L"Microsoft\\vscode-cpptools\\ipch"), L"C y C++ en VS Code"}, {join(P.local, L"ccache"), L"ccache"}, {join(P.local, L"Mozilla\\sccache"), L"sccache"},
        {join(P.local, L"Composer"), L"Composer"}, {join(P.local, L"vcpkg\\archives"), L"vcpkg"}, {join(P.local, L"Unity\\cache"), L"Unity"}, {join(P.local, L"UnrealEngine\\Common\\DerivedDataCache"), L"Unreal"}};
    for (auto& a : v) addCache(c, a.ruta, a.nota + L": se vuelve a bajar cuando haga falta");
}
static void scanDevDownloads(Category& c) {
    const std::vector<ZonaCache> v = {
        {join(P.profile, L".nuget\\packages"), L"NuGet: paquetes de tus proyectos de .NET"}, {join(P.profile, L".gradle\\caches"), L"Gradle: dependencias de tus proyectos"},
        {join(P.profile, L".gradle\\wrapper\\dists"), L"Gradle: sus versiones"}, {join(P.profile, L".m2\\repository"), L"Maven. Si instalas ahí paquetes tuyos, esos no vuelven"},
        {join(P.local, L"ms-playwright"), L"Playwright: los navegadores de las pruebas"}, {join(P.local, L"Cypress\\Cache"), L"Cypress"}, {join(P.profile, L".cache\\puppeteer"), L"Puppeteer: su navegador"},
        {join(P.profile, L".cache\\huggingface"), L"Modelos de Hugging Face. Pueden tardar horas en volver a bajar"}, {join(P.profile, L".cache\\torch"), L"Modelos de PyTorch"}, {join(P.profile, L".cache\\whisper"), L"Modelos de Whisper"},
        {join(P.profile, L"go\\pkg\\mod"), L"Go: dependencias de tus proyectos"}, {join(P.local, L"pnpm\\store"), L"pnpm: su almacén. Lo comparten todos tus proyectos"}};
    for (auto& a : v) addCache(c, a.ruta, a.nota);
}
static void scanWindows(Category& c) {
    const bool espera = actualizacionPendiente();
    if (!espera) addChildren(c, join(P.windir, L"SoftwareDistribution\\Download"), L"Actualización de Windows ya instalada");
    addChildren(c, join(P.windir, L"ServiceProfiles\\NetworkService\\AppData\\Local\\Microsoft\\Windows\\DeliveryOptimization\\Cache"), L"Actualizaciones guardadas para otros equipos");
    addChildren(c, join(P.windir, L"Temp"), L"Temporal de Windows", DIAS_TEMPORAL);
    addChildren(c, join(P.local, L"CrashDumps"), L"Volcado de un programa que se cerró");
    for (const wstring& p : {join(P.local, L"Microsoft\\Windows\\WER"), join(P.programData, L"Microsoft\\Windows\\WER\\ReportArchive"), join(P.programData, L"Microsoft\\Windows\\WER\\ReportQueue")}) addChildren(c, p, L"Informe de errores");
    addChildren(c, join(P.windir, L"Minidump"), L"Volcado de un pantallazo azul", 30);
    addChildren(c, join(P.windir, L"LiveKernelReports"), L"Informe del núcleo de Windows", 30);
    addPathItem(c, join(P.windir, L"MEMORY.DMP"), L"Volcado completo de memoria", Modo::CACHE, false, 30);
    for (const wchar_t* d : {L"Logs\\CBS", L"Logs\\DISM"}) {
        WVec v;
        listDir(join(P.windir, d), v);
        for (auto& k : v) if (extOf(k) == L".cab" || (extOf(k) == L".log" && startsWith(lower(nameOf(k)), L"cbspersist"))) addPathItem(c, k, L"Registro de mantenimiento", Modo::CACHE);
    }
}
static void scanOldWindows(Category& c) {
    if (actualizacionPendiente()) return;
    for (auto n : {L"Windows.old", L"$Windows.~BT", L"$Windows.~WS", L"$GetCurrent", L"$SysReset"})
        addPathItem(c, join(P.sysdrive, n), L"La versión anterior de Windows. Sin ella no se puede volver atrás", Modo::CACHE, false, 10);
}
static void scanRecycle(Category& c) {
    Item v[2];
    std::uint64_t n[2] = {};
    for (const Tirado& t : papelera()) {
        const int k = daysSince(t.cuando) >= g_set.binDays ? 0 : 1;
        SizeInfo si;
        if (t.carpeta) medir(t.contenido, si, Modo::CACHE); else medirArchivo(t.contenido, t.bytes, 0, 0, si, Modo::CACHE);
        v[k].size += si.bytes, v[k].keptFiles += si.keptFiles, v[k].keptBytes += si.keptBytes;
        ++n[k];
    }
    for (int k = 0; k < 2; ++k) {
        if (!n[k] || !v[k].size) continue;
        v[k].kind = Kind::RecycleBin, v[k].dias = g_set.binDays, v[k].strong = !k;
        v[k].path = k ? L"Papelera: lo de los últimos " + std::to_wstring(g_set.binDays) + L" días" : L"Papelera: lo de hace más de " + std::to_wstring(g_set.binDays) + L" días";
        v[k].note = cuantos(n[k], L"elemento", L"elementos") + L". Al vaciarla ya no se puede recuperar";
        c.items.push_back(v[k]);
    }
}

// ------------------------------------------------------------ lo que es tuyo
struct DupCand { std::uint32_t cual; std::uint64_t bytes; };
static void scanUserFiles(Category& proj, Category& large, std::vector<DupCand>& dups, std::vector<ArcCand>& arcs) {
    static const std::set<wstring> fuera = {L"$recycle.bin", L"system volume information", L".git", L".svn", L".hg", L"windowsapps", L"$windows.~bt", L"$windows.~ws", L"windows.old", L"$winreagent", L"config.msi",
        L"wpsystem", L"windows", L"program files", L"program files (x86)", L"programdata", L"recovery", L"boot", L"efi", L"msocache", L"perflogs", L"steamapps", L"xboxgames", L"epic games", L"riot games"};
    const std::uint64_t grande = g_set.largeMB << 20, dupMin = std::max<std::uint64_t>(1, g_set.dupMinMB << 20);
    const std::uint32_t app = I.buscarCarpeta(P.appdata), usuarios = I.buscarCarpeta(P.users), yo = I.buscarCarpeta(P.profile);
    struct Paso { std::uint32_t cual; bool proyecto; };
    std::vector<Paso> pila;
    for (std::uint32_t u = I.dirs[0].hijo; u; u = I.dirs[u].hermano) pila.push_back({u, false});
    while (!pila.empty() && !g_work.stop) {
        Paso p = pila.back();
        pila.pop_back();
        const wstring base = I.ruta(p.cual);
        tick(base);
        bool git = false;
        for (std::uint32_t h = I.dirs[p.cual].hijo; h; h = I.dirs[h].hermano) {
            const wstring n = lower(I.nombre(I.dirs[h].nombre));
            git = git || n == L".git" || n == L"projectsettings";  // y Unity
        }
        for (std::uint32_t k = I.dirs[p.cual].primero; k < I.dirs[p.cual].primero + I.dirs[p.cual].cuantos && !git; ++k) {
            const wstring n = lower(I.nombre(I.files[k].nombre));
            git = n == L"package.json" || n == L"cargo.toml" || n == L"cmakelists.txt" || n == L"makefile" || n == L"pyproject.toml" || endsWith(n, L".sln") || endsWith(n, L".csproj") || endsWith(n, L".uproject") || n == L"project.godot";
        }
        p.proyecto = p.proyecto || git;
        for (std::uint32_t h = I.dirs[p.cual].hijo; h; h = I.dirs[h].hermano) {
            if (h == app || (I.dirs[h].marcas & (M_ENLACE | M_NUBE)) || (p.cual == usuarios && usuarios && h != yo)) continue;
            const wstring n = I.nombre(I.dirs[h].nombre), l = lower(n);
            if (fuera.count(l) || (p.cual == yo && l[0] == L'.')) continue;
            const wstring r = join(base, n), que = projectKind(r, l);
            if (!que.empty()) { addPathItem(proj, r, que, Modo::PROYECTO); continue; }
            if (l == L"node_modules" || l == L"venv" || l == L".venv") continue;  // no se puede rehacer, y dentro no hay nada tuyo suelto
            pila.push_back({h, p.proyecto});
        }
        for (std::uint32_t k = I.dirs[p.cual].primero; k < I.dirs[p.cual].primero + I.dirs[p.cual].cuantos; ++k) {
            const Archivo& a = I.files[k];
            if (a.marcas & (M_NUBE | M_ENLACE)) continue;
            const wstring n = I.nombre(a.nombre);
            ArcCand ac;
            const bool comprimido = (ac.type = archiveType(n, ac.stem)) != ARC_NONE;
            if (a.bytes < std::min(grande, dupMin) && !comprimido) continue;
            if (intocable(n, Modo::PERSONAL)) continue;
            const wstring r = join(base, n);
            if (esCopiaDeSeguridad(r)) continue;
            if (a.bytes >= grande && !p.proyecto) addPathItem(large, r, nombreTipo(a.tipo), Modo::PERSONAL);
            // Dentro de un proyecto o de un programa, dos archivos iguales hacen falta los dos
            if (a.bytes >= dupMin && !p.proyecto && !G.dePrograma(base)) dups.push_back({k, a.bytes});
            if (comprimido) ac.path = r, ac.size = a.bytes, arcs.push_back(ac);
        }
    }
}
// Cual se queda: la que parece la buena
static int valorCopia(const wstring& r) {
    const wstring l = lower(r), n = nameOf(l);
    int v = 0;
    if (inside(l, norm(P.downloads))) v -= 40;
    if (contains(n, L"copia") || contains(n, L"copy") || contains(n, L" (1)") || contains(n, L" (2)") || contains(n, L" (3)")) v -= 60;
    if (contains(l, L"\\copia") || contains(l, L"\\backup") || contains(l, L"\\old")) v -= 20;
    if (inside(l, norm(P.documents)) || inside(l, norm(P.onedrive))) v += 20;
    return v - (int)std::count(l.begin(), l.end(), L'\\');
}
static std::uint64_t resumen(const wstring& p, std::uint64_t bytes) {  // el principio, el medio y el final: descarta casi todo sin leerlo entero
    HANDLE h = CreateFileW(lp(p).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return 0;
    static thread_local std::vector<unsigned char> b(65536);
    std::uint64_t x = 1469598103934665603ULL ^ bytes;
    for (const std::uint64_t en : {std::uint64_t(0), bytes / 2, bytes > 65536 ? bytes - 65536 : 0}) {
        LARGE_INTEGER li;
        li.QuadPart = (LONGLONG)en;
        DWORD n = 0;
        if (!SetFilePointerEx(h, li, nullptr, FILE_BEGIN) || !ReadFile(h, b.data(), 65536, &n, nullptr)) { CloseHandle(h); return 0; }
        for (DWORD i = 0; i < n; ++i) x = (x ^ b[i]) * 1099511628211ULL;
    }
    CloseHandle(h);
    return x ? x : 1;
}
// Que dos archivos sean iguales no quiere decir que uno sobre: hay versiones guardadas a proposito, herramientas que cada proyecto
// lleva dentro y piezas de programas portatiles. Solo es claro en Descargas, o si el nombre dice que es una copia y tiene al otro al lado
static bool nombreDeCopia(const wstring& r) {
    const wstring n = lower(nameOf(r)), s = n.substr(0, n.find_last_of(L'.'));
    if (contains(n, L" - copia") || contains(n, L" - copy") || contains(n, L"(copia") || startsWith(n, L"copia de ") || startsWith(n, L"copy of ")) return true;
    const std::size_t p = s.rfind(L" (");
    return p != wstring::npos && s.size() > p + 3 && s.back() == L')' && s.find_first_not_of(L"0123456789", p + 2) == s.size() - 1;
}
static bool sobraClaro(const wstring& r, const wstring& otro) { return inside(norm(r), norm(P.downloads)) || (nombreDeCopia(r) && norm(parentOf(r)) == norm(parentOf(otro))); }
static void findDuplicates(Category& c, std::vector<DupCand>& v, const std::set<wstring>& fuera) {
    std::sort(v.begin(), v.end(), [](const DupCand& a, const DupCand& b) { return a.bytes != b.bytes ? a.bytes > b.bytes : a.cual < b.cual; });
    const ULONGLONG t0 = GetTickCount64();
    for (std::size_t i = 0; i < v.size() && !g_work.stop && GetTickCount64() - t0 < 90000;) {
        std::size_t j = i;
        while (j < v.size() && v[j].bytes == v[i].bytes) ++j;
        if (j - i > 1) {
            std::map<std::uint64_t, WVec> grupos;
            WVec rutas;
            bool alguna = false;
            for (std::size_t k = i; k < j; ++k) {
                const wstring r = I.rutaArchivo(v[k].cual);
                if (!fuera.count(norm(r))) rutas.push_back(r), alguna = alguna || inside(norm(r), norm(P.downloads)) || nombreDeCopia(r);
            }
            for (const wstring& r : rutas) {
                if (!alguna) break;  // sin ninguna clara no hace falta ni leerlos
                tick(r);
                if (const std::uint64_t h = resumen(r, v[i].bytes)) grupos[h].push_back(r);
            }
            for (auto& g : grupos) {
                WVec& w = g.second;
                std::stable_sort(w.begin(), w.end(), [](const wstring& a, const wstring& b) { const int x = valorCopia(a), y = valorCopia(b); return x != y ? x > y : a.size() < b.size(); });
                for (std::size_t k = 1; k < w.size() && !g_work.stop; ++k) {
                    if (!sobraClaro(w[k], w[0]) || !mismoContenido(w[k], w[0])) continue;  // byte a byte
                    if (Item* it = addPathItem(c, w[k], L"Igual que " + w[0], Modo::PERSONAL)) it->original = w[0];
                }
            }
        }
        i = j;
    }
}
static void scanDownloads(Category& c, const std::set<wstring>& skip) {
    static const std::set<wstring> inst = {L".exe", L".msi", L".msix", L".msixbundle", L".appx", L".iso",
                                           L".zip", L".rar", L".7z", L".dmg", L".img"};
    WVec kids; listDir(P.downloads, kids);
    for (auto& k : kids) {
        if (skip.count(norm(k)) || esCopiaDeSeguridad(k)) continue;  // ya sale en otro grupo
        uint64_t sz, mt; DWORD a;
        if (!fileInfo(k, sz, mt, a)) continue;
        int age = daysSince(mt);
        bool isInst = !(a & FILE_ATTRIBUTE_DIRECTORY) && inst.count(extOf(k));
        if (age < g_set.downloadDays && !(isInst && age >= 7)) continue;
        Item* it = addPathItem(c, k, (isInst ? L"Instalador o comprimido. Sin tocar desde hace " : L"Sin tocar desde hace ") + cuantos((uint64_t)age, L"día", L"días"), Modo::PERSONAL);
        if (it && it->isDir && daysSince(it->fecha) < g_set.downloadDays) c.items.pop_back();  // la fecha de una carpeta no cambia con lo de dentro
    }
}


// ------------------------------------------------------------------ todo
void setSteps(const WVec& names) {
    std::lock_guard<std::mutex> l(g_work.m);
    g_work.steps.clear();
    for (auto& n : names) { StepInfo s; s.name = n; g_work.steps.push_back(s); }
    g_work.current.clear();
}
void stepBegin(size_t i) { std::lock_guard<std::mutex> l(g_work.m); if (i < g_work.steps.size()) g_work.steps[i].status = 1; }
void stepEnd(size_t i, uint64_t count, uint64_t size) {
    std::lock_guard<std::mutex> l(g_work.m);
    if (i < g_work.steps.size()) { g_work.steps[i].status = 2; g_work.steps[i].count = count; g_work.steps[i].size = size; }
}


std::vector<Category> scanAll() {
    g_work.stop = false;
    g_work.count = 0;
    std::vector<Category> r;
    r.reserve(24);
    const RecordarRutas recordar;
    setSteps({L"Leer los discos", L"Lo que se rehace solo", L"Tus proyectos y archivos", L"Comprimidos ya extraídos", L"Archivos repetidos", L"Restos de programas"});
    stepBegin(0);
    G.ponerAlDia();
    G.quitando({});
    if (!I.hacer(fixedDrives())) return r;
    stepEnd(0, I.files.size(), 0);
    auto grupo = [&](const char* id, const char* icono, const wchar_t* nombre, const wstring& que, int nivel) -> Category& {
        r.push_back(Category());
        Category& c = r.back();
        c.id = id, c.icono = icono, c.name = nombre, c.desc = que, c.level = nivel;
        return c;
    };
    auto suma = [&](std::size_t desde) { std::uint64_t n = 0, b = 0; for (std::size_t i = desde; i < r.size(); ++i) n += r[i].count(), b += r[i].total(); return std::make_pair(n, b); };
    auto hecho = [&](std::size_t paso, std::size_t desde) { const auto s = suma(desde); stepEnd(paso, s.first, s.second); };

    stepBegin(1);
    addChildren(grupo("temporales", "clock", L"Temporales", L"Lo que dejan los programas al trabajar. Lo de los últimos 3 días no se toca.", LV_SAFE), P.temp, L"Temporal", DIAS_TEMPORAL);
    scanBrowsers(grupo("navegadores", "globe", L"Navegadores", L"Copias de páginas ya vistas. Contraseñas, historial, marcadores y sesiones se quedan.", LV_SAFE));
    scanAppCaches(grupo("aplicaciones", "app-window", L"Aplicaciones", L"Copias que cada aplicación vuelve a hacer. Tus cuentas y tus datos se quedan.", LV_SAFE));
    scanGraphics(grupo("graficos", "gamepad-2", L"Gráficos de juegos", L"Sombreadores ya preparados. Se rehacen solos al jugar.", LV_SAFE));
    scanDevCaches(grupo("desarrollo", "code", L"Paquetes de programación", L"Copias de paquetes ya instalados. Vuelven a bajarse si hacen falta.", LV_SAFE));
    scanWindows(grupo("windows", "layout-grid", L"Windows", actualizacionPendiente() ? L"Informes de errores y registros. Hay una actualización a medias, así que sus descargas no se tocan." : L"Actualizaciones ya instaladas, informes de errores y registros.", LV_SAFE));
    if (g_work.stop) return r;
    hecho(1, 0);

    stepBegin(2);
    std::size_t de = r.size();
    Category& proj = grupo("proyectos", "folder-tree", L"Proyectos", L"node_modules, entornos y compilaciones que se rehacen con un comando. Si algo de dentro está en Git, no sale.", LV_REVIEW);
    scanDevDownloads(grupo("modelos", "package", L"Modelos y dependencias", L"Modelos, navegadores de pruebas y dependencias. Vuelven a bajarse, pero tardan.", LV_REVIEW));
    scanOldWindows(grupo("anterior", "history", L"Windows anterior", L"Lo que guarda Windows para volver a la versión de antes.", LV_REVIEW));
    scanRecycle(grupo("papelera", "trash-2", L"Papelera", L"Lo que ya tiraste, aquí o en Windows.", LV_REVIEW));
    Category& large = grupo("grandes", "hard-drive", L"Archivos grandes", L"Tuyos, de " + fmtNum(g_set.largeMB) + L" MB o más. No salen vídeos, fotos ni audios, ni lo que hay en tus proyectos.", LV_PERSONAL);
    std::vector<DupCand> dups;
    std::vector<ArcCand> arcs;
    std::set<wstring> vistos;
    scanUserFiles(proj, large, dups, arcs);
    scanDownloads(grupo("descargas", "download", L"Descargas antiguas", L"Lo que lleva más de " + cuantos((std::uint64_t)g_set.downloadDays, L"día", L"días") + L" en Descargas, y los instaladores.", LV_PERSONAL), vistos);
    if (g_work.stop) return r;
    hecho(2, de);

    stepBegin(3);
    de = r.size();
    scanArchives(grupo("comprimidos", "file-archive", L"Comprimidos ya extraídos", L"Todo lo que llevan dentro está ya en una carpeta. Se va el comprimido y la carpeta se queda.", LV_REVIEW), arcs, vistos);
    hecho(3, de);
    if (g_work.stop) return r;
    // Lo que ya sale en un grupo no se repite en otro
    for (Category& c : r)
        if (c.id == "grandes" || c.id == "descargas") c.items.erase(std::remove_if(c.items.begin(), c.items.end(), [&](const Item& i) { return vistos.count(norm(i.path)) > 0; }), c.items.end());

    stepBegin(4);
    de = r.size();
    findDuplicates(grupo("repetidos", "copy", L"Archivos repetidos", L"Copias en Descargas, o con nombre de copia, iguales byte a byte a otro archivo. El otro se queda.", LV_PERSONAL), dups, vistos);
    for (const Item& i : r.back().items) vistos.insert(norm(i.path));
    for (Category& c : r)
        if (c.id == "grandes" || c.id == "descargas") c.items.erase(std::remove_if(c.items.begin(), c.items.end(), [&](const Item& i) { return vistos.count(norm(i.path)) > 0; }), c.items.end());
    for (const Category& c : r) if (c.id == "descargas") for (const Item& i : c.items) vistos.insert(norm(i.path));
    for (Category& c : r)
        if (c.id == "grandes") c.items.erase(std::remove_if(c.items.begin(), c.items.end(), [&](const Item& i) { return vistos.count(norm(i.path)) > 0; }), c.items.end());
    hecho(4, de);
    if (g_work.stop) return r;

    stepBegin(5);
    de = r.size();
    scanLeftovers(grupo("restos", "ghost", L"Restos de programas", L"Carpetas y entradas de programas que ya no están. Mira cada una: van a la Papelera.", LV_REVIEW));
    scanBrokenShortcuts(grupo("accesos", "link", L"Accesos rotos", L"Accesos directos que abrían algo que ya no existe.", LV_REVIEW));
    hecho(5, de);
    for (Category& c : r) {
        sortCat(c);
        for (const Item& i : c.items) if (i.isDir && i.blocked.empty()) I.marcar(i.path);
    }
    return r;
}
}  // namespace opt
