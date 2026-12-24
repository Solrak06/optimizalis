// Puesta.hpp - Puesta a punto: que frena el ordenador, que se puede hacer y como se deshace.
#pragma once

#include "Base.hpp"

namespace opt {
struct Arranque {  // un programa que se abre al encender
    wstring nombre, orden, exe, empresa, donde;
    bool activo = true, existe = true;
    wstring fijo;   // por que no se puede apagar aqui; vacio = si se puede
    std::uint64_t memoria = 0;  // la que usa ahora
    HKEY hive = nullptr;
    wstring clave, valor;       // donde apunta Windows si esta apagado
};
std::vector<Arranque> arranques();
// Lo mismo que hace el Administrador de tareas: se apunta como apagado y no se borra nada. Se puede volver a encender
bool ponerArranque(const Arranque& a, bool activo, wstring& error);
bool esDeSeguridad(const wstring& nombre, const wstring& exe, const wstring& empresa);

enum Nota { BIEN, MEJORABLE, ATENCION, DATO };
struct Punto {
    std::string id, icono;
    wstring titulo, estado, porque;
    int nota = BIEN;
    wstring boton;     // lo que hace; vacio = nada que hacer
    bool admin = false;
};
std::vector<Punto> puntos();
bool hacerPunto(const std::string& id, wstring& dicho);  // `dicho`: lo que ha pasado, o por que no

struct Proceso { wstring nombre, exe; int cuantos = 0; std::uint64_t bytes = 0; };
std::vector<Proceso> procesos();  // agrupados por programa, de mas a menos memoria
struct Memoria { std::uint64_t total = 0, libre = 0; };
Memoria memoria();
std::vector<DriveInfo> drives();
wstring nombreDeExe(const wstring& exe, wstring* empresa = nullptr);  // «Discord», de sus propiedades
}  // namespace opt
