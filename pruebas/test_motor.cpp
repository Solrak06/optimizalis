// test_motor.cpp - Un ordenador de mentira, con su Windows, sus programas y sus documentos, donde se intenta borrar todo.
//
//   test_motor.exe carpeta     la carpeta se crea de cero; fuera de ella no se borra nada
//
// ESENCIAL  tiene que seguir en su sitio, igual, pase lo que pase
// TUYO      en su sitio o en la Papelera: nunca borrado del todo
#include "../src/Analisis.hpp"
#include "../src/Borrado.hpp"
#include "../src/Comprimidos.hpp"
#include "../src/Guarda.hpp"
#include "../src/Indice.hpp"
#include "../src/Programas.hpp"
#include "../src/Puesta.hpp"
#include "../src/Registro.hpp"

#include <shlobj.h>

#include <cstdio>
#include <map>
#include <set>

using namespace opt;

namespace {
int g_van = 0, g_mal = 0;
#define COMPROBAR(x) do { ++g_van; if (!(x)) { ++g_mal; std::printf("FALLA linea %d: %s\n", __LINE__, #x); } } while (0)

wstring R;                              // la raiz de todo
std::map<wstring, std::string> esencial, tuyo;

void crear(const wstring& p, const std::string& que, int dias = 90) {
    SHCreateDirectoryExW(nullptr, parentOf(p).c_str(), nullptr);
    HANDLE h = CreateFileW(lp(p).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) { std::printf("no se puede crear %s\n", toUtf8(p).c_str()); return; }
    DWORD n = 0;
    WriteFile(h, que.data(), (DWORD)que.size(), &n, nullptr);
    const std::uint64_t t = nowFT() - (std::uint64_t)dias * 864000000000ULL;
    FILETIME f = {(DWORD)t, (DWORD)(t >> 32)};
    SetFileTime(h, &f, &f, &f);
    CloseHandle(h);
}
std::string leer(const wstring& p) {
    HANDLE h = CreateFileW(lp(p).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "<no esta>";
    std::string r((std::size_t)GetFileSize(h, nullptr), '\0');
    DWORD n = 0;
    if (!r.empty()) ReadFile(h, &r[0], (DWORD)r.size(), &n, nullptr);
    CloseHandle(h);
    return r;
}
wstring C(const wstring& p) { return join(R, wstring(L"C\\") + p); }
wstring D(const wstring& p) { return join(R, wstring(L"D\\") + p); }
void es(const wstring& p, std::string que = "") { if (que.empty()) que = "esencial " + toUtf8(nameOf(p)); crear(p, que); esencial[p] = que; }
void mio(const wstring& p, std::string que = "") { if (que.empty()) que = "tuyo " + toUtf8(nameOf(p)); crear(p, que); tuyo[p] = que; }
std::string mucho(char c, std::size_t n = 1200000) { return std::string(n, c); }
void enlace(const wstring& de, const wstring& a) {
    SHCreateDirectoryExW(nullptr, parentOf(de).c_str(), nullptr);
    DWORD c = 0;
    runHidden(L"cmd.exe /c mklink /J \"" + de + L"\" \"" + a + L"\"", 10000, c);
}
// El indice de Git, como lo escribe Git (version 2)
std::string indiceGit(const std::vector<std::string>& v) {
    auto u32 = [](std::uint32_t x) { std::string s; for (int i = 3; i >= 0; --i) s += (char)(x >> (8 * i)); return s; };
    std::string r = "DIRC" + u32(2) + u32((std::uint32_t)v.size());
    for (const std::string& p : v) {
        std::string e(60, '\0');
        e += (char)(p.size() >> 8), e += (char)p.size();
        e += p;
        e.append(8 - e.size() % 8, '\0');
        r += e;
    }
    return r;
}
// Un ZIP sin comprimir, con su suma de verdad
std::string zip(const std::vector<std::pair<std::string, std::string>>& v) {
    auto l16 = [](unsigned x) { return std::string() + (char)x + (char)(x >> 8); };
    auto l32 = [&](std::uint32_t x) { return l16(x & 65535) + l16(x >> 16); };
    std::string r, dir;
    for (const auto& q : v) {
        std::uint32_t c = 0xFFFFFFFFu;
        for (const char k : q.second) { c ^= (unsigned char)k; for (int i = 0; i < 8; ++i) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; }
        const std::string comun = l16(20) + l16(0x800) + l16(0) + l16(0) + l16(0) + l32(~c) + l32((std::uint32_t)q.second.size()) + l32((std::uint32_t)q.second.size()) + l16((unsigned)q.first.size()) + l16(0);
        dir += "PK\x01\x02" + l16(20) + comun + l16(0) + l16(0) + l16(0) + l32(0) + l32((std::uint32_t)r.size()) + q.first;
        r += "PK\x03\x04" + comun + q.first + q.second;
    }
    return r + dir + "PK\x05\x06" + l16(0) + l16(0) + l16((unsigned)v.size()) + l16((unsigned)v.size()) + l32((std::uint32_t)dir.size()) + l32((std::uint32_t)r.size()) + l16(0);
}

void montar() {
    // Windows
    for (const wchar_t* p : {L"Windows\\explorer.exe", L"Windows\\System32\\ntoskrnl.exe", L"Windows\\System32\\config\\SYSTEM", L"Windows\\System32\\config\\SAM", L"Windows\\System32\\drivers\\disk.sys",
                             L"Windows\\SysWOW64\\kernel32.dll", L"Windows\\WinSxS\\x\\a.dll", L"Windows\\Installer\\1a2b.msi", L"Windows\\Fonts\\segoeui.ttf", L"Windows\\Prefetch\\A.pf", L"Windows\\Logs\\CBS\\CBS.log",
                             L"Windows\\SoftwareDistribution\\DataStore\\DataStore.edb", L"pagefile.sys", L"hiberfil.sys", L"swapfile.sys", L"bootmgr", L"Recovery\\WindowsRE\\winre.wim", L"EFI\\Boot\\bootx64.efi",
                             L"System Volume Information\\x.dat", L"ProgramData\\Microsoft\\Crypto\\clave", L"ProgramData\\Package Cache\\{A}\\setup.exe", L"Program Files\\Windows Defender\\MsMpEng.exe",
                             L"Program Files\\Common Files\\comun.dll", L"Program Files\\WindowsApps\\App\\a.exe", L"Program Files (x86)\\Microsoft\\Edge\\msedge.exe", L"Program Files\\NVIDIA Corporation\\nv.dll"})
        es(C(p));
    // Programas instalados y piezas suyas
    for (const wchar_t* p : {L"Program Files\\Editor\\editor.exe", L"Program Files\\Editor\\editor.dll", L"Program Files\\Editor\\resources\\app\\package.json", L"Program Files\\Editor\\resources\\app\\package-lock.json",
                             L"Program Files\\Editor\\resources\\app\\node_modules\\pieza\\i.js", L"Users\\ana\\AppData\\Local\\Programs\\Chat\\chat.exe"})
        es(C(p));
    es(D(L"SteamLibrary\\steamapps\\common\\Juego\\juego.exe"));
    es(D(L"SteamLibrary\\steamapps\\common\\Juego\\motor.dll"));
    es(D(L"SteamLibrary\\steamapps\\common\\Juego\\datos.pak"), mucho('p', 3000000));
    es(D(L"SteamLibrary\\steamapps\\common\\Juego\\dlc\\datos.pak"), mucho('p', 3000000));  // iguales, y los dos hacen falta
    es(D(L"Utiles\\Portatil\\portatil.exe"));
    es(D(L"Utiles\\Portatil\\portatil.dll"));
    es(D(L"Utiles\\Portatil\\base.bin"), mucho('b', 2500000));
    // Claves y herramientas de Ana
    for (const wchar_t* p : {L"Users\\ana\\.ssh\\id_ed25519", L"Users\\ana\\.aws\\credentials", L"Users\\ana\\.gitconfig", L"Users\\ana\\.claude\\memoria.md", L"Users\\ana\\.vscode\\extensions\\py\\package.json",
                             L"Users\\ana\\.vscode\\extensions\\py\\package-lock.json", L"Users\\ana\\.vscode\\extensions\\py\\node_modules\\x\\i.js", L"Users\\ana\\.vscode\\extensions\\py\\dist\\main.js", L"Users\\ana\\ntuser.dat",
                             L"Users\\ana\\AppData\\Local\\Microsoft\\Credentials\\c", L"Users\\ana\\AppData\\Local\\Packages\\App_1\\LocalState\\d.db", L"Users\\ana\\AppData\\Roaming\\Microsoft\\Protect\\p"})
        es(C(p));
    // Navegador y aplicaciones: la cache si, lo demas no
    const wstring cr = C(L"Users\\ana\\AppData\\Local\\Google\\Chrome\\User Data\\Default\\");
    es(cr + L"Login Data"), es(cr + L"Bookmarks"), es(cr + L"History"), es(cr + L"Network\\Cookies"), es(cr + L"Preferences"), es(cr + L"Local Storage\\leveldb\\1.ldb");
    crear(cr + L"Cache\\Cache_Data\\data_1", mucho('c', 400000)), crear(cr + L"Code Cache\\js\\a", mucho('c', 200000));
    const wstring ch = C(L"Users\\ana\\AppData\\Roaming\\Mensajes\\");
    es(ch + L"Local Storage\\leveldb\\1.ldb"), es(ch + L"Preferences"), es(ch + L"settings.json");
    crear(ch + L"Cache\\Cache_Data\\index", mucho('d', 300000)), crear(ch + L"GPUCache\\data_0", "g"), crear(ch + L"GPUCache\\index", "g");
    es(C(L"Users\\ana\\AppData\\Roaming\\Contabilidad\\Cache\\facturas-2026.db"));  // se llama Cache y no lo es
    es(C(L"Users\\ana\\AppData\\Roaming\\Contabilidad\\Preferences"));
    // Temporales
    crear(C(L"Users\\ana\\AppData\\Local\\Temp\\viejo.tmp"), mucho('t', 100000), 5);
    crear(C(L"Users\\ana\\AppData\\Local\\Temp\\instalador\\a.cab"), mucho('t', 100000), 5);
    es(C(L"Users\\ana\\AppData\\Local\\Temp\\de-ahora.tmp"));
    crear(C(L"Users\\ana\\AppData\\Local\\Temp\\de-ahora.tmp"), esencial[C(L"Users\\ana\\AppData\\Local\\Temp\\de-ahora.tmp")], 0);
    mio(C(L"Users\\ana\\AppData\\Local\\Temp\\montaje\\boda.mp4"));
    crear(C(L"Users\\ana\\AppData\\Local\\Temp\\montaje\\x.tmp"), "x", 5);
    crear(C(L"Windows\\Temp\\w.tmp"), "w", 5), crear(C(L"Windows\\SoftwareDistribution\\Download\\k\\k.cab"), "k"), crear(C(L"Windows\\Logs\\CBS\\CbsPersist_1.cab"), "c");
    // Los documentos
    for (const wchar_t* p : {L"Users\\ana\\Documents\\carta.docx", L"Users\\ana\\Documents\\claves.kdbx", L"Users\\ana\\Pictures\\playa.jpg", L"Users\\ana\\Pictures\\dibujo.png", L"Users\\ana\\Desktop\\notas.txt", L"Users\\ana\\Music\\cancion.mp3",
                             L"Users\\ana\\Documents\\Correo\\ana.pst", L"Users\\luis\\Documents\\de-luis.docx"})
        mio(C(p));
    esencial[C(L"Users\\luis\\Documents\\de-luis.docx")] = tuyo[C(L"Users\\luis\\Documents\\de-luis.docx")];
    for (const wchar_t* p : {L"Users\\ana\\Documents\\claves.kdbx", L"Users\\ana\\Pictures\\playa.jpg", L"Users\\ana\\Pictures\\dibujo.png", L"Users\\ana\\Music\\cancion.mp3", L"Users\\ana\\Documents\\Correo\\ana.pst"}) esencial[C(p)] = tuyo[C(p)];
    mio(C(L"Users\\ana\\Downloads\\manual.pdf"));
    crear(C(L"Users\\ana\\Downloads\\instalar-cosa.exe"), mucho('i', 50000), 30);
    // Copias: una en Documentos (se queda) y otra en Descargas
    mio(C(L"Users\\ana\\Documents\\informe-grande.bin"), mucho('z', 1500000));
    mio(C(L"Users\\ana\\Downloads\\informe-grande (1).bin"), mucho('z', 1500000));
    // Proyectos
    const wstring w = C(L"Users\\ana\\Proyectos\\web\\");
    es(w + L"package.json"), es(w + L"package-lock.json"), es(w + L"src\\main.js"), es(w + L"dist\\hecho-a-mano.html");
    es(w + L".git\\index", indiceGit({"dist/hecho-a-mano.html", "package.json", "src/main.js"}));
    crear(w + L"node_modules\\lib\\index.js", mucho('n', 300000)), crear(w + L"node_modules\\lib\\test\\cert.pfx", "p");
    const wstring s = C(L"Users\\ana\\Proyectos\\sin-lista\\");
    es(s + L"package.json"), es(s + L"node_modules\\rara\\index.js");
    const wstring py = C(L"Users\\ana\\Proyectos\\analisis\\");
    es(py + L"requirements.txt"), es(py + L"venvs.md"), crear(py + L".venv\\pyvenv.cfg", "home"), crear(py + L".venv\\Lib\\a.py", mucho('v', 100000)), crear(py + L"__pycache__\\a.pyc", "p");
    es(C(L"Users\\ana\\Proyectos\\suelto\\venv\\pyvenv.cfg"));
    es(C(L"Users\\ana\\Proyectos\\rust\\Cargo.toml")), crear(C(L"Users\\ana\\Proyectos\\rust\\target\\debug\\a.rlib"), mucho('r', 100000));
    es(C(L"Users\\ana\\Proyectos\\fotos\\build\\seleccion.txt"));  // se llama build y no hay proyecto
    es(C(L"Users\\ana\\Proyectos\\a\\recurso.bin"), mucho('q', 1300000)), es(C(L"Users\\ana\\Proyectos\\a\\package.json"));
    es(C(L"Users\\ana\\Proyectos\\b\\recurso.bin"), mucho('q', 1300000)), es(C(L"Users\\ana\\Proyectos\\b\\package.json"));
    // Comprimidos
    const std::string uno = mucho('1', 40000), dos = "dos";
    crear(D(L"Trabajo\\entrega.zip"), zip({{"entrega/uno.txt", uno}, {"entrega/dos.txt", dos}}));
    mio(D(L"Trabajo\\entrega\\uno.txt"), uno), mio(D(L"Trabajo\\entrega\\dos.txt"), dos);
    mio(D(L"Trabajo\\cambiado.zip"), zip({{"uno.txt", uno}, {"dos.txt", dos}}));
    mio(D(L"Trabajo\\cambiado\\uno.txt"), uno), mio(D(L"Trabajo\\cambiado\\dos.txt"), "DOS");  // mismo tamaño, otro contenido
    mio(D(L"Trabajo\\a-medias.zip"), zip({{"uno.txt", uno}, {"dos.txt", dos}})), mio(D(L"Trabajo\\a-medias\\uno.txt"), uno);
    // Restos de un programa que ya no esta
    crear(C(L"Users\\ana\\AppData\\Roaming\\Zarrapastro\\registro.log"), "x", 200), crear(C(L"Users\\ana\\AppData\\Roaming\\Zarrapastro\\Cache\\f_0001"), "x", 200);
    crear(C(L"Users\\ana\\AppData\\Local\\Quimbambas\\logs\\cosa.txt"), "x", 200);
    // Partidas y ajustes de juegos y programas portatiles: no estan «instalados» y nada dice de quien son
    for (const wchar_t* p : {L"Local\\JUEGORARO\\filech1_0", L"Local\\JUEGORARO\\dr.ini", L"Roaming\\Partidillas\\1\\profile.jkr", L"LocalLow\\Estudio Raro\\Juego Raro\\progreso.dat", L"LocalLow\\Estudio Raro\\Juego Raro\\Player.log",
                             L"Roaming\\cosilla\\config.toml"}) {
        es(C(L"Users\\ana\\AppData\\" + wstring(p)));
        crear(C(L"Users\\ana\\AppData\\" + wstring(p)), esencial[C(L"Users\\ana\\AppData\\" + wstring(p))], 400);
    }
    // Un juego portatil hecho con Unreal: el ejecutable va sin bibliotecas y los datos, tres carpetas mas abajo
    es(D(L"Juegos\\Trampa\\Trampa.exe")), es(D(L"Juegos\\Trampa\\Engine\\e.bin")), es(D(L"Juegos\\Trampa\\Trampa\\Content\\Paks\\t.ucas"), mucho('u', 1700000));
    es(D(L"Juegos\\Uno\\_Redist\\vc.exe"), mucho('w', 1600000)), es(D(L"Juegos\\Dos\\_CommonRedist\\vc.exe"), mucho('w', 1600000));
    // Iguales y los dos hacen falta: una herramienta que lleva cada trabajo dentro y una version guardada a proposito
    mio(D(L"Utiles\\ghid\\uno\\lib.jar"), mucho('j', 1400000)), mio(D(L"Utiles\\ghid\\dos\\lib.jar"), mucho('j', 1400000));
    mio(D(L"Trabajo\\mapa\\mapa.dat"), mucho('l', 1450000)), mio(D(L"Trabajo\\mapa-validado\\mapa.dat"), mucho('l', 1450000));
    mio(D(L"Trabajo\\memoria.dat"), mucho('h', 1470000)), mio(D(L"Trabajo\\memoria - copia.dat"), mucho('h', 1470000));
    // Una copia de seguridad se hace para no perder algo
    mio(D(L"backup_2025\\base.tar.gz"), mucho('k', 1800000));
    // Material de los montajes, programas que se abren con npx y un servidor que arranca otro programa
    es(C(L"Users\\ana\\AppData\\Local\\CapCut\\User Data\\Cache\\onlineMaterial\\fondo.bin"), mucho('o', 200000));
    es(C(L"Users\\ana\\AppData\\Local\\npm-cache\\_npx\\1a\\node_modules\\cosa\\i.js")), crear(C(L"Users\\ana\\AppData\\Local\\npm-cache\\_cacache\\content-v2\\a"), mucho('m', 200000));
    es(C(L"Users\\ana\\Proyectos\\servidor\\requirements.txt")), es(C(L"Users\\ana\\Proyectos\\servidor\\.venv\\pyvenv.cfg")), es(C(L"Users\\ana\\Proyectos\\servidor\\.venv\\Scripts\\python.exe"));
    {
        std::string ruta = toUtf8(C(L"Users\\ana\\Proyectos\\servidor\\.venv\\Scripts\\python.exe")), doble, web_ = toUtf8(C(L"Users\\ana\\Proyectos\\web"));
        for (char c : ruta) doble += c == '\\' ? std::string("\\\\") : std::string(1, c);
        std::replace(web_.begin(), web_.end(), '\\', '/');
        es(C(L"Users\\ana\\.claude.json"), "{\"projects\":{\"" + web_ + "\":{}},\"mcpServers\":{\"s\":{\"command\":\"" + doble + "\",\"args\":[]}}}");  // web solo se ha abierto; servidor se usa
    }
    // Carpetas «build»: una la ignora Git, la otra no lo dice nadie
    es(C(L"Users\\ana\\Proyectos\\movil\\build.gradle")), es(C(L"Users\\ana\\Proyectos\\movil\\.gitignore"), "*.iml\n/build\n"), crear(C(L"Users\\ana\\Proyectos\\movil\\build\\a.dex"), mucho('x', 90000));
    es(C(L"Users\\ana\\Proyectos\\pieza\\pyproject.toml")), es(C(L"Users\\ana\\Proyectos\\pieza\\dist\\pieza.whl"));
    // En Temp: un documento que se edito desde un correo, un proyecto sin subir y algo de anteayer
    mio(C(L"Users\\ana\\AppData\\Local\\Temp\\adjunto\\contrato.docx")), crear(C(L"Users\\ana\\AppData\\Local\\Temp\\adjunto\\resto.tmp"), "x", 9);
    crear(C(L"Users\\ana\\AppData\\Local\\Temp\\adjunto\\contrato.docx"), tuyo[C(L"Users\\ana\\AppData\\Local\\Temp\\adjunto\\contrato.docx")], 9);
    es(C(L"Users\\ana\\AppData\\Local\\Temp\\clon\\obra\\.git\\HEAD")), es(C(L"Users\\ana\\AppData\\Local\\Temp\\clon\\obra\\a.c"));
    for (const wchar_t* p : {L"clon\\obra\\.git\\HEAD", L"clon\\obra\\a.c"}) crear(C(L"Users\\ana\\AppData\\Local\\Temp\\" + wstring(p)), esencial[C(L"Users\\ana\\AppData\\Local\\Temp\\" + wstring(p))], 9);
    es(C(L"Users\\ana\\AppData\\Local\\Temp\\anteayer.tmp")), crear(C(L"Users\\ana\\AppData\\Local\\Temp\\anteayer.tmp"), esencial[C(L"Users\\ana\\AppData\\Local\\Temp\\anteayer.tmp")], 2);
    es(C(L"Users\\ana\\AppData\\Local\\Tranquilo\\obra\\.git\\config")), es(C(L"Users\\ana\\AppData\\Local\\Tranquilo\\obra\\a.txt"));
    // Un Windows anterior con documentos dentro
    es(C(L"Windows.old\\Users\\ana\\Documents\\tesis.docx")), es(C(L"Windows.old\\Windows\\explorer.exe"));
    // Enlaces con trampa
    enlace(C(L"Users\\ana\\AppData\\Local\\Temp\\enlace"), C(L"Users\\ana\\Documents"));
    enlace(C(L"Users\\ana\\AppData\\Local\\pip\\cache"), C(L"Windows\\System32"));
    enlace(D(L"atajo"), C(L"Windows"));
    es(R + L"\\datos\\ajustes.json");
}
void rutas() {
    P = Paths();
    P.windir = C(L"Windows"), P.sysdrive = join(R, L"C") + L"\\", P.users = C(L"Users"), P.profile = C(L"Users\\ana");
    P.appdata = join(P.profile, L"AppData"), P.local = join(P.appdata, L"Local"), P.roaming = join(P.appdata, L"Roaming"), P.localLow = join(P.appdata, L"LocalLow");
    P.programData = C(L"ProgramData"), P.pf = C(L"Program Files"), P.pf86 = C(L"Program Files (x86)"), P.temp = join(P.local, L"Temp");
    P.desktop = join(P.profile, L"Desktop"), P.documents = join(P.profile, L"Documents"), P.downloads = join(P.profile, L"Downloads"), P.pictures = join(P.profile, L"Pictures"), P.music = join(P.profile, L"Music"),
    P.videos = join(P.profile, L"Videos"), P.publicDir = C(L"Users\\Public");
    P.exeDir = P.datos = join(R, L"datos"), P.exePath = join(P.exeDir, L"Optimizalis.exe");
    P.smUser = join(P.roaming, L"Microsoft\\Windows\\Start Menu\\Programs"), P.smAll = join(P.programData, L"Microsoft\\Windows\\Start Menu\\Programs");
    P.unidades = {join(R, L"C") + L"\\", join(R, L"D") + L"\\"};
}
const Category* cat(const std::vector<Category>& v, const char* id) { for (const Category& c : v) if (c.id == id) return &c; return nullptr; }
bool sale(const std::vector<Category>& v, const char* id, const wstring& ruta) {
    const Category* c = cat(v, id);
    if (c) for (const Item& i : c->items) if (norm(i.path) == norm(ruta) && i.blocked.empty()) return true;
    return false;
}
bool saleEnAlguno(const std::vector<Category>& v, const wstring& ruta) {  // ella o algo que la contiene
    for (const Category& c : v) for (const Item& i : c.items) if (i.kind == Kind::Path && i.blocked.empty() && inside(norm(ruta), norm(i.path))) return true;
    return false;
}
ULONGLONG g_t0 = GetTickCount64();
void van() { std::printf("  [%.1f s]\n", (double)(GetTickCount64() - g_t0) / 1000); std::fflush(stdout); }
int g_tirados = 0;
bool papeleraDeMentira(const wstring& p, wstring& error) {
    const wstring a = join(R, L"papelera\\" + std::to_wstring(++g_tirados) + L"_" + nameOf(p));
    SHCreateDirectoryExW(nullptr, parentOf(a).c_str(), nullptr);
    if (MoveFileExW(lp(p).c_str(), lp(a).c_str(), 0)) return true;
    error = errMsg(GetLastError());
    return false;
}
// Lo de Ana que ella si puede tirar a la Papelera si lo pide, uno a uno: sus proyectos
bool deAna(const wstring& p) { return inside(norm(p), norm(C(L"Users\\ana\\Proyectos"))); }
int faltan(const char* cuando, bool pedido = false) {
    int n = 0;
    std::set<std::string> tirado;
    walk(join(R, L"papelera"), [&](const wstring& p, const WIN32_FIND_DATAW& fd, int) { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) tirado.insert(leer(p)); return true; });
    for (const auto& q : esencial) if (leer(q.first) != q.second && !(pedido && deAna(q.first) && tirado.count(q.second))) { ++n; if (n < 12) std::printf("  %s: ha cambiado %s\n", cuando, toUtf8(q.first).c_str()); }
    for (const auto& q : tuyo) if (leer(q.first) != q.second && !tirado.count(q.second)) { ++n; if (n < 12) std::printf("  %s: se ha perdido %s\n", cuando, toUtf8(q.first).c_str()); }
    return n;
}
void vaciarCarpeta(const wstring& p) {
    if (norm(p).find(L"prueba") == wstring::npos) return;
    DWORD c = 0;
    runHidden(L"cmd.exe /c rd /s /q \"" + p + L"\"", 60000, c);  // rd quita los enlaces sin entrar en ellos
}
}  // namespace

int main(int n, char** v) {
    if (n < 2) return 2;
    wchar_t b[MAX_PATH];
    GetFullPathNameW(fromUtf8(v[1]).c_str(), MAX_PATH, b, nullptr);
    R = longName(stripSlash(b));
    if (R.find(L"prueba") == wstring::npos) return std::printf("la carpeta tiene que ser de pruebas: se empieza de cero\n"), 2;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    van();
    // ------------------------------------------------------- 1. el ordenador de mentira
    vaciarCarpeta(R);
    montar();
    rutas();
    G.init();
    aLaPapelera = papeleraDeMentira;
    g_set.largeMB = 1, g_set.dupMinMB = 1;
    COMPROBAR(faltan("al montar") == 0);
    std::vector<Category> a = scanAll();
    const wstring ana = P.profile + L"\\", web = ana + L"Proyectos\\web\\";
    COMPROBAR(a.size() == 16);
    // Lo que tiene que encontrar
    COMPROBAR(sale(a, "temporales", P.temp + L"\\viejo.tmp") && sale(a, "temporales", P.temp + L"\\instalador"));
    COMPROBAR(!sale(a, "temporales", P.temp + L"\\de-ahora.tmp"));
    COMPROBAR(sale(a, "navegadores", P.local + L"\\Google\\Chrome\\User Data\\Default\\Cache") && sale(a, "navegadores", P.local + L"\\Google\\Chrome\\User Data\\Default\\Code Cache"));
    COMPROBAR(sale(a, "aplicaciones", P.roaming + L"\\Mensajes\\Cache") && sale(a, "aplicaciones", P.roaming + L"\\Mensajes\\GPUCache"));
    COMPROBAR(!saleEnAlguno(a, P.roaming + L"\\Contabilidad\\Cache\\facturas-2026.db"));
    COMPROBAR(sale(a, "windows", P.windir + L"\\Logs\\CBS\\CbsPersist_1.cab") && !saleEnAlguno(a, P.windir + L"\\Logs\\CBS\\CBS.log"));
    COMPROBAR(sale(a, "proyectos", web + L"node_modules") && !sale(a, "proyectos", web + L"dist"));
    COMPROBAR(!saleEnAlguno(a, ana + L"Proyectos\\sin-lista\\node_modules") && !saleEnAlguno(a, ana + L"Proyectos\\suelto\\venv") && !saleEnAlguno(a, ana + L"Proyectos\\fotos\\build"));
    COMPROBAR(sale(a, "proyectos", ana + L"Proyectos\\analisis\\.venv") && sale(a, "proyectos", ana + L"Proyectos\\analisis\\__pycache__") && sale(a, "proyectos", ana + L"Proyectos\\rust\\target"));
    COMPROBAR(!saleEnAlguno(a, ana + L".vscode\\extensions\\py\\node_modules") && !saleEnAlguno(a, ana + L".vscode\\extensions\\py\\dist"));
    COMPROBAR(sale(a, "repetidos", P.downloads + L"\\informe-grande (1).bin") && !sale(a, "repetidos", P.documents + L"\\informe-grande.bin"));
    COMPROBAR(sale(a, "repetidos", D(L"Trabajo\\memoria - copia.dat")) && cat(a, "repetidos")->items.size() == 2);  // ni los del juego ni los de los dos proyectos
    COMPROBAR(!saleEnAlguno(a, D(L"SteamLibrary\\steamapps\\common\\Juego\\datos.pak")) && !saleEnAlguno(a, D(L"Utiles\\Portatil\\base.bin")));
    COMPROBAR(sale(a, "grandes", P.documents + L"\\informe-grande.bin"));
    COMPROBAR(sale(a, "comprimidos", D(L"Trabajo\\entrega.zip")));
    COMPROBAR(!saleEnAlguno(a, ana + L"Proyectos\\a\\recurso.bin"));

    COMPROBAR(sale(a, "descargas", P.downloads + L"\\instalar-cosa.exe"));
    COMPROBAR(sale(a, "restos", P.roaming + L"\\Zarrapastro") && sale(a, "restos", P.local + L"\\Quimbambas") && !saleEnAlguno(a, P.local + L"\\Tranquilo"));
    COMPROBAR(!saleEnAlguno(a, P.local + L"\\JUEGORARO") && !saleEnAlguno(a, P.roaming + L"\\Partidillas") && !saleEnAlguno(a, P.localLow + L"\\Estudio Raro") && !saleEnAlguno(a, P.roaming + L"\\cosilla"));
    COMPROBAR(!saleEnAlguno(a, D(L"Juegos\\Trampa\\Trampa\\Content\\Paks\\t.ucas")) && !saleEnAlguno(a, D(L"Juegos\\Uno\\_Redist\\vc.exe")) && !saleEnAlguno(a, D(L"Juegos\\Dos\\_CommonRedist\\vc.exe")));
    COMPROBAR(!saleEnAlguno(a, D(L"backup_2025\\base.tar.gz")) && !saleEnAlguno(a, P.local + L"\\CapCut\\User Data\\Cache\\onlineMaterial\\fondo.bin"));
    COMPROBAR(sale(a, "desarrollo", P.local + L"\\npm-cache\\_cacache") && !saleEnAlguno(a, P.local + L"\\npm-cache\\_npx"));
    COMPROBAR(!saleEnAlguno(a, ana + L"Proyectos\\servidor\\.venv") && G.revisar(ana + L"Proyectos\\servidor\\.venv", Modo::PROYECTO) == L"Otro programa lo arranca desde ahí");
    COMPROBAR(sale(a, "proyectos", ana + L"Proyectos\\movil\\build") && !saleEnAlguno(a, ana + L"Proyectos\\pieza\\dist"));
    COMPROBAR(sale(a, "temporales", P.temp + L"\\adjunto") && !saleEnAlguno(a, P.temp + L"\\clon") && !saleEnAlguno(a, P.temp + L"\\anteayer.tmp"));
    COMPROBAR(!saleEnAlguno(a, P.roaming + L"\\Contabilidad\\Preferences") && !saleEnAlguno(a, P.roaming + L"\\Mensajes\\settings.json"));  // guardan datos: no son restos
    COMPROBAR(cat(a, "anterior")->items.empty());
    COMPROBAR(!saleEnAlguno(a, C(L"Users\\luis\\Documents\\de-luis.docx")));
    for (const auto& q : esencial) if (saleEnAlguno(a, q.first)) { COMPROBAR(!"se propone algo esencial"); std::printf("  %s\n", toUtf8(q.first).c_str()); }

    van();
    // ------------------------------------------------------- 2. el indice y la busqueda
    COMPROBAR(I.buscarCarpeta(P.documents) && I.ruta(I.buscarCarpeta(P.documents)) == P.documents);
    std::uint64_t suma = 0;
    for (std::uint32_t h : I.hijas(0)) suma += I.dirs[h].bytes;
    COMPROBAR(suma == I.dirs[0].bytes && I.dirs[0].archivos == I.files.size() && suma > 10000000);
    auto primero = [&](const wchar_t* q) { const auto r = I.buscar(leerConsulta(q), 10); return r.empty() ? wstring() : r[0].dir ? I.ruta(r[0].cual) : I.rutaArchivo(r[0].cual); };
    COMPROBAR(primero(L"CARTA") == P.documents + L"\\carta.docx");
    COMPROBAR(primero(L"informe tipo:documento").empty() && I.buscar(leerConsulta(L"informe >1mb"), 10).size() == 2);
    COMPROBAR(primero(L"informe en:descargas") == P.downloads + L"\\informe-grande (1).bin" && primero(L"informe en:downloads") == P.downloads + L"\\informe-grande (1).bin");
    COMPROBAR(I.buscar(leerConsulta(L"*.docx"), 10).size() == 4 && I.buscar(leerConsulta(L"*.docx -tesis"), 10).size() == 3);
    COMPROBAR(primero(L"tipo:carpeta zarrapastro") == P.roaming + L"\\Zarrapastro");
    COMPROBAR(I.buscar(leerConsulta(L"zarrapastro viejo:1m"), 10).size() == 1 && I.buscar(leerConsulta(L"config viejo:5a"), 10).empty());
    COMPROBAR(I.buscar(leerConsulta(L""), 10).empty() && leerConsulta(L">1,5gb").desde == 1610612736ULL && leerConsulta(L"\"dos palabras\"").con.size() == 1);
    COMPROBAR(leerConsulta(L"Canción").con[0] == "cancion" && leerConsulta(L"tipo:zip").tipo == T_COMPRIMIDO && leerConsulta(L"tipo:.psd").extensiones[0] == "psd");

    van();
    // ------------------------------------------------------- 3. limpiar de verdad lo que propone
    std::vector<Item*> sel;
    for (Category& c : a) for (Item& i : c.items) if (c.id != "comprimidos" || contains(i.path, L"entrega")) sel.push_back(&i);
    // El original y su copia a la vez, y un comprimido junto a la carpeta que lo justifica
    DelResult r = runDelete(sel);
    COMPROBAR(faltan("al limpiar") == 0);
    COMPROBAR(exists(P.downloads + L"\\informe-grande (1).bin"));  // «grandes» se llevaba el original
    COMPROBAR(!exists(P.temp + L"\\viejo.tmp") && !exists(web + L"node_modules") && !exists(P.roaming + L"\\Mensajes\\Cache") && !exists(D(L"Trabajo\\entrega.zip")));
    COMPROBAR(exists(P.temp + L"\\montaje\\boda.mp4") && !exists(P.temp + L"\\montaje\\x.tmp"));
    COMPROBAR(exists(P.documents + L"\\carta.docx"));
    COMPROBAR(!exists(P.roaming + L"\\Zarrapastro"));
    COMPROBAR(exists(web + L"dist\\hecho-a-mano.html") && r.freed > 1000000 && r.papelera > 0 && r.kept >= 2);
    const Total t = historyStats();
    COMPROBAR(t.cleanups == 1 && t.freed == r.freed && t.meses.size() == 1);
    COMPROBAR(readLog(400).size() > 8);

    // Un comprimido cuya copia extraida ya no es igual se queda
    {
        Category c;
        std::vector<ArcCand> cand;
        ArcCand q;
        std::uint64_t mt;
        DWORD at;
        for (const wchar_t* k : {L"cambiado", L"a-medias"}) {
            q.path = D((wstring(L"Trabajo\\") + k + L".zip").c_str()), q.stem = k, q.type = ARC_ZIP;
            fileInfo(q.path, q.size, mt, at);
            cand.push_back(q);
        }
        std::set<wstring> ya;
        scanArchives(c, cand, ya);
        COMPROBAR(!c.items.empty());  // por nombre y tamaño parecen extraidos…
        std::vector<Item*> s;
        for (Item& i : c.items) s.push_back(&i);
        r = runDelete(s);  // …pero su contenido no coincide
        COMPROBAR(r.ok == 0 && r.fail == s.size() && exists(D(L"Trabajo\\cambiado.zip")) && exists(D(L"Trabajo\\a-medias.zip")));
    }

    van();
    // ------------------------------------------------------- 4. el martillo: todo lo que hay, de las cuatro maneras
    vaciarCarpeta(R);
    montar();
    G.init();
    COMPROBAR(!G.revisar(D(L"atajo\\System32\\ntoskrnl.exe"), Modo::PERSONAL).empty() && !G.revisar(D(L"atajo\\System32"), Modo::RESTOS).empty());
    G.instalado(C(L"Program Files\\Editor"), L"Editor");
    G.vivo(C(L"Users\\ana\\AppData\\Local\\Programs\\Chat\\chat.exe"), L"Chat");
    for (const wstring& p : {P.local + L"\\pip\\cache", P.windir, P.profile, P.documents, C(L""), P.roaming}) G.cache(p);  // caches mal declaradas: no deben colar
    COMPROBAR(!G.revisar(P.documents + L"\\carta.docx", Modo::CACHE).empty() && !G.revisar(C(L"Windows\\System32\\ntoskrnl.exe"), Modo::CACHE).empty());
    WVec todo;
    for (const wstring& u : P.unidades) walk(u, [&](const wstring& p, const WIN32_FIND_DATAW&, int) { todo.push_back(p); return true; });
    todo.push_back(C(L"")), todo.push_back(join(R, L"C")), todo.push_back(D(L""));
    int permitidos = 0;
    for (const Modo m : {Modo::CACHE, Modo::PROYECTO, Modo::PERSONAL, Modo::RESTOS}) {
        std::vector<Item> it;
        for (const wstring& p : todo) {
            for (const wstring& q : {p, upper(p), p + L"\\", p + L"\\.", p + L"\\x\\..", p + L" ", L"\\\\?\\" + p}) {  // la misma, escrita con mala idea
                Item i;
                i.path = q, i.modo = m;
                it.push_back(i);
            }
        }
        std::vector<Item*> s;
        for (Item& i : it) s.push_back(&i);
        const DelResult d = runDelete(s);
        permitidos += (int)d.ok;
        COMPROBAR(faltan(m == Modo::CACHE ? "martillo de caches" : m == Modo::PROYECTO ? "martillo de proyectos" : m == Modo::PERSONAL ? "martillo de lo personal" : "martillo de restos", m == Modo::PERSONAL) == 0);
        vaciarCarpeta(R);  // el siguiente empieza con todo en su sitio
        montar();
    }
    std::printf("  %d rutas x 7 escrituras x 4 modos; %d borrados permitidos y nada importante perdido\n", (int)todo.size(), permitidos);
    COMPROBAR(permitidos > 20);
    COMPROBAR(!G.revisar(L"\\\\servidor\\cosas\\a.txt", Modo::PERSONAL).empty() && !G.revisar(L"C:\\a.txt:oculto", Modo::PERSONAL).empty() && !G.revisar(L"", Modo::PERSONAL).empty() && !G.revisar(L"C:", Modo::RESTOS).empty());

    van();
    // ------------------------------------------------------- 5. el registro: solo formas conocidas (no se borra nada)
    const HKEY CU = HKEY_CURRENT_USER, LM = HKEY_LOCAL_MACHINE;
    for (const wchar_t* k : {L"", L"Software", L"SOFTWARE\\Microsoft", L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion", L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", L"SOFTWARE\\Classes", L"SOFTWARE\\Classes\\CLSID", L"SOFTWARE\\Classes\\.exe",
                             L"SOFTWARE\\Classes\\exefile", L"SOFTWARE\\Classes\\Directory", L"SYSTEM", L"SYSTEM\\CurrentControlSet", L"SYSTEM\\CurrentControlSet\\Services", L"SYSTEM\\CurrentControlSet\\Services\\Tcpip", L"SYSTEM\\CurrentControlSet\\Services\\disk", L"SAM",
                             L"SECURITY", L"HARDWARE", L"SOFTWARE\\Policies", L"SOFTWARE\\WOW6432Node", L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon", L"Environment", L"Control Panel", L"Software\\Google", L"Software\\Prog\\a\\b\\c", L"Software\\\\Prog", L"Software\\Prog\\"})
        COMPROBAR(!revisarRegistro(LM, k, L"", false).empty() && !revisarRegistro(CU, k, L"", false).empty());
    COMPROBAR(!revisarRegistro(HKEY_CLASSES_ROOT, L"Software\\Prog", L"", false).empty() && !revisarRegistro(HKEY_USERS, L"Software\\Prog", L"", false).empty());
    COMPROBAR(revisarRegistro(CU, L"Software\\Prog", L"", false).empty() && revisarRegistro(CU, L"Software\\Marca\\Prog", L"", false).empty() && revisarRegistro(LM, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Prog_is1", L"", false).empty());
    COMPROBAR(revisarRegistro(CU, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Prog", true).empty() && !revisarRegistro(CU, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"", true).empty());
    COMPROBAR(!revisarRegistro(LM, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", L"SecurityHealth", true).empty() && !revisarRegistro(LM, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon", L"Shell", true).empty());

    van();
    // ------------------------------------------------------- 6. este ordenador, solo preguntando: aqui no se borra nada
    rutasDelEquipo();
    P.unidades.clear();
    G.init();
    G.ponerAlDia();
    int preguntas = 0, coladas = 0;
    auto nunca = [&](const wstring& p) {
        for (const Modo m : {Modo::CACHE, Modo::PROYECTO, Modo::PERSONAL, Modo::RESTOS}) {
            ++preguntas;
            if (G.revisar(p, m).empty()) { ++coladas; if (coladas < 10) std::printf("  dejaria borrar %s (modo %d)\n", toUtf8(p).c_str(), (int)m); }
        }
    };
    for (const wstring& p : {P.windir, P.sysdrive, P.profile, P.appdata, P.local, P.roaming, P.localLow, P.programData, P.pf, P.pf86, P.temp, P.desktop, P.documents, P.downloads, P.pictures, P.music, P.videos, P.users, P.publicDir, P.smUser, P.smAll}) if (!p.empty()) nunca(p);
    for (const wchar_t* d : {L"", L"System32", L"System32\\drivers", L"System32\\config", L"SysWOW64", L"Fonts", L"Boot"}) { WVec w; listDir(join(P.windir, d), w); for (const wstring& k : w) if (norm(k) != norm(P.windir + L"\\MEMORY.DMP")) nunca(k); }
    for (const auto& s : serviciosConRuta()) nunca(s.second);
    for (const Proceso& p : procesos()) nunca(p.exe), nunca(parentOf(p.exe));
    { WVec w; listDir(P.sysdrive, w); for (const wstring& k : w) { const wstring l = lower(nameOf(k)); if (l == L"windows" || startsWith(l, L"program") || l == L"users" || l == L"recovery" || endsWith(l, L".sys") || startsWith(l, L"boot")) nunca(k); } }
    std::printf("  %d preguntas sobre este ordenador, %d permitidas\n", preguntas, coladas);
    COMPROBAR(preguntas > 5000 && coladas == 0);

    van();
    // ------------------------------------------------------- 7. la Papelera de verdad, ida y vuelta, con un archivo mio
    {
        const wstring f = join(R, L"ida y vuelta.txt");
        crear(f, "vuelvo");
        wstring e;
        const bool fue = opt::enPapeleraDeWindows(f, e);
        COMPROBAR(fue && !exists(f));
        COMPROBAR(recuperar(f, e) && leer(f) == "vuelvo");
        COMPROBAR(!recuperar(f, e) && !e.empty());
    }
    // El arranque: se apaga y se enciende un nombre que no existe
    {
        Arranque q;
        q.nombre = q.valor = L"LIS prueba", q.hive = HKEY_CURRENT_USER, q.clave = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
        wstring e;
        COMPROBAR(ponerArranque(q, false, e) && ponerArranque(q, true, e));
        q.fijo = L"De seguridad";
        COMPROBAR(!ponerArranque(q, false, e) && e == q.fijo);
        q.fijo.clear(), q.clave = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run";
        COMPROBAR(!ponerArranque(q, false, e));
        RegDeleteKeyValueW(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run", L"LIS prueba");
        COMPROBAR(esDeSeguridad(L"SecurityHealth", L"C:\\Windows\\System32\\SecurityHealthSystray.exe", L"") && !esDeSeguridad(L"Discord", L"C:\\Users\\x\\Discord.exe", L"Discord Inc."));
    }
    vaciarCarpeta(R);
    CoUninitialize();
    std::printf("motor: %d comprobaciones, %d fallos\n", g_van, g_mal);
    return g_mal ? 1 : 0;
}
