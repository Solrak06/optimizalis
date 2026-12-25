// App.hpp - Optimizalis: sus pantallas y acciones sobre la ventana comun de lis/.
//
// Todo lo que tarda va en un hilo (enHilo) y vuelve al de la ventana con `luego`. Con --ejemplo los datos son
// inventados y nada toca el disco: asi se hacen las capturas y las pruebas de la interfaz.
#pragma once

#include "../lis/Lis.hpp"
#include "Analisis.hpp"
#include "Borrado.hpp"
#include "Guarda.hpp"
#include "Indice.hpp"
#include "Programas.hpp"
#include "Puesta.hpp"
#include "Registro.hpp"

#include <functional>
#include <memory>
#include <thread>

enum Seccion { S_INICIO, S_LIMPIEZA, S_ESPACIO, S_BUSCAR, S_PROGRAMAS, S_EQUIPO, S_PROTEGIDO, S_HISTORIAL, S_AJUSTES, S_DETALLE, N_SECCIONES };

enum AccionApp {
    A_ANALIZAR = lis::A_PROPIAS, A_PARAR, A_LIBERAR, A_LIBERAR_SEGURO, A_CONFIRMAR, A_CERRAR_CAPA, A_VER_ERRORES,
    A_GRUPO, A_MARCAR_GRUPO, A_ELEGIR_NADA, A_ELEGIR_SEGURO,
    A_COSA, A_MARCAR_COSA, A_MENU_COSA, A_COSA_ABRIR, A_COSA_SITIO, A_COSA_COPIAR, A_COSA_PROTEGER, A_ORDEN, A_TODAS, A_VOLVER,
    A_CARPETA, A_SUBIR, A_MIGA, A_UNIDAD, A_CARPETA_ABRIR, A_ARCHIVO, A_MENU_ARCHIVO, A_ARCHIVO_TIRAR,
    A_HALLAZGO, A_MENU_HALLAZGO, A_H_ABRIR, A_H_SITIO, A_H_COPIAR, A_H_TIRAR, A_H_MAPA, A_B_TIPO, A_B_ORDEN, A_B_EJEMPLO,
    A_P_ORDEN, A_DESINSTALAR, A_RESTOS_DE, A_MENU_PROGRAMA, A_P_CARPETA,
    A_PUNTO, A_TAREAS, A_ARRANQUE, A_MENU_ARRANQUE, A_ARRANQUE_SITIO, A_E_PARTE,
    A_COMPROBAR, A_PROTEGER_CARPETA, A_DESPROTEGER,
    A_RECUPERAR, A_VER_REGISTRO, A_VER_COPIAS, A_ABRIR_PAPELERA, A_H_FILTRO,
    A_AJUSTES_EN, A_ESTILO, A_LETRA, A_ANIMACIONES, A_GRANDES, A_REPETIDOS, A_DESCARGAS, A_RESTOS, A_PAPELERA_DIAS, A_ADMIN, A_AL_ABRIR, A_ABRIR_DATOS
};

enum CampoApp { C_BUSCAR = 201, C_FILTRO, C_PROGRAMA, C_RUTA };
enum Capa { SIN_CAPA, CONFIRMAR, TRABAJANDO, RESULTADO, QUITAR_PROGRAMA };
enum Trabajo { T_NADA, T_ANALIZAR, T_BORRAR, T_DESINSTALAR };

struct Preferencias {
    int estilo = 23, texto = 100;
    bool animaciones = true, alAbrir = false;  // alAbrir: analizar al abrirlo
    opt::WVec protegidas;
    int ventana[5] = {0, 0, 0, 0, 0};
};

struct App : lis::Programa {
    lis::Estado s;
    Preferencias p;
    bool ejemplo = false;

    // Lo encontrado
    std::vector<opt::Category> grupos;
    bool analizado = false, parado = false;
    std::vector<opt::DriveInfo> discos;
    std::vector<opt::Punto> puntos;
    std::vector<opt::Arranque> arranque;
    std::vector<opt::Proceso> memoria;
    std::vector<opt::Programa> programas;
    opt::Total total;
    std::vector<opt::LogEntry> historial;
    std::vector<std::uint8_t> manda;            // de cada carpeta, el tipo que mas ocupa
    std::vector<std::uint64_t> sobra;           // y lo que se puede liberar dentro
    std::set<std::wstring> enPapelera;          // lo del historial que aun se puede recuperar
    bool equipoVisto = false, programasVistos = false;

    // El trabajo en marcha
    Trabajo trabajo = T_NADA;
    std::thread hilo;
    ULONGLONG trabajoDesde = 0;
    void enHilo(Trabajo t, std::function<void()> haz, std::function<void()> luego);
    void aparte(std::function<void()> haz, std::function<void()> luego);  // sin capa: leer cosas mientras se usa el programa
    std::vector<std::pair<std::thread, std::shared_ptr<bool>>> apartes;

    // Capas
    Capa capa = SIN_CAPA;
    std::vector<opt::Item*> porBorrar;
    std::vector<opt::Item> sueltas;             // un archivo elegido en Buscar o en el mapa
    opt::DelResult resultado;
    std::wstring resultadoTitulo;
    std::uint64_t antesLibre = 0;
    bool verErrores = false;
    RECT caja = RECT();

    // Detalle de un grupo
    int grupo = -1;                             // -2: lo que dejo un programa
    opt::Category restos;                       // lo encontrado al desinstalar
    std::wstring restosDe;
    opt::SearchOut restosOut;
    int orden = 0;
    std::vector<int> visibles;                  // las del filtro, en orden
    opt::Category* elGrupo();
    void refiltrar();

    // Mapa
    std::uint32_t carpeta = 0;
    std::vector<std::uint32_t> mayores;         // los archivos mas grandes de ahi dentro
    std::uint32_t mayoresDe = ~0u;
    void irCarpeta(std::uint32_t c);
    std::wstring nombreCarpeta(std::uint32_t c) const;
    void mapa(HDC dc, RECT m, std::uint32_t en, int nivel, std::set<int>& hay);

    // Buscar
    std::vector<opt::Hallazgo> hallazgos;
    std::size_t hallados = 0;
    std::wstring buscado;
    int bTipo = -1, bOrden = 0;
    ULONGLONG buscarEn = 0;
    bool buscando = false, otraVez = false;
    void lanzarBusqueda();

    int pOrden = 0;
    std::vector<int> programasVisibles;
    void filtrarProgramas();
    int programaEn = -1;

    int equipoEn = 0, ajustesEn = 0, alturaIndice = 0;
    std::set<std::string> haciendo;             // puntos que se estan arreglando
    std::wstring rutaDicha, rutaPorque;         // «comprueba una ruta»
    int rutaVa = 0;                             // 0 nada, 1 se puede, 2 no se puede
    int hFiltro = 0;

    double reglaDesde = 0, reglaHasta = 0;      // lo que se va a liberar, mientras crece
    ULONGLONG reglaEn = 0;

    std::wstring capturaEn, capturaVistas;
    int capturaPaso = 0;
    void pasoCaptura();

    // ---------------------------------------------------------- lis::Programa
    const wchar_t* nombre() const override { return L"Optimizalis"; }
    std::vector<lis::ItemLado> lado() const override;
    int enMenu(int seccion) const override { return seccion == S_DETALLE ? (grupo == -2 ? (int)S_PROGRAMAS : (int)S_LIMPIEZA) : seccion; }
    std::wstring nombreDe(int seccion) const override;
    int pintar(HDC dc, lis::Area a) override;
    void pintarCapa(HDC dc, RECT cliente) override;
    void ejecutar(int accion, int dato) override;
    void seccionCambiada() override;
    std::vector<lis::Comando> comandos() override;
    void crear() override;
    bool tecla(WPARAM t) override;
    bool campoTecla(int id, WPARAM t) override;
    void campoCambia(int id) override;
    bool hayMovil() const override { return true; }
    bool enMovil(lis::EnMovil& e) override;  // Telefono.cpp
    bool marca(HDC dc, RECT r) override;
    const wchar_t* letraPropia() const override { return L"Optimizalis Panel"; }
    const wchar_t* letraTitulos() const override { return L"Optimizalis Panel"; }
    void soltar(const std::vector<std::wstring>& rutas) override;
    void segundo() override;
    bool mensaje(UINT msg, WPARAM wp, LPARAM lp) override;
    void apariencia() override;
    bool cerrar() override;
    void colocacion(const WINDOWPLACEMENT& q) override;

    // --------------------------------------------------------------- acciones
    void leerPreferencias();
    void guardarPreferencias();
    void analizar();
    void terminado();                           // tras analizar: que manda en cada carpeta, lo elegido, los totales
    void elegirSeguro();
    std::uint64_t elegido() const;
    std::size_t elegidos() const;
    std::uint64_t seguro() const;               // lo que se rehace solo
    void pedirBorrar(const std::vector<opt::Item*>& v);
    void borrar();
    void tirar(const std::wstring& ruta);       // un archivo suelto, a la Papelera
    void leerEquipo();
    void leerProgramas();
    void leerHistorial();
    void desinstalar(int i, bool conDesinstalador);
    void menuDe(const std::wstring& ruta, int abrir, int sitio, int copiar, int extra, const wchar_t* extraDice, int dato);
    void abrirSitio(const std::wstring& ruta);
    void abrirArchivo(const std::wstring& ruta);
    void copiarTexto(const std::wstring& t);
    void comprobarRuta(const std::wstring& t);
    void proteger(const std::wstring& ruta);
    void cerrarCapa();
    bool ocupado() const { return trabajo != T_NADA; }
    void ponerEjemplo();                        // Ejemplo.cpp

    // --------------------------------------------------------------- pantallas
    int pintarInicio(HDC dc, lis::Area a);
    int pintarLimpieza(HDC dc, lis::Area a);
    int pintarDetalle(HDC dc, lis::Area a);
    int pintarEspacio(HDC dc, lis::Area a);
    int pintarBuscar(HDC dc, lis::Area a);
    int pintarProgramas(HDC dc, lis::Area a);
    int pintarEquipo(HDC dc, lis::Area a);
    int pintarProtegido(HDC dc, lis::Area a);
    int pintarHistorial(HDC dc, lis::Area a);
    int pintarAjustes(HDC dc, lis::Area a);
    int pintarAnalizando(HDC dc, lis::Area a, int y);
    int sinAnalizar(HDC dc, lis::Area a, int y, const std::wstring& t);
    void pie(HDC dc, RECT c);                   // lo elegido y el boton, siempre a la vista
    void capaConfirmar(HDC dc, RECT c);
    void capaTrabajando(HDC dc, RECT c);
    void capaResultado(HDC dc, RECT c);
    void capaPrograma(HDC dc, RECT c);
    RECT abrirCaja(HDC dc, RECT c, int w, int h, const std::wstring& titulo, bool conCierre = true);

    // ------------------------------------------------------------------ piezas
    int e(int px) { return lis::E(&s, px); }
    struct Pastilla { std::wstring t; bool elegida; int accion, dato; };
    struct Apartado { std::wstring nombre; const char* icono; int dato; };
    int parrafo(HDC dc, HFONT f, COLORREF c, const std::wstring& t, int x, int y, int w, int lineas);
    int altoLetra(HDC dc, HFONT f);
    int pastillas(HDC dc, int x, int y, int w, const std::vector<Pastilla>& v);
    void raya(HDC dc, int x, int y, int w);
    int campoConBoton(HDC dc, int id, const char* ico, int x, int y, int w, const std::wstring& t, int accion);
    lis::Area indice(HDC dc, lis::Area a, int y, const std::vector<Apartado>& v, int elegido, int accion);
    void marcado(HDC dc, RECT r, int estado, int accion, int dato, const std::wstring& nombre);  // 0 nada, 1 todo, 2 una parte
    int regla(HDC dc, int x, int y, int w, bool grande);                                         // el disco, medido como con una regla
    void rayado(HDC dc, RECT r, COLORREF c, int paso);                                           // lo que se va a ir
    COLORREF colorTipo(int t) const;
    COLORREF colorNivel(int nivel) const;
    bool fuera(int y, int alto) const { return y + alto < s.cuerpo.top - alto * 3 || y > s.cuerpo.bottom + alto * 3; }  // no se ve: no se pinta
    void filaArchivo(HDC dc, int x, int y, int w, int alto, int tipo, bool dir, const std::wstring& nombre, const std::wstring& donde, std::uint64_t bytes, const std::wstring& cuando, int accion, int menu, int dato);
    std::wstring haceCuanto(std::uint64_t ft) const;  // «hace 3 meses»
};

const wchar_t* nombreNivel(int n);
std::wstring tam(std::uint64_t b);
