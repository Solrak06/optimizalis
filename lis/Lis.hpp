// Lis.hpp - La ventana comun de los programas del ecosistema LIS.
//
// Se encarga de todo lo que comparten: barra de titulo, menu lateral, desplazamiento, buscador (Ctrl+F),
// menus, avisos con «Deshacer», pistas, teclado, lector de pantalla y temas. Un programa hereda de
// Programa y solo pinta sus pantallas y atiende sus acciones.
//
// Todo lo que se ve lo dibuja el programa: cada pintado apunta las zonas pulsables con zona(), y antes de
// ella accesible::describir() dice que es para quien no la ve.
#pragma once

#include "Gui.hpp"

#include <gdiplus.h>

#include <functional>
#include <string>
#include <vector>

#include "Accesible.hpp"
#include "Fecha.hpp"

namespace lis {

enum Accion {
    A_NADA, A_MINIMIZAR, A_MAXIMIZAR, A_CERRAR,
    A_COMANDOS, A_COMANDO, A_CERRAR_COMANDOS, A_BLOQUEO,  // BLOQUEO: el fondo de una caja, no hace nada
    A_CAMPO,                                              // un campo de escribir (dato = su id)
    A_CERRAR_MENU, A_SECCION, A_MODO, A_DESHACER, A_REHACER, A_TEXTO_MAS, A_TEXTO_MENOS, A_TEXTO_NORMAL,
    A_MOVIL,                                              // el QR para seguir en el telefono (Movil.hpp)
    A_PROPIAS = 1000                                      // desde aqui, las del programa
};

struct Zona {
    RECT r;
    int accion;
    int dato;
};

struct Fuentes {
    HFONT titulo = NULL, subtitulo = NULL, texto = NULL, negrita = NULL, peque = NULL, mini = NULL, lectura = NULL,
          cifra = NULL, enorme = NULL, nombre = NULL;  // nombre: el del programa, con su propia letra
};

struct Area {
    int x, y, w;  // origen y ancho del contenido (y ya incluye el desplazamiento)
};

struct Pista {
    RECT r;
    std::wstring t;
};

struct OpcionMenu {
    std::wstring t;
    int accion = 0, dato = 0;
    bool peligro = false;
};

struct Estado;

struct Comando {
    std::wstring titulo, detalle, grupo;
    const char* icono;
    COLORREF color;
    std::wstring atajo;
    std::function<void(Estado*)> hacer;
    bool soloBuscando = false;  // no sale con la caja vacia
    int puntos = 0;
};

struct ItemLado {
    int seccion;
    const wchar_t* nombre;
    const char* icono;
    bool abajo;  // pegado al pie del menu
    bool aparte = false;  // con una raya encima: empieza otro grupo
    COLORREF color = CLR_INVALID;  // el suyo, para reconocerlo de un vistazo
};

struct Campo {
    int id = 0;
    HWND h = NULL;
    bool multi = false;
    std::wstring ejemplo;
    RECT r = RECT(), puesto = RECT();  // donde va en este pintado (vacio = oculto) y donde esta
    RECT corte = RECT();               // la parte que se ve, ya recortada
    COLORREF fondo = 0;
    HBRUSH brocha = NULL;
    HFONT letra = NULL;
};

struct EnMovil;
struct Programa {
    virtual ~Programa() {}
    virtual const wchar_t* nombre() const = 0;
    virtual std::vector<ItemLado> lado() const = 0;
    virtual int contador(int) const { return 0; }                     // numero junto a una seccion
    virtual int enMenu(int seccion) const { return seccion; }         // cual se ve elegida en el menu: una pantalla puede ir dentro de otra
    virtual std::wstring nombreDe(int) const { return L""; }          // el nombre de las que van dentro de otra
    virtual int anchoLado(bool) const { return 220; }                 // ancho del menu; true si la ventana es ancha
    virtual int pintarSobreLado(HDC, RECT) { return 0; }              // encima del menu; devuelve su alto
    virtual int pintar(HDC dc, Area a) = 0;                           // devuelve donde acaba el contenido
    virtual void pintarCapa(HDC, RECT) {}                             // algo que tapa toda la ventana
    virtual bool pantallaEntera(HDC, RECT) { return false; }          // true: lo ha pintado todo el (sin menu ni barra)
    virtual bool entera() const { return false; }                     // si ahora mismo lo pinta todo el: sin buscador
    virtual const wchar_t* letraPropia() const { return L""; }        // la de su nombre, cargada con cargarLetra()
    virtual const wchar_t* letraTitulos() const { return L""; }       // la de los titulos grandes; vacia, la del tema
    virtual void ejecutar(int accion, int dato) = 0;
    virtual void seccionCambiada() {}
    virtual std::vector<Comando> comandos() { return {}; }
    virtual void crear() {}                                           // ya hay ventana: se crean los campos
    virtual bool tecla(WPARAM) { return false; }                      // true si la ha atendido
    virtual bool campoTecla(int, WPARAM) { return false; }
    virtual bool enTab(int, int) { return true; }                     // false: se llega con las flechas, no con Tab
    virtual void campoCambia(int) {}
    virtual void campoSale(int) {}
    virtual bool raton(UINT, POINT) { return false; }
    virtual bool rueda(POINT, int) { return false; }                  // true: debajo hay algo que se mueve por su cuenta
    virtual void soltar(const std::vector<std::wstring>&) {}          // archivos arrastrados a la ventana, o con los que se abre el programa
    virtual bool recado(const std::wstring&) { return false; }         // una linea que llega de Lis: «12,50 cena». false: no la quiere
    virtual bool marca(HDC, RECT) { return false; }                   // el dibujo del programa en la barra; si no, su inicial
    virtual int pintarEnBarra(HDC, RECT) { return 0; }                // algo suyo en la barra, pegado a la derecha del hueco; devuelve su ancho
    virtual bool pegar() { return false; }                            // Ctrl+V fuera de un campo
    virtual void segundo() {}
    virtual bool mensaje(UINT, WPARAM, LPARAM) { return false; }
    virtual void apariencia() {}                                      // poner el tema segun los ajustes
    virtual bool cerrar() { return true; }
    virtual bool hayMovil() const { return false; }                   // si se puede usar desde el telefono: sale su boton en la barra
    virtual bool enMovil(EnMovil&) { return false; }                  // que ofrece alli (Movil.hpp)
    virtual bool bloqueado() const { return false; }                  // solo se atienden los botones de la ventana y lo que pinte su capa
    virtual void colocacion(const WINDOWPLACEMENT&) {}                // para recordarla
};

struct FichaViva;
struct Estado {
    HWND ventana = NULL;
    Programa* prog = NULL;
    Fuentes f;
    double factor = 1.0;  // ppp del monitor * escala de la interfaz
    HBITMAP fondo = NULL;
    int fondoAncho = 0, fondoAlto = 0;
    HBITMAP marco = NULL;
    int marcoAncho = 0, marcoAlto = 0;

    int seccion = 0;
    int ladoExtra = 0;  // lo que se ensancha el menu para que quepan los nombres
    int enBarra = 0;    // lo que ocupa lo suyo en la barra de titulo
    ULONGLONG entrada = 0;  // al cambiar de pantalla, las barras crecen un momento
    int scroll = 0, altoContenido = 0, altoVisible = 0;
    RECT cuerpo = RECT();
    RECT barraCarril = RECT(), barraPulgar = RECT();
    int barraArrastre = 0, barraAgarre = 0, barraEncima = 0;

    std::vector<Zona> zonas, zonasTodas;
    std::size_t delContenido = 0;
    int hoverAccion = A_NADA, hoverDato = -1;
    bool foco = false;
    int focoAccion = A_NADA, focoDato = -1;
    POINT raton = POINT();

    std::vector<Pista> pistas;
    int pista = -1;
    std::vector<OpcionMenu> menu;
    POINT menuEn = POINT();
    int vueltaAccion = 0, vueltaDato = -1;
    std::wstring aviso;
    bool hayAvisoFuera = false;
    ULONGLONG avisoHasta = 0;
    bool avisoDeshacer = false, avisoDicho = false;
    std::vector<Campo> campos;
    std::vector<std::pair<std::size_t, int> > camposEn;  // tras que zona va cada campo al moverse con Tab

    bool comandos = false;
    std::wstring comandosTexto;
    std::vector<Comando> comandosLista;      // lo encontrado para comandosListaDe: no se busca otra vez en cada pintado
    std::wstring comandosListaDe;
    int comandosSel = 0, comandosPrimero = 0;
    ULONGLONG comandosAbierta = 0;
    const wchar_t* comandosAtajo = L"Ctrl+F";
    const wchar_t* comandosEjemplo = L"Escribe qué buscas…";
    const wchar_t* comandosMas = L"";

    FichaViva* ficha = NULL;          // un formulario o una pregunta encima de todo (Ficha.cpp)
    std::vector<Zona> fichaTodas;
    std::size_t fichaDentro = 0;
    RECT fichaCuerpo = RECT();
};

// ================================================================ dibujo
int E(Estado* s, int px);
Gdiplus::Color gc(COLORREF c, int alfa = 255);
COLORREF mezcla(COLORREF a, COLORREF b, double t);
RECT rect(int x, int y, int w, int h);
HBITMAP lienzo(HDC dc, int ancho, int alto);  // mapa de memoria donde GDI+ pinta sin copias de ida y vuelta
void caminoRedondeado(Gdiplus::GraphicsPath& p, const RECT& r, int radio);
void rellenar(HDC dc, const RECT& r, COLORREF c);
void redondeado(HDC dc, const RECT& r, int radio, COLORREF fondo, COLORREF borde = CLR_INVALID, int grosor = 1);
void cristal(HDC dc, const RECT& r, int radio, COLORREF base = CLR_INVALID, COLORREF borde = CLR_INVALID, int grosor = 1);
void degradado(HDC dc, const RECT& r, int radio, COLORREF arriba, COLORREF abajo);
void velo(HDC dc, const RECT& r, COLORREF c, int alfa);
void contorno(HDC dc, const RECT& r, int radio, COLORREF color, float grosor = 1);
void circulo(HDC dc, int cx, int cy, int radio, COLORREF fondo, COLORREF borde = CLR_INVALID, float grosor = 1);
void arco(HDC dc, int cx, int cy, int radio, float grosor, float inicio, float barrido, COLORREF color);
void linea(HDC dc, float x1, float y1, float x2, float y2, COLORREF color, float grosor);
void texto(HDC dc, HFONT f, COLORREF c, const std::wstring& t, RECT r, UINT flags = DT_LEFT | DT_TOP | DT_WORDBREAK);
int altoTexto(HDC dc, HFONT f, const std::wstring& t, int ancho);
int anchoTexto(HDC dc, HFONT f, const std::wstring& t);
std::wstring unaLinea(std::wstring t);
const char* trazosDe(const char* nombre);  // Iconos.cpp
bool cargarLetra(int recurso);             // una letra que va dentro del .exe (RCDATA); se usa por su nombre
void icono(Estado* s, HDC dc, const char* nombre, int cx, int cy, int tam, COLORREF c, double grosor = 1.8);

// ============================================================ componentes
enum EstiloBoton { PRIMARIO, SECUNDARIO, FANTASMA, PELIGRO };

void zona(Estado* s, RECT r, int accion, int dato = 0);
bool encima(Estado* s, int accion, int dato = 0);
void boton(Estado* s, HDC dc, RECT r, const std::wstring& t, int accion, int dato = 0, EstiloBoton estilo = SECUNDARIO, bool activo = true);
int anchoBoton(Estado* s, HDC dc, const std::wstring& t, bool conIcono = false);
void botonIcono(Estado* s, HDC dc, RECT r, const char* ico, const std::wstring& t, int accion, int dato = 0, EstiloBoton estilo = SECUNDARIO);
// Solo el icono, con su nombre para el lector de pantalla y como pista al pasar el raton.
void botonSolo(Estado* s, HDC dc, RECT r, const char* ico, const std::wstring& nombre, int accion, int dato = 0, bool sobreFoto = false);
void enlace(Estado* s, HDC dc, int derecha, int y, const std::wstring& t, int accion, int dato = 0);
int chip(Estado* s, HDC dc, int x, int y, const std::wstring& t, bool elegido, int accion, int dato);
int anchoChip(Estado* s, HDC dc, const std::wstring& t);
int etiqueta(Estado* s, HDC dc, int x, int y, const std::wstring& t, COLORREF c);
void interruptor(Estado* s, HDC dc, int x, int y, bool activo, const std::wstring& t, int accion, int dato = 0, const std::wstring& nombre = L"");
// Pasa archivos a la ventana que ya esta abierta (llegan a soltar)
void pasarArchivos(HWND w, const std::vector<std::wstring>& rutas);
int pasarRecado(HWND w, const std::wstring& t);  // una linea para apuntar (llega a recado): 0, apuntada; 2, cerrado con clave; 3, no la entiende; 4, ahora no puede
void casilla(Estado* s, HDC dc, RECT r, bool marcada, COLORREF c = CLR_INVALID);
void barra(HDC dc, RECT r, double fraccion, COLORREF color);
void tarjeta(Estado* s, HDC dc, const RECT& r);
// Titulo de pantalla y subtitulo. Devuelve el alto; `derecha` es lo que ocupan las acciones.
int cabecera(Estado* s, HDC dc, Area a, const std::wstring& titulo, const std::wstring& sub, int derecha = 0);
void tituloTarjeta(Estado* s, HDC dc, RECT r, const std::wstring& t, const std::wstring& dato = L"");
void cifra(Estado* s, HDC dc, int x, int y, int w, const std::wstring& valor, const std::wstring& nombre);
// Que pasa y que se puede hacer, en el sitio donde ira el contenido. Devuelve donde acaba.
int vacio(Estado* s, HDC dc, int x, int y, int w, const std::wstring& titulo, const std::wstring& t, const std::wstring& hacer = L"", int accion = 0);
void anadirPista(Estado* s, const RECT& r, const std::wstring& t);

// ----- Listas planas: titulo, raya fina y filas, sin cajas. Las que devuelven un entero dicen donde acaban (y).
void raya(Estado* s, HDC dc, int x, int y, int w);
int altoDeLetra(HDC dc, HFONT f);
int parrafo(Estado* s, HDC dc, HFONT f, COLORREF c, const std::wstring& t, int x, int y, int w, int lineas = 99);  // devuelve su alto
// Titulo de seccion con su raya debajo y, a la derecha, a donde lleva.
int cabeza(Estado* s, HDC dc, int x, int y, int w, const std::wstring& t, const std::wstring& ir = L"", int accion = 0, int dato = 0);
void realce(Estado* s, HDC dc, const RECT& r, int accion, int dato = 0);  // el fondo de una fila al pasar por encima
struct Chip {
    std::wstring t;
    bool elegido;
    int accion, dato;
};
int chips(Estado* s, HDC dc, int x, int y, int w, const std::vector<Chip>& v);  // en las lineas que hagan falta
struct EnIndice {
    std::wstring nombre;
    const char* icono;
    int dato;
};
// Los apartados de una pantalla, a la izquierda (o arriba si es estrecha). Devuelve el sitio que queda.
Area indice(Estado* s, HDC dc, Area a, int y, const std::vector<EnIndice>& v, int elegido, int accion);
// Las filas de Ajustes: que es y una explicacion a la izquierda; el control a la derecha, o debajo si no cabe.
struct Filas {
    Estado* s;
    HDC dc;
    Area a;
    int y;
    bool primera = true;
    Filas(Estado* s_, HDC dc_, Area a_) : s(s_), dc(dc_), a(a_), y(a_.y) {}
    void rotulo(const std::wstring& t);
    RECT fila(const std::wstring& t, const std::wstring& ayuda, int control);
    void opciones(const std::wstring& t, const std::wstring& ayuda, const std::vector<std::pair<std::wstring, int> >& v, int elegido, int accion);
    void llave(const std::wstring& t, const std::wstring& ayuda, bool puesto, int accion, int dato = 0);
    void botones(const std::wstring& t, const std::wstring& ayuda, const std::wstring& uno, int accion, const std::wstring& otro = L"", int accion2 = 0);
};
// La ayuda de un programa: como se usa, por temas, y los atajos. Devuelve donde acaba.
struct TemaAyuda { std::wstring titulo, texto; };
int ayuda(Estado* s, HDC dc, Area a, const std::vector<TemaAyuda>& temas, const std::vector<std::pair<std::wstring, std::wstring> >& atajos);
int galeriaTemas(Estado* s, HDC dc, Area a, int elegido, int accion, int propio = -1);  // todos los temas de serie, en pequeno
double crecer(Estado* s);  // 0 -> 1 al entrar en una pantalla
void animar(Estado* s);    // vuelve a empezar: algo ha cambiado y se ve crecer

// ================================================================ ventana
HWND abrirVentana(Estado* s, Programa* p, const wchar_t* clase, int icono, const WINDOWPLACEMENT* donde, int mostrar);
int bucle(Estado* s, HACCEL atajos);
bool capturar(Estado* s, const std::wstring& png);  // lo que se veria ahora mismo, aunque la ventana este oculta
// Un aviso de Windows, para cuando el programa esta detras. Lo que pasa con el llega a mensaje() como WM_AVISO_FUERA
const UINT WM_AVISO_FUERA = WM_APP + 30;
void avisarFuera(Estado* s, const std::wstring& titulo, const std::wstring& t);
void quitarAvisoFuera(Estado* s);
bool avisoFuera(Estado* s, LPARAM lp);  // true si lo han pulsado: trae la ventana delante
bool abrirConWindows(const wchar_t* programa, bool si);  // al encender el ordenador, con --al-encender
int anchoLado(Estado* s);
int altoBarra(Estado* s);
void irA(Estado* s, int seccion);
void repintar(Estado* s);
void aparienciaCambiada(Estado* s);                // tras cambiar de tema: letras y fondo nuevos
void avisar(Estado* s, const std::wstring& t, bool conDeshacer = false);
void abrirMenu(Estado* s, const std::vector<OpcionMenu>& opciones);  // junto a lo pulsado
void quitarFoco(Estado* s);

// Un formulario dentro de la ventana; vuelve cuando se guarda (true) o se deja. gui::formulario llega aqui solo.
bool ficha(Estado* s, const std::wstring& titulo, std::vector<gui::Campo>& campos, const std::wstring& sub = L"", const std::wstring& si = L"Guardar");
// La misma, con otro boton a la izquierda («Borrar»): devuelve 1 si se guarda, 2 si se pulsa ese y 0 si se deja.
int fichaCon(Estado* s, const std::wstring& titulo, std::vector<gui::Campo>& campos, const std::wstring& sub, const std::wstring& si, const std::wstring& otro);
// La primera linea es la pregunta y lo demas, la explicacion. Sin `no`, es un aviso con un solo boton.
bool pregunta(Estado* s, const std::wstring& t, const std::wstring& si, const std::wstring& no = L"Cancelar", bool peligro = false);
bool enFicha(const Estado* s);
void enfocar(Estado* s, int accion, int dato);
void desplazar(Estado* s, int delta);
void ejecutar(Estado* s, int accion, int dato);
const Zona* zonaEn(Estado* s, POINT pt);

// Campos de escribir (los unicos controles de Windows): se crean una vez y en cada pintado se dice donde van.
void cambiarEjemplo(Estado* s, int id, const std::wstring& ejemplo);  // lo que se lee mientras esta vacio
void crearCampo(Estado* s, int id, bool multi, const std::wstring& ejemplo, const std::wstring& nombre, int limite);
void ponerCampo(Estado* s, HDC dc, int id, RECT r, COLORREF fondo, HFONT letra);
bool campoActivo(Estado* s, int id);
HWND campo(Estado* s, int id);
std::wstring textoDe(Estado* s, int id);
void ponerTexto(Estado* s, int id, const std::wstring& t);

// ============================================================== palabras
inline std::wstring plural(int n, const wchar_t* uno, const wchar_t* varios) { return std::to_wstring(n) + L" " + (n == 1 ? uno : varios); }
std::wstring mayuscula(std::wstring t);
std::wstring sinTildes(const std::wstring& t);      // en minusculas y sin tildes, para comparar
const wchar_t* nombreDia(int d);                    // 0 = lunes
std::wstring diaLargo(const Fecha& f);              // «martes, 22 de diciembre»
std::wstring diaCorto(const Fecha& f);              // «mar 22 dic»
Fecha sumarDias(const Fecha& f, long n);
Fecha desdeNumero(long n);

// ================================================================= temas
struct EstiloDeSerie {
    const wchar_t* nombre;
    const wchar_t* lema;
    bool oscuro;
    int paleta;
    const char* acento;
    const wchar_t* fuente;
    int esquinas, fondo;
    bool cristal;
    int barra;
};
int numEstilos();
const EstiloDeSerie& estiloDeSerie(int i);
COLORREF colorDe(const std::string& hex);           // «#8250f0»; 0 si no lo es
void ponerEstiloDeSerie(int i, int tamTexto, bool animaciones);  // lo aplica a todo el programa

}  // namespace lis
