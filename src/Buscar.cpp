// Buscar.cpp - Encontrar cualquier archivo o carpeta mientras se escribe.
#include "App.hpp"

#include <algorithm>

using namespace lis;

int App::pintarBuscar(HDC dc, Area a) {
    const gui::Tema& tm = gui::tema();
    int y = a.y;
    const bool hay = opt::I.hay() && trabajo != T_ANALIZAR;
    y += cabecera(&s, dc, a, L"Buscar", hay ? L"En " + opt::fmtNum(opt::I.files.size()) + L" archivos, leídos " + haceCuanto(opt::I.cuando) : trabajo == T_ANALIZAR ? L"" : L"Cualquier archivo o carpeta, al momento");
    if (!hay) return sinAnalizar(dc, a, y, L"Después encontrarás cualquier cosa mientras escribes.");
    y += campoConBoton(dc, C_BUSCAR, "search", a.x, y, a.w, L"", 0) + e(12);
    std::vector<Pastilla> v = {{L"Carpetas", bTipo == 100, A_B_TIPO, 100}};
    for (int t : {(int)opt::T_DOCUMENTO, (int)opt::T_IMAGEN, (int)opt::T_VIDEO, (int)opt::T_AUDIO, (int)opt::T_COMPRIMIDO, (int)opt::T_INSTALADOR, (int)opt::T_CODIGO}) v.push_back({opt::nombreTipo(t), bTipo == t, A_B_TIPO, t});
    y = pastillas(dc, a.x, y, a.w, v) + e(18);

    if (buscado.empty() && bTipo < 0) {
        const int col = a.w >= e(820) ? 2 : 1, w = (a.w - (col - 1) * e(48)) / col;
        const auto cabeza = [&](int x, int yy, const wchar_t* t) {
            const int h = altoLetra(dc, s.f.subtitulo);
            texto(dc, s.f.subtitulo, tm.texto, t, rect(x, yy, w, h), DT_LEFT | DT_SINGLELINE);
            rellenar(dc, rect(x, yy + h + e(8), w, 1), mezcla(tm.fondo, tm.texto, 0.55));
            return yy + h + e(9);
        };
        const std::pair<const wchar_t*, const wchar_t*> E[] = {{L">1gb", L"Lo que ocupa más de 1 GB"}, {L"tipo:documento viejo:1a", L"Documentos sin tocar desde hace un año"}, {L"*.pdf en:descargas", L"Los PDF que hay en Descargas"},
                                                               {L"tipo:vídeo >500mb", L"Vídeos de más de 500 MB"}, {L"tipo:carpeta node_modules", L"Carpetas que se llaman así"}};
        int yi = cabeza(a.x, y, L"Prueba con");
        for (int i = 0; i < 5; ++i) {
            const int alto = e(54), hn = altoLetra(dc, s.f.negrita), hp = altoLetra(dc, s.f.peque), ty = yi + (alto - hn - hp) / 2;
            if (encima(&s, A_B_EJEMPLO, i)) rellenar(dc, rect(a.x - e(8), yi, w + e(16), alto), mezcla(tm.fondo, tm.texto, 0.04));
            parrafo(dc, s.f.negrita, tm.texto, E[i].second, a.x, ty, w - e(30), 1);
            parrafo(dc, s.f.peque, tm.textoSuave, E[i].first, a.x, ty + hn, w - e(30), 1);
            icono(&s, dc, "arrow-right", a.x + w - e(12), yi + alto / 2, e(16), tm.textoSuave);
            zona(&s, rect(a.x, yi, w, alto), A_B_EJEMPLO, i);
            yi += alto;
            raya(dc, a.x, yi, w);
        }
        const int xd = col == 2 ? a.x + w + e(48) : a.x;
        int yd = cabeza(xd, col == 2 ? y : yi + e(28), L"Cómo afinar");
        const std::pair<const wchar_t*, const wchar_t*> F[] = {{L">10mb   <500kb", L"Por tamaño"}, {L"viejo:6m   nuevo:7d", L"Por la última vez que cambió: días, meses o años"}, {L"en:proyectos", L"Solo en carpetas con ese nombre"},
                                                               {L"-copia", L"Que no lleve esa palabra"}, {L"\"acta de junio\"   *.psd", L"La frase tal cual, o una terminación"}};
        for (const auto& q : F) {
            const int alto = e(54), hn = altoLetra(dc, s.f.negrita), hp = altoLetra(dc, s.f.peque), ty = yd + (alto - hn - hp) / 2;
            parrafo(dc, s.f.negrita, tm.texto, q.first, xd, ty, w, 1);
            parrafo(dc, s.f.peque, tm.textoSuave, q.second, xd, ty + hn, w, 1);
            yd += alto;
            raya(dc, xd, yd, w);
        }
        return std::max(yi, yd);
    }

    std::uint64_t suma = 0;
    for (const opt::Hallazgo& h : hallazgos) suma += h.dir ? 0 : h.bytes;
    {
        const std::wstring t = !hallados ? L"Nada con eso" : opt::cuantos(hallados, L"resultado", L"resultados") + (hallados > hallazgos.size() ? L". Salen los " + opt::fmtNum(hallazgos.size()) + L" primeros" : suma ? L", " + tam(suma) : L"");
        const int h = e(34);
        int x = a.x + a.w;
        const std::pair<const wchar_t*, int> O[] = {{L"Reciente", 2}, {L"Tamaño", 1}, {L"Parecido", 0}};
        for (const auto& q : O) {
            x -= anchoChip(&s, dc, q.first);
            chip(&s, dc, x, y, q.first, bOrden == q.second, A_B_ORDEN, q.second);
            x -= e(8);
        }
        texto(dc, s.f.negrita, tm.texto, t, rect(a.x, y, x - a.x, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += h + e(12);
        rellenar(dc, rect(a.x, y, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
    }
    if (!hallados) return y + parrafo(dc, s.f.texto, tm.textoSuave, L"Prueba con menos letras, o quita algún filtro. No importan las tildes ni las mayúsculas.", a.x, y + e(16), a.w, 2) + e(16);
    const int fila = std::max(e(56), altoLetra(dc, s.f.negrita) + altoLetra(dc, s.f.peque) + e(16));
    for (std::size_t i = 0; i < hallazgos.size(); ++i) {
        if (!fuera(y, fila)) {
            const opt::Hallazgo& h = hallazgos[i];
            const std::uint32_t en = h.dir ? opt::I.dirs[h.cual].padre : opt::I.files[h.cual].carpeta;
            const std::uint32_t nombre_ = h.dir ? opt::I.dirs[h.cual].nombre : opt::I.files[h.cual].nombre;
            filaArchivo(dc, a.x, y, a.w, fila, h.dir ? 0 : opt::I.files[h.cual].tipo, h.dir, opt::I.nombre(nombre_), opt::I.ruta(en), h.bytes, h.fecha ? haceCuanto(116444736000000000ull + (std::uint64_t)h.fecha * 10000000ull) : L"", A_HALLAZGO, A_MENU_HALLAZGO, (int)i);
        }
        y += fila;
    }
    return y;
}
