// Borrado.hpp - Borrar, mandar a la Papelera y recuperar.
#pragma once

#include "Base.hpp"

namespace opt {
DelResult runDelete(std::vector<Item*>& sel);
void pruneCat(Category& c);
void sortCat(Category& c);

// Lo que hay en la Papelera de Windows: que era, donde estaba y cuando se tiro
struct Tirado { wstring ficha, contenido, original; std::uint64_t bytes = 0, cuando = 0; bool carpeta = false; };
std::vector<Tirado> papelera();
bool recuperar(const wstring& original, wstring& error);        // vuelve a su sitio, si esta libre
bool recuperarCopia(const wstring& archivo, wstring& error);    // una clave (.reg) o una tarea (.xml)
bool mismoContenido(const wstring& a, const wstring& b);        // byte a byte, y que no sean el mismo archivo

// Como se manda algo a la Papelera. Una prueba pone la suya
bool enPapeleraDeWindows(const wstring& p, wstring& error);  // la de verdad; lo que no cabe no se toca
extern std::function<bool(const wstring&, wstring&)> aLaPapelera;
}  // namespace opt
