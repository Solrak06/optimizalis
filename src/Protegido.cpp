// Protegido.cpp - Que no se toca y como comprobarlo, y el historial con lo que se puede recuperar.
#include "App.hpp"

#include <algorithm>

using namespace lis;

int App::pintarProtegido(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    int y = a.y;
    y += cabecera(&s, dc, a, L"Protegido", L"Todo está prohibido salvo lo que se sabe seguro que sobra");
    y += campoConBoton(dc, C_RUTA, "shield", a.x, y, a.w, L"¿Se podría borrar?", A_COMPROBAR) + e(10);
    if (rutaDicha.empty()) y += parrafo(dc, s.f.peque, tm.textoSuave, L"Escribe una ruta, o suelta aquí un archivo o una carpeta. Es solo una pregunta: no se borra nada.", a.x, y, a.w, 2) + e(24);
    else {
        const bool no = rutaVa == 2;
        const COLORREF c = no ? tm.ok : rutaVa ? tm.medio : tm.textoSuave;
        const int hn = altoLetra(dc, s.f.subtitulo), wt = a.w - e(84), hd = std::min(altoTexto(dc, s.f.texto, rutaPorque, wt), 3 * altoLetra(dc, s.f.texto)), hp = altoLetra(dc, s.f.peque);
        const RECT r = rect(a.x, y, a.w, hn + hd + hp + e(38));
        redondeado(dc, r, e(12), mezcla(tm.fondo, c, tm.oscuro ? 0.14 : 0.09));
        icono(&s, dc, no ? "lock" : rutaVa ? "lock-open" : "circle-help", r.left + e(36), (r.top + r.bottom) / 2, e(28), c);
        int yy = r.top + e(16);
        yy += parrafo(dc, s.f.subtitulo, tm.texto, no ? L"No, está protegido" : rutaVa ? L"Sí, si tú lo pides" : L"No lo encuentro", r.left + e(68), yy, wt, 1);
        yy += parrafo(dc, s.f.texto, tm.texto, rutaPorque, r.left + e(68), yy, wt, 3) + e(4);
        texto(dc, s.f.peque, tm.textoSuave, rutaDicha, rect(r.left + e(68), yy, wt, hp), DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        y = r.bottom + e(28);
    }
    const auto cabeza = [&](const std::wstring& t, int accion, const std::wstring& b) {
        const int h = altoLetra(dc, s.f.subtitulo);
        texto(dc, s.f.subtitulo, tm.texto, t, rect(a.x, y, a.w, h), DT_LEFT | DT_SINGLELINE);
        if (accion) enlace(&s, dc, a.x + a.w, y + (h - e(28)) / 2, b, accion, 0);
        y += h + e(8);
        rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
        ++y;
    };
    cabeza(L"Tus carpetas intocables", A_PROTEGER_CARPETA, L"Añadir una");
    for (std::size_t i = 0; i < p.protegidas.size(); ++i) {
        const int fila = e(50);
        icono(&s, dc, "folder", a.x + e(12), y + fila / 2, e(20), tm.acento);
        texto(dc, s.f.texto, tm.texto, p.protegidas[i], rect(a.x + e(38), y, a.w - e(90), fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        botonSolo(&s, dc, rect(a.x + a.w - e(38), y + (fila - e(36)) / 2, e(36), e(36)), "x", L"Dejar de proteger " + opt::nameOf(p.protegidas[i]), A_DESPROTEGER, (int)i);
        y += fila;
        raya(dc, a.x, y, a.w);
    }
    if (p.protegidas.empty()) y += parrafo(dc, s.f.texto, tm.textoSuave, L"Añade las que no quieras ver nunca en un análisis: ni ellas ni nada de lo que tienen dentro se podrá borrar.", a.x, y + e(12), a.w, 3) + e(12);
    y += e(32);
    cabeza(L"Lo que no se borra nunca", 0, L"");
    const struct { const char* i; const wchar_t *t, *d; } N[] = {
        {"shield", L"Windows", L"El sistema, sus controladores, el arranque, la recuperación, los puntos de restauración y el registro esencial."},
        {"images", L"Fotos, vídeos y música", L"En cualquier carpeta. Si están dentro de un temporal, se va lo demás y ellos se quedan."},
        {"key-round", L"Claves y correo", L"Contraseñas, sesiones, certificados, carteras, buzones de correo, y las claves de Git, AWS, Docker y similares."},
        {"app-window", L"Programas y juegos", L"Todo lo que está instalado, tiene un acceso directo o se puede llamar desde la terminal. Dos archivos iguales de un juego hacen falta los dos."},
        {"activity", L"Lo que está en marcha", L"Antes de borrar se mira qué programas, servicios y controladores están abiertos en ese momento."},
        {"git-branch", L"Tu trabajo", L"Un node_modules solo sale si se puede rehacer con un comando y ningún otro programa lo usa. Lo que esté en Git se queda, también en Temp."},
        {"database", L"Partidas, ajustes y datos", L"Un resto solo sale si dentro no hay más que registros y cachés. Las partidas de los juegos portátiles se quedan."},
        {"archive", L"Copias de seguridad", L"No se proponen aunque ocupen mucho. Si quieres quitar una, búscala tú."},
        {"users", L"Lo de otras personas", L"Las carpetas de las demás cuentas de este ordenador ni se miran."}};
    const int col = a.w >= e(820) ? 2 : 1, hueco = e(40), w = (a.w - (col - 1) * hueco) / col;
    int ys[2] = {y, y};
    for (int i = 0; i < 8; ++i) {
        const int k = i % col, x = a.x + k * (w + hueco);
        int& yy = ys[k];
        yy += e(16);
        icono(&s, dc, N[i].i, x + e(12), yy + e(11), e(20), tm.acento);
        yy += parrafo(dc, s.f.negrita, tm.texto, N[i].t, x + e(38), yy, w - e(38), 1);
        yy += parrafo(dc, s.f.peque, tm.textoSuave, N[i].d, x + e(38), yy, w - e(38), 4) + e(16);
        if (k == col - 1) { const int m = std::max(ys[0], ys[col - 1]); ys[0] = ys[1] = m; for (int c = 0; c < col; ++c) raya(dc, a.x + c * (w + hueco), m, w); }
    }
    y = std::max(ys[0], ys[1]) + e(24);
    y += parrafo(dc, s.f.peque, tm.textoSuave, L"Cada ruta se comprueba dos veces: al analizar y otra vez justo antes de borrar. Y se comprueba también adónde lleva de verdad, por si es un enlace.", a.x, y, std::min(a.w, e(760)), 3);
    return y;
}

// ---------------------------------------------------------------- historial
int App::pintarHistorial(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    int y = a.y;
    const int wb = anchoBoton(&s, dc, L"Abrir el registro");
    y += cabecera(&s, dc, a, L"Historial", total.cleanups ? L"Todo lo que se ha quitado, con su fecha" : L"Aquí queda apuntado todo lo que se quita", wb + e(12));
    boton(&s, dc, rect(a.x + a.w - wb, a.y + e(4), wb, e(38)), L"Abrir el registro", A_VER_REGISTRO, 0, FANTASMA);
    if (historial.empty()) return vacio(&s, dc, a.x, y, a.w, L"Todavía no se ha quitado nada", L"Cuando liberes espacio verás aquí cada cosa, y un botón para recuperar lo que siga en la Papelera.");
    if (!total.meses.empty()) {
        // Los ultimos doce meses, tambien los vacios
        SYSTEMTIME t;
        GetLocalTime(&t);
        const int ahora = t.wYear * 12 + t.wMonth - 1;
        std::uint64_t v[12] = {}, mayor = 1;
        for (const auto& q : total.meses) {
            const int m = _wtoi(q.first.substr(0, 4).c_str()) * 12 + _wtoi(q.first.substr(5, 2).c_str()) - 1, k = 11 - (ahora - m);
            if (k >= 0 && k < 12) v[k] += q.second, mayor = std::max(mayor, v[k]);
        }
        const int hc = altoLetra(dc, s.f.cifra), hp = altoLetra(dc, s.f.peque), hm = altoLetra(dc, s.f.mini);
        const bool lado_ = a.w > e(700);
        const int wc = lado_ ? e(250) : a.w, xg = lado_ ? a.x + wc : a.x, wg = lado_ ? a.w - wc : a.w, alto = e(110);
        parrafo(dc, s.f.cifra, tm.texto, tam(total.freed), a.x, y + (lado_ ? e(30) : 0), wc, 1);
        parrafo(dc, s.f.peque, tm.textoSuave, L"liberados en " + opt::cuantos(total.cleanups, L"limpieza", L"limpiezas"), a.x, y + (lado_ ? e(30) : 0) + hc, wc, 1);
        if (!lado_) y += hc + hp + e(16);
        static const wchar_t* M[] = {L"ene", L"feb", L"mar", L"abr", L"may", L"jun", L"jul", L"ago", L"sep", L"oct", L"nov", L"dic"};
        const int paso = wg / 12;
        for (int i = 0; i < 12; ++i) {
            const int h = v[i] ? std::max(e(3), (int)((alto - e(22)) * (double)v[i] / (double)mayor * crecer(&s))) : 0, x = xg + i * paso;
            if (h) rellenar(dc, rect(x + e(4), y + alto - h, paso - e(8), h), i == 11 ? tm.acento : mezcla(tm.fondo, tm.acento, 0.55));
            if (v[i] && v[i] == mayor) texto(dc, s.f.mini, tm.textoSuave, tam(v[i]), rect(x - e(20), y + alto - h - hm - e(3), paso + e(40), hm), DT_CENTER | DT_SINGLELINE);
            texto(dc, s.f.mini, tm.textoSuave, M[((ahora - 11 + i) % 12 + 12) % 12], rect(x, y + alto + e(6), paso, hm), DT_CENTER | DT_SINGLELINE);
            if (v[i]) anadirPista(&s, rect(x, y, paso, alto), tam(v[i]));
        }
        rellenar(dc, rect(xg, y + alto, wg, 1), mezcla(tm.fondo, tm.texto, 0.4));
        y += alto + hm + e(34);
    }
    y = pastillas(dc, a.x, y, a.w, {{L"Todo", hFiltro == 0, A_H_FILTRO, 0}, {L"Se puede recuperar", hFiltro == 1, A_H_FILTRO, 1}, {L"Lo que no se tocó", hFiltro == 2, A_H_FILTRO, 2}}) + e(16);
    const int hn = altoLetra(dc, s.f.texto), hp = altoLetra(dc, s.f.peque), fila = std::max(e(54), hn + hp + e(14));
    std::wstring dia;
    int salen = 0;
    for (std::size_t i = 0; i < historial.size() && salen < 600; ++i) {
        const opt::LogEntry& q = historial[i];
        const bool vuelve = !q.copia.empty() || (q.action == L"PAPELERA" && enPapelera.count(opt::norm(q.path)));
        if ((hFiltro == 1 && !vuelve) || (hFiltro == 2 && q.action != L"PROTEGIDO") || (hFiltro != 2 && q.action == L"PROTEGIDO")) continue;
        ++salen;
        const std::wstring d = q.when.substr(0, 10);
        if (d != dia) {
            dia = d;
            y += e(14);
            Fecha f;
            const std::wstring n = Fecha::desdeTexto(gui::aUtf8(d), f) ? mayuscula(diaLargo(f)) + L" de " + std::to_wstring(f.anio) : d;
            if (!fuera(y, e(60))) texto(dc, s.f.negrita, tm.texto, n, rect(a.x, y, a.w, hn), DT_LEFT | DT_SINGLELINE);
            y += hn + e(8);
            rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
        }
        if (fuera(y, fila)) { y += fila; continue; }
        const bool resumen = q.action == L"RESUMEN", ruta = q.path.size() > 3 && q.path[1] == L':';
        const char* ico = resumen ? "check" : q.action == L"PAPELERA" ? "trash-2" : q.action == L"PROTEGIDO" ? "lock" : q.action == L"ARRANQUE" ? "power" : q.action == L"PUESTA" ? "sliders-horizontal" : q.action == L"RECUPERADO" ? "undo-2" : q.copia.empty() ? "eraser" : "database";
        const std::wstring que = resumen ? L"Limpieza terminada" : q.action == L"PAPELERA" ? L"A la Papelera" : q.action == L"PROTEGIDO" ? L"No se tocó" : q.action == L"ELIMINADO" ? L"Borrado" : q.action == L"REINICIO" ? L"Se va al reiniciar" : q.action == L"PARCIAL" ? L"Borrado en parte"
                                 : q.action == L"RECUPERADO" ? L"Recuperado" : q.action == L"ARRANQUE" ? L"Arranque" : q.action == L"PUESTA" ? L"Puesta a punto" : mayuscula(opt::lower(q.action));
        const int ty = y + (fila - hn - hp) / 2, wv = vuelve ? anchoBoton(&s, dc, L"Recuperar") : 0, wt = a.w - e(38) - e(120) - (wv ? wv + e(12) : 0);
        icono(&s, dc, ico, a.x + e(12), y + fila / 2, e(18), resumen ? tm.acento : tm.textoSuave);
        texto(dc, resumen ? s.f.negrita : s.f.texto, tm.texto, resumen ? q.path : ruta ? opt::nameOf(q.path) : q.path, rect(a.x + e(38), ty, wt, hn), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s.f.peque, tm.textoSuave, q.when.substr(11, 5) + L"  " + que + (ruta && !resumen ? L"  " + opt::parentOf(q.path) : L""), rect(a.x + e(38), ty + hn, wt, hp), DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        texto(dc, s.f.texto, tm.texto, q.size, rect(a.x + a.w - e(110), y, e(110), fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        if (vuelve) boton(&s, dc, rect(a.x + a.w - e(120) - wv, y + (fila - e(34)) / 2, wv, e(34)), L"Recuperar", A_RECUPERAR, (int)i, SECUNDARIO);
        y += fila;
        raya(dc, a.x, y - 1, a.w);
    }
    if (!salen) y += parrafo(dc, s.f.texto, tm.textoSuave, hFiltro == 1 ? L"No queda nada que recuperar: la Papelera está vacía o ya lo has devuelto a su sitio." : L"Nada por ahora.", a.x, y + e(6), a.w, 2) + e(16);
    return y;
}
