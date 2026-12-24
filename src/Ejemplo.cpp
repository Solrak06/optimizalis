// Ejemplo.cpp - Un ordenador inventado, para las capturas y las pruebas de la interfaz. Nada de esto toca el disco.
#include "App.hpp"

#include <algorithm>

using namespace lis;

namespace {
const std::uint64_t MB = 1ull << 20, GB = 1ull << 30;
std::uint64_t hace(double dias) { return opt::nowFT() - (std::uint64_t)(dias * 864000000000.0); }

struct Hoja { std::wstring nombre; std::uint64_t bytes; double dias; };
struct Rama { std::wstring nombre; std::vector<Rama> ramas; std::vector<Hoja> hojas; };

// Archivos de relleno con tamaños creibles: siempre los mismos
std::vector<Hoja> serie(const std::wstring& base, const std::wstring& ext, int n, std::uint64_t total, double dias) {
    std::vector<Hoja> v;
    double suma = 0;
    std::vector<double> w;
    for (int i = 0; i < n; ++i) w.push_back(0.4 + ((i * 7919 + n * 31) % 97) / 60.0), suma += w.back();
    for (int i = 0; i < n; ++i) v.push_back({base + (i + 1 < 10 ? L"0" : L"") + std::to_wstring(i + 1) + ext, (std::uint64_t)((double)total * w[(std::size_t)i] / suma), dias + i * 0.7});
    return v;
}
std::vector<Hoja> mas(std::vector<Hoja> a, const std::vector<Hoja>& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

std::uint32_t texto8(const std::wstring& t) {
    const std::uint32_t en = (std::uint32_t)opt::I.nombres.size();
    opt::I.nombres += opt::toUtf8(t);
    opt::I.nombres += '\0';
    return en;
}
std::uint32_t segundos(double dias) { return (std::uint32_t)((hace(dias) - 116444736000000000ull) / 10000000ull); }

std::uint32_t planta(const Rama& r, std::uint32_t padre) {
    const std::uint32_t yo = (std::uint32_t)opt::I.dirs.size();
    opt::Carpeta c;
    c.padre = padre, c.nombre = texto8(r.nombre), c.primero = (std::uint32_t)opt::I.files.size(), c.cuantos = (std::uint32_t)r.hojas.size(), c.archivos = c.cuantos;
    for (const Hoja& h : r.hojas) {
        opt::Archivo a;
        a.carpeta = yo, a.nombre = texto8(h.nombre), a.bytes = h.bytes, a.fecha = segundos(h.dias), a.tipo = (std::uint8_t)opt::tipoDe(opt::extOf(h.nombre));
        c.bytes += a.bytes, c.fecha = std::max(c.fecha, a.fecha);
        opt::I.porTipo[a.tipo] += a.bytes;
        opt::I.files.push_back(a);
    }
    opt::I.dirs.push_back(c);
    std::uint32_t antes = 0;
    for (const Rama& q : r.ramas) {
        const std::uint32_t h = planta(q, yo);
        (antes ? opt::I.dirs[antes].hermano : opt::I.dirs[yo].hijo) = h, antes = h;
        opt::I.dirs[yo].bytes += opt::I.dirs[h].bytes, opt::I.dirs[yo].archivos += opt::I.dirs[h].archivos;
        opt::I.dirs[yo].fecha = std::max(opt::I.dirs[yo].fecha, opt::I.dirs[h].fecha);
    }
    return yo;
}
}  // namespace

void App::ponerEjemplo() {
    // ------------------------------------------------------------- el disco
    const std::wstring yo = L"C:\\Users\\Ana", loc = yo + L"\\AppData\\Local", roa = yo + L"\\AppData\\Roaming", des = yo + L"\\Downloads", doc = yo + L"\\Documents", pro = yo + L"\\Proyectos";
    const Rama C = {L"C:", {
        {L"Users", {{L"Ana", {
            {L"AppData", {
                {L"Local", {
                    {L"Temp", {{L"instalador-7f2a", {}, serie(L"parte", L".tmp", 9, 1300 * MB, 40)}, {L"exportado", {}, serie(L"cuadro", L".tmp", 24, 620 * MB, 22)}}, serie(L"~df", L".tmp", 30, 410 * MB, 12)},
                    {L"Google", {{L"Chrome", {{L"User Data", {{L"Default", {{L"Cache", {}, serie(L"f_0", L"", 60, 1700 * MB, 2)}, {L"Code Cache", {}, serie(L"js_", L"", 30, 540 * MB, 2)}}, {{L"Bookmarks", MB, 1}, {L"History", 48 * MB, 1}}}}, {}}}, {}}}, {}},
                    {L"pnpm-store", {{L"v3", {}, serie(L"paquete", L".tgz", 40, 2300 * MB, 60)}}, {}},
                    {L"NVIDIA", {{L"DXCache", {}, serie(L"sombra", L".nvph", 20, 900 * MB, 9)}}, {}},
                    {L"ms-playwright", {{L"chromium-1140", {}, serie(L"chromium", L".pak", 6, 760 * MB, 120)}, {L"webkit-2070", {}, serie(L"webkit", L".pak", 5, 430 * MB, 120)}}, {}}}, {}},
                {L"Roaming", {
                    {L"Discord", {{L"Cache", {}, serie(L"d_", L"", 22, 680 * MB, 3)}}, {}},
                    {L"Trazalia", {{L"modelos", {}, serie(L"modelo", L".dat", 5, 1100 * MB, 310)}, {L"registros", {}, serie(L"dia", L".log", 12, 90 * MB, 300)}}, {}}}, {}}}, {}},
            {L"Pictures", {{L"Verano en Cádiz", {}, serie(L"IMG_20", L".jpg", 80, 9 * GB, 160)}, {L"Boda de Marta", {}, serie(L"DSC_0", L".jpg", 60, 14 * GB, 400)}, {L"Móvil", {}, serie(L"foto", L".jpg", 90, 11 * GB, 30)}}, {}},
            {L"Videos", {{L"Cumpleaños", {}, serie(L"clip", L".mp4", 14, 22 * GB, 210)}, {L"Pantalla", {}, serie(L"grabacion", L".mp4", 8, 9 * GB, 45)}}, {{L"Montaje final.mp4", 6 * GB, 80}}},
            {L"Music", {{L"Discos", {}, serie(L"pista", L".flac", 70, 7 * GB, 700)}}, {}},
            {L"Documents", {{L"Piso", {}, mas(serie(L"factura", L".pdf", 24, 90 * MB, 200), {{L"Contrato de alquiler.pdf", 4 * MB, 420}, {L"Inventario del piso.xlsx", 2 * MB, 300}})},
                             {L"Curso", {}, mas(serie(L"tema", L".pptx", 14, 640 * MB, 90), {{L"Trabajo final.docx", 18 * MB, 34}, {L"Trabajo final (copia).docx", 18 * MB, 34}})},
                             {L"Máquinas", {}, {{L"Linux de pruebas.vdi", 19 * GB, 260}}}}, {{L"Presupuesto 2026.xlsx", 3 * MB, 12}, {L"Recetas.docx", 6 * MB, 50}}},
            {L"Downloads", {{L"plantillas", {}, serie(L"plantilla", L".pptx", 12, 380 * MB, 140)}},
                             {{L"plantillas.zip", 372 * MB, 140}, {L"Blender-instalador.msi", 390 * MB, 95}, {L"LibreOffice-instalador.msi", 356 * MB, 130}, {L"imagen-del-sistema.iso", 5900 * MB, 190}, {L"mapas-topograficos.zip", 1500 * MB, 170}, {L"apuntes.pdf", 34 * MB, 20}, {L"entradas concierto.pdf", MB, 8}}},
            {L"Proyectos", {{L"tienda", {{L"node_modules", {}, serie(L"lib", L".js", 120, 1450 * MB, 40)}, {L"src", {}, serie(L"vista", L".tsx", 40, 6 * MB, 5)}}, {{L"package.json", 4096, 5}, {L"package-lock.json", MB, 40}}},
                             {L"mapa-del-barrio", {{L".venv", {}, serie(L"mod", L".py", 90, 920 * MB, 75)}, {L"datos", {}, serie(L"calles", L".csv", 9, 310 * MB, 60)}}, {{L"requirements.txt", 2048, 75}}},
                             {L"juego", {{L"build", {}, serie(L"obj", L".o", 70, 780 * MB, 33)}, {L"arte", {}, serie(L"hoja", L".psd", 16, 2300 * MB, 28)}}, {{L"CMakeLists.txt", 4096, 33}}}}, {}},
            {L"Desktop", {}, {{L"Notas.txt", 9000, 1}, {L"Cartel de la feria.psd", 420 * MB, 26}}}}, {}}}, {}},
        {L"Program Files", {{L"Blender Foundation", {}, serie(L"blender", L".dll", 30, 1300 * MB, 95)}, {L"LibreOffice", {}, serie(L"office", L".dll", 40, 960 * MB, 130)}, {L"DaVinci Resolve", {}, serie(L"resolve", L".dll", 50, 4700 * MB, 220)},
                             {L"Krita", {}, serie(L"krita", L".dll", 24, 520 * MB, 320)}, {L"Audacity", {}, serie(L"aud", L".dll", 12, 110 * MB, 60)}}, {}},
        {L"Juegos", {{L"Valle de Bruma", {}, serie(L"mundo", L".pak", 18, 38 * GB, 25)}, {L"Carrera Nocturna", {}, serie(L"pista", L".pak", 14, 27 * GB, 240)}}, {}},
        {L"Windows", {{L"System32", {}, serie(L"sis", L".dll", 90, 14 * GB, 20)}, {L"WinSxS", {}, serie(L"comp", L".dll", 90, 11 * GB, 20)}, {L"SoftwareDistribution", {{L"Download", {}, serie(L"kb", L".cab", 10, 2600 * MB, 25)}}, {}}, {L"Logs", {}, serie(L"reg", L".log", 14, 300 * MB, 20)}}, {}},
        {L"Windows.old", {{L"Windows", {}, serie(L"viejo", L".dll", 40, 13 * GB, 19)}}, {}},
        {L"$Recycle.Bin", {}, serie(L"$R", L".bin", 9, 3100 * MB, 48)}},
        {{L"pagefile.sys", 8 * GB, 0.2}, {L"hiberfil.sys", 6 * GB, 0.4}}};
    opt::I.vaciar();
    opt::I.nombres.assign(1, '\0');
    opt::I.dirs.assign(1, opt::Carpeta());
    const std::uint32_t c = planta(C, 0);
    opt::I.dirs[0].hijo = c;
    opt::I.cuando = hace(0);
    opt::DriveInfo d;
    d.root = L"C:\\", d.nombre = L"Windows", d.total = 476ull * GB, d.freeB = d.total - opt::I.dirs[c].bytes - 21 * GB;
    discos = {d};

    // ------------------------------------------------------- lo que sobra
    grupos.clear();
    const auto grupo_ = [&](const char* id, const char* icono, const wchar_t* nombre_, const wchar_t* que, int nivel) {
        opt::Category q;
        q.id = id, q.icono = icono, q.name = nombre_, q.desc = que, q.level = nivel;
        grupos.push_back(q);
    };
    const auto cosa = [&](const std::wstring& ruta, const std::wstring& nota, opt::Modo m, std::uint64_t bytes = 0, double dias = 0, opt::Kind k = opt::Kind::Path) -> opt::Item& {
        opt::Item i;
        i.path = ruta, i.note = nota, i.modo = m, i.kind = k, i.size = bytes, i.fecha = dias ? hace(dias) : 0;
        if (const std::uint32_t en = k == opt::Kind::Path ? (opt::I.buscarCarpeta(ruta) ? opt::I.buscarCarpeta(ruta) : opt::I.buscarCarpeta(opt::parentOf(ruta))) : 0) {
            if (opt::norm(opt::I.ruta(en)) == opt::norm(ruta)) i.isDir = true, i.size = opt::I.dirs[en].bytes, i.fecha = 116444736000000000ull + opt::I.dirs[en].fecha * 10000000ull;
            else for (std::uint32_t f = opt::I.dirs[en].primero; f < opt::I.dirs[en].primero + opt::I.dirs[en].cuantos; ++f)
                if (opt::I.nombre(opt::I.files[f].nombre) == opt::nameOf(ruta)) i.size = opt::I.files[f].bytes, i.fecha = 116444736000000000ull + opt::I.files[f].fecha * 10000000ull;
        }
        grupos.back().items.push_back(i);
        return grupos.back().items.back();
    };
    using opt::Modo;
    grupo_("temporales", "clock", L"Temporales", L"Lo que dejan los programas al trabajar. Lo de los últimos 3 días no se toca.", opt::LV_SAFE);
    cosa(loc + L"\\Temp\\instalador-7f2a", L"Temporal", Modo::CACHE);
    cosa(loc + L"\\Temp\\exportado", L"Temporal", Modo::CACHE).keptFiles = 2;
    for (int i = 1; i <= 24; ++i) cosa(loc + L"\\Temp\\~df" + (i < 10 ? L"0" : L"") + std::to_wstring(i) + L".tmp", L"Temporal", Modo::CACHE);
    grupo_("navegadores", "globe", L"Navegadores", L"Copias de páginas ya vistas. Contraseñas, historial, marcadores y sesiones se quedan.", opt::LV_SAFE);
    cosa(loc + L"\\Google\\Chrome\\User Data\\Default\\Cache", L"Páginas e imágenes ya vistas", Modo::CACHE);
    cosa(loc + L"\\Google\\Chrome\\User Data\\Default\\Code Cache", L"Código de páginas ya preparado", Modo::CACHE);
    grupo_("aplicaciones", "app-window", L"Aplicaciones", L"Copias que cada aplicación vuelve a hacer. Tus cuentas y tus datos se quedan.", opt::LV_SAFE);
    cosa(roa + L"\\Discord\\Cache", L"Discord: imágenes y vídeos ya vistos", Modo::CACHE);
    grupo_("graficos", "gamepad-2", L"Gráficos de juegos", L"Sombreadores ya preparados. Se rehacen solos al jugar.", opt::LV_SAFE);
    cosa(loc + L"\\NVIDIA\\DXCache", L"Sombreadores de NVIDIA", Modo::CACHE);
    grupo_("desarrollo", "code", L"Paquetes de programación", L"Copias de paquetes ya instalados. Vuelven a bajarse si hacen falta.", opt::LV_SAFE);
    cosa(loc + L"\\pnpm-store\\v3", L"Paquetes de pnpm", Modo::CACHE);
    grupo_("windows", "layout-grid", L"Windows", L"Actualizaciones ya instaladas, informes de errores y registros.", opt::LV_SAFE);
    cosa(L"C:\\Windows\\SoftwareDistribution\\Download", L"Actualizaciones ya instaladas", Modo::CACHE);
    grupo_("proyectos", "folder-tree", L"Proyectos", L"node_modules, entornos y compilaciones que se rehacen con un comando. Si algo de dentro está en Git, no sale.", opt::LV_REVIEW);
    cosa(pro + L"\\tienda\\node_modules", L"Se rehace con npm install", Modo::PROYECTO);
    cosa(pro + L"\\mapa-del-barrio\\.venv", L"Se rehace con pip install -r requirements.txt", Modo::PROYECTO);
    cosa(pro + L"\\juego\\build", L"Se rehace al compilar", Modo::PROYECTO);
    grupo_("modelos", "package", L"Modelos y dependencias", L"Modelos, navegadores de pruebas y dependencias. Vuelven a bajarse, pero tardan.", opt::LV_REVIEW);
    cosa(loc + L"\\ms-playwright\\chromium-1140", L"Navegador de Playwright", Modo::CACHE);
    cosa(loc + L"\\ms-playwright\\webkit-2070", L"Navegador de Playwright", Modo::CACHE);
    grupo_("anterior", "history", L"Windows anterior", L"Lo que guarda Windows para volver a la versión de antes.", opt::LV_REVIEW);
    cosa(L"C:\\Windows.old", L"Si se quita, ya no se puede volver a la versión de antes", Modo::CACHE);
    grupo_("papelera", "trash-2", L"Papelera", L"Lo que ya tiraste, aquí o en Windows.", opt::LV_REVIEW);
    cosa(L"Lo que lleva más de 30 días", L"9 cosas. Lo más reciente se queda", Modo::CACHE, 3100 * MB, 48, opt::Kind::RecycleBin);
    grupo_("comprimidos", "file-archive", L"Comprimidos ya extraídos", L"Todo lo que llevan dentro está ya en una carpeta. Se va el comprimido y la carpeta se queda.", opt::LV_REVIEW);
    cosa(des + L"\\plantillas.zip", L"Está todo en Downloads\\plantillas", Modo::PERSONAL);
    grupo_("restos", "ghost", L"Restos de programas", L"Carpetas y entradas de programas que ya no están. Mira cada una: van a la Papelera.", opt::LV_REVIEW);
    cosa(roa + L"\\Trazalia", L"Solo quedan registros y cachés. Sin cambios desde hace 10 meses", Modo::RESTOS);
    grupo_("grandes", "hard-drive", L"Archivos grandes", L"Tuyos, de 500 MB o más. No salen vídeos, fotos ni audios, ni lo que hay en tus proyectos.", opt::LV_PERSONAL);
    cosa(doc + L"\\Máquinas\\Linux de pruebas.vdi", L"", Modo::PERSONAL).blocked = L"Es el disco de una máquina virtual";
    cosa(des + L"\\imagen-del-sistema.iso", L"Imagen de disco. La puedes volver a descargar", Modo::PERSONAL);
    cosa(des + L"\\mapas-topograficos.zip", L"Comprimido", Modo::PERSONAL);
    grupo_("descargas", "download", L"Descargas antiguas", L"Lo que lleva más de 60 días en Descargas, y los instaladores.", opt::LV_PERSONAL);
    cosa(des + L"\\Blender-instalador.msi", L"Instalador: Blender ya está instalado", Modo::PERSONAL);
    cosa(des + L"\\LibreOffice-instalador.msi", L"Instalador: LibreOffice ya está instalado", Modo::PERSONAL);
    grupo_("repetidos", "copy", L"Archivos repetidos", L"Copias en Descargas, o con nombre de copia, iguales byte a byte a otro archivo. El otro se queda.", opt::LV_PERSONAL);
    cosa(doc + L"\\Curso\\Trabajo final (copia).docx", L"Igual que Trabajo final.docx, que se queda", Modo::PERSONAL);
    for (opt::Category& q : grupos) std::stable_sort(q.items.begin(), q.items.end(), [](const opt::Item& a, const opt::Item& b) { return a.blocked.empty() != b.blocked.empty() ? a.blocked.empty() : a.size > b.size; });

    // ------------------------------------------------------- el ordenador
    const auto punto = [&](const char* id, const char* icono, const wchar_t* titulo, int nota, const std::wstring& estado, const wchar_t* porque, const wchar_t* boton_ = L"") {
        opt::Punto q;
        q.id = id, q.icono = icono, q.titulo = titulo, q.nota = nota, q.estado = estado, q.porque = porque, q.boton = boton_;
        puntos.push_back(q);
    };
    puntos.clear();
    punto("reinicio", "refresh-cw", L"Último reinicio", opt::ATENCION, L"Una actualización espera a que reinicies", L"Hasta entonces Windows la tiene a medias, y Optimizalis no toca sus archivos.");
    punto("arranque", "power", L"Al encender", opt::MEJORABLE, L"8 programas se abren solos y ahora ocupan " + tam(1610 * MB) + L" de memoria", L"Cada uno alarga el encendido y se queda ocupando memoria. Apaga los que no uses a diario: se pueden volver a encender.", L"Elegir cuáles");
    punto("disco", "hard-drive", L"Sitio en el disco de Windows", opt::BIEN, L"Quedan " + tam(d.freeB) + L" de " + tam(d.total), L"Windows tiene sitio de sobra para trabajar y actualizarse.");
    punto("memoria", "memory-stick", L"Memoria", opt::BIEN, L"En uso el 65 % de 16 GB", L"Lo que más ocupa: Chrome (2,9 GB), DaVinci Resolve (1,8 GB) y Discord (640 MB). Los programas que prometen «liberar memoria» solo hacen que Windows la vuelva a leer del disco; cerrar lo que no usas sí ayuda.", L"Ver cuáles");
    punto("salud", "shield-check", L"Salud del disco", opt::BIEN, L"Disco principal (SSD)", L"Windows no ve ningún fallo.");
    punto("trim", "gauge", L"Mantenimiento del SSD", opt::BIEN, L"TRIM está encendido", L"Windows le dice al SSD qué bloques están libres, y así no pierde velocidad. No necesita desfragmentarse.");
    punto("energia", "zap", L"Plan de energía", opt::BIEN, L"Equilibrado", L"El procesador puede ir a toda su velocidad cuando hace falta.");
    punto("hibernacion", "moon", L"Archivo de hibernación", opt::DATO, L"Ocupa 6 GB", L"Guarda tu sesión al hibernar y hace rápido el encendido. Mejor dejarlo.");
    punto("componentes", "layers", L"Componentes de Windows", opt::DATO, L"Windows los limpia solo una vez al mes", L"Si acabas de actualizar y te falta sitio, puedes adelantarlo con su propia herramienta. Tarda unos minutos.", L"Limpiar ahora");

    arranque.clear();
    const auto enciende = [&](const wchar_t* n, const wchar_t* emp, const wchar_t* exe, std::uint64_t mem, bool on, const wchar_t* fijo = L"", bool existe = true) {
        opt::Arranque q;
        q.nombre = n, q.empresa = emp, q.exe = std::wstring(L"C:\\Program Files\\") + exe, q.memoria = mem, q.activo = on, q.fijo = fijo, q.existe = existe, q.donde = L"Al iniciar tu sesión";
        arranque.push_back(q);
    };
    enciende(L"Discord", L"Discord Inc.", L"Discord\\Discord.exe", 640 * MB, true);
    enciende(L"Steam", L"Valve Corporation", L"Steam\\steam.exe", 380 * MB, true);
    enciende(L"Spotify", L"Spotify AB", L"Spotify\\Spotify.exe", 290 * MB, true);
    enciende(L"Ayudante de la impresora", L"", L"Impresora\\ayuda.exe", 60 * MB, true);
    enciende(L"Copia de fotos", L"Estudio Farol", L"Copia\\copia.exe", 110 * MB, true);
    enciende(L"Mando de la cámara", L"", L"Camara\\mando.exe", 70 * MB, true);
    enciende(L"Notas rápidas", L"", L"Notas\\notas.exe", 60 * MB, true);
    enciende(L"Trazalia", L"", L"Trazalia\\trazalia.exe", 0, true, L"", false);
    enciende(L"OneDrive", L"Microsoft Corporation", L"OneDrive\\OneDrive.exe", 150 * MB, false);
    enciende(L"Seguridad de Windows", L"Microsoft Corporation", L"Windows Defender\\SecurityHealthSystray.exe", 12 * MB, true, L"Protege tu ordenador");
    enciende(L"Audio de la placa", L"Realtek", L"Realtek\\RtkAudUService64.exe", 9 * MB, true, L"Controlador del sonido");
    memoria.clear();
    for (const auto& q : {std::make_pair(L"Google Chrome", 2970), std::make_pair(L"DaVinci Resolve", 1840), std::make_pair(L"Discord", 640), std::make_pair(L"Steam", 380), std::make_pair(L"Spotify", 290), std::make_pair(L"Explorador de Windows", 260), std::make_pair(L"Antivirus de Windows", 230), std::make_pair(L"OneDrive", 150), std::make_pair(L"Ayudante de la impresora", 60)}) {
        opt::Proceso m;
        m.nombre = q.first, m.exe = q.second == 2970 ? L"C:\\Program Files\\Google\\Chrome\\chrome.exe" : L"", m.cuantos = q.second > 2000 ? 24 : q.second > 500 ? 6 : q.second > 280 ? 3 : 1, m.bytes = (std::uint64_t)q.second * MB;
        memoria.push_back(m);
    }

    // --------------------------------------------------------- programas
    programas.clear();
    const auto instala = [&](const wchar_t* n, const wchar_t* emp, const wchar_t* ver, std::uint64_t mb, double dias) {
        opt::Programa q;
        q.u.name = n, q.u.publisher = emp, q.u.version = ver, q.u.location = std::wstring(L"C:\\Program Files\\") + n, q.bytes = mb * MB, q.usado = dias ? hace(dias) : 0;
        programas.push_back(q);
    };
    instala(L"Valle de Bruma", L"Estudio Farol", L"1.4", 38912, 3), instala(L"Carrera Nocturna", L"Estudio Farol", L"2.0", 27648, 236), instala(L"DaVinci Resolve", L"Blackmagic Design", L"20.1", 4700, 2);
    instala(L"Blender", L"Blender Foundation", L"5.2", 1300, 9), instala(L"LibreOffice", L"The Document Foundation", L"26.2", 960, 1), instala(L"Discord", L"Discord Inc.", L"", 810, 0.2);
    instala(L"Google Chrome", L"Google LLC", L"", 690, 0.1), instala(L"Krita", L"Krita Foundation", L"5.3", 520, 318), instala(L"Inkscape", L"Inkscape Project", L"1.5", 430, 412);
    instala(L"Audacity", L"Audacity Team", L"4.0", 110, 57), instala(L"VLC", L"VideoLAN", L"3.0", 180, 14), instala(L"7-Zip", L"Igor Pavlov", L"26.01", 6, 5);
    instala(L"Corvalis", L"LIS", L"4.0", 4, 0.3), instala(L"Vesperalis", L"LIS", L"3.1", 3, 0.6), instala(L"Ayudante de la impresora", L"", L"2.3", 0, 0);
    filtrarProgramas();

    // --------------------------------------------------------- historial
    SYSTEMTIME t;
    GetLocalTime(&t);
    total = opt::Total();
    const int meses[12] = {0, 6, 0, 11, 4, 0, 19, 8, 3, 14, 0, 9};
    for (int i = 0; i < 12; ++i) {
        const int m = t.wYear * 12 + t.wMonth - 1 - (11 - i);
        wchar_t b[16];
        swprintf(b, 16, L"%04d-%02d", m / 12, m % 12 + 1);
        if (meses[i]) total.meses.push_back({b, (std::uint64_t)meses[i] * GB}), total.freed += (std::uint64_t)meses[i] * GB, ++total.cleanups;
    }
    historial.clear();
    const auto apunta = [&](double dias, int min, const wchar_t* accion, const wchar_t* tam_, const std::wstring& ruta, const wchar_t* copia = L"") {
        FILETIME f, l;
        const std::uint64_t u = hace(dias);
        f.dwLowDateTime = (DWORD)u, f.dwHighDateTime = (DWORD)(u >> 32);
        FileTimeToLocalFileTime(&f, &l);
        SYSTEMTIME q;
        FileTimeToSystemTime(&l, &q);
        wchar_t b[32];
        swprintf(b, 32, L"%04d-%02d-%02d 19:%02d:00", q.wYear, q.wMonth, q.wDay, min);
        historial.push_back({b, accion, tam_, ruta, copia});
    };
    apunta(3, 42, L"RESUMEN", L"9,1 GB", L"31 cosas quitadas, 1 sin tocar");
    apunta(3, 42, L"PAPELERA", L"4,2 GB", des + L"\\copia-del-movil.zip");
    apunta(3, 41, L"PAPELERA", L"812 MB", des + L"\\editor-instalador.exe");
    apunta(3, 41, L"ELIMINADO", L"2,6 GB", loc + L"\\Google\\Chrome\\User Data\\Default\\Cache");
    apunta(3, 40, L"PROTEGIDO", L"", loc + L"\\Temp\\sesion-abierta");
    apunta(3, 40, L"REGISTRO", L"", L"HKCU\\Software\\EditorViejo", L"copias\\editor.reg");
    apunta(3, 40, L"ELIMINADO", L"1,4 GB", pro + L"\\tienda\\.next");
    apunta(41, 5, L"RESUMEN", L"14 GB", L"212 cosas quitadas");
    apunta(41, 4, L"ELIMINADO", L"11 GB", L"C:\\Windows\\SoftwareDistribution\\Download");
    apunta(41, 3, L"ELIMINADO", L"3 GB", loc + L"\\Temp");
    enPapelera = {opt::norm(des + L"\\copia-del-movil.zip"), opt::norm(des + L"\\editor-instalador.exe")};
    p.protegidas = {doc + L"\\Piso"};
    equipoVisto = programasVistos = true;
    terminado();
    reglaDesde = reglaHasta;
}
