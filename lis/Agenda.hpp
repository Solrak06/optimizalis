// Agenda.hpp - Lo que cada programa deja dicho para los demas: lo que viene, dia a dia, y una cifra de ahora.
//
// Va en un archivo pequeno, agenda.json, dentro de la carpeta «datos» del programa. Lis lo lee para juntar el dia de
// todos en una pagina; nadie mas lo toca. Con clave puesta no se deja: seria sacar fuera lo que se quiso guardar.
#pragma once

#include <string>
#include <vector>

namespace lis {

struct Cosa {
    long dia = 0;
    std::string hora, fin;     // «18:30»; vacia, a lo largo del dia
    std::string texto, sub;    // «Dentista»; «Personal»
    std::string clase;         // tarea, fecha, clase, prueba, estudio, recibo, cobro, habito
    bool hecha = false, importante = false;
};

struct Agenda {
    std::string programa;
    std::string cifra, sub;    // «Puedes gastar 80,31 € al día»; «hasta el domingo»
    long dia = 0;              // cuando se escribio: la cifra solo vale ese dia
    std::vector<Cosa> cosas;
};

const int DIAS_AGENDA = 45;    // hasta donde se mira

bool dejarAgenda(const std::string& carpeta, const Agenda& a);  // si no ha cambiado, no escribe
void quitarAgenda(const std::string& carpeta);
bool leerAgenda(const std::string& carpeta, Agenda& a);

}  // namespace lis
