// Acciones.cpp - Lo que pasa al pulsar.
#include "App.hpp"

#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>

using namespace lis;

std::wstring tam(std::uint64_t b) { return opt::fmtSize(b); }

// ----------------------------------------------------------------- analizar
void App::analizar() {
    if (ocupado()) return;
    for (auto& q : apartes) if (q.first.joinable()) q.first.join();  // nadie puede estar leyendo el indice
    apartes.clear();
    cerrarCapa();
    porBorrar.clear();
    restos = opt::Category();
    if (s.seccion == S_DETALLE) irA(&s, S_LIMPIEZA);
    grupo = -1;
    hallazgos.clear();
    parado = false;
    if (ejemplo) return avisar(&s, L"Es la demostración: los datos son inventados");
    const auto v = std::make_shared<std::vector<opt::Category>>();
    analizado = false;
    grupos.clear();
    manda.clear(), sobra.clear();
    enHilo(T_ANALIZAR, [v] { *v = opt::scanAll(); }, [this, v] {
        parado = opt::g_work.stop || !opt::I.hay();
        if (parado) return avisar(&s, L"Análisis parado. No se ha tocado nada");
        grupos.swap(*v);
        terminado();
        if (programasVistos || s.seccion == S_PROGRAMAS) leerProgramas();
        accesible::decir(s.ventana, L"Análisis terminado. Se pueden liberar " + tam(seguro()));
    });
    repintar(&s);
}

void App::terminado() {
    analizado = true;
    discos = ejemplo ? discos : opt::drives();
    // Que manda en cada carpeta y cuanto se puede liberar dentro: para el mapa
    const std::size_t n = opt::I.dirs.size();
    std::vector<std::uint64_t> suma(n * opt::N_TIPOS);
    for (const opt::Archivo& a : opt::I.files) if (!(a.marcas & opt::M_NUBE)) suma[(std::size_t)a.carpeta * opt::N_TIPOS + a.tipo] += a.bytes;
    manda.assign(n, 0);
    sobra.assign(n, 0);
    for (std::size_t i = n; i-- > 1;) {
        const std::uint64_t* m = &suma[i * opt::N_TIPOS];
        manda[i] = (std::uint8_t)(std::max_element(m, m + opt::N_TIPOS) - m);
        for (int t = 0; t < opt::N_TIPOS; ++t) suma[(std::size_t)opt::I.dirs[i].padre * opt::N_TIPOS + t] += m[t];
    }
    for (const opt::Category& c : grupos)
        if (c.id != "grandes")
            for (const opt::Item& i : c.items) {
                if (!i.blocked.empty() || i.kind != opt::Kind::Path) continue;
                for (std::uint32_t d = opt::I.buscarCarpeta(i.isDir ? i.path : opt::parentOf(i.path)); d; d = opt::I.dirs[d].padre) sobra[d] = std::min(opt::I.dirs[d].bytes, sobra[d] + i.size);
            }
    for (std::size_t i = 1; i < n; ++i) {  // dentro de una que sobra entera, sobra todo
        const std::uint32_t d = opt::I.dirs[i].padre;
        if (d && opt::I.dirs[d].bytes && sobra[d] >= opt::I.dirs[d].bytes) sobra[i] = opt::I.dirs[i].bytes;
    }
    irCarpeta(discos.size() == 1 && opt::I.dirs.size() > 1 ? opt::I.dirs[0].hijo : 0);
    elegirSeguro();
    animar(&s);
}

void App::elegirSeguro() {
    for (opt::Category& c : grupos) for (opt::Item& i : c.items) i.selected = c.level == opt::LV_SAFE && i.blocked.empty();
    reglaDesde = reglaHasta, reglaHasta = (double)elegido(), reglaEn = GetTickCount64();
}
std::uint64_t App::seguro() const {
    std::uint64_t n = 0;
    for (const opt::Category& c : grupos) if (c.level == opt::LV_SAFE) n += c.total();
    return n;
}
std::uint64_t App::elegido() const {
    if (s.seccion == S_DETALLE && grupo == -2) return restos.elegido();
    std::uint64_t n = 0;
    for (const opt::Category& c : grupos) n += c.elegido();
    return n;
}
std::size_t App::elegidos() const {
    if (s.seccion == S_DETALLE && grupo == -2) return restos.elegidos();
    std::size_t n = 0;
    for (const opt::Category& c : grupos) n += c.elegidos();
    return n;
}

// ------------------------------------------------------------------- borrar
void App::pedirBorrar(const std::vector<opt::Item*>& v) {
    if (ocupado()) return;
    porBorrar = v;
    if (porBorrar.empty()) return avisar(&s, L"No hay nada marcado");
    verErrores = false;
    capa = CONFIRMAR;
    SetFocus(s.ventana);
    quitarFoco(&s);
    repintar(&s);
}

void App::borrar() {
    if (ocupado() || porBorrar.empty()) return;
    capa = TRABAJANDO;
    antesLibre = 0;
    for (const opt::DriveInfo& d : discos) antesLibre += d.freeB;
    const auto r = std::make_shared<opt::DelResult>();
    const std::vector<opt::Item*> v = porBorrar;
    const bool deMentira = ejemplo;
    enHilo(T_BORRAR, [r, v, deMentira] {
        if (!deMentira) { *r = opt::runDelete(const_cast<std::vector<opt::Item*>&>(v)); return; }
        opt::g_work.delTotal = v.size();
        for (std::size_t i = 0; i < v.size() && !opt::g_work.stop; ++i) {
            opt::g_work.delIndex = i + 1;
            { std::lock_guard<std::mutex> l(opt::g_work.m); opt::g_work.current = v[i]->path; }
            Sleep(v.size() > 100 ? 4 : 40);
            v[i]->done = true, r->ok++, r->freed += v[i]->size;
            if (v[i]->modo == opt::Modo::PERSONAL || v[i]->modo == opt::Modo::RESTOS) r->papelera += v[i]->size, r->enPapelera++, r->freed -= v[i]->size;
        }
    }, [this, r, v] {
        resultado = *r;
        if (!ejemplo) {
            for (const opt::Item* i : v) if (i->kind == opt::Kind::Path && !opt::exists(i->path)) opt::I.quitar(i->path);
            discos = opt::drives();
        } else for (opt::DriveInfo& d : discos) if (&d == &discos[0]) d.freeB += r->freed;
        for (const opt::Item* i : v)  // en el mapa ya no sobra
            if (i->done && i->kind == opt::Kind::Path)
                for (std::uint32_t d = opt::I.buscarCarpeta(opt::parentOf(i->path)); d && d < sobra.size(); d = opt::I.dirs[d].padre) sobra[d] -= std::min(sobra[d], i->size);
        porBorrar.clear();
        const auto limpia = [this](opt::Category& c) {
            if (ejemplo) c.items.erase(std::remove_if(c.items.begin(), c.items.end(), [](const opt::Item& i) { return i.done; }), c.items.end());
            else opt::pruneCat(c);
            for (opt::Item& i : c.items) i.selected = false;
        };
        for (opt::Category& c : grupos) limpia(c);
        limpia(restos);
        hallazgos.erase(std::remove_if(hallazgos.begin(), hallazgos.end(), [](const opt::Hallazgo& h) {
            return h.dir ? !opt::I.dirs[h.cual].nombre : !opt::I.files[h.cual].nombre;
        }), hallazgos.end());
        sueltas.clear();
        mayoresDe = ~0u;
        refiltrar();
        reglaDesde = reglaHasta = 0;
        leerHistorial();
        capa = RESULTADO;
        animar(&s);
        accesible::decir(s.ventana, L"Terminado. " + tam(resultado.freed) + L" liberados");
    });
    repintar(&s);
}

void App::tirar(const std::wstring& ruta) {
    const std::wstring no = ejemplo ? L"" : opt::G.revisar(ruta, opt::Modo::PERSONAL);
    if (!no.empty()) return avisar(&s, L"No se borra: " + no);
    opt::Item i;
    i.path = ruta, i.modo = opt::Modo::PERSONAL;
    opt::SizeInfo si;
    opt::medir(ruta, si, i.modo);
    i.size = si.bytes, i.isDir = opt::isDirPath(ruta), i.keptFiles = si.keptFiles, i.keptBytes = si.keptBytes;
    sueltas.assign(1, i);
    pedirBorrar({&sueltas[0]});
}

void App::cerrarCapa() {
    if (capa == SIN_CAPA || capa == TRABAJANDO) return;
    if (capa == CONFIRMAR) porBorrar.clear(), sueltas.clear();
    capa = SIN_CAPA;
    quitarFoco(&s);
    repintar(&s);
}

// ------------------------------------------------------------------- lecturas
void App::leerEquipo() {
    if (ejemplo) return;
    equipoVisto = true;
    struct Todo { std::vector<opt::Punto> p; std::vector<opt::Arranque> a; std::vector<opt::Proceso> m; };
    const auto t = std::make_shared<Todo>();
    aparte([t] { t->a = opt::arranques(); t->m = opt::procesos(); t->p = opt::puntos(); }, [this, t] { puntos.swap(t->p), arranque.swap(t->a), memoria.swap(t->m); });
}
void App::leerProgramas() {
    if (ejemplo) return filtrarProgramas();
    if (trabajo == T_ANALIZAR) return;  // se esta rehaciendo el indice: se leen al acabar
    programasVistos = true;
    const auto v = std::make_shared<std::vector<opt::Programa>>();
    aparte([v] { *v = opt::programas(); }, [this, v] { programas.swap(*v); filtrarProgramas(); });
}
void App::leerHistorial() {
    if (ejemplo) return;
    total = opt::historyStats();
    historial = opt::readLog(1500);
    const auto v = std::make_shared<std::set<std::wstring>>();
    aparte([v] { for (const opt::Tirado& q : opt::papelera()) v->insert(opt::norm(q.original)); }, [this, v] { enPapelera.swap(*v); });
}
void App::filtrarProgramas() {
    const std::wstring q = sinTildes(opt::trim(textoDe(&s, C_PROGRAMA)));
    programasVisibles.clear();
    for (std::size_t i = 0; i < programas.size(); ++i)
        if (q.empty() || sinTildes(programas[i].u.name + L" " + programas[i].u.publisher).find(q) != std::wstring::npos) programasVisibles.push_back((int)i);
    std::stable_sort(programasVisibles.begin(), programasVisibles.end(), [this](int a, int b) {
        const opt::Programa &x = programas[(std::size_t)a], &y = programas[(std::size_t)b];
        if (pOrden == 1) return (x.usado ? x.usado : ~0ull) < (y.usado ? y.usado : ~0ull);
        if (pOrden == 2) return sinTildes(x.u.name) < sinTildes(y.u.name);
        return x.bytes > y.bytes;
    });
}

// ------------------------------------------------------------------- buscar
void App::lanzarBusqueda() {
    const std::wstring t = opt::trim(textoDe(&s, C_BUSCAR));
    if (buscando) return (void)(otraVez = true);
    buscado = t;
    if (t.empty() || !opt::I.hay() || trabajo == T_ANALIZAR) {
        hallazgos.clear(), hallados = 0;
        return repintar(&s);
    }
    opt::Consulta c = opt::leerConsulta(t);
    if (bTipo >= 0) c.tipo = bTipo, c.vacia = false;
    c.orden = bOrden;
    buscando = true;
    const auto v = std::make_shared<std::vector<opt::Hallazgo>>();
    const auto n = std::make_shared<std::size_t>(0);
    aparte([c, v, n] { *v = opt::I.buscar(c, 1000, n.get()); }, [this, v, n] {
        hallazgos.swap(*v), hallados = *n;
        buscando = false;
        s.scroll = 0;
        if (otraVez) otraVez = false, lanzarBusqueda();
    });
}

// ----------------------------------------------------------------- programas
void App::desinstalar(int i, bool conDesinstalador) {
    if (i < 0 || i >= (int)programas.size() || ocupado()) return;
    cerrarCapa();
    if (ejemplo) return avisar(&s, L"Es la demostración: no se desinstala nada");
    opt::SearchReq q;
    q.term = programas[(std::size_t)i].u.name, q.hasProg = true, q.prog = programas[(std::size_t)i].u, q.runUninstaller = conDesinstalador;
    restosDe = q.term;
    capa = TRABAJANDO;
    const auto c = std::make_shared<opt::Category>();
    const auto o = std::make_shared<opt::SearchOut>();
    enHilo(T_DESINSTALAR, [q, c, o] { *c = opt::searchProgram(q, *o); }, [this, c, o, conDesinstalador] {
        capa = SIN_CAPA;
        restos = *c, restosOut = *o;
        if (conDesinstalador && o->uninst != 1) {
            avisar(&s, o->uninst == 4 ? L"Desinstalación cancelada. No se ha tocado nada" : o->uninst == 3 ? L"No se ha podido abrir su desinstalador" : L"Sigue instalado: no busco restos para no estropearlo");
            return leerProgramas();
        }
        for (opt::Item& x : restos.items) x.selected = o->preselect && x.strong && x.blocked.empty();
        grupo = -2, orden = 0;
        ponerTexto(&s, C_FILTRO, L"");
        refiltrar();
        irA(&s, S_DETALLE);
        leerProgramas();
        if (restos.items.empty()) avisar(&s, L"No ha dejado nada");
    });
    repintar(&s);
}

// ------------------------------------------------------------------ detalle
opt::Category* App::elGrupo() { return grupo == -2 ? &restos : grupo >= 0 && grupo < (int)grupos.size() ? &grupos[(std::size_t)grupo] : NULL; }
void App::refiltrar() {
    visibles.clear();
    const opt::Category* c = elGrupo();
    if (!c) return;
    const std::wstring q = sinTildes(opt::trim(textoDe(&s, C_FILTRO)));
    for (std::size_t i = 0; i < c->items.size(); ++i)
        if (q.empty() || sinTildes(c->items[i].path + L" " + c->items[i].note).find(q) != std::wstring::npos) visibles.push_back((int)i);
    std::stable_sort(visibles.begin(), visibles.end(), [&](int a, int b) {
        const opt::Item &x = c->items[(std::size_t)a], &y = c->items[(std::size_t)b];
        if (x.blocked.empty() != y.blocked.empty()) return x.blocked.empty();
        if (orden == 1) return (x.fecha ? x.fecha : ~0ull) < (y.fecha ? y.fecha : ~0ull);
        if (orden == 2) return opt::lower(opt::nameOf(x.path)) < opt::lower(opt::nameOf(y.path));
        return x.size > y.size;
    });
}

void App::irCarpeta(std::uint32_t c) {
    carpeta = c < opt::I.dirs.size() ? c : 0;
    s.scroll = 0;
    animar(&s);
}

// ------------------------------------------------------------------- cosas
void App::abrirSitio(const std::wstring& ruta) {
    if (ejemplo) return avisar(&s, L"Es la demostración: ese archivo no existe");
    const std::wstring p = opt::rutaReal(ruta);
    if (!opt::exists(p)) return avisar(&s, L"Ya no está ahí");
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (LPITEMIDLIST id = ILCreateFromPathW(p.c_str())) {
        SHOpenFolderAndSelectItems(id, 0, NULL, 0);
        ILFree(id);
    } else ShellExecuteW(s.ventana, L"open", opt::parentOf(p).c_str(), NULL, NULL, SW_SHOWNORMAL);
    CoUninitialize();
}
void App::abrirArchivo(const std::wstring& ruta) {
    if (ejemplo) return avisar(&s, L"Es la demostración: ese archivo no existe");
    if (!opt::exists(ruta)) return avisar(&s, L"Ya no está ahí");
    const std::wstring x = opt::extOf(ruta);
    static const std::set<std::wstring> correr = {L".exe", L".msi", L".bat", L".cmd", L".ps1", L".vbs", L".js", L".com", L".scr", L".reg", L".lnk", L".jar", L".hta", L".wsf", L".msix", L".appx"};
    if (correr.count(x)) return abrirSitio(ruta);  // no se ejecuta nada desde aqui
    ShellExecuteW(s.ventana, L"open", ruta.c_str(), NULL, NULL, SW_SHOWNORMAL);
}
void App::copiarTexto(const std::wstring& t) {
    if (!OpenClipboard(s.ventana)) return;
    EmptyClipboard();
    if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * 2)) {
        memcpy(GlobalLock(g), t.c_str(), (t.size() + 1) * 2);
        GlobalUnlock(g);
        SetClipboardData(CF_UNICODETEXT, g);
    }
    CloseClipboard();
    avisar(&s, L"Ruta copiada");
}

void App::comprobarRuta(const std::wstring& dicha) {
    std::wstring t = opt::trim(dicha);
    if (t.size() > 1 && t.front() == L'"' && t.back() == L'"') t = t.substr(1, t.size() - 2);
    t = opt::expandEnv(t);
    if (t.empty()) return;
    rutaDicha = t;
    if (!opt::exists(t) && !ejemplo) rutaVa = 0, rutaPorque = L"No existe nada en esa ruta";
    else {
        const std::wstring a = opt::G.revisar(t, opt::Modo::CACHE), b = opt::G.revisar(t, opt::Modo::PROYECTO), c = opt::G.revisar(t, opt::Modo::PERSONAL);
        rutaVa = a.empty() || b.empty() || c.empty() ? 1 : 2;
        rutaPorque = a.empty() ? L"Es una caché: se rehace sola" : b.empty() ? L"Es parte de un proyecto que se rehace con un comando" : c.empty() ? L"Es un archivo tuyo. Solo si lo marcas tú, y va a la Papelera" : c;
    }
    accesible::decir(s.ventana, rutaVa == 2 ? L"No se puede borrar: " + rutaPorque : rutaPorque);
    repintar(&s);
}
void App::proteger(const std::wstring& ruta) {
    const std::wstring q = opt::stripSlash(ruta);
    for (const std::wstring& x : p.protegidas) if (opt::norm(x) == opt::norm(q)) return;
    p.protegidas.push_back(q);
    if (!ejemplo) opt::G.tuyas(p.protegidas);
    const std::wstring n = opt::norm(q);
    for (opt::Category& c : grupos)
        c.items.erase(std::remove_if(c.items.begin(), c.items.end(), [&](const opt::Item& i) { return i.kind == opt::Kind::Path && (opt::inside(opt::norm(i.path), n) || opt::inside(n, opt::norm(i.path))); }), c.items.end());
    refiltrar();
    guardarPreferencias();
    avisar(&s, L"Protegido. No volverá a salir");
}

static std::wstring elegirCarpeta(HWND w) {
    std::wstring r;
    IFileOpenDialog* d = NULL;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, (void**)&d))) return r;
    DWORD o = 0;
    d->GetOptions(&o);
    d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    d->SetTitle(L"Carpeta que no se tocará nunca");
    IShellItem* i = NULL;
    if (SUCCEEDED(d->Show(w)) && SUCCEEDED(d->GetResult(&i))) {
        PWSTR t = NULL;
        if (SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH, &t))) r = t, CoTaskMemFree(t);
        i->Release();
    }
    d->Release();
    return r;
}

// ---------------------------------------------------------------- lo pulsado
void App::ejecutar(int accion, int dato) {
    const auto crece = [this] {
        const ULONGLONG ya = GetTickCount64() - reglaEn;
        const double k = std::min(1.0, (double)ya / 420.0);
        reglaDesde += (reglaHasta - reglaDesde) * k;
        reglaHasta = (double)elegido(), reglaEn = GetTickCount64();
        if (p.animaciones && !gui::sistemaSinAnimaciones()) SetTimer(s.ventana, 72, 15, NULL);
        else reglaDesde = reglaHasta;
        repintar(&s);
    };
    const auto cosa = [this](int i) -> opt::Item* { opt::Category* c = elGrupo(); return c && i >= 0 && i < (int)c->items.size() ? &c->items[(std::size_t)i] : NULL; };
    const auto rutaDe = [this](int i) -> std::wstring {
        if (i < 0 || i >= (int)hallazgos.size()) return L"";
        const opt::Hallazgo& h = hallazgos[(std::size_t)i];
        return h.dir ? opt::I.ruta(h.cual) : opt::I.rutaArchivo(h.cual);
    };
    switch (accion) {
        case A_MODO: ejecutar(A_ESTILO, estiloDeSerie(p.estilo).oscuro ? 24 : 23); return;
        case A_ESTILO: case A_ANIMACIONES: case A_LETRA: case A_TEXTO_MAS: case A_TEXTO_MENOS: case A_TEXTO_NORMAL:
            if (accion == A_ESTILO) p.estilo = dato;
            else if (accion == A_ANIMACIONES) p.animaciones = !p.animaciones;
            else p.texto = std::max(90, std::min(130, accion == A_LETRA ? dato : accion == A_TEXTO_NORMAL ? 100 : p.texto + (accion == A_TEXTO_MAS ? 10 : -10)));
            apariencia();
            aparienciaCambiada(&s);
            return guardarPreferencias();

        // Analizar y borrar
        case A_ANALIZAR: return analizar();
        case A_PARAR: opt::g_work.stop = true; return repintar(&s);
        case A_LIBERAR: {
            if (capa != SIN_CAPA || ocupado()) return;
            std::vector<opt::Item*> v;
            if (s.seccion == S_DETALLE && grupo == -2) { for (opt::Item& i : restos.items) if (i.selected && i.blocked.empty()) v.push_back(&i); }
            else for (opt::Category& c : grupos) for (opt::Item& i : c.items) if (i.selected && i.blocked.empty()) v.push_back(&i);
            return pedirBorrar(v);
        }
        case A_LIBERAR_SEGURO: {
            std::vector<opt::Item*> v;
            for (opt::Category& c : grupos) if (c.level == opt::LV_SAFE) for (opt::Item& i : c.items) if (i.blocked.empty()) v.push_back(&i);
            return pedirBorrar(v);
        }
        case A_CONFIRMAR: return borrar();
        case A_CERRAR_CAPA: return cerrarCapa();
        case A_VER_ERRORES: verErrores = !verErrores; return repintar(&s);

        // Grupos
        case A_GRUPO:
            grupo = dato, orden = 0;
            ponerTexto(&s, C_FILTRO, L"");
            irA(&s, S_DETALLE);
            return refiltrar();
        case A_VOLVER: irA(&s, grupo == -2 ? S_PROGRAMAS : S_LIMPIEZA); return;
        case A_MARCAR_GRUPO: {
            if (dato < 0 || dato >= (int)grupos.size()) return;
            opt::Category& c = grupos[(std::size_t)dato];
            const bool todo = c.elegidos() < c.count();
            for (opt::Item& i : c.items) i.selected = todo && i.blocked.empty();
            return crece();
        }
        case A_TODAS: {
            opt::Category* c = elGrupo();
            if (!c) return;
            bool falta = false;
            for (int i : visibles) falta = falta || (!c->items[(std::size_t)i].selected && c->items[(std::size_t)i].blocked.empty());
            for (int i : visibles) c->items[(std::size_t)i].selected = falta && c->items[(std::size_t)i].blocked.empty();
            return crece();
        }
        case A_ELEGIR_NADA: for (opt::Category& c : grupos) for (opt::Item& i : c.items) i.selected = false; for (opt::Item& i : restos.items) i.selected = false; return crece();
        case A_ELEGIR_SEGURO: elegirSeguro(); return crece();
        case A_ORDEN: orden = dato; return refiltrar(), repintar(&s);
        case A_COSA: case A_MARCAR_COSA:
            if (opt::Item* i = cosa(dato)) {
                if (!i->blocked.empty()) return avisar(&s, L"No se borra: " + i->blocked);
                i->selected = !i->selected;
                return crece();
            }
            return;
        case A_MENU_COSA: {
            const opt::Item* i = cosa(dato);
            if (!i) return;
            if (i->kind != opt::Kind::Path) return abrirMenu(&s, {{L"Copiar la ruta", A_COSA_COPIAR, dato}});
            return abrirMenu(&s, {{L"Abrir donde está", A_COSA_SITIO, dato}, {L"Copiar la ruta", A_COSA_COPIAR, dato}, {L"No volver a proponerlo", A_COSA_PROTEGER, dato}});
        }
        case A_COSA_SITIO: if (const opt::Item* i = cosa(dato)) abrirSitio(i->path); return;
        case A_COSA_COPIAR: if (const opt::Item* i = cosa(dato)) copiarTexto(i->path); return;
        case A_COSA_PROTEGER: if (const opt::Item* i = cosa(dato)) proteger(std::wstring(i->path)); return;

        // Mapa
        case A_CARPETA: return irCarpeta((std::uint32_t)dato);
        case A_SUBIR: if (carpeta) irCarpeta(opt::I.dirs[carpeta].padre); return;
        case A_CARPETA_ABRIR: if (carpeta) abrirSitio(opt::I.ruta(carpeta)); return;
        case A_ARCHIVO: if (dato >= 0 && dato < (int)mayores.size()) abrirSitio(opt::I.rutaArchivo(mayores[(std::size_t)dato])); return;
        case A_MENU_ARCHIVO: return abrirMenu(&s, {{L"Abrir donde está", A_ARCHIVO, dato}, {L"Mandar a la Papelera…", A_ARCHIVO_TIRAR, dato, true}});
        case A_ARCHIVO_TIRAR: if (dato >= 0 && dato < (int)mayores.size()) tirar(opt::I.rutaArchivo(mayores[(std::size_t)dato])); return;

        // Buscar
        case A_HALLAZGO: case A_H_ABRIR: {
            const std::wstring r = rutaDe(dato);
            if (r.empty()) return;
            return hallazgos[(std::size_t)dato].dir ? abrirSitio(r) : accion == A_H_ABRIR ? abrirArchivo(r) : abrirSitio(r);
        }
        case A_MENU_HALLAZGO: {
            if (dato < 0 || dato >= (int)hallazgos.size()) return;
            const bool dir = hallazgos[(std::size_t)dato].dir;
            std::vector<OpcionMenu> v = {{L"Abrir donde está", A_H_SITIO, dato}};
            if (dir) v.push_back({L"Verla en el mapa", A_H_MAPA, dato});
            else v.insert(v.begin(), {L"Abrir", A_H_ABRIR, dato});
            v.push_back({L"Copiar la ruta", A_H_COPIAR, dato});
            v.push_back({L"Mandar a la Papelera…", A_H_TIRAR, dato, true});
            return abrirMenu(&s, v);
        }
        case A_H_SITIO: return abrirSitio(rutaDe(dato));
        case A_H_COPIAR: return copiarTexto(rutaDe(dato));
        case A_H_TIRAR: return tirar(rutaDe(dato));
        case A_H_MAPA: {
            if (dato < 0 || dato >= (int)hallazgos.size()) return;
            const std::uint32_t c = hallazgos[(std::size_t)dato].cual;
            irA(&s, S_ESPACIO);
            return irCarpeta(c);
        }
        case A_B_TIPO: bTipo = bTipo == dato ? -1 : dato; return lanzarBusqueda();
        case A_B_ORDEN: bOrden = dato; return lanzarBusqueda();
        case A_B_EJEMPLO: {
            const wchar_t* E[] = {L">1gb", L"tipo:documento viejo:1a", L"*.pdf en:descargas", L"tipo:vídeo >500mb", L"tipo:carpeta node_modules"};
            ponerTexto(&s, C_BUSCAR, E[std::max(0, std::min(4, dato))]);
            return lanzarBusqueda();
        }

        // Programas
        case A_P_ORDEN: pOrden = dato; return filtrarProgramas(), repintar(&s);
        case A_DESINSTALAR:
            if (capa == QUITAR_PROGRAMA) return desinstalar(programaEn, true);
            programaEn = dato, capa = QUITAR_PROGRAMA;
            SetFocus(s.ventana);
            return repintar(&s);
        case A_RESTOS_DE: return desinstalar(capa == QUITAR_PROGRAMA ? programaEn : dato, false);
        case A_MENU_PROGRAMA: return abrirMenu(&s, {{L"Desinstalar…", A_DESINSTALAR, dato}, {L"Buscar qué tiene repartido", A_RESTOS_DE, dato}, {L"Abrir su carpeta", A_P_CARPETA, dato}});
        case A_P_CARPETA: {
            if (dato < 0 || dato >= (int)programas.size()) return;
            const opt::Uninst& u = programas[(std::size_t)dato].u;
            std::wstring d = opt::stripSlash(u.location);
            if (d.empty()) d = opt::parentOf(opt::exeFromCommand(u.icon.empty() ? u.uninstall : u.icon));
            return opt::exists(d) || ejemplo ? abrirSitio(d) : avisar(&s, L"No dice dónde está instalado");
        }

        // Puesta a punto
        case A_E_PARTE: equipoEn = dato; s.scroll = 0; animar(&s); return repintar(&s);
        case A_PUNTO: {
            if (dato < 0 || dato >= (int)puntos.size()) return;
            const std::string id = puntos[(std::size_t)dato].id;
            if (id == "disco") { irA(&s, S_LIMPIEZA); return; }
            if (id == "arranque" || id == "memoria") { irA(&s, S_EQUIPO); equipoEn = id == "memoria" ? 2 : 1; return repintar(&s); }
            if (ejemplo) return avisar(&s, L"Es la demostración: no se cambia nada");
            if (haciendo.count(id)) return;
            haciendo.insert(id);
            const auto dicho = std::make_shared<std::wstring>();
            aparte([id, dicho] { opt::hacerPunto(id, *dicho); }, [this, id, dicho] {
                haciendo.erase(id);
                if (!dicho->empty()) avisar(&s, *dicho);
                leerEquipo();
            });
            return repintar(&s);
        }
        case A_TAREAS: {
            std::wstring dicho;
            if (!ejemplo) opt::hacerPunto("memoria", dicho);
            return;
        }
        case A_ARRANQUE: {
            if (dato < 0 || dato >= (int)arranque.size()) return;
            opt::Arranque& a = arranque[(std::size_t)dato];
            std::wstring error;
            if (ejemplo) a.activo = !a.activo;
            else if (opt::ponerArranque(a, !a.activo, error)) a.activo = !a.activo;
            else return avisar(&s, error);
            avisar(&s, a.nombre + (a.activo ? L" se abrirá al encender" : L" ya no se abrirá al encender. Puedes volver a ponerlo aquí"));
            return repintar(&s);
        }
        case A_ARRANQUE_SITIO: if (dato >= 0 && dato < (int)arranque.size()) abrirSitio(arranque[(std::size_t)dato].exe); return;

        // Protegido
        case A_COMPROBAR: return comprobarRuta(textoDe(&s, C_RUTA));
        case A_PROTEGER_CARPETA: { const std::wstring d = elegirCarpeta(s.ventana); if (!d.empty()) proteger(d); return; }
        case A_DESPROTEGER:
            if (dato < 0 || dato >= (int)p.protegidas.size()) return;
            p.protegidas.erase(p.protegidas.begin() + dato);
            if (!ejemplo) opt::G.tuyas(p.protegidas);
            guardarPreferencias();
            return avisar(&s, L"Ya no está protegida. Contará en el próximo análisis");

        // Historial
        case A_RECUPERAR: {
            if (dato < 0 || dato >= (int)historial.size()) return;
            if (ejemplo) return avisar(&s, L"Es la demostración: no hay nada que recuperar");
            const opt::LogEntry q = historial[(std::size_t)dato];
            const auto error = std::make_shared<std::wstring>();
            const auto bien = std::make_shared<bool>(false);
            aparte([q, error, bien] {
                CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
                *bien = q.copia.empty() ? opt::recuperar(q.path, *error) : opt::recuperarCopia(q.copia, *error);
                CoUninitialize();
            }, [this, error, bien, q] {
                avisar(&s, *bien ? opt::nameOf(q.path) + L" vuelve a estar en su sitio" : *error);
                leerHistorial();
            });
            return;
        }
        case A_H_FILTRO: hFiltro = dato; s.scroll = 0; return repintar(&s);
        case A_VER_REGISTRO: if (!ejemplo) ShellExecuteW(s.ventana, L"open", opt::logPath().c_str(), NULL, NULL, SW_SHOWNORMAL); return;
        case A_ABRIR_PAPELERA: ShellExecuteW(s.ventana, L"open", L"shell:RecycleBinFolder", NULL, NULL, SW_SHOWNORMAL); return;

        // Ajustes
        case A_AJUSTES_EN: ajustesEn = dato; s.scroll = 0; return repintar(&s);
        case A_GRANDES: opt::g_set.largeMB = (std::uint64_t)dato; guardarPreferencias(); return repintar(&s);
        case A_REPETIDOS: opt::g_set.dupMinMB = (std::uint64_t)dato; guardarPreferencias(); return repintar(&s);
        case A_DESCARGAS: opt::g_set.downloadDays = dato; guardarPreferencias(); return repintar(&s);
        case A_RESTOS: opt::g_set.leftoverDays = dato; guardarPreferencias(); return repintar(&s);
        case A_PAPELERA_DIAS: opt::g_set.binDays = dato; guardarPreferencias(); return repintar(&s);
        case A_AL_ABRIR: p.alAbrir = !p.alAbrir; guardarPreferencias(); return repintar(&s);
        case A_ABRIR_DATOS: if (!ejemplo) ShellExecuteW(s.ventana, L"open", opt::P.datos.c_str(), NULL, NULL, SW_SHOWNORMAL); return;
        case A_ADMIN: {
            if (ejemplo || ocupado()) return;
            guardarPreferencias();
            const std::wstring args = L"--datos \"" + opt::P.datos + L"\"" + (analizado ? L" --analizar" : L"");
            if ((INT_PTR)ShellExecuteW(s.ventana, L"runas", opt::P.exePath.c_str(), args.c_str(), NULL, SW_SHOWNORMAL) > 32) PostMessageW(s.ventana, WM_CLOSE, 0, 0);
            return;
        }
        default: return;
    }
}

// -------------------------------------------------------------------- teclado
bool App::tecla(WPARAM t) {
    if (t == VK_ESCAPE) {
        if (capa != SIN_CAPA && capa != TRABAJANDO) return cerrarCapa(), true;
        if (trabajo == T_ANALIZAR) return ejecutar(A_PARAR, 0), true;
        if (s.seccion == S_DETALLE) return ejecutar(A_VOLVER, 0), true;
        if (s.seccion == S_ESPACIO && carpeta) return ejecutar(A_SUBIR, 0), true;
        return false;
    }
    if (t == VK_BACK && s.seccion == S_DETALLE && capa == SIN_CAPA) return ejecutar(A_VOLVER, 0), true;
    if (t == VK_BACK && s.seccion == S_ESPACIO && capa == SIN_CAPA) return ejecutar(A_SUBIR, 0), true;
    return false;
}
bool App::campoTecla(int id, WPARAM t) {
    if (t == VK_RETURN && id == C_RUTA) return ejecutar(A_COMPROBAR, 0), true;
    if (t == VK_RETURN && id == C_BUSCAR) return lanzarBusqueda(), true;
    if (t == VK_ESCAPE) {
        if (!textoDe(&s, id).empty()) ponerTexto(&s, id, L""), campoCambia(id);
        else SetFocus(s.ventana);
        return true;
    }
    return false;
}
void App::campoCambia(int id) {
    if (id == C_FILTRO) refiltrar();
    else if (id == C_PROGRAMA) filtrarProgramas();
    else if (id == C_BUSCAR) SetTimer(s.ventana, 73, 140, NULL);
    else return;
    repintar(&s);
}

std::vector<Comando> App::comandos() {
    std::vector<Comando> v;
    const gui::Tema& tm = gui::tema();
    const auto mas = [&](const std::wstring& t, const std::wstring& d, const std::wstring& g, const char* i, const std::wstring& atajo, int accion, int dato, bool solo = false) {
        Comando c;
        c.titulo = t, c.detalle = d, c.grupo = g, c.icono = i, c.color = tm.acento, c.atajo = atajo, c.soloBuscando = solo;
        c.hacer = [accion, dato](Estado* e_) { lis::ejecutar(e_, accion, dato); };
        v.push_back(c);
    };
    mas(L"Analizar el ordenador", L"Mira qué sobra. No borra nada", L"Hacer", "scan-search", L"F5", A_ANALIZAR, 0);
    if (analizado && seguro()) mas(L"Liberar lo que se rehace solo", tam(seguro()), L"Hacer", "eraser", L"", A_LIBERAR_SEGURO, 0);
    int n = 1;
    for (const ItemLado& q : lado()) mas(q.nombre, L"", L"Ir a", q.icono, L"Ctrl+" + std::to_wstring(n++), A_SECCION, q.seccion);
    mas(L"Cambiar entre claro y oscuro", L"", L"Hacer", "contrast", L"Ctrl+T", A_MODO, 0);
    mas(L"Abrir la Papelera", L"", L"Hacer", "trash-2", L"", A_ABRIR_PAPELERA, 0, true);
    for (std::size_t i = 0; i < grupos.size(); ++i) if (grupos[i].count()) mas(grupos[i].name, tam(grupos[i].total()), L"Limpieza", grupos[i].icono.c_str(), L"", A_GRUPO, (int)i, true);
    for (std::size_t i = 0; i < programas.size(); ++i) mas(programas[i].u.name, L"Desinstalar", L"Programas", "app-window", L"", A_DESINSTALAR, (int)i, true);
    return v;
}

// ------------------------------------------------------------------- pruebas
// Una imagen por pantalla, con la ventana oculta: --captura carpeta --vistas "inicio;limpieza;grupo:2;hacer:1003"
void App::pasoCaptura() {
    std::vector<std::wstring> v;
    std::wstring una;
    for (const wchar_t c : capturaVistas + L";")
        if (c != L';') una += c;
        else if (!una.empty()) v.push_back(una), una.clear();
    if (capturaPaso >= (int)v.size()) return (void)PostMessageW(s.ventana, WM_CLOSE, 0, 0);
    const std::wstring vista = v[(std::size_t)capturaPaso];
    const std::size_t q = vista.find(L':');
    const std::wstring que = vista.substr(0, q), con = q == std::wstring::npos ? L"" : vista.substr(q + 1);
    const int n = _wtoi(con.c_str());
    int baja = 0;
    if (que != L"hacer" && que != L"escribe" && que != L"baja") s.menu.clear(), cerrarCapa();
    const std::pair<const wchar_t*, int> SITIOS[] = {{L"inicio", S_INICIO}, {L"limpieza", S_LIMPIEZA}, {L"espacio", S_ESPACIO}, {L"buscar", S_BUSCAR}, {L"programas", S_PROGRAMAS}, {L"equipo", S_EQUIPO},
                                                     {L"protegido", S_PROTEGIDO}, {L"historial", S_HISTORIAL}, {L"ajustes", S_AJUSTES}};
    for (const auto& x : SITIOS)
        if (que == x.first) {
            irA(&s, x.second);
            if (que == L"ajustes") ajustesEn = n;
            else if (que == L"equipo") equipoEn = n;
            else if (que == L"espacio" && n) irCarpeta((std::uint32_t)n);
            else baja = n;
        }
    if (que == L"sin") trabajo = T_NADA, irA(&s, S_INICIO), analizado = false, opt::I.vaciar(), grupos.clear(), reglaDesde = reglaHasta = 0;
    if (que == L"analizando") {  // a mitad de un analisis
        irA(&s, S_INICIO);
        opt::setSteps({L"Leer los discos", L"Lo que se rehace solo", L"Tus proyectos y archivos", L"Comprimidos ya extraídos", L"Archivos repetidos", L"Restos de programas"});
        opt::stepBegin(0), opt::stepEnd(0, 412873, 0), opt::stepBegin(1), opt::stepEnd(1, 148, 11ull << 30), opt::stepBegin(2);
        opt::g_work.count = 431206, opt::g_work.current = L"C:\\Users\\Ana\\Proyectos\\juego\\arte";
        trabajo = T_ANALIZAR;
    }
    if (que == L"grupo") ejecutar(A_GRUPO, n);
    if (que == L"baja") baja = n;
    if (que == L"escribe") {
        const int id = s.seccion == S_BUSCAR ? C_BUSCAR : s.seccion == S_PROGRAMAS ? C_PROGRAMA : s.seccion == S_PROTEGIDO ? C_RUTA : C_FILTRO;
        ponerTexto(&s, id, con);
        if (id == C_BUSCAR) {
            opt::Consulta c = opt::leerConsulta(con);
            buscado = con;
            hallazgos = opt::I.buscar(c, 1000, &hallados);
        } else if (id == C_RUTA) comprobarRuta(con);
        else campoCambia(id);
    }
    if (que == L"hacer") lis::ejecutar(&s, n, con.find(L',') == std::wstring::npos ? 0 : _wtoi(con.c_str() + con.find(L',') + 1));
    const std::wstring ruta = capturaEn + L"/" + (capturaPaso < 10 ? L"0" : L"") + std::to_wstring(capturaPaso) + L"-" + que + L".png";
    s.entrada = 0, reglaDesde = reglaHasta;
    capturar(&s, ruta);
    if (que != L"escribe" && que != L"hacer") s.scroll = std::max(0, std::min(std::max(0, s.altoContenido - s.altoVisible), baja));
    capturar(&s, ruta);
    ++capturaPaso;
}
