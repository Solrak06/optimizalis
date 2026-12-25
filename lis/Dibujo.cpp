// Dibujo.cpp - Piezas de dibujo, componentes, teclado y buscador. Vienen del kit de Universalis.
#include "Lis.hpp"
#include "Movil.hpp"

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <cwctype>

namespace lis {

int E(Estado* s, int px) { return (int)std::lround(px * s->factor); }

Gdiplus::Color gc(COLORREF c, int alfa) {
    return Gdiplus::Color((BYTE)alfa, GetRValue(c), GetGValue(c), GetBValue(c));
}

COLORREF mezcla(COLORREF a, COLORREF b, double t) { return gui::mezclar(a, b, t); }

bool cargarLetra(int recurso) {
    const HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(recurso), RT_RCDATA);
    const HGLOBAL m = r ? LoadResource(NULL, r) : NULL;
    void* p = m ? LockResource(m) : NULL;
    DWORD n = 0;
    return p && AddFontMemResourceEx(p, SizeofResource(NULL, r), NULL, &n) && n;
}

HBITMAP lienzo(HDC dc, int ancho, int alto) {
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = std::max(1, ancho);
    bi.bmiHeader.biHeight = -std::max(1, alto);
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* px = NULL;
    const HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &px, NULL, 0);
    return b ? b : CreateCompatibleBitmap(dc, std::max(1, ancho), std::max(1, alto));
}

void caminoRedondeado(Gdiplus::GraphicsPath& p, const RECT& r, int radio) {
    radio = gui::radioEstilo(radio);
    float x = (float)r.left, y = (float)r.top, w = (float)(r.right - r.left), h = (float)(r.bottom - r.top);
    float d = (float)std::min<int>(radio * 2, (int)std::min(w, h) - 1);  // el trazo acaba un pixel antes del borde
    if (d <= 1) {
        p.AddRectangle(Gdiplus::RectF(x, y, w, h));
        return;
    }
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d - 1, y, d, d, 270, 90);
    p.AddArc(x + w - d - 1, y + h - d - 1, d, d, 0, 90);
    p.AddArc(x, y + h - d - 1, d, d, 90, 90);
    p.CloseFigure();
}

void redondeado(HDC dc, const RECT& r, int radio, COLORREF fondo, COLORREF borde, int grosor) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath p;
    caminoRedondeado(p, r, radio);
    Gdiplus::SolidBrush b(gc(fondo));
    g.FillPath(&b, &p);
    if (borde != CLR_INVALID) {
        Gdiplus::Pen lapiz(gc(borde), (float)grosor);
        g.DrawPath(&lapiz, &p);
    }
}

// Tarjeta "de cristal": un poco translucida sobre el fondo, con un leve brillo arriba,
// borde fino y (en el tema claro) una sombra suave.
void cristal(HDC dc, const RECT& r, int radio, COLORREF base, COLORREF borde, int grosor) {
    const gui::Tema& tm = gui::tema();
    if (base == CLR_INVALID) base = tm.panel;
    if (borde == CLR_INVALID) borde = tm.borde;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    if (!gui::estilo().cristal) {  // tarjetas planas: sin brillo, sombra ni transparencia
        redondeado(dc, r, radio, base, borde, grosor);
        return;
    }
    if (!tm.oscuro) {
        for (int i = 3; i >= 1; --i) {
            RECT sr = r;
            OffsetRect(&sr, 0, i * 2);
            InflateRect(&sr, i, i);
            Gdiplus::GraphicsPath ps;
            caminoRedondeado(ps, sr, radio + i);
            Gdiplus::SolidBrush sombra(Gdiplus::Color(9, 20, 30, 60));
            g.FillPath(&sombra, &ps);
        }
    }
    Gdiplus::GraphicsPath p;
    caminoRedondeado(p, r, radio);
    int alfa = tm.oscuro ? 226 : 250;
    Gdiplus::LinearGradientBrush relleno(Gdiplus::PointF(0, (float)r.top - 1), Gdiplus::PointF(0, (float)r.bottom + 1),
                                         gc(mezcla(base, RGB(255, 255, 255), tm.oscuro ? 0.05 : 0.0), alfa),
                                         gc(base, alfa));
    g.FillPath(&relleno, &p);
    Gdiplus::Pen lapiz(gc(borde), (float)grosor);
    g.DrawPath(&lapiz, &p);
}

// Rectangulo redondeado con degradado vertical (botones principales).
void degradado(HDC dc, const RECT& r, int radio, COLORREF arriba, COLORREF abajo) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath p;
    caminoRedondeado(p, r, radio);
    Gdiplus::LinearGradientBrush b(Gdiplus::PointF(0, (float)r.top - 1), Gdiplus::PointF(0, (float)r.bottom + 1),
                                   gc(arriba), gc(abajo));
    g.FillPath(&b, &p);
}

// Rectangulo (sin redondear) relleno con un color semitransparente.
void velo(HDC dc, const RECT& r, COLORREF c, int alfa) {
    Gdiplus::Graphics g(dc);
    Gdiplus::SolidBrush b(gc(c, alfa));
    g.FillRectangle(&b, (int)r.left, (int)r.top, (int)(r.right - r.left), (int)(r.bottom - r.top));
}

// Mancha de luz difusa (degradado radial hacia transparente).
void halo(Gdiplus::Graphics& g, float cx, float cy, float radio, COLORREF c, int alfa) {
    Gdiplus::GraphicsPath p;
    p.AddEllipse(cx - radio, cy - radio, 2 * radio, 2 * radio);
    Gdiplus::PathGradientBrush b(&p);
    b.SetCenterColor(gc(c, alfa));
    Gdiplus::Color borde = gc(c, 0);
    int n = 1;
    b.SetSurroundColors(&borde, &n);
    g.FillPath(&b, &p);
}

// Solo el borde de un rectangulo redondeado.
void contorno(HDC dc, const RECT& r, int radio, COLORREF color, float grosor) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath p;
    caminoRedondeado(p, r, radio);
    Gdiplus::Pen lapiz(gc(color), grosor);
    g.DrawPath(&lapiz, &p);
}

void circulo(HDC dc, int cx, int cy, int radio, COLORREF fondo, COLORREF borde, float grosor) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush b(gc(fondo));
    g.FillEllipse(&b, cx - radio, cy - radio, radio * 2, radio * 2);
    if (borde != CLR_INVALID) {
        Gdiplus::Pen lapiz(gc(borde), grosor);
        g.DrawEllipse(&lapiz, (float)(cx - radio), (float)(cy - radio), (float)radio * 2, (float)radio * 2);
    }
}

void arco(HDC dc, int cx, int cy, int radio, float grosor, float inicio, float barrido, COLORREF color) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Pen lapiz(gc(color), grosor);
    lapiz.SetStartCap(Gdiplus::LineCapRound);
    lapiz.SetEndCap(Gdiplus::LineCapRound);
    g.DrawArc(&lapiz, (float)(cx - radio), (float)(cy - radio), (float)radio * 2, (float)radio * 2, inicio, barrido);
}

void linea(HDC dc, float x1, float y1, float x2, float y2, COLORREF color, float grosor) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Pen lapiz(gc(color), grosor);
    lapiz.SetStartCap(Gdiplus::LineCapRound);
    lapiz.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&lapiz, x1, y1, x2, y2);
}

void texto(HDC dc, HFONT f, COLORREF c, const std::wstring& t, RECT r, UINT flags) {
    SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    accesible::texto(r, t);
    TEXTMETRICW m;
    if ((flags & (DT_SINGLELINE | DT_VCENTER)) == (DT_SINGLELINE | DT_VCENTER) && GetTextMetricsW(dc, &m)) {
        // Hay letras mucho mas altas que su tamano: centrada en el mismo sitio, pero sin cortarle los pies
        const int falta = (int)m.tmHeight - (int)(r.bottom - r.top);
        if (falta > 0) InflateRect(&r, 0, falta / 2 + 1);
    }
    DrawTextW(dc, t.c_str(), (int)t.size(), &r, flags | DT_NOPREFIX);
}

int altoTexto(HDC dc, HFONT f, const std::wstring& t, int ancho) {
    if (t.empty()) return 0;
    SelectObject(dc, f);
    RECT r = {0, 0, ancho, 0};
    DrawTextW(dc, t.c_str(), (int)t.size(), &r, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
    return r.bottom;
}

int anchoTexto(HDC dc, HFONT f, const std::wstring& t) {
    SelectObject(dc, f);
    SIZE sz = {0, 0};
    GetTextExtentPoint32W(dc, t.c_str(), (int)t.size(), &sz);
    return sz.cx;
}

RECT rect(int x, int y, int w, int h) {
    RECT r = {x, y, x + w, y + h};
    return r;
}

std::wstring unaLinea(std::wstring t) {
    for (wchar_t& c : t) {
        if (c == L'\n' || c == L'\r') c = L' ';
    }
    return t;
}

void zona(Estado* s, RECT r, int accion, int dato) {
    if (accion == A_CERRAR) accesible::describir(accesible::BOTON, L"Cerrar");
    else if (accion == A_MINIMIZAR) accesible::describir(accesible::BOTON, L"Minimizar");
    else if (accion == A_MAXIMIZAR) accesible::describir(accesible::BOTON, IsZoomed(s->ventana) ? L"Restaurar" : L"Maximizar");
    else if (accion == A_BLOQUEO) accesible::describir(accesible::NADA);
    accesible::zona(r, accion, dato, s->zonas.empty());
    s->zonas.push_back({r, accion, dato});
}

// ------------------------------------------------------------------ teclado
namespace {
const int MARCA_ZONAS = -777;

bool enfocable(Estado* s, const Zona& z) {
    if (z.accion == A_NADA || z.accion == A_BLOQUEO || IsRectEmpty(&z.r) || !s->prog->enTab(z.accion, z.dato)) return false;
    RECT c;
    GetClientRect(s->ventana, &c);  // el fondo de una capa no es un boton
    return (long long)(z.r.right - z.r.left) * (z.r.bottom - z.r.top) * 10 < (long long)c.right * c.bottom * 4;
}
}  // namespace

void empezarZonas(Estado* s) {
    s->zonas.clear();
    s->zonas.push_back({RECT(), A_NADA, MARCA_ZONAS});
}

bool hayCapaEncima(Estado* s) { return s->zonas.empty() || s->zonas[0].dato != MARCA_ZONAS; }

void moverFocoZonas(Estado* s, int paso, const std::function<void(int)>& desplazar) {
    std::vector<std::size_t> v;
    for (std::size_t i = 0; i < s->zonasTodas.size(); ++i) {
        const Zona& z = s->zonasTodas[i];
        if (!enfocable(s, z)) continue;
        bool repetida = false;
        for (std::size_t k : v) repetida = repetida || (s->zonasTodas[k].accion == z.accion && s->zonasTodas[k].dato == z.dato);
        if (!repetida) v.push_back(i);
        for (std::size_t k = repetida ? 0 : v.size() - 1; k > 0; --k) {  // en una misma fila, de izquierda a derecha
            const RECT &a = s->zonasTodas[v[k]].r, &b = s->zonasTodas[v[k - 1]].r;
            if (!accesible::mismaFila(a, b) || a.left >= b.left) break;
            std::swap(v[k], v[k - 1]);
        }
    }
    if (v.empty()) return;
    int i = -1;
    for (std::size_t k = 0; k < v.size(); ++k)
        if (s->zonasTodas[v[k]].accion == s->focoAccion && s->zonasTodas[v[k]].dato == s->focoDato) i = (int)k;
    const int n = (int)v.size();
    i = i < 0 ? (paso > 0 ? 0 : n - 1) : ((i + paso) % n + n) % n;
    const std::size_t indice = v[(std::size_t)i];
    const Zona z = s->zonasTodas[indice];
    s->foco = true;
    s->focoAccion = z.accion;
    s->focoDato = z.dato;
    if (indice < s->delContenido) {
        const RECT& c = s->ficha ? s->fichaCuerpo : s->cuerpo;
        const int margen = E(s, 24);
        if (z.r.top < c.top + margen) desplazar((int)(z.r.top - c.top) - margen);
        else if (z.r.bottom > c.bottom - margen) desplazar((int)(z.r.bottom - c.bottom) + margen);
    }
    InvalidateRect(s->ventana, NULL, FALSE);
    if (z.accion == A_CAMPO) {
        UpdateWindow(s->ventana);  // que el campo ya este en su sitio
        SetFocus(GetDlgItem(s->ventana, z.dato));
        return;
    }
    SetFocus(s->ventana);
    accesible::foco(s->ventana, z.accion, z.dato);
}

bool zonaEnfocada(Estado* s, Zona& z) {
    if (!s->foco) return false;
    for (const Zona& q : s->zonasTodas)
        if (q.accion == s->focoAccion && q.dato == s->focoDato && q.accion != A_NADA) {
            z = q;
            return true;
        }
    return false;
}

void quitarFoco(Estado* s) {
    if (!s->foco) return;
    s->foco = false;
    accesible::foco(s->ventana, 0, 0);
    InvalidateRect(s->ventana, NULL, FALSE);
}

void pintarFoco(Estado* s, HDC dc) {
    if (!s->foco || s->focoAccion == A_CAMPO) return;
    const gui::Tema& tm = gui::tema();
    for (const Zona& z : s->zonas)
        if (z.accion != A_NADA && z.accion == s->focoAccion && z.dato == s->focoDato) {
            RECT r = z.r;
            InflateRect(&r, E(s, 1), E(s, 1));
            contorno(dc, r, E(s, 8), mezcla(tm.acento, tm.texto, 0.45), (float)std::max(2, E(s, 2)));
            return;
        }
}

bool encima(Estado* s, int accion, int dato) { return s->hoverAccion == accion && s->hoverDato == dato; }

// ------------------------------------------------------------------ componentes
void boton(Estado* s, HDC dc, RECT r, const std::wstring& t, int accion, int dato, EstiloBoton estilo, bool activo) {
    const gui::Tema& tm = gui::tema();
    bool h = activo && encima(s, accion, dato);
    COLORREF fondo, borde, tinta;
    switch (estilo) {
        case PRIMARIO:
            fondo = h ? mezcla(tm.acento, RGB(255, 255, 255), 0.12) : tm.acento;
            borde = fondo;
            tinta = gui::tintaSobre(fondo);
            break;
        case PELIGRO:
            fondo = h ? mezcla(tm.panel, tm.mal, 0.22) : mezcla(tm.panel, tm.mal, 0.10);
            borde = mezcla(tm.panel, tm.mal, 0.45);
            tinta = tm.mal;
            break;
        case FANTASMA:
            fondo = h ? tm.panelAlt : tm.panel;
            borde = h ? tm.borde : tm.panel;
            tinta = h ? tm.texto : tm.textoSuave;
            break;
        default:
            fondo = h ? mezcla(tm.panelAlt, tm.acento, 0.15) : tm.panelAlt;
            borde = h ? mezcla(tm.borde, tm.acento, 0.5) : tm.borde;
            tinta = tm.texto;
    }
    if (!activo) {
        fondo = mezcla(fondo, tm.fondo, 0.55);
        borde = mezcla(borde, tm.fondo, 0.55);
        tinta = mezcla(tinta, tm.fondo, 0.5);
    }
    if (estilo == PRIMARIO && activo && gui::estilo().cristal) {
        // Sombra suave del color del boton (algo mas marcada al pasar por encima)
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        for (int k = 3; k >= 1; --k) {
            RECT sr = r;
            InflateRect(&sr, E(s, k), E(s, k) / 2);
            OffsetRect(&sr, 0, E(s, 2 + k));
            Gdiplus::GraphicsPath p;
            caminoRedondeado(p, sr, E(s, 10 + k));
            Gdiplus::SolidBrush b(gc(fondo, (h ? 34 : 20) / k));
            g.FillPath(&b, &p);
        }
        degradado(dc, r, E(s, 10), mezcla(fondo, RGB(255, 255, 255), 0.16), mezcla(fondo, RGB(0, 0, 0), 0.10));
    }
    else if (estilo == SECUNDARIO)
        cristal(dc, r, E(s, 10), fondo, borde);
    else if (estilo != FANTASMA || (activo && h))
        redondeado(dc, r, E(s, 10), fondo, borde);
    texto(dc, s->f.negrita, tinta, t, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (activo) zona(s, r, accion, dato);
}

// Pastilla seleccionable. Devuelve su ancho.
int chip(Estado* s, HDC dc, int x, int y, const std::wstring& t, bool elegido, int accion, int dato) {
    const gui::Tema& tm = gui::tema();
    int w = anchoTexto(dc, s->f.negrita, t) + E(s, 28);  // elegido va en negrita: que quepa igual
    RECT r = rect(x, y, w, E(s, 34));
    bool h = encima(s, accion, dato);
    const bool plano = !gui::estilo().cristal;  // en los temas planos lo elegido va en tinta; el acento se queda para lo que se pulsa
    const bool noche = plano && tm.oscuro;      // de noche, un gris: en blanco seria lo mas brillante de la pantalla
    COLORREF fondo = elegido ? (noche ? mezcla(tm.panel, tm.texto, h ? 0.28 : 0.2) : plano ? mezcla(tm.texto, tm.fondo, h ? 0.18 : 0.04) : mezcla(tm.panel, tm.acento, tm.oscuro ? 0.32 : 0.16)) : (h ? tm.panelAlt : tm.panel);
    COLORREF borde = elegido ? (noche ? mezcla(tm.panel, tm.texto, 0.5) : plano ? fondo : tm.acento) : (h ? mezcla(tm.borde, plano ? tm.texto : tm.acento, 0.4) : tm.borde);
    redondeado(dc, r, E(s, 17), fondo, borde, elegido && !plano ? 2 : 1);
    texto(dc, elegido ? s->f.negrita : s->f.texto, elegido ? (plano && !noche ? tm.fondo : tm.texto) : mezcla(tm.textoSuave, tm.texto, plano ? 0.45 : 0), t, r,
          DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    accesible::describir(accesible::OPCION, L"", elegido);
    zona(s, r, accion, dato);
    return w;
}

// Etiqueta de color, sin accion. Devuelve su ancho.
int etiqueta(Estado* s, HDC dc, int x, int y, const std::wstring& t, COLORREF c) {
    const gui::Tema& tm = gui::tema();
    int tw = anchoTexto(dc, s->f.peque, t) + E(s, 20);
    RECT r = rect(x, y, tw, E(s, 26));
    redondeado(dc, r, E(s, 13), mezcla(tm.fondo, c, 0.16), mezcla(tm.fondo, c, 0.4));
    texto(dc, s->f.peque, mezcla(c, tm.texto, 0.25), t, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    return tw;
}

void interruptor(Estado* s, HDC dc, int x, int y, bool activo, const std::wstring& t, int accion, int dato, const std::wstring& nombre) {
    const gui::Tema& tm = gui::tema();
    int w = E(s, 40), h = E(s, 22);
    RECT pista = rect(x, y + E(s, 6), w, h);
    redondeado(dc, pista, h / 2, activo ? tm.acento : tm.panelAlt, activo ? tm.acento : mezcla(tm.borde, tm.textoSuave, 0.6));
    int cx = activo ? pista.right - h / 2 : pista.left + h / 2;
    circulo(dc, cx, pista.top + h / 2, h / 2 - E(s, activo ? 3 : 4), activo ? gui::tintaSobre(tm.acento) : tm.textoSuave);
    int tw = anchoTexto(dc, s->f.texto, t);
    texto(dc, s->f.texto, encima(s, accion, dato) ? tm.texto : tm.textoSuave, t,
          rect(x + w + E(s, 10), y, tw + E(s, 4), E(s, 34)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    accesible::describir(accesible::CASILLA, nombre.empty() ? t : nombre, activo);
    zona(s, rect(x, y, w + E(s, 14) + tw, E(s, 34)), accion, dato);
}

void casilla(Estado* s, HDC dc, RECT r, bool marcada, COLORREF c) {
    const gui::Tema& tm = gui::tema();
    if (c == CLR_INVALID) c = tm.acento;
    redondeado(dc, r, E(s, 5), marcada ? c : tm.panel, marcada ? c : mezcla(tm.borde, tm.textoSuave, 0.55), 2);
    if (marcada) {
        float x = (float)r.left, y = (float)r.top, w = (float)(r.right - r.left);
        linea(dc, x + w * 0.24f, y + w * 0.52f, x + w * 0.43f, y + w * 0.70f, gui::tintaSobre(c), (float)E(s, 2));
        linea(dc, x + w * 0.43f, y + w * 0.70f, x + w * 0.76f, y + w * 0.32f, gui::tintaSobre(c), (float)E(s, 2));
    }
}

void barra(HDC dc, RECT r, double fraccion, COLORREF color) {
    const gui::Tema& tm = gui::tema();
    int h = r.bottom - r.top;
    redondeado(dc, r, h / 2, tm.panelAlt);
    fraccion = std::max(0.0, std::min(1.0, fraccion));
    if (fraccion > 0) {
        RECT lleno = r;
        lleno.right = r.left + std::max(h, (int)((r.right - r.left) * fraccion));
        redondeado(dc, lleno, h / 2, color);
    }
}

void iconoVentana(Estado* s, HDC dc, RECT r, int accion, COLORREF c) {
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, k = E(s, 5);
    float g = std::max(1.0f, (float)s->factor);
    switch (accion) {
        case A_MINIMIZAR: linea(dc, (float)cx - k, (float)cy, (float)cx + k, (float)cy, c, g); break;
        case A_MAXIMIZAR:
            if (IsZoomed(s->ventana)) {
                contorno(dc, rect(cx - k, cy - k + E(s, 2), 2 * k - E(s, 2), 2 * k - E(s, 2)), E(s, 1), c, g);
                linea(dc, (float)cx - k + E(s, 2), (float)cy - k, (float)cx + k, (float)cy - k, c, g);
                linea(dc, (float)cx + k, (float)cy - k, (float)cx + k, (float)cy + k - E(s, 2), c, g);
            } else {
                Gdiplus::Graphics gr(dc);
                gr.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                Gdiplus::Pen lapiz(gc(c), g);
                gr.DrawRectangle(&lapiz, (float)(cx - k), (float)(cy - k), (float)(2 * k), (float)(2 * k));
            }
            break;
        case A_CERRAR:
            linea(dc, (float)cx - k, (float)cy - k, (float)cx + k, (float)cy + k, c, g);
            linea(dc, (float)cx + k, (float)cy - k, (float)cx - k, (float)cy + k, c, g);
            break;
    }
}

// Fondo: degradado vertical y halos suaves del color de acento y violeta. Se calcula una
// vez por tamano de ventana y se copia en cada pintado.
void prepararFondo(Estado* s, HDC dc, int w, int h) {
    if (s->fondo && s->fondoAncho == w && s->fondoAlto == h) return;
    const gui::Tema& tm = gui::tema();
    if (s->fondo) DeleteObject(s->fondo);
    s->fondo = lienzo(dc, w, h);
    s->fondoAncho = w;
    s->fondoAlto = h;
    HDC m = CreateCompatibleDC(dc);
    HGDIOBJ viejo = SelectObject(m, s->fondo);
    {
        Gdiplus::Graphics g(m);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const bool liso = !gui::estilo().cristal && !gui::estilo().fondo;
        COLORREF arriba = liso ? tm.fondo : tm.oscuro ? mezcla(tm.fondo, RGB(255, 255, 255), 0.015) : tm.fondo;
        COLORREF abajo = liso ? tm.fondo : tm.oscuro ? mezcla(tm.fondo, RGB(0, 0, 0), 0.45) : mezcla(tm.fondo, tm.acento, 0.035);
        Gdiplus::LinearGradientBrush base(Gdiplus::PointF(0, -1), Gdiplus::PointF(0, (float)h + 1), gc(arriba), gc(abajo));
        g.FillRectangle(&base, 0, 0, w, h);
        float fw = (float)w, fh = (float)h;
        // Intensidad de los halos segun los Ajustes (0 = fondo liso)
        const double fuerza[] = {0.0, 0.45, 1.0, 1.7};
        double k = fuerza[std::max(0, std::min(3, gui::estilo().fondo))];
        if (k > 0) {
            halo(g, fw * 0.80f, -fh * 0.10f, fw * 0.50f, tm.acento, std::min(255, (int)((tm.oscuro ? 58 : 46) * k)));
            halo(g, fw * 0.12f, fh * 1.08f, fw * 0.42f, RGB(139, 92, 246), std::min(255, (int)((tm.oscuro ? 40 : 26) * k)));
            halo(g, fw * 0.50f, fh * 0.55f, fw * 0.30f, RGB(45, 212, 191), std::min(255, (int)((tm.oscuro ? 10 : 8) * k)));
        }
    }
    SelectObject(m, viejo);
    DeleteDC(m);
}

// Copia un trozo del fondo (para repintar debajo del lateral y del pie).
void trozoDeFondo(Estado* s, HDC dc, const RECT& r) {
    HDC m = CreateCompatibleDC(dc);
    HGDIOBJ viejo = SelectObject(m, s->fondo);
    BitBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, m, r.left, r.top, SRCCOPY);
    SelectObject(m, viejo);
    DeleteDC(m);
}

// ------------------------------------------------------------------ buscador
namespace {
const int FILAS_VISIBLES = 8;

wchar_t sinTilde(wchar_t c) {
    c = (wchar_t)(UINT_PTR)CharLowerW((LPWSTR)(UINT_PTR)c);  // towlower no conoce las mayusculas con tilde
    switch (c) {
        case L'á': case L'à': case L'ä': return L'a';
        case L'é': case L'è': case L'ë': return L'e';
        case L'í': case L'ì': case L'ï': return L'i';
        case L'ó': case L'ò': case L'ö': return L'o';
        case L'ú': case L'ù': case L'ü': return L'u';
        default: return c;
    }
}

std::wstring normal(const std::wstring& t) {
    std::wstring r = t;
    for (wchar_t& c : r) c = sinTilde(c);
    return r;
}

std::vector<std::wstring> palabras(const std::wstring& t) {
    std::vector<std::wstring> v;
    std::wstring actual;
    for (wchar_t c : normal(t)) {
        if (iswspace(c) || c == L'«' || c == L'»' || c == L'·') {
            if (!actual.empty()) v.push_back(actual);
            actual.clear();
        } else {
            actual += c;
        }
    }
    if (!actual.empty()) v.push_back(actual);
    return v;
}

// Puntuacion de un comando para lo escrito (-1 = no coincide). Todas las palabras tienen que
// aparecer; puntua mas si estan al principio del titulo o de una palabra del titulo.
int puntuar(const Comando& c, const std::wstring& consulta) {
    std::vector<std::wstring> ps = palabras(consulta);
    if (ps.empty()) return c.soloBuscando ? -1 : 0;
    std::wstring titulo = normal(c.titulo), todo = titulo + L" " + normal(c.detalle) + L" " + normal(c.grupo);
    int puntos = 0;
    for (const std::wstring& p : ps) {
        std::size_t en = todo.find(p);
        if (en == std::wstring::npos) return -1;
        std::size_t enTitulo = titulo.find(p);
        if (enTitulo == 0) puntos += 60;
        else if (enTitulo != std::wstring::npos && !iswalnum(titulo[enTitulo - 1])) puntos += 40;
        else if (enTitulo != std::wstring::npos) puntos += 20;
        else puntos += 5;
    }
    if (titulo.find(normal(consulta)) == 0) puntos += 50;
    return puntos;
}

std::vector<Comando> filtrados(Estado* s) {
    if (!s->comandosLista.empty() && s->comandosListaDe == s->comandosTexto) return s->comandosLista;
    std::vector<Comando> v = s->prog->comandos();
    if (s->prog->hayMovil()) {
        Comando c;
        c.titulo = L"Usar en el móvil", c.detalle = L"Un código QR para abrirlo en el teléfono", c.grupo = L"Programa", c.icono = "smartphone", c.color = gui::tema().acento;
        c.hacer = [](Estado* e) { movil::abrir(e); };
        c.soloBuscando = true;
        v.push_back(c);
    }
    std::vector<Comando> r;
    for (Comando& c : v) {
        c.puntos = puntuar(c, s->comandosTexto);
        if (c.puntos >= 0) r.push_back(c);
    }
    if (!palabras(s->comandosTexto).empty())
        std::stable_sort(r.begin(), r.end(), [](const Comando& a, const Comando& b) { return a.puntos > b.puntos; });
    s->comandosLista = r;
    s->comandosListaDe = s->comandosTexto;
    return r;
}

void cerrarComandos(Estado* s) {
    s->comandos = false;
    s->comandosTexto.clear();
    s->comandosLista.clear();
    accesible::foco(s->ventana, s->foco ? s->focoAccion : 0, s->focoDato);
    InvalidateRect(s->ventana, NULL, FALSE);
}

void lanzar(Estado* s, int indice) {
    std::vector<Comando> v = filtrados(s);
    cerrarComandos(s);
    if (indice < 0 || indice >= (int)v.size()) return;
    v[(std::size_t)indice].hacer(s);
    InvalidateRect(s->ventana, NULL, FALSE);
}

void mover(Estado* s, int delta, int total) {
    if (total <= 0) return;
    s->comandosSel = std::max(0, std::min(total - 1, s->comandosSel + delta));
    if (s->comandosSel < s->comandosPrimero) s->comandosPrimero = s->comandosSel;
    if (s->comandosSel >= s->comandosPrimero + FILAS_VISIBLES) s->comandosPrimero = s->comandosSel - FILAS_VISIBLES + 1;
    accesible::foco(s->ventana, A_COMANDO, s->comandosSel);
    InvalidateRect(s->ventana, NULL, FALSE);
}

// Tecla dibujada como una pequena pastilla con borde («Ctrl», «K»).
int tecla(Estado* s, HDC dc, int x, int cy, const std::wstring& t, COLORREF fondo, COLORREF borde, COLORREF tinta) {
    int w = std::max(E(s, 22), anchoTexto(dc, s->f.mini, t) + E(s, 12));
    RECT r = rect(x, cy - E(s, 11), w, E(s, 22));
    redondeado(dc, r, E(s, 6), fondo, borde);
    texto(dc, s->f.mini, tinta, t, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    return w;
}

// «Ctrl+Shift+K» -> varias teclas seguidas. Devuelve el ancho total.
int combinacion(Estado* s, HDC dc, int x, int cy, const std::wstring& atajo, COLORREF fondo, COLORREF borde, COLORREF tinta,
                bool medir = false) {
    int x0 = x;
    accesible::Callado callado;
    std::wstring parte;
    auto soltar = [&]() {
        if (parte.empty()) return;
        if (medir) x += std::max(E(s, 22), anchoTexto(dc, s->f.mini, parte) + E(s, 12)) + E(s, 4);
        else x += tecla(s, dc, x, cy, parte, fondo, borde, tinta) + E(s, 4);
        parte.clear();
    };
    for (std::size_t i = 0; i < atajo.size(); ++i) {
        if (atajo[i] == L'+' && !parte.empty()) soltar();
        else parte += atajo[i];
    }
    soltar();
    return x - x0 - E(s, 4);
}

}  // namespace

std::wstring sinTildes(const std::wstring& t) { return normal(t); }

void abrirComandos(Estado* s) {
    s->comandos = true;
    s->menu.clear();
    s->comandosTexto.clear();
    s->comandosLista.clear();
    s->comandosSel = 0;
    s->comandosPrimero = 0;
    s->comandosAbierta = GetTickCount64();
    SetFocus(s->ventana);  // las letras llegan a la ventana, no al campo de texto que tuviera el foco
    accesible::foco(s->ventana, A_COMANDO, 0);
    InvalidateRect(s->ventana, NULL, FALSE);
}

int pintarCajaComandos(Estado* s, HDC dc, int izquierda, int derecha, int alto) {
    int disponible = derecha - izquierda;
    if (disponible < E(s, 150)) return 0;  // estrecha, el texto se corta con «…»
    int w = std::min(E(s, 320), disponible);
    const bool fuerte = gui::sistemaConContraste();
    const COLORREF fondo = gui::colorBarraSuperior(), tinta = gui::textoBarraSuperior();  // hacia la tinta: vale con barras oscuras y claras
    const COLORREF caja = mezcla(fondo, tinta, encima(s, A_COMANDOS) ? 0.13 : 0.07);
    const COLORREF suave = fuerte ? tinta : mezcla(tinta, fondo, 0.3);
    RECT r = rect(izquierda, (alto - E(s, 32)) / 2, w, E(s, 32));  // siempre en el mismo sitio
    redondeado(dc, r, E(s, 10), caja, mezcla(caja, tinta, fuerte ? 1.0 : 0.12));
    icono(s, dc, "search", r.left + E(s, 18), (r.top + r.bottom) / 2, E(s, 14), suave);
    int kw = combinacion(s, dc, 0, 0, s->comandosAtajo, 0, 0, 0, true);
    texto(dc, s->f.peque, suave, L"Buscar o ir a…", rect(r.left + E(s, 34), r.top, w - E(s, 44) - kw, r.bottom - r.top),
          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    combinacion(s, dc, r.right - E(s, 8) - kw, (r.top + r.bottom) / 2, s->comandosAtajo, mezcla(caja, tinta, 0.06),
                mezcla(caja, tinta, fuerte ? 1.0 : 0.16), suave);
    zona(s, r, A_COMANDOS);
    return w;
}

void pintarComandos(Estado* s, HDC dc, RECT cliente) {
    if (!s->comandos) return;
    const gui::Tema& tm = gui::tema();
    s->zonas.clear();  // lo de debajo no se puede pulsar
    velo(dc, cliente, RGB(0, 0, 0), tm.oscuro ? 120 : 70);
    zona(s, cliente, A_CERRAR_COMANDOS);
    std::vector<Comando> v = filtrados(s);
    int total = (int)v.size();
    if (s->comandosSel >= total) s->comandosSel = std::max(0, total - 1);
    s->comandosPrimero = std::max(0, std::min(s->comandosPrimero, std::max(0, total - FILAS_VISIBLES)));

    int w = std::min(E(s, 700), (int)cliente.right - E(s, 40));
    int fila = E(s, 54), cabeza = E(s, 64), pie = E(s, 40);
    int filas = std::max(1, std::min(FILAS_VISIBLES, total));
    int alto = cabeza + E(s, 8) + filas * fila + E(s, 8) + pie;
    int x = (cliente.right - w) / 2, y = std::max((int)E(s, 40), (int)(cliente.bottom * 0.13));
    RECT caja = rect(x, y, w, alto);

    redondeado(dc, caja, E(s, 18), tm.panel, mezcla(tm.borde, tm.acento, 0.35), 1);
    zona(s, caja, A_BLOQUEO);

    // Caja de texto
    int cy = y + cabeza / 2;
    icono(s, dc, "search", x + E(s, 30), cy, E(s, 20), tm.acento);
    RECT rt = rect(x + E(s, 56), y, w - E(s, 140), cabeza);
    if (s->comandosTexto.empty()) {
        texto(dc, s->f.subtitulo, mezcla(tm.textoSuave, tm.panel, 0.2), s->comandosEjemplo, rt,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        linea(dc, (float)rt.left, (float)(cy - E(s, 12)), (float)rt.left, (float)(cy + E(s, 12)), tm.acento, (float)E(s, 2));
    } else {
        int tw = anchoTexto(dc, s->f.subtitulo, s->comandosTexto);
        texto(dc, s->f.subtitulo, tm.texto, s->comandosTexto, rt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        int cx = std::min((int)rt.right, (int)rt.left + tw + E(s, 2));
        if ((GetTickCount64() - s->comandosAbierta) / 530 % 2 == 0)
            linea(dc, (float)cx, (float)(cy - E(s, 12)), (float)cx, (float)(cy + E(s, 12)), tm.acento, (float)E(s, 2));
    }
    combinacion(s, dc, x + w - E(s, 24) - combinacion(s, dc, 0, 0, L"Esc", 0, 0, 0, true), cy, L"Esc", tm.panelAlt, tm.borde,
                tm.textoSuave);
    linea(dc, (float)x, (float)(y + cabeza) + 0.5f, (float)(x + w), (float)(y + cabeza) + 0.5f, tm.borde, 1.0f);

    // Resultados
    int fy = y + cabeza + E(s, 8);
    if (total == 0) {
        texto(dc, s->f.texto, tm.textoSuave, L"No encuentro nada con «" + s->comandosTexto + L"»", rect(x, fy, w, fila),
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    std::wstring grupoAnterior;
    for (int i = s->comandosPrimero; i < total && i < s->comandosPrimero + FILAS_VISIBLES; ++i) {
        const Comando& c = v[(std::size_t)i];
        RECT r = rect(x + E(s, 8), fy, w - E(s, 16), fila - E(s, 4));
        bool el = i == s->comandosSel, h = encima(s, A_COMANDO, i);
        if (el) {
            redondeado(dc, r, E(s, 12), mezcla(tm.panel, tm.acento, tm.oscuro ? 0.20 : 0.12));
            redondeado(dc, rect(r.left, r.top + E(s, 14), E(s, 3), r.bottom - r.top - E(s, 28)), E(s, 2), tm.acento);
        } else if (h) {
            redondeado(dc, r, E(s, 12), tm.panelAlt);
        }
        int ix = r.left + E(s, 30), iy = (r.top + r.bottom) / 2;
        redondeado(dc, rect(ix - E(s, 17), iy - E(s, 17), E(s, 34), E(s, 34)), E(s, 10), mezcla(tm.panel, c.color, tm.oscuro ? 0.22 : 0.16));
        icono(s, dc, c.icono, ix, iy, E(s, 17), c.color);
        int tx = ix + E(s, 30);
        int derechaTexto = r.right - E(s, 14);
        // A la derecha: el atajo, o el grupo
        if (!c.atajo.empty()) {
            int kw = combinacion(s, dc, 0, 0, c.atajo, 0, 0, 0, true);
            combinacion(s, dc, derechaTexto - kw, iy, c.atajo, tm.panelAlt, tm.borde, tm.textoSuave);
            derechaTexto -= kw + E(s, 12);
        } else {
            int gw = anchoTexto(dc, s->f.mini, c.grupo);
            texto(dc, s->f.mini, mezcla(tm.textoSuave, tm.panel, 0.25), c.grupo, rect(derechaTexto - gw, r.top, gw, r.bottom - r.top),
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            derechaTexto -= gw + E(s, 12);
        }
        if (c.detalle.empty()) {
            texto(dc, el ? s->f.negrita : s->f.texto, tm.texto, c.titulo, rect(tx, r.top, derechaTexto - tx, r.bottom - r.top),
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            texto(dc, el ? s->f.negrita : s->f.texto, tm.texto, c.titulo, rect(tx, r.top + E(s, 6), derechaTexto - tx, E(s, 22)),
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            texto(dc, s->f.mini, tm.textoSuave, c.detalle, rect(tx, r.top + E(s, 27), derechaTexto - tx, E(s, 18)),
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        accesible::describir(accesible::MENU, c.titulo + (c.detalle.empty() ? L"" : L", " + c.detalle));
        zona(s, r, A_COMANDO, i);
        fy += fila;
    }
    // Barrita de desplazamiento si hay mas de las que caben
    if (total > FILAS_VISIBLES) {
        int pista = filas * fila, largo = std::max(E(s, 24), pista * FILAS_VISIBLES / total);
        int pos = (pista - largo) * s->comandosPrimero / std::max(1, total - FILAS_VISIBLES);
        redondeado(dc, rect(x + w - E(s, 6), y + cabeza + E(s, 8) + pos, E(s, 3), largo), E(s, 2), mezcla(tm.panel, tm.textoSuave, 0.5));
    }

    // Pie con las teclas
    int py = y + alto - pie;
    linea(dc, (float)x, (float)py + 0.5f, (float)(x + w), (float)py + 0.5f, tm.borde, 1.0f);
    int px = x + E(s, 20), pcy = py + pie / 2;
    auto ayuda = [&](const std::wstring& teclas, const std::wstring& que) {
        px += combinacion(s, dc, px, pcy, teclas, tm.panelAlt, tm.borde, tm.textoSuave) + E(s, 8);
        int qw = anchoTexto(dc, s->f.mini, que);
        texto(dc, s->f.mini, tm.textoSuave, que, rect(px, py, qw + E(s, 4), pie), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        px += qw + E(s, 22);
    };
    ayuda(L"↑+↓", L"moverse");
    ayuda(L"Intro", L"abrir");
    ayuda(L"Esc", L"cerrar");
    std::wstring cuenta = s->comandosTexto.empty() ? s->comandosMas
                                                   : std::to_wstring(total) + (total == 1 ? L" resultado" : L" resultados");
    texto(dc, s->f.mini, mezcla(tm.textoSuave, tm.panel, 0.2), cuenta, rect(px, py, x + w - E(s, 20) - px, pie),
          DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

bool comandosTecla(Estado* s, WPARAM t) {
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    if (s->comandos) {
        int total = (int)filtrados(s).size();
        if (t == VK_ESCAPE || (ctrl && t == 'F')) cerrarComandos(s);
        else if (t == VK_DOWN) mover(s, 1, total);
        else if (t == VK_UP) mover(s, -1, total);
        else if (t == VK_NEXT) mover(s, FILAS_VISIBLES - 1, total);
        else if (t == VK_PRIOR) mover(s, -(FILAS_VISIBLES - 1), total);
        else if (t == VK_HOME && ctrl) mover(s, -total, total);
        else if (t == VK_END && ctrl) mover(s, total, total);
        else if (t == VK_RETURN) lanzar(s, s->comandosSel);
        else if (t == VK_BACK && !s->comandosTexto.empty()) {
            if (ctrl) {  // Ctrl+Retroceso: borra la ultima palabra
                while (!s->comandosTexto.empty() && iswspace(s->comandosTexto.back())) s->comandosTexto.pop_back();
                while (!s->comandosTexto.empty() && !iswspace(s->comandosTexto.back())) s->comandosTexto.pop_back();
            } else {
                s->comandosTexto.pop_back();
            }
            s->comandosSel = s->comandosPrimero = 0;
            s->comandosAbierta = GetTickCount64();
            InvalidateRect(s->ventana, NULL, FALSE);
        }
        return true;  // las letras llegan por WM_CHAR; ninguna tecla pasa a la pantalla de debajo
    }
    return false;
}

bool comandosCaracter(Estado* s, wchar_t c) {
    if (!s->comandos) return false;
    if (c >= 32 && c != 127 && s->comandosTexto.size() < 60) {
        s->comandosTexto += c;
        s->comandosSel = s->comandosPrimero = 0;
        s->comandosAbierta = GetTickCount64();
        InvalidateRect(s->ventana, NULL, FALSE);
    }
    return true;
}

bool comandosAccion(Estado* s, int accion, int dato) {
    switch (accion) {
        case A_COMANDOS:
            if (!s->prog->entera()) abrirComandos(s);
            return true;
        case A_CERRAR_COMANDOS: cerrarComandos(s); return true;
        case A_COMANDO: lanzar(s, dato); return true;
        case A_BLOQUEO: return true;
        default: return false;
    }
}

}  // namespace lis
