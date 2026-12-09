#pragma once
#include <pgmspace.h>

// Setup wizard page (single page, steps driven by JS against the /api/* endpoints in portal.cpp).
static const char kWizardHtml[] PROGMEM = R"HTML(<!doctype html><meta charset=utf-8>
<meta name=viewport content='width=device-width,initial-scale=1'><title>Bateria - configuracion</title>
<style>
body{font-family:sans-serif;max-width:440px;margin:1em auto;padding:0 1em;background:#0e1016;color:#dde}
h2{margin:.2em 0}.steps{display:flex;gap:4px;margin:.6em 0 1em}.steps i{flex:1;height:5px;border-radius:3px;background:#2a2e3a}
.steps i.on{background:#28be5a}label{font-size:.85em;color:#99a}
input,select,button{width:100%;padding:.65em;margin:.25em 0 .9em;box-sizing:border-box;font-size:1em;border-radius:6px;
border:1px solid #333a4a;background:#1a1e2a;color:#dde}button{background:#1f6feb;border:0;font-weight:bold}
button.ok{background:#238636}button.sec{background:#2a2e3a}.msg{padding:.6em;border-radius:6px;margin:.4em 0}
.good{background:#10351f;color:#7ee0a0}.bad{background:#40181a;color:#ff9a9a}.big{font-size:2.4em;text-align:center;
margin:.3em 0;font-weight:bold}.hint{color:#99a;font-size:.85em}.row{display:flex;gap:8px}.row>*{flex:1}
input[type=checkbox]{width:auto;margin-right:.5em}.cur{flex:2;padding:.65em 0;margin:.25em 0 .9em;font-weight:bold;overflow:hidden;text-overflow:ellipsis;font-size:.9em}
</style>
<h2>Bateria</h2><div class=steps id=bar><i></i><i></i><i></i><i></i><i></i><i></i></div><div id=v></div>
<script>
const $=id=>document.getElementById(id);let S={},step=1;
const esc=s=>String(s).replace(/[&<>"']/g,c=>'&#'+c.charCodeAt(0)+';');
async function api(p,b){const r=await fetch(p,b?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)}:{});
 return r.json();}
function go(n){step=n;[...$('bar').children].forEach((e,i)=>e.className=i<n?'on':'');R[n]();}
let SC=[],ei=-1;
async function scrList(){const r=await api('/api/screens');SC=r;scrView();}
function scrView(){$('v').innerHTML=`<b>Pantallas</b><p class=hint>La bateria es siempre la primera y la de inicio. Se cambia de pantalla deslizando el dedo; tras 1 min sin tocar vuelve a la bateria.</p>
 ${SC.map((s,i)=>`<div class=row><div class=cur>${i+2}. ${esc(s.n||s.e)} (${s.t=='number'?'numero':'medidor'})</div><button class=sec onclick=scrEdit(${i})>Editar</button></div>`).join('')}
 <div class=row><button class=sec onclick=go(0)>Volver</button><button class=ok onclick=scrEdit(-1) ${SC.length>=6?'disabled':''}>Anadir pantalla</button></div><div id=m></div>`;}
function scrEdit(i){ei=i;const s=i<0?{t:'gauge',n:'',e:'',u:'',min:0,max:100,c:'#00b4ff'}:SC[i];window.T=Object.assign({},s);scrForm();}
function scrForm(){const s=T;$('v').innerHTML=`<b>${ei<0?'Nueva pantalla':'Editar pantalla'}</b>
 <label>Tipo</label><select id=st onchange="T.t=this.value"><option value=gauge ${s.t=='gauge'?'selected':''}>Medidor de arco</option><option value=number ${s.t=='number'?'selected':''}>Numero grande</option></select>
 <label>Nombre</label><input id=sn maxlength=19 value="${esc(s.n)}" oninput="T.n=this.value">
 <label>Entidad</label><div class=row><div class=cur>${esc(s.e||'(ninguna)')}</div><button class=sec onclick=scrPick()>Elegir</button></div>
 <label>Unidad (vacio = la de HA)</label><input id=su maxlength=7 value="${esc(s.u)}" oninput="T.u=this.value">
 <div class=row><div><label>Minimo</label><input id=smn type=number step=any value="${s.min}" oninput="T.min=+this.value"></div><div><label>Maximo</label><input id=smx type=number step=any value="${s.max}" oninput="T.max=+this.value"></div></div>
 <label>Color</label><input id=sc type=color value="${s.c}" oninput="T.c=this.value">
 <div class=row><button class=sec onclick=scrView()>Cancelar</button><button class=ok onclick=scrSave()>Guardar</button></div>
 ${ei>=0?'<button class=sec onclick=scrDel()>Borrar esta pantalla</button><div class=row><button class=sec onclick=scrMove(-1)>Subir</button><button class=sec onclick=scrMove(1)>Bajar</button></div>':''}<div id=m></div>`;}
function scrPick(){edit=true;P={kind:'ent',title:'Entidad de la pantalla',sub:'Cualquier sensor numerico'};step=3;devs();}
async function scrPush(){const r=await api('/api/screens',SC);if(!r.ok){$('v').innerHTML=msg(r.msg,0)+'<button onclick=scrView()>Volver</button>';return false;}return true;}
async function scrSave(){if(!T.e){$('m').innerHTML=msg('Elige una entidad',0);return;}if(ei<0)SC.push(T);else SC[ei]=T;if(await scrPush())scrView();}
async function scrDel(){SC.splice(ei,1);if(await scrPush())scrView();}
async function scrMove(d){const j=ei+d;if(j<0||j>=SC.length)return;[SC[ei],SC[j]]=[SC[j],SC[ei]];ei=j;if(await scrPush())scrView();}
async function restart(){await api('/api/restart',{});$('v').innerHTML=msg('Reiniciando... vuelve a abrir esta pagina en unos segundos',1);}
function msg(t,ok){return `<div class="msg ${ok?'good':'bad'}">${esc(t)}</div>`;}
const R={
0:()=>{edit=false;$('v').innerHTML=`<b>Configuracion</b>
 <label>Nivel de bateria</label><div class=row><div class=cur>${esc(S.soc)}</div><button class=sec onclick="editEnt('soc')">Cambiar</button></div>
 <label>Carga / descarga</label><div class=row><div class=cur>${esc(S.power||'-')}${S.power&&S.invert?' (invertido)':''}</div><button class=sec onclick="editEnt('power')">Cambiar</button></div>
 <label>Solar</label><div class=row><div class=cur>${esc(S.solar||'-')}</div><button class=sec onclick="editEnt('solar')">Cambiar</button></div>
 <label>Brillo de dia (30-255)</label><input id=bri type=number min=30 max=255 value="${S.bright}">
 <label><input type=checkbox id=auto ${S.autoBright?'checked':''}>Bajar el brillo cuando se va el sol (calculado con la fecha, la hora y la ubicacion de Home Assistant)</label>
 <label>Brillo de noche (1-255)</label><input id=nbri type=number min=1 max=255 value="${S.nightBright}">
 <label>Clave del panel y OTA (usuario admin, 6+)</label><input id=adm type=password placeholder="vacio = mantener">
 <button class=ok onclick=saveMenu()>Guardar brillo / clave</button><div id=m></div>
 <hr><label>Actualizar firmware (.bin) - version actual: ${esc(S.fw||'')}</label>
 <form method=post action=/update enctype=multipart/form-data><input type=file name=fw accept=.bin required><button class=sec>Subir firmware</button></form>
 <div class=row><button class=sec onclick="edit=true;go(2)">Home Assistant</button><button class=sec onclick="edit=true;go(1)">WiFi</button></div>
 <hr><button class=ok onclick=scrList()>Pantallas adicionales</button>
 <button class=sec onclick=restart()>Reiniciar</button>`;},
1:async()=>{$('v').innerHTML='<p>Buscando redes WiFi...</p>';const w=await api('/api/wifis');
 $('v').innerHTML=`<b>1. WiFi</b><br><label>Red</label><select id=ssid>${w.nets.map(n=>`<option ${n==S.ssid?'selected':''}>${esc(n)}</option>`).join('')}</select>
 <label>Contrasena</label><input id=pass type=password placeholder="${S.ssid?'vacio = mantener la actual':''}">
 <div class=row><button class=sec onclick="R[1]()">Buscar de nuevo</button><button onclick=wifi()>Conectar</button></div><div id=m></div>`;},
2:()=>{$('v').innerHTML=`<b>2. Home Assistant</b><br><label>URL</label><input id=url placeholder="homeassistant.local:8123" value="${esc(S.url||'')}">
 <label>Token de acceso de larga duracion</label><input id=tok type=password placeholder="${S.hasToken?'vacio = mantener el actual':''}">
 <div class=hint>HA: perfil &gt; Seguridad &gt; Tokens de acceso de larga duracion.</div><br>
 <div class=row><button class=sec onclick=go(1)>Atras</button><button onclick=ha()>Probar conexion</button></div><div id=m></div>`;},
3:()=>pick('soc','3. Nivel de bateria','Entidad con el porcentaje (%)'),
4:()=>pick('power','4. Potencia de la bateria','Entidad con la potencia (W o kW)'),
5:()=>pick('solar','5. Solar (opcional)','Entidad con la produccion solar (W o kW). Sale arriba si supera 100 W'),
6:()=>{$('v').innerHTML=`<b>6. Terminar</b><p>Nivel: <b>${esc(S.soc)}</b><br>Potencia: <b>${esc(S.power||'(ninguna)')}</b>${S.power?(S.invert?' (signo invertido)':''):''}<br>Solar: <b>${esc(S.solar||'(ninguna)')}</b></p>
 <label>Brillo (30-255)</label><input id=bri type=number min=30 max=255 value="${S.bright||200}">
 <label>Clave del panel y OTA (usuario admin, 6+ caracteres)</label><input id=adm type=password placeholder="vacio = mantener (por defecto: la clave de 8 cifras)">
 <div class=row><button class=sec onclick=go(5)>Atras</button><button class=ok onclick=fin()>Guardar y reiniciar</button></div><div id=m></div>`;}};
async function wifi(){$('m').innerHTML='<p>Conectando...</p>';
 const r=await api('/api/wifi',{ssid:$('ssid').value,pass:$('pass').value});
 if(r.ok){S.ssid=$('ssid').value;$('v').innerHTML=`<b>WiFi conectado</b>${msg('La placa ya esta en la red '+esc(S.ssid),1)}
 <p>El WiFi de configuracion se apaga. <b>Conecta el movil a '${esc(S.ssid)}'</b> y abre:</p><div class=big><a style="color:#4cf" href="http://${r.ip}/">${r.ip}</a></div>
 <p class=hint>Tambien sale en la pantalla de la placa. Ahi continuas con Home Assistant (paso 2).</p>`;}else $('m').innerHTML=msg(r.msg,0);}
async function ha(){$('m').innerHTML='<p>Probando...</p>';
 const r=await api('/api/ha',{url:$('url').value,token:$('tok').value});
 if(r.ok){S.url=r.url;S.hasToken=1;$('m').innerHTML=msg('Conectado: '+r.msg,1);setTimeout(()=>go(edit?0:3),900);}else $('m').innerHTML=msg(r.msg,0);}
let L=[],P={},flatMode=false,edit=false;
const STEP={soc:3,power:4,solar:5};
function editEnt(k){edit=true;step=STEP[k];[...$('bar').children].forEach(e=>e.className='');pick(k,{soc:'Nivel de bateria',power:'Carga / descarga',solar:'Solar'}[k],{soc:'Entidad con el porcentaje (%)',power:'Entidad con la potencia (W o kW)',solar:'Entidad con la produccion solar (W o kW)'}[k]);}
async function setCfg(o){return api('/api/set',o);}
async function saveMenu(){const o={bright:+$('bri').value,autoBright:$('auto').checked,nightBright:+$('nbri').value};if($('adm').value)o.admin=$('adm').value;const r=await setCfg(o);
 if(r.ok){S.bright=o.bright;S.autoBright=o.autoBright;S.nightBright=o.nightBright;$('adm').value='';$('m').innerHTML=msg('Guardado',1);}else $('m').innerHTML=msg(r.msg,0);}
function pick(kind,title,sub){P={kind,title,sub};flatMode?flat():devs();}
function head(){return `<b>${P.title}</b><p>${P.sub}</p>`;}
async function devs(){$('v').innerHTML=head()+'<p>Cargando dispositivos...</p>';
 const q=await api('/api/devices');
 if(!q.ok){$('v').innerHTML=head()+msg(q.msg,0)+'<button onclick=go(2)>Atras</button>';return;}L=q.items;
 $('v').innerHTML=head()+`<input id=f placeholder="Filtrar (${L.length} dispositivos)" oninput=dflt()>
 <select id=dsel size=8 onchange="ents(this.value,this.options[this.selectedIndex].text)"></select>
 <div class=row><button class=sec onclick="devEnts('none','Sin dispositivo')">Sin dispositivo</button>
 <button class=sec onclick="flatMode=true;flat()">Lista plana</button></div>
 <button class=sec onclick=${P.kind=='ent'?'scrForm()':edit?'go(0)':'go('+(step-1)+')'}>${edit?'Cancelar':'Atras'}</button>${P.kind!='soc'&&P.kind!='ent'?`<button class=sec onclick="S.${P.kind}='';${edit?`setCfg({${P.kind}:''}).then(()=>go(0))`:`go(${step+1})`}">Omitir</button>`:''}${S[P.kind]?`${edit?'':`<button class=sec onclick=go(${step+1})>Mantener ${esc(S[P.kind])}</button>`}`:''}`;
 dflt();}
function dflt(){const t=$('f').value.toLowerCase();
 $('dsel').innerHTML=L.filter(d=>(d.name+' '+d.model).toLowerCase().includes(t)).map(d=>`<option value="${esc(d.id)}">${esc(d.name)}${d.model?' ('+esc(d.model)+')':''}</option>`).join('');}
function devEnts(id,name){ents(id,name);}
async function ents(id,name){if(!id)return;$('v').innerHTML=head()+`<p>${esc(name)}: cargando entidades...</p>`;
 const q=await api('/api/devent?id='+encodeURIComponent(id));
 if(!q.ok){$('v').innerHTML=head()+msg(q.msg,0)+'<button onclick=devs()>Atras</button>';return;}
 L=q.items;const pk=P.kind;
 const fit=e=>pk=='ent'?false:pk=='soc'?e.unit=='%':/^(k|M)?W$/i.test(e.unit);L.sort((x,y)=>fit(y)-fit(x));
 $('v').innerHTML=head()+`<p class=hint>Dispositivo: <b>${esc(name)}</b></p>
 <select id=sel size=8 onchange="sample('${pk}')">${L.map(e=>`<option value="${esc(e.id)}">${fit(e)?'* ':''}${esc(e.name)}: ${esc(e.state)} ${esc(e.unit)}</option>`).join('')}</select>
 <div id=smp></div><div class=row><button class=sec onclick=devs()>Otros dispositivos</button>
 <button class=ok id=okb disabled onclick="use('${pk}')">OK, usar esta</button></div>`;
 if(!L.length)$('smp').innerHTML=msg('Este dispositivo no tiene entidades numericas',0);
 else if(S[pk]){$('sel').value=S[pk];if($('sel').value==S[pk])sample(pk);}}
async function flat(){$('v').innerHTML=head()+'<p>Cargando entidades...</p>';
 const q=await api('/api/entities?kind='+P.kind);
 if(!q.ok){$('v').innerHTML=head()+msg(q.msg,0)+'<button onclick=go(2)>Atras</button>';return;}L=q.items;
 $('v').innerHTML=head()+`<input id=f placeholder="Filtrar (${L.length} entidades)" oninput=fflt()>
 <select id=sel size=8 onchange="sample('${P.kind}')"></select><div id=smp></div>
 <div class=row><button class=sec onclick="flatMode=false;devs()">Por dispositivos</button>
 <button class=ok id=okb disabled onclick="use('${P.kind}')">OK, usar esta</button></div>`;fflt();}
function fflt(){const t=$('f').value.toLowerCase();
 $('sel').innerHTML=L.filter(e=>(e.id+' '+e.name).toLowerCase().includes(t)).slice(0,150).map(e=>`<option value="${esc(e.id)}">${esc(e.name)} - ${esc(e.id)}</option>`).join('');}
async function sample(kind){const id=$('sel').value;if(!id)return;$('smp').innerHTML='<p class=hint>Leyendo valor...</p>';
 const r=await api('/api/entity?id='+encodeURIComponent(id));
 if(!r.ok){$('smp').innerHTML=msg('No se pudo leer',0);$('okb').disabled=true;return;}
 let h=`<div class=big>${esc(r.state)} ${esc(r.unit)}</div><div class=hint style="text-align:center">${esc(r.name)}<br>${esc(id)}</div>`;
 if(kind=='power')h+=`<label><input type=checkbox id=inv ${S.invert?'checked':''}>Positivo = descargando (por defecto positivo = cargando, flecha verde)</label>`;
 $('smp').innerHTML=h;$('okb').disabled=false;}
async function use(kind){
 if(kind=='ent'){T.e=$('sel').value;edit=false;scrForm();return;}S[kind]=$('sel').value;if(kind=='power')S.invert=$('inv').checked;
 if(edit){const o={[kind]:S[kind]};if(kind=='power')o.invert=S.invert;const r=await setCfg(o);if(!r.ok){alert(r.msg);return;}go(0);}else go(step+1);}
async function fin(){const r=await api('/api/finish',{soc:S.soc,power:S.power||'',solar:S.solar||'',invert:!!S.invert,bright:+$('bri').value,admin:$('adm').value});
 $('m').innerHTML=msg(r.ok?'Guardado. Reiniciando...':r.msg,r.ok);}
api('/api/state').then(s=>{S=s;go(s.configured?0:s.wifiOk?(s.hasToken&&s.url?3:2):1);});
</script>)HTML";
