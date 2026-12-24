// Puesta.cpp - Lo que frena el ordenador. Nada de trucos: solo ajustes que Windows ofrece y que se pueden deshacer.
#include "Puesta.hpp"

#include "Analisis.hpp"
#include "Registro.hpp"

#include <winioctl.h>
#include <powrprof.h>
#include <psapi.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <wbemidl.h>
#include <winver.h>

#include <algorithm>
#include <cwctype>
#include <map>
#include <set>

namespace opt {
namespace {
const wchar_t* APROBADOS = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\";

// 2 y 6 en el primer byte: encendido. 3 y 7: apagado
bool encendido(HKEY hive, const wstring& clave, const wstring& valor) {
    HKEY h;
    bool si = true;
    if (RegOpenKeyExW(hive, clave.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &h) != ERROR_SUCCESS) return true;
    BYTE b[64] = {};
    DWORD n = sizeof(b), t = 0;
    if (RegQueryValueExW(h, valor.c_str(), nullptr, &t, b, &n) == ERROR_SUCCESS && n) si = !(b[0] & 1);
    RegCloseKey(h);
    return si;
}
// Un programa de Windows con permiso de administrador; se espera a que acabe
bool elevado(const wstring& exe, const wstring& args, DWORD espera, bool ventana, wstring& dicho) {
    SHELLEXECUTEINFOW s;
    ZeroMemory(&s, sizeof(s));
    s.cbSize = sizeof(s);
    s.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    s.lpVerb = g_admin ? L"open" : L"runas";
    s.lpFile = exe.c_str();
    s.lpParameters = args.c_str();
    s.nShow = ventana ? SW_SHOWNORMAL : SW_HIDE;
    if (!ShellExecuteExW(&s) || !s.hProcess) { dicho = L"Hace falta permiso de administrador"; return false; }
    DWORD c = 0;
    if (espera) {
        WaitForSingleObject(s.hProcess, espera);
        GetExitCodeProcess(s.hProcess, &c);
    }
    CloseHandle(s.hProcess);
    if (c) dicho = L"Windows no ha podido hacerlo";
    return c == 0;
}
wstring enWindows(const wchar_t* exe) { return join(P.windir, wstring(L"System32\\") + exe); }

// Los discos fisicos, segun Windows: nombre, tipo (3 HDD, 4 SSD) y salud (0 bien)
struct Fisico { wstring nombre; int tipo = 0, salud = 0; };
std::vector<Fisico> fisicos() {
    std::vector<Fisico> r;
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWbemLocator* l = nullptr;
    IWbemServices* s = nullptr;
    IEnumWbemClassObject* e = nullptr;
    const CLSID clase = {0x4590f811, 0x1d3a, 0x11d0, {0x89, 0x1f, 0x00, 0xaa, 0x00, 0x4b, 0x2e, 0x24}};
    const IID quien = {0xdc12a687, 0x737f, 0x11cf, {0x88, 0x4d, 0x00, 0xaa, 0x00, 0x4b, 0x2e, 0x24}};
    BSTR donde = SysAllocString(L"ROOT\\Microsoft\\Windows\\Storage"), wql = SysAllocString(L"WQL"), que = SysAllocString(L"SELECT FriendlyName, MediaType, HealthStatus FROM MSFT_PhysicalDisk");
    if (SUCCEEDED(CoCreateInstance(clase, nullptr, CLSCTX_INPROC_SERVER, quien, (void**)&l)) && SUCCEEDED(l->ConnectServer(donde, nullptr, nullptr, nullptr, 0, nullptr, nullptr, &s))) {
        CoSetProxyBlanket(s, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);
        if (SUCCEEDED(s->ExecQuery(wql, que, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &e))) {
            IWbemClassObject* o = nullptr;
            ULONG n = 0;
            while (e->Next(5000, 1, &o, &n) == S_OK && n) {
                Fisico f;
                VARIANT v;
                VariantInit(&v);
                if (SUCCEEDED(o->Get(L"FriendlyName", 0, &v, nullptr, nullptr)) && v.vt == VT_BSTR) f.nombre = v.bstrVal;
                VariantClear(&v);
                if (SUCCEEDED(o->Get(L"MediaType", 0, &v, nullptr, nullptr)) && v.vt == VT_I4) f.tipo = v.lVal;
                VariantClear(&v);
                if (SUCCEEDED(o->Get(L"HealthStatus", 0, &v, nullptr, nullptr)) && v.vt == VT_I4) f.salud = v.lVal;
                VariantClear(&v);
                o->Release();
                r.push_back(f);
            }
            e->Release();
        }
    }
    if (s) s->Release();
    if (l) l->Release();
    SysFreeString(donde), SysFreeString(wql), SysFreeString(que);
    if (SUCCEEDED(com)) CoUninitialize();
    return r;
}
const GUID EQUILIBRADO = {0x381b4222, 0xf694, 0x41f0, {0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e}};
const GUID AHORRO = {0xa1841308, 0x3541, 0x4fab, {0xbc, 0x81, 0xf7, 0x15, 0x56, 0xf2, 0x0b, 0x4a}};
wstring planActual(GUID& g) {
    GUID* p = nullptr;
    wstring r;
    if (PowerGetActiveScheme(nullptr, &p) != ERROR_SUCCESS || !p) return r;
    g = *p;
    BYTE b[1024];
    DWORD n = sizeof(b);
    if (PowerReadFriendlyName(nullptr, p, nullptr, nullptr, b, &n) == ERROR_SUCCESS) r = (const wchar_t*)b;
    LocalFree(p);
    return r;
}
}  // namespace

wstring nombreDeExe(const wstring& exe, wstring* empresa) {
    static std::map<wstring, std::pair<wstring, wstring>> sabidos;
    static std::mutex mx;
    std::lock_guard<std::mutex> l(mx);
    const wstring k = norm(exe);
    if (!sabidos.count(k)) {
        std::pair<wstring, wstring> r;
        DWORD x = 0;
        const DWORD n = GetFileVersionInfoSizeW(exe.c_str(), &x);
        std::vector<BYTE> b(n + 1);
        if (n && GetFileVersionInfoW(exe.c_str(), 0, n, b.data())) {
            struct { WORD idioma, pagina; }* t = nullptr;
            UINT c = 0;
            if (VerQueryValueW(b.data(), L"\\VarFileInfo\\Translation", (void**)&t, &c) && c >= 4)
                for (int i = 0; i < 2; ++i) {
                    wchar_t q[80];
                    swprintf(q, 80, L"\\StringFileInfo\\%04x%04x\\%ls", t->idioma, t->pagina, i ? L"CompanyName" : L"FileDescription");
                    wchar_t* v = nullptr;
                    if (VerQueryValueW(b.data(), q, (void**)&v, &c) && c) (i ? r.second : r.first) = trim(v);
                }
        }
        sabidos[k] = r;
    }
    if (empresa) *empresa = sabidos[k].second;
    return sabidos[k].first;
}

std::vector<Proceso> procesos() {
    std::map<wstring, Proceso> m;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return {};
    PROCESSENTRY32W e;
    ZeroMemory(&e, sizeof(e));
    e.dwSize = sizeof(e);
    std::vector<wchar_t> b(32768);
    if (Process32FirstW(s, &e)) do {
            HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
            if (!h) continue;
            DWORD n = (DWORD)b.size();
            PROCESS_MEMORY_COUNTERS_EX c;
            ZeroMemory(&c, sizeof(c));
            if (QueryFullProcessImageNameW(h, 0, b.data(), &n) && n && GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS*)&c, sizeof(c))) {
                const wstring exe(b.data(), n);
                Proceso& p = m[norm(exe)];
                p.exe = exe;
                p.cuantos++;
                p.bytes += c.WorkingSetSize;
            }
            CloseHandle(h);
        } while (Process32NextW(s, &e));
    CloseHandle(s);
    std::vector<Proceso> v;
    for (auto& q : m) v.push_back(q.second);
    std::sort(v.begin(), v.end(), [](const Proceso& a, const Proceso& b_) { return a.bytes > b_.bytes; });
    for (std::size_t i = 0; i < v.size() && i < 40; ++i) {
        v[i].nombre = nombreDeExe(v[i].exe);
        if (v[i].nombre.empty() || v[i].nombre.size() > 46) v[i].nombre = nameOf(v[i].exe);
    }
    return v;
}
Memoria memoria() {
    MEMORYSTATUSEX m;
    m.dwLength = sizeof(m);
    GlobalMemoryStatusEx(&m);
    Memoria r;
    r.total = m.ullTotalPhys, r.libre = m.ullAvailPhys;
    return r;
}
std::vector<DriveInfo> drives() {
    std::vector<DriveInfo> v;
    for (auto& d : fixedDrives()) {
        ULARGE_INTEGER a, t, l;
        if (!GetDiskFreeSpaceExW(d.c_str(), &a, &t, &l) || !t.QuadPart) continue;
        DriveInfo i;
        i.root = d, i.total = t.QuadPart, i.freeB = l.QuadPart;
        wchar_t n[128] = L"";
        GetVolumeInformationW(d.c_str(), n, 128, nullptr, nullptr, nullptr, nullptr, 0);
        i.nombre = n;
        v.push_back(i);
    }
    return v;
}

bool esDeSeguridad(const wstring& nombre, const wstring& exe, const wstring& empresa) {
    const wstring t = lower(nombre + L" " + nameOf(exe) + L" " + empresa);
    for (const wchar_t* q : {L"securityhealth", L"windows defender", L"antivirus", L"avast", L"avg ", L"eset", L"kaspersky", L"bitdefender", L"malwarebytes", L"norton", L"mcafee", L"sophos", L"f-secure", L"trend micro",
                             L"rtkaud", L"realtek", L"synaptics", L"syntp", L"etdctrl", L"elan ", L"ctfmon", L"nahimic", L"waves", L"dolby"})
        if (contains(t, q)) return true;
    return !P.windir.empty() && !exe.empty() && inside(norm(exe), norm(P.windir));
}

std::vector<Arranque> arranques() {
    std::vector<Arranque> v;
    std::map<wstring, std::uint64_t> usa;
    for (const Proceso& p : procesos()) usa[norm(p.exe)] = p.bytes;
    auto pon = [&](Arranque a) {
        a.existe = a.exe.empty() || a.exe.find(L'\\') == wstring::npos || exists(a.exe);
        const wstring d = a.exe.empty() ? L"" : nombreDeExe(a.exe, &a.empresa);
        if (a.nombre.empty() || a.nombre.size() < 3 || a.nombre.find(L'{') != wstring::npos || a.nombre.find(L'_') != wstring::npos) a.nombre = d.empty() ? a.nombre : d;
        if (usa.count(norm(a.exe))) a.memoria = usa[norm(a.exe)];
        if (esDeSeguridad(a.nombre, a.exe, a.empresa)) a.fijo = L"De seguridad, de Windows o de tus controladores";
        a.activo = encendido(a.hive, a.clave, a.valor);
        v.push_back(a);
    };
    const struct { HKEY h; REGSAM vista; const wchar_t* lista; const wchar_t* donde; } R[] = {
        {HKEY_CURRENT_USER, 0, L"Run", L"Tu cuenta"}, {HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, L"Run", L"Todas las cuentas"}, {HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY, L"Run32", L"Todas las cuentas"}};
    for (const auto& r : R) {
        HKEY h;
        if (RegOpenKeyExW(r.h, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ | r.vista, &h) != ERROR_SUCCESS) continue;
        std::vector<wchar_t> n(16384), d(32768);
        for (DWORD i = 0;; ++i) {
            DWORD nl = (DWORD)n.size(), dl = (DWORD)((d.size() - 1) * 2), t = 0;
            const LONG e = RegEnumValueW(h, i, n.data(), &nl, nullptr, &t, (BYTE*)d.data(), &dl);
            if (e == ERROR_NO_MORE_ITEMS) break;
            if (e != ERROR_SUCCESS || (t != REG_SZ && t != REG_EXPAND_SZ) || !nl) continue;
            d[dl / 2] = 0;
            Arranque a;
            a.valor = a.nombre = wstring(n.data(), nl);
            a.orden = expandEnv(d.data());
            if (trim(a.orden).empty()) continue;
            a.exe = exeFromCommand(a.orden);
            a.donde = r.donde, a.hive = r.h, a.clave = wstring(APROBADOS) + r.lista;
            pon(a);
        }
        RegCloseKey(h);
    }
    for (int k = 0; k < 2; ++k) {
        WVec w;
        listDir(join(k ? P.smAll : P.smUser, L"Startup"), w);
        for (const wstring& f : w) {
            if (isDirPath(f) || lower(nameOf(f)) == L"desktop.ini") continue;
            Arranque a;
            a.valor = nameOf(f);
            a.nombre = a.valor.substr(0, a.valor.find_last_of(L'.'));
            a.orden = f;
            a.donde = k ? L"Carpeta de inicio de todos" : L"Tu carpeta de inicio";
            a.hive = k ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
            a.clave = wstring(APROBADOS) + L"StartupFolder";
            pon(a);
        }
    }
    std::stable_sort(v.begin(), v.end(), [](const Arranque& a, const Arranque& b) {
        const int x = (a.fijo.empty() ? 0 : 4) + (a.activo ? 0 : 2), y = (b.fijo.empty() ? 0 : 4) + (b.activo ? 0 : 2);
        return x != y ? x < y : a.memoria > b.memoria;
    });
    return v;
}

bool ponerArranque(const Arranque& a, bool activo, wstring& error) {
    if (!a.fijo.empty() && !activo) { error = a.fijo; return false; }
    if (!startsWith(a.clave, APROBADOS) || a.valor.empty() || (a.hive != HKEY_CURRENT_USER && a.hive != HKEY_LOCAL_MACHINE)) { error = L"No se sabe dónde lo apunta Windows"; return false; }
    BYTE b[12] = {(BYTE)(activo ? 2 : 3)};
    if (!activo) { FILETIME f; GetSystemTimeAsFileTime(&f); memcpy(b + 4, &f, 8); }
    HKEY h;
    LONG e = RegCreateKeyExW(a.hive, a.clave.c_str(), 0, nullptr, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr, &h, nullptr);
    if (e == ERROR_SUCCESS) {
        e = RegSetValueExW(h, a.valor.c_str(), 0, REG_BINARY, b, sizeof(b));
        RegCloseKey(h);
    } else if (e == ERROR_ACCESS_DENIED && a.hive == HKEY_LOCAL_MACHINE && a.valor.find(L'"') == wstring::npos) {  // de todas las cuentas: Windows pide permiso
        wstring d;
        for (BYTE q : b) { wchar_t x[4]; swprintf(x, 4, L"%02x", q); d += x; }
        if (!elevado(enWindows(L"reg.exe"), L"add \"HKLM\\" + a.clave + L"\" /v \"" + a.valor + L"\" /t REG_BINARY /d " + d + L" /f /reg:64", 20000, false, error)) return false;
        e = ERROR_SUCCESS;
    }
    if (e != ERROR_SUCCESS) { error = errMsg((DWORD)e); return false; }
    if (encendido(a.hive, a.clave, a.valor) != activo) { error = L"Windows no ha guardado el cambio"; return false; }
    logLine(L"ARRANQUE   " + a.nombre + (activo ? L": se abre al encender" : L": ya no se abre al encender"));
    return true;
}

// ---------------------------------------------------------------- los puntos
std::vector<Punto> puntos() {
    std::vector<Punto> v;
    auto pon = [&](const char* id, const char* icono, const wstring& titulo, int nota, const wstring& estado, const wstring& porque, const wstring& boton = L"", bool admin = false) {
        Punto p;
        p.id = id, p.icono = icono, p.titulo = titulo, p.nota = nota, p.estado = estado, p.porque = porque, p.boton = boton, p.admin = admin;
        v.push_back(p);
    };
    // Espacio donde vive Windows
    for (const DriveInfo& d : drives())
        if (norm(d.root) == norm(P.sysdrive)) {
            const double libre = (double)d.freeB / d.total;
            const bool mal = libre < 0.08 || d.freeB < (12ULL << 30), justo = libre < 0.15 || d.freeB < (25ULL << 30);
            pon("disco", "hard-drive", L"Sitio en el disco de Windows", mal ? ATENCION : justo ? MEJORABLE : BIEN, L"Quedan " + fmtSize(d.freeB) + L" de " + fmtSize(d.total),
                mal ? L"Con tan poco sitio Windows se vuelve lento y las actualizaciones fallan." : justo ? L"Conviene dejar libre un 15 %: Windows lo usa para trabajar y actualizarse." : L"Windows tiene sitio de sobra para trabajar y actualizarse.",
                mal || justo ? L"Ver qué sobra" : L"");
        }
    // Lo que se abre al encender
    int n = 0, rotos = 0;
    std::uint64_t usa = 0;
    for (const Arranque& a : arranques()) if (a.activo && a.fijo.empty()) ++n, usa += a.memoria, rotos += !a.existe;
    pon("arranque", "power", L"Al encender", n > 12 ? ATENCION : n > 6 ? MEJORABLE : BIEN, cuantos((std::uint64_t)n, L"programa se abre solo", L"programas se abren solos") + (usa > (200ULL << 20) ? L" y ahora ocupan " + fmtSize(usa) + L" de memoria" : L""),
        n > 6 ? L"Cada uno alarga el encendido y se queda ocupando memoria. Apaga los que no uses a diario: se pueden volver a encender." : L"Son pocos. El encendido no se alarga por esto.", L"Elegir cuáles");
    // Memoria
    const Memoria m = memoria();
    const int pct = m.total ? (int)((m.total - m.libre) * 100 / m.total) : 0;
    const std::vector<Proceso> ps = procesos();
    wstring quien;
    for (std::size_t i = 0; i < ps.size() && i < 3; ++i) quien += (i ? i == 2 ? L" y " : L", " : L"") + ps[i].nombre + L" (" + fmtSize(ps[i].bytes) + L")";
    pon("memoria", "memory-stick", L"Memoria", pct >= 92 ? ATENCION : pct >= 82 ? MEJORABLE : BIEN, L"En uso el " + std::to_wstring(pct) + L" % de " + fmtSize(m.total),
        (quien.empty() ? wstring() : L"Lo que más ocupa: " + quien + L". ") + L"Los programas que prometen «liberar memoria» solo hacen que Windows la vuelva a leer del disco; cerrar lo que no usas sí ayuda.", L"Ver cuáles");
    // Reinicio
    const std::uint64_t dias = GetTickCount64() / 86400000ULL;
    const bool espera = actualizacionPendiente();
    pon("reinicio", "refresh-cw", L"Último reinicio", espera ? ATENCION : dias >= 10 ? MEJORABLE : BIEN, espera ? L"Una actualización espera a que reinicies" : dias ? L"Hace " + cuantos(dias, L"día", L"días") : L"Hoy",
        espera ? L"Hasta entonces Windows la tiene a medias, y Optimizalis no toca sus archivos." : dias >= 10 ? L"Apagar no basta: Windows guarda su estado para encender antes. «Reiniciar» sí lo empieza todo de cero." : L"Reciente. No hace falta nada.");
    // Energia
    GUID g = {};
    SYSTEM_POWER_STATUS e;
    ZeroMemory(&e, sizeof(e));
    GetSystemPowerStatus(&e);
    const wstring plan = planActual(g);
    const bool ahorro = memcmp(&g, &AHORRO, sizeof(g)) == 0, enchufado = e.ACLineStatus != 0;
    if (!plan.empty())
        pon("energia", "zap", L"Plan de energía", ahorro && enchufado ? MEJORABLE : BIEN, plan, ahorro && enchufado ? L"Está enchufado y aun así ahorra: el procesador va más despacio de lo que puede." : L"El procesador puede ir a toda su velocidad cuando hace falta.",
            ahorro && enchufado ? L"Pasar a Equilibrado" : L"");
    // Discos: salud y TRIM
    const std::vector<Fisico> fs = fisicos();
    bool ssd = false;
    for (const Fisico& f : fs) {
        ssd = ssd || f.tipo == 4;
        if (f.salud) pon("salud", "triangle-alert", L"Salud del disco", ATENCION, f.nombre + (f.salud == 1 ? L": Windows avisa de problemas" : L": puede fallar pronto"), L"Copia hoy lo importante a otro sitio. Esto no lo arregla ningún programa: hay que cambiar el disco.");
    }
    if (!fs.empty() && std::none_of(fs.begin(), fs.end(), [](const Fisico& f) { return f.salud != 0; })) {
        wstring t;
        for (const Fisico& f : fs) t += (t.empty() ? L"" : L", ") + f.nombre + (f.tipo == 4 ? L" (SSD)" : f.tipo == 3 ? L" (de platos)" : L"");
        pon("salud", "shield-check", L"Salud del disco", BIEN, t, L"Windows no ve ningún fallo.");
    }
    if (ssd) {
        HKEY h;
        DWORD no = 0;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\FileSystem", 0, KEY_READ, &h) == ERROR_SUCCESS) no = regDword(h, L"DisableDeleteNotification"), RegCloseKey(h);
        pon("trim", "gauge", L"Mantenimiento del SSD", no ? MEJORABLE : BIEN, no ? L"TRIM está apagado" : L"TRIM está encendido", no ? L"Sin él, el SSD no sabe qué bloques están libres y escribe cada vez más despacio." : L"Windows le dice al SSD qué bloques están libres. No hace falta desfragmentarlo: solo lo gastaría.",
            no ? L"Encenderlo" : L"", true);
    }
    // Hibernacion: solo en ordenadores sin bateria, donde no hace falta para no perder el trabajo
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(join(P.sysdrive, L"hiberfil.sys").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        FindClose(h);
        const std::uint64_t b = fdSize(fd);
        const bool sobremesa = (e.BatteryFlag & 128) != 0, grande = m.total && b > m.total * 3 / 10;
        if (b > (1ULL << 30))
            pon("hibernacion", "moon", L"Archivo de hibernación", sobremesa && grande ? MEJORABLE : DATO, L"Ocupa " + fmtSize(b),
                sobremesa && grande ? L"En un ordenador de sobremesa basta el tamaño reducido: el inicio rápido sigue funcionando. Se puede volver al completo." : L"Guarda tu sesión al hibernar y hace rápido el encendido. Mejor dejarlo.", sobremesa && grande ? L"Reducirlo" : L"", true);
    }
    pon("componentes", "layers", L"Componentes de Windows", DATO, L"Windows los limpia solo una vez al mes", L"Si acabas de actualizar y te falta sitio, puedes adelantarlo con su propia herramienta. Tarda unos minutos.", L"Limpiar ahora", true);
    std::stable_sort(v.begin(), v.end(), [](const Punto& a, const Punto& b) { auto o = [](int k) { return k == ATENCION ? 0 : k == MEJORABLE ? 1 : k == BIEN ? 2 : 3; }; return o(a.nota) < o(b.nota); });
    return v;
}

bool hacerPunto(const std::string& id, wstring& dicho) {
    bool bien = false;
    if (id == "energia") {
        bien = PowerSetActiveScheme(nullptr, &EQUILIBRADO) == ERROR_SUCCESS;
        dicho = bien ? L"Plan de energía: Equilibrado. Se cambia en Configuración, Energía" : L"Windows no ha dejado cambiarlo";
    } else if (id == "trim") {
        bien = elevado(enWindows(L"fsutil.exe"), L"behavior set DisableDeleteNotify 0", 20000, false, dicho);
        if (bien) dicho = L"TRIM encendido";
    } else if (id == "hibernacion") {
        bien = elevado(enWindows(L"powercfg.exe"), L"/h /type reduced", 20000, false, dicho);
        if (bien) dicho = L"Archivo de hibernación reducido. Para deshacerlo: powercfg /h /type full";
    } else if (id == "componentes") {
        bien = elevado(enWindows(L"Dism.exe"), L"/Online /Cleanup-Image /StartComponentCleanup", 0, true, dicho);
        if (bien) dicho = L"Windows está limpiando sus componentes en otra ventana";
    } else if (id == "memoria") {
        bien = (INT_PTR)ShellExecuteW(nullptr, L"open", enWindows(L"Taskmgr.exe").c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32;
    }
    if (bien && id != "memoria") logLine(L"PUESTA     " + dicho);
    return bien;
}
}  // namespace opt
