// Accesible.hpp - Las ventanas dibujadas a mano, legibles para el Narrador, NVDA y compania.
//
// Windows solo ve un rectangulo: los botones, las listas y las cifras los pinta el programa. Mientras se
// pinta, las piezas del kit (texto, zona, chip...) van dejando aqui lo que dibujan; al acabar, cada zona
// pulsable queda con el nombre que forman los textos que tiene dentro y lo demas, como texto que se lee.
// Se sirve por MSAA (IAccessible), que Windows traduce solo a UI Automation.
#pragma once

#include "Gui.hpp"

#include <string>

namespace accesible {

enum Rol { BOTON, CASILLA, OPCION, SECCION, MENU, DESLIZADOR, CELDA, TEXTO, NADA };

// Lo que las ventanas reciben cuando el lector pulsa o enfoca algo: wParam = accion, lParam = dato.
const UINT WM_PULSAR = WM_APP + 77;
const UINT WM_ENFOCAR = WM_APP + 78;

// ------------------------------------------------------------ mientras se pinta
void empezar(HWND h);
void texto(const RECT& r, const std::wstring& t);
void zona(const RECT& r, int accion, int dato, bool primera);
void pista(const RECT& r, const std::wstring& t);
// Como es la siguiente zona: su papel, su nombre (si no sirven los textos de dentro), si esta elegida o
// marcada y su valor.
void describir(Rol rol, const std::wstring& nombre = L"", bool marcado = false, const std::wstring& valor = L"");
void acabar(HWND h);
// Lo que se dibuje mientras exista no se lee: adornos, o cifras que se dicen de una vez con texto().
struct Callado {
    Callado();
    ~Callado();
};

// ------------------------------------------------------------------- ventana
bool mismaFila(const RECT& a, const RECT& b);        // para ordenar lo que esta en linea de izquierda a derecha
// WM_GETOBJECT y WM_NCDESTROY. true si `r` es la respuesta.
bool mensaje(HWND h, UINT msg, WPARAM wp, LPARAM lp, LRESULT& r);
void foco(HWND h, int accion, int dato);             // accion 0 = ninguna
void decir(HWND h, const std::wstring& t);           // el lector lo dice sin mover el foco
void nombrar(HWND control, const std::wstring& t);   // nombre de un control de Windows sin etiqueta

}  // namespace accesible
