// Agenda.cpp - Lo que cada programa deja dicho para los demas.
#include "Agenda.hpp"
#include "Fecha.hpp"
#include "Json.hpp"
#include "Lis.hpp"
#include "Rutas.hpp"

#include <cstdio>

namespace lis {

static std::string donde(const std::string& carpeta) { return rutas::unir(carpeta, "agenda.json"); }

static bool leer(const std::string& ruta, std::string& t) {
    FILE* f = _wfopen(gui::aW(ruta).c_str(), L"rb");
    if (!f) return false;
    t.clear();
    char b[16384];
    std::size_t n;
    while (t.size() < 4000000 && (n = std::fread(b, 1, sizeof(b), f)) > 0) t.append(b, n);
    std::fclose(f);
    return true;
}

static std::string fechaDe(long n) { return desdeNumero(n).aTexto(); }
static long numeroDe(const js::Valor& v) {
    Fecha f;
    return Fecha::desdeTexto(v.comoCadena(), f) ? f.numeroDeDia() : 0;
}

bool dejarAgenda(const std::string& carpeta, const Agenda& a) {
    js::Valor o = js::Valor::objeto(), v = js::Valor::array();
    o["programa"] = a.programa;
    o["dia"] = fechaDe(a.dia);
    if (!a.cifra.empty()) o["cifra"] = a.cifra;
    if (!a.sub.empty()) o["sub"] = a.sub;
    for (const Cosa& c : a.cosas) {
        js::Valor q = js::Valor::objeto();
        q["dia"] = fechaDe(c.dia);
        if (!c.hora.empty()) q["hora"] = c.hora;
        if (!c.fin.empty()) q["fin"] = c.fin;
        q["texto"] = c.texto;
        if (!c.sub.empty()) q["sub"] = c.sub;
        q["clase"] = c.clase;
        if (c.hecha) q["hecha"] = true;
        if (c.importante) q["importante"] = true;
        v.agregar(q);
    }
    o["cosas"] = v;
    const std::string t = o.volcar(1), ruta = donde(carpeta);
    std::string habia;
    if (leer(ruta, habia) && habia == t) return true;
    rutas::crearDirectorios(carpeta);
    FILE* f = _wfopen(gui::aW(ruta + ".nuevo").c_str(), L"wb");
    if (!f) return false;
    const bool escrito = std::fwrite(t.data(), 1, t.size(), f) == t.size(), cerrado = std::fclose(f) == 0;
    return escrito && cerrado && rutas::renombrarSobrescribiendo(ruta + ".nuevo", ruta);
}

void quitarAgenda(const std::string& carpeta) {
    if (rutas::existe(donde(carpeta))) rutas::borrar(donde(carpeta));
}

bool leerAgenda(const std::string& carpeta, Agenda& a) {
    std::string t, error;
    js::Valor o;
    if (!leer(donde(carpeta), t) || !js::Valor::parsear(t, o, error) || !o.esObjeto()) return false;
    a = Agenda();
    a.programa = o["programa"].comoCadena();
    a.dia = numeroDe(o["dia"]);
    a.cifra = o["cifra"].comoCadena();
    a.sub = o["sub"].comoCadena();
    const js::Valor& v = o["cosas"];
    for (std::size_t i = 0; i < v.tam() && i < 5000; ++i) {
        Cosa c;
        c.dia = numeroDe(v[i]["dia"]);
        c.hora = v[i]["hora"].comoCadena();
        c.fin = v[i]["fin"].comoCadena();
        c.texto = v[i]["texto"].comoCadena();
        c.sub = v[i]["sub"].comoCadena();
        c.clase = v[i]["clase"].comoCadena();
        c.hecha = v[i]["hecha"].comoBool();
        c.importante = v[i]["importante"].comoBool();
        if (c.dia && !c.texto.empty()) a.cosas.push_back(c);
    }
    return true;
}

}  // namespace lis
