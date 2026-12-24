// Indice.hpp - Una sola pasada por los discos y todo sale de ella: el mapa, la busqueda, los grandes, los repetidos…
#pragma once

#include "Base.hpp"

#include <unordered_map>

namespace opt {
enum Tipo { T_OTRO, T_VIDEO, T_IMAGEN, T_AUDIO, T_DOCUMENTO, T_COMPRIMIDO, T_INSTALADOR, T_PROGRAMA, T_CODIGO, T_DISCO, N_TIPOS };
const wchar_t* nombreTipo(int t);  // «Vídeos»
int tipoDe(const wstring& extension);

enum Marca { M_NUBE = 1, M_OCULTO = 2, M_ENLACE = 4, M_SIN_ACCESO = 8, M_LIBERA = 16 };  // LIBERA: el analisis propone borrarla

struct Carpeta {
    std::uint32_t padre = 0, nombre = 0, hijo = 0, hermano = 0, primero = 0, cuantos = 0;
    std::uint64_t bytes = 0;         // con todo lo de dentro
    std::uint32_t archivos = 0, fecha = 0;
    std::uint16_t marcas = 0;
};
struct Archivo {
    std::uint32_t carpeta = 0, nombre = 0;
    std::uint64_t bytes = 0;
    std::uint32_t fecha = 0;         // segundos desde 1970
    std::uint8_t tipo = 0, marcas = 0;
};
struct Hallazgo { bool dir; std::uint32_t cual; int puntos; std::uint64_t bytes; std::uint32_t fecha; };

struct Consulta {
    std::vector<std::string> con, sin;    // sin tildes y en minusculas
    std::vector<std::string> extensiones; // «zip»
    std::string en, enOtro;               // que la carpeta contenga esto (enOtro: el nombre de verdad de «Descargas»)
    std::uint64_t desde = 0, hasta = 0;   // bytes; hasta 0 = sin tope
    std::uint32_t antes = 0, despues = 0; // fechas
    int tipo = -1;
    bool soloCarpetas = false, vacia = true;
    int orden = 0;                        // 0 lo que mas se parece, 1 tamaño, 2 fecha
};
// «informe >10mb tipo:documento en:descargas viejo:6m -copia *.pdf»
Consulta leerConsulta(const wstring& t);

class Indice {
public:
    void vaciar();
    bool hacer(const WVec& unidades);                   // false si se ha parado
    bool hay() const { return dirs.size() > 1; }
    wstring ruta(std::uint32_t carpeta) const;
    wstring rutaArchivo(std::uint32_t archivo) const;
    wstring nombre(std::uint32_t en) const;             // de su posicion en `nombres`
    std::uint32_t buscarCarpeta(const wstring& ruta) const;  // 0 si no esta
    std::vector<std::uint32_t> hijas(std::uint32_t carpeta) const;  // de mayor a menor
    SizeInfo medir(std::uint32_t carpeta, Modo m) const;
    void quitar(const wstring& ruta);                   // ya no esta: se descuenta de las que la contienen
    std::vector<Hallazgo> buscar(const Consulta& c, std::size_t maximo, std::size_t* total = nullptr) const;
    void marcar(const wstring& ruta);                   // M_LIBERA

    std::vector<Carpeta> dirs;    // la 0 es la raiz de todo: sus hijas son las unidades
    std::vector<Archivo> files;
    std::string nombres;          // uno detras de otro, en UTF-8 y acabados en 0
    std::uint64_t porTipo[N_TIPOS] = {};
    std::uint64_t cuando = 0;

private:
    std::uint32_t hija(std::uint32_t c, const std::string& nombre_) const;
    mutable std::unordered_map<std::uint32_t, std::unordered_map<std::string, std::uint32_t>> tablas_;
    mutable std::mutex mxTablas_;
};
extern Indice I;
}  // namespace opt
