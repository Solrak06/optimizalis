// Programas.hpp - Los programas instalados, cuando se usaron, quitarlos bien y lo que dejan.
#pragma once

#include "Base.hpp"

namespace opt {
struct SearchReq { wstring term; bool hasProg = false; Uninst prog; bool runUninstaller = false; };
struct SearchOut {
    bool truncated = false, preselect = false;
    int uninst = 0;  // 0 no se lanzo, 1 desinstalado, 2 sigue instalado, 3 no se pudo abrir, 4 cancelado
    wstring uninstErr;
    WVec terms;
};
Category searchProgram(const SearchReq& req, SearchOut& out);
bool validTerm(const wstring& term, wstring& why);
bool deleteTask(Item& it, DelResult& r);
bool appZone(const wstring& n);
wstring lnkTarget(const wstring& path);  // adonde lleva un acceso directo (con COM ya iniciado)
void scanLeftovers(Category& c);
void scanBrokenShortcuts(Category& c);

struct Programa {
    Uninst u;
    std::uint64_t bytes = 0, usado = 0;  // usado: la ultima vez que se abrio, si Windows lo sabe
    int veces = 0;
    bool medido = false;  // bytes sale del disco y no de lo que dijo al instalarse
};
std::vector<Programa> programas();  // los que se pueden quitar, de mayor a menor
}  // namespace opt
