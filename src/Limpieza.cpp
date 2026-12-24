// Limpieza.cpp - Los grupos, lo que hay en cada uno y las cajas de antes, durante y despues de borrar.
#include "App.hpp"

#include <algorithm>

using namespace lis;

static int estadoDe(const opt::Category& c) { const std::size_t n = c.elegidos(); return !n ? 0 : n == c.count() ? 1 : 2; }

int App::pintarLimpieza(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    std::uint64_t todo = 0;
    for (const opt::Category& c : grupos) todo += c.total();
    int y = a.y;
    if (!analizado) {
        y += cabecera(&s, dc, a, L"Limpieza", trabajo == T_ANALIZAR ? L"" : L"Lo que sobra, por grupos, con lo que pasa si se quita");
        return sinAnalizar(dc, a, y, L"Después verás cada cosa que se puede quitar, qué es y cuánto ocupa.");
    }
    const int wb = anchoBoton(&s, dc, L"Analizar otra vez");
    y += cabecera(&s, dc, a, L"Limpieza", todo ? L"Pulsa un grupo para verlo por dentro" : L"No sobra nada", wb + e(12));
    boton(&s, dc, rect(a.x + a.w - wb, a.y + e(4), wb, e(38)), L"Analizar otra vez", A_ANALIZAR, 0, FANTASMA);
    const wchar_t* explica[] = {L"Copias y temporales. Se borran del todo y vuelven cuando hacen falta.", L"No es tuyo, pero conviene saber qué es. Los restos van a la Papelera; lo demás se borra.", L"Archivos que has guardado tú. Van siempre a la Papelera, así que puedes arrepentirte."};
    for (int nivel = 0; nivel < 3; ++nivel) {
        std::uint64_t suma = 0, mayor = 1;
        std::vector<int> v;
        for (std::size_t i = 0; i < grupos.size(); ++i)
            if (grupos[i].level == nivel && grupos[i].count()) v.push_back((int)i), suma += grupos[i].total(), mayor = std::max(mayor, grupos[i].total());
        if (v.empty()) continue;
        std::sort(v.begin(), v.end(), [this](int p_, int q) { return grupos[(std::size_t)p_].total() > grupos[(std::size_t)q].total(); });
        const int hs = altoLetra(dc, s.f.subtitulo);
        texto(dc, s.f.subtitulo, tm.texto, nombreNivel(nivel), rect(a.x, y, a.w - e(140), hs), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s.f.subtitulo, tm.texto, tam(suma), rect(a.x + a.w - e(140), y, e(140), hs), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        y += hs + e(2);
        y += parrafo(dc, s.f.peque, tm.textoSuave, explica[nivel], a.x, y, a.w - e(20), 2) + e(8);
        rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
        ++y;
        for (int i : v) {
            const opt::Category& c = grupos[(std::size_t)i];
            const int xt = a.x + e(80), wt = a.w - e(80) - e(170), hn = altoLetra(dc, s.f.negrita), hd = std::min(2 * altoLetra(dc, s.f.peque), altoTexto(dc, s.f.peque, c.desc, wt));
            const int alto = std::max(e(66), hn + hd + e(24)), est = estadoDe(c);
            const RECT r = rect(a.x + e(40), y, a.w - e(40), alto);
            if (encima(&s, A_GRUPO, i)) rellenar(dc, rect(a.x - e(8), y, a.w + e(16), alto), mezcla(tm.fondo, tm.texto, 0.04));
            icono(&s, dc, c.icono.c_str(), a.x + e(56), y + alto / 2, e(20), est ? tm.acento : tm.textoSuave);
            const int ty = y + (alto - hn - hd) / 2;
            parrafo(dc, s.f.negrita, tm.texto, c.name, xt, ty, wt, 1);
            parrafo(dc, s.f.peque, tm.textoSuave, c.desc, xt, ty + hn, wt, 2);
            const int hc = altoLetra(dc, s.f.negrita), xr = a.x + a.w - e(150);
            texto(dc, s.f.negrita, tm.texto, tam(c.total()), rect(xr, y + alto / 2 - hc - e(1), e(150), hc), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            const RECT b = rect(xr + e(30), y + alto / 2 + e(7), e(120), e(6));  // cuanto pesa al lado del mayor
            rellenar(dc, b, mezcla(tm.fondo, tm.texto, 0.09));
            const int wl = std::max(e(2), (int)((double)(b.right - b.left) * (double)c.total() / (double)mayor * crecer(&s)));
            rellenar(dc, {b.right - wl, b.top, b.right, b.bottom}, mezcla(tm.fondo, tm.textoSuave, 0.6));
            if (est) {
                const int we = (int)(wl * (double)c.elegido() / (double)std::max<std::uint64_t>(1, c.total()));
                rellenar(dc, {b.right - std::max(e(2), we), b.top, b.right, b.bottom}, tm.acento);
            }
            accesible::describir(accesible::BOTON, c.name + L", " + tam(c.total()) + L", " + opt::cuantos(c.count(), L"cosa", L"cosas") + L". Ver");
            zona(&s, r, A_GRUPO, i);
            marcado(dc, rect(a.x - e(8), y, e(48), alto), est, A_MARCAR_GRUPO, i, L"Marcar " + c.name);
            y += alto;
            raya(dc, a.x, y, a.w);
        }
        y += e(34);
    }
    if (!opt::g_admin && !ejemplo) y += parrafo(dc, s.f.peque, tm.textoSuave, L"Parte de lo de Windows solo se ve como administrador. Se puede reabrir así desde Ajustes.", a.x, y, a.w, 2) + e(16);
    return y + (elegidos() ? e(84) : 0);
}

int App::pintarDetalle(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    opt::Category* c = elGrupo();
    int y = a.y;
    const std::wstring vuelve = grupo == -2 ? L"Programas" : L"Limpieza";
    {
        const int w = anchoTexto(dc, s.f.negrita, vuelve) + e(40);
        const RECT r = rect(a.x - e(8), y - e(8), w, e(32));
        if (encima(&s, A_VOLVER)) redondeado(dc, r, e(8), tm.panelAlt);
        icono(&s, dc, "arrow-left", r.left + e(16), (r.top + r.bottom) / 2, e(16), tm.textoSuave);
        texto(dc, s.f.negrita, tm.textoSuave, vuelve, {r.left + e(30), r.top, r.right, r.bottom}, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        accesible::describir(accesible::BOTON, L"Volver a " + vuelve);
        zona(&s, r, A_VOLVER);
        y += e(34);
    }
    if (!c) return y;
    y += cabecera(&s, dc, {a.x, y, a.w}, grupo == -2 ? L"Restos de " + restosDe : c->name, c->count() ? tam(c->total()) + L" en " + opt::cuantos(c->count(), L"cosa", L"cosas") : L"");
    const std::wstring que = grupo == -2 ? L"Lo que ha dejado repartido. Lo marcado es suyo seguro; lo demás solo se le parece: míralo. Va a la Papelera, y del registro se guarda copia." : c->desc;
    y += parrafo(dc, s.f.texto, tm.textoSuave, que, a.x, y - e(8), std::min(a.w, e(760)), 4) + e(10);
    if (c->items.empty()) return vacio(&s, dc, a.x, y, a.w, L"Aquí no hay nada", grupo == -2 ? L"El programa no ha dejado nada, o ya lo has quitado." : L"Este grupo está limpio.");
    if (c->items.size() > 8) y += campoConBoton(dc, C_FILTRO, "search", a.x, y, std::min(a.w, e(520)), L"", 0) + e(14);

    // Ordenar, y marcar todo lo que se ve
    {
        bool todas = !visibles.empty(), alguna = false;
        for (int i : visibles) if (c->items[(std::size_t)i].blocked.empty()) (c->items[(std::size_t)i].selected ? alguna : todas) = c->items[(std::size_t)i].selected;
        marcado(dc, rect(a.x - e(8), y, e(40), e(36)), todas && alguna ? 1 : alguna ? 2 : 0, A_TODAS, 0, L"Marcar todo lo que se ve");
        int x = a.x + e(40);
        const std::pair<const wchar_t*, int> O[] = {{L"Lo que más ocupa", 0}, {L"Lo más antiguo", 1}, {L"Por nombre", 2}};
        for (const auto& q : O) x += chip(&s, dc, x, y + e(1), q.first, orden == q.second, A_ORDEN, q.second) + e(8);
        y += e(48);
    }
    rellenar(dc, rect(a.x, y - 1, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
    const int hn = altoLetra(dc, s.f.texto), hp = altoLetra(dc, s.f.peque), alto = std::max(e(58), hn + hp + e(18));
    for (int i : visibles) {
        if (fuera(y, alto)) { y += alto; continue; }
        const opt::Item& it = c->items[(std::size_t)i];
        const bool no = !it.blocked.empty(), camino = it.kind == opt::Kind::Path;
        const RECT r = rect(a.x + e(36), y, a.w - e(36) - e(44), alto);
        if (encima(&s, A_COSA, i) || encima(&s, A_MARCAR_COSA, i) || encima(&s, A_MENU_COSA, i)) rellenar(dc, rect(a.x - e(8), y, a.w + e(16), alto), mezcla(tm.fondo, tm.texto, 0.04));
        const int xt = a.x + e(40), wt = a.w - e(40) - e(170), ty = y + (alto - hn - hp) / 2;
        const std::wstring n = camino ? opt::nameOf(it.path) : it.path;
        // Nombre, y al lado donde esta
        const int wn = std::min(anchoTexto(dc, s.f.negrita, n) + e(4), wt * (camino ? 6 : 10) / 10);
        texto(dc, s.f.negrita, no ? tm.textoSuave : tm.texto, n, rect(xt, ty, wn, hn), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (camino) texto(dc, s.f.peque, tm.textoSuave, opt::parentOf(it.path), rect(xt + wn + e(10), ty + hn - hp, wt - wn - e(10), hp), DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        std::wstring nota = no ? L"No se borra: " + it.blocked : it.note;
        if (!no && it.keptFiles) nota += (nota.empty() ? L"" : L". ") + std::wstring(L"Dentro se quedan ") + opt::cuantos(it.keptFiles, L"foto o vídeo", L"fotos y vídeos");
        texto(dc, s.f.peque, no ? tm.medio : tm.textoSuave, nota, rect(xt, ty + hn, wt, hp), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s.f.texto, no ? tm.textoSuave : tm.texto, it.size || camino ? tam(it.size) : L"", rect(a.x + a.w - e(160), ty, e(116), hn), DT_RIGHT | DT_SINGLELINE);
        if (it.fecha) texto(dc, s.f.peque, tm.textoSuave, haceCuanto(it.fecha), rect(a.x + a.w - e(160), ty + hn, e(116), hp), DT_RIGHT | DT_SINGLELINE);
        accesible::describir(accesible::CASILLA, n + L", " + tam(it.size) + L". " + nota, it.selected);
        zona(&s, r, A_COSA, i);
        if (!no) {
            const int q = e(22);
            casilla(&s, dc, rect(a.x + e(1), y + (alto - q) / 2, q, q), it.selected);
            accesible::describir(accesible::NADA);
            zona(&s, rect(a.x - e(8), y, e(44), alto), A_MARCAR_COSA, i);
        } else icono(&s, dc, "lock", a.x + e(12), y + alto / 2, e(16), tm.textoSuave);
        botonSolo(&s, dc, rect(a.x + a.w - e(38), y + (alto - e(36)) / 2, e(36), e(36)), "ellipsis", L"Más opciones para " + n, A_MENU_COSA, i);
        y += alto;
        raya(dc, a.x, y - 1, a.w);
    }
    if (visibles.empty()) y += parrafo(dc, s.f.texto, tm.textoSuave, L"Nada con ese nombre.", a.x, y + e(16), a.w, 1) + e(16);
    return y + (elegidos() ? e(84) : 0);
}

// Lo elegido y el boton: siempre a la vista mientras se escoge
void App::pie(HDC dc, RECT c) {
    if (capa != SIN_CAPA || ocupado() || !analizado || (s.seccion != S_LIMPIEZA && s.seccion != S_DETALLE) || !elegidos()) return;
    const gui::Tema& tm = gui::tema();
    const int alto = e(66), margen = e(20), w = std::min((int)(s.cuerpo.right - s.cuerpo.left) - 2 * margen, e(1240));
    const int x = s.cuerpo.left + ((int)(s.cuerpo.right - s.cuerpo.left) - w) / 2;
    const RECT r = rect(x, c.bottom - alto - e(16), w, alto);
    const std::size_t antes = s.zonas.size();
    rellenar(dc, {x - e(8), r.top - e(8), r.right + e(8), c.bottom}, tm.fondo);  // que no asomen filas por debajo
    redondeado(dc, r, e(14), tm.panel, mezcla(tm.borde, tm.textoSuave, 0.45));
    const std::wstring t = L"Liberar " + tam(elegido());
    const std::wstring dice = opt::cuantos(elegidos(), L"cosa marcada", L"cosas marcadas") + (discos.empty() ? L"" : L". Quedarían " + tam(discos[0].freeB + elegido()) + L" libres");
    zona(&s, r, A_BLOQUEO);  // lo de debajo no se pulsa a traves
    accesible::describir(accesible::TEXTO, dice);  // con nombre: si no, se mezclaria con las filas que quedan debajo
    zona(&s, {r.left, r.top, r.left + (r.right - r.left) / 2, r.bottom}, A_NADA);
    const int wb = anchoBoton(&s, dc, t) + e(12), wn = anchoBoton(&s, dc, L"Quitar marcas");
    int xd = r.right - e(12) - wb;
    accesible::describir(accesible::BOTON, t);
    boton(&s, dc, rect(xd, r.top + e(12), wb, alto - e(24)), t, A_LIBERAR, 0, PRIMARIO);
    if (w > e(620)) {
        xd -= wn + e(8);
        accesible::describir(accesible::BOTON, L"Quitar marcas");
        boton(&s, dc, rect(xd, r.top + e(12), wn, alto - e(24)), L"Quitar marcas", A_ELEGIR_NADA, 0, FANTASMA);
    }
    const int xr = r.left + e(20), wr = xd - xr - e(20), hp = altoLetra(dc, s.f.peque);
    if (wr > e(150)) {
        accesible::Callado calla;
        texto(dc, s.f.peque, tm.textoSuave, dice, rect(xr, r.top + e(12), wr, hp), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        regla(dc, xr, r.top + e(18) + hp, wr, false);
    }
    s.zonasTodas.insert(s.zonasTodas.end(), s.zonas.begin() + (std::ptrdiff_t)antes, s.zonas.end());
}

// -------------------------------------------------------------------- cajas
RECT App::abrirCaja(HDC dc, RECT c, int w, int h, const std::wstring& titulo, bool conCierre) {
    const gui::Tema& tm = gui::tema();
    s.zonas.clear();
    velo(dc, c, RGB(0, 0, 0), tm.oscuro ? 140 : 90);
    accesible::describir(accesible::NADA);
    zona(&s, c, conCierre ? (int)A_CERRAR_CAPA : (int)A_BLOQUEO);
    w = std::min(w, (int)c.right - e(32));
    h = std::min(h, (int)c.bottom - e(32));
    const RECT r = rect((c.right - w) / 2, (c.bottom - h) / 2, w, h);
    redondeado(dc, r, e(16), tm.panel, mezcla(tm.borde, tm.textoSuave, 0.25));
    zona(&s, r, A_BLOQUEO);
    texto(dc, s.f.titulo, tm.texto, titulo, rect(r.left + e(28), r.top + e(20), w - e(100), e(42)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (conCierre) botonSolo(&s, dc, rect(r.right - e(54), r.top + e(22), e(36), e(36)), "x", L"Cerrar (Esc)", A_CERRAR_CAPA, 1);
    return {r.left + e(28), r.top + e(72), r.right - e(28), r.bottom - e(24)};
}

void App::pintarCapa(HDC dc, RECT c) {
    if (capa == CONFIRMAR) capaConfirmar(dc, c);
    else if (capa == TRABAJANDO) capaTrabajando(dc, c);
    else if (capa == RESULTADO) capaResultado(dc, c);
    else if (capa == QUITAR_PROGRAMA) capaPrograma(dc, c);
    else pie(dc, c);
}

void App::capaConfirmar(HDC dc, RECT c) {
    const gui::Tema& tm = gui::tema();
    struct Parte { std::uint64_t bytes = 0, n = 0; std::vector<std::wstring> que; } borra, papel, vacia, otros;
    std::uint64_t suma = 0;
    std::set<std::wstring> abiertos;
    for (const opt::Item* i : porBorrar) {
        suma += i->size;
        Parte& q = i->kind == opt::Kind::RecycleBin ? vacia : i->kind != opt::Kind::Path ? otros : i->modo == opt::Modo::PERSONAL || i->modo == opt::Modo::RESTOS ? papel : borra;
        q.bytes += i->size, ++q.n;
        if (q.que.size() < 3 && &q != &borra) q.que.push_back(i->kind == opt::Kind::Path ? opt::nameOf(i->path) : i->path);
        // Un programa abierto vuelve a llenar su cache, y lo que tiene en uso no se deja borrar
        const std::wstring l = opt::lower(i->path);
        for (const auto& k : {std::make_pair(L"\\google\\chrome\\", L"chrome.exe"), std::make_pair(L"\\microsoft\\edge\\", L"msedge.exe"), std::make_pair(L"\\mozilla\\firefox\\", L"firefox.exe"), std::make_pair(L"\\bravesoftware\\", L"brave.exe"),
                              std::make_pair(L"\\opera", L"opera.exe"), std::make_pair(L"\\discord\\", L"discord.exe"), std::make_pair(L"\\spotify\\", L"spotify.exe"), std::make_pair(L"\\code\\", L"code.exe"), std::make_pair(L"\\slack\\", L"slack.exe")})
            if (opt::contains(l, k.first)) for (const opt::Proceso& m : memoria) if (opt::lower(opt::nameOf(m.exe)) == k.second) abiertos.insert(m.nombre);
    }
    struct Linea { const char* ico; COLORREF color; std::wstring t, d; };
    std::vector<Linea> v;
    const auto lista = [](const Parte& q) {
        std::wstring t;
        for (std::size_t i = 0; i < q.que.size(); ++i) t += (i ? L", " : L"") + q.que[i];
        return t + (q.n > q.que.size() ? L" y " + opt::fmtNum(q.n - q.que.size()) + L" más" : L"");
    };
    if (borra.n) v.push_back({"eraser", tm.acento, L"Se borra: " + tam(borra.bytes), opt::cuantos(borra.n, L"cosa que se rehace sola", L"cosas que se rehacen solas") + L". No pasa por la Papelera"});
    if (papel.n) v.push_back({"undo-2", tm.acento, L"A la Papelera: " + tam(papel.bytes), lista(papel) + L". Lo puedes recuperar desde Historial"});
    if (vacia.n) v.push_back({"trash-2", tm.mal, L"Se vacía la Papelera: " + tam(vacia.bytes), L"Lo que hay en ella ya no se podrá recuperar"});
    if (otros.n) v.push_back({"database", tm.acento, L"Del registro y las tareas: " + opt::fmtNum(otros.n), lista(otros) + L". Antes se guarda una copia"});
    if (!abiertos.empty()) {
        std::wstring t;
        for (const std::wstring& q : abiertos) t += (t.empty() ? L"" : L", ") + q;
        v.push_back({"info", tm.medio, L"Cierra antes " + t, L"Si están abiertos, parte de lo suyo se queda"});
    }
    const int w = std::min(e(600), (int)c.right - e(32)), wt = w - e(56) - e(40), hn = altoLetra(dc, s.f.negrita);
    int h = e(72) + e(24) + e(44) + e(20);
    for (const Linea& q : v) h += hn + std::min(altoTexto(dc, s.f.texto, q.d, wt), 3 * altoLetra(dc, s.f.texto)) + e(20);
    h += altoTexto(dc, s.f.peque, L"Justo antes de quitar cada cosa vuelvo a comprobar que no es importante ni está en uso.", w - e(56)) + e(10);
    const RECT r = abrirCaja(dc, c, w, h, papel.n && !borra.n && !vacia.n && !otros.n ? L"A la Papelera" : L"Liberar " + tam(suma));
    int y = r.top;
    for (const Linea& q : v) {
        icono(&s, dc, q.ico, r.left + e(12), y + hn / 2, e(20), q.color);
        parrafo(dc, s.f.negrita, tm.texto, q.t, r.left + e(40), y, wt, 1);
        y += hn;
        y += parrafo(dc, s.f.texto, tm.textoSuave, q.d, r.left + e(40), y, wt, 3) + e(20);
    }
    parrafo(dc, s.f.peque, tm.textoSuave, L"Justo antes de quitar cada cosa vuelvo a comprobar que no es importante ni está en uso.", r.left, y, r.right - r.left, 3);
    const std::wstring t = papel.n && !borra.n && !vacia.n && !otros.n ? L"Mandar a la Papelera" : L"Liberar";
    const int wb = std::max(e(130), anchoBoton(&s, dc, t)), wc = anchoBoton(&s, dc, L"Cancelar");
    boton(&s, dc, rect(r.right - wb, r.bottom - e(44), wb, e(44)), t, A_CONFIRMAR, 0, vacia.n ? PELIGRO : PRIMARIO);
    boton(&s, dc, rect(r.right - wb - e(10) - wc, r.bottom - e(44), wc, e(44)), L"Cancelar", A_CERRAR_CAPA, 2, FANTASMA);
}

void App::capaTrabajando(HDC dc, RECT c) {
    const gui::Tema& tm = gui::tema();
    std::wstring donde;
    { std::lock_guard<std::mutex> l(opt::g_work.m); donde = opt::g_work.current; }
    const bool quita = trabajo == T_DESINSTALAR;
    const RECT r = abrirCaja(dc, c, e(560), quita ? e(200) : e(236), quita ? restosDe : L"Liberando espacio", false);
    const std::size_t n = opt::g_work.delTotal, i = opt::g_work.delIndex;
    int y = r.top;
    if (quita) {
        y += parrafo(dc, s.f.texto, tm.textoSuave, L"Si se ha abierto su desinstalador, sigue sus pasos. Cuando acabe busco lo que haya dejado.", r.left, y, r.right - r.left, 3) + e(14);
        const int w = r.right - r.left, wl = w / 4, xx = r.left + (int)((GetTickCount64() / 4) % (ULONGLONG)(w + wl)) - wl;
        rellenar(dc, rect(r.left, y, w, e(6)), tm.panelAlt);
        rellenar(dc, {std::max((int)r.left, xx), y, std::min((int)r.right, xx + wl), y + e(6)}, tm.acento);
    } else {
        y += parrafo(dc, s.f.texto, tm.textoSuave, opt::fmtNum(i) + L" de " + opt::fmtNum(n), r.left, y, r.right - r.left, 1) + e(10);
        // Las rayas se van gastando
        const RECT b = rect(r.left, y, r.right - r.left, e(16));
        rellenar(dc, b, tm.panelAlt);
        const int xx = b.left + (int)((double)(b.right - b.left) * (n ? (double)i / (double)n : 0));
        rayado(dc, {xx, b.top, b.right, b.bottom}, tm.acento, e(7));
        y += e(26);
        accesible::Callado calla;
        texto(dc, s.f.peque, tm.textoSuave, donde, rect(r.left, y, r.right - r.left, e(22)), DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        const int wb = anchoBoton(&s, dc, L"Parar");
        boton(&s, dc, rect(r.right - wb, r.bottom - e(40), wb, e(40)), opt::g_work.stop ? L"Parando" : L"Parar", A_PARAR);
    }
}

void App::capaResultado(HDC dc, RECT c) {
    const gui::Tema& tm = gui::tema();
    const opt::DelResult& q = resultado;
    std::uint64_t ahora = 0;
    for (const opt::DriveInfo& d : discos) ahora += d.freeB;
    std::vector<std::wstring> v;
    if (q.freed) v.push_back(L"Antes tenías " + tam(antesLibre) + L" libres y ahora " + tam(ahora) + L".");
    if (q.enPapelera) v.push_back(tam(q.papelera) + (q.enPapelera == 1 ? L" está" : L" están") + L" en la Papelera. Siguen ocupando hasta que la vacíes, y se pueden recuperar.");
    if (q.kept) v.push_back(L"Dentro había " + opt::cuantos(q.kept, L"foto, vídeo o clave tuya", L"fotos, vídeos o claves tuyas") + L": se han quedado en su sitio.");
    if (q.pending) v.push_back(opt::cuantos(q.pending, L"archivo en uso se irá", L"archivos en uso se irán") + L" al reiniciar.");
    const int w = std::min(e(600), (int)c.right - e(32)), wi = w - e(56), hp = altoLetra(dc, s.f.peque);
    int h = e(72) + e(24) + e(44) + e(16);
    for (const std::wstring& t : v) h += std::min(altoTexto(dc, s.f.texto, t, wi), 3 * altoLetra(dc, s.f.texto)) + e(10);
    const std::size_t cabe = verErrores ? std::min<std::size_t>(q.errs.size(), 7) : 0;
    if (!q.errs.empty()) h += e(48) + (int)cabe * (2 * hp + e(8)) + (q.errs.size() > cabe && cabe ? hp + e(6) : 0);
    const RECT r = abrirCaja(dc, c, w, h, q.freed ? tam(q.freed) + L" más libres" : q.enPapelera ? L"En la Papelera" : L"No se ha borrado nada");
    int y = r.top;
    for (const std::wstring& t : v) y += parrafo(dc, s.f.texto, tm.textoSuave, t, r.left, y, wi, 3) + e(10);
    if (!q.errs.empty()) {
        y += e(4);
        const std::wstring t = opt::cuantos(q.errs.size(), L"cosa se ha quedado como estaba", L"cosas se han quedado como estaban");
        const int wt = anchoTexto(dc, s.f.negrita, t);
        icono(&s, dc, verErrores ? "chevron-down" : "chevron-right", r.left + e(8), y + e(15), e(16), tm.textoSuave);
        texto(dc, s.f.negrita, tm.texto, t, rect(r.left + e(24), y, wt + e(4), e(30)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        zona(&s, rect(r.left - e(4), y, wt + e(36), e(30)), A_VER_ERRORES);
        y += e(38);
        for (std::size_t i = 0; i < cabe; ++i) {
            texto(dc, s.f.peque, tm.texto, q.errs[i].first, rect(r.left + e(24), y, wi - e(24), hp), DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS);
            texto(dc, s.f.peque, tm.textoSuave, q.errs[i].second, rect(r.left + e(24), y + hp, wi - e(24), hp), DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
            y += 2 * hp + e(8);
        }
        if (cabe && q.errs.size() > cabe) texto(dc, s.f.peque, tm.textoSuave, L"Y " + opt::fmtNum(q.errs.size() - cabe) + L" más, en el registro", rect(r.left + e(24), y, wi - e(24), hp), DT_LEFT | DT_SINGLELINE);
    }
    const int wb = std::max(e(110), anchoBoton(&s, dc, L"Hecho")), wh = anchoBoton(&s, dc, L"Ver el historial");
    boton(&s, dc, rect(r.right - wb, r.bottom - e(44), wb, e(44)), L"Hecho", A_CERRAR_CAPA, 2, PRIMARIO);
    boton(&s, dc, rect(r.right - wb - e(10) - wh, r.bottom - e(44), wh, e(44)), L"Ver el historial", A_SECCION, S_HISTORIAL, FANTASMA);
}

void App::capaPrograma(HDC dc, RECT c) {
    if (programaEn < 0 || programaEn >= (int)programas.size()) return;
    const gui::Tema& tm = gui::tema();
    const opt::Programa& q = programas[(std::size_t)programaEn];
    const std::wstring t = L"Se abre su propio desinstalador, que es quien sabe quitarlo bien. Cuando termine busco las carpetas, accesos, tareas y claves del registro que haya dejado, y eliges qué quitar.";
    const std::wstring u = q.usado ? L"La última vez que lo abriste fue " + haceCuanto(q.usado) + L"." : L"";
    const int w = std::min(e(600), (int)c.right - e(32)), wi = w - e(56);
    const int h = e(72) + altoTexto(dc, s.f.texto, t, wi) + (u.empty() ? 0 : altoTexto(dc, s.f.texto, u, wi) + e(10)) + e(24) + e(44) + e(24);
    const RECT r = abrirCaja(dc, c, w, h, q.u.name);
    int y = r.top;
    if (!u.empty()) y += parrafo(dc, s.f.texto, tm.texto, u, r.left, y, wi, 2) + e(10);
    parrafo(dc, s.f.texto, tm.textoSuave, t, r.left, y, wi, 6);
    const int wb = anchoBoton(&s, dc, L"Desinstalar"), wo = anchoBoton(&s, dc, L"Solo ver qué tiene");
    boton(&s, dc, rect(r.right - wb, r.bottom - e(44), wb, e(44)), L"Desinstalar", A_DESINSTALAR, programaEn, PRIMARIO);
    boton(&s, dc, rect(r.right - wb - e(10) - wo, r.bottom - e(44), wo, e(44)), L"Solo ver qué tiene", A_RESTOS_DE, programaEn, FANTASMA);
}
