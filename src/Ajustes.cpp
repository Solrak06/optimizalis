// Ajustes.cpp - Que cuenta como grande o antiguo, el aspecto, los permisos y los datos.
#include "App.hpp"

#include <algorithm>

using namespace lis;

int App::pintarAjustes(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    const opt::Settings& g = opt::g_set;
    int y = a.y + cabecera(&s, dc, a, L"Ajustes", L"Se guardan solos");
    enum { ANALISIS, ASPECTO, PERMISOS, DATOS };
    a = indice(dc, a, y, {{L"Análisis", "scan-search", ANALISIS}, {L"Aspecto", "palette", ASPECTO}, {L"Permisos", "key-round", PERMISOS}, {L"Tus datos", "database", DATOS}}, ajustesEn, A_AJUSTES_EN);
    y = a.y;
    a.w = std::min(a.w, e(860));
    bool primera = true;
    const auto rotulo = [&](const std::wstring& t) {
        texto(dc, s.f.titulo, tm.texto, t, rect(a.x, y - e(4), a.w, e(40)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        y += e(48);
        rellenar(dc, rect(a.x, y, a.w, std::max(2, e(2))), tm.texto);
        y += e(16);
    };
    const auto fila = [&](const std::wstring& t, const std::wstring& ayuda, int control) {
        if (!primera) raya(dc, a.x, y, a.w), y += e(14);
        primera = false;
        const bool cabe = a.w - control >= e(260);
        const int wt = cabe ? a.w - control - (control ? e(24) : 0) : a.w;
        int h = parrafo(dc, s.f.negrita, tm.texto, t, a.x, y, wt, 2);
        h += parrafo(dc, s.f.peque, tm.textoSuave, ayuda, a.x, y + h + e(1), wt, 5) + e(1);
        const RECT r = cabe ? rect(a.x + a.w - control, y, control, std::max(h, e(38))) : rect(a.x, y + h + e(8), control, e(38));
        y = std::max(y + h, control ? (int)r.bottom : 0) + e(14);
        return r;
    };
    const auto chips = [&](const std::wstring& t, const std::wstring& ayuda, const std::vector<std::pair<std::wstring, int> >& v, int elegido_, int accion) {
        int total_ = -e(8);
        for (const auto& q : v) total_ += anchoChip(&s, dc, q.first) + e(8);
        if (total_ > a.w - e(260)) {
            fila(t, ayuda, 0);
            std::vector<Pastilla> q;
            for (const auto& x : v) q.push_back({x.first, x.second == elegido_, accion, x.second});
            y = pastillas(dc, a.x, y - e(4), a.w, q) + e(16);
            return;
        }
        const RECT r = fila(t, ayuda, total_);
        int x = r.left;
        for (const auto& q : v) x += chip(&s, dc, x, (r.top + r.bottom - e(34)) / 2, q.first, q.second == elegido_, accion, q.second) + e(8);
    };
    const auto llave = [&](const std::wstring& t, const std::wstring& ayuda, bool puesto, int accion) {
        const RECT r = fila(t, ayuda, e(56));
        interruptor(&s, dc, r.right - e(44), (r.top + r.bottom) / 2 - e(17), puesto, L"", accion, 0, t);
    };
    const auto botones = [&](const std::wstring& t, const std::wstring& ayuda, const std::wstring& uno, int accion) {
        const int w = anchoBoton(&s, dc, uno);
        const RECT r = fila(t, ayuda, w);
        boton(&s, dc, rect(r.right - w, (r.top + r.bottom - e(38)) / 2, w, e(38)), uno, accion);
    };
    if (ajustesEn == ANALISIS) {
        rotulo(L"Análisis");
        chips(L"Un archivo es grande desde", L"Para el grupo «Archivos grandes»", {{L"100 MB", 100}, {L"250 MB", 250}, {L"500 MB", 500}, {L"1 GB", 1024}, {L"4 GB", 4096}}, (int)g.largeMB, A_GRANDES);
        chips(L"Buscar repetidos desde", L"Los más pequeños tardan más y apenas ocupan", {{L"1 MB", 1}, {L"5 MB", 5}, {L"20 MB", 20}, {L"100 MB", 100}}, (int)g.dupMinMB, A_REPETIDOS);
        chips(L"Una descarga es antigua a los", L"Desde la última vez que cambió", {{L"30 días", 30}, {L"60 días", 60}, {L"6 meses", 180}, {L"1 año", 365}}, g.downloadDays, A_DESCARGAS);
        chips(L"Un resto tiene que llevar quieto", L"Las carpetas de programas que ya no están", {{L"60 días", 60}, {L"6 meses", 180}, {L"1 año", 365}}, g.leftoverDays, A_RESTOS);
        chips(L"Vaciar de la Papelera lo de hace más de", L"Lo más reciente sale aparte, por si te arrepientes", {{L"15 días", 15}, {L"30 días", 30}, {L"90 días", 90}}, g.binDays, A_PAPELERA_DIAS);
        llave(L"Analizar al abrir el programa", L"Suele tardar un par de minutos y solo lee", p.alAbrir, A_AL_ABRIR);
    } else if (ajustesEn == ASPECTO) {
        rotulo(L"Aspecto");
        chips(L"Tamaño de la letra", L"También con Ctrl y + o −", {{L"Pequeña", 90}, {L"Normal", 100}, {L"Grande", 115}, {L"Muy grande", 130}}, p.texto, A_LETRA);
        llave(L"Movimiento", L"La regla y las barras crecen al cambiar", p.animaciones, A_ANIMACIONES);
        y += e(8);
        const int hueco = e(14), col = std::max(3, std::min(6, (a.w + hueco) / (e(116) + hueco))), ancho = (a.w - (col - 1) * hueco) / col, alto = ancho * 58 / 100;
        for (int claro = 0; claro < 2; ++claro) {
            y += parrafo(dc, s.f.subtitulo, tm.texto, claro ? L"Temas claros" : L"Temas oscuros", a.x, y, a.w, 1) + e(12);
            int puesto = 0;
            for (int k = 0; k < numEstilos(); ++k) {
                const int i = (k + 23) % numEstilos();  // los suyos, los primeros
                const EstiloDeSerie& q = estiloDeSerie(i);
                if (q.oscuro == (claro == 1)) continue;
                const gui::Tema t = gui::componerTema(q.oscuro, colorDe(q.acento), q.paleta, false);
                const int x = a.x + puesto % col * (ancho + hueco), py = y + puesto / col * (alto + e(38));
                ++puesto;
                const RECT r = rect(x, py, ancho, alto);
                const bool el = p.estilo == i;
                redondeado(dc, r, e(12), t.fondo, mezcla(tm.fondo, tm.borde, 0.9));
                // Una regla en pequeno, con los colores de cada tema
                const int px = x + ancho * 12 / 100, pw = ancho * 76 / 100, by = py + alto * 54 / 100;
                redondeado(dc, rect(px, py + alto * 22 / 100, pw * 55 / 100, e(6)), e(2), t.texto);
                redondeado(dc, rect(px, py + alto * 22 / 100 + e(11), pw * 80 / 100, e(4)), e(2), mezcla(t.fondo, t.textoSuave, 0.7));
                rellenar(dc, rect(px, by, pw, e(12)), mezcla(t.fondo, t.texto, 0.1));
                rellenar(dc, rect(px, by, pw * 46 / 100, e(12)), mezcla(t.fondo, t.textoSuave, 0.65));
                rayado(dc, rect(px + pw * 46 / 100, by, pw * 22 / 100, e(12)), t.acento, e(5));
                if (el || encima(&s, A_ESTILO, i)) contorno(dc, r, e(12), el ? tm.acento : tm.textoSuave, (float)e(el ? 3 : 2));
                texto(dc, s.f.peque, el ? tm.texto : tm.textoSuave, q.nombre, rect(x + e(2), py + alto + e(4), ancho, e(24)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                accesible::describir(accesible::OPCION, std::wstring(q.nombre) + L", " + q.lema + (q.oscuro ? L", oscuro" : L", claro"), el);
                zona(&s, rect(x, py, ancho, alto + e(28)), A_ESTILO, i);
                anadirPista(&s, r, q.lema);
            }
            y += (puesto + col - 1) / col * (alto + e(38)) + e(16);
        }
    } else if (ajustesEn == PERMISOS) {
        rotulo(L"Permisos");
        if (opt::g_admin) fila(L"Está abierto como administrador", L"Puede limpiar también las actualizaciones ya instaladas, los informes de errores y los registros de Windows. Las protecciones son las mismas.", 0);
        else botones(L"Abrirlo como administrador", L"Así ve también las actualizaciones ya instaladas, los informes de errores y los registros de Windows. Lo que está protegido lo sigue estando.", L"Reabrir", A_ADMIN);
        fila(L"Qué sale de tu ordenador", L"Nada. Optimizalis no se conecta a internet, no tiene cuenta y no envía ningún dato.", 0);
    } else {
        rotulo(L"Tus datos");
        botones(L"Dónde están", L"Los ajustes, el historial y las copias del registro de Windows, en la carpeta «datos» del programa.", L"Abrir carpeta", A_ABRIR_DATOS);
        botones(L"El registro", L"Un archivo de texto con cada cosa que se ha quitado, cuándo y cuánto ocupaba.", L"Abrirlo", A_VER_REGISTRO);
        y += e(8);
        y += parrafo(dc, s.f.peque, tm.textoSuave, L"Optimizalis 3.0, del ecosistema LIS. Iconos de Lucide. Letra B612.", a.x, y, a.w, 1);
    }
    return std::max(y, alturaIndice);
}
