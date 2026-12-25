// Ficha.cpp - Formularios y preguntas dentro de la ventana: el fondo se apaga y la ficha queda en medio.
// Se llaman como siempre (gui::formulario, gui::preguntar, gui::avisar) y no vuelven hasta que se contesta.
#include "Fecha.hpp"
#include "Lis.hpp"
#include "Accesible.hpp"
#include "Gui.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cwctype>

namespace lis {
void moverFocoZonas(Estado* s, int paso, const std::function<void(int)>& mover);
void quitarCampo(Estado* s, int id);
Estado* estadoDe(HWND h);

namespace {
enum { F_OK = 800, F_NO, F_LLAVE, F_OPCION, F_COLOR, F_OTRO, F_FECHA, F_DIA, F_MES, F_SIN, F_ACCION, F_LISTA, F_TERCERO };
const int CAMPOS = 9000;  // los ids de los campos de escribir de una ficha

const COLORREF COLORES[] = {RGB(99, 143, 255), RGB(77, 190, 225), RGB(45, 200, 170), RGB(80, 190, 110), RGB(156, 196, 90), RGB(238, 190, 70),
                            RGB(245, 150, 80), RGB(240, 105, 100), RGB(236, 110, 170), RGB(176, 120, 245), RGB(150, 130, 110), RGB(130, 145, 165)};
}  // namespace

struct FichaViva {
    std::wstring titulo, sub;
    std::vector<gui::Campo>* campos = NULL;  // vacio: es una pregunta
    std::vector<std::wstring> valor;         // lo que no se escribe: fechas, llaves, listas y colores
    std::wstring si, no, otro;               // otro: a la izquierda, para borrar lo que se edita
    bool peligro = false;
    int res = -1;                            // 1 = guardar o si, 0 = dejarlo, 2 = el otro boton
    int base = CAMPOS;
    int fecha = -1, mes = 0;                 // el calendario abierto: de que campo y en que mes (anio * 12 + mes - 1)
    int lista = -1;                          // la lista larga desplegada
    int scroll = 0, alto = 0, visible = 0;
    RECT cuerpo = RECT();
};

namespace {
typedef gui::Campo C;

std::wstring colorTexto(COLORREF c) {
    wchar_t b[16];
    _snwprintf(b, 15, L"#%02x%02x%02x", GetRValue(c), GetGValue(c), GetBValue(c));
    b[15] = 0;
    return b;
}

bool leerFecha(const std::wstring& t, Fecha& f) { return !t.empty() && Fecha::desdeTexto(gui::aUtf8(t), f); }

bool escrito(const C& c) { return c.tipo == C::Texto || c.tipo == C::Numero; }
bool media(const C& c) { return c.tipo == C::Numero || c.tipo == C::Fecha || c.corto; }

int altoChips(Estado* s, HDC dc, int w, const std::vector<std::wstring>& v) {
    int x = 0, y = 0;
    for (const std::wstring& t : v) {
        const int wq = anchoChip(s, dc, t);
        if (x + wq > w && x > 0) x = 0, y += E(s, 42);
        x += wq + E(s, 8);
    }
    return y + E(s, 34);
}

bool larga(const C& c) { return c.opciones.size() > (c.corto ? 5 : 26); }

int altoMes(Estado* s) { return E(s, 40) + E(s, 24) + 6 * E(s, 34) + E(s, 8); }

// Lo que ocupa un campo, sin el hueco de despues
int altoCampo(Estado* s, HDC dc, const FichaViva& f, std::size_t i, int w) {
    const C& c = (*f.campos)[i];
    const int hp = altoDeLetra(dc, s->f.peque), rotulo = hp + E(s, 5);
    const std::wstring& pie = c.mal.empty() ? c.ayuda : c.mal;
    const auto altoPie = [&](int ancho) { return pie.empty() ? 0 : std::min(3 * hp, altoTexto(dc, s->f.peque, pie, ancho)); };
    if (c.tipo == C::Casilla) {
        const int wt = w - E(s, 64);
        return std::max(E(s, 34), altoTexto(dc, s->f.texto, c.etiqueta, wt) + (pie.empty() ? 0 : altoPie(wt) + E(s, 2)));
    }
    if (c.tipo == C::Accion) return E(s, 40) + (pie.empty() ? 0 : altoPie(w) + E(s, 5));
    int h = rotulo + (pie.empty() ? 0 : altoPie(w) + E(s, 5));
    if (c.tipo == C::Color) h += E(s, 36) * (((int)(sizeof(COLORES) / sizeof(*COLORES)) + 2) * E(s, 40) > w ? 2 : 1);
    else if (c.tipo == C::Lista) h += larga(c) ? E(s, 42) : altoChips(s, dc, w, c.opciones);
    else if (c.largo) h += E(s, 92);
    else h += E(s, 42);
    return h;
}

COLORREF fondoCampo() { return mezcla(gui::tema().panel, gui::tema().texto, gui::tema().oscuro ? 0.055 : 0.035); }

void cajaCampo(Estado* s, HDC dc, const RECT& r, bool foco, bool mal) {
    const gui::Tema& tm = gui::tema();
    redondeado(dc, r, E(s, 8), fondoCampo(), mal ? tm.mal : foco ? tm.acento : mezcla(tm.panel, tm.texto, 0.17), foco || mal ? 2 : 1);
}

void pintarMes(Estado* s, HDC dc, const FichaViva& f, int x, int y, int w) {
    const gui::Tema& tm = gui::tema();
    const std::size_t i = (std::size_t)f.fecha;
    Fecha puesta;
    const long elegido = leerFecha(f.valor[i], puesta) ? puesta.numeroDeDia() : -1, hoy = Fecha::hoy().numeroDeDia();
    const int anio = f.mes / 12, mes = f.mes % 12 + 1;
    static const wchar_t* MESES[] = {L"Enero", L"Febrero", L"Marzo", L"Abril", L"Mayo", L"Junio", L"Julio", L"Agosto", L"Septiembre", L"Octubre", L"Noviembre", L"Diciembre"};
    texto(dc, s->f.negrita, tm.texto, std::wstring(MESES[mes - 1]) + L" de " + std::to_wstring(anio), rect(x + E(s, 6), y, w - E(s, 90), E(s, 36)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    botonSolo(s, dc, rect(x + w - E(s, 76), y + E(s, 1), E(s, 34), E(s, 34)), "chevron-left", L"Mes anterior", F_MES, -1);
    botonSolo(s, dc, rect(x + w - E(s, 38), y + E(s, 1), E(s, 34), E(s, 34)), "chevron-right", L"Mes siguiente", F_MES, 1);
    y += E(s, 40);
    const wchar_t* D[] = {L"L", L"M", L"X", L"J", L"V", L"S", L"D"};
    {
        accesible::Callado callado;
        for (int d = 0; d < 7; ++d) texto(dc, s->f.mini, tm.textoSuave, D[d], rect(x + w * d / 7, y, w / 7, E(s, 22)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    y += E(s, 24);
    Fecha uno;
    uno.anio = anio, uno.mes = mes, uno.dia = 1;
    const long primero = uno.numeroDeDia(), lunes = primero - uno.diaSemana();
    for (int k = 0; k < 42; ++k) {
        const long n = lunes + k;
        const Fecha q = desdeNumero(n);
        if (q.mes != mes && k >= 35 && desdeNumero(lunes + 35).mes != mes) break;
        const RECT r = rect(x + w * (k % 7) / 7, y + k / 7 * E(s, 34), w / 7, E(s, 32));
        const int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
        const bool el = n == elegido, h = encima(s, F_DIA, (int)n);
        if (el || h) circulo(dc, cx, cy, E(s, 15), el ? tm.acento : mezcla(tm.panel, tm.texto, 0.12));
        else if (n == hoy) circulo(dc, cx, cy, E(s, 15), tm.panel, tm.textoSuave, 1);
        texto(dc, el ? s->f.negrita : s->f.peque, el ? gui::tintaSobre(tm.acento) : q.mes == mes ? tm.texto : mezcla(tm.panel, tm.textoSuave, 0.55), std::to_wstring(q.dia), r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        accesible::describir(accesible::CELDA, diaLargo(q) + (n == hoy ? L", hoy" : L""), el);
        zona(s, r, F_DIA, (int)n);
    }
}

int pintarOpciones(Estado* s, HDC dc, const FichaViva& f, std::size_t i, int x, int y, int w) {
    const C& c = (*f.campos)[i];
    std::vector<Chip> v;
    for (std::size_t k = 0; k < c.opciones.size(); ++k) v.push_back({c.opciones[k], c.opciones[k] == f.valor[i], F_OPCION, (int)(i * 1000 + k)});
    return chips(s, dc, x, y, w, v);
}

void pintarCampo(Estado* s, HDC dc, FichaViva& f, std::size_t i, int x, int y, int w) {
    const gui::Tema& tm = gui::tema();
    const C& c = (*f.campos)[i];
    const int hp = altoDeLetra(dc, s->f.peque);
    const std::wstring& pie = c.mal.empty() ? c.ayuda : c.mal;
    const COLORREF tintaPie = c.mal.empty() ? tm.textoSuave : tm.mal;
    if (c.tipo == C::Casilla) {
        const int wt = w - E(s, 64), alto = altoCampo(s, dc, f, i, w), ht = altoTexto(dc, s->f.texto, c.etiqueta, wt), hh = pie.empty() ? 0 : std::min(3 * hp, altoTexto(dc, s->f.peque, pie, wt)) + E(s, 2);
        int ty = y + (alto - ht - hh) / 2;
        {
            accesible::Callado callado;
            ty += parrafo(s, dc, s->f.texto, tm.texto, c.etiqueta, x, ty, wt, 2) + E(s, 2);
        }
        parrafo(s, dc, s->f.peque, tintaPie, pie, x, ty, wt, 3);
        interruptor(s, dc, x + w - E(s, 46), y + alto / 2 - E(s, 17), f.valor[i] == L"1", L"", F_LLAVE, (int)i, c.etiqueta);
        zona(s, rect(x, y, wt, alto), F_LLAVE, (int)i);
        return;
    }
    if (c.tipo == C::Accion) {
        boton(s, dc, rect(x, y, std::min(w, anchoBoton(s, dc, c.etiqueta) + E(s, 8)), E(s, 40)), c.etiqueta, F_ACCION, (int)i);
        parrafo(s, dc, s->f.peque, tintaPie, pie, x, y + E(s, 45), w, 3);
        return;
    }
    texto(dc, s->f.peque, mezcla(tm.textoSuave, tm.texto, 0.45), c.etiqueta, rect(x, y, w, hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += hp + E(s, 5);
    int alto = E(s, 42);
    if (escrito(c)) {
        alto = c.largo ? E(s, 92) : alto;
        const int id = f.base + (int)i, hl = altoDeLetra(dc, s->f.texto);
        const RECT r = rect(x, y, w, alto);
        cajaCampo(s, dc, r, campoActivo(s, id), !c.mal.empty());
        ponerCampo(s, dc, id, c.largo ? rect(x + E(s, 12), y + E(s, 10), w - E(s, 24), alto - E(s, 20)) : rect(x + E(s, 12), y + (alto - hl) / 2, w - E(s, 24), hl), fondoCampo(), s->f.texto);
    } else if (c.tipo == C::Fecha) {
        const RECT r = rect(x, y, w, alto);
        const bool abierta = f.fecha == (int)i, foco = s->foco && s->focoAccion == F_FECHA && s->focoDato == (int)i;
        cajaCampo(s, dc, r, abierta || foco, !c.mal.empty());
        Fecha q;
        const bool hay = leerFecha(f.valor[i], q);
        const int quita = hay && c.opcional ? E(s, 34) : 0, wt = w - E(s, 48) - quita;
        std::wstring t = L"Sin fecha";
        if (hay) {
            t = mayuscula(diaLargo(q)) + L" de " + std::to_wstring(q.anio);
            if (anchoTexto(dc, s->f.texto, t) > wt) t = mayuscula(diaCorto(q)) + L" " + std::to_wstring(q.anio);
        }
        icono(s, dc, "calendar-days", x + E(s, 20), y + alto / 2, E(s, 17), tm.textoSuave, 2);
        texto(dc, s->f.texto, hay ? tm.texto : tm.textoSuave, t, rect(x + E(s, 38), y, wt, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        accesible::describir(accesible::BOTON, c.etiqueta + L": " + t);
        zona(s, rect(x, y, w - quita, alto), F_FECHA, (int)i);
        if (quita) botonSolo(s, dc, rect(x + w - E(s, 38), y + E(s, 4), E(s, 34), alto - E(s, 8)), "x", L"Quitar la fecha", F_SIN, (int)i);
    } else if (c.tipo == C::Color) {
        const COLORREF puesto = colorDe(gui::aUtf8(f.valor[i]));
        int xx = x;
        bool esta = false;
        const auto muestra = [&](COLORREF q, int k) {
            if (xx + E(s, 32) > x + w) xx = x, y += E(s, 36);
            const int cx = xx + E(s, 16), cy = y + E(s, 17);
            const bool el = q == puesto, h = encima(s, F_COLOR, (int)i * 100 + k);
            if (el || h) circulo(dc, cx, cy, E(s, 15), tm.panel, el ? tm.texto : tm.textoSuave, (float)E(s, 2));
            circulo(dc, cx, cy, E(s, el || h ? 10 : 12), q);
            accesible::describir(accesible::OPCION, gui::nombreDeColor(q), el);
            zona(s, rect(xx, y, E(s, 34), E(s, 34)), F_COLOR, (int)i * 100 + k);
            xx += E(s, 38);
            esta = esta || el;
        };
        for (std::size_t k = 0; k < sizeof(COLORES) / sizeof(*COLORES); ++k) muestra(COLORES[k], (int)k);
        if (!esta) muestra(puesto, 99);
        if (xx + E(s, 34) > x + w) xx = x, y += E(s, 36);
        botonSolo(s, dc, rect(xx, y, E(s, 34), E(s, 34)), "plus", L"Otro color", F_OTRO, (int)i);
        alto = E(s, 36);
    } else {
        if (larga(c)) {
            const RECT r = rect(x, y, w, alto);
            const bool abierta = f.lista == (int)i, foco = s->foco && s->focoAccion == F_LISTA && s->focoDato == (int)i;
            cajaCampo(s, dc, r, abierta || foco, !c.mal.empty());
            texto(dc, s->f.texto, tm.texto, f.valor[i], rect(x + E(s, 12), y, w - E(s, 50), alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            icono(s, dc, "chevron-down", x + w - E(s, 20), y + alto / 2, E(s, 17), tm.textoSuave, 2);
            accesible::describir(accesible::BOTON, c.etiqueta + L": " + f.valor[i]);
            zona(s, r, F_LISTA, (int)i);
        } else {
            alto = pintarOpciones(s, dc, f, i, x, y + (c.corto ? E(s, 4) : 0), w) - y;
        }
    }
    parrafo(s, dc, s->f.peque, tintaPie, pie, x, y + alto + E(s, 5), w, 3);
}

// Los campos, uno debajo de otro; los cortos, de dos en dos. Con pintar = false solo mide.
int pintarCampos(Estado* s, HDC dc, FichaViva& f, int x, int y, int w, bool pintar) {
    const std::vector<C>& v = *f.campos;
    const int hueco = E(s, 16), mitad = (w - hueco) / 2;
    for (std::size_t i = 0; i < v.size(); ++i) {
        int calendario = -1, lista = -1, h = 0;
        if (media(v[i])) {
            const bool par = i + 1 < v.size() && media(v[i + 1]);
            h = altoCampo(s, dc, f, i, mitad);
            if (par) h = std::max(h, altoCampo(s, dc, f, i + 1, mitad));
            if (f.fecha == (int)i || (par && f.fecha == (int)i + 1)) calendario = f.fecha;
            if (f.lista == (int)i || (par && f.lista == (int)i + 1)) lista = f.lista;
            if (pintar) pintarCampo(s, dc, f, i, x, y, mitad);
            if (pintar && par) pintarCampo(s, dc, f, i + 1, x + mitad + hueco, y, mitad);
            if (par) ++i;
        } else {
            h = altoCampo(s, dc, f, i, w);
            if (pintar) pintarCampo(s, dc, f, i, x, y, w);
            if (f.lista == (int)i) lista = f.lista;
        }
        y += h + E(s, 18);
        if (lista >= 0) {
            y -= E(s, 8);
            if (pintar) pintarOpciones(s, dc, f, (std::size_t)lista, x, y, w);
            y += altoChips(s, dc, w, v[(std::size_t)lista].opciones) + E(s, 18);
        }
        if (calendario >= 0) {
            const int wm = std::min(w, E(s, 330)), xm = calendario == (int)i && w > wm && media(v[i]) && i > 0 && media(v[i - 1]) && calendario != 0 ? x + w - wm : x;
            y -= E(s, 8);
            if (pintar) pintarMes(s, dc, f, xm, y, wm);
            y += altoMes(s) + E(s, 14);
        }
    }
    return y - E(s, 18);
}

bool aceptar(Estado* s, FichaViva& f) {
    if (!f.campos) {
        f.res = 1;
        return true;
    }
    std::vector<C>& v = *f.campos;
    int primero = -1;
    for (std::size_t i = 0; i < v.size(); ++i) {
        C& c = v[i];
        c.mal.clear();
        if (c.tipo == C::Accion) continue;
        std::wstring t = escrito(c) ? textoDe(s, f.base + (int)i) : f.valor[i];
        if (c.tipo == C::Numero) {
            std::wstring n;
            for (const wchar_t ch : t)
                if (!std::iswspace(ch)) n += ch == L',' ? L'.' : ch;
            if (!(n.empty() && c.opcional)) {
                wchar_t* fin = NULL;
                const double x = wcstod(n.c_str(), &fin);
                if (n.empty() || !fin || *fin || !(x >= c.minimo && x <= c.maximo)) {
                    wchar_t b[96];
                    _snwprintf(b, 95, L"Un número entre %g y %g", c.minimo, c.maximo);
                    b[95] = 0;
                    c.mal = b;
                    for (wchar_t& ch : c.mal)
                        if (ch == L'.') ch = L',';
                    if (primero < 0) primero = (int)i;
                    continue;
                }
            }
            t = n;
        }
        c.valor = t;
    }
    if (primero < 0) {
        f.res = 1;
        return true;
    }
    MessageBeep(MB_ICONWARNING);
    accesible::decir(s->ventana, v[(std::size_t)primero].etiqueta + L": " + v[(std::size_t)primero].mal);
    repintar(s);
    UpdateWindow(s->ventana);
    SetFocus(campo(s, f.base + primero));
    return false;
}

void rodar(Estado* s, FichaViva& f, int d) {
    f.scroll = std::max(0, std::min(std::max(0, f.alto - f.visible), f.scroll + d));
    repintar(s);
}

void ponerFecha(FichaViva& f, std::size_t i, long n) {
    const Fecha q = desdeNumero(n);
    f.valor[i] = gui::aW(q.aTexto());
    f.mes = q.anio * 12 + q.mes - 1;
}

// Las flechas mueven la fecha sin abrir nada: un dia, y arriba y abajo una semana
bool flechasFecha(Estado* s, FichaViva& f, WPARAM t) {
    const int d = t == VK_LEFT ? -1 : t == VK_RIGHT ? 1 : t == VK_UP ? -7 : t == VK_DOWN ? 7 : 0;
    if (!d || !s->foco) return false;
    if (s->focoAccion == F_DIA && f.fecha >= 0) {
        const long n = (long)s->focoDato + d;
        const Fecha q = desdeNumero(n);
        f.mes = q.anio * 12 + q.mes - 1;
        repintar(s);
        UpdateWindow(s->ventana);
        enfocar(s, F_DIA, (int)n);
        return true;
    }
    if (s->focoAccion != F_FECHA) return false;
    Fecha q;
    const std::size_t i = (std::size_t)s->focoDato;
    ponerFecha(f, i, leerFecha(f.valor[i], q) ? q.numeroDeDia() + d : Fecha::hoy().numeroDeDia());
    repintar(s);
    return true;
}

int abrir(Estado* s, FichaViva& f) {
    FichaViva* debajo = s->ficha;
    if (debajo) f.base = debajo->base + 100;
    const bool foco = s->foco;
    const int fa = s->focoAccion, fd = s->focoDato;
    const HWND con = GetFocus();
    if (GetCapture() == s->ventana) ReleaseCapture();
    if (f.campos)
        for (std::size_t i = 0; i < f.campos->size(); ++i) {
            const C& c = (*f.campos)[i];
            f.valor.push_back(c.valor);
            if (c.tipo == C::Lista && std::find(c.opciones.begin(), c.opciones.end(), c.valor) == c.opciones.end()) f.valor.back() = c.opciones.empty() ? L"" : c.opciones[0];
            Fecha q;
            if (c.tipo == C::Fecha && !leerFecha(c.valor, q)) f.valor.back() = c.opcional ? L"" : gui::aW(Fecha::hoy().aTexto());
            if (!escrito(c)) continue;
            crearCampo(s, f.base + (int)i, c.largo, c.pista, c.etiqueta + (c.ayuda.empty() ? L"" : L". " + c.ayuda), c.largo ? 4000 : 600);
            std::wstring t = c.valor;
            if (c.tipo == C::Numero) std::replace(t.begin(), t.end(), L'.', L',');
            if (c.secreto) SendMessageW(campo(s, f.base + (int)i), EM_SETPASSWORDCHAR, L'●', 0);
            ponerTexto(s, f.base + (int)i, t);
        }
    s->menu.clear();
    s->ficha = &f;
    s->comandos = false;
    s->hoverAccion = A_NADA;
    s->pista = -1;
    accesible::decir(s->ventana, f.titulo + (f.sub.empty() ? L"" : L". " + f.sub));
    repintar(s);
    UpdateWindow(s->ventana);
    int primero = -1;
    if (f.campos)
        for (std::size_t i = 0; i < f.campos->size() && primero < 0; ++i)
            if (escrito((*f.campos)[i])) primero = (int)i;
    if (primero >= 0) {
        // Lo que ya estaba se deja como estaba, con el cursor al final; en los errores, al que falla
        for (std::size_t i = 0; i < f.campos->size(); ++i)
            if (!(*f.campos)[i].mal.empty() && escrito((*f.campos)[i])) {
                primero = (int)i;
                break;
            }
        SetFocus(campo(s, f.base + primero));
        SendMessageW(campo(s, f.base + primero), EM_SETSEL, 0, -1);
    } else {
        SetFocus(s->ventana);
        // En lo que borra, el foco va a «Cancelar»: un Intro despistado no borra nada
        enfocar(s, f.peligro && !f.no.empty() ? F_NO : F_OK, 0);
    }
    MSG m;
    while (f.res < 0 && s->ventana) {
        const BOOL r = GetMessageW(&m, NULL, 0, 0);
        if (r <= 0) {
            if (r == 0) PostQuitMessage((int)m.wParam);
            break;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    s->ficha = debajo;
    if (!s->ventana) return 0;
    if (f.campos)
        for (std::size_t i = 0; i < f.campos->size(); ++i)
            if (escrito((*f.campos)[i])) quitarCampo(s, f.base + (int)i);
    s->menu.clear();
    s->hoverAccion = A_NADA;
    s->foco = foco;
    s->focoAccion = fa;
    s->focoDato = fd;
    SetFocus(con && IsWindow(con) && con != s->ventana && IsWindowVisible(con) ? con : s->ventana);
    repintar(s);
    return f.res < 0 ? 0 : f.res;
}
}  // namespace

bool enFicha(const Estado* s) { return s->ficha != NULL; }

void pintarFicha(Estado* s, HDC dc, RECT cliente) {
    FichaViva& f = *s->ficha;
    const gui::Tema& tm = gui::tema();
    std::vector<Zona> marco;
    for (const Zona& z : s->zonas)
        if (z.accion == A_MINIMIZAR || z.accion == A_MAXIMIZAR || z.accion == A_CERRAR) marco.push_back(z);
    s->zonas.clear();
    s->pistas.clear();
    accesible::describir(accesible::NADA);
    zona(s, cliente, A_BLOQUEO);
    for (const Zona& z : marco) zona(s, z.r, z.accion, z.dato);
    velo(dc, cliente, tm.oscuro ? RGB(4, 5, 10) : RGB(24, 26, 34), tm.oscuro ? 150 : 92);

    const int m = E(s, 28), pregunta = f.campos == NULL;
    const int ancho = std::min((int)cliente.right - E(s, 32), E(s, pregunta ? 460 : 580)), w = ancho - 2 * m;
    const int hs = f.sub.empty() ? 0 : altoTexto(dc, s->f.texto, f.sub, w), ht = std::min(altoTexto(dc, s->f.subtitulo, f.titulo, w), 4 * altoDeLetra(dc, s->f.subtitulo));
    const int arriba = E(s, 24) + ht + (hs ? E(s, 6) + hs : 0) + E(s, 20), pie = E(s, 38) + E(s, 44);
    int dentro = 0;
    if (f.campos) {
        accesible::Callado callado;
        dentro = pintarCampos(s, dc, f, 0, 0, w, false);
    }
    const int techo = E(s, 60), maximo = std::max(E(s, 120), (int)cliente.bottom - techo - E(s, 24) - arriba - pie);
    f.alto = dentro;
    f.visible = std::min(dentro, maximo);
    f.scroll = std::max(0, std::min(f.alto - f.visible, f.scroll));
    const int alto = arriba + f.visible + pie, x = (cliente.right - ancho) / 2;
    const int y = std::max(techo, (int)(cliente.bottom - alto) * 42 / 100);
    const RECT r = rect(x, y, ancho, alto);
    for (int k = 6; k >= 1; --k) {
        RECT q = r;
        InflateRect(&q, E(s, k * 3), E(s, k * 3));
        OffsetRect(&q, 0, E(s, 8));
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::GraphicsPath c;
        caminoRedondeado(c, q, E(s, 16 + k * 3));
        Gdiplus::SolidBrush b(gc(RGB(0, 0, 0), tm.oscuro ? 22 : 9));
        g.FillPath(&b, &c);
    }
    redondeado(dc, r, E(s, 16), tm.panel, mezcla(tm.panel, tm.texto, tm.oscuro ? 0.16 : 0.08));

    int ty = y + E(s, 24);
    ty += parrafo(s, dc, s->f.subtitulo, tm.texto, f.titulo, x + m, ty, w, 4) + E(s, 6);
    if (hs) parrafo(s, dc, s->f.texto, tm.textoSuave, f.sub, x + m, ty, w, 14);

    f.cuerpo = rect(x + E(s, 4), y + arriba - E(s, 4), ancho - E(s, 8), f.visible + E(s, 8));
    std::size_t campos = s->zonas.size();
    std::vector<Zona> todas = s->zonas;
    if (f.campos) {
        const int dc0 = SaveDC(dc);
        IntersectClipRect(dc, f.cuerpo.left, f.cuerpo.top, f.cuerpo.right, f.cuerpo.bottom);
        pintarCampos(s, dc, f, x + m, y + arriba - f.scroll, w, true);
        RestoreDC(dc, dc0);
        todas = s->zonas;
        for (std::size_t i = campos; i < s->zonas.size(); ++i) {  // lo que se sale por arriba o por abajo no se pulsa
            RECT q;
            if (IntersectRect(&q, &s->zonas[i].r, &f.cuerpo)) s->zonas[i].r = q;
            else s->zonas[i].accion = A_NADA;
        }
        campos = s->zonas.size();
        if (f.alto > f.visible) {
            const int largo = std::max(E(s, 32), (int)((long long)f.visible * f.visible / f.alto));
            redondeado(dc, rect(x + ancho - E(s, 11), y + arriba + (int)((long long)(f.visible - largo) * f.scroll / (f.alto - f.visible)), E(s, 5), largo), E(s, 2), mezcla(tm.panel, tm.textoSuave, 0.5));
            for (int k = 0; k < 2; ++k) {  // una raya donde se corta
                if (k ? f.scroll >= f.alto - f.visible : f.scroll == 0) continue;
                rellenar(dc, rect(x + 1, k ? f.cuerpo.bottom : f.cuerpo.top, ancho - 2, 1), mezcla(tm.panel, tm.texto, 0.12));
            }
        }
    }
    const int by = y + alto - E(s, 24) - E(s, 38), w1 = std::max(E(s, 104), anchoBoton(s, dc, f.si)), w2 = f.no.empty() ? 0 : anchoBoton(s, dc, f.no);
    if (w2) boton(s, dc, rect(x + ancho - m - w1 - E(s, 8) - w2, by, w2, E(s, 38)), f.no, F_NO, 0, FANTASMA);
    if (!f.otro.empty()) boton(s, dc, rect(x + m - E(s, 8), by, anchoBoton(s, dc, f.otro), E(s, 38)), f.otro, F_TERCERO, 0, PELIGRO);
    boton(s, dc, rect(x + ancho - m - w1, by, w1, E(s, 38)), f.si, F_OK, 0, f.peligro ? PELIGRO : PRIMARIO);
    todas.insert(todas.end(), s->zonas.begin() + (std::ptrdiff_t)campos, s->zonas.end());
    s->fichaTodas = todas;
    s->fichaCuerpo = f.cuerpo;
    s->fichaDentro = campos;
}

void fichaRueda(Estado* s, int delta) {
    if (s->ficha) rodar(s, *s->ficha, delta);
}

void fichaCancelar(Estado* s) {
    for (FichaViva* f = s->ficha; f; f = NULL) f->res = 0;
}

void fichaAccion(Estado* s, int accion, int dato) {
    FichaViva& f = *s->ficha;
    const std::size_t i = (std::size_t)std::max(0, dato);
    switch (accion) {
        case F_OK: aceptar(s, f); break;
        case F_NO: f.res = 0; break;
        case F_TERCERO: f.res = 2; break;
        case F_LLAVE: f.valor[i] = f.valor[i] == L"1" ? L"0" : L"1"; break;
        case F_OPCION:
            f.valor[i / 1000] = (*f.campos)[i / 1000].opciones[i % 1000];
            if (f.lista == (int)(i / 1000)) f.lista = -1, enfocar(s, s->foco ? (int)F_LISTA : (int)A_NADA, (int)(i / 1000));
            break;
        case F_COLOR:
            if (i % 100 < sizeof(COLORES) / sizeof(*COLORES)) f.valor[i / 100] = colorTexto(COLORES[i % 100]);
            break;
        case F_OTRO: {
            COLORREF nuevo = 0;
            if (gui::elegirColor(s->ventana, colorDe(gui::aUtf8(f.valor[i])), nuevo)) f.valor[i] = colorTexto(nuevo);
            break;
        }
        case F_FECHA: {
            Fecha q;
            f.fecha = f.fecha == dato ? -1 : dato;
            f.lista = -1;
            if (!leerFecha(f.valor[i], q)) q = Fecha::hoy();
            f.mes = q.anio * 12 + q.mes - 1;
            if (f.fecha >= 0) {  // que se vea entero
                repintar(s);
                UpdateWindow(s->ventana);
                for (const Zona& z : s->fichaTodas)
                    if (z.accion == F_FECHA && z.dato == dato) rodar(s, f, std::max(0, (int)(z.r.bottom + altoMes(s) + E(s, 30)) - (int)f.cuerpo.bottom));
                if (s->foco) enfocar(s, F_DIA, (int)q.numeroDeDia());
            }
            break;
        }
        case F_DIA:
            if (f.fecha >= 0) {
                const int cual = f.fecha;
                ponerFecha(f, (std::size_t)cual, dato);
                (*f.campos)[(std::size_t)cual].mal.clear();
                f.fecha = -1;
                if (s->foco) enfocar(s, F_FECHA, cual);
            }
            break;
        case F_MES: f.mes += dato; break;
        case F_SIN:
            f.valor[i].clear();
            f.fecha = -1;
            break;
        case F_ACCION:
            if ((*f.campos)[i].accion) (*f.campos)[i].accion(s->ventana);
            break;
        case F_LISTA:
            f.lista = f.lista == dato ? -1 : dato;
            f.fecha = -1;
            break;
        default: break;
    }
    repintar(s);
}

// Lo que hace el teclado con una ficha abierta. Tab y los botones los lleva la ventana.
bool fichaTecla(Estado* s, WPARAM t, bool enCampo) {
    FichaViva& f = *s->ficha;
    if (t == VK_ESCAPE) {
        if (f.fecha >= 0 || f.lista >= 0) f.fecha = f.lista = -1;
        else f.res = 0;
        repintar(s);
        return true;
    }
    if (t == VK_RETURN && (enCampo || !s->foco)) {
        if (enCampo && (GetKeyState(VK_SHIFT) & 0x8000)) return false;
        if (!enCampo && f.peligro) return true;
        aceptar(s, f);
        return true;
    }
    if (enCampo) return false;
    if (flechasFecha(s, f, t)) return true;
    if (t == VK_DOWN || t == VK_UP) rodar(s, f, t == VK_DOWN ? E(s, 60) : -E(s, 60));
    if (t == VK_NEXT || t == VK_PRIOR) rodar(s, f, t == VK_NEXT ? f.visible : -f.visible);
    return true;
}

bool ficha(Estado* s, const std::wstring& titulo, std::vector<gui::Campo>& campos, const std::wstring& sub, const std::wstring& si) {
    return fichaCon(s, titulo, campos, sub, si, L"") == 1;
}

int fichaCon(Estado* s, const std::wstring& titulo, std::vector<gui::Campo>& campos, const std::wstring& sub, const std::wstring& si, const std::wstring& otro) {
    FichaViva f;
    f.titulo = titulo;
    f.sub = sub;
    f.campos = &campos;
    f.si = si;
    f.no = L"Cancelar";
    f.otro = otro;
    return abrir(s, f);
}

bool pregunta(Estado* s, const std::wstring& t, const std::wstring& si, const std::wstring& no, bool peligro) {
    FichaViva f;
    const std::size_t corte = t.find(L'\n');
    f.titulo = t.substr(0, corte);
    if (corte != std::wstring::npos) f.sub = t.substr(t.find_first_not_of(L"\r\n", corte) == std::wstring::npos ? t.size() : t.find_first_not_of(L"\r\n", corte));
    // Una frase larga no es un titulo: la primera se queda arriba y lo demas, debajo
    if (f.sub.empty() && f.titulo.size() > 60) {
        const std::size_t p = f.titulo.find_first_of(L".?", 1);
        if (p != std::wstring::npos && p + 2 < f.titulo.size() && f.titulo[p + 1] == L' ') f.sub = f.titulo.substr(p + 2), f.titulo.resize(f.titulo[p] == L'.' ? p : p + 1);
    }
    f.si = si;
    f.no = no;
    f.peligro = peligro;
    return abrir(s, f) != 0;
}

bool fichaEn(HWND h, const std::wstring& titulo, std::vector<gui::Campo>& campos, const std::wstring& sub, bool& res) {
    Estado* s = estadoDe(h);
    if (!s) return false;
    res = ficha(s, titulo, campos, sub, L"Guardar");
    return true;
}

bool preguntaEn(HWND h, const std::wstring& t, const std::wstring& si, const std::wstring& no, bool peligro, bool& res) {
    Estado* s = estadoDe(h);
    if (!s) return false;
    res = pregunta(s, t, si, no, peligro);
    return true;
}
}  // namespace lis
