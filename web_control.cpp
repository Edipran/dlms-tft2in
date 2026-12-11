#include "web_control.h"
#include "config.h"
#include "dsp.h"
#include "preset_manager.h"
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>

static WebServer server(80);
static bool webReady = false;
static const char *AP_SSID = "GBL_AUDIO_DLMS";
static const char *AP_PASS = "GBL-DLMS123";

static const char INDEX_HTML[] PROGMEM = R"GBLHTML(
<!doctype html><html lang="id"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no"><meta name="theme-color" content="#07152d"><title>GBL AUDIO DLMS</title>
<style>
:root{color-scheme:dark;--bg:#07152d;--panel:#10284a;--line:#24558a;--cyan:#39c9ff;--green:#21d69a;--txt:#edf6ff;--muted:#9bb4d0}*{box-sizing:border-box}body{margin:0;background:linear-gradient(145deg,#061126,#10284a);color:var(--txt);font:15px Arial,sans-serif}header{position:sticky;top:0;background:#07152df2;border-bottom:1px solid var(--line);padding:14px 16px;z-index:5}h1{font-size:20px;margin:0}header small{color:var(--muted)}main{max-width:900px;margin:auto;padding:12px}.status{display:flex;justify-content:space-between;gap:8px;background:#10284a;padding:12px;border:1px solid var(--line);border-radius:12px;margin-bottom:12px}.tabs{display:flex;gap:7px;overflow:auto;margin:10px 0}.tabs button,.btn{border:1px solid var(--line);background:#12345d;color:white;border-radius:9px;padding:10px 13px;white-space:nowrap}.tabs button.active,.btn.primary{background:#087fbd;border-color:#39c9ff}.panel{background:#10284a;border:1px solid var(--line);border-radius:13px;padding:13px;margin:10px 0}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(230px,1fr));gap:10px}.control{padding:10px;background:#0a1d38;border-radius:10px;margin:8px 0}.row{display:flex;justify-content:space-between;gap:8px;align-items:center}.value{color:var(--green);font-weight:bold;font-variant-numeric:tabular-nums}input[type=range]{width:100%;accent-color:var(--cyan)}select{background:#07152d;color:white;border:1px solid var(--line);padding:8px;border-radius:7px}label{color:#c9d9eb;font-size:13px}.muted{color:var(--muted);font-size:12px}.route{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;text-align:center}.route label{background:#0a1d38;padding:8px;border-radius:8px}.eqgrid{display:grid;grid-template-columns:repeat(2,1fr);gap:6px}.eqitem{background:#0a1d38;border-radius:8px;padding:7px}.eqitem input{width:100%}.hidden{display:none}.actions{display:flex;gap:8px;flex-wrap:wrap}button:active{transform:scale(.98)}
</style></head><body><header><h1>GBL AUDIO DLMS</h1><small>Digital Loudspeaker Management • 48 kHz / 2 IN / 4 OUT</small></header><main>
<div class="status"><div><b id="wifi">Wi-Fi AP</b><div class="muted">Hubungkan HP ke GBL_AUDIO_DLMS</div></div><div style="text-align:right"><b id="ip">192.168.4.1</b><div class="muted" id="conn">Menghubungkan...</div></div></div>
<nav class="tabs"><button class="active" data-tab="routing">Routing</button><button data-tab="input">Input</button><button data-tab="outputs">Output</button><button data-tab="eq">31-Band EQ</button><button data-tab="preset">Preset</button></nav>
<section id="routing" class="panel"><h3>Input Routing Matrix</h3><p class="muted">Atur kontribusi Input A/B ke setiap output. -90 dB = tidak terhubung.</p><div class="grid" id="routes"></div></section>
<section id="input" class="panel hidden"><h3>Input Setup</h3><div id="inputs" class="grid"></div></section>
<section id="outputs" class="panel hidden"><h3>Output Processing</h3><div id="outputsBox" class="grid"></div></section>
<section id="eq" class="panel hidden"><h3>Graphic EQ per Output</h3><label>Pilih kanal</label> <select id="eqOut"><option value="0">Output 1</option><option value="1">Output 2</option><option value="2">Output 3</option><option value="3">Output 4</option></select><div id="eqBands" class="eqgrid"></div></section>
<section id="preset" class="panel hidden"><h3>Preset</h3><p class="muted">Lima slot tersimpan di memori internal ESP32.</p><label>Preset</label> <select id="slot" onchange="selectPreset()"></select><div class="control"><label for="presetName">Nama preset (maks. 16 karakter)</label><input id="presetName" maxlength="16" autocomplete="off" style="display:block;width:100%;margin-top:8px;padding:10px;border-radius:7px;border:1px solid var(--line);background:#07152d;color:white"></div><div class="actions" style="margin-top:12px"><button class="btn primary" onclick="preset('save')">Simpan Setting</button><button class="btn" onclick="preset('load')">Muat Setting</button><button class="btn" onclick="preset('rename')">Simpan Nama</button></div><p id="presetMsg" class="muted"></p></section>
<p class="muted">Perubahan parameter diterapkan langsung. TFT dan rotary encoder tetap aktif. Gunakan tombol kembali/refresh jika koneksi terputus.</p></main>
<script>
const freqs=[20,25,31.5,40,50,63,80,100,125,160,200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000,10000,12500,16000,20000];let state=null;const $=id=>document.getElementById(id);
function slider(title,key,val,min,max,step,unit){return `<div class="control"><div class="row"><label>${title}</label><span class="value" id="v_${key}">${Number(val).toFixed(step<1?1:0)} ${unit}</span></div><input type="range" min="${min}" max="${max}" step="${step}" value="${val}" oninput="preview('${key}',this.value,'${unit}')" onchange="setp('${key}',this.value)"></div>`}
function preview(k,v,u){$('v_'+k).textContent=Number(v).toFixed(1)+' '+u}
async function setp(k,v){try{let r=await fetch('/api/set?key='+encodeURIComponent(k)+'&value='+encodeURIComponent(v));let j=await r.json();if(!j.ok)throw Error(j.error||'Gagal');$('conn').textContent='Tersambung • tersinkron';}catch(e){$('conn').textContent='Gagal mengirim: '+e.message}}
async function load(){try{let r=await fetch('/api/state');state=await r.json();$('conn').textContent='Tersambung';$('ip').textContent=state.ip;render();}catch(e){$('conn').textContent='Tidak terhubung';}}
function render(){
$('inputs').innerHTML=state.input.map((v,i)=>slider('Input '+(i?'B':'A')+' Gain','in'+i,v,-60,12,.5,'dB')).join('');
$('routes').innerHTML=state.route.map((row,i)=>`<div class="control"><b>Output ${i+1}</b><div class="route">${row.map((v,j)=>`<label>IN ${j?'B':'A'}<input type="range" min="-90" max="12" step="0.5" value="${v}" oninput="this.nextElementSibling.textContent=Number(this.value).toFixed(1)+' dB'" onchange="setp('r${j}${i}',this.value)"><span class="value">${Number(v).toFixed(1)} dB</span></label>`).join('')}</div></div>`).join('');
$('outputsBox').innerHTML=state.out.map((o,i)=>`<div class="control"><h3>Output ${i+1}</h3>${slider('Gain','og'+i,o.gain,-60,12,.5,'dB')}${slider('HPF','hp'+i,o.hpf,20,20000,1,'Hz')}${slider('LPF','lp'+i,o.lpf,20,20000,1,'Hz')}${slider('Delay','dl'+i,o.delay,0,250,.1,'ms')}${slider('Limiter Threshold','lm'+i,o.limiter,-24,0,.5,'dB')}</div>`).join('');renderEq();renderPresets();}
function renderEq(){let o=Number($('eqOut').value);$('eqBands').innerHTML=state.out[o].eq.map((v,b)=>`<div class="eqitem"><div class="row"><label>${freqs[b]} Hz</label><span class="value" id="v_eq${o}_${b}">${Number(v).toFixed(1)} dB</span></div><input type="range" min="-12" max="12" step="0.5" value="${v}" oninput="preview('eq${o}_${b}',this.value,'dB')" onchange="setp('eq${o}_${b}',this.value)"></div>`).join('')}
function renderPresets(){let slot=$('slot'),current=slot.value||'0';slot.innerHTML=state.presetNames.map((name,i)=>`<option value="${i}">Preset ${i+1} - ${name}</option>`).join('');slot.value=current;if(document.activeElement!==$('presetName'))$('presetName').value=state.presetNames[Number(slot.value)]||'';}
function selectPreset(){if(state)$('presetName').value=state.presetNames[Number($('slot').value)]||''}
async function preset(action){try{let url='/api/preset?action='+action+'&slot='+$('slot').value;if(action==='rename')url+='&name='+encodeURIComponent($('presetName').value);let r=await fetch(url);let j=await r.json();if(!j.ok)throw Error(j.message||'Gagal');$('presetMsg').textContent=action==='rename'?'Nama preset disimpan':'Preset '+(action==='save'?'disimpan':'dimuat');await load()}catch(e){$('presetMsg').textContent='Gagal: '+e.message}}
document.querySelectorAll('.tabs button').forEach(b=>b.onclick=()=>{document.querySelectorAll('.tabs button').forEach(x=>x.classList.remove('active'));b.classList.add('active');document.querySelectorAll('main section').forEach(x=>x.classList.add('hidden'));$(b.dataset.tab).classList.remove('hidden')});$('eqOut').onchange=renderEq;load();setInterval(load,4000);
</script></body></html>
)GBLHTML";

static void sendJson(bool ok, const char *msg = "") {
  String s = String("{\"ok\":") + (ok ? "true" : "false") + ",\"message\":\"" + msg + "\"}";
  server.send(ok ? 200 : 400, "application/json", s);
}
static void handleState() {
  String s; s.reserve(5000);
  s = "{\"ip\":\"" + WiFi.softAPIP().toString() + "\",\"input\":[";
  s += String(gDsp.inputGainDb[0],1) + "," + String(gDsp.inputGainDb[1],1) + "],\"route\":[";
  for (int o=0;o<4;o++) { if(o) s += ','; s += '[' + String(gDsp.routeDb[0][o],1) + ',' + String(gDsp.routeDb[1][o],1) + ']'; }
  s += "],\"out\":[";
  for (int o=0;o<4;o++) {
    if(o) s += ',';
    OutputConfig &c=gDsp.out[o];
    s += "{\"gain\":"+String(c.gainDb,1)+",\"hpf\":"+String(c.hpfHz,1)+",\"lpf\":"+String(c.lpfHz,1)+",\"delay\":"+String(c.delayMs,1)+",\"limiter\":"+String(c.limiterDb,1)+",\"eq\":[";
    for(int b=0;b<EQ_BANDS;b++){if(b)s+=',';s+=String(c.eqDb[b],1);} s += "]}";
  }
  s += "],\"presetNames\":[";
  for(int slot=0;slot<PRESET_COUNT;slot++) {
    if(slot) s += ',';
    char name[PRESET_NAME_MAX+1];
    if(!presetGetName(slot,name,sizeof(name))) {
      server.send(500,"application/json","{\"error\":\"preset name read failed\"}");
      return;
    }
    s += '"'; s += name; s += '"';
  }
  s += "]}";
  server.send(200,"application/json",s);
}
static bool parseIndexKey(const String &key, const char *prefix, int &a, int &b) {
  String p(prefix); if(!key.startsWith(p)) return false;
  String tail=key.substring(p.length());
  if(tail.length()==0) return false;
  if(b<0) { a=tail.toInt(); return tail==String(a); }
  if(tail.length()!=2 || !isDigit(tail[0]) || !isDigit(tail[1])) return false;
  a=tail[0]-'0'; b=tail[1]-'0'; return true;
}
static void handleSet() {
  if(!server.hasArg("key") || !server.hasArg("value")){sendJson(false,"missing key/value");return;}
  String key=server.arg("key"); float v=server.arg("value").toFloat();
  if(!isfinite(v)){sendJson(false,"invalid value");return;}
  bool found=true;
  if(key=="in0" || key=="in1") {int i=key[2]-'0';gDsp.inputGainDb[i]=clampf(v,-60,12);}
  else if(key.length()==3 && key[0]=='r' && isDigit(key[1]) && isDigit(key[2])) {int i=key[1]-'0',o=key[2]-'0';if(i>1||o>3)found=false;else gDsp.routeDb[i][o]=clampf(v,-90,12);}
  else if(key.length()==3 && key[0]=='o' && key[1]=='g' && isDigit(key[2])) {int o=key[2]-'0';if(o>3)found=false;else gDsp.out[o].gainDb=clampf(v,-60,12);}
  else if(key.length()==3 && (key.startsWith("hp")||key.startsWith("lp")||key.startsWith("dl")||key.startsWith("lm")) && isDigit(key[2])) {
    int o=key[2]-'0'; if(o>3)found=false; else if(key.startsWith("hp"))gDsp.out[o].hpfHz=clampf(v,20,20000);else if(key.startsWith("lp"))gDsp.out[o].lpfHz=clampf(v,20,20000);else if(key.startsWith("dl"))gDsp.out[o].delayMs=clampf(v,0,MAX_DELAY_MS);else gDsp.out[o].limiterDb=clampf(v,-24,0);
  }
  else if(key.startsWith("eq") && key.length()>=5) {
    int sep=key.indexOf('_'); if(sep<0)found=false; else {int o=key.substring(2,sep).toInt(),b=key.substring(sep+1).toInt();if(o<0||o>3||b<0||b>=EQ_BANDS)found=false;else gDsp.out[o].eqDb[b]=clampf(v,-12,12);}
  } else found=false;
  if(!found){sendJson(false,"unknown parameter");return;}
  dspRebuildFilters();
  sendJson(true,"applied");
}
static void handlePreset() {
  int slot=0;
  if(server.hasArg("slot")) {
    String slotValue=server.arg("slot");
    slot=slotValue.toInt();
    if(slotValue!=String(slot)){sendJson(false,"invalid preset slot");return;}
  }
  if(slot<0||slot>=PRESET_COUNT){sendJson(false,"slot must be 0..4");return;}
  String action=server.arg("action"); bool ok=false;
  if(action=="save")ok=presetSave((uint8_t)slot);
  else if(action=="load")ok=presetLoad((uint8_t)slot);
  else if(action=="rename") {
    if(!server.hasArg("name")){sendJson(false,"missing preset name");return;}
    String name=server.arg("name");
    ok=presetSetName((uint8_t)slot,name.c_str());
    if(!ok){sendJson(false,"name must be 1..16 letters, numbers, spaces, - or _");return;}
  }
  sendJson(ok,ok?"preset done":"unknown preset action");
}

bool webControlBegin() {
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  bool ap=WiFi.softAP(AP_SSID,AP_PASS,6,false,4);
  if(!ap){Serial.println("WiFi AP start failed");return false;}
  server.on("/",HTTP_GET,[]{server.send_P(200,"text/html",INDEX_HTML);});
  server.on("/api/state",HTTP_GET,handleState);
  server.on("/api/set",HTTP_GET,handleSet);
  server.on("/api/preset",HTTP_GET,handlePreset);
  server.onNotFound([](){server.send(404,"text/plain","Not found");});
  server.begin(); webReady=true;
  Serial.print("WiFi AP: ");Serial.println(AP_SSID);
  Serial.print("WiFi password: ");Serial.println(AP_PASS);
  Serial.print("Web UI: http://");Serial.println(WiFi.softAPIP());
  return true;
}
void webControlUpdate(){if(webReady)server.handleClient();}
String webControlIP(){return WiFi.softAPIP().toString();}
