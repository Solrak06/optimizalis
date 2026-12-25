// GuiAccesible.cpp - Ver Accesible.hpp.
#include <initguid.h>

#include "Accesible.hpp"

#include <oleacc.h>

#include <algorithm>
#include <map>
#include <vector>

namespace accesible {

namespace {

DEFINE_GUID(kLiveSetting, 0xc12bcd8e, 0x2a8e, 0x4950, 0x8a, 0xe7, 0x36, 0x25, 0x11, 0x1d, 0x58, 0xeb);
const DWORD EVENTO_REGION_VIVA = 0x8019;  // EVENT_OBJECT_LIVEREGIONCHANGED

struct Elemento {
    RECT r = RECT();
    Rol rol = TEXTO;
    std::wstring nombre, valor, detalle;
    int accion = 0, dato = 0;
    bool marcado = false, nombrado = false;
};

struct Ventana {
    std::vector<Elemento> v;
    int focoAccion = 0, focoDato = 0;
    bool focoNuevo = false;
    Elemento dicho;      // como estaba lo enfocado la ultima vez que se aviso
    HWND viva = NULL;    // etiqueta invisible por la que se dicen los avisos
    std::map<LONG, Elemento> leidos;  // que era cada numero cuando el lector de pantalla pregunto su nombre
};

struct Trozo {
    int tipo;            // 0 texto, 1 zona, 2 pista
    Elemento e;
};

std::map<HWND, Ventana> g_ventanas;
std::vector<Trozo> g_trozos;
RECT g_cliente = RECT();
bool g_grabando = false, g_hayDescripcion = false;
int g_callado = 0;
Elemento g_descripcion;

long long area(const RECT& r) { return (long long)std::max(0L, r.right - r.left) * std::max(0L, r.bottom - r.top); }

bool dentro(const RECT& grande, const RECT& r) {
    const POINT c = {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
    return PtInRect(&grande, c) != 0;
}

int buscar(const Ventana& w, int accion, int dato) {
    for (std::size_t i = 0; i < w.v.size(); ++i)
        if (w.v[i].rol != TEXTO && w.v[i].accion == accion && w.v[i].dato == dato) return (int)i;
    return -1;
}

const Elemento* elemento(HWND h, const VARIANT& hijo) {
    auto it = g_ventanas.find(h);
    if (it == g_ventanas.end() || hijo.vt != VT_I4 || hijo.lVal < 1 || hijo.lVal > (LONG)it->second.v.size()) return NULL;
    return &it->second.v[(std::size_t)hijo.lVal - 1];
}

// Los controles de Windows que hay dentro (los campos de escribir) van detras de los elementos dibujados.
std::vector<HWND> controles(HWND h) {
    std::vector<HWND> v;
    const HWND viva = g_ventanas.count(h) ? g_ventanas[h].viva : NULL;
    for (HWND c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
        if (c != viva && IsWindowVisible(c)) v.push_back(c);
    return v;
}

HRESULT cadena(const std::wstring& t, BSTR* out) {
    if (!out) return E_POINTER;
    *out = NULL;
    if (t.empty()) return S_FALSE;
    *out = SysAllocStringLen(t.c_str(), (UINT)t.size());
    return *out ? S_OK : E_OUTOFMEMORY;
}

class Objeto : public IAccessible {
public:
    explicit Objeto(HWND h) : h_(h) {}
    virtual ~Objeto() {}

    // ---- IUnknown e IDispatch
    STDMETHODIMP QueryInterface(REFIID id, void** out) override {
        if (!out) return E_POINTER;
        *out = NULL;
        if (!IsEqualIID(id, __uuidof(IUnknown)) && !IsEqualIID(id, __uuidof(IDispatch)) && !IsEqualIID(id, __uuidof(IAccessible))) return E_NOINTERFACE;
        *out = static_cast<IAccessible*>(this);
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return (ULONG)InterlockedIncrement(&n_); }
    STDMETHODIMP_(ULONG) Release() override {
        const LONG q = InterlockedDecrement(&n_);
        if (!q) delete this;
        return (ULONG)q;
    }
    STDMETHODIMP GetTypeInfoCount(UINT* n) override {
        if (n) *n = 0;
        return S_OK;
    }
    STDMETHODIMP GetTypeInfo(UINT, LCID, ITypeInfo**) override { return E_NOTIMPL; }
    STDMETHODIMP GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override { return E_NOTIMPL; }
    STDMETHODIMP Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS*, VARIANT*, EXCEPINFO*, UINT*) override { return E_NOTIMPL; }

    // ---- arbol
    STDMETHODIMP get_accParent(IDispatch** out) override {
        if (!out) return E_POINTER;
        return AccessibleObjectFromWindow(h_, (DWORD)OBJID_WINDOW, __uuidof(IDispatch), (void**)out);
    }
    STDMETHODIMP get_accChildCount(long* n) override {
        if (!n) return E_POINTER;
        *n = total() + (long)controles(h_).size();
        return S_OK;
    }
    STDMETHODIMP get_accChild(VARIANT hijo, IDispatch** out) override {
        if (!out) return E_POINTER;
        *out = NULL;
        if (hijo.vt != VT_I4) return E_INVALIDARG;
        const std::vector<HWND> c = controles(h_);
        const long k = hijo.lVal - total() - 1;
        if (k >= 0 && k < (long)c.size()) return AccessibleObjectFromWindow(c[(std::size_t)k], (DWORD)OBJID_WINDOW, __uuidof(IDispatch), (void**)out);
        return elemento(h_, hijo) ? S_FALSE : E_INVALIDARG;
    }

    // ---- propiedades
    STDMETHODIMP get_accName(VARIANT hijo, BSTR* out) override {
        if (propio(hijo)) {
            wchar_t t[256] = L"";
            GetWindowTextW(h_, t, 255);
            return cadena(t, out);
        }
        const Elemento* e = elemento(h_, hijo);
        if (!e) return E_INVALIDARG;
        g_ventanas[h_].leidos[hijo.lVal] = *e;
        return cadena(e->nombre, out);
    }
    STDMETHODIMP get_accValue(VARIANT hijo, BSTR* out) override {
        const Elemento* e = elemento(h_, hijo);
        return cadena(e ? e->valor : std::wstring(), out);
    }
    STDMETHODIMP get_accDescription(VARIANT hijo, BSTR* out) override {
        const Elemento* e = elemento(h_, hijo);
        return cadena(e ? e->detalle : std::wstring(), out);
    }
    STDMETHODIMP get_accRole(VARIANT hijo, VARIANT* out) override {
        if (!out) return E_POINTER;
        out->vt = VT_I4;
        out->lVal = ROLE_SYSTEM_CLIENT;
        if (propio(hijo)) return S_OK;
        const Elemento* e = elemento(h_, hijo);
        if (!e) return E_INVALIDARG;
        switch (e->rol) {
            case CASILLA: out->lVal = ROLE_SYSTEM_CHECKBUTTON; break;
            case OPCION: out->lVal = ROLE_SYSTEM_RADIOBUTTON; break;
            case SECCION: out->lVal = ROLE_SYSTEM_PAGETAB; break;
            case MENU: out->lVal = ROLE_SYSTEM_MENUITEM; break;
            case DESLIZADOR: out->lVal = ROLE_SYSTEM_SLIDER; break;
            case CELDA: out->lVal = ROLE_SYSTEM_CELL; break;
            case TEXTO: out->lVal = ROLE_SYSTEM_STATICTEXT; break;
            default: out->lVal = ROLE_SYSTEM_PUSHBUTTON; break;
        }
        return S_OK;
    }
    STDMETHODIMP get_accState(VARIANT hijo, VARIANT* out) override {
        if (!out) return E_POINTER;
        out->vt = VT_I4;
        out->lVal = STATE_SYSTEM_FOCUSABLE;
        if (propio(hijo)) {
            if (GetFocus() == h_) out->lVal |= STATE_SYSTEM_FOCUSED;
            return S_OK;
        }
        const Elemento* e = elemento(h_, hijo);
        if (!e) return E_INVALIDARG;
        if (e->rol == TEXTO) out->lVal = STATE_SYSTEM_READONLY;
        else if (enfocado() == hijo.lVal) out->lVal |= STATE_SYSTEM_FOCUSED;
        const bool seElige = e->rol == SECCION || e->rol == CELDA;
        if (e->marcado) out->lVal |= seElige ? STATE_SYSTEM_SELECTED : STATE_SYSTEM_CHECKED;
        if (seElige) out->lVal |= STATE_SYSTEM_SELECTABLE;
        RECT c, v;
        GetClientRect(h_, &c);
        if (!IntersectRect(&v, &c, &e->r)) out->lVal |= STATE_SYSTEM_OFFSCREEN;
        return S_OK;
    }
    STDMETHODIMP get_accHelp(VARIANT, BSTR* out) override { return cadena(L"", out); }
    STDMETHODIMP get_accHelpTopic(BSTR* out, VARIANT, long*) override { return cadena(L"", out); }
    STDMETHODIMP get_accKeyboardShortcut(VARIANT, BSTR* out) override { return cadena(L"", out); }
    STDMETHODIMP get_accFocus(VARIANT* out) override {
        if (!out) return E_POINTER;
        out->vt = VT_EMPTY;
        const HWND f = GetFocus();
        if (f == h_) {
            out->vt = VT_I4;
            out->lVal = enfocado();
        } else if (f && IsChild(h_, f)) {
            if (SUCCEEDED(AccessibleObjectFromWindow(f, (DWORD)OBJID_WINDOW, __uuidof(IDispatch), (void**)&out->pdispVal))) out->vt = VT_DISPATCH;
        }
        return S_OK;
    }
    STDMETHODIMP get_accSelection(VARIANT* out) override {
        if (!out) return E_POINTER;
        out->vt = VT_EMPTY;
        return S_OK;
    }
    STDMETHODIMP get_accDefaultAction(VARIANT hijo, BSTR* out) override {
        const Elemento* e = elemento(h_, hijo);
        return cadena(!e || e->rol == TEXTO ? L"" : e->rol == CASILLA ? (e->marcado ? L"Desmarcar" : L"Marcar") : L"Pulsar", out);
    }

    // ---- acciones
    STDMETHODIMP accSelect(long como, VARIANT hijo) override {
        if (!(como & SELFLAG_TAKEFOCUS)) return S_FALSE;
        const Elemento* e = elemento(h_, hijo);
        if (e && e->rol != TEXTO) PostMessageW(h_, WM_ENFOCAR, (WPARAM)e->accion, (LPARAM)e->dato);
        else PostMessageW(h_, WM_ENFOCAR, 0, 0);
        return S_OK;
    }
    STDMETHODIMP accLocation(long* x, long* y, long* w, long* a, VARIANT hijo) override {
        if (!x || !y || !w || !a) return E_POINTER;
        RECT r;
        GetClientRect(h_, &r);
        if (!propio(hijo)) {
            const Elemento* e = elemento(h_, hijo);
            if (!e) return E_INVALIDARG;
            r = e->r;
        }
        MapWindowPoints(h_, NULL, (POINT*)&r, 2);
        *x = r.left;
        *y = r.top;
        *w = r.right - r.left;
        *a = r.bottom - r.top;
        return S_OK;
    }
    STDMETHODIMP accNavigate(long dir, VARIANT desde, VARIANT* out) override {
        if (!out) return E_POINTER;
        out->vt = VT_EMPTY;
        const long n = total() + (long)controles(h_).size();
        long k = 0;
        if (dir == NAVDIR_FIRSTCHILD && propio(desde)) k = 1;
        else if (dir == NAVDIR_LASTCHILD && propio(desde)) k = n;
        else if ((dir == NAVDIR_NEXT || dir == NAVDIR_DOWN || dir == NAVDIR_RIGHT) && desde.vt == VT_I4 && desde.lVal) k = desde.lVal + 1;
        else if ((dir == NAVDIR_PREVIOUS || dir == NAVDIR_UP || dir == NAVDIR_LEFT) && desde.vt == VT_I4) k = desde.lVal - 1;
        if (k < 1 || k > n) return S_FALSE;
        out->vt = VT_I4;
        out->lVal = k;
        if (k > total()) {
            VARIANT q;
            q.vt = VT_I4;
            q.lVal = k;
            IDispatch* d = NULL;
            if (FAILED(get_accChild(q, &d)) || !d) return S_FALSE;
            out->vt = VT_DISPATCH;
            out->pdispVal = d;
        }
        return S_OK;
    }
    STDMETHODIMP accHitTest(long x, long y, VARIANT* out) override {
        if (!out) return E_POINTER;
        out->vt = VT_EMPTY;
        POINT pt = {x, y};
        ScreenToClient(h_, &pt);
        RECT c;
        GetClientRect(h_, &c);
        if (!PtInRect(&c, pt)) return S_FALSE;
        for (HWND q : controles(h_)) {
            RECT r;
            GetWindowRect(q, &r);
            if (PtInRect(&r, {x, y}) && SUCCEEDED(AccessibleObjectFromWindow(q, (DWORD)OBJID_WINDOW, __uuidof(IDispatch), (void**)&out->pdispVal))) {
                out->vt = VT_DISPATCH;
                return S_OK;
            }
        }
        out->vt = VT_I4;
        out->lVal = CHILDID_SELF;
        const std::vector<Elemento>& v = g_ventanas[h_].v;
        long long mejor = 0;
        for (std::size_t i = 0; i < v.size(); ++i)
            if (PtInRect(&v[i].r, pt) && (!mejor || area(v[i].r) <= mejor)) {
                mejor = std::max(1LL, area(v[i].r));
                out->lVal = (LONG)i + 1;
            }
        return S_OK;
    }
    STDMETHODIMP accDoDefaultAction(VARIANT hijo) override {
        const Elemento* e = loLeido(hijo);
        if (!e || e->rol == TEXTO) return DISP_E_MEMBERNOTFOUND;
        PostMessageW(h_, WM_PULSAR, (WPARAM)e->accion, (LPARAM)e->dato);
        return S_OK;
    }
    STDMETHODIMP put_accName(VARIANT, BSTR) override { return E_NOTIMPL; }
    STDMETHODIMP put_accValue(VARIANT, BSTR) override { return E_NOTIMPL; }

private:
    HWND h_;
    LONG n_ = 1;

    // Los numeros cambian al repintar. Si el de ahora no es el que se leyo, se busca aquel por su nombre: mejor no pulsar
    // nada que pulsar otra cosa.
    const Elemento* loLeido(const VARIANT& hijo) const {
        const Elemento* e = elemento(h_, hijo);
        auto w = g_ventanas.find(h_);
        if (w == g_ventanas.end() || hijo.vt != VT_I4) return e;
        const auto q = w->second.leidos.find(hijo.lVal);
        if (q == w->second.leidos.end() || (e && e->nombre == q->second.nombre && e->accion == q->second.accion)) return e;
        const Elemento* otro = NULL;
        for (const Elemento& x : w->second.v)
            if (x.rol != TEXTO && x.accion == q->second.accion && x.nombre == q->second.nombre && (!otro || x.dato == q->second.dato)) otro = &x;
        return otro;
    }
    static bool propio(const VARIANT& v) { return v.vt == VT_I4 && v.lVal == CHILDID_SELF; }
    long total() const {
        auto it = g_ventanas.find(h_);
        return it == g_ventanas.end() ? 0 : (long)it->second.v.size();
    }
    long enfocado() const {
        auto it = g_ventanas.find(h_);
        if (it == g_ventanas.end() || !it->second.focoAccion) return CHILDID_SELF;
        return buscar(it->second, it->second.focoAccion, it->second.focoDato) + 1;
    }
};

IAccPropServices* servicios() {
    static IAccPropServices* s = NULL;
    static bool probado = false;
    if (!probado) {
        probado = true;
        CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);  // sin COM no se puede poner nombre a los controles
        if (FAILED(CoCreateInstance(CLSID_AccPropServices, NULL, CLSCTX_INPROC_SERVER, IID_IAccPropServices, (void**)&s))) s = NULL;
    }
    return s;
}

// Un pixel del color de la barra superior: tiene que ser visible para que los lectores la escuchen.
LRESULT CALLBACK procViva(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, procViva, 1);
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        HBRUSH b = CreateSolidBrush(gui::colorBarraSuperior());
        FillRect(dc, &ps.rcPaint, b);
        DeleteObject(b);
        EndPaint(h, &ps);
        return 0;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

}  // namespace

bool mismaFila(const RECT& a, const RECT& b) { return a.top == b.top && a.bottom == b.bottom; }

// ============================================================ mientras se pinta

void empezar(HWND h) {
    g_trozos.clear();
    GetClientRect(h, &g_cliente);
    g_grabando = true;
    g_hayDescripcion = false;
    g_callado = 0;
}

void texto(const RECT& r, const std::wstring& t) {
    if (!g_grabando || g_callado || t.empty()) return;
    Trozo q;
    q.tipo = 0;
    q.e.r = r;
    q.e.nombre = t;
    g_trozos.push_back(q);
}

void zona(const RECT& r, int accion, int dato, bool primera) {
    if (!g_grabando) return;
    if (g_callado) {  // una muestra: se ve, pero ni se lee ni se pulsa
        g_hayDescripcion = false;
        return;
    }
    // Una capa encima (menu, paleta...) empieza de cero sus zonas: lo de debajo deja de contar
    if (primera && std::any_of(g_trozos.begin(), g_trozos.end(), [](const Trozo& q) { return q.tipo == 1; })) g_trozos.clear();
    Trozo q;
    q.tipo = 1;
    if (g_hayDescripcion) q.e = g_descripcion;
    else q.e.rol = BOTON;
    g_hayDescripcion = false;
    q.e.r = r;
    q.e.accion = accion;
    q.e.dato = dato;
    g_trozos.push_back(q);
}

void pista(const RECT& r, const std::wstring& t) {
    if (!g_grabando || g_callado || t.empty()) return;
    Trozo q;
    q.tipo = 2;
    q.e.r = r;
    q.e.nombre = t;
    g_trozos.push_back(q);
}

void describir(Rol rol, const std::wstring& nombre, bool marcado, const std::wstring& valor) {
    g_descripcion = Elemento();
    g_descripcion.rol = rol;
    g_descripcion.nombre = nombre;
    g_descripcion.nombrado = !nombre.empty();
    g_descripcion.marcado = marcado;
    g_descripcion.valor = valor;
    g_hayDescripcion = true;
}

Callado::Callado() { ++g_callado; }
Callado::~Callado() { --g_callado; }

void acabar(HWND h) {
    g_grabando = false;
    Ventana& w = g_ventanas[h];
    // Una zona que ocupa casi toda la ventana es el fondo de una capa, no un boton
    const long long tope = area(g_cliente) * 4 / 10;
    for (Trozo& q : g_trozos)
        if (q.tipo == 1 && area(q.e.r) > tope) q.e.rol = NADA;
    std::vector<int> dueno(g_trozos.size(), -1);
    for (std::size_t i = 0; i < g_trozos.size(); ++i) {
        if (g_trozos[i].tipo == 1) continue;
        long long mejor = 0;
        for (std::size_t k = 0; k < g_trozos.size(); ++k) {
            const Trozo& z = g_trozos[k];
            if (z.tipo != 1 || z.e.rol == NADA || !dentro(z.e.r, g_trozos[i].e.r)) continue;
            if (dueno[i] < 0 || area(z.e.r) < mejor) {
                dueno[i] = (int)k;
                mejor = area(z.e.r);
            }
        }
    }
    for (std::size_t i = 0; i < g_trozos.size(); ++i) {
        if (dueno[i] < 0) continue;
        Elemento& z = g_trozos[(std::size_t)dueno[i]].e;
        if (z.nombrado && g_trozos[i].tipo == 0) continue;  // su nombre ya lo dice todo
        std::wstring& t = g_trozos[i].tipo == 0 ? z.nombre : z.detalle;
        t += (t.empty() ? L"" : L", ") + g_trozos[i].e.nombre;
    }
    w.v.clear();
    for (std::size_t i = 0; i < g_trozos.size(); ++i) {
        Trozo& q = g_trozos[i];
        if (q.tipo == 1) {
            if (q.e.rol == NADA) continue;
            if (q.e.nombre.empty()) std::swap(q.e.nombre, q.e.detalle);  // un icono: lo nombra su pista
            if (q.e.nombre == q.e.detalle) q.e.detalle.clear();
        } else {
            if (dueno[i] >= 0) continue;
            q.e.rol = TEXTO;
        }
        w.v.push_back(q.e);
        // Los botones de una fila se dibujan a veces de derecha a izquierda: se leen de izquierda a derecha
        for (std::size_t k = w.v.size() - 1; k > 0 && mismaFila(w.v[k].r, w.v[k - 1].r) && w.v[k].r.left < w.v[k - 1].r.left; --k) std::swap(w.v[k], w.v[k - 1]);
    }
    g_trozos.clear();

    // Avisar de lo que ha cambiado en lo enfocado
    if (!w.focoAccion) return;
    const int k = buscar(w, w.focoAccion, w.focoDato);
    if (k < 0) return;
    const Elemento& e = w.v[(std::size_t)k];
    if (w.focoNuevo) {
        NotifyWinEvent(EVENT_OBJECT_FOCUS, h, OBJID_CLIENT, k + 1);
    } else {
        if (e.marcado != w.dicho.marcado) NotifyWinEvent(EVENT_OBJECT_STATECHANGE, h, OBJID_CLIENT, k + 1);
        if (e.valor != w.dicho.valor) NotifyWinEvent(EVENT_OBJECT_VALUECHANGE, h, OBJID_CLIENT, k + 1);
        if (e.nombre != w.dicho.nombre) NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, h, OBJID_CLIENT, k + 1);
    }
    w.focoNuevo = false;
    w.dicho = e;
}

// ==================================================================== ventana

bool mensaje(HWND h, UINT msg, WPARAM wp, LPARAM lp, LRESULT& r) {
    if (msg == WM_NCDESTROY) {
        g_ventanas.erase(h);
        return false;
    }
    if (msg != WM_GETOBJECT || (DWORD)lp != (DWORD)OBJID_CLIENT) return false;
    if (!g_ventanas.count(h) || g_ventanas[h].v.empty()) RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);  // preguntan antes de haber pintado
    Objeto* o = new Objeto(h);
    r = LresultFromObject(__uuidof(IAccessible), wp, static_cast<IAccessible*>(o));
    o->Release();
    return true;
}

void foco(HWND h, int accion, int dato) {
    Ventana& w = g_ventanas[h];
    if (w.focoAccion == accion && w.focoDato == dato) return;
    w.focoAccion = accion;
    w.focoDato = dato;
    w.focoNuevo = accion != 0;  // se avisa al acabar de pintar, con el sitio y el nombre ya puestos
    if (!accion) NotifyWinEvent(EVENT_OBJECT_FOCUS, h, OBJID_CLIENT, CHILDID_SELF);
}

void decir(HWND h, const std::wstring& t) {
    if (!IsWindow(h) || t.empty()) return;
    Ventana& w = g_ventanas[h];
    if (!w.viva) {
        w.viva = CreateWindowExW(WS_EX_NOPARENTNOTIFY, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_NOPREFIX, 0, 0, 1, 1, h, NULL, GetModuleHandleW(NULL), NULL);
        if (!w.viva) return;
        SetWindowSubclass(w.viva, procViva, 1, 0);
        if (IAccPropServices* s = servicios()) {
            VARIANT v;
            v.vt = VT_I4;
            v.lVal = 1;  // Polite: espera a que acabe lo que este diciendo
            s->SetHwndProp(w.viva, (DWORD)OBJID_CLIENT, CHILDID_SELF, kLiveSetting, v);
        }
    }
    SetWindowTextW(w.viva, t.c_str());
    NotifyWinEvent(EVENTO_REGION_VIVA, w.viva, OBJID_CLIENT, CHILDID_SELF);
}

void nombrar(HWND control, const std::wstring& t) {
    if (IAccPropServices* s = servicios()) s->SetHwndPropStr(control, (DWORD)OBJID_CLIENT, CHILDID_SELF, PROPID_ACC_NAME, t.c_str());
}

}  // namespace accesible
