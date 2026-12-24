// Indice.cpp - Recorre los discos con varios hilos y responde a las busquedas.
#include "Indice.hpp"

#include <algorithm>
#include <condition_variable>
#include <map>
#include <set>
#include <thread>

namespace opt {
Indice I;

namespace {
std::uint32_t segundos(const FILETIME& f) {
    const std::uint64_t t = ftToU(f) / 10000000ULL;
    return t > 11644473600ULL ? (std::uint32_t)std::min<std::uint64_t>(t - 11644473600ULL, 0xFFFFFFFFu) : 0;
}
std::uint32_t ahora() {
    FILETIME f;
    GetSystemTimeAsFileTime(&f);
    return segundos(f);
}
// Minusculas y sin tildes, directamente sobre UTF-8: se hace con cada nombre en cada busqueda
void plano(const char* p, std::string& r) {
    r.clear();
    for (; *p; ++p) {
        const unsigned char c = (unsigned char)*p;
        if (c >= 'A' && c <= 'Z') r += (char)(c + 32);
        else if (c == 0xC3 && p[1]) {
            static const char* A = "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
            r += A[(unsigned char)*++p & 63];
        } else if (c == 0xCC && ((unsigned char)p[1] >= 0x80)) ++p;  // tilde suelta (nombres de Mac)
        else r += (char)c;
    }
}
std::string plano(const wstring& t) {
    std::string r;
    plano(toUtf8(t).c_str(), r);
    return r;
}
}  // namespace

const wchar_t* nombreTipo(int t) {
    static const wchar_t* N[] = {L"Otros", L"Vídeos", L"Imágenes", L"Audio", L"Documentos", L"Comprimidos", L"Instaladores", L"Programas", L"Código", L"Discos virtuales"};
    return t >= 0 && t < N_TIPOS ? N[t] : N[0];
}
int tipoDe(const wstring& e) {
    static const std::map<wstring, int> M = [] {
        std::map<wstring, int> m;
        auto pon = [&](int t, const wchar_t* l) {
            wstring x;
            for (const wchar_t* p = l;; ++p) {
                if (*p && *p != L' ') { x += *p; continue; }
                if (!x.empty()) m[L"." + x] = t, x.clear();
                if (!*p) break;
            }
        };
        pon(T_IMAGEN, L"jpg jpeg jfif png gif webp bmp tif tiff heic heif avif dng raw cr2 cr3 nef arw orf rw2 raf svg ico psd psb ai kra xcf clip afphoto afdesign exr hdr tga dds");
        pon(T_AUDIO, L"mp3 wav flac m4a aac ogg oga opus wma aiff aif alac ape amr mid midi");
        pon(T_DOCUMENTO, L"pdf doc docx odt rtf txt md xls xlsx xlsm ods csv ppt pptx odp epub mobi azw3 tex pages numbers key pst ost one");
        pon(T_COMPRIMIDO, L"zip rar 7z tar gz tgz bz2 xz zst cab lz4 br");
        pon(T_INSTALADOR, L"msi msix msixbundle appx appxbundle iso img dmg apk deb rpm pkg");
        pon(T_PROGRAMA, L"exe dll sys ocx drv pak bin dat lib so pyd node cpl scr winmd mui nls");
        pon(T_CODIGO, L"c cc cpp h hpp cs java kt py ipynb js mjs cjs ts tsx jsx html htm css scss json xml yml yaml toml rs go rb php lua luau sh ps1 bat sql swift map o obj a pdb gch pch class pyc");
        pon(T_DISCO, L"vhdx vhd avhdx vdi vmdk qcow2 vma ova");
        return m;
    }();
    if (e.empty()) return T_OTRO;
    if (isMediaFile(L"x" + e)) {
        const auto q = M.find(e);
        return q != M.end() ? q->second : T_VIDEO;
    }
    const auto q = M.find(e);
    return q == M.end() ? T_OTRO : q->second;
}

void Indice::vaciar() {
    dirs.clear(), files.clear(), nombres.clear(), tablas_.clear();
    std::fill(porTipo, porTipo + N_TIPOS, 0);
    cuando = 0;
}
bool Indice::hacer(const WVec& unidades) {
    vaciar();
    dirs.reserve(200000), files.reserve(1000000), nombres.reserve(32u << 20);
    nombres += '\0';
    dirs.push_back(Carpeta());
    struct Tarea { std::uint32_t cual; wstring ruta; };
    std::vector<Tarea> cola;
    auto apuntar = [&](const std::string& n) {
        const std::uint32_t en = (std::uint32_t)nombres.size();
        nombres += n;
        nombres += '\0';
        return en;
    };
    std::uint32_t ultima = 0;
    for (const wstring& u : unidades) {
        Carpeta c;
        c.nombre = apuntar(toUtf8(stripSlash(u).size() == 3 ? u.substr(0, 2) : stripSlash(u)));
        const std::uint32_t en = (std::uint32_t)dirs.size();
        dirs.push_back(c);
        if (ultima) dirs[ultima].hermano = en; else dirs[0].hijo = en;
        ultima = en;
        cola.push_back({en, u});
    }
    std::mutex mx;
    std::condition_variable hayMas;
    int trabajando = 0;
    auto hilo = [&] {
        struct Uno { std::string nombre; std::uint64_t bytes; std::uint32_t fecha; std::uint8_t tipo; std::uint16_t marcas; };
        std::vector<Uno> ds, fs;
        std::unique_lock<std::mutex> l(mx);
        for (;;) {
            hayMas.wait(l, [&] { return !cola.empty() || !trabajando || g_work.stop; });
            if (g_work.stop || cola.empty()) break;
            const Tarea t = cola.back();
            cola.pop_back();
            ++trabajando;
            l.unlock();
            ds.clear(), fs.clear();
            WIN32_FIND_DATAW fd;
            HANDLE h = FindFirstFileExW(lp(join(t.ruta, L"*")).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
            const bool sin = h == INVALID_HANDLE_VALUE;
            if (!sin) {
                do {
                    if (isDots(fd.cFileName)) continue;
                    std::uint16_t m = 0;
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) m |= M_OCULTO;
                    if (cloudOnly(fd.dwFileAttributes)) m |= M_NUBE;
                    const bool enlace = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && !(m & M_NUBE) && (fd.dwReserved0 == IO_REPARSE_TAG_SYMLINK || fd.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT);
                    if (enlace) m |= M_ENLACE;
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ds.push_back({toUtf8(fd.cFileName), 0, segundos(fd.ftLastWriteTime), 0, m});
                    else fs.push_back({toUtf8(fd.cFileName), enlace ? 0 : fdSize(fd), segundos(fd.ftLastWriteTime), (std::uint8_t)tipoDe(extOf(fd.cFileName)), m});
                } while (FindNextFileW(h, &fd));
                FindClose(h);
            }
            tick(t.ruta);
            g_work.count.fetch_add(fs.size(), std::memory_order_relaxed);
            l.lock();
            if (sin) dirs[t.cual].marcas |= M_SIN_ACCESO;
            dirs[t.cual].primero = (std::uint32_t)files.size();
            dirs[t.cual].cuantos = (std::uint32_t)fs.size();
            for (const Uno& u : fs) {
                Archivo a;
                a.carpeta = t.cual, a.nombre = apuntar(u.nombre), a.bytes = u.bytes, a.fecha = u.fecha, a.tipo = u.tipo, a.marcas = (std::uint8_t)u.marcas;
                files.push_back(a);
            }
            for (const Uno& u : ds) {
                Carpeta c;
                c.padre = t.cual, c.nombre = apuntar(u.nombre), c.fecha = u.fecha, c.marcas = u.marcas;
                const std::uint32_t en = (std::uint32_t)dirs.size();
                c.hermano = dirs[t.cual].hijo;
                dirs.push_back(c);
                dirs[t.cual].hijo = en;
                if (!(u.marcas & (M_ENLACE | M_NUBE))) cola.push_back({en, join(t.ruta, fromUtf8(u.nombre))});
            }
            --trabajando;
            hayMas.notify_all();
        }
        hayMas.notify_all();
    };
    std::vector<std::thread> hilos;
    const unsigned n = std::max(2u, std::min(16u, std::thread::hardware_concurrency()));  // casi todo es esperar al disco
    for (unsigned i = 0; i < n; ++i) hilos.emplace_back(hilo);
    for (auto& t : hilos) t.join();
    if (g_work.stop) return vaciar(), false;
    // Una carpeta siempre va detras de la que la contiene: de atras adelante, los totales salen solos
    std::vector<std::uint32_t> nueva(dirs.size());  // la fecha de una carpeta es la de lo mas nuevo que guarda
    for (std::size_t i = dirs.size(); i-- > 1;) {
        Carpeta& c = dirs[i];
        if (nueva[i] || c.cuantos) c.fecha = nueva[i];
        for (std::uint32_t k = c.primero; k < c.primero + c.cuantos; ++k) {
            if (!(files[k].marcas & M_NUBE)) c.bytes += files[k].bytes, porTipo[files[k].tipo] += files[k].bytes;
            c.fecha = std::max(c.fecha, files[k].fecha);
        }
        c.archivos += c.cuantos;
        Carpeta& p = dirs[c.padre];
        p.bytes += c.bytes;
        p.archivos += c.archivos;
        nueva[c.padre] = std::max(nueva[c.padre], c.fecha);
    }
    cuando = nowFT();
    return true;
}

wstring Indice::nombre(std::uint32_t en) const { return fromUtf8(&nombres[en]); }
wstring Indice::ruta(std::uint32_t c) const {
    if (!c || c >= dirs.size()) return L"";
    std::vector<std::uint32_t> v;
    for (std::uint32_t i = c; i; i = dirs[i].padre) v.push_back(i);
    wstring r;
    for (std::size_t i = v.size(); i-- > 0;) r += (r.empty() ? L"" : L"\\") + nombre(dirs[v[i]].nombre);
    return r.size() == 2 ? r + L"\\" : r;
}
wstring Indice::rutaArchivo(std::uint32_t a) const { return a < files.size() ? join(ruta(files[a].carpeta), nombre(files[a].nombre)) : L""; }

// `b` ya en minusculas. Lo normal es que baste con ASCII, sin convertir nada
static bool mismoNombre(const char* p, const std::string& b) {
    std::size_t i = 0;
    for (; p[i] && i < b.size(); ++i) {
        const unsigned char a = (unsigned char)p[i];
        if (a >= 128) return toUtf8(lower(fromUtf8(p))) == b;
        if ((char)(a >= 'A' && a <= 'Z' ? a + 32 : a) != b[i]) return false;
    }
    return !p[i] && i == b.size();
}
// `nombre_` en minusculas. Con miles de hermanas (la carpeta Temp) se busca en una tabla, que se hace una vez
std::uint32_t Indice::hija(std::uint32_t c, const std::string& nombre_) const {
    std::uint32_t h = dirs[c].hijo;
    for (int k = 0; h && k < 64; ++k, h = dirs[h].hermano) if (mismoNombre(&nombres[dirs[h].nombre], nombre_)) return h;
    if (!h) return 0;
    std::lock_guard<std::mutex> l(mxTablas_);
    auto t = tablas_.find(c);
    if (t == tablas_.end()) {
        t = tablas_.emplace(c, std::unordered_map<std::string, std::uint32_t>()).first;
        for (std::uint32_t q = dirs[c].hijo; q; q = dirs[q].hermano) t->second.emplace(toUtf8(lower(nombre(dirs[q].nombre))), q);
    }
    const auto q = t->second.find(nombre_);
    return q == t->second.end() || !dirs[q->second].nombre ? 0 : q->second;
}

std::uint32_t Indice::buscarCarpeta(const wstring& ruta_) const {
    if (dirs.empty()) return 0;
    const wstring n = norm(ruta_);
    std::uint32_t c = 0;
    std::size_t de = 0;
    for (std::uint32_t u = dirs[0].hijo; u; u = dirs[u].hermano) {
        const wstring r = norm(nombre(dirs[u].nombre));
        if (inside(n, r) && r.size() > de) c = u, de = r.size();
    }
    while (c && de < n.size()) {
        const std::size_t a = de + 1, b = n.find(L'\\', a);
        const wstring parte = n.substr(a, b == wstring::npos ? wstring::npos : b - a);
        if (parte.empty()) break;
        c = hija(c, toUtf8(parte));
        de = b == wstring::npos ? n.size() : b;
    }
    return c;
}
std::vector<std::uint32_t> Indice::hijas(std::uint32_t c) const {
    std::vector<std::uint32_t> v;
    if (c < dirs.size())
        for (std::uint32_t h = dirs[c].hijo; h; h = dirs[h].hermano) v.push_back(h);
    std::sort(v.begin(), v.end(), [&](std::uint32_t a, std::uint32_t b) { return dirs[a].bytes > dirs[b].bytes; });
    return v;
}
SizeInfo Indice::medir(std::uint32_t c, Modo m) const {
    SizeInfo s;
    std::vector<std::uint32_t> pila = {c};
    std::uint32_t nueva = 0;
    while (!pila.empty()) {
        const std::uint32_t q = pila.back();
        pila.pop_back();
        for (std::uint32_t k = dirs[q].primero; k < dirs[q].primero + dirs[q].cuantos; ++k) {
            const Archivo& a = files[k];
            nueva = std::max(nueva, a.fecha);
            const std::uint64_t b = a.marcas & M_NUBE ? 0 : a.bytes;
            if (intocable(nombre(a.nombre), m)) { s.keptFiles++, s.keptBytes += b; continue; }
            s.bytes += b;
            s.files++;
            if (a.tipo == T_PROGRAMA && !s.hasExe) { const wstring e = extOf(nombre(a.nombre)); s.hasExe = e == L".exe" || e == L".dll"; }
        }
        for (std::uint32_t h = dirs[q].hijo; h; h = dirs[h].hermano) pila.push_back(h);
    }
    if (nueva) s.newest = (nueva + 11644473600ULL) * 10000000ULL;
    return s;
}
void Indice::quitar(const wstring& r) {
    if (dirs.empty()) return;
    std::uint32_t c = buscarCarpeta(r);
    std::uint64_t b = 0;
    std::uint32_t n = 0, sube = 0;
    if (c) {
        b = dirs[c].bytes, n = dirs[c].archivos, sube = dirs[c].padre;
        std::vector<std::uint32_t> pila = {c};
        while (!pila.empty()) {
            const std::uint32_t q = pila.back();
            pila.pop_back();
            for (std::uint32_t k = dirs[q].primero; k < dirs[q].primero + dirs[q].cuantos; ++k) files[k].bytes = 0, files[k].nombre = 0;
            dirs[q].bytes = 0, dirs[q].archivos = 0, dirs[q].cuantos = 0;
            for (std::uint32_t h = dirs[q].hijo; h; h = dirs[h].hermano) pila.push_back(h);
            dirs[q].hijo = 0;
        }
        std::uint32_t* p = &dirs[sube].hijo;
        while (*p && *p != c) p = &dirs[*p].hermano;
        if (*p) *p = dirs[c].hermano;
        dirs[c].nombre = 0;
    } else {
        sube = buscarCarpeta(parentOf(r));
        if (!sube) return;
        const std::string q = toUtf8(lower(nameOf(r)));
        for (std::uint32_t k = dirs[sube].primero; k < dirs[sube].primero + dirs[sube].cuantos; ++k)
            if (files[k].nombre && mismoNombre(&nombres[files[k].nombre], q)) {
                b = files[k].marcas & M_NUBE ? 0 : files[k].bytes, n = 1;
                files[k].bytes = 0, files[k].nombre = 0;
                break;
            }
    }
    for (; sube; sube = dirs[sube].padre) dirs[sube].bytes -= std::min(b, dirs[sube].bytes), dirs[sube].archivos -= std::min(n, dirs[sube].archivos);
}
void Indice::marcar(const wstring& r) {
    const std::uint32_t c = buscarCarpeta(r);
    if (c) dirs[c].marcas |= M_LIBERA;
}

// ---------------------------------------------------------------- la consulta
Consulta leerConsulta(const wstring& t) {
    Consulta c;
    WVec v;
    wstring cur;
    bool comillas = false;
    for (const wchar_t q : t + L" ") {
        if (q == L'"') comillas = !comillas;
        else if ((q == L' ' || q == L'\t') && !comillas) { if (!cur.empty()) v.push_back(cur); cur.clear(); }
        else cur += q;
    }
    if (!cur.empty()) v.push_back(cur);
    auto bytes = [](const std::string& s) {
        std::string n;
        std::size_t i = 0;
        for (; i < s.size() && (isdigit((unsigned char)s[i]) || s[i] == '.' || s[i] == ','); ++i) n += s[i] == ',' ? '.' : s[i];
        const std::string u = s.substr(i);
        const double k = u[0] == 'k' ? 1024.0 : u[0] == 'g' ? 1073741824.0 : u[0] == 't' ? 1099511627776.0 : u == "b" ? 1.0 : 1048576.0;
        return (std::uint64_t)(std::atof(n.c_str()) * k);
    };
    auto hace = [](const std::string& s) -> std::uint32_t {  // «6m», «90d», «2a», o un año
        const int n = std::atoi(s.c_str());
        if (n <= 0) return 0;
        const char u = s.back();
        if (n >= 1980 && n < 2200) { SYSTEMTIME a = {}; a.wYear = (WORD)n, a.wMonth = 1, a.wDay = 1; FILETIME f; SystemTimeToFileTime(&a, &f); return segundos(f); }
        const std::uint32_t dias = n * (u == 'a' || u == 'y' ? 365u : u == 'm' ? 30u : u == 's' || u == 'w' ? 7u : 1u), a = ahora();
        return a > dias * 86400u ? a - dias * 86400u : 1;
    };
    static const std::map<std::string, int> TIPOS = {{"video", T_VIDEO}, {"videos", T_VIDEO}, {"imagen", T_IMAGEN}, {"imagenes", T_IMAGEN}, {"foto", T_IMAGEN}, {"fotos", T_IMAGEN}, {"audio", T_AUDIO},
        {"musica", T_AUDIO}, {"documento", T_DOCUMENTO}, {"documentos", T_DOCUMENTO}, {"comprimido", T_COMPRIMIDO}, {"comprimidos", T_COMPRIMIDO}, {"zip", T_COMPRIMIDO}, {"instalador", T_INSTALADOR},
        {"instaladores", T_INSTALADOR}, {"programa", T_PROGRAMA}, {"programas", T_PROGRAMA}, {"codigo", T_CODIGO}, {"disco", T_DISCO}, {"discos", T_DISCO}};
    for (const wstring& w : v) {
        const std::string p = plano(w);
        const std::size_t d = p.find(':');
        const std::string k = d == std::string::npos ? "" : p.substr(0, d), x = d == std::string::npos ? "" : p.substr(d + 1);
        if (p.size() > 1 && (p[0] == '>' || p[0] == '<') && isdigit((unsigned char)p[1])) (p[0] == '>' ? c.desde : c.hasta) = bytes(p.substr(1));
        else if (k == "tipo" && !x.empty()) {
            if (x == "carpeta" || x == "carpetas") c.soloCarpetas = true;
            else if (TIPOS.count(x)) c.tipo = TIPOS.at(x);
            else c.extensiones.push_back(x[0] == '.' ? x.substr(1) : x);
        } else if (k == "en" && !x.empty()) {
            c.en = x;
            // Windows enseña «Descargas», pero en el disco se llama Downloads
            static const std::pair<const char*, const char*> N[] = {{"descargas", "downloads"}, {"documentos", "documents"}, {"imagenes", "pictures"}, {"videos", "videos"}, {"musica", "music"}, {"escritorio", "desktop"}, {"usuarios", "users"}, {"archivos de programa", "program files"}};
            for (const auto& q : N) if (x == q.first) c.enOtro = q.second; else if (x == q.second) c.enOtro = q.first;
        }
        else if ((k == "viejo" || k == "antes") && !x.empty()) c.antes = hace(x);
        else if ((k == "nuevo" || k == "desde" || k == "despues") && !x.empty()) c.despues = hace(x);
        else if (p.size() > 2 && p[0] == '*' && p[1] == '.' && p.find_first_of("*?", 2) == std::string::npos) c.extensiones.push_back(p.substr(2));
        else if (p.size() > 1 && p[0] == '-') c.sin.push_back(p.substr(1));
        else {
            std::string q = p;
            q.erase(std::remove(q.begin(), q.end(), '*'), q.end());
            if (q.empty()) continue;
            c.con.push_back(q);
        }
        c.vacia = false;
    }
    return c;
}

std::vector<Hallazgo> Indice::buscar(const Consulta& c, std::size_t maximo, std::size_t* total) const {
    std::vector<Hallazgo> r;
    if (total) *total = 0;
    if (c.vacia || dirs.empty()) return r;
    // Que carpetas estan «en:»: la suya o una por encima
    std::vector<char> vale;
    if (!c.en.empty()) {
        vale.assign(dirs.size(), 0);
        std::string p;
        for (std::size_t i = 1; i < dirs.size(); ++i) {
            if (vale[dirs[i].padre]) { vale[i] = 1; continue; }
            plano(&nombres[dirs[i].nombre], p);
            vale[i] = p.find(c.en) != std::string::npos || (!c.enOtro.empty() && p == c.enOtro);
        }
    }
    const bool deArchivo = c.tipo >= 0 || !c.extensiones.empty();
    auto puntua = [&](const std::string& p) {
        int s = c.con.empty() ? 1 : 0;
        for (const std::string& q : c.con) {
            const std::size_t en = p.find(q);
            if (en == std::string::npos) return 0;
            const bool limpio = en == 0 || !isalnum((unsigned char)p[en - 1]);
            const std::size_t fin = en + q.size(), punto = p.rfind('.');
            s += p == q || (en == 0 && fin == punto) ? 100 : en == 0 ? 60 : limpio ? 40 : 10;
        }
        for (const std::string& q : c.sin) if (p.find(q) != std::string::npos) return 0;
        return s;
    };
    const unsigned n = std::max(1u, std::min(4u, std::thread::hardware_concurrency()));
    std::vector<std::vector<Hallazgo>> partes(n);
    std::vector<std::thread> hilos;
    for (unsigned t = 0; t < n; ++t)
        hilos.emplace_back([&, t] {
            std::string p;
            if (!c.soloCarpetas)
                for (std::size_t i = files.size() * t / n; i < files.size() * (t + 1) / n; ++i) {
                    const Archivo& a = files[i];
                    if (!a.nombre || a.bytes < c.desde || (c.hasta && a.bytes > c.hasta) || (c.antes && a.fecha >= c.antes) || (c.despues && a.fecha < c.despues)) continue;
                    if (c.tipo >= 0 && a.tipo != c.tipo) continue;
                    if (!vale.empty() && !vale[a.carpeta]) continue;
                    plano(&nombres[a.nombre], p);
                    if (!c.extensiones.empty()) {
                        const std::size_t d = p.rfind('.');
                        if (d == std::string::npos || std::find(c.extensiones.begin(), c.extensiones.end(), p.substr(d + 1)) == c.extensiones.end()) continue;
                    }
                    if (const int s = puntua(p)) partes[t].push_back({false, (std::uint32_t)i, s, a.bytes, a.fecha});
                }
            if (!deArchivo && (!c.con.empty() || c.soloCarpetas))
                for (std::size_t i = std::max<std::size_t>(1, dirs.size() * t / n); i < dirs.size() * (t + 1) / n; ++i) {
                    const Carpeta& d = dirs[i];
                    if (!d.nombre || d.bytes < c.desde || (c.hasta && d.bytes > c.hasta) || (c.antes && d.fecha >= c.antes) || (c.despues && d.fecha < c.despues)) continue;
                    if (!vale.empty() && !vale[d.padre]) continue;
                    plano(&nombres[d.nombre], p);
                    if (const int s = puntua(p)) partes[t].push_back({true, (std::uint32_t)i, s + 5, d.bytes, d.fecha});
                }
        });
    for (auto& h : hilos) h.join();
    for (auto& p : partes) r.insert(r.end(), p.begin(), p.end());
    if (total) *total = r.size();
    auto antes = [&](const Hallazgo& a, const Hallazgo& b) {
        if (c.orden == 2 && a.fecha != b.fecha) return a.fecha > b.fecha;
        if (c.orden == 0 && a.puntos != b.puntos) return a.puntos > b.puntos;
        return a.bytes != b.bytes ? a.bytes > b.bytes : a.cual < b.cual;
    };
    if (r.size() > maximo) {
        std::partial_sort(r.begin(), r.begin() + (std::ptrdiff_t)maximo, r.end(), antes);
        r.resize(maximo);
    } else std::sort(r.begin(), r.end(), antes);
    return r;
}
}  // namespace opt
