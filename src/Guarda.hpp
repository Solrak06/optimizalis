// Guarda.hpp - Quien decide si algo se puede borrar. Por defecto, no.
//
// Cada modo tiene su lista de sitios permitidos y todo lo demas se deniega. Se mira dos veces: al analizar y otra
// vez justo antes de borrar, y siempre sobre la ruta escrita y sobre la ruta a la que Windows llega de verdad.
#pragma once

#include "Base.hpp"

#include <map>
#include <set>

namespace opt {
class Guarda {
public:
    void init();                        // con las rutas de P
    void ponerAlDia();                  // que programas hay instalados y cuales estan abiertos ahora
    void cache(const wstring& dir);     // una cache conocida: dentro se puede borrar en modo CACHE
    wstring revisar(const wstring& ruta, Modo m, DWORD atributos = INVALID_FILE_ATTRIBUTES);  // "" = se puede; si no, por que no (los atributos, si ya se saben)
    void tuyas(const WVec& dirs);       // las que ha protegido la persona: ni ellas, ni lo de dentro, ni lo que las contiene
    void quitando(const WVec& dirs);    // las carpetas del programa que se esta desinstalando
    void resto(const wstring& ruta);    // algo que lleva el nombre de ese programa: puede tener datos dentro
    void vivo(const wstring& exe, const wstring& nombre);             // (pruebas) como si estuviera abierto
    void instalado(const wstring& dir, const wstring& nombre);        // (pruebas) como si estuviera instalado
    bool dePrograma(const wstring& carpeta);                          // un juego o programa: sus archivos van juntos
    std::vector<std::pair<wstring, wstring>> zonas() const;           // para enseñarlas: que se protege y por que

private:
    wstring mirar(const wstring& n, const wstring& ruta, Modo m, DWORD atributos = INVALID_FILE_ATTRIBUTES);
    bool enCache(const wstring& n);
    wstring raizDePrograma(const wstring& dir) const;
    WVec esenciales, zonasDuras, permitidas, arboles, propias, quitar;
    std::set<wstring> sueltos, lanzadas;
    std::map<wstring, wstring> abiertos, puestos;  // exe -> programa; carpeta -> programa
    std::map<wstring, wstring> siempreAbiertos, siemprePuestos;  // los de las pruebas
    WVec suyos;
    std::map<wstring, bool> sonPrograma;
    std::mutex mx;
};
extern Guarda G;

bool vendorProtected(const wstring& firstLower);
wstring noEsDesecho(const wstring& dir);  // "" si dentro solo hay registros y caches; si no, que hay
bool conGit(const wstring& dir, int hondo = 0);
wstring queHayDentro(const wstring& dir, bool soloProgramas = false);  // datos, programas o algo de estos dias; "" = nada que valga

// Proyectos: que es esta carpeta y si de verdad se puede rehacer. "" = no se toca
wstring projectKind(const wstring& dir, const wstring& nombreMinusculas);
bool enRepositorio(const wstring& dir);  // Git guarda archivos de dentro: no es algo que se genere solo

// Registro: solo se borran claves y valores con estas formas; todo lo demas, no
wstring revisarRegistro(HKEY hive, const wstring& sub, const wstring& valor, bool esValor);
bool regNameProtected(const wstring& l);
}  // namespace opt
