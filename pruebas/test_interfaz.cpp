// test_interfaz.cpp - Usa el programa como lo haria un lector de pantalla, con el ordenador inventado (--ejemplo): nada toca el disco.
//
//   test_interfaz.exe Optimizalis.exe carpeta_de_pruebas      abre una ventana un minuto, sin quitar el foco
#include "../lis/Lis.hpp"
#include "../src/App.hpp"

#include <oleacc.h>

#include <cstdio>

using namespace lis;

static int total = 0, fallos = 0;
static ULONGLONG g_desde = 0;
static void volcar();
#define COMPROBAR(c) (++total, (c) ? (void)std::printf("  bien %d (%.1f s)\n", __LINE__, (double)(GetTickCount64() - g_desde) / 1000) : (void)(++fallos, std::printf("FALLA linea %d: %s\n", __LINE__, #c), volcar()), (void)std::fflush(stdout))

static HWND g_v = NULL;

struct Visto { std::wstring nombre; int hijo; long estado; };

static std::vector<Visto> cosas(IAccessible** a) {
    std::vector<Visto> v;
    *a = NULL;
    if (FAILED(AccessibleObjectFromWindow(g_v, (DWORD)OBJID_CLIENT, __uuidof(IAccessible), (void**)a)) || !*a) return v;
    long n = 0;
    (*a)->get_accChildCount(&n);
    for (long i = 1; i <= n; ++i) {
        VARIANT h, e;
        VariantInit(&h), VariantInit(&e);
        h.vt = VT_I4, h.lVal = i;
        BSTR b = NULL;
        if ((*a)->get_accName(h, &b) != S_OK || !b) continue;
        (*a)->get_accState(h, &e);
        v.push_back({b, (int)i, e.vt == VT_I4 ? e.lVal : 0});
        SysFreeString(b);
    }
    return v;
}
static void volcar() {  // lo que hay en pantalla cuando algo falla
    IAccessible* a;
    int n = 0;
    for (const Visto& c : cosas(&a)) if (++n <= 45) std::printf("      %d %s\n", c.hijo, gui::aUtf8(c.nombre).substr(0, 90).c_str());
    if (a) a->Release();
}
static Visto buscar(const std::wstring& t, bool en = false) {
    IAccessible* a;
    Visto r = {L"", 0, 0};
    for (const Visto& c : cosas(&a)) if (!r.hijo && (en ? c.nombre.find(t) != std::wstring::npos : c.nombre.compare(0, t.size(), t) == 0)) r = c;
    if (a) a->Release();
    return r;
}
static bool hay(const std::wstring& t, bool en = true) { return buscar(t, en).hijo != 0; }
static bool marcada(const std::wstring& t) { return (buscar(t).estado & STATE_SYSTEM_CHECKED) != 0; }
static bool pulsar(const std::wstring& t, bool justo = false) {
    int i = 0;
    IAccessible* b;
    for (const Visto& c : cosas(&b)) if (!i && (justo ? c.nombre == t : c.nombre.compare(0, t.size(), t) == 0)) i = c.hijo;
    if (b) b->Release();
    IAccessible* a = NULL;
    if (!i || FAILED(AccessibleObjectFromWindow(g_v, (DWORD)OBJID_CLIENT, __uuidof(IAccessible), (void**)&a)) || !a) return false;
    VARIANT h;
    VariantInit(&h);
    h.vt = VT_I4, h.lVal = i;
    const bool r = SUCCEEDED(a->accDoDefaultAction(h));
    a->Release();
    Sleep(350);
    return r;
}
static void tecla(WPARAM t) { PostMessageW(g_v, WM_KEYDOWN, t, 0), Sleep(350); }
static void hacer(int accion, int dato = 0) { PostMessageW(g_v, accesible::WM_PULSAR, (WPARAM)accion, dato), Sleep(400); }
static void ir(int q) { hacer(A_SECCION, q); }
static std::wstring titulo() {
    wchar_t b[300] = L"";
    GetWindowTextW(g_v, b, 300);
    return b;
}
static bool escribir(int campo, const std::wstring& t, bool intro = false) {
    const HWND w = GetDlgItem(g_v, campo);
    for (int i = 0; i < 20 && !IsWindowVisible(w); ++i) Sleep(150);
    if (!w || !IsWindowVisible(w)) return false;
    SendMessageW(w, WM_SETTEXT, 0, (LPARAM)t.c_str());
    SendMessageW(g_v, WM_COMMAND, MAKEWPARAM(campo, EN_CHANGE), (LPARAM)w);
    if (intro) PostMessageW(w, WM_KEYDOWN, VK_RETURN, 0);
    Sleep(600);
    return true;
}
static BOOL CALLBACK mia(HWND w, LPARAM pid) {
    DWORD p = 0;
    wchar_t c[80] = L"";
    GetWindowThreadProcessId(w, &p);
    GetClassNameW(w, c, 80);
    if (p == (DWORD)pid && std::wcsncmp(c, L"LisOptimizalis", 14) == 0 && IsWindowVisible(w)) g_v = w;
    return !g_v;
}
// Lo que gasta el programa quieto en una seccion, en milesimas de un nucleo
static int gasta(HANDLE p, int seccion) {
    ir(seccion);
    Sleep(1000);
    const auto cpu = [p] {
        FILETIME a, b, k, u;
        GetProcessTimes(p, &a, &b, &k, &u);
        return ((ULONGLONG)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime);
    };
    const ULONGLONG antes = cpu(), t = GetTickCount64();
    Sleep(1500);
    return (int)((cpu() - antes) / 10 / (GetTickCount64() - t));
}

int main(int n, char** v) {
    if (n < 3) return 2;
    CoInitialize(NULL);
    g_desde = GetTickCount64();
    SetProcessDPIAware();
    CreateDirectoryW(gui::aW(v[2]).c_str(), NULL);
    std::wstring l = L"\"" + gui::aW(v[1]) + L"\" --ejemplo --datos \"" + gui::aW(v[2]) + L"\"";
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si), si.dwFlags = STARTF_USESHOWWINDOW, si.wShowWindow = SW_SHOWNOACTIVATE;
    COMPROBAR(CreateProcessW(NULL, &l[0], NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
    for (int i = 0; i < 300 && !g_v; ++i) EnumWindows(mia, (LPARAM)pi.dwProcessId), Sleep(100);
    COMPROBAR(g_v != NULL);
    if (!g_v) return 1;
    Sleep(800);

    // Inicio dice cuanto sobra, y cada seccion se abre con su nombre
    COMPROBAR(hay(L"Sobran ") && hay(L"Liberar ") && hay(L"Elegir a mano"));
    const std::pair<int, const wchar_t*> S[] = {{S_LIMPIEZA, L"Limpieza"}, {S_ESPACIO, L"Espacio"}, {S_BUSCAR, L"Buscar"}, {S_PROGRAMAS, L"Programas"}, {S_EQUIPO, L"Puesta a punto"}, {S_PROTEGIDO, L"Protegido"}, {S_HISTORIAL, L"Historial"}, {S_AJUSTES, L"Ajustes"}, {S_INICIO, L"Inicio"}};
    int mal = 0;
    for (const auto& q : S) if (ir(q.first), titulo().find(q.second) != 0) ++mal, std::printf("      %s\n", gui::aUtf8(titulo()).c_str());
    COMPROBAR(mal == 0);

    // Limpieza: solo viene marcado lo que se rehace solo; quitar y poner marcas
    ir(S_LIMPIEZA);
    COMPROBAR(marcada(L"Marcar Windows") && marcada(L"Marcar Temporales") && !marcada(L"Marcar Proyectos") && !marcada(L"Marcar Archivos grandes") && !marcada(L"Marcar Papelera"));
    COMPROBAR(pulsar(L"Marcar Temporales") && !marcada(L"Marcar Temporales") && pulsar(L"Marcar Temporales") && marcada(L"Marcar Temporales"));
    COMPROBAR(pulsar(L"Quitar marcas") && !marcada(L"Marcar Windows") && !hay(L"Liberar ", false));
    COMPROBAR(pulsar(L"Archivos grandes,") && titulo().find(L"Archivos grandes") == 0);
    COMPROBAR(hay(L"No se borra: Es el disco de una máquina virtual"));
    pulsar(L"Linux de pruebas.vdi");  // lo protegido no se deja marcar
    COMPROBAR(!marcada(L"Linux de pruebas.vdi") && !hay(L"cosa marcada"));
    COMPROBAR(pulsar(L"mapas-topograficos.zip") && marcada(L"mapas-topograficos.zip") && hay(L"1 cosa marcada"));

    // Confirmar: dice que va a la Papelera, tapa lo de debajo y se puede cancelar
    COMPROBAR(pulsar(L"Liberar ") && hay(L"A la Papelera") && hay(L"Lo puedes recuperar") && hay(L"Cancelar"));
    COMPROBAR(!hay(L"Ajustes", false) && !hay(L"Marcar todo"));
    tecla(VK_ESCAPE);
    COMPROBAR(!hay(L"Cancelar") && marcada(L"mapas-topograficos.zip"));
    COMPROBAR(pulsar(L"Liberar ") && pulsar(L"Mandar a la Papelera"));
    for (int i = 0; i < 30 && !hay(L"Hecho", false); ++i) Sleep(200);
    COMPROBAR(hay(L"está en la Papelera") && pulsar(L"Hecho") && !hay(L"mapas-topograficos.zip"));
    tecla(VK_ESCAPE);
    COMPROBAR(titulo().find(L"Limpieza") == 0);

    // Filtrar y marcar todo lo que se ve
    COMPROBAR(pulsar(L"Temporales,") && escribir(C_FILTRO, L"df1") && hay(L"~df11.tmp") && !hay(L"~df02.tmp") && !hay(L"exportado"));
    COMPROBAR(pulsar(L"Marcar todo") && hay(L"10 cosas marcadas") && pulsar(L"Marcar todo") && !hay(L"cosas marcadas"));
    tecla(VK_ESCAPE);

    // Lo que se rehace solo, de una vez desde Inicio
    ir(S_INICIO);
    COMPROBAR(pulsar(L"Liberar ") && hay(L"Se borra: ") && hay(L"No pasa por la Papelera") && pulsar(L"Liberar", true));
    for (int i = 0; i < 40 && !hay(L"Hecho", false); ++i) Sleep(200);
    COMPROBAR(hay(L"más libres") && hay(L"Antes tenías ") && pulsar(L"Hecho") && hay(L"Está limpio"));

    // El mapa: entrar en una carpeta, sus archivos y volver
    ir(S_ESPACIO);
    COMPROBAR(hay(L"Windows (C:)") && pulsar(L"Juegos,") && hay(L"Juegos") && hay(L"Valle de Bruma, ") && hay(L"Los archivos más grandes de aquí"));
    COMPROBAR(pulsar(L"Ir a Windows (C:)") && hay(L"Usuarios, "));
    COMPROBAR(pulsar(L"Juegos,"));
    tecla(VK_BACK);
    COMPROBAR(hay(L"Usuarios, "));

    // Buscar
    ir(S_BUSCAR);
    COMPROBAR(escribir(C_BUSCAR, L"contrato alquiler") && hay(L"Contrato de alquiler.pdf") && hay(L"1 resultado"));
    COMPROBAR(escribir(C_BUSCAR, L"cadiz") && hay(L"Verano en Cádiz"));  // sin tildes
    COMPROBAR(escribir(C_BUSCAR, L"*.pdf en:descargas") && hay(L"entradas concierto.pdf") && !hay(L"factura"));
    COMPROBAR(escribir(C_BUSCAR, L"trabajo -copia") && hay(L"Trabajo final.docx") && !hay(L"(copia)"));
    COMPROBAR(escribir(C_BUSCAR, L"zzzzz") && hay(L"Nada con eso"));
    COMPROBAR(escribir(C_BUSCAR, L"") && hay(L"Prueba con") && pulsar(L"Lo que ocupa más de 1 GB") && hay(L"imagen-del-sistema.iso"));

    // Programas, puesta a punto, protegido e historial
    ir(S_PROGRAMAS);
    COMPROBAR(escribir(C_PROGRAMA, L"krita") && hay(L"Desinstalar Krita") && !hay(L"Desinstalar Blender") && pulsar(L"Desinstalar Krita") && hay(L"Solo ver qué tiene"));
    tecla(VK_ESCAPE);
    COMPROBAR(!hay(L"Solo ver qué tiene") && escribir(C_PROGRAMA, L""));
    ir(S_EQUIPO);
    COMPROBAR(hay(L"Una actualización espera") && pulsar(L"Al encender") && marcada(L"Discord al encender") && pulsar(L"Discord al encender") && !marcada(L"Discord al encender") && pulsar(L"Discord al encender") && marcada(L"Discord al encender"));
    COMPROBAR(hay(L"Protege tu ordenador") || !hay(L"Seguridad de Windows al encender"));  // lo de seguridad no tiene interruptor
    COMPROBAR(pulsar(L"Memoria") && hay(L" de 16 GB"));
    ir(S_PROTEGIDO);
    COMPROBAR(escribir(C_RUTA, L"C:\\Windows\\System32", true) && hay(L"No, está protegido"));
    COMPROBAR(pulsar(L"Dejar de proteger Piso") && !hay(L"Dejar de proteger"));
    ir(S_HISTORIAL);
    COMPROBAR(hay(L"liberados en ") && hay(L"Recuperar", false) && pulsar(L"Lo que no se tocó") && hay(L"sesion-abierta") && !hay(L"copia-del-movil"));

    // Los apartados de Ajustes y el tema
    for (int i = 0; i < 4; ++i) hacer(A_AJUSTES_EN, i);
    ir(S_AJUSTES);
    COMPROBAR(hay(L"Abrir carpeta") && pulsar(L"Aspecto") && hay(L"Plano, ") && pulsar(L"Plano, ") && (buscar(L"Plano, ").estado & (STATE_SYSTEM_SELECTED | STATE_SYSTEM_CHECKED)));

    // Quieto no gasta
    int mucho = 0;
    for (int q : {S_INICIO, S_LIMPIEZA, S_ESPACIO, S_BUSCAR, S_PROGRAMAS, S_EQUIPO, S_HISTORIAL}) {
        const int g = gasta(pi.hProcess, q);
        if (g > 60) std::printf("      la seccion %d gasta %d milesimas\n", q, g), ++mucho;
    }
    COMPROBAR(mucho == 0);

    PostMessageW(g_v, WM_CLOSE, 0, 0);
    const bool bien = WaitForSingleObject(pi.hProcess, 8000) == WAIT_OBJECT_0;
    if (!bien) TerminateProcess(pi.hProcess, 1);
    COMPROBAR(bien);
    std::printf("interfaz: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos ? 1 : 0;
}
