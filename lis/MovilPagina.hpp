// MovilPagina.hpp - Lo que se abre en el movil: el estilo y las piezas comunes. Cada programa pone sus pantallas (JS).
// Todo el texto que llega se escribe con textContent: nada de lo que manda el ordenador se interpreta como HTML.
#pragma once

static const char PAGINA_MOVIL[] = R"~~~(<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="color-scheme" content="light dark"><meta name="robots" content="noindex">
<title>{{NOMBRE}}</title>
<style nonce="{{UNA}}">
@font-face{font-family:Propia;src:url(/letra)}
:root{--c:{{COLOR}};--f:#f6f6f8;--p:#fff;--t:#17181d;--s:#5d606b;--l:#dfe0e6;--mal:#b3261e;--bien:#1c7a45;--sobre:#fff;--marca:color-mix(in srgb,var(--c) 78%,#000)}
@media(prefers-color-scheme:dark){:root{--f:#101116;--p:#1a1b22;--t:#ececf1;--s:#a3a5b1;--l:#2e303a;--mal:#ff8a80;--bien:#6fd39b;--sobre:#101116;--marca:color-mix(in srgb,var(--c) 72%,#fff)}}
*{box-sizing:border-box;margin:0}
html{-webkit-text-size-adjust:100%}
body{font:16px/1.45 system-ui,sans-serif;background:var(--f);color:var(--t);min-height:100dvh;padding:0 16px calc(92px + env(safe-area-inset-bottom));overflow-wrap:anywhere}
header{display:flex;align-items:center;gap:12px;min-height:60px;padding-top:env(safe-area-inset-top)}
header b{font:600 21px/1 {{LETRA}},system-ui;flex:1}
main{max-width:640px;margin:0 auto}
h1{font-size:26px;line-height:1.15;letter-spacing:-.02em;margin:10px 0 4px;text-wrap:balance}
h2{font-size:17px;margin:28px 0 4px}
.s{color:var(--s);font-size:14px}.cifra{font-size:40px;font-weight:700;line-height:1.1;letter-spacing:-.03em;margin:8px 0 2px;font-variant-numeric:tabular-nums}
.mal{color:var(--mal)}.bien{color:var(--bien)}
button,input,textarea,select{font:inherit;color:inherit}
button{cursor:pointer;background:none;border:0;-webkit-tap-highlight-color:transparent;touch-action:manipulation}
:focus-visible{outline:3px solid var(--marca);outline-offset:2px}
.b{min-height:48px;padding:10px 18px;border-radius:12px;font-weight:600;background:var(--p);border:1px solid var(--l);display:inline-flex;align-items:center;justify-content:center;gap:8px}
.b.p{background:var(--marca);border-color:var(--marca);color:var(--sobre)}.b:active{transform:scale(.98)}.b:disabled{opacity:.5}
.b.w{width:100%;margin-top:12px}
.dos{display:grid;grid-template-columns:repeat(auto-fit,minmax(90px,1fr));gap:10px;margin-top:14px}
input,textarea,select{width:100%;min-height:48px;padding:12px 14px;border-radius:12px;border:1px solid var(--l);background:var(--p)}
textarea{min-height:150px;resize:vertical;line-height:1.5}label{display:block;font-weight:600;font-size:14px;margin:18px 0 6px}
form.linea{display:flex;gap:8px;margin:14px 0}form.linea .b{flex:none}
ul{list-style:none;padding:0}li{border-top:1px solid var(--l)}li:first-child{border-top:0}
.fila{display:flex;align-items:center;gap:12px;width:100%;min-height:58px;padding:10px 0;text-align:left}
.fila>span{flex:1;min-width:0}.fila b{display:block;font-weight:600;line-height:1.3}.fila i{font-style:normal;color:var(--s);font-size:14px;font-variant-numeric:tabular-nums}
.fila em{font-style:normal;font-weight:600;font-variant-numeric:tabular-nums;white-space:nowrap}
.raya{width:4px;align-self:stretch;border-radius:2px;flex:none;margin:4px 0}
.hecha b{text-decoration:line-through;color:var(--s)}
.caja{width:26px;height:26px;border-radius:8px;border:2px solid var(--s);display:grid;place-items:center;flex:none;color:var(--sobre)}
[aria-pressed=true] .caja,[aria-checked=true] .caja{background:var(--marca);border-color:var(--marca)}
.chips{display:flex;gap:8px;overflow-x:auto;padding:4px 16px 8px;margin:12px -16px 0;scrollbar-width:none}
.chip{min-height:44px;padding:8px 16px;border-radius:22px;border:1px solid var(--l);background:var(--p);white-space:nowrap;font-weight:600;font-size:15px}
.chip[aria-pressed=true]{background:var(--t);color:var(--f);border-color:var(--t)}
.ficha{background:var(--p);border:1px solid var(--l);border-radius:18px;padding:26px 22px;min-height:240px;display:grid;align-content:center;gap:14px;font-size:20px;line-height:1.35;margin-top:16px;width:100%;text-align:left}
.ficha small{font-size:14px;color:var(--s)}
.barra{height:8px;border-radius:4px;background:var(--l);overflow:hidden;margin-top:12px}.barra i{display:block;height:100%;background:var(--marca);border-radius:4px;transform-origin:0 0;transition:transform .3s}
.fotos{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-top:14px}.fotos div{position:relative;aspect-ratio:3/4}
.fotos img{width:100%;height:100%;object-fit:cover;border-radius:10px;display:block}.fotos button{position:absolute;top:0;right:0;width:44px;height:44px;display:grid;place-items:center}
.fotos button svg{background:#000a;color:#fff;border-radius:50%;padding:5px;width:28px;height:28px}
.texto{font-size:18px;line-height:1.6;max-width:62ch}.texto p{margin:0 0 1em}
.vacio{padding:36px 0;color:var(--s)}.vacio b{display:block;color:var(--t);font-size:19px;margin-bottom:4px}
.cita{border-top:1px solid var(--l);padding-top:12px;margin-top:14px;color:var(--s);font-size:15px}
nav{position:fixed;inset:auto 0 0;display:flex;justify-content:center;background:var(--p);border-top:1px solid var(--l);padding-bottom:env(safe-area-inset-bottom)}
nav button{flex:1;max-width:150px;min-height:62px;font-size:12px;font-weight:600;color:var(--s);display:grid;place-items:center;align-content:center;gap:3px}
nav button[aria-current]{color:var(--marca)}
svg{width:22px;height:22px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round;flex:none}
#dice{position:fixed;left:16px;right:16px;bottom:calc(78px + env(safe-area-inset-bottom));max-width:480px;margin:0 auto;background:var(--t);color:var(--f);border-radius:12px;padding:13px 16px;font-weight:600;font-size:15px;opacity:0;transform:translateY(10px);transition:opacity .2s,transform .2s;pointer-events:none}
#dice.si{opacity:1;transform:none}
input[type=file]{position:absolute;opacity:0;width:1px;height:1px;min-height:0;padding:0}
input[type=file]:focus-visible+label{outline:3px solid var(--marca)}label.b{display:flex;margin:14px 0 0;font-size:16px;cursor:pointer}
@media(prefers-reduced-motion:reduce){*{transition:none!important}}
</style></head><body>
<main><header><button id="atras" aria-label="Atrás" hidden></button><b>{{NOMBRE}}</b></header><div id="caja"></div></main>
<nav aria-label="Secciones"></nav><div id="dice" role="status"></div>
<script nonce="{{UNA}}">
'use strict';
const ICONOS={{ICONOS}};
const clave=location.hash.slice(1)||sessionStorage.getItem('clave')||'';
try{sessionStorage.setItem('clave',clave)}catch(e){}
history.replaceState(null,'','/');   // que la clave no se quede en la barra ni en el historial
const $=(q,d=document)=>d.querySelector(q),caja=$('#caja');
function h(que,p,...hijos){
  const [n,...c]=que.split('.'),e=document.createElement(n||'div');
  if(c.length)e.className=c.join(' ');
  if(p&&(p instanceof Node||typeof p!=='object'||Array.isArray(p))){hijos.unshift(p);p=null}
  for(const [k,v] of Object.entries(p||{})){
    if(v==null||v===false)continue;
    if(k.startsWith('on'))e.addEventListener(k.slice(2),v);
    else if(k==='color')e.style.background=/^#[0-9a-f]{6}$/i.test(v)?v:'var(--c)';
    else e.setAttribute(k,v===true?'':v);
  }
  e.append(...hijos.flat(9).filter(x=>x!=null&&x!==false&&x!==''));
  return e;
}
function icono(n){
  const s=document.createElementNS('http://www.w3.org/2000/svg','svg'),d=document.createElementNS('http://www.w3.org/2000/svg','path');
  s.setAttribute('viewBox','0 0 24 24');s.setAttribute('aria-hidden','true');d.setAttribute('d',ICONOS[n]||'');s.append(d);return s;
}
let reloj;
function dice(t){const e=$('#dice');e.textContent=t;e.classList.add('si');clearTimeout(reloj);reloj=setTimeout(()=>e.classList.remove('si'),3200)}
async function pide(ruta,cuerpo,tipo){
  let r;
  try{r=await fetch('/api/'+ruta,{method:'POST',headers:{'X-Clave':clave,'Content-Type':tipo},body:cuerpo})}
  catch(e){throw Error('No llego al ordenador. Mira que {{NOMBRE}} siga abierto y que el móvil esté en la misma wifi.')}
  if(r.status===401)throw Error('Este código ya no vale. Escanea el que sale ahora en el ordenador.');
  return r;
}
async function api(que,datos={}){
  const r=await(await pide(que,JSON.stringify(datos),'application/json')).json().catch(()=>({error:'El ordenador ha contestado algo raro.'}));
  if(r.error)throw Error(r.error);
  return r;
}
async function sube(que,con,blob){
  const r=await(await pide(que+'?'+new URLSearchParams(con),blob,'image/jpeg')).json();
  if(r.error)throw Error(r.error);
  return r;
}
async function verImagen(con){const r=await pide('imagen',JSON.stringify(con),'application/json');return r.ok?URL.createObjectURL(await r.blob()):null}
// La foto se endereza y se achica aquí, y así tampoco viaja dónde se hizo
async function achica(f,lado=2200){
  const im=await createImageBitmap(f,{imageOrientation:'from-image'}).catch(()=>{throw Error('Esa foto no se puede abrir. Prueba con una JPG o PNG.')});
  const k=Math.min(1,lado/Math.max(im.width,im.height)),c=document.createElement('canvas');
  c.width=Math.round(im.width*k);c.height=Math.round(im.height*k);
  const g=c.getContext('2d');g.fillStyle='#fff';g.fillRect(0,0,c.width,c.height);g.drawImage(im,0,0,c.width,c.height);im.close();
  return new Promise((si,no)=>c.toBlob(b=>b?si(b):no(Error('No se ha podido preparar la foto.')),'image/jpeg',.86));
}
// Elegir fotos y verlas antes de mandarlas
function eligeFotos(){
  const v=[],ver=h('.fotos'),e=h('div');
  const pinta=()=>{ver.replaceChildren(...v.map((x,i)=>h('div',h('img',{src:x.u,alt:'Foto '+(i+1)}),h('button',{type:'button','aria-label':'Quitar la foto '+(i+1),onclick:()=>{URL.revokeObjectURL(x.u);v.splice(i,1);pinta()}},icono('x')))));e.cambia&&e.cambia(v.length)};
  const suma=async ev=>{const f=[...ev.target.files];ev.target.value='';for(const x of f)try{const b=await achica(x);v.push({b,u:URL.createObjectURL(b)});pinta()}catch(er){dice(er.message)}};
  e.append(h('input',{type:'file',id:'fcam',accept:'image/*',capture:'environment',onchange:suma}),h('label.b',{for:'fcam'},icono('camera'),'Hacer una foto'),
    h('input',{type:'file',id:'fgal',accept:'image/*',multiple:true,onchange:suma}),h('label.b',{for:'fgal'},icono('images'),'Elegir de la galería'),ver);
  e.fotos=()=>v.map(x=>x.b);e.vacia=()=>{v.splice(0).forEach(x=>URL.revokeObjectURL(x.u));pinta()};
  return e;
}
const vacio=(t,s)=>h('.vacio',h('b',t),s);
const fila=(o)=>h(o.onclick?'button.fila':'div.fila',{onclick:o.onclick,type:o.onclick&&'button'},o.color&&h('div.raya',{color:o.color}),h('span',h('b',o.t),o.s&&h('i',o.s)),o.d!=null&&h('em'+(o.clase?'.'+o.clase:''),o.d),o.onclick&&!o.sinFlecha&&icono('chevron-right'));
const lista=(v)=>h('ul',v.map(x=>h('li',x)));
const marca=(t,s,si,al,color)=>h('button.fila'+(si?'.hecha':''),{type:'button','aria-pressed':String(!!si),onclick:al},color&&h('div.raya',{color}),h('div.caja',si&&icono('check')),h('span',h('b',t),s&&h('i',s)));
function chips(v,elegido,al){return h('.chips',v.map(([id,t])=>h('button.chip',{type:'button','aria-pressed':String(id===elegido),onclick:()=>al(id)},t)))}
function linea(ejemplo,nombre,al){
  const i=h('input',{placeholder:ejemplo,'aria-label':nombre,maxlength:300,enterkeyhint:'done',autocomplete:'off'});
  return h('form.linea',{onsubmit:async ev=>{ev.preventDefault();const t=i.value.trim();if(!t)return;try{await al(t);i.value=''}catch(e){dice(e.message)}}},i,h('button.b.p',{'aria-label':'Añadir'},icono('plus')));
}
let la,ahora,turno=0;
async function pinta(f,atras){
  const mio=++turno,b=$('#atras');
  ahora=f;b.hidden=!atras;b.onclick=atras?()=>history.back():null;
  const e=h('div');
  try{await f(e)}catch(er){if(mio===turno)e.replaceChildren(vacio('No ha podido ser',er.message),h('button.b',{onclick:()=>pinta(f,atras)},'Probar otra vez'))}
  if(mio===turno)caja.replaceChildren(e);
}
const otra=()=>pinta(ahora,!$('#atras').hidden);
const pila=[];
// Una pantalla dentro de otra; se sale con el botón de atrás del móvil
function entra(f){pila.push([ahora,!$('#atras').hidden,scrollY]);history.pushState({n:pila.length},'');pinta(f,true).then(()=>scrollTo(0,0))}
addEventListener('popstate',async()=>{const x=pila.pop();if(x){await pinta(x[0],x[1]);scrollTo(0,x[2])}});
function ve(id){const p=la.find(x=>x.id===id)||la[0];document.querySelectorAll('nav button').forEach(b=>b.dataset.id===p.id?b.setAttribute('aria-current','page'):b.removeAttribute('aria-current'));pila.length=0;return pinta(p.pinta).then(()=>scrollTo(0,0))}
function app(v){
  la=v;$('#atras').append(icono('arrow-left'));
  $('nav').append(...v.map(p=>h('button',{'data-id':p.id,onclick:()=>ve(p.id)},icono(p.icono),p.nombre)));
  if(!clave)return caja.append(vacio('Falta la clave','Escanea el código que enseña {{NOMBRE}} en el ordenador: la lleva dentro.'));
  ve(v[0].id);
}
{{JS}}
</script></body></html>)~~~";
