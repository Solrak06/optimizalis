// Telefono.cpp - Optimizalis en el movil: como esta el ordenador y lanzar un analisis. Desde el telefono no se borra
// nada, a proposito: eso se decide delante de la lista. El QR y el servidor son los de lis/Movil.cpp.
#include "App.hpp"

#include "../lis/Movil.hpp"

namespace {
App* g_app = NULL;

js::Valor atender(const lis::Pedido& q) {
    App& a = *g_app;
    js::Valor r = js::Valor::objeto();
    const auto u = [](const std::wstring& t) { return gui::aUtf8(t); };
    if (q.que == "analizar") {
        if (a.ocupado()) return lis::errorMovil("Ya está con algo en el ordenador.");
        a.analizar();
        return r;
    }
    if (q.que != "estado") return lis::errorMovil("No sé hacer eso.");
    js::Valor discos = js::Valor::array(), puntos = js::Valor::array(), grupos = js::Valor::array();
    for (const opt::DriveInfo& d : a.ejemplo ? a.discos : opt::drives()) {
        js::Valor v = js::Valor::objeto();
        v["t"] = u(d.nombre.empty() ? d.root : d.nombre), v["s"] = u(tam(d.freeB)) + " libres de " + u(tam(d.total)), v["parte"] = d.total ? 1 - (double)d.freeB / (double)d.total : 0.0;
        discos.agregar(v);
    }
    for (const opt::Punto& p : a.puntos) {
        js::Valor v = js::Valor::objeto();
        v["t"] = u(p.titulo), v["s"] = u(p.estado);
        puntos.agregar(v);
    }
    if (a.analizado && !a.ocupado())
        for (const opt::Category& c : a.grupos)
            if (c.total()) {
                js::Valor v = js::Valor::objeto();
                v["t"] = u(c.name), v["d"] = u(tam(c.total()));
                grupos.agregar(v);
            }
    const opt::Memoria m = opt::memoria();
    r["discos"] = discos, r["puntos"] = puntos, r["grupos"] = grupos, r["ocupado"] = a.ocupado(), r["analizado"] = a.analizado && !a.ocupado();
    r["seguro"] = a.analizado && !a.ocupado() ? u(tam(a.seguro())) : "", r["memoria"] = u(tam(m.libre)) + " libres de " + u(tam(m.total));
    return r;
}

const char PANTALLAS[] = R"~~~(
async function disco(e){
  const d=await api('estado');
  const b=h('button.b.p.w',{disabled:d.ocupado,onclick:async()=>{try{await api('analizar');dice('Analizando en el ordenador');otra()}catch(er){dice(er.message)}}},d.ocupado?'Trabajando en el ordenador…':d.analizado?'Analizar otra vez':'Analizar');
  e.append(h('h1',d.analizado?'Se puede liberar sin miedo':'Tu disco'),...(d.analizado?[h('p.cifra',d.seguro)]:[]),h('p.s',d.analizado?'Para quitarlo, revísalo en el ordenador: desde aquí no se borra nada.':'Analízalo para ver qué sobra. Desde aquí no se borra nada.'),
    ...d.discos.map(x=>{const i=h('i');i.style.transform='scaleX('+x.parte+')';return h('div',h('h2',x.t),h('p.s',x.s),h('.barra',i))}),b);
  if(d.grupos.length)e.append(h('h2','Lo encontrado'),lista(d.grupos.map(fila)));
  if(d.ocupado)setTimeout(()=>e.isConnected&&otra(),3000);
}
async function equipo(e){
  const d=await api('estado');
  e.append(h('h1','El equipo'),h('p.s','Memoria: '+d.memoria),d.puntos.length?lista(d.puntos.map(fila)):vacio('Aún sin mirar','Abre «Puesta a punto» en el ordenador y vuelve aquí.'));
}
app([{id:'disco',nombre:'Disco',icono:'hard-drive',pinta:disco},{id:'equipo',nombre:'Equipo',icono:'activity',pinta:equipo}]);
)~~~";
}  // namespace

bool App::enMovil(lis::EnMovil& e) {
    g_app = this;
    e.para = L"Mira cómo está el disco y lanza un análisis. Desde el móvil no se borra nada.";
    e.color = "#1fa893";
    e.letra = 10;
    e.js = PANTALLAS;
    e.iconos = {"hard-drive", "activity"};
    e.atender = atender;
    return true;
}
