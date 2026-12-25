// Ventana.cpp - La ventana comun: mensajes, menu lateral, avisos, menus y campos de escribir.
#include "Lis.hpp"
#include "Movil.hpp"

#include <shellapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>

namespace lis {

// De Dibujo.cpp
void empezarZonas(Estado* s);
bool hayCapaEncima(Estado* s);
void moverFocoZonas(Estado* s, int paso, const std::function<void(int)>& mover);
bool zonaEnfocada(Estado* s, Zona& z);
void pintarFoco(Estado* s, HDC dc);
// Ficha.cpp
void pintarFicha(Estado* s, HDC dc, RECT cliente);
void fichaAccion(Estado* s, int accion, int dato);
bool fichaTecla(Estado* s, WPARAM t, bool enCampo);
void fichaRueda(Estado* s, int delta);
void fichaCancelar(Estado* s);
void iconoVentana(Estado* s, HDC dc, RECT r, int accion, COLORREF c);
void prepararFondo(Estado* s, HDC dc, int w, int h);
void trozoDeFondo(Estado* s, HDC dc, const RECT& r);
int pintarCajaComandos(Estado* s, HDC dc, int izquierda, int derecha, int alto);
void pintarComandos(Estado* s, HDC dc, RECT cliente);
bool comandosTecla(Estado* s, WPARAM t);
bool comandosCaracter(Estado* s, wchar_t c);
bool comandosAccion(Estado* s, int accion, int dato);

namespace {
const UINT_PTR T_SEGUNDO = 1, T_ENTRADA = 2;
Estado* g_s = NULL;

int CALLBACK encontrada(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM lp) {
    *(bool*)lp = true;
    return 0;
}

bool hayFuente(const wchar_t* nombre) {
    LOGFONTW lf;
    ZeroMemory(&lf, sizeof(lf));
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy(lf.lfFaceName, nombre, LF_FACESIZE - 1);
    bool hay = false;
    HDC dc = GetDC(NULL);
    EnumFontFamiliesExW(dc, &lf, encontrada, (LPARAM)&hay, 0);
    ReleaseDC(NULL, dc);
    return hay;
}

void crearFuentes(Estado* s) {
    HDC pantalla = GetDC(NULL);
    s->factor = GetDeviceCaps(pantalla, LOGPIXELSY) / 96.0 * (gui::escalaInterfaz() / 100.0);
    ReleaseDC(NULL, pantalla);
    const bool variable = hayFuente(L"Segoe UI Variable Display");
    const wchar_t* display = variable ? L"Segoe UI Variable Display" : L"Segoe UI";
    const wchar_t* cuerpo = variable ? L"Segoe UI Variable Text" : L"Segoe UI";
    const std::wstring& elegida = gui::estilo().fuente;
    if (!elegida.empty() && hayFuente(elegida.c_str())) display = cuerpo = elegida.c_str();
    const double tam = gui::estilo().texto / 100.0;
    auto fuente = [&](int px, int peso, const wchar_t* cara) {
        return CreateFontW(-E(s, (int)std::lround(px * tam)), 0, 0, 0, peso, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, cara);
    };
    const wchar_t* grande = s->prog ? s->prog->letraTitulos() : L"";
    const int peso = *grande ? FW_NORMAL : FW_SEMIBOLD;
    if (!*grande) grande = display;
    s->f.titulo = fuente(27, peso, grande);
    const bool suya = grande != display;  // con letra de titulos, tambien los de dentro y las cifras grandes
    s->f.subtitulo = suya ? fuente(19, peso, grande) : fuente(17, FW_SEMIBOLD, display);
    s->f.texto = fuente(15, FW_NORMAL, cuerpo);
    s->f.negrita = fuente(15, FW_SEMIBOLD, cuerpo);
    s->f.peque = fuente(13, FW_NORMAL, cuerpo);
    s->f.mini = fuente(12, FW_NORMAL, cuerpo);
    s->f.lectura = fuente(17, FW_NORMAL, cuerpo);
    s->f.cifra = suya ? fuente(29, peso, grande) : fuente(28, FW_SEMIBOLD, display);
    s->f.enorme = fuente(40, peso, grande);
    const wchar_t* propia = s->prog ? s->prog->letraPropia() : L"";
    s->f.nombre = *propia ? CreateFontW(-E(s, 21), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, propia) : fuente(15, FW_SEMIBOLD, cuerpo);
}

void borrarFuentes(Estado* s) {
    for (HFONT f : {s->f.titulo, s->f.subtitulo, s->f.texto, s->f.negrita, s->f.peque, s->f.mini, s->f.lectura, s->f.cifra, s->f.enorme, s->f.nombre})
        if (f) DeleteObject(f);
    s->f = Fuentes();
}

}  // namespace

void rellenar(HDC dc, const RECT& r, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

// ------------------------------------------------------------------- medidas
int altoBarra(Estado* s) { return E(s, 48); }
int anchoLado(Estado* s) {
    RECT c;
    GetClientRect(s->ventana, &c);
    return E(s, s->prog->anchoLado(c.right >= E(s, 1180))) + s->ladoExtra;
}

double avanceEntre(ULONGLONG desde, int ms) {
    const double t = std::min(1.0, (double)(GetTickCount64() - desde) / ms);
    return 1.0 - std::pow(1.0 - t, 3.0);
}

double crecer(Estado* s) { return gui::estilo().animaciones && !gui::sistemaSinAnimaciones() ? avanceEntre(s->entrada, 420) : 1.0; }

void animar(Estado* s) {
    s->entrada = GetTickCount64();
    if (gui::estilo().animaciones) SetTimer(s->ventana, T_ENTRADA, 15, NULL);
}

// --------------------------------------------------------------- componentes
void icono(Estado* s, HDC dc, const char* nombre, int cx, int cy, int tam, COLORREF c, double grosor) {
    const char* t = trazosDe(nombre);
    if (!t) return;
    const float k = (float)tam / 24.0f, x0 = (float)cx - tam / 2.0f, y0 = (float)cy - tam / 2.0f;
    Gdiplus::GraphicsPath p;
    float x = 0, y = 0;
    auto num = [&]() {
        char* fin = NULL;
        const float v = (float)std::strtod(t, &fin);
        t = fin;
        return v;
    };
    auto X = [&](float v) { return x0 + v * k; };
    auto Y = [&](float v) { return y0 + v * k; };
    while (*t) {
        const char o = *t++;
        if (o == 'M') {
            p.StartFigure();
            x = num();
            y = num();
        } else if (o == 'L') {
            const float a = num(), b = num();
            p.AddLine(X(x), Y(y), X(a), Y(b));
            x = a;
            y = b;
        } else if (o == 'C') {
            float v[6];
            for (float& q : v) q = num();
            p.AddBezier(X(x), Y(y), X(v[0]), Y(v[1]), X(v[2]), Y(v[3]), X(v[4]), Y(v[5]));
            x = v[4];
            y = v[5];
        } else if (o == 'Z') {
            p.CloseFigure();
        }
    }
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::Pen lapiz(gc(c), std::max((float)s->factor * 1.2f, (float)grosor * k));
    lapiz.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
    lapiz.SetLineJoin(Gdiplus::LineJoinRound);
    g.DrawPath(&lapiz, &p);
}

int anchoBoton(Estado* s, HDC dc, const std::wstring& t, bool conIcono) { return anchoTexto(dc, s->f.negrita, t) + E(s, 32) + (conIcono ? E(s, 24) : 0); }
int anchoChip(Estado* s, HDC dc, const std::wstring& t) { return anchoTexto(dc, s->f.negrita, t) + E(s, 28); }

void botonIcono(Estado* s, HDC dc, RECT r, const char* ico, const std::wstring& t, int accion, int dato, EstiloBoton estilo) {
    const gui::Tema& tm = gui::tema();
    {
        accesible::Callado callado;
        const std::size_t antes = s->zonas.size();
        boton(s, dc, r, L"", accion, dato, estilo);
        s->zonas.resize(antes);
    }
    const COLORREF tinta = estilo == PRIMARIO ? gui::tintaSobre(tm.acento) : estilo == PELIGRO ? tm.mal : tm.texto;
    const int w = anchoTexto(dc, s->f.negrita, t) + E(s, 24), x = std::max((int)r.left + E(s, 10), (int)(r.left + r.right - w) / 2);
    icono(s, dc, ico, x + E(s, 8), (r.top + r.bottom) / 2, E(s, 17), tinta, 2);
    texto(dc, s->f.negrita, tinta, t, {x + E(s, 24), r.top, r.right - E(s, 6), r.bottom}, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    zona(s, r, accion, dato);
}

void botonSolo(Estado* s, HDC dc, RECT r, const char* ico, const std::wstring& nombre, int accion, int dato, bool sobreFoto) {
    const gui::Tema& tm = gui::tema();
    const bool h = encima(s, accion, dato);
    if (sobreFoto) {  // encima de una imagen siempre lleva placa: se ve con cualquier foto
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::GraphicsPath p;
        caminoRedondeado(p, r, E(s, 10));
        Gdiplus::SolidBrush b(gc(RGB(12, 12, 16), h ? 230 : 165));
        g.FillPath(&b, &p);
    } else if (h) {
        redondeado(dc, r, E(s, 10), tm.panelAlt);
    }
    icono(s, dc, ico, (r.left + r.right) / 2, (r.top + r.bottom) / 2, E(s, 18), sobreFoto ? RGB(255, 255, 255) : h ? tm.texto : tm.textoSuave, 2);
    accesible::describir(accesible::BOTON, nombre);
    zona(s, r, accion, dato);
    anadirPista(s, r, nombre);
}

void enlace(Estado* s, HDC dc, int derecha, int y, const std::wstring& t, int accion, int dato) {
    const gui::Tema& tm = gui::tema();
    const int w = anchoTexto(dc, s->f.negrita, t);
    RECT r = rect(derecha - w - E(s, 8), y, w + E(s, 16), E(s, 28));
    if (encima(s, accion, dato)) redondeado(dc, r, E(s, 8), tm.panelAlt);
    texto(dc, s->f.negrita, mezcla(tm.acento, tm.texto, 0.18), t, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    zona(s, r, accion, dato);
}

void tarjeta(Estado* s, HDC dc, const RECT& r) { cristal(dc, r, E(s, 14)); }

// Lo que mide una letra: la cabecera crece con ella
static int altoDe(HDC dc, HFONT f, int minimo) {
    TEXTMETRICW m;
    const HGDIOBJ antes = SelectObject(dc, f);
    const bool bien = GetTextMetricsW(dc, &m) != 0;
    SelectObject(dc, antes);
    return bien ? std::max(minimo, (int)m.tmHeight) : minimo;
}

int cabecera(Estado* s, HDC dc, Area a, const std::wstring& titulo, const std::wstring& sub, int derecha) {
    const gui::Tema& tm = gui::tema();
    const int w = a.w - derecha;
    const int ht = altoDe(dc, s->f.titulo, E(s, 38)), hs = altoDe(dc, s->f.texto, E(s, 24));
    // Un nombre largo en una ventana estrecha, con letra algo menor antes que cortado
    texto(dc, anchoTexto(dc, s->f.titulo, titulo) > w ? s->f.subtitulo : s->f.titulo, tm.texto, titulo, rect(a.x, a.y, w, ht), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (sub.empty()) return ht + E(s, 18);
    // Si no cabe al lado de los botones, pasa por debajo de ellos y usa todo el ancho
    const int baja = anchoTexto(dc, s->f.texto, sub) > w ? E(s, 6) : 0;
    return ht + baja + parrafo(s, dc, s->f.texto, tm.textoSuave, sub, a.x, a.y + ht + baja, baja ? a.w : w, baja ? 2 : 1) + std::max(0, hs - altoDeLetra(dc, s->f.texto)) + E(s, 18);
}

void tituloTarjeta(Estado* s, HDC dc, RECT r, const std::wstring& t, const std::wstring& dato) {
    const gui::Tema& tm = gui::tema();
    int dw = 0;
    if (!dato.empty()) {
        dw = anchoTexto(dc, s->f.peque, dato) + E(s, 8);
        texto(dc, s->f.peque, tm.textoSuave, dato, rect(r.right - dw, r.top, dw, E(s, 26)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    texto(dc, s->f.subtitulo, tm.texto, t, rect(r.left, r.top, r.right - r.left - dw, E(s, 26)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

void cifra(Estado* s, HDC dc, int x, int y, int w, const std::wstring& valor, const std::wstring& nombre) {
    const gui::Tema& tm = gui::tema();
    accesible::texto(rect(x, y, w, E(s, 60)), valor + L" " + nombre);
    accesible::Callado callado;
    texto(dc, s->f.cifra, tm.texto, valor, rect(x, y, w, E(s, 36)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    texto(dc, s->f.peque, tm.textoSuave, nombre, rect(x, y + E(s, 36), w, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

int vacio(Estado* s, HDC dc, int x, int y, int w, const std::wstring& titulo, const std::wstring& t, const std::wstring& hacer, int accion) {
    const gui::Tema& tm = gui::tema();
    w = std::min(w, E(s, 520));
    const int ht = altoTexto(dc, s->f.subtitulo, titulo, w), h = altoTexto(dc, s->f.texto, t, w);
    y += E(s, 24);
    texto(dc, s->f.subtitulo, tm.texto, titulo, rect(x, y, w, ht));
    y += ht + E(s, 6);
    texto(dc, s->f.texto, tm.textoSuave, t, rect(x, y, w, h));
    y += h;
    if (!hacer.empty()) {
        boton(s, dc, rect(x, y + E(s, 20), anchoBoton(s, dc, hacer), E(s, 40)), hacer, accion, 0, PRIMARIO);
        y += E(s, 60);
    }
    return y;
}

// ------------------------------------------------------------ listas planas

void raya(Estado*, HDC dc, int x, int y, int w) { rellenar(dc, rect(x, y, w, 1), gui::tema().borde); }

int altoDeLetra(HDC dc, HFONT f) {
    TEXTMETRICW m;
    const HGDIOBJ viejo = SelectObject(dc, f);
    GetTextMetricsW(dc, &m);
    SelectObject(dc, viejo);
    return m.tmHeight;
}

int parrafo(Estado* s, HDC dc, HFONT f, COLORREF c, const std::wstring& t, int x, int y, int w, int lineas) {
    if (t.empty() || w < E(s, 8)) return 0;
    const int h = std::min(altoTexto(dc, f, t, w), lineas * altoDeLetra(dc, f));
    texto(dc, f, c, t, rect(x, y, w, h), DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
    return h;
}

int cabeza(Estado* s, HDC dc, int x, int y, int w, const std::wstring& t, const std::wstring& ir, int accion, int dato) {
    const gui::Tema& tm = gui::tema();
    const int h = altoDeLetra(dc, s->f.subtitulo), wi = ir.empty() ? 0 : anchoTexto(dc, s->f.negrita, ir) + E(s, 16);
    texto(dc, s->f.subtitulo, tm.texto, t, rect(x, y, w - wi, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (wi) enlace(s, dc, x + w, y + (h - E(s, 28)) / 2, ir, accion, dato);
    rellenar(dc, rect(x, y + h + E(s, 8), w, 1), mezcla(tm.fondo, tm.texto, 0.55));
    return y + h + E(s, 9);
}

void realce(Estado* s, HDC dc, const RECT& r, int accion, int dato) {
    const gui::Tema& tm = gui::tema();
    if (encima(s, accion, dato)) redondeado(dc, r, E(s, 8), mezcla(tm.fondo, tm.texto, tm.oscuro ? 0.06 : 0.045));
}

int chips(Estado* s, HDC dc, int x, int y, int w, const std::vector<Chip>& v) {
    int xx = x;
    for (const Chip& q : v) {
        const int wq = anchoChip(s, dc, q.t);
        if (xx + wq > x + w && xx > x) {
            xx = x;
            y += E(s, 42);
        }
        chip(s, dc, xx, y, q.t, q.elegido, q.accion, q.dato);
        xx += wq + E(s, 8);
    }
    return y + (v.empty() ? 0 : E(s, 34));
}

Area indice(Estado* s, HDC dc, Area a, int y, const std::vector<EnIndice>& v, int elegido, int accion) {
    const gui::Tema& tm = gui::tema();
    if (a.w < E(s, 780)) {
        std::vector<Chip> p;
        for (const EnIndice& q : v) p.push_back({q.nombre, q.dato == elegido, accion, q.dato});
        return {a.x, chips(s, dc, a.x, y, a.w, p) + E(s, 24), a.w};
    }
    const int w = E(s, 226), alto = E(s, 38);
    int yy = y;
    for (const EnIndice& q : v) {
        const RECT r = rect(a.x - E(s, 10), yy, w, alto - E(s, 2));
        const bool el = q.dato == elegido, h = encima(s, accion, q.dato);
        if (el || h) redondeado(dc, r, E(s, 8), mezcla(tm.fondo, tm.texto, el ? (tm.oscuro ? 0.12 : 0.07) : 0.04));
        icono(s, dc, q.icono, r.left + E(s, 20), (r.top + r.bottom) / 2, E(s, 18), el ? tm.acento : tm.textoSuave);
        texto(dc, el ? s->f.negrita : s->f.texto, el || h ? tm.texto : mezcla(tm.texto, tm.textoSuave, 0.35), q.nombre, {r.left + E(s, 40), r.top, r.right - E(s, 6), r.bottom}, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        accesible::describir(accesible::OPCION, q.nombre, el);
        zona(s, r, accion, q.dato);
        yy += alto;
    }
    return {a.x + w + E(s, 28), y, a.w - w - E(s, 28)};
}

void Filas::rotulo(const std::wstring& t) {
    const gui::Tema& tm = gui::tema();
    const int h = std::max(E(s, 36), altoDeLetra(dc, s->f.titulo));
    texto(dc, s->f.titulo, tm.texto, t, rect(a.x, y - E(s, 4), a.w, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += h + E(s, 6);
    rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
    y += E(s, 16);
    primera = true;
}

RECT Filas::fila(const std::wstring& t, const std::wstring& ayuda, int control) {
    const gui::Tema& tm = gui::tema();
    if (!primera) {
        raya(s, dc, a.x, y, a.w);
        y += E(s, 14);
    }
    primera = false;
    const bool cabe = a.w - control >= E(s, 260);
    const int wt = cabe ? a.w - control - (control ? E(s, 24) : 0) : a.w;
    int h = parrafo(s, dc, s->f.negrita, tm.texto, t, a.x, y, wt, 2);
    h += parrafo(s, dc, s->f.peque, tm.textoSuave, ayuda, a.x, y + h + E(s, 1), wt, 5) + E(s, 1);
    const RECT r = cabe ? rect(a.x + a.w - control, y, control, std::max(h, E(s, 38))) : rect(a.x, y + h + E(s, 8), control, E(s, 38));
    y = std::max(y + h, control ? (int)r.bottom : 0) + E(s, 14);
    return r;
}

void Filas::opciones(const std::wstring& t, const std::wstring& ayuda, const std::vector<std::pair<std::wstring, int> >& v, int elegido, int accion) {
    int total = -E(s, 8);
    std::vector<Chip> p;
    for (const auto& q : v) {
        total += anchoChip(s, dc, q.first) + E(s, 8);
        p.push_back({q.first, q.second == elegido, accion, q.second});
    }
    if (total > a.w - E(s, 260)) {
        fila(t, ayuda, 0);
        y = chips(s, dc, a.x, y - E(s, 4), a.w, p) + E(s, 16);
        return;
    }
    const RECT r = fila(t, ayuda, total);
    chips(s, dc, r.left, (r.top + r.bottom - E(s, 34)) / 2, total + E(s, 8), p);
}

void Filas::llave(const std::wstring& t, const std::wstring& ayuda, bool puesto, int accion, int dato) {
    const RECT r = fila(t, ayuda, E(s, 56));
    interruptor(s, dc, r.right - E(s, 44), (r.top + r.bottom) / 2 - E(s, 17), puesto, L"", accion, dato, t);
}

void Filas::botones(const std::wstring& t, const std::wstring& ayuda, const std::wstring& uno, int accion, const std::wstring& otro, int accion2) {
    const int w1 = anchoBoton(s, dc, uno), w2 = otro.empty() ? 0 : anchoBoton(s, dc, otro);
    const RECT r = fila(t, ayuda, w1 + (w2 ? w2 + E(s, 8) : 0));
    const int by = (r.top + r.bottom - E(s, 38)) / 2;
    boton(s, dc, rect(r.right - w1, by, w1, E(s, 38)), uno, accion);
    if (w2) boton(s, dc, rect(r.right - w1 - E(s, 8) - w2, by, w2, E(s, 38)), otro, accion2, 0, FANTASMA);
}

int ayuda(Estado* s, HDC dc, Area a, const std::vector<TemaAyuda>& temas, const std::vector<std::pair<std::wstring, std::wstring> >& atajos) {
    const gui::Tema& tm = gui::tema();
    const int w = std::min(a.w, E(s, 680));
    int y = a.y;
    for (const TemaAyuda& q : temas) {
        y += parrafo(s, dc, s->f.negrita, tm.texto, q.titulo, a.x, y, w, 2) + E(s, 3);
        y += parrafo(s, dc, s->f.texto, tm.textoSuave, q.texto, a.x, y, w, 8) + E(s, 18);
    }
    y = cabeza(s, dc, a.x, y + E(s, 8), w, L"Atajos") + E(s, 4);
    int ancho = 0;
    for (const auto& q : atajos) ancho = std::max(ancho, anchoTexto(dc, s->f.negrita, q.first));
    ancho += E(s, 28);
    const int alto = std::max(E(s, 32), altoDeLetra(dc, s->f.texto) + E(s, 10));
    for (const auto& q : atajos) {
        texto(dc, s->f.negrita, tm.texto, q.first, rect(a.x, y, ancho, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.texto, tm.textoSuave, q.second, rect(a.x + ancho, y, w - ancho, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += alto;
    }
    return y;
}

int galeriaTemas(Estado* s, HDC dc, Area a, int elegido, int accion, int propio) {
    const gui::Tema& tm = gui::tema();
    const int hueco = E(s, 14), col = std::max(2, std::min(6, (a.w + hueco) / (E(s, 124) + hueco))), ancho = (a.w - (col - 1) * hueco) / col, alto = ancho * 58 / 100;
    int y = a.y;
    for (int claro = 0; claro < 2; ++claro) {
        y += parrafo(s, dc, s->f.subtitulo, tm.texto, claro ? L"Temas claros" : L"Temas oscuros", a.x, y, a.w, 1) + E(s, 12);
        int puesto = 0;
        for (int k = propio < 0 ? 0 : -2; k < numEstilos(); ++k) {  // los dos de la casa van delante
            const int i = k < 0 ? propio + k + 2 : k;
            const EstiloDeSerie& q = estiloDeSerie(i);
            if (q.oscuro == (claro == 1) || (k >= 0 && propio >= 0 && (k == propio || k == propio + 1))) continue;
            const gui::Tema t = gui::componerTema(q.oscuro, colorDe(q.acento), q.paleta, false);
            const int x = a.x + puesto % col * (ancho + hueco), py = y + puesto / col * (alto + E(s, 38));
            ++puesto;
            const RECT r = rect(x, py, ancho, alto);
            const bool el = elegido == i;
            // La ventana en pequeno: el menu, un titulo, dos renglones y una barra
            redondeado(dc, r, E(s, 12), t.fondo, mezcla(tm.fondo, tm.borde, 0.9));
            const RECT menu = rect(x + ancho * 9 / 100, py + alto * 16 / 100, ancho * 20 / 100, alto * 68 / 100);
            redondeado(dc, menu, std::max(E(s, 2), E(s, 6) * q.esquinas / 100), t.panelAlt);
            circulo(dc, menu.left + E(s, 8), menu.top + E(s, 9), std::max(2, E(s, 3)), t.acento);
            const int px = menu.right + E(s, 10), pw = r.right - ancho * 10 / 100 - px;
            redondeado(dc, rect(px, menu.top + E(s, 2), pw * 60 / 100, E(s, 6)), E(s, 2), t.texto);
            redondeado(dc, rect(px, menu.top + E(s, 15), pw, E(s, 4)), E(s, 2), mezcla(t.fondo, t.textoSuave, 0.7));
            redondeado(dc, rect(px, menu.top + E(s, 23), pw * 80 / 100, E(s, 4)), E(s, 2), mezcla(t.fondo, t.textoSuave, 0.7));
            redondeado(dc, rect(px, menu.bottom - E(s, 8), pw, E(s, 6)), E(s, 2), t.panelAlt);
            redondeado(dc, rect(px, menu.bottom - E(s, 8), pw * 62 / 100, E(s, 6)), E(s, 2), t.acento);
            if (el || encima(s, accion, i)) contorno(dc, r, E(s, 12), el ? tm.acento : tm.textoSuave, (float)E(s, el ? 3 : 2));
            texto(dc, s->f.peque, el ? tm.texto : tm.textoSuave, q.nombre, rect(x + E(s, 2), py + alto + E(s, 4), ancho, E(s, 24)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            accesible::describir(accesible::OPCION, std::wstring(q.nombre) + L", " + q.lema + (q.oscuro ? L", oscuro" : L", claro"), el);
            zona(s, rect(x, py, ancho, alto + E(s, 30)), accion, i);
            anadirPista(s, r, q.lema);
        }
        y += (puesto + col - 1) / col * (alto + E(s, 38)) + E(s, 14);
    }
    return y;
}

void anadirPista(Estado* s, const RECT& r, const std::wstring& t) {
    s->pistas.push_back({r, t});
    accesible::pista(r, t);
}

// ------------------------------------------------------------------- campos
namespace {
Campo* campoDe(Estado* s, int id) {
    for (Campo& c : s->campos)
        if (c.id == id) return &c;
    return NULL;
}

// Al escribir por debajo de lo que se ve, la pagina baja sola.
void seguirCursor(Estado* s, Campo* c) {
    if (!c->multi || IsRectEmpty(&c->r)) return;
    DWORD ini = 0, fin = 0;
    SendMessageW(c->h, EM_GETSEL, (WPARAM)&ini, (LPARAM)&fin);
    const LRESULT en = SendMessageW(c->h, EM_POSFROMCHAR, fin ? fin - 1 : 0, 0);
    if (en == -1) return;
    const int alto = E(s, 28), y = c->r.top + (short)HIWORD(en), abajo = y + 2 * alto - s->cuerpo.bottom, arriba = s->cuerpo.top + E(s, 8) - y;
    if (abajo > 0) desplazar(s, abajo);
    else if (arriba > 0) desplazar(s, -arriba);
}

COLORREF tintaDe(const Campo& c, bool suave) {
    const gui::Tema& tm = gui::tema();
    if (gui::contrasteEntre(tm.texto, c.fondo) >= 4.5) return suave ? tm.textoSuave : tm.texto;
    const COLORREF t = gui::tintaSobre(c.fondo);
    return suave ? mezcla(t, c.fondo, 0.3) : t;
}

LRESULT CALLBACK procCampo(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR datos) {
    Estado* s = (Estado*)datos;
    const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    Campo* c = campoDe(s, (int)id);
    if (msg == WM_KEYDOWN) {
        if (wp == VK_TAB) {
            moverFocoZonas(s, GetKeyState(VK_SHIFT) & 0x8000 ? -1 : 1, [s](int d) { s->ficha ? fichaRueda(s, d) : desplazar(s, d); });
            return 0;
        }
        if (s->ficha) {
            if ((wp == VK_RETURN && (!(c && c->multi) || ctrl)) || wp == VK_ESCAPE) return fichaTecla(s, wp, true), 0;
            if (wp == 'A' && ctrl) return SendMessageW(h, EM_SETSEL, 0, -1), 0;
            return DefSubclassProc(h, msg, wp, lp);
        }
        if (s->prog->campoTecla((int)id, wp)) return 0;
        if (wp == VK_ESCAPE) {
            SetFocus(s->ventana);
            return 0;
        }
        if (wp == 'A' && ctrl) {
            SendMessageW(h, EM_SETSEL, 0, -1);
            return 0;
        }
        if (wp == 'V' && ctrl && !IsClipboardFormatAvailable(CF_UNICODETEXT) && s->prog->pegar()) return 0;
    }
    if (msg == WM_CHAR && (wp == VK_ESCAPE || wp == VK_TAB || (wp == VK_RETURN && !(c && c->multi)) || wp == 1)) return 0;  // sin pitido
    if (msg == WM_MOUSEWHEEL) return SendMessageW(s->ventana, msg, wp, lp);
    if (msg == WM_SETFOCUS) {
        s->foco = false;
        s->focoAccion = A_CAMPO;
        s->focoDato = (int)id;
        repintar(s);
    }
    if (msg == WM_KILLFOCUS) repintar(s);
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, procCampo, id);
    const LRESULT r = DefSubclassProc(h, msg, wp, lp);
    if (msg == WM_KILLFOCUS && id < 9000) s->prog->campoSale((int)id);
    if (msg == WM_PAINT && c && GetWindowTextLengthW(h) == 0) {
        HDC dc = GetDC(h);
        RECT q;
        GetClientRect(h, &q);
        accesible::Callado callado;
        texto(dc, c->letra, tintaDe(*c, true), c->ejemplo, q, c->multi ? DT_LEFT | DT_TOP | DT_WORDBREAK : DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
        ReleaseDC(h, dc);
    }
    return r;
}

void colocarCampos(Estado* s) {
    const bool tapados = s->comandos || !s->menu.empty();
    for (Campo& c : s->campos) {
        RECT marco = s->cuerpo, v;
        if (s->ficha) marco = s->fichaCuerpo;
        else if (hayCapaEncima(s) || s->prog->entera()) GetClientRect(s->ventana, &marco);
        const bool ver = !tapados && !IsRectEmpty(&c.r) && IntersectRect(&v, &c.r, &marco);
        if (!ver) {
            if (IsWindowVisible(c.h)) {
                if (GetFocus() == c.h) SetFocus(s->ventana);
                ShowWindow(c.h, SW_HIDE);
            }
            c.puesto = c.corte = RECT();
            continue;
        }
        if (!EqualRect(&c.puesto, &c.r)) {
            MoveWindow(c.h, c.r.left, c.r.top, c.r.right - c.r.left, c.r.bottom - c.r.top, TRUE);
            c.puesto = c.r;
        }
        // Lo que se sale de la pagina se recorta: los controles de Windows van siempre por encima del dibujo
        OffsetRect(&v, -c.r.left, -c.r.top);
        // Solo si cambia: recortar repinta la ventana de debajo, y hacerlo en cada pintado no acabaria nunca
        if (!EqualRect(&c.corte, &v)) {
            SetWindowRgn(c.h, CreateRectRgnIndirect(&v), TRUE);
            c.corte = v;
        }
        if (!IsWindowVisible(c.h)) ShowWindow(c.h, SW_SHOWNA);
    }
}
}  // namespace

HWND campo(Estado* s, int id) {
    Campo* c = campoDe(s, id);
    return c ? c->h : NULL;
}

void crearCampo(Estado* s, int id, bool multi, const std::wstring& ejemplo, const std::wstring& nombre, int limite) {
    Campo c;
    c.id = id;
    c.multi = multi;
    c.ejemplo = ejemplo;
    c.letra = s->f.texto;
    c.h = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | (multi ? ES_MULTILINE | ES_WANTRETURN : ES_AUTOHSCROLL), 0, 0, 10, 10, s->ventana, (HMENU)(INT_PTR)id,
                          GetModuleHandleW(NULL), NULL);
    SendMessageW(c.h, EM_SETLIMITTEXT, (WPARAM)limite, 0);
    SetWindowSubclass(c.h, procCampo, (UINT_PTR)id, (DWORD_PTR)s);
    accesible::nombrar(c.h, nombre);
    s->campos.push_back(c);
}

Estado* estadoDe(HWND h) { return h && g_s && g_s->ventana == h ? g_s : NULL; }

void quitarCampo(Estado* s, int id) {
    for (std::size_t i = 0; i < s->campos.size(); ++i)
        if (s->campos[i].id == id) {
            const Campo c = s->campos[i];
            s->campos.erase(s->campos.begin() + (std::ptrdiff_t)i);
            DestroyWindow(c.h);
            if (c.brocha) DeleteObject(c.brocha);
            return;
        }
}

void ponerCampo(Estado* s, HDC dc, int id, RECT r, COLORREF fondo, HFONT letra) {
    Campo* c = campoDe(s, id);
    if (!c) return;
    if (c->letra != letra || !c->brocha) {
        c->letra = letra;
        SendMessageW(c->h, WM_SETFONT, (WPARAM)letra, TRUE);
        SendMessageW(c->h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    }
    if (c->fondo != fondo || !c->brocha) {
        if (c->brocha) DeleteObject(c->brocha);
        c->brocha = CreateSolidBrush(fondo);
        c->fondo = fondo;
        InvalidateRect(c->h, NULL, TRUE);
    }
    c->r = r;
    // Debajo va el mismo texto dibujado: se sigue viendo si un menu o el buscador esconden el campo
    accesible::Callado callado;
    std::wstring t = textoDe(s, id);
    if (const wchar_t tapa = (wchar_t)SendMessageW(c->h, EM_GETPASSWORDCHAR, 0, 0)) t.assign(t.size(), tapa);  // una clave no se ensena nunca
    texto(dc, letra, tintaDe(*c, t.empty()), t.empty() ? c->ejemplo : t, r,
          c->multi ? DT_LEFT | DT_TOP | DT_WORDBREAK | DT_EDITCONTROL : DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
    s->camposEn.push_back({s->zonas.size(), id});
}

bool campoActivo(Estado* s, int id) { return GetFocus() == campo(s, id); }

std::wstring textoDe(Estado* s, int id) {
    HWND h = campo(s, id);
    const int n = GetWindowTextLengthW(h);
    std::wstring t((std::size_t)n + 1, L'\0');
    GetWindowTextW(h, &t[0], n + 1);
    t.resize((std::size_t)n);
    return t;
}

void ponerTexto(Estado* s, int id, const std::wstring& t) {
    if (textoDe(s, id) != t) SetWindowTextW(campo(s, id), t.c_str());
}

// ------------------------------------------------------------ avisos y menus
void repintar(Estado* s) {
    if (s->ventana) InvalidateRect(s->ventana, NULL, FALSE);
}

void avisar(Estado* s, const std::wstring& t, bool conDeshacer) {
    s->aviso = t;
    s->avisoHasta = GetTickCount64() + (conDeshacer ? 9000 : 5000);
    s->avisoDeshacer = conDeshacer;
    s->avisoDicho = false;
    repintar(s);
}

void abrirMenu(Estado* s, const std::vector<OpcionMenu>& opciones) {
    if (opciones.empty()) return;
    s->menu = opciones;
    s->menuEn = s->raton;
    s->vueltaAccion = s->foco ? s->focoAccion : (int)A_NADA;
    s->vueltaDato = s->focoDato;
    if (s->foco) enfocar(s, opciones[0].accion, opciones[0].dato);
    repintar(s);
}

static void cerrarMenu(Estado* s) {
    s->menu.clear();
    if (s->foco) enfocar(s, s->vueltaAccion, s->vueltaDato);
    repintar(s);
}

void enfocar(Estado* s, int accion, int dato) {
    s->foco = accion != A_NADA;
    s->focoAccion = accion;
    s->focoDato = dato;
    accesible::foco(s->ventana, accion, dato);
    repintar(s);
}

void desplazar(Estado* s, int delta) {
    s->scroll = std::max(0, std::min(std::max(0, s->altoContenido - s->altoVisible), s->scroll + delta));
    repintar(s);
}

const Zona* zonaEn(Estado* s, POINT pt) {
    for (auto it = s->zonas.rbegin(); it != s->zonas.rend(); ++it)
        if (it->accion != A_NADA && PtInRect(&it->r, pt)) return &*it;
    return NULL;
}

void irA(Estado* s, int seccion) {
    const std::vector<ItemLado> items = s->prog->lado();
    if (seccion != s->seccion) {
        s->scroll = 0;
        animar(s);
        s->seccion = seccion;
        std::wstring nombre = s->prog->nombreDe(seccion);
        for (const ItemLado& it : items)
            if (it.seccion == seccion) nombre = it.nombre;
        if (!nombre.empty()) {
            SetWindowTextW(s->ventana, (nombre + L" - " + s->prog->nombre()).c_str());
            if (!(s->foco && s->focoAccion == A_SECCION && s->focoDato == seccion)) {
                quitarFoco(s);
                accesible::decir(s->ventana, nombre);
            }
        }
    }
    s->menu.clear();
    s->pista = -1;
    s->hoverAccion = A_NADA;
    s->prog->seccionCambiada();
    repintar(s);
}

void aparienciaCambiada(Estado* s) {
    if (!s->ventana) return;
    borrarFuentes(s);
    crearFuentes(s);
    if (s->fondo) DeleteObject(s->fondo);
    s->fondo = NULL;
    for (Campo& c : s->campos) c.letra = NULL;
    gui::barraDeTituloOscura(s->ventana);
    RedrawWindow(s->ventana, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void ejecutar(Estado* s, int accion, int dato) {
    if (s->ficha && accion != A_MINIMIZAR && accion != A_MAXIMIZAR && accion != A_CERRAR) return fichaAccion(s, accion, dato);
    if (s->prog->bloqueado() && accion != A_MINIMIZAR && accion != A_MAXIMIZAR && accion != A_CERRAR) {
        s->prog->ejecutar(accion, dato);
        return repintar(s);
    }
    if (comandosAccion(s, accion, dato)) return;
    if (accion == A_CERRAR_MENU) return cerrarMenu(s);
    if (!s->menu.empty()) {  // se ha elegido algo del menu
        s->menu.clear();
        if (s->foco) enfocar(s, s->vueltaAccion, s->vueltaDato);
    }
    switch (accion) {
        case A_NADA: return;
        case A_MINIMIZAR: ShowWindow(s->ventana, SW_MINIMIZE); return;
        case A_MAXIMIZAR: ShowWindow(s->ventana, IsZoomed(s->ventana) ? SW_RESTORE : SW_MAXIMIZE); return;
        case A_CERRAR: PostMessageW(s->ventana, WM_CLOSE, 0, 0); return;
        case A_SECCION: irA(s, dato); return;
        case A_MOVIL: movil::abrir(s); return;
        default: s->prog->ejecutar(accion, dato); repintar(s);
    }
}

// -------------------------------------------------------------------- pintar
namespace {
// Con la letra grande los nombres largos no caben en el ancho de siempre: el menu crece lo justo, sin comerse la pagina
void medirLado(Estado* s, HDC dc, int ancho) {
    s->ladoExtra = 0;
    const int base = anchoLado(s);
    int falta = 0;
    for (const ItemLado& it : s->prog->lado()) {
        // Con sitio para el numero aunque ahora no lo lleve: al leer no debe bailar el ancho
        const int n = it.abajo ? 0 : anchoTexto(dc, s->f.peque, s->prog->contador(it.seccion) > 9 ? L"00" : L"0") + E(s, 8);
        falta = std::max(falta, E(s, 10 + 42 + 10 + 10) + anchoTexto(dc, s->f.negrita, it.nombre) + n + 1 - base);
    }
    s->ladoExtra = std::max(0, std::min(falta, std::min(E(s, 90), ancho - base - E(s, 560))));
}

void pintarLado(Estado* s, HDC dc, RECT lado) {
    const gui::Tema& tm = gui::tema();
    const bool liso = !gui::estilo().cristal && !gui::estilo().fondo;  // sin fondo pintado debajo no hace falta que transparente
    const COLORREF fondo = liso ? mezcla(tm.fondo, tm.panelAlt, 0.55) : mezcla(tm.fondo, tm.panel, 0.55);
    Gdiplus::Graphics g(dc);
    Gdiplus::SolidBrush b(gc(fondo, liso ? 255 : tm.oscuro ? 150 : 190));
    g.FillRectangle(&b, (int)lado.left, (int)lado.top, (int)(lado.right - lado.left), (int)(lado.bottom - lado.top));
    linea(dc, lado.right - 0.5f, (float)lado.top, lado.right - 0.5f, (float)lado.bottom, tm.borde, 1.0f);
    const int x = lado.left + E(s, 10), w = lado.right - lado.left - E(s, 20), alto = E(s, 38);
    int y = lado.top + E(s, 14), pie = lado.bottom - E(s, 12);
    y += s->prog->pintarSobreLado(dc, rect(x, y, w, E(s, 60)));
    const std::vector<ItemLado> items = s->prog->lado();
    const int elegida = s->prog->enMenu(s->seccion);
    for (const ItemLado& it : items) pie -= it.abajo ? alto : 0;
    for (const ItemLado& it : items) {
        int& yy = it.abajo ? pie : y;
        if (it.aparte) {
            linea(dc, (float)x + E(s, 12), yy + E(s, 8) + 0.5f, (float)x + w - E(s, 12), yy + E(s, 8) + 0.5f, tm.borde, 1.0f);
            yy += E(s, 17);
        }
        RECT r = rect(x, yy, w, alto - E(s, 2));
        const bool activa = elegida == it.seccion, h = encima(s, A_SECCION, it.seccion);
        if (activa) redondeado(dc, r, E(s, 10), gui::estilo().cristal ? mezcla(tm.panel, tm.acento, tm.oscuro ? 0.24 : 0.15) : mezcla(tm.fondo, tm.texto, tm.oscuro ? 0.13 : 0.08));
        else if (h) redondeado(dc, r, E(s, 10), tm.panelAlt);
        const int cy = (r.top + r.bottom) / 2;
        icono(s, dc, it.icono, r.left + E(s, 21), cy, E(s, 18), it.color != CLR_INVALID && !gui::sistemaConContraste() ? it.color : activa ? tm.acento : h ? tm.texto : tm.textoSuave);
        int derecha = r.right - E(s, 10);
        const int n = s->prog->contador(it.seccion);
        if (n > 0) {
            const std::wstring t = std::to_wstring(n);
            const int nw = anchoTexto(dc, s->f.peque, t);
            accesible::Callado callado;
            texto(dc, s->f.peque, tm.textoSuave, t, rect(derecha - nw, r.top, nw + 1, r.bottom - r.top), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            derecha -= nw + E(s, 8);
        }
        const HFONT letra = activa ? s->f.negrita : s->f.texto;
        texto(dc, letra, activa || h ? tm.texto : mezcla(tm.texto, tm.textoSuave, 0.35), it.nombre,
              {r.left + E(s, 42), r.top, derecha, r.bottom}, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (anchoTexto(dc, letra, it.nombre) > derecha - r.left - E(s, 42)) anadirPista(s, r, it.nombre);  // si se corta, entero al pasar
        accesible::describir(accesible::SECCION, it.nombre + (n > 0 ? L", " + std::to_wstring(n) : std::wstring()), activa);
        zona(s, rect(x, yy, w, alto), A_SECCION, it.seccion);
        yy += alto;
    }
}

const ULONG_PTR ARCHIVOS = 0x4C495331;  // «LIS1»
const ULONG_PTR RECADO = 0x4C495332;    // «LIS2»: una linea para apuntar
const LRESULT HECHO = 7, CERRADO_CON_CLAVE = 8, AHORA_NO = 9;  // lo que contesta

int huecoBarra(Estado* s) { return 3 * E(s, 46) + E(s, s->prog->hayMovil() ? 100 : 60); }  // los botones de la derecha

void pintarBarraTitulo(Estado* s, HDC dc, RECT b) {
    const gui::Tema& tm = gui::tema();
    const COLORREF fondo = gui::colorBarraSuperior(), tinta = gui::textoBarraSuperior();
    rellenar(dc, b, fondo);
    if (gui::estilo().barra == 4) linea(dc, (float)b.left + anchoLado(s), b.bottom - 0.5f, (float)b.right, b.bottom - 0.5f, tm.borde, 1.0f);
    const int h = b.bottom - b.top, x = b.left + E(s, 16);
    const std::wstring nombre = s->prog->nombre();
    RECT u = rect(x, (h - E(s, 26)) / 2, E(s, 26), E(s, 26));
    redondeado(dc, u, E(s, 7), tm.acento);
    if (gui::sistemaConContraste() || !s->prog->marca(dc, u)) {
        accesible::Callado callado;
        texto(dc, s->f.negrita, gui::tintaSobre(tm.acento), nombre.substr(0, 1), u, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    texto(dc, s->f.nombre, tinta, nombre, rect(x + E(s, 36), 0, E(s, 150), h), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    const int izquierda = b.left + anchoLado(s) + E(s, 22), derecha = b.right - huecoBarra(s);
    s->enBarra = s->prog->pintarEnBarra(dc, {izquierda, b.top, derecha, b.bottom});
    if (s->enBarra) s->enBarra += E(s, 12);
    pintarCajaComandos(s, dc, izquierda, derecha - s->enBarra, h);
    const int bw = E(s, 46), acciones[] = {A_CERRAR, A_MAXIMIZAR, A_MINIMIZAR};
    for (int i = 0; i < 3; ++i) {
        RECT r = rect(b.right - (i + 1) * bw, 0, bw, h);
        if (encima(s, acciones[i])) rellenar(dc, r, i == 0 ? RGB(196, 43, 28) : mezcla(fondo, tinta, 0.12));
        iconoVentana(s, dc, r, acciones[i], tinta);
        zona(s, r, acciones[i]);
    }
    RECT m = rect(b.right - 3 * bw - E(s, 44), (h - E(s, 32)) / 2, E(s, 36), E(s, 32));
    if (encima(s, A_MODO)) redondeado(dc, m, E(s, 8), mezcla(fondo, tinta, 0.12));
    icono(s, dc, tm.oscuro ? "sun" : "moon", (m.left + m.right) / 2, (m.top + m.bottom) / 2, E(s, 17), mezcla(tinta, fondo, 0.15));
    const std::wstring modo = tm.oscuro ? L"Cambiar a claro" : L"Cambiar a oscuro";
    accesible::describir(accesible::BOTON, modo);
    zona(s, m, A_MODO);
    anadirPista(s, m, modo + L" (Ctrl+T)");
    if (!s->prog->hayMovil()) return;
    OffsetRect(&m, -E(s, 40), 0);
    const bool puesto = movil::encendido();
    if (encima(s, A_MOVIL)) redondeado(dc, m, E(s, 8), mezcla(fondo, tinta, 0.12));
    icono(s, dc, "smartphone", (m.left + m.right) / 2, (m.top + m.bottom) / 2, E(s, 17), puesto ? mezcla(tm.acento, tinta, 0.2) : mezcla(tinta, fondo, 0.15));
    if (puesto) circulo(dc, m.right - E(s, 9), m.top + E(s, 9), E(s, 3), tm.acento);
    const std::wstring que = puesto ? L"El móvil puede entrar: ver el código o apagarlo" : L"Usar en el móvil";
    accesible::describir(accesible::BOTON, que);
    zona(s, m, A_MOVIL);
    anadirPista(s, m, que);
}

void pintarAviso(Estado* s, HDC dc, RECT b) {
    if (s->aviso.empty() || GetTickCount64() > s->avisoHasta) return;
    const gui::Tema& tm = gui::tema();
    const int limite = b.right - huecoBarra(s) - s->enBarra;
    int x = b.left + anchoLado(s) + E(s, 22);
    if (limite - x > E(s, 320 + 14 + 300)) x += E(s, 320 + 14);  // al lado del buscador; si no cabe, encima
    const int bw = s->avisoDeshacer ? anchoTexto(dc, s->f.negrita, L"Deshacer") + E(s, 28) : 0;
    const int w = std::min(anchoTexto(dc, s->f.negrita, s->aviso) + E(s, 48) + bw, limite - x), h = E(s, 34), y = (b.bottom - b.top - h) / 2;
    if (w < E(s, 60)) return;
    rellenar(dc, {x, b.top, limite, b.bottom}, gui::colorBarraSuperior());
    redondeado(dc, rect(x, y, w, h), h / 2, tm.acento);
    const COLORREF tinta = gui::tintaSobre(tm.acento);
    texto(dc, s->f.negrita, tinta, s->aviso, rect(x + E(s, 16), y, w - E(s, 28) - bw, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (!bw) return;
    RECT d = rect(x + w - bw - E(s, 4), y + E(s, 4), bw, h - E(s, 8));
    redondeado(dc, d, (h - E(s, 8)) / 2, mezcla(tm.acento, tinta, encima(s, A_DESHACER) ? 0.34 : 0.18));
    texto(dc, s->f.negrita, tinta, L"Deshacer", d, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    zona(s, d, A_DESHACER);
    anadirPista(s, d, L"También con Ctrl+Z");
}

void pintarMenu(Estado* s, HDC dc, RECT cliente) {
    if (s->menu.empty()) return;
    const gui::Tema& tm = gui::tema();
    // Los largos van en varias columnas: nunca se salen de la ventana
    const int fila = E(s, 36), n = (int)s->menu.size(), caben = std::max(4, ((int)cliente.bottom - altoBarra(s) - E(s, 40)) / fila), columnas = (n + caben - 1) / caben, filas = (n + columnas - 1) / columnas, h = filas * fila + E(s, 12);
    int w1 = E(s, 148);
    for (const OpcionMenu& o : s->menu) w1 = std::max(w1, anchoTexto(dc, s->f.texto, o.t) + E(s, 28));
    const int w = w1 * columnas + E(s, 12);
    const int x = std::max(E(s, 8), std::min((int)s->menuEn.x, (int)cliente.right - w - E(s, 8)));
    const int y = std::max(altoBarra(s), std::min((int)s->menuEn.y, (int)cliente.bottom - h - E(s, 8)));
    s->zonas.clear();  // mientras esta abierto, lo demas solo lo cierra
    accesible::describir(accesible::NADA);
    zona(s, cliente, A_CERRAR_MENU);
    const RECT r = rect(x, y, w, h);
    for (int i = 4; i >= 1; --i) {
        RECT q = r;
        InflateRect(&q, i * 2, i * 2);
        OffsetRect(&q, 0, E(s, 3));
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::GraphicsPath c;
        caminoRedondeado(c, q, E(s, 12) + i * 2);
        Gdiplus::SolidBrush b(gc(RGB(0, 0, 0), tm.oscuro ? 34 : 12));
        g.FillPath(&b, &c);
    }
    redondeado(dc, r, E(s, 12), mezcla(tm.panel, tm.panelAlt, 0.5), mezcla(tm.borde, tm.textoSuave, 0.2));
    for (std::size_t i = 0; i < s->menu.size(); ++i) {
        const OpcionMenu& o = s->menu[i];
        const RECT f = rect(x + E(s, 6) + (int)i / filas * w1, y + E(s, 6) + (int)i % filas * fila, w1, fila);
        if (encima(s, o.accion, o.dato)) redondeado(dc, f, E(s, 8), o.peligro ? mezcla(tm.panel, tm.mal, 0.22) : mezcla(tm.panelAlt, tm.acento, 0.20));
        texto(dc, s->f.texto, o.peligro ? tm.mal : tm.texto, o.t, rect(f.left + E(s, 12), f.top, f.right - f.left - E(s, 16), fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        accesible::describir(accesible::MENU);
        zona(s, f, o.accion, o.dato);
    }
    s->pista = -1;
}

void pintarPista(Estado* s, HDC dc, RECT cliente) {
    if (s->pista < 0 || (std::size_t)s->pista >= s->pistas.size()) return;
    const gui::Tema& tm = gui::tema();
    const std::wstring& t = s->pistas[(std::size_t)s->pista].t;
    accesible::Callado callado;
    const int tw = std::min(anchoTexto(dc, s->f.peque, t), E(s, 340)), th = altoTexto(dc, s->f.peque, t, tw + 2), w = tw + E(s, 22), h = th + E(s, 14);
    const int x = std::min((int)s->raton.x + E(s, 14), (int)cliente.right - w - E(s, 6));
    int y = s->raton.y - h - E(s, 8);
    if (y < altoBarra(s)) y = s->raton.y + E(s, 22);
    const COLORREF fondo = tm.oscuro ? mezcla(tm.panelAlt, RGB(255, 255, 255), 0.08) : RGB(28, 32, 42);
    redondeado(dc, rect(x, y, w, h), E(s, 8), fondo, tm.oscuro ? mezcla(fondo, RGB(255, 255, 255), 0.12) : fondo);
    texto(dc, s->f.peque, tm.oscuro ? tm.texto : RGB(242, 244, 248), t, rect(x + E(s, 11), y + E(s, 7), tw + 2, th));
}

void pintar(Estado* s, HDC dc) {
    const gui::Tema& tm = gui::tema();
    RECT cliente;
    GetClientRect(s->ventana, &cliente);
    accesible::empezar(s->ventana);
    empezarZonas(s);
    s->pistas.clear();
    s->camposEn.clear();
    for (Campo& c : s->campos) c.r = RECT();
    auto meterCampos = [&]() {
        for (std::size_t i = s->camposEn.size(); i > 0; --i) {
            const std::pair<std::size_t, int>& q = s->camposEn[i - 1];
            if (q.first > s->zonasTodas.size()) continue;
            s->zonasTodas.insert(s->zonasTodas.begin() + (std::ptrdiff_t)q.first, Zona{campoDe(s, q.second)->r, A_CAMPO, q.second});
            if (s->delContenido) ++s->delContenido;
        }
    };
    if (s->prog->pantallaEntera(dc, cliente)) {
        s->zonasTodas = s->zonas;
        s->delContenido = 0;
        s->cuerpo = s->barraCarril = s->barraPulgar = RECT();
        if (s->ficha) {
            for (const auto& q : s->camposEn) campoDe(s, q.second)->r = RECT();
            s->camposEn.clear();
            pintarFicha(s, dc, cliente);
            s->zonasTodas = s->fichaTodas;
            s->delContenido = s->fichaDentro;
            meterCampos();
        }
        pintarMenu(s, dc, cliente);
        pintarFoco(s, dc);
        pintarPista(s, dc, cliente);
        colocarCampos(s);
        return accesible::acabar(s->ventana);
    }
    prepararFondo(s, dc, cliente.right, cliente.bottom);
    trozoDeFondo(s, dc, cliente);
    medirLado(s, dc, cliente.right);
    const RECT barraT = {0, 0, cliente.right, altoBarra(s)}, lado = {0, barraT.bottom, anchoLado(s), cliente.bottom};
    s->cuerpo = {lado.right, barraT.bottom, cliente.right, cliente.bottom};
    s->altoVisible = s->cuerpo.bottom - s->cuerpo.top;
    const int libre = s->cuerpo.right - s->cuerpo.left, margen = libre > E(s, 860) ? E(s, 32) : E(s, 20);
    Area a;
    a.w = std::min(libre - 2 * margen, E(s, 1240));
    a.x = s->cuerpo.left + (libre - a.w) / 2;
    a.y = s->cuerpo.top + E(s, 24) - s->scroll;
    const int fin = s->prog->pintar(dc, a);
    s->altoContenido = fin + s->scroll - s->cuerpo.top + E(s, 28);
    s->zonasTodas = s->zonas;
    for (Zona& z : s->zonas) {
        RECT v;
        if (!IntersectRect(&v, &z.r, &s->cuerpo)) z.accion = A_NADA;
        else z.r = v;
    }
    for (Pista& q : s->pistas) {
        RECT v;
        if (!IntersectRect(&v, &q.r, &s->cuerpo)) q.r = RECT();
        else q.r = v;
    }
    const int maximo = std::max(0, s->altoContenido - s->altoVisible);
    if (s->scroll > maximo) {
        s->scroll = maximo;
        repintar(s);
    }
    s->barraCarril = s->barraPulgar = RECT();
    if (maximo > 0) {
        s->barraCarril = rect(s->cuerpo.right - E(s, 16), s->cuerpo.top, E(s, 16), s->altoVisible);
        const int pista = s->altoVisible - E(s, 12), largo = std::max(E(s, 40), (int)((long long)pista * s->altoVisible / s->altoContenido));
        const int ancho = s->barraEncima || s->barraArrastre ? E(s, 8) : E(s, 5);
        s->barraPulgar = rect(s->cuerpo.right - ancho - E(s, 4), s->cuerpo.top + E(s, 6) + (int)((long long)(pista - largo) * s->scroll / maximo), ancho, largo);
        redondeado(dc, s->barraPulgar, ancho / 2, mezcla(tm.fondo, tm.textoSuave, s->barraEncima || s->barraArrastre ? 0.7 : 0.4));
    }
    const std::size_t contenido = s->zonas.size();
    pintarLado(s, dc, lado);
    pintarBarraTitulo(s, dc, barraT);
    pintarAviso(s, dc, barraT);
    s->zonasTodas.insert(s->zonasTodas.end(), s->zonas.begin() + (std::ptrdiff_t)contenido, s->zonas.end());
    s->delContenido = contenido;
    meterCampos();
    std::size_t antes = s->camposEn.size();
    s->prog->pintarCapa(dc, cliente);
    if (s->ficha) {
        antes = s->camposEn.size();
        pintarFicha(s, dc, cliente);
    }
    const bool capa = hayCapaEncima(s);
    if (capa)
        for (std::size_t i = 0; i < antes; ++i) campoDe(s, s->camposEn[i].second)->r = RECT();
    pintarMenu(s, dc, cliente);
    pintarComandos(s, dc, cliente);
    if (hayCapaEncima(s)) {
        s->zonasTodas = s->ficha ? s->fichaTodas : s->zonas;
        s->delContenido = s->ficha ? s->fichaDentro : 0;
        if (capa && s->menu.empty() && !s->comandos) {
            s->camposEn.erase(s->camposEn.begin(), s->camposEn.begin() + (std::ptrdiff_t)antes);
            meterCampos();
        }
    }
    pintarFoco(s, dc);
    pintarPista(s, dc, cliente);
    colocarCampos(s);
    accesible::acabar(s->ventana);
    if (!s->aviso.empty() && !s->avisoDicho) {
        s->avisoDicho = true;
        accesible::decir(s->ventana, s->aviso + (s->avisoDeshacer ? L". Ctrl+Z para deshacer." : L""));
    }
}

// ------------------------------------------------------------------ mensajes
void tecla(Estado* s, WPARAM wp) {
    const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    if (comandosTecla(s, wp)) return;
    if (!s->menu.empty() && wp == VK_ESCAPE) return cerrarMenu(s);
    if (wp == VK_TAB || (!s->menu.empty() && (wp == VK_DOWN || wp == VK_UP))) {
        const bool atras = wp == VK_UP || (wp == VK_TAB && (GetKeyState(VK_SHIFT) & 0x8000));
        moverFocoZonas(s, atras ? -1 : 1, [s](int d) { s->ficha ? fichaRueda(s, d) : desplazar(s, d); });
        return;
    }
    if (wp == VK_RETURN || (wp == VK_SPACE && s->foco)) {
        Zona z;
        if (zonaEnfocada(s, z)) {
            s->raton = {(z.r.left + z.r.right) / 2, z.r.bottom};
            ejecutar(s, z.accion, z.dato);
            return;
        }
    }
    if (s->ficha) return (void)fichaTecla(s, wp, false);
    if (s->prog->tecla(wp)) return repintar(s);
    if (ctrl && wp == 'V') {
        s->prog->pegar();
        return;
    }
    switch (wp) {
        case VK_ESCAPE: quitarFoco(s); break;
        case VK_DOWN: desplazar(s, E(s, 60)); break;
        case VK_UP: desplazar(s, -E(s, 60)); break;
        case VK_NEXT: desplazar(s, s->altoVisible - E(s, 60)); break;
        case VK_PRIOR: desplazar(s, -(s->altoVisible - E(s, 60))); break;
        case VK_HOME: desplazar(s, -s->altoContenido); break;
        case VK_END: desplazar(s, s->altoContenido); break;
        default: break;
    }
}

LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    Estado* s = g_s;
    LRESULT r0 = 0;
    if (!s || !s->prog) return DefWindowProcW(w, msg, wp, lp);
    if (accesible::mensaje(w, msg, wp, lp, r0)) return r0;
    if (msg > WM_APP && msg != accesible::WM_PULSAR && msg != accesible::WM_ENFOCAR && s->prog->mensaje(msg, wp, lp)) return 0;
    const POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    switch (msg) {
        case accesible::WM_PULSAR: {
            RECT r;  // los menus se abren junto a lo pulsado
            GetClientRect(w, &r);
            s->raton = {r.right / 2, r.bottom / 3};
            for (const Zona& z : s->zonas)
                if (z.accion == (int)wp && z.dato == (int)lp) s->raton = {(z.r.left + z.r.right) / 2, z.r.bottom};
            ejecutar(s, (int)wp, (int)lp);
            return 0;
        }
        case accesible::WM_ENFOCAR:
            SetFocus(w);
            enfocar(s, (int)wp, (int)lp);
            return 0;
        case WM_NCCREATE:
            s->ventana = w;
            crearFuentes(s);
            break;
        case WM_CREATE:
            s->prog->crear();
            DragAcceptFiles(w, TRUE);
            SetTimer(w, T_SEGUNDO, 1000, NULL);
            return 0;
        case WM_NCCALCSIZE:  // sin la barra de titulo de Windows: la dibuja el programa
            if (wp) {
                NCCALCSIZE_PARAMS* n = (NCCALCSIZE_PARAMS*)lp;
                const LONG arriba = n->rgrc[0].top;
                DefWindowProcW(w, msg, wp, lp);
                n->rgrc[0].top = arriba;
                if (IsZoomed(w)) n->rgrc[0].top += GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                return 0;
            }
            break;
        case WM_NCHITTEST: {
            const LRESULT r = DefWindowProcW(w, msg, wp, lp);
            if (r != HTCLIENT) return r;
            POINT q = pt;
            ScreenToClient(w, &q);
            if (!IsZoomed(w) && q.y < E(s, 5)) return HTTOP;
            const Zona* z = zonaEn(s, q);
            if (q.y < altoBarra(s) && s->menu.empty() && (!z || (s->ficha && z->accion == A_BLOQUEO))) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mm = (MINMAXINFO*)lp;
            mm->ptMinTrackSize.x = std::min((int)(880 * std::max(1.0, s->factor)), GetSystemMetrics(SM_CXMAXTRACK));
            mm->ptMinTrackSize.y = std::min((int)(560 * std::max(1.0, s->factor)), GetSystemMetrics(SM_CYMAXTRACK));
            return 0;
        }
        case WM_SIZE: repintar(s); return 0;
        case WM_TIMER:
            if (wp == T_ENTRADA) {
                if (GetTickCount64() - s->entrada > 440) KillTimer(w, T_ENTRADA);
                repintar(s);
            } else if (wp == T_SEGUNDO) {
                if (!s->aviso.empty() && GetTickCount64() > s->avisoHasta) {
                    s->aviso.clear();
                    repintar(s);
                }
                s->prog->segundo();
            } else {
                s->prog->mensaje(msg, wp, lp);
            }
            return 0;
        case WM_MOUSEMOVE: {
            const bool seMueve = pt.x != s->raton.x || pt.y != s->raton.y;
            s->raton = pt;
            if (s->barraArrastre) {
                const int maximo = std::max(1, s->altoContenido - s->altoVisible), carril = s->altoVisible - E(s, 12), largo = s->barraPulgar.bottom - s->barraPulgar.top;
                s->scroll = std::max(0, std::min(maximo, (int)((long long)(pt.y - s->barraAgarre - s->cuerpo.top - E(s, 6)) * maximo / std::max(1, carril - largo))));
                repintar(s);
                return 0;
            }
            if (!s->comandos && !s->ficha && s->menu.empty() && s->prog->raton(msg, pt)) return 0;
            const Zona* z = zonaEn(s, pt);
            const int accion = z ? z->accion : (int)A_NADA, dato = z ? z->dato : -1, enBarra = PtInRect(&s->barraCarril, pt) ? 1 : 0;
            int pista = -1;
            if (s->menu.empty() && !s->comandos)
                for (std::size_t i = 0; i < s->pistas.size(); ++i)
                    if (PtInRect(&s->pistas[i].r, pt)) pista = (int)i;
            if (seMueve && !s->menu.empty()) quitarFoco(s);
            if (accion != s->hoverAccion || dato != s->hoverDato || pista != s->pista || enBarra != s->barraEncima || (pista >= 0 && seMueve)) {
                s->hoverAccion = accion;
                s->hoverDato = dato;
                s->pista = pista;
                s->barraEncima = enBarra;
                repintar(s);
            }
            TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, w, 0};
            TrackMouseEvent(&t);
            return 0;
        }
        case WM_MOUSELEAVE:
        case WM_NCMOUSEMOVE:
            if (s->hoverAccion != A_NADA || s->pista >= 0 || s->barraEncima) {
                s->hoverAccion = A_NADA;
                s->hoverDato = s->pista = -1;
                s->barraEncima = 0;
                repintar(s);
            }
            if (msg == WM_NCMOUSEMOVE) break;
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT && (HWND)wp == w) {
                POINT q;
                GetCursorPos(&q);
                ScreenToClient(w, &q);
                if (s->menu.empty() && !s->comandos && !s->ficha && s->prog->raton(msg, q)) return TRUE;  // el programa pone el suyo
                const int a = s->hoverAccion;
                const bool mano = a != A_NADA && a != A_CERRAR && a != A_MINIMIZAR && a != A_MAXIMIZAR && a != A_CERRAR_MENU && a != A_BLOQUEO && a != A_CERRAR_COMANDOS;
                SetCursor(LoadCursorW(NULL, mano ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN:
            s->raton = pt;
            SetFocus(w);
            quitarFoco(s);
            if (s->menu.empty() && !s->comandos && !s->ficha) {
                if (!hayCapaEncima(s) && (PtInRect(&s->barraPulgar, pt) || PtInRect(&s->barraCarril, pt))) {
                    s->barraArrastre = 1;
                    s->barraAgarre = PtInRect(&s->barraPulgar, pt) ? pt.y - s->barraPulgar.top : (s->barraPulgar.bottom - s->barraPulgar.top) / 2;
                    SetCapture(w);
                    SendMessageW(w, WM_MOUSEMOVE, 0, lp);
                    return 0;
                }
                s->prog->raton(msg, pt);
            }
            return 0;
        case WM_LBUTTONUP:
            s->raton = pt;
            if (s->barraArrastre) {
                s->barraArrastre = 0;
                ReleaseCapture();
                repintar(s);
                return 0;
            }
            if (s->menu.empty() && !s->comandos && !s->ficha && s->prog->raton(msg, pt)) return 0;
            if (const Zona* z = zonaEn(s, pt)) ejecutar(s, z->accion, z->dato);
            return 0;
        case WM_RBUTTONUP:
            s->raton = pt;
            if (s->ficha) return 0;
            if (s->menu.empty() && !s->comandos) s->prog->raton(msg, pt);
            else if (!s->menu.empty()) cerrarMenu(s);
            return 0;
        case WM_CAPTURECHANGED:
            s->barraArrastre = 0;
            s->prog->raton(msg, pt);
            return 0;
        case WM_MOUSEWHEEL: {
            if (s->comandos) return 0;
            if (!s->menu.empty()) cerrarMenu(s);
            POINT q = pt;
            ScreenToClient(w, &q);
            if (s->ficha) return fichaRueda(s, -GET_WHEEL_DELTA_WPARAM(wp) * E(s, 60) / WHEEL_DELTA), 0;
            if (hayCapaEncima(s)) {
                s->raton = q;
                s->prog->raton(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? WM_MOUSEWHEEL : WM_MOUSEHWHEEL, q);
                return 0;
            }
            if (s->prog->rueda(q, GET_WHEEL_DELTA_WPARAM(wp))) return 0;
            desplazar(s, -GET_WHEEL_DELTA_WPARAM(wp) * E(s, 90) / WHEEL_DELTA);
            return 0;
        }
        case WM_KEYDOWN: tecla(s, wp); return 0;
        case WM_CHAR:
            if (!s->ficha) comandosCaracter(s, (wchar_t)wp);
            return 0;
        case WM_SYSKEYDOWN:
            if (!s->ficha && (wp == VK_LEFT || wp == VK_RIGHT) && s->prog->tecla(wp == VK_LEFT ? VK_BROWSER_BACK : VK_BROWSER_FORWARD)) {
                repintar(s);
                return 0;
            }
            break;
        case WM_DROPFILES: {
            std::vector<std::wstring> rutas;
            const HDROP d = (HDROP)wp;
            const UINT n = DragQueryFileW(d, 0xFFFFFFFF, NULL, 0);
            for (UINT i = 0; i < n; ++i) {
                std::wstring ruta((std::size_t)DragQueryFileW(d, i, NULL, 0) + 1, L'\0');
                DragQueryFileW(d, i, &ruta[0], (UINT)ruta.size());
                ruta.pop_back();
                rutas.push_back(ruta);
            }
            DragFinish(d);
            SetForegroundWindow(w);
            if (!s->ficha) s->prog->soltar(rutas);
            return 0;
        }
        case WM_COPYDATA: {
            const COPYDATASTRUCT* c = (const COPYDATASTRUCT*)lp;
            if (c && c->dwData == RECADO && c->lpData && c->cbData && c->cbData <= 4000 && c->cbData % sizeof(wchar_t) == 0) {
                const std::wstring t((const wchar_t*)c->lpData, c->cbData / sizeof(wchar_t));
                if (s->prog->bloqueado()) return CERRADO_CON_CLAVE;
                if (s->ficha) return AHORA_NO;
                return s->prog->recado(t) ? HECHO : FALSE;
            }
            if (!c || c->dwData != ARCHIVOS || !c->lpData || c->cbData > 4000000 || c->cbData % sizeof(wchar_t)) return FALSE;
            std::vector<std::wstring> rutas(1);
            const wchar_t* t = (const wchar_t*)c->lpData;
            for (std::size_t i = 0; i < c->cbData / sizeof(wchar_t); ++i)
                if (t[i]) rutas.back() += t[i];
                else rutas.push_back(L"");
            rutas.erase(std::remove(rutas.begin(), rutas.end(), std::wstring()), rutas.end());
            if (!rutas.empty() && !s->ficha) s->prog->soltar(rutas);
            return TRUE;
        }
        case WM_COMMAND:
            if (lp) {
                if (HIWORD(wp) == EN_CHANGE) {
                    if (Campo* c = campoDe(s, LOWORD(wp))) {
                        if (c->id < 9000) s->prog->campoCambia(c->id);
                        if (GetFocus() == c->h && !s->ficha) {
                            UpdateWindow(w);
                            seguirCursor(s, c);
                        }
                    }
                    repintar(s);
                }
                return 0;
            }
            if (HIWORD(wp) == 1 && !s->ficha) {  // atajos de teclado
                const int id = LOWORD(wp);
                HWND con = GetFocus();
                if (s->comandos) {
                    comandosAccion(s, A_CERRAR_COMANDOS, 0);
                    if (id == A_COMANDOS) return 0;
                }
                if (id == A_DESHACER && con != w && SendMessageW(con, EM_CANUNDO, 0, 0)) {
                    SendMessageW(con, EM_UNDO, 0, 0);
                    return 0;
                }
                if (id >= 900 && id < 910) {  // Ctrl+1..9: por su puesto en el menu
                    const std::vector<ItemLado> v = s->prog->lado();
                    if ((std::size_t)(id - 900) < v.size()) ejecutar(s, A_SECCION, v[(std::size_t)(id - 900)].seccion);
                } else {
                    ejecutar(s, id, 0);
                }
                if (!s->menu.empty() && !s->foco) enfocar(s, s->menu[0].accion, s->menu[0].dato);
            }
            return 0;
        case WM_CTLCOLOREDIT:
            for (Campo& c : s->campos)
                if (c.h == (HWND)lp && c.brocha) {
                    SetTextColor((HDC)wp, tintaDe(c, false));
                    SetBkColor((HDC)wp, c.fondo);
                    return (LRESULT)c.brocha;
                }
            break;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(w, &ps);
            RECT r;
            GetClientRect(w, &r);
            if (!s->marco || s->marcoAncho != r.right || s->marcoAlto != r.bottom) {
                if (s->marco) DeleteObject(s->marco);
                s->marco = lienzo(dc, r.right, r.bottom);
                s->marcoAncho = r.right;
                s->marcoAlto = r.bottom;
            }
            HDC mem = CreateCompatibleDC(dc);
            HGDIOBJ viejo = SelectObject(mem, s->marco);
            pintar(s, mem);
            BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, viejo);
            DeleteDC(mem);
            EndPaint(w, &ps);
            return 0;
        }
        case WM_SETTINGCHANGE:
            if (wp == SPI_SETHIGHCONTRAST || wp == SPI_SETCLIENTAREAANIMATION || (lp && lstrcmpiW((LPCWSTR)lp, L"ImmersiveColorSet") == 0)) {
                s->prog->apariencia();
                aparienciaCambiada(s);
            }
            break;
        case WM_CLOSE: {
            if (s->ficha) {  // primero se cierra lo que hay encima, sin guardarlo
                fichaCancelar(s);
                PostMessageW(w, WM_CLOSE, 0, 0);
                return 0;
            }
            if (!s->prog->cerrar()) return 0;
            WINDOWPLACEMENT p;
            p.length = sizeof(p);
            if (GetWindowPlacement(w, &p)) s->prog->colocacion(p);
            DestroyWindow(w);
            return 0;
        }
        case WM_DESTROY:
            movil::apagar();
            if (s->fondo) DeleteObject(s->fondo);
            if (s->marco) DeleteObject(s->marco);
            for (Campo& c : s->campos)
                if (c.brocha) DeleteObject(c.brocha);
            s->fondo = s->marco = NULL;
            s->campos.clear();
            borrarFuentes(s);
            s->ventana = NULL;
            PostQuitMessage(0);
            return 0;
        default: break;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
}  // namespace

// ------------------------------------------------------- fuera de la ventana
void avisarFuera(Estado* s, const std::wstring& titulo, const std::wstring& t) {
    quitarAvisoFuera(s);
    NOTIFYICONDATAW n;
    ZeroMemory(&n, sizeof(n));
    n.cbSize = sizeof(n);
    n.hWnd = s->ventana;
    n.uID = 1;
    n.uFlags = NIF_ICON | NIF_TIP | NIF_INFO | NIF_MESSAGE;
    n.uCallbackMessage = WM_AVISO_FUERA;
    n.hIcon = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    wcsncpy(n.szTip, s->prog->nombre(), 127);
    wcsncpy(n.szInfoTitle, titulo.c_str(), 63);
    wcsncpy(n.szInfo, t.c_str(), 255);
    n.dwInfoFlags = NIIF_USER;
    s->hayAvisoFuera = Shell_NotifyIconW(NIM_ADD, &n) != 0;
}

void quitarAvisoFuera(Estado* s) {
    if (!s->hayAvisoFuera) return;
    NOTIFYICONDATAW n;
    ZeroMemory(&n, sizeof(n));
    n.cbSize = sizeof(n);
    n.hWnd = s->ventana;
    n.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &n);
    s->hayAvisoFuera = false;
}

bool avisoFuera(Estado* s, LPARAM lp) {
    const bool pulsado = LOWORD(lp) == NIN_BALLOONUSERCLICK;
    if (pulsado) {
        if (IsIconic(s->ventana)) ShowWindow(s->ventana, SW_RESTORE);
        SetForegroundWindow(s->ventana);
    }
    if (pulsado || LOWORD(lp) == NIN_BALLOONTIMEOUT || LOWORD(lp) == NIN_BALLOONHIDE) quitarAvisoFuera(s);
    return pulsado;
}

bool abrirConWindows(const wchar_t* programa, bool si) {
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) != ERROR_SUCCESS) return false;
    LONG r;
    if (si) {
        wchar_t b[1024];
        const DWORD n = GetModuleFileNameW(NULL, b, 1024);
        const std::wstring t = L"\"" + std::wstring(b, n) + L"\" --al-encender";
        r = RegSetValueExW(k, programa, 0, REG_SZ, (const BYTE*)t.c_str(), (DWORD)((t.size() + 1) * sizeof(wchar_t)));
    } else {
        r = RegDeleteValueW(k, programa);
        if (r == ERROR_FILE_NOT_FOUND) r = ERROR_SUCCESS;
    }
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool capturar(Estado* s, const std::wstring& png) {
    RECT r;
    GetClientRect(s->ventana, &r);
    HDC dc = GetDC(s->ventana), mem = CreateCompatibleDC(dc);
    HBITMAP b = lienzo(dc, r.right, r.bottom);
    HGDIOBJ viejo = SelectObject(mem, b);
    s->entrada = 0;  // lo que crece, ya crecido
    pintar(s, mem);
    SelectObject(mem, viejo);
    DeleteDC(mem);
    ReleaseDC(s->ventana, dc);
    const CLSID tipo = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    bool bien;
    {
        Gdiplus::Bitmap imagen(b, NULL);
        bien = imagen.Save(png.c_str(), &tipo, NULL) == Gdiplus::Ok;
    }
    DeleteObject(b);
    return bien;
}

void cambiarEjemplo(Estado* s, int id, const std::wstring& ejemplo) {
    if (Campo* c = campoDe(s, id)) c->ejemplo = ejemplo;
}

void pasarArchivos(HWND w, const std::vector<std::wstring>& rutas) {
    std::wstring t;
    for (const std::wstring& r : rutas) t.append(r).push_back(L'\0');
    COPYDATASTRUCT c = {ARCHIVOS, (DWORD)(t.size() * sizeof(wchar_t)), &t[0]};
    DWORD_PTR r = 0;
    if (!t.empty()) SendMessageTimeoutW(w, WM_COPYDATA, 0, (LPARAM)&c, SMTO_ABORTIFHUNG, 5000, &r);
}

int pasarRecado(HWND w, const std::wstring& t) {
    COPYDATASTRUCT c = {RECADO, (DWORD)(t.size() * sizeof(wchar_t)), (void*)t.data()};
    DWORD_PTR r = 0;
    if (t.empty()) return 3;
    if (!SendMessageTimeoutW(w, WM_COPYDATA, 0, (LPARAM)&c, SMTO_ABORTIFHUNG, 5000, &r)) return 4;
    return r == HECHO ? 0 : r == CERRADO_CON_CLAVE ? 2 : r == AHORA_NO ? 4 : 3;
}

HWND abrirVentana(Estado* s, Programa* p, const wchar_t* clase, int idIcono, const WINDOWPLACEMENT* donde, int mostrar) {
    g_s = s;
    s->prog = p;
    s->entrada = GetTickCount64() - 1000;
    HINSTANCE inst = GetModuleHandleW(NULL);
    WNDCLASSEXW c;
    ZeroMemory(&c, sizeof(c));
    c.cbSize = sizeof(c);
    c.lpfnWndProc = proc;
    c.hInstance = inst;
    c.hCursor = LoadCursorW(NULL, IDC_ARROW);
    c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(idIcono));
    c.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(idIcono), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    c.lpszClassName = clase;
    RegisterClassExW(&c);
    HDC dc = GetDC(NULL);
    const double k = GetDeviceCaps(dc, LOGPIXELSX) / 96.0;
    ReleaseDC(NULL, dc);
    RECT t;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &t, 0);
    const int w = std::min((int)(1240 * k), (int)(t.right - t.left)), h = std::min((int)(800 * k), (int)(t.bottom - t.top));
    HWND v = CreateWindowExW(0, clase, p->nombre(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, t.left + (t.right - t.left - w) / 2, t.top + (t.bottom - t.top - h) / 2, w, h, NULL, NULL,
                             inst, NULL);
    if (!v) return NULL;
    gui::barraDeTituloOscura(v);
    if (donde && MonitorFromRect(&donde->rcNormalPosition, MONITOR_DEFAULTTONULL)) {
        WINDOWPLACEMENT q = *donde;
        q.length = sizeof(q);
        q.showCmd = donde->showCmd == SW_SHOWMAXIMIZED ? SW_SHOWMAXIMIZED : mostrar;
        SetWindowPlacement(v, &q);
    } else {
        ShowWindow(v, mostrar);
    }
    // Vuelve a calcular el marco: sin esto, la barra de Windows se ve hasta el primer cambio de tamano
    SetWindowPos(v, NULL, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return v;
}

int bucle(Estado* s, HACCEL atajos) {
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (GetActiveWindow() == s->ventana && TranslateAcceleratorW(s->ventana, atajos, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    return (int)m.wParam;
}

// ------------------------------------------------------------------ palabras
std::wstring mayuscula(std::wstring t) {
    if (!t.empty()) CharUpperBuffW(&t[0], 1);
    return t;
}

const wchar_t* nombreDia(int d) {
    static const wchar_t* DIAS[] = {L"lunes", L"martes", L"miércoles", L"jueves", L"viernes", L"sábado", L"domingo"};
    return DIAS[std::max(0, std::min(6, d))];
}

std::wstring diaLargo(const Fecha& f) { return std::wstring(nombreDia(f.diaSemana())) + L", " + std::to_wstring(f.dia) + L" de " + gui::aW(Fecha::nombreMes(f.mes)); }
std::wstring diaCorto(const Fecha& f) { return std::wstring(nombreDia(f.diaSemana())).substr(0, 3) + L" " + std::to_wstring(f.dia) + L" " + gui::aW(Fecha::nombreMesCorto(f.mes)); }

Fecha desdeNumero(long n) {
    Fecha f = Fecha::hoy();
    f.hora = -1;
    f.minuto = 0;
    long falta = n - f.numeroDeDia();
    while (falta) {
        f.dia += (int)std::max(-27L, std::min(27L, falta));
        falta -= std::max(-27L, std::min(27L, falta));
        if (f.dia < 1) {
            if (--f.mes < 1) { f.mes = 12; --f.anio; }
            f.dia += Fecha::diasEnMes(f.anio, f.mes);
        } else if (f.dia > Fecha::diasEnMes(f.anio, f.mes)) {
            f.dia -= Fecha::diasEnMes(f.anio, f.mes);
            if (++f.mes > 12) { f.mes = 1; ++f.anio; }
        }
    }
    return f;
}

Fecha sumarDias(const Fecha& f, long n) { return desdeNumero(f.numeroDeDia() + n); }

// --------------------------------------------------------------------- temas
namespace {
const EstiloDeSerie ESTILOS[] = {
    {L"LIS", L"Violeta tranquilo", true, 4, "#9d7bff", L"", 100, 0, false, 4},
    {L"Universalis", L"El azul de siempre", true, 0, "#5b9dff", L"", 100, 2, true, 0},
    {L"Pizarra", L"Gris azulado", true, 9, "#6366f1", L"Segoe UI", 100, 1, false, 1},
    {L"Medianoche", L"Azul profundo", true, 1, "#06b6d4", L"Bahnschrift", 100, 1, true, 3},
    {L"Cobalto", L"Azul y amarillo", true, 15, "#facc15", L"", 50, 0, false, 3},
    {L"Nórdico", L"Frío y sereno", true, 12, "#88c0d0", L"", 50, 0, false, 3},
    {L"Aurora", L"Violeta y brillos", true, 4, "#8250f0", L"", 160, 3, true, 3},
    {L"Neón", L"Noche eléctrica", true, 17, "#e879f9", L"Bahnschrift", 160, 3, true, 3},
    {L"Bosque", L"Verde tranquilo", true, 3, "#22c55e", L"Calibri", 100, 2, true, 3},
    {L"Terminal", L"Letra de consola", true, 14, "#4ade80", L"Consolas", 0, 0, false, 0},
    {L"Café", L"Tostado y cálido", true, 11, "#e0a458", L"Trebuchet MS", 100, 1, false, 3},
    {L"Atardecer", L"Cálido y vivo", true, 5, "#f97316", L"", 160, 3, true, 2},
    {L"OLED", L"Negro puro, plano", true, 7, "#f59e0b", L"", 50, 0, false, 4},
    {L"Minimal", L"Blanco y sobrio", false, 7, "#64748b", L"Segoe UI", 50, 0, false, 4},
    {L"Océano", L"Claro y fresco", false, 2, "#0279b8", L"", 100, 2, true, 2},
    {L"Menta", L"Limpio y suave", false, 16, "#0b7f75", L"", 160, 1, true, 3},
    {L"Lavanda", L"Claro y violeta", false, 13, "#7c3aed", L"", 160, 1, true, 3},
    {L"Sakura", L"Rosa delicado", false, 10, "#db2777", L"Trebuchet MS", 160, 2, true, 3},
    {L"Papel", L"Sepia para leer", false, 8, "#b45309", L"Cambria", 50, 0, false, 4},
    {L"Prensa", L"Papel y tinta roja", false, 18, "#b3261e", L"", 50, 0, false, 4},
    {L"Rotativa", L"Tinta roja, de noche", true, 18, "#f4604c", L"", 50, 0, false, 4},
    {L"Víspera", L"Ámbar al caer la tarde", true, 19, "#f2a65a", L"", 100, 0, false, 4},
    {L"Sobremesa", L"Papel tibio, de día", false, 20, "#a8480f", L"", 100, 0, false, 4},
    {L"Petróleo", L"Un taller de noche", true, 21, "#5fe3c4", L"", 50, 0, false, 4},
    {L"Plano", L"Papel de plano y tinta verde", false, 21, "#0a6b66", L"", 50, 0, false, 4},
    {L"Observatorio", L"Índigo de noche despejada", true, 22, "#a9acff", L"", 100, 0, false, 4},
    {L"Mediodía", L"Papel azulado, de día", false, 22, "#4a4cd9", L"", 100, 0, false, 4},
    {L"Caja", L"Tapete verde, de noche", true, 23, "#7fdc9a", L"", 50, 0, false, 4},
    {L"Libro de cuentas", L"Papel de libro mayor", false, 23, "#1d7a45", L"", 50, 0, false, 4},
};
}  // namespace

int numEstilos() { return (int)(sizeof(ESTILOS) / sizeof(ESTILOS[0])); }
const EstiloDeSerie& estiloDeSerie(int i) { return ESTILOS[std::max(0, std::min(numEstilos() - 1, i))]; }

COLORREF colorDe(const std::string& hex) {
    if (hex.size() != 7 || hex[0] != '#') return 0;
    const unsigned long v = std::strtoul(hex.c_str() + 1, NULL, 16);
    return RGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
}

void ponerEstiloDeSerie(int i, int tamTexto, bool animaciones) {
    const EstiloDeSerie& q = estiloDeSerie(i);
    gui::Estilo e;
    e.paleta = q.paleta;
    e.fuente = q.fuente;
    e.texto = tamTexto;
    e.esquinas = q.esquinas;
    e.fondo = q.fondo;
    e.cristal = q.cristal;
    e.barra = q.barra;
    e.animaciones = animaciones;
    gui::ponerEstilo(e);
    gui::ponerTema(q.oscuro, colorDe(q.acento), 100);
}

}  // namespace lis
