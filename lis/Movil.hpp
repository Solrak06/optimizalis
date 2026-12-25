// Movil.hpp - El programa en el movil: un QR que abre en el telefono una version sencilla de lo que hay aqui.
//
// No hay nube ni cuenta. El ordenador sirve la pagina solo a su red de casa, mientras se deje encendido, y cada vez
// con una clave nueva que viaja dentro del QR (detras de «#»: no sale en la direccion que pide el navegador). La
// pagina no lleva datos; los pide con la clave. Se apaga al cerrar el programa o tras una hora sin usarse.
//
// Un programa solo dice que ofrece: hayMovil() y enMovil() (Lis.hpp), con su JavaScript y quien contesta.
#pragma once

#include "Json.hpp"
#include "Lis.hpp"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace lis {

struct Pedido {
    std::string que;                               // lo que va detras de /api/
    std::map<std::string, std::string> con;        // lo de detras de «?»
    js::Valor datos;                               // lo que manda, si es JSON
    std::string cuerpo;                            // o tal cual, si es una foto
    std::string dato(const std::string& k) const {  // de un sitio o de otro
        const auto i = con.find(k);
        return i != con.end() ? i->second : datos[k].comoCadena();
    }
};

struct EnMovil {
    std::wstring para;                             // «Estudia y sube tus apuntes»: lo que se lee junto al QR
    std::string color = "#5b9dff";                 // el suyo
    int letra = 0;                                 // recurso de la letra de su nombre
    std::string js;                                // la pagina: llama a app({...})
    std::vector<std::string> iconos;               // los que usa, de Iconos.cpp
    // Contesta en el hilo de la ventana. Con «error» en lo devuelto, el movil lo ensena.
    std::function<js::Valor(const Pedido&)> atender;
    // Lo que tarda, en un hilo aparte y sin tocar la ventana. false: que lo atienda la de arriba
    std::function<bool(const Pedido&, js::Valor&)> aparte;
    // Una imagen: su ruta en el disco. Vacia: no hay
    std::function<std::wstring(const Pedido&)> imagen;
};

js::Valor errorMovil(const std::string& t);

namespace movil {
void abrir(Estado* s);                             // enciende si hace falta y ensena el QR
void apagar();
bool encendido();
std::string direccion();                           // con su clave
// Un QR de nivel M, por filas (true = negro). Vacio si no cabe (mas de 106 letras)
std::vector<std::vector<bool> > qr(const std::string& t);
// Varias fotos JPEG en un PDF, una por pagina
bool pdfDeFotos(const std::vector<std::string>& fotos, const std::wstring& destino);
bool esJpeg(const std::string& b, int& ancho, int& alto);
bool escribirArchivo(const std::wstring& ruta, const std::string& b);  // no pisa: false si ya existe
}  // namespace movil

}  // namespace lis
