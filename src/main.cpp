// main.cpp - Arranque, preferencias, hilos y lo que pasa cada segundo.
#include "App.hpp"

#include "../lis/Json.hpp"
#include "../lis/Rutas.hpp"

#include <commctrl.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>

using namespace lis;

namespace {
const UINT WM_LUEGO = WM_APP + 60;     // lParam: una std::function<void()>* que se ejecuta aqui
const UINT_PTR T_TRABAJO = 71, T_REGLA = 72, T_BUSCAR = 73;

std::string leerTodo(const std::wstring& p) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return "";
    std::string t((std::size_t)GetFileSize(h, NULL), '\0');
    DWORD n = 0;
    if (!t.empty()) ReadFile(h, &t[0], (DWORD)t.size(), &n, NULL);
    CloseHandle(h);
    t.resize(n);
    return t;
}
}  // namespace

// -------------------------------------------------------------- preferencias
void App::leerPreferencias() {
    std::string error;
    js::Valor v;
    const std::string t = leerTodo(opt::join(opt::P.datos, L"ajustes.json"));
    if (!t.empty() && js::Valor::parsear(t, v, error)) {
        const js::Valor& c = v;
        p.estilo = std::max(0, std::min(numEstilos() - 1, c["estilo"].comoEntero(p.estilo)));
        p.texto = std::max(90, std::min(130, c["texto"].comoEntero(100)));
        p.animaciones = c["animaciones"].comoBool(true);
        p.alAbrir = c["alAbrir"].comoBool(false);
        opt::g_set.largeMB = (std::uint64_t)std::max(50, std::min(20000, c["grandesMB"].comoEntero(500)));
        opt::g_set.dupMinMB = (std::uint64_t)std::max(1, std::min(1000, c["repetidosMB"].comoEntero(1)));
        opt::g_set.downloadDays = std::max(14, std::min(3650, c["descargasDias"].comoEntero(60)));
        opt::g_set.leftoverDays = std::max(30, std::min(3650, c["restosDias"].comoEntero(60)));
        opt::g_set.binDays = std::max(7, std::min(365, c["papeleraDias"].comoEntero(30)));
        for (std::size_t i = 0; i < c["protegidas"].tam(); ++i) p.protegidas.push_back(gui::aW(c["protegidas"][i].comoCadena()));
        for (int i = 0; i < 5; ++i) p.ventana[i] = c["ventana"][(std::size_t)i].comoEntero(0);
    } else {  // de la version 2: los mismos numeros
        const std::wstring ini = opt::join(opt::P.exeDir, L"ajustes.ini");
        if (opt::exists(ini)) {
            const auto n = [&](const wchar_t* k, int d, int a, int b) { return std::max(a, std::min(b, (int)GetPrivateProfileIntW(L"Optimizalis", k, d, ini.c_str()))); };
            opt::g_set.largeMB = (std::uint64_t)n(L"ArchivosGrandesMB", 500, 50, 20000);
            opt::g_set.dupMinMB = (std::uint64_t)n(L"DuplicadosMinMB", 1, 1, 1000);
            opt::g_set.downloadDays = n(L"DiasDescargas", 60, 14, 3650);
            opt::g_set.leftoverDays = n(L"DiasRestos", 60, 30, 3650);
            p.animaciones = n(L"Animaciones", 1, 0, 1) != 0;
        }
    }
    opt::G.tuyas(p.protegidas);
}

void App::guardarPreferencias() {
    if (ejemplo || !capturaEn.empty()) return;
    js::Valor v = js::Valor::objeto(), g = js::Valor::array(), w = js::Valor::array();
    v["estilo"] = p.estilo;
    v["texto"] = p.texto;
    v["animaciones"] = p.animaciones;
    v["alAbrir"] = p.alAbrir;
    v["grandesMB"] = (int)opt::g_set.largeMB;
    v["repetidosMB"] = (int)opt::g_set.dupMinMB;
    v["descargasDias"] = opt::g_set.downloadDays;
    v["restosDias"] = opt::g_set.leftoverDays;
    v["papeleraDias"] = opt::g_set.binDays;
    for (const std::wstring& q : p.protegidas) g.agregar(gui::aUtf8(q));
    for (int i = 0; i < 5; ++i) w.agregar(p.ventana[i]);
    v["protegidas"] = g;
    v["ventana"] = w;
    CreateDirectoryW(opt::P.datos.c_str(), NULL);
    const std::wstring en = opt::join(opt::P.datos, L"ajustes.json"), tmp = en + L".nuevo";
    const std::string t = v.volcar();
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD n = 0;
    const bool bien = WriteFile(h, t.data(), (DWORD)t.size(), &n, NULL) && n == t.size();
    CloseHandle(h);
    if (bien) MoveFileExW(tmp.c_str(), en.c_str(), MOVEFILE_REPLACE_EXISTING);
}

// --------------------------------------------------------------------- hilos
void App::enHilo(Trabajo t, std::function<void()> haz, std::function<void()> luego) {
    if (trabajo != T_NADA) return;
    if (hilo.joinable()) hilo.join();
    trabajo = t;
    trabajoDesde = GetTickCount64();
    opt::g_work.stop = false;
    SetTimer(s.ventana, T_TRABAJO, 120, NULL);
    const HWND w = s.ventana;
    hilo = std::thread([this, w, haz, luego] {
        haz();
        PostMessageW(w, WM_LUEGO, 0, (LPARAM) new std::function<void()>([this, luego] {
            trabajo = T_NADA;
            KillTimer(s.ventana, T_TRABAJO);
            luego();
            repintar(&s);
        }));
    });
}

void App::aparte(std::function<void()> haz, std::function<void()> luego) {
    for (std::size_t i = apartes.size(); i-- > 0;)
        if (*apartes[i].second) {
            apartes[i].first.join();
            apartes.erase(apartes.begin() + (std::ptrdiff_t)i);
        }
    const HWND w = s.ventana;
    const auto hecho = std::make_shared<bool>(false);
    apartes.push_back({std::thread([this, w, haz, luego, hecho] {
        haz();
        PostMessageW(w, WM_LUEGO, 0, (LPARAM) new std::function<void()>([this, luego, hecho] {
            *hecho = true;
            luego();
            repintar(&s);
        }));
    }), hecho});
}

bool App::mensaje(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_LUEGO) {
        std::unique_ptr<std::function<void()>> f((std::function<void()>*)lp);
        (*f)();
        return true;
    }
    if (msg == WM_TIMER && wp == T_TRABAJO) return repintar(&s), true;
    if (msg == WM_TIMER && wp == T_REGLA) {
        if (GetTickCount64() - reglaEn > 460) KillTimer(s.ventana, T_REGLA);
        return repintar(&s), true;
    }
    if (msg == WM_TIMER && wp == T_BUSCAR) {
        KillTimer(s.ventana, T_BUSCAR);
        return lanzarBusqueda(), true;
    }
    return false;
}

void App::segundo() {
    if (!capturaEn.empty()) return pasoCaptura();
}

// ---------------------------------------------------------------------- vida
std::vector<ItemLado> App::lado() const {
    return {{S_INICIO, L"Inicio", "gauge", false},
            {S_LIMPIEZA, L"Limpieza", "eraser", false},
            {S_ESPACIO, L"Espacio", "layout-dashboard", false},
            {S_BUSCAR, L"Buscar", "search", false},
            {S_PROGRAMAS, L"Programas", "app-window", false, true},
            {S_EQUIPO, L"Puesta a punto", "sliders-horizontal", false},
            {S_PROTEGIDO, L"Protegido", "shield-check", false, true},
            {S_HISTORIAL, L"Historial", "history", false},
            {S_AJUSTES, L"Ajustes", "settings", true}};
}

std::wstring App::nombreDe(int seccion) const {
    if (seccion != S_DETALLE) return L"";
    return grupo == -2 ? L"Restos de " + restosDe : grupo >= 0 && grupo < (int)grupos.size() ? grupos[(std::size_t)grupo].name : L"";
}

void App::crear() {
    crearCampo(&s, C_BUSCAR, false, L"informe >10mb tipo:documento", L"Buscar un archivo o una carpeta en todo el ordenador", 200);
    crearCampo(&s, C_FILTRO, false, L"Filtrar por nombre o carpeta", L"Filtrar esta lista", 100);
    crearCampo(&s, C_PROGRAMA, false, L"Busca un programa", L"Buscar entre los programas instalados", 80);
    crearCampo(&s, C_RUTA, false, L"C:\\Windows\\System32", L"La ruta que quieres comprobar", 1000);
}

void App::seccionCambiada() {
    cerrarCapa();
    if (s.seccion != S_DETALLE) ponerTexto(&s, C_FILTRO, L"");
    if (s.seccion == S_EQUIPO && !equipoVisto) leerEquipo();
    if (s.seccion == S_PROGRAMAS && !programasVistos) leerProgramas();
    if (s.seccion == S_HISTORIAL) leerHistorial();
    if (s.seccion == S_BUSCAR && capturaEn.empty()) {
        repintar(&s);
        UpdateWindow(s.ventana);
        SetFocus(campo(&s, C_BUSCAR));
    }
}

void App::apariencia() { ponerEstiloDeSerie(p.estilo, p.texto, p.animaciones); }

bool App::cerrar() {
    if (trabajo == T_BORRAR && !gui::preguntar(s.ventana, L"Se está liberando espacio. Si cierras ahora, para en lo que esté haciendo y lo demás se queda como estaba. ¿Cerrar?")) return false;
    opt::g_work.stop = true;
    if (hilo.joinable()) hilo.join();
    for (auto& q : apartes) if (q.first.joinable()) q.first.join();
    MSG m;  // lo que dejaron pendiente los hilos ya no hace falta
    while (PeekMessageW(&m, s.ventana, WM_LUEGO, WM_LUEGO, PM_REMOVE)) delete (std::function<void()>*)m.lParam;
    return true;
}

void App::colocacion(const WINDOWPLACEMENT& q) {
    int* v = p.ventana;
    v[0] = q.rcNormalPosition.left, v[1] = q.rcNormalPosition.top, v[2] = q.rcNormalPosition.right, v[3] = q.rcNormalPosition.bottom;
    v[4] = q.showCmd == SW_SHOWMAXIMIZED;
    guardarPreferencias();
}

bool App::marca(HDC dc, RECT r) {  // el mismo icono del .exe
    const int n = r.right - r.left;
    static HICON h = NULL;
    static int de = 0;
    if (de != n) {
        if (h) DestroyIcon(h);
        h = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1), IMAGE_ICON, n, n, LR_DEFAULTCOLOR);
        de = n;
    }
    return h && DrawIconEx(dc, r.left, r.top, h, n, n, 0, NULL, DI_NORMAL);
}

// Algo soltado en la ventana: se dice si se podria borrar
void App::soltar(const std::vector<std::wstring>& rutas) {
    if (rutas.empty()) return;
    irA(&s, S_PROTEGIDO);
    ponerTexto(&s, C_RUTA, rutas[0]);
    comprobarRuta(rutas[0]);
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int mostrar) {
    if (HMODULE u = GetModuleHandleW(L"user32.dll")) {  // nitido en pantallas con escala
        typedef BOOL(WINAPI * F)();
        if (F f = (F)(void*)GetProcAddress(u, "SetProcessDPIAware")) f();
    }
    OleInitialize(NULL);
    INITCOMMONCONTROLSEX ic = {sizeof(ic), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&ic);
    Gdiplus::GdiplusStartupInput gi;
    ULONG_PTR gt = 0;
    Gdiplus::GdiplusStartup(&gt, &gi, NULL);
    gui::nombrePrograma() = L"Optimizalis";
    cargarLetra(10);

    static App app;
    opt::rutasDelEquipo();
    opt::P.datos = opt::join(opt::P.exeDir, L"datos");
    int n = 0, estilo = -1, letra = 0, tw = 0, th = 0;
    bool analizar = false;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &n);
    for (int i = 1; i < n; ++i) {
        const std::wstring a = args[i];
        if (a == L"--datos" && i + 1 < n) {
            wchar_t b[2048];
            if (GetFullPathNameW(args[++i], 2048, b, NULL)) opt::P.datos = opt::stripSlash(b);
        } else if (a == L"--ejemplo") app.ejemplo = true;
        else if (a == L"--analizar") analizar = true;
        else if (a == L"--contraste") gui::forzarContraste(true);
        else if (a == L"--captura" && i + 1 < n) app.capturaEn = args[++i], app.ejemplo = true;
        else if (a == L"--vistas" && i + 1 < n) app.capturaVistas = args[++i];
        else if (a == L"--estilo" && i + 1 < n) estilo = _wtoi(args[++i]);
        else if (a == L"--letra" && i + 1 < n) letra = _wtoi(args[++i]);
        else if (a == L"--tamano" && i + 1 < n) swscanf(args[++i], L"%dx%d", &tw, &th);
    }
    LocalFree(args);

    unsigned long long h = 1469598103934665603ULL;
    for (const wchar_t c : opt::norm(opt::P.datos) + (app.ejemplo ? L"|ejemplo" : L"")) h = (h ^ (unsigned)c) * 1099511628211ULL;
    const std::wstring clase = L"LisOptimizalis" + std::to_wstring(h);
    const HANDLE unico = CreateMutexW(NULL, TRUE, clase.c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS && !app.ejemplo) {
        for (int i = 0; i < 12; ++i) {  // al reabrirse como administrador, la de antes tarda un momento en cerrarse
            const HWND w = FindWindowW(clase.c_str(), NULL);
            if (w) {
                if (IsIconic(w)) ShowWindow(w, SW_RESTORE);
                SetForegroundWindow(w);
                return 0;
            }
            Sleep(150);
        }
    }

    if (!app.ejemplo) {  // el historial de la version 2 se copia; el suyo se queda donde estaba
        CreateDirectoryW(opt::P.datos.c_str(), NULL);
        const std::wstring antes = opt::join(opt::P.exeDir, L"registro_eliminaciones.txt");
        if (!opt::exists(opt::logPath()) && opt::norm(opt::P.datos) == opt::norm(opt::join(opt::P.exeDir, L"datos")) && opt::exists(antes)) CopyFileW(antes.c_str(), opt::logPath().c_str(), TRUE);
    }
    opt::G.init();
    if (!app.ejemplo) app.leerPreferencias();
    if (estilo >= 0) app.p.estilo = std::min(estilo, numEstilos() - 1);
    if (letra) app.p.texto = letra;
    app.apariencia();

    WINDOWPLACEMENT q;
    ZeroMemory(&q, sizeof(q));
    const int* v = app.p.ventana;
    q.rcNormalPosition = {v[0], v[1], v[2], v[3]};
    q.showCmd = v[4] ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    bool puesta = v[2] > v[0] && v[3] > v[1];
    if (!app.capturaEn.empty()) {
        q.rcNormalPosition = {0, 0, tw ? tw : 1240, th ? th : 800};
        q.showCmd = mostrar = SW_HIDE;
        puesta = true;
    }
    if (!abrirVentana(&app.s, &app, clase.c_str(), 1, puesta ? &q : NULL, mostrar)) return 1;
    app.s.comandosEjemplo = L"Busca un programa, un grupo o qué quieres hacer";
    app.s.comandosMas = L"Para archivos y carpetas, usa Buscar";
    if (app.ejemplo) app.ponerEjemplo();
    else {
        app.discos = opt::drives();
        app.leerHistorial();
        app.leerEquipo();
        if (analizar || app.p.alAbrir) app.analizar();
    }

    const BYTE C = FCONTROL | FVIRTKEY;
    ACCEL a[] = {
        {C, 'F', (WORD)A_COMANDOS}, {C, 'T', (WORD)A_MODO}, {FVIRTKEY, VK_F5, (WORD)A_ANALIZAR}, {C, VK_RETURN, (WORD)A_LIBERAR}, {C, VK_OEM_PLUS, (WORD)A_TEXTO_MAS},
        {C, VK_ADD, (WORD)A_TEXTO_MAS}, {C, VK_OEM_MINUS, (WORD)A_TEXTO_MENOS}, {C, VK_SUBTRACT, (WORD)A_TEXTO_MENOS}, {C, '0', (WORD)A_TEXTO_NORMAL},
        {C, '1', 900}, {C, '2', 901}, {C, '3', 902}, {C, '4', 903}, {C, '5', 904}, {C, '6', 905}, {C, '7', 906}, {C, '8', 907}, {C, '9', 908},
    };
    const HACCEL atajos = CreateAcceleratorTableW(a, (int)(sizeof(a) / sizeof(a[0])));
    const int r = bucle(&app.s, atajos);
    Gdiplus::GdiplusShutdown(gt);
    if (unico) CloseHandle(unico);
    OleUninitialize();
    return r;
}
