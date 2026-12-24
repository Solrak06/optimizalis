// Inicio.cpp - Las piezas que comparten las pantallas, la regla del disco y la primera pantalla.
#include "App.hpp"

#include <algorithm>
#include <cmath>

using namespace lis;

// ------------------------------------------------------------------- piezas
int App::parrafo(HDC dc, HFONT f, COLORREF c, const std::wstring& t, int x, int y, int w, int lineas) {
    if (t.empty() || w < e(8)) return 0;
    const int h = std::min(altoTexto(dc, f, t, w), lineas * altoLetra(dc, f));
    texto(dc, f, c, t, rect(x, y, w, h), DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
    return h;
}
int App::altoLetra(HDC dc, HFONT f) {
    TEXTMETRICW m;
    const HGDIOBJ viejo = SelectObject(dc, f);
    GetTextMetricsW(dc, &m);
    SelectObject(dc, viejo);
    return m.tmHeight;
}
int App::pastillas(HDC dc, int x, int y, int w, const std::vector<Pastilla>& v) {
    int xx = x;
    for (const Pastilla& q : v) {
        const int wp = anchoChip(&s, dc, q.t);
        if (xx + wp > x + w && xx > x) xx = x, y += e(42);
        xx += chip(&s, dc, xx, y, q.t, q.elegida, q.accion, q.dato) + e(8);
    }
    return v.empty() ? y : y + e(34);
}
void App::raya(HDC dc, int x, int y, int w) { rellenar(dc, rect(x, y, w, 1), mezcla(gui::tema().fondo, gui::tema().borde, 0.85)); }

int App::campoConBoton(HDC dc, int id, const char* ico, int x, int y, int w, const std::wstring& t, int accion) {
    const gui::Tema& tm = gui::tema();
    const int alto = e(50), wb = t.empty() ? 0 : anchoBoton(&s, dc, t), hl = altoLetra(dc, s.f.texto);
    const RECT r = rect(x, y, w, alto);
    const bool activo = campoActivo(&s, id);
    redondeado(dc, r, e(10), tm.panel, activo ? tm.acento : mezcla(tm.borde, tm.textoSuave, 0.35), activo ? std::max(1, e(2)) : 1);
    icono(&s, dc, ico, x + e(26), y + alto / 2, e(18), tm.textoSuave);
    accesible::describir(accesible::NADA);
    zona(&s, {r.left, r.top, r.right - wb - e(8), r.bottom}, A_CAMPO, id);
    ponerCampo(&s, dc, id, rect(x + e(48), y + (alto - hl) / 2, w - wb - e(68), hl), tm.panel, s.f.texto);
    if (wb) boton(&s, dc, rect(r.right - wb - e(6), y + e(6), wb, alto - e(12)), t, accion, 0, PRIMARIO);
    return alto;
}
Area App::indice(HDC dc, Area a, int y, const std::vector<Apartado>& v, int elegido_, int accion) {
    const gui::Tema& tm = gui::tema();
    if (a.w < e(780)) {
        std::vector<Pastilla> q;
        for (const Apartado& x : v) q.push_back({x.nombre, x.dato == elegido_, accion, x.dato});
        return {a.x, pastillas(dc, a.x, y, a.w, q) + e(24), a.w};
    }
    const int w = e(226), alto = e(38);
    int yy = y;
    for (const Apartado& q : v) {
        const RECT r = rect(a.x - e(10), yy, w, alto - e(2));
        const bool el = q.dato == elegido_, h = encima(&s, accion, q.dato);
        if (el || h) redondeado(dc, r, e(8), mezcla(tm.fondo, tm.texto, el ? (tm.oscuro ? 0.12 : 0.07) : 0.04));
        icono(&s, dc, q.icono, r.left + e(20), (r.top + r.bottom) / 2, e(18), el ? tm.acento : tm.textoSuave);
        texto(dc, el ? s.f.negrita : s.f.texto, el || h ? tm.texto : mezcla(tm.texto, tm.textoSuave, 0.35), q.nombre, {r.left + e(40), r.top, r.right - e(6), r.bottom}, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        accesible::describir(accesible::OPCION, q.nombre, el);
        zona(&s, r, accion, q.dato);
        yy += alto;
    }
    alturaIndice = yy;
    return {a.x + w + e(28), y, a.w - w - e(28)};
}

// Casilla con tres estados; la zona es mas grande que el dibujo
void App::marcado(HDC dc, RECT r, int estado, int accion, int dato, const std::wstring& nombre) {
    const gui::Tema& tm = gui::tema();
    const int n = e(22), cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    const RECT q = rect(cx - n / 2, cy - n / 2, n, n);
    casilla(&s, dc, q, estado == 1);
    if (estado == 2) redondeado(dc, rect(cx - e(5), cy - e(5), e(10), e(10)), e(2), tm.acento);
    if (encima(&s, accion, dato)) contorno(dc, q, e(5), tm.acento, (float)e(2));
    accesible::describir(accesible::CASILLA, nombre, estado == 1, estado == 2 ? L"una parte" : L"");
    zona(&s, r, accion, dato);
}

COLORREF App::colorTipo(int t) const {
    const gui::Tema& tm = gui::tema();
    static const COLORREF C[opt::N_TIPOS] = {RGB(118, 128, 134), RGB(217, 104, 84), RGB(212, 160, 52), RGB(170, 108, 190), RGB(78, 138, 206), RGB(150, 118, 88), RGB(196, 128, 140), RGB(108, 124, 196), RGB(132, 158, 72), RGB(96, 104, 112)};
    COLORREF c = C[std::max(0, std::min((int)opt::N_TIPOS - 1, t))];
    if (gui::sistemaConContraste()) return tm.texto;
    return tm.oscuro ? mezcla(c, RGB(255, 255, 255), 0.12) : c;
}
COLORREF App::colorNivel(int nivel) const {
    const gui::Tema& tm = gui::tema();
    return nivel == opt::LV_SAFE ? tm.acento : nivel == opt::LV_REVIEW ? tm.medio : tm.textoSuave;
}
const wchar_t* nombreNivel(int n) { return n == opt::LV_SAFE ? L"Se rehace solo" : n == opt::LV_REVIEW ? L"Míralo antes" : L"Es tuyo"; }

std::wstring App::haceCuanto(std::uint64_t ft) const {
    if (!ft) return L"";
    const int d = opt::daysSince(ft);
    if (d <= 0) return L"hoy";
    if (d == 1) return L"ayer";
    if (d < 31) return L"hace " + std::to_wstring(d) + L" días";
    if (d < 365) return L"hace " + plural(d / 30, L"mes", L"meses");
    return L"hace " + plural(d / 365, L"año", L"años");
}

// Rayas en diagonal: en todo el programa quieren decir «esto se va»
void App::rayado(HDC dc, RECT r, COLORREF c, int paso) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetClip(Gdiplus::Rect(r.left, r.top, r.right - r.left, r.bottom - r.top));
    Gdiplus::Pen q(gc(c), (float)std::max(1, e(2)));
    const int h = r.bottom - r.top;
    for (int x = r.left - h; x < r.right + h; x += paso) g.DrawLine(&q, x, (INT)r.bottom, x + h, (INT)r.top);
}

// El disco, medido como con una regla: lo ocupado por tipos, rayado lo que se va, y lo libre
int App::regla(HDC dc, int x, int y, int w, bool grande) {
    const gui::Tema& tm = gui::tema();
    if (discos.empty()) return y;
    const double k = std::min(1.0, (double)(GetTickCount64() - reglaEn) / 420.0), suave = 1 - (1 - k) * (1 - k) * (1 - k);
    const double ahora = p.animaciones ? reglaDesde + (reglaHasta - reglaDesde) * suave : reglaHasta;
    const int cuantos = grande ? (int)discos.size() : 1;
    for (int i = 0; i < cuantos; ++i) {
        const opt::DriveInfo& d = discos[(std::size_t)i];
        const bool primero = i == 0;
        const int alto = grande && primero ? e(44) : e(14);
        const std::uint64_t usado = d.total - d.freeB;
        if (grande) {
            const int hl = altoLetra(dc, s.f.negrita);
            const std::wstring n = opt::stripSlash(d.root).substr(0, 2) + (d.nombre.empty() ? L"" : L"  " + d.nombre);
            texto(dc, s.f.negrita, tm.texto, n, rect(x, y, w / 2, hl), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            texto(dc, s.f.texto, tm.textoSuave, L"Quedan " + tam(d.freeB) + L" de " + tam(d.total), rect(x + w / 2, y, w - w / 2, hl), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            y += hl + e(8);
        }
        const RECT r = rect(x, y, w, alto);
        const COLORREF hueco = mezcla(tm.fondo, tm.texto, tm.oscuro ? 0.09 : 0.06);
        const auto en = [&](double b) { return x + (int)std::lround(w * std::min(1.0, b / (double)d.total)); };
        rellenar(dc, r, hueco);
        const double seVa = primero ? std::min(ahora, (double)usado) : 0;
        const int finUsado = en((double)usado), finQueda = en((double)usado - seVa);
        // Por tipos si hay indice y un solo disco: con varios no se sabe de cual es cada cosa
        std::uint64_t suma = 0;
        if (primero && discos.size() == 1 && opt::I.hay() && trabajo != T_ANALIZAR) for (int t = 0; t < opt::N_TIPOS; ++t) suma += opt::I.porTipo[t];
        if (suma) {
            std::vector<int> orden_;
            for (int t = 1; t < opt::N_TIPOS; ++t) orden_.push_back(t);
            std::sort(orden_.begin(), orden_.end(), [](int a, int b) { return opt::I.porTipo[a] > opt::I.porTipo[b]; });
            orden_.push_back(opt::T_OTRO);
            double b = 0;
            for (int t : orden_) {
                const int x1 = en(b);
                b += (double)opt::I.porTipo[t] * std::min(1.0, (double)usado / (double)suma);
                const int x2 = std::min(en(b), finUsado);
                if (x2 - x1 >= 1) rellenar(dc, {x1, r.top, x2, r.bottom}, colorTipo(t));
                if (x2 - x1 > e(3)) rellenar(dc, {x2 - 1, r.top, x2, r.bottom}, tm.fondo);
            }
            if (en(b) < finUsado) rellenar(dc, {en(b), r.top, finUsado, r.bottom}, colorTipo(opt::T_OTRO));
        } else rellenar(dc, {r.left, r.top, finUsado, r.bottom}, mezcla(tm.textoSuave, tm.fondo, 0.35));
        if (finUsado > finQueda) {
            const RECT v = {std::min(finQueda, finUsado - e(3)), r.top, finUsado, r.bottom};
            rellenar(dc, v, tm.fondo);
            rayado(dc, v, tm.acento, e(7));
        }
        if (grande && primero) {  // las marcas de la regla
            const double gb = 1073741824.0, total_ = (double)d.total / gb;
            double paso = 10;
            for (const double q : {10.0, 25.0, 50.0, 100.0, 250.0, 500.0, 1000.0, 2500.0}) if (total_ / q <= (w < e(700) ? 6 : 11)) { paso = q; break; }
            const int hm = altoLetra(dc, s.f.mini);
            for (double q = 0; q <= total_ + 0.01; q += paso / 5) {
                const int xx = std::min(en(q * gb), x + w - 1);
                const bool mayor = std::fabs(std::fmod(q + paso / 10, paso) - paso / 10) < paso / 50;
                rellenar(dc, rect(xx, r.bottom + e(4), 1, mayor ? e(9) : e(5)), mezcla(tm.fondo, tm.textoSuave, mayor ? 0.9 : 0.5));
                if (mayor && xx + e(60) < x + w) texto(dc, s.f.mini, tm.textoSuave, q < 0.5 ? L"0 GB" : opt::fmtNum((std::uint64_t)std::lround(q)), rect(xx + (q < 0.5 ? 0 : -e(40)), r.bottom + e(15), q < 0.5 ? e(60) : e(80), hm), q < 0.5 ? DT_LEFT | DT_SINGLELINE : DT_CENTER | DT_SINGLELINE);
            }
            texto(dc, s.f.mini, tm.textoSuave, tam(d.total), rect(x + w - e(90), r.bottom + e(15), e(90), hm), DT_RIGHT | DT_SINGLELINE);
            y = r.bottom + e(15) + hm;
            if (suma) {  // que es cada color
                y += e(14);
                int xx = x;
                const int hp = altoLetra(dc, s.f.peque);
                std::vector<int> v;
                for (int t = 0; t < opt::N_TIPOS; ++t) if (opt::I.porTipo[t] > suma / 60) v.push_back(t);
                std::sort(v.begin(), v.end(), [](int a, int b) { return a == opt::T_OTRO ? false : b == opt::T_OTRO ? true : opt::I.porTipo[a] > opt::I.porTipo[b]; });
                for (int t : v) {
                    const std::wstring n = std::wstring(opt::nombreTipo(t)) + L"  " + tam(opt::I.porTipo[t]);
                    const int wn = anchoTexto(dc, s.f.peque, n) + e(38);
                    if (xx + wn > x + w && xx > x) xx = x, y += hp + e(8);
                    rellenar(dc, rect(xx, y + hp / 2 - e(5), e(10), e(10)), colorTipo(t));
                    texto(dc, s.f.peque, tm.textoSuave, n, rect(xx + e(16), y, wn, hp), DT_LEFT | DT_SINGLELINE);
                    xx += wn;
                }
                y += hp;
            }
        } else y = r.bottom;
        y += i + 1 < cuantos ? e(22) : 0;
    }
    return y;
}

// ---------------------------------------------------------------- analizando
int App::pintarAnalizando(HDC dc, Area a, int y) {
    const gui::Tema& tm = gui::tema();
    std::vector<opt::StepInfo> v;
    std::wstring donde;
    { std::lock_guard<std::mutex> l(opt::g_work.m); v = opt::g_work.steps, donde = opt::g_work.current; }
    const ULONGLONG t = GetTickCount64();
    y += parrafo(dc, s.f.titulo, tm.texto, L"Analizando", a.x, y, a.w, 1) + e(4);
    y += parrafo(dc, s.f.texto, tm.textoSuave, L"Llevo " + opt::fmtNum(opt::g_work.count) + L" archivos mirados. Solo leo: no se borra nada hasta que tú lo digas.", a.x, y, a.w, 2) + e(24);
    const int alto = e(46);
    for (const opt::StepInfo& q : v) {
        const int cy = y + alto / 2;
        if (q.status == 2) icono(&s, dc, "check", a.x + e(11), cy, e(18), tm.acento, 2.4);
        else if (q.status == 1) {
            arco(dc, a.x + e(11), cy, e(8), (float)e(2), 0, 360, mezcla(tm.fondo, tm.textoSuave, 0.35));
            arco(dc, a.x + e(11), cy, e(8), (float)e(2), (float)(t / 3 % 360), 90, tm.acento);
        } else circulo(dc, a.x + e(11), cy, e(3), mezcla(tm.fondo, tm.textoSuave, 0.5));
        texto(dc, q.status == 1 ? s.f.negrita : s.f.texto, q.status ? tm.texto : tm.textoSuave, q.name, rect(a.x + e(34), y, a.w / 2, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (q.status == 2) texto(dc, s.f.texto, tm.textoSuave, q.size ? tam(q.size) : opt::fmtNum(q.count) + (q.name == L"Leer los discos" ? L" archivos" : L""), rect(a.x + a.w / 2, y, std::min(a.w / 2, e(320)), alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        y += alto;
    }
    {
        accesible::Callado c;
        texto(dc, s.f.peque, tm.textoSuave, donde, rect(a.x, y + e(10), a.w, e(22)), DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS);
    }
    y += e(48);
    boton(&s, dc, rect(a.x, y, anchoBoton(&s, dc, L"Parar"), e(40)), L"Parar", A_PARAR);
    return y + e(40);
}
int App::sinAnalizar(HDC dc, Area a, int y, const std::wstring& t) {
    if (trabajo == T_ANALIZAR) return pintarAnalizando(dc, a, y);
    return vacio(&s, dc, a.x, y, a.w, L"Primero hay que mirar el disco", t + L" Suele tardar un par de minutos y solo lee.", L"Analizar", A_ANALIZAR);
}

int App::pintar(HDC dc, Area a) {
    alturaIndice = 0;
    switch (s.seccion) {
        case S_LIMPIEZA: return pintarLimpieza(dc, a);
        case S_DETALLE: return pintarDetalle(dc, a);
        case S_ESPACIO: return pintarEspacio(dc, a);
        case S_BUSCAR: return pintarBuscar(dc, a);
        case S_PROGRAMAS: return pintarProgramas(dc, a);
        case S_EQUIPO: return pintarEquipo(dc, a);
        case S_PROTEGIDO: return pintarProtegido(dc, a);
        case S_HISTORIAL: return pintarHistorial(dc, a);
        case S_AJUSTES: return pintarAjustes(dc, a);
        default: return pintarInicio(dc, a);
    }
}

// ------------------------------------------------------------------- inicio
int App::pintarInicio(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    int y = a.y;
    if (trabajo == T_ANALIZAR) return pintarAnalizando(dc, a, y);
    const std::uint64_t facil = seguro();

    // Lo que hay que saber, y que hacer con ello
    const std::wstring titulo = !analizado ? L"Vamos a ver qué sobra" : facil > (100ull << 20) ? L"Sobran " + tam(facil) : L"Está limpio";
    const std::wstring sub = !analizado ? L"Miro el disco entero y te enseño qué se puede quitar y por qué. Hasta que tú lo digas no se borra nada."
                             : facil > (100ull << 20) ? L"Son copias y temporales que se rehacen solos. Tus archivos, tus cuentas y tus programas se quedan como están."
                                                      : L"Lo que se rehace solo apenas ocupa. Vuelve a mirar dentro de unas semanas.";
    y += parrafo(dc, s.f.enorme, tm.texto, titulo, a.x, y, a.w, 2) + e(6);
    y += parrafo(dc, s.f.texto, tm.textoSuave, sub, a.x, y, std::min(a.w, e(640)), 4) + e(20);
    int x = a.x;
    if (!analizado) {
        boton(&s, dc, rect(x, y, anchoBoton(&s, dc, L"Analizar") + e(24), e(44)), L"Analizar", A_ANALIZAR, 0, PRIMARIO);
    } else {
        if (facil) {
            const std::wstring t = L"Liberar " + tam(facil);
            const int w = anchoBoton(&s, dc, t) + e(16);
            boton(&s, dc, rect(x, y, w, e(44)), t, A_LIBERAR_SEGURO, 0, PRIMARIO);
            x += w + e(10);
        }
        const int w2 = anchoBoton(&s, dc, L"Elegir a mano");
        boton(&s, dc, rect(x, y, w2, e(44)), L"Elegir a mano", A_SECCION, S_LIMPIEZA, SECUNDARIO);
        x += w2 + e(10);
        boton(&s, dc, rect(x, y, anchoBoton(&s, dc, L"Volver a analizar"), e(44)), L"Volver a analizar", A_ANALIZAR, 0, FANTASMA);
    }
    y += e(44) + e(36);
    y = regla(dc, a.x, y, a.w, true) + e(40);

    const bool dos = a.w >= e(840);
    const int hueco = e(56), wi = dos ? (a.w - hueco) * 58 / 100 : a.w, xd = dos ? a.x + wi + hueco : a.x, wd = dos ? a.w - wi - hueco : a.w;
    const auto cabeza = [&](int xx, int yy, int w, const std::wstring& t, const std::wstring& ir, int accion, int dato) {
        const int h = altoLetra(dc, s.f.subtitulo);
        texto(dc, s.f.subtitulo, tm.texto, t, rect(xx, yy, w, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (!ir.empty()) enlace(&s, dc, xx + w, yy + (h - e(28)) / 2, ir, accion, dato);
        rellenar(dc, rect(xx, yy + h + e(8), w, 1), mezcla(tm.fondo, tm.texto, 0.55));
        return yy + h + e(9);
    };

    // Izquierda: el resto de lo que se puede liberar, o que va a mirar
    int yi = y;
    if (analizado) {
        yi = cabeza(a.x, yi, wi, L"Si quieres más sitio", L"Ver todo", A_SECCION, S_LIMPIEZA);
        std::vector<int> v;
        for (std::size_t i = 0; i < grupos.size(); ++i) if (grupos[i].level != opt::LV_SAFE && grupos[i].total()) v.push_back((int)i);
        std::sort(v.begin(), v.end(), [this](int p_, int q) { return grupos[(std::size_t)p_].total() > grupos[(std::size_t)q].total(); });
        if (v.empty()) yi += parrafo(dc, s.f.texto, tm.textoSuave, L"No hay nada más que merezca la pena.", a.x, yi + e(14), wi, 2) + e(14);
        for (std::size_t k = 0; k < v.size() && k < 5; ++k) {
            const opt::Category& c = grupos[(std::size_t)v[k]];
            const int alto = e(60);
            const RECT r = rect(a.x, yi, wi, alto);
            if (encima(&s, A_GRUPO, v[k])) rellenar(dc, rect(a.x - e(10), yi + 1, wi + e(20), alto - 1), mezcla(tm.fondo, tm.texto, 0.04));
            icono(&s, dc, c.icono.c_str(), a.x + e(12), yi + alto / 2, e(20), tm.textoSuave);
            const int hn = altoLetra(dc, s.f.negrita), hp = altoLetra(dc, s.f.peque), ty = yi + (alto - hn - hp) / 2;
            parrafo(dc, s.f.negrita, tm.texto, c.name, a.x + e(38), ty, wi - e(170), 1);
            parrafo(dc, s.f.peque, tm.textoSuave, c.level == opt::LV_PERSONAL ? L"Es tuyo. Iría a la Papelera" : L"Míralo antes de quitarlo", a.x + e(38), ty + hn, wi - e(170), 1);
            texto(dc, s.f.negrita, tm.texto, tam(c.total()), rect(a.x + wi - e(120), yi, e(120), alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            zona(&s, r, A_GRUPO, v[k]);
            yi += alto;
            raya(dc, a.x, yi, wi);
        }
    } else {
        yi = cabeza(a.x, yi, wi, L"Lo que no toca nunca", L"Cómo lo sabe", A_SECCION, S_PROTEGIDO);
        const std::pair<const char*, const wchar_t*> N[] = {{"images", L"Fotos, vídeos y música, estén donde estén"}, {"key-round", L"Contraseñas, correo, claves y sesiones abiertas"}, {"app-window", L"Programas, juegos y lo que esté en marcha"},
                                                            {"shield", L"Windows, sus controladores y su recuperación"}, {"git-branch", L"Proyectos: solo lo que se rehace con un comando"}};
        for (const auto& q : N) {
            const int alto = e(48);
            icono(&s, dc, q.first, a.x + e(12), yi + alto / 2, e(20), tm.acento);
            texto(dc, s.f.texto, tm.texto, q.second, rect(a.x + e(38), yi, wi - e(38), alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            yi += alto;
            raya(dc, a.x, yi, wi);
        }
    }

    // Derecha: el resto del ordenador
    int yd = dos ? y : yi + e(36);
    yd = cabeza(xd, yd, wd, L"Puesta a punto", L"Ver todo", A_SECCION, S_EQUIPO);
    int n = 0;
    for (std::size_t i = 0; i < puntos.size() && n < 3; ++i) {
        const opt::Punto& q = puntos[i];
        if (q.nota != opt::ATENCION && q.nota != opt::MEJORABLE) continue;
        ++n;
        const COLORREF c = q.nota == opt::ATENCION ? tm.mal : tm.medio;
        const int y0 = yd;
        yd += e(12);
        icono(&s, dc, q.icono.c_str(), xd + e(12), yd + e(12), e(20), c);
        yd += parrafo(dc, s.f.negrita, tm.texto, q.titulo, xd + e(38), yd, wd - e(38), 1);
        yd += parrafo(dc, s.f.peque, tm.textoSuave, q.estado, xd + e(38), yd, wd - e(38), 2) + e(12);
        zona(&s, rect(xd, y0, wd, yd - y0), q.id == "disco" || q.id == "arranque" ? (int)A_PUNTO : (int)A_SECCION, q.id == "disco" || q.id == "arranque" ? (int)i : S_EQUIPO);
        raya(dc, xd, yd, wd);
    }
    if (!n) yd += parrafo(dc, s.f.texto, tm.textoSuave, puntos.empty() ? L"Mirando cómo está…" : L"Todo en orden: el disco, la memoria, el arranque y las actualizaciones.", xd, yd + e(14), wd, 3) + e(20);
    if (total.cleanups) {
        yd += e(30);
        yd = cabeza(xd, yd, wd, L"Hasta hoy", L"Historial", A_SECCION, S_HISTORIAL);
        yd += e(12);
        yd += parrafo(dc, s.f.cifra, tm.texto, tam(total.freed), xd, yd, wd, 1);
        yd += parrafo(dc, s.f.peque, tm.textoSuave, L"liberados en " + opt::cuantos(total.cleanups, L"limpieza", L"limpiezas"), xd, yd, wd, 1);
    }
    return std::max(yi, yd) + e(10);
}
