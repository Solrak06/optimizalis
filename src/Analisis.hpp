// Analisis.hpp - Que se puede liberar y por que.
#pragma once

#include "Base.hpp"

namespace opt {
// Una vuelta entera: el indice de los discos y, de ahi, cada grupo de cosas que sobran
std::vector<Category> scanAll();
bool actualizacionPendiente();  // Windows espera un reinicio: sus descargas no se tocan

void setSteps(const WVec& names);
void stepBegin(std::size_t i);
void stepEnd(std::size_t i, std::uint64_t count, std::uint64_t size);

// Si la Guarda dice que no, no se añade (o se añade bloqueado, con `showBlocked`)
Item* addPathItem(Category& c, const wstring& p, const wstring& note, Modo m, bool showBlocked = false, int minAgeDays = 0, const WIN32_FIND_DATAW* fd = nullptr);
void medir(const wstring& p, SizeInfo& si, Modo m);  // por el indice si esta, y si no recorriendola

struct ZonaCache { wstring ruta, nota; };
std::vector<ZonaCache> cachesDeChromium();  // las reconoce por dentro, no por el nombre del programa
}  // namespace opt
