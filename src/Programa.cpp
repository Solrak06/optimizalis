// Programa.cpp - Lo instalado: cuanto ocupa, cuando se uso y quitarlo entero.
#include "App.hpp"

#include <algorithm>

using namespace lis;

int App::pintarProgramas(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    int y = a.y;
    std::uint64_t suma = 0;
    int dormidos = 0;
    for (const opt::Programa& q : programas) suma += q.bytes, dormidos += q.usado && opt::daysSince(q.usado) > 180;
    y += cabecera(&s, dc, a, L"Programas", programas.empty() ? L"Leyendo lo que hay instalado…" : opt::cuantos(programas.size(), L"instalado", L"instalados") + L", " + tam(suma) + (dormidos ? L". " + std::to_wstring(dormidos) + (dormidos == 1 ? L" no lo abres" : L" no los abres") + L" desde hace más de medio año" : L""));
    if (programas.empty()) return y;
    y += campoConBoton(dc, C_PROGRAMA, "search", a.x, y, a.w, L"", 0) + e(12);
    y = pastillas(dc, a.x, y, a.w, {{L"Lo que más ocupa", pOrden == 0, A_P_ORDEN, 0}, {L"Sin usar", pOrden == 1, A_P_ORDEN, 1}, {L"Por nombre", pOrden == 2, A_P_ORDEN, 2}}) + e(14);
    rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
    const int hn = altoLetra(dc, s.f.negrita), hp = altoLetra(dc, s.f.peque), fila = std::max(e(60), hn + hp + e(20));
    std::uint64_t mayor = 1;
    for (const opt::Programa& q : programas) mayor = std::max(mayor, q.bytes);
    const bool ancho = a.w > e(760);
    for (int i : programasVisibles) {
        if (fuera(y, fila)) { y += fila; continue; }
        const opt::Programa& q = programas[(std::size_t)i];
        if (encima(&s, A_DESINSTALAR, i) || encima(&s, A_MENU_PROGRAMA, i)) rellenar(dc, rect(a.x - e(8), y, a.w + e(16), fila), mezcla(tm.fondo, tm.texto, 0.04));
        // La inicial en un cuadro: los iconos de cada uno serian un mercadillo
        const RECT m = rect(a.x, y + (fila - e(36)) / 2, e(36), e(36));
        redondeado(dc, m, e(8), mezcla(tm.fondo, tm.texto, 0.09));
        { accesible::Callado c; texto(dc, s.f.negrita, tm.textoSuave, opt::upper(q.u.name.substr(0, 1)), m, DT_CENTER | DT_VCENTER | DT_SINGLELINE); }
        const int xt = a.x + e(50), xr = a.x + a.w - e(44), wt = (ancho ? xr - e(330) : xr - e(110)) - xt, ty = y + (fila - hn - hp) / 2;
        texto(dc, s.f.negrita, tm.texto, q.u.name, rect(xt, ty, wt, hn), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s.f.peque, tm.textoSuave, q.u.publisher + (q.u.publisher.empty() || q.u.version.empty() ? L"" : L", ") + q.u.version, rect(xt, ty + hn, wt, hp), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (ancho) texto(dc, s.f.peque, q.usado && opt::daysSince(q.usado) > 180 ? tm.medio : tm.textoSuave, q.usado ? L"Abierto " + haceCuanto(q.usado) : L"No consta cuándo", rect(xr - e(320), y, e(190), fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s.f.texto, q.bytes ? tm.texto : tm.textoSuave, q.bytes ? tam(q.bytes) : L"No lo dice", rect(xr - e(116), y, e(110), fila - e(8)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        if (q.bytes) {
            const int wl = std::max(e(2), (int)(e(110) * (double)q.bytes / (double)mayor * crecer(&s)));
            rellenar(dc, rect(xr - e(6) - wl, y + fila / 2 + hn / 2 + e(1), wl, e(3)), mezcla(tm.fondo, tm.textoSuave, 0.6));
        }
        accesible::describir(accesible::BOTON, L"Desinstalar " + q.u.name + (q.bytes ? L", " + tam(q.bytes) : L""));
        zona(&s, rect(a.x, y, a.w - e(44), fila), A_DESINSTALAR, i);
        botonSolo(&s, dc, rect(a.x + a.w - e(38), y + (fila - e(36)) / 2, e(36), e(36)), "ellipsis", L"Más opciones para " + q.u.name, A_MENU_PROGRAMA, i);
        y += fila;
        raya(dc, a.x, y - 1, a.w);
    }
    if (programasVisibles.empty()) y += parrafo(dc, s.f.texto, tm.textoSuave, L"Ninguno con ese nombre.", a.x, y + e(16), a.w, 1) + e(16);
    return y;
}
