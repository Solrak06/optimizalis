// Espacio.cpp - El mapa del disco: cada carpeta ocupa en pantalla lo que ocupa en el disco.
#include "App.hpp"

#include <algorithm>
#include <cmath>

using namespace lis;

namespace {
struct Pieza { std::uint32_t dir; std::uint64_t bytes; int cuantos; };  // dir 0: los archivos sueltos o «lo demas»
// Rectangulos lo mas cuadrados que se pueda (Bruls, Huizing y van Wijk)
void cuadricula(const std::vector<Pieza>& v, RECT r, std::vector<RECT>& sale) {
    sale.assign(v.size(), RECT());
    double total = 0;
    for (const Pieza& p : v) total += (double)p.bytes;
    std::size_t i = 0;
    double x = r.left, y = r.top, w = r.right - r.left, h = r.bottom - r.top;
    if (total <= 0 || w < 2 || h < 2) return;
    const double k = w * h / total;
    while (i < v.size() && w > 1 && h > 1) {
        const double lado = std::min(w, h);
        double suma = 0, peor = 1e18;
        std::size_t j = i;
        while (j < v.size()) {
            const double s2 = suma + (double)v[j].bytes * k, mx = (double)v[i].bytes * k, mn = std::max(1e-6, (double)v[j].bytes * k);
            const double q = std::max(lado * lado * mx / (s2 * s2), s2 * s2 / (lado * lado * mn));
            if (q > peor && j > i) break;
            peor = q, suma = s2, ++j;
        }
        const double grueso = suma / lado;
        double c = w >= h ? y : x;
        for (std::size_t n = i; n < j; ++n) {
            const double largo = (double)v[n].bytes * k / grueso;
            if (w >= h) sale[n] = {(LONG)std::lround(x), (LONG)std::lround(c), (LONG)std::lround(x + grueso), (LONG)std::lround(c + largo)};
            else sale[n] = {(LONG)std::lround(c), (LONG)std::lround(y), (LONG)std::lround(c + largo), (LONG)std::lround(y + grueso)};
            c += largo;
        }
        if (w >= h) x += grueso, w -= grueso; else y += grueso, h -= grueso;
        i = j;
    }
}
}  // namespace

// Una fila de archivo o carpeta: la usan el mapa y la busqueda
void App::filaArchivo(HDC dc, int x, int y, int w, int alto, int tipo, bool dir, const std::wstring& nombre_, const std::wstring& donde, std::uint64_t bytes, const std::wstring& cuando, int accion, int menu, int dato) {
    const gui::Tema& tm = gui::tema();
    const bool h = encima(&s, accion, dato) || encima(&s, menu, dato);
    if (h) rellenar(dc, rect(x - e(8), y, w + e(16), alto), mezcla(tm.fondo, tm.texto, 0.04));
    static const char* I[opt::N_TIPOS] = {"file", "film", "image", "music", "file-text", "file-archive", "package", "app-window", "code", "hard-drive"};
    icono(&s, dc, dir ? "folder" : I[tipo], x + e(12), y + alto / 2, e(20), dir ? tm.acento : colorTipo(tipo));
    const int hn = altoLetra(dc, s.f.negrita), hp = altoLetra(dc, s.f.peque), ty = y + (alto - hn - hp) / 2, wt = w - e(38) - e(170);
    texto(dc, s.f.negrita, tm.texto, nombre_, rect(x + e(38), ty, wt, hn), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    texto(dc, s.f.peque, tm.textoSuave, donde, rect(x + e(38), ty + hn, wt, hp), DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS);
    texto(dc, s.f.texto, tm.texto, tam(bytes), rect(x + w - e(164), ty, e(120), hn), DT_RIGHT | DT_SINGLELINE);
    texto(dc, s.f.peque, tm.textoSuave, cuando, rect(x + w - e(164), ty + hn, e(120), hp), DT_RIGHT | DT_SINGLELINE);
    zona(&s, rect(x, y, w - e(44), alto), accion, dato);
    botonSolo(&s, dc, rect(x + w - e(38), y + (alto - e(36)) / 2, e(36), e(36)), "ellipsis", L"Más opciones para " + nombre_, menu, dato);
    raya(dc, x, y + alto - 1, w);
}

std::wstring App::nombreCarpeta(std::uint32_t c) const {
    if (!c) return L"Tus discos";
    const std::wstring n = opt::I.nombre(opt::I.dirs[c].nombre);
    if (const std::uint32_t en = opt::I.dirs[c].padre) {
        // Como las enseña el Explorador: las de la raiz y las de cada persona
        const auto es = [&](const std::vector<std::pair<const wchar_t*, const wchar_t*>>& v) {
            const std::wstring l = opt::lower(n);
            for (const auto& q : v) if (l == q.first) return std::wstring(q.second);
            return n;
        };
        if (!opt::I.dirs[en].padre) return es({{L"$recycle.bin", L"Papelera"}, {L"users", L"Usuarios"}, {L"program files", L"Archivos de programa"}, {L"program files (x86)", L"Archivos de programa (x86)"}, {L"perflogs", L"PerfLogs"}});
        const std::uint32_t mas = opt::lower(opt::I.nombre(opt::I.dirs[en].nombre)) == L"onedrive" ? opt::I.dirs[en].padre : en, casa = opt::I.dirs[mas].padre;
        if (casa && opt::lower(opt::I.nombre(opt::I.dirs[casa].nombre)) == L"users")
            return es({{L"downloads", L"Descargas"}, {L"documents", L"Documentos"}, {L"pictures", L"Imágenes"}, {L"videos", L"Vídeos"}, {L"music", L"Música"}, {L"desktop", L"Escritorio"}, {L"saved games", L"Juegos guardados"}, {L"contacts", L"Contactos"}, {L"searches", L"Búsquedas"}, {L"links", L"Vínculos"}, {L"favorites", L"Favoritos"}});
        return n;
    }
    for (const opt::DriveInfo& d : discos) if (opt::norm(d.root) == opt::norm(n) && !d.nombre.empty()) return d.nombre + L" (" + n + L")";
    return n;
}

// Una carpeta con lo que lleva dentro, dos niveles a la vez; lo que se puede liberar va rayado
void App::mapa(HDC dc, RECT m, std::uint32_t en, int nivel, std::set<int>& hay) {
    const gui::Tema& tm = gui::tema();
    const opt::Carpeta& yo = opt::I.dirs[en];
    std::vector<Pieza> v;
    std::uint64_t sueltos = 0, resto = 0;
    int nr = 0;
    for (std::uint32_t k = yo.primero; k < yo.primero + yo.cuantos; ++k) if (!(opt::I.files[k].marcas & opt::M_NUBE)) sueltos += opt::I.files[k].bytes;
    const std::vector<std::uint32_t> hijas = opt::I.hijas(en);
    const bool una = hijas.size() == 1 && !sueltos;  // con una sola dentro, se enseña tambien lo de ella
    std::uint64_t todo = sueltos;
    for (std::uint32_t h : hijas) todo += opt::I.dirs[h].bytes;
    const std::uint64_t poco = std::max<std::uint64_t>(1, nivel ? todo / 150 : todo / 700);
    for (std::uint32_t h : hijas) {
        const std::uint64_t b = opt::I.dirs[h].bytes;
        if (v.size() < (nivel ? 18u : 42u) && b >= poco) v.push_back({h, b, 0});
        else if (b) resto += b, ++nr;
    }
    if (sueltos >= poco) v.push_back({0, sueltos, 0});
    if (resto >= poco) v.push_back({0, resto, nr});
    std::sort(v.begin(), v.end(), [](const Pieza& p_, const Pieza& q) { return p_.bytes > q.bytes; });
    std::vector<RECT> rs;
    cuadricula(v, m, rs);
    const double cr = 0.4 + 0.6 * crecer(&s);
    const int hn = altoLetra(dc, s.f.negrita), hp = altoLetra(dc, s.f.peque);
    for (std::size_t i = 0; i < v.size(); ++i) {
        const RECT r = {rs[i].left + 1, rs[i].top + 1, rs[i].right - 1, rs[i].bottom - 1};
        const int w = r.right - r.left, hh = r.bottom - r.top;
        if (w < 2 || hh < 2) continue;
        const std::uint32_t d = v[i].dir;
        const bool h = d && encima(&s, A_CARPETA, (int)d);
        const int tipo = d < manda.size() ? manda[d] : 0;
        if (d) hay.insert(tipo);
        const bool abre = d && (!nivel || (una && nivel < 3)) && w > e(120) && hh > e(100) && opt::I.dirs[d].hijo;  // dentro caben las suyas
        const COLORREF base = d ? colorTipo(tipo) : tm.textoSuave;
        const COLORREF c = mezcla(tm.fondo, base, (!d ? (tm.oscuro ? 0.18 : 0.14) : abre ? (tm.oscuro ? 0.26 : 0.2) : (tm.oscuro ? 0.46 : 0.38)) * cr + (h ? 0.12 : 0));
        rellenar(dc, r, c);
        const std::uint64_t seVa = d && d < sobra.size() ? sobra[d] : 0;
        const bool raya_ = !abre && seVa * 50 > v[i].bytes;
        if (raya_) {
            const int hr = std::max(e(4), (int)(hh * std::min(1.0, (double)seVa / (double)v[i].bytes)));
            rayado(dc, {r.left, r.bottom - hr, r.right, r.bottom}, mezcla(c, tm.acento, 0.62), e(9));
        }
        const std::wstring n = d ? nombreCarpeta(d) : v[i].cuantos ? L"Otras " + opt::fmtNum((std::uint64_t)v[i].cuantos) : L"Archivos sueltos";
        const COLORREF t = gui::contrasteEntre(c, tm.texto) > 4.2 ? tm.texto : gui::tintaSobre(c);
        if (d) {
            accesible::describir(accesible::BOTON, n + L", " + tam(v[i].bytes) + (seVa ? L", se pueden liberar " + tam(seVa) : L""));
            zona(&s, r, A_CARPETA, (int)d);
            anadirPista(&s, r, n + L"  " + tam(v[i].bytes) + (seVa > (1u << 20) ? L". Se pueden liberar " + tam(seVa) : L""));
        }
        if (abre) {
            const int wt = anchoTexto(dc, s.f.peque, tam(v[i].bytes));
            texto(dc, s.f.negrita, t, n, rect(r.left + e(8), r.top + e(5), w - e(24) - wt, hn), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
            texto(dc, s.f.peque, mezcla(t, c, 0.12), tam(v[i].bytes), rect(r.right - e(8) - wt, r.top + e(5) + hn - hp, wt, hp), DT_LEFT | DT_SINGLELINE);
            mapa(dc, {r.left + e(4), r.top + hn + e(10), r.right - e(4), r.bottom - e(4)}, d, nivel + 1, hay);
        } else {
            const HFONT f = nivel ? s.f.peque : s.f.negrita;
            const int hf = nivel ? hp : hn;
            const bool dos = hh > hf + hp + e(10);
            if (w > e(48) && hh > hf + e(6)) {
                if (raya_) redondeado(dc, rect(r.left + e(3), r.top + e(3), std::min(w - e(6), std::max(anchoTexto(dc, f, n), dos ? anchoTexto(dc, s.f.peque, tam(v[i].bytes)) : 0) + e(8)), hf + (dos ? hp : 0) + e(4)), e(3), c);
                texto(dc, f, t, n, rect(r.left + e(7), r.top + e(5), w - e(12), hf), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
                if (dos) texto(dc, s.f.peque, mezcla(t, c, 0.14), tam(v[i].bytes), rect(r.left + e(7), r.top + e(5) + hf, w - e(12), hp), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
        }
        if (h) contorno(dc, r, 0, tm.texto, (float)e(2));
    }
}

int App::pintarEspacio(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    int y = a.y;
    if (!opt::I.hay() || trabajo == T_ANALIZAR) {
        y += cabecera(&s, dc, a, L"Espacio", trabajo == T_ANALIZAR ? L"" : L"Qué carpetas llenan el disco");
        return sinAnalizar(dc, a, y, L"Después verás el disco como un mapa: cuanto más ocupa una carpeta, más grande sale.");
    }
    if (carpeta >= opt::I.dirs.size()) carpeta = 0;
    const opt::Carpeta& yo = opt::I.dirs[carpeta];
    // El camino hasta aqui, y cada trozo lleva a su carpeta
    std::vector<std::uint32_t> camino;
    for (std::uint32_t i = carpeta; i; i = opt::I.dirs[i].padre) camino.push_back(i);
    if (discos.size() != 1 || camino.empty()) camino.push_back(0);
    std::reverse(camino.begin(), camino.end());
    const std::wstring titulo = nombreCarpeta(carpeta);
    const int wb = carpeta ? anchoBoton(&s, dc, L"Abrir la carpeta") : 0;
    const std::uint64_t libera = carpeta < sobra.size() ? sobra[carpeta] : 0;
    std::wstring sub = tam(yo.bytes) + L" en " + opt::cuantos(yo.archivos, L"archivo", L"archivos");
    if (!carpeta) { std::uint64_t b = 0, n = 0; for (std::uint32_t h : opt::I.hijas(0)) b += opt::I.dirs[h].bytes, n += opt::I.dirs[h].archivos; sub = tam(b) + L" en " + opt::cuantos(n, L"archivo", L"archivos"); }
    if (libera > (10ull << 20)) sub += L". Se pueden liberar " + tam(libera);
    y += cabecera(&s, dc, a, titulo, sub, wb + e(12));
    if (wb) boton(&s, dc, rect(a.x + a.w - wb, a.y + e(4), wb, e(38)), L"Abrir la carpeta", A_CARPETA_ABRIR, 0, FANTASMA);
    if (camino.size() > 1) {
        int x = a.x - e(6);
        const int h = e(30);
        std::size_t desde = 0;  // si no cabe, se quitan los del principio
        for (;;) {
            int w = 0;
            for (std::size_t i = desde; i < camino.size(); ++i) w += anchoTexto(dc, s.f.texto, nombreCarpeta(camino[i])) + e(34);
            if (w <= a.w || desde + 2 >= camino.size()) break;
            ++desde;
        }
        if (desde) texto(dc, s.f.texto, tm.textoSuave, L"…", rect(x + e(6), y, e(20), h), DT_LEFT | DT_VCENTER | DT_SINGLELINE), x += e(24);
        for (std::size_t i = desde; i < camino.size(); ++i) {
            const std::wstring n = nombreCarpeta(camino[i]);
            const int w = anchoTexto(dc, s.f.texto, n) + e(12);
            const RECT r = rect(x, y, w, h);
            const bool fin = i + 1 == camino.size();
            if (!fin && encima(&s, A_CARPETA, (int)camino[i])) redondeado(dc, r, e(6), tm.panelAlt);
            texto(dc, s.f.texto, fin ? tm.texto : tm.textoSuave, n, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (!fin) {
                accesible::describir(accesible::BOTON, L"Ir a " + n);
                zona(&s, r, A_CARPETA, (int)camino[i]);
                icono(&s, dc, "chevron-right", x + w + e(10), y + h / 2, e(14), tm.textoSuave);
            }
            x += w + e(22);
        }
        y += h + e(10);
    }

    // El mapa
    const int alto = std::max(e(340), std::min(e(720), s.altoVisible - (y - a.y) - e(24) - e(56)));
    const RECT m = rect(a.x, y, a.w, alto);
    std::set<int> hay;
    if (!yo.bytes && carpeta) {
        redondeado(dc, m, e(10), mezcla(tm.fondo, tm.texto, 0.04));
        texto(dc, s.f.texto, tm.textoSuave, yo.marcas & opt::M_SIN_ACCESO ? L"Windows no deja mirar aquí sin ser administrador" : L"Está vacía", m, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else mapa(dc, m, carpeta, 0, hay);
    const int hn = altoLetra(dc, s.f.negrita), hp = altoLetra(dc, s.f.peque);
    y = m.bottom + e(14);
    {  // que quiere decir cada cosa
        int x = a.x;
        const RECT q = rect(x, y + hp / 2 - e(6), e(22), e(12));
        rellenar(dc, q, mezcla(tm.fondo, tm.texto, 0.08));
        rayado(dc, q, tm.acento, e(7));
        const std::wstring t = L"Se puede liberar";
        texto(dc, s.f.peque, tm.textoSuave, t, rect(x + e(28), y, e(200), hp), DT_LEFT | DT_SINGLELINE);
        x += e(28) + anchoTexto(dc, s.f.peque, t) + e(24);
        for (int k : hay) {
            const std::wstring n = opt::nombreTipo(k);
            const int w = anchoTexto(dc, s.f.peque, n) + e(38);
            if (x + w > a.x + a.w) break;
            rellenar(dc, rect(x, y + hp / 2 - e(5), e(10), e(10)), colorTipo(k));
            texto(dc, s.f.peque, tm.textoSuave, n, rect(x + e(16), y, w, hp), DT_LEFT | DT_SINGLELINE);
            x += w;
        }
        y += hp + e(34);
    }

    // Los archivos mas grandes de aqui dentro
    if (mayoresDe != carpeta) {
        mayoresDe = carpeta;
        mayores.clear();
        std::vector<std::uint8_t> dentro(opt::I.dirs.size());
        dentro[carpeta] = 1;
        for (std::size_t i = 1; i < opt::I.dirs.size(); ++i) if (dentro[opt::I.dirs[i].padre] && opt::I.dirs[i].nombre) dentro[i] = 1;  // una carpeta va siempre detras de la suya
        for (std::size_t i = 0; i < opt::I.files.size(); ++i) {
            const opt::Archivo& f = opt::I.files[i];
            if (!f.nombre || !dentro[f.carpeta] || (f.marcas & opt::M_NUBE) || f.bytes < (1u << 20)) continue;
            if (mayores.size() < 20) mayores.push_back((std::uint32_t)i);
            else if (f.bytes > opt::I.files[mayores.back()].bytes) mayores.back() = (std::uint32_t)i;
            else continue;
            for (std::size_t k = mayores.size() - 1; k > 0 && opt::I.files[mayores[k]].bytes > opt::I.files[mayores[k - 1]].bytes; --k) std::swap(mayores[k], mayores[k - 1]);
        }
    }
    if (!mayores.empty()) {
        y += parrafo(dc, s.f.subtitulo, tm.texto, L"Los archivos más grandes de aquí", a.x, y, a.w, 1) + e(8);
        rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
        const int fila = std::max(e(56), hn + hp + e(16));
        for (std::size_t i = 0; i < mayores.size(); ++i) {
            const opt::Archivo& f = opt::I.files[mayores[i]];
            if (!f.nombre) continue;
            filaArchivo(dc, a.x, y, a.w, fila, f.tipo, false, opt::I.nombre(f.nombre), opt::I.ruta(f.carpeta), f.bytes, haceCuanto(116444736000000000ull + (std::uint64_t)f.fecha * 10000000ull), A_ARCHIVO, A_MENU_ARCHIVO, (int)i);
            y += fila;
        }
    }
    return y;
}
