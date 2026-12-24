// Equipo.cpp - Puesta a punto: lo que frena el ordenador, lo que se abre al encender y quien ocupa la memoria.
#include "App.hpp"

#include <algorithm>

using namespace lis;

int App::pintarEquipo(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    int y = a.y, mal = 0, justo = 0, activos = 0;
    for (const opt::Punto& q : puntos) mal += q.nota == opt::ATENCION, justo += q.nota == opt::MEJORABLE;
    for (const opt::Arranque& q : arranque) activos += q.activo;
    y += cabecera(&s, dc, a, L"Puesta a punto", puntos.empty() ? L"Mirando cómo está…" : mal ? opt::cuantos((std::uint64_t)mal, L"cosa necesita", L"cosas necesitan") + L" atención" : justo ? opt::cuantos((std::uint64_t)justo, L"cosa se puede", L"cosas se pueden") + L" mejorar" : L"Todo en orden");
    if (puntos.empty()) return y;
    y = pastillas(dc, a.x, y, a.w, {{L"Cómo está", equipoEn == 0, A_E_PARTE, 0}, {L"Al encender", equipoEn == 1, A_E_PARTE, 1}, {L"Memoria", equipoEn == 2, A_E_PARTE, 2}}) + e(22);
    const int hn = altoLetra(dc, s.f.negrita), hp = altoLetra(dc, s.f.peque);

    if (equipoEn == 0) {
        rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
        for (std::size_t i = 0; i < puntos.size(); ++i) {
            const opt::Punto& q = puntos[i];
            const COLORREF c = q.nota == opt::ATENCION ? tm.mal : q.nota == opt::MEJORABLE ? tm.medio : q.nota == opt::BIEN ? tm.ok : tm.textoSuave;
            const bool cabe = a.w > e(680);
            const int wb = q.boton.empty() ? 0 : anchoBoton(&s, dc, q.boton), xt = a.x + e(52), wt = std::min(e(720), a.w - e(52) - (cabe && wb ? wb + e(24) : 0));
            const int y0 = y;
            y += e(18);
            redondeado(dc, rect(a.x, y, e(36), e(36)), e(8), mezcla(tm.fondo, c, tm.oscuro ? 0.2 : 0.13));
            icono(&s, dc, q.icono.c_str(), a.x + e(18), y + e(18), e(20), c);
            const std::wstring est = q.nota == opt::ATENCION ? L"Atención" : q.nota == opt::MEJORABLE ? L"Mejorable" : q.nota == opt::BIEN ? L"Bien" : L"";
            const int wn = anchoTexto(dc, s.f.negrita, q.titulo);
            texto(dc, s.f.negrita, tm.texto, q.titulo, rect(xt, y, wt, hn), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (!est.empty()) texto(dc, s.f.peque, c, est, rect(xt + wn + e(12), y + hn - hp, e(120), hp), DT_LEFT | DT_SINGLELINE);
            y += hn + e(1);
            y += parrafo(dc, s.f.texto, tm.texto, q.estado, xt, y, wt, 2) + e(2);
            y += parrafo(dc, s.f.peque, tm.textoSuave, q.porque, xt, y, wt, 5);
            if (wb) {
                const std::wstring t = haciendo.count(q.id) ? L"Un momento" : q.boton;
                if (cabe) boton(&s, dc, rect(a.x + a.w - wb, y0 + (y - y0 + e(18) - e(38)) / 2, wb, e(38)), t, A_PUNTO, (int)i, q.nota == opt::ATENCION || q.nota == opt::MEJORABLE ? SECUNDARIO : FANTASMA, !haciendo.count(q.id));
                else boton(&s, dc, rect(xt, y + e(10), wb, e(38)), t, A_PUNTO, (int)i, SECUNDARIO, !haciendo.count(q.id)), y += e(48);
            }
            y += e(18);
            raya(dc, a.x, y, a.w);
        }
        return y;
    }
    if (equipoEn == 1) {
        y += parrafo(dc, s.f.texto, tm.textoSuave, L"Apagar uno no lo borra ni lo desinstala: solo deja de abrirse solo. Es lo mismo que hace el Administrador de tareas y se puede volver a encender aquí.", a.x, y, std::min(a.w, e(760)), 4) + e(18);
        for (int k = 0; k < 2; ++k) {
            bool hay = false;
            for (const opt::Arranque& q : arranque) hay = hay || q.fijo.empty() == !k;
            if (!hay) continue;
            y += parrafo(dc, s.f.subtitulo, tm.texto, k ? L"Estos se quedan" : L"Los que puedes apagar", a.x, y, a.w, 1) + e(2);
            if (k) y += parrafo(dc, s.f.peque, tm.textoSuave, L"De seguridad, de Windows o de los controladores de tu ordenador", a.x, y, a.w, 1);
            y += e(8);
            rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
            const int fila = std::max(e(60), hn + hp + e(20));
            for (std::size_t i = 0; i < arranque.size(); ++i) {
                const opt::Arranque& q = arranque[i];
                if (q.fijo.empty() != !k) continue;
                const int ty = y + (fila - hn - hp) / 2, wt = a.w - e(210);
                texto(dc, s.f.negrita, q.activo ? tm.texto : tm.textoSuave, q.nombre, rect(a.x, ty, wt, hn), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
                texto(dc, s.f.peque, q.existe ? tm.textoSuave : tm.medio, q.existe ? (q.empresa.empty() ? opt::nameOf(q.exe) : q.empresa) + L", " + opt::lower(q.donde) : L"Ya no existe: puedes apagarlo", rect(a.x, ty + hn, wt, hp), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
                if (q.memoria) texto(dc, s.f.peque, tm.textoSuave, tam(q.memoria) + L" ahora", rect(a.x + a.w - e(200), y, e(130), fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                if (k) icono(&s, dc, "lock", a.x + a.w - e(22), y + fila / 2, e(18), tm.textoSuave);
                else interruptor(&s, dc, a.x + a.w - e(44), y + fila / 2 - e(17), q.activo, L"", A_ARRANQUE, (int)i, q.nombre + L" al encender");
                y += fila;
                raya(dc, a.x, y, a.w);
            }
            y += e(30);
        }
        if (arranque.empty()) y += parrafo(dc, s.f.texto, tm.textoSuave, L"No se abre nada al encender.", a.x, y, a.w, 1);
        return y;
    }
    // Memoria: quien la ocupa, sin prometer que se «limpia»
    const opt::Memoria m = ejemplo ? opt::Memoria{17179869184ull, 6012954214ull} : opt::memoria();
    const std::uint64_t usada = m.total - m.libre;
    const int hc = altoLetra(dc, s.f.cifra);
    enlace(&s, dc, a.x + a.w, y + (hc - e(28)) / 2, L"Administrador de tareas", A_TAREAS, 0);
    y += parrafo(dc, s.f.cifra, tm.texto, tam(usada) + L" de " + tam(m.total), a.x, y, a.w - e(240), 1) + e(8);
    const RECT b = rect(a.x, y, a.w, e(20));
    rellenar(dc, b, mezcla(tm.fondo, tm.texto, 0.09));
    double x = b.left;
    for (std::size_t i = 0; i < memoria.size() && i < 8; ++i) {
        const double w = (double)a.w * (double)memoria[i].bytes / (double)std::max<std::uint64_t>(1, m.total) * crecer(&s);
        rellenar(dc, {(LONG)x, b.top, (LONG)(x + w) - 1, b.bottom}, mezcla(tm.fondo, tm.acento, 0.9 - 0.09 * (double)i));
        x += w;
    }
    const int hasta = b.left + (int)((double)a.w * (double)usada / (double)std::max<std::uint64_t>(1, m.total));
    if (hasta > x) rellenar(dc, {(LONG)x, b.top, hasta, b.bottom}, mezcla(tm.fondo, tm.textoSuave, 0.45));
    y = b.bottom + e(12);
    y += parrafo(dc, s.f.peque, tm.textoSuave, L"La memoria llena no es mala: Windows la usa para ir más rápido. Los programas que prometen liberarla lo hacen ir más lento. Si falta, lo que ayuda es cerrar lo que no uses.", a.x, y, std::min(a.w, e(760)), 4) + e(20);
    rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
    for (std::size_t i = 0; i < memoria.size() && i < 14; ++i) {
        const opt::Proceso& q = memoria[i];
        const int fila = e(46);
        if (i < 8) rellenar(dc, rect(a.x, y + fila / 2 - e(5), e(10), e(10)), mezcla(tm.fondo, tm.acento, 0.9 - 0.09 * (double)i));
        texto(dc, s.f.texto, tm.texto, q.nombre, rect(a.x + e(24), y, a.w - e(260), fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (q.cuantos > 1) texto(dc, s.f.peque, tm.textoSuave, opt::cuantos((std::uint64_t)q.cuantos, L"proceso", L"procesos"), rect(a.x + a.w - e(230), y, e(110), fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s.f.negrita, tm.texto, tam(q.bytes), rect(a.x + a.w - e(110), y, e(110), fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        y += fila;
        raya(dc, a.x, y, a.w);
    }
    return y;
}
