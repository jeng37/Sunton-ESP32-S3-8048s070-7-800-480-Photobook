// ============================================================
// 🌐 WEBUI – optimierte Version
//    - Hauptseite als PROGMEM-Konstante (keine String-Kopie je Aufruf)
//    - Setup-Seite fuer Ersteinrichtung / WLAN-Wechsel (/setup)
//    - Captive Portal im AP-Modus
// ============================================================
static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='{{LANG}}'>
<head>
<meta charset='UTF-8'>
<meta name='viewport' content='width=device-width,initial-scale=1'>
<title>ESP32 Slideshow Pro v{{VER}}</title>
<style>
html, body {
  height: 100%;
  margin: 0;
  padding: 0;
  background: #0b0b0b;
  color: #8aff8a;
  font-family: 'Segoe UI', sans-serif;
  text-align: center;
  overflow: hidden;
}
h2 { margin-top: 10px; color: #7fffd4; }
#preview {
  margin-top: 5px;
  max-width: 60vw;
  max-height: 40vh;
  border: 3px solid #2a2;
  border-radius: 14px;
  box-shadow: 0 0 25px #0f08;
  background: #000;
  object-fit: contain;
  transition: opacity 0.4s ease-in-out;
}
.button-row {
  display: flex; justify-content: center;
  flex-wrap: wrap; gap: 8px; margin-top: 8px;
}
button {
  background: #222; color: #8aff8a;
  border: 1px solid #555; border-radius: 8px;
  padding: 8px 14px; cursor: pointer;
  transition: all 0.2s;
}
button:hover:not(:disabled) { background: #333; transform: scale(1.05); }
button:disabled { opacity: .4; cursor: not-allowed; }
button.reboot { background: #400; color: #fff; }
input[type=range] {
  width: 45%; margin-top: 6px; accent-color: #0f0;
}
#weblog {
  background: #000; border-top: 2px solid #050;
  height: 18vh; overflow-y: auto; font-family: monospace;
  color: #6f6; padding: 5px; margin: 8px auto 40px auto;
  text-align: left; width: 90%; max-width: 900px;
  border-radius: 8px; white-space: pre-wrap;
}
footer {
  background: #111; border-top: 1px solid #333; color: #8aff8a;
  padding: 6px; font-size: 13px; width: 100%;
  position: fixed; bottom: 0; left: 0;
  display: flex; justify-content: space-around; align-items: center; flex-wrap: wrap; gap: 4px 12px;
}
#progress {
  display: none; position: fixed; top: 50%; left: 50%;
  transform: translate(-50%, -50%);
  background: #111; border: 2px solid #555;
  padding: 25px; border-radius: 10px; box-shadow: 0 0 10px #0f0;
}
progress { width: 300px; height: 20px; accent-color: #0f0; }
button.erase { background: #600; color: #fff; border-color: #f44; font-weight: bold; }
#erasebox {
  display: none; position: fixed; top: 50%; left: 50%;
  transform: translate(-50%, -50%); z-index: 10;
  background: #111; border: 2px solid #a33; border-radius: 10px;
  padding: 18px 22px; box-shadow: 0 0 18px #f008;
  min-width: 300px; max-width: 90vw; text-align: left;
}
#erasebox h3 { margin-top: 0; color: #f66; }
#tvbox {
  display: none; position: fixed; top: 50%; left: 50%;
  transform: translate(-50%, -50%); z-index: 10;
  background: #111; border: 2px solid #2a6; border-radius: 10px;
  padding: 18px 22px; box-shadow: 0 0 18px #0f86;
  width: 460px; max-width: 90vw; max-height: 85vh; overflow-y: auto; text-align: left;
}
#tvbox h3 { margin-top: 0; color: #7fffd4; }
#tvbox select { width: 100%; padding: 8px; background: #222; color: #fff; border: 1px solid #555; border-radius: 6px; font-size: 15px; }
#tvbox small { color: #999; }
#tvstat { margin: 10px 0; padding: 8px; background: #000; border-radius: 6px; font-family: monospace; font-size: 13px; }
button.tvon { background: #143; border-color: #2a2; }
#erasebox pre { white-space: pre-wrap; font-family: monospace; color: #fc6; margin: 0 0 12px; }
a { color: #5f5; text-decoration: none; }
a.off { color: #555; pointer-events: none; cursor: default; }
a:hover { text-decoration: underline; }
.err { color: #f66; } .ok { color: #6f6; }
.logbar {
  display: flex; justify-content: center; align-items: center;
  flex-wrap: wrap; gap: 14px; margin-top: 8px; font-size: 14px;
}
.logbar label { cursor: pointer; user-select: none; }
.logbar input { accent-color: #f80; transform: scale(1.3); margin-right: 6px; vertical-align: middle; }
#weblog.debug { border-top-color: #f80; color: #fc6; }
.dbgon { color: #f80; font-weight: bold; }
.langsel { position: absolute; top: 10px; right: 10px; background: #222; color: #8aff8a;
  border: 1px solid #555; border-radius: 8px; padding: 6px 8px; font-size: 14px; cursor: pointer; }
@media (max-width: 600px) { .langsel { position: static; margin-top: 8px; } }
</style>
</head>
<body>
{{LANGSEL}}
<h2>🖼️ ESP32 Slideshow Pro</h2>

<img id='preview' src='' alt='Slideshow Image'>
<p id='status'>{{m_wait}}</p>

<div class="button-row">
  <button onclick='send("prev")'>{{m_prev}}</button>
  <button onclick='send("start")'>{{m_start}}</button>
  <button onclick='send("stop")'>{{m_stop}}</button>
  <button onclick='send("next")'>{{m_next}}</button>
  <button onclick='send("flip")' title='{{m_flip_tip}}'>{{m_flip}}</button>
  <button id='tvbtn' onclick='tvOpen()' title='{{m_tv_h}}'>{{m_tv}}</button>
  <button class='reboot' onclick='if(confirm("{{m_reboot_q}}"))send("reboot")'>{{m_reboot}}</button>
  <button class='erase' onclick='eraseAll()' title='{{m_erase_tip}}'>{{m_erase}}</button>
</div>

<label>{{m_interval}}: <span id='ival'>5</span>s</label><br>
<input type='range' min='1' max='20' value='5' id='slider'
        oninput='ival.innerText=this.value'
        onchange='setIntervalTime(this.value)'>

<h3 style='margin-top:10px'>
<a href='/setup'>{{m_l_setup}}</a> |
<a href='/files' id='lsd'>{{m_l_files}}</a> |
<span id='lsrv' style='display:none'><a href='/srvfiles'>{{m_l_srvfiles}}</a> |</span>
<a href='/prep'>{{m_l_prep}}</a> |
<a href='/edit'>{{m_l_edit}}</a> |
<a href='#' onclick='showOTA();return false;'>{{m_l_ota}}</a>
</h3>

<div id='progress'>
  <h3>{{m_fw}}</h3>
  <progress id='bar' value='0' max='100'></progress>
  <p id='pct'>0%</p>
</div>

<div id='tvbox'>
  <h3>{{m_tv_h}}</h3>
  <div id='tvstat'>…</div>
  <label>{{m_tv_pick}}</label>
  <select id='tvsel' onchange='tvSelect(this.value)'></select>
  <div class='button-row' style='justify-content:flex-start'>
    <button id='tvscan' onclick='tvScan()'>{{m_tv_scan}}</button>
    <button id='tvgo' class='tvon' onclick='tvCmd("start")'>{{m_tv_start}}</button>
    <button id='tvend' onclick='tvCmd("stop")'>{{m_tv_stop}}</button>
  </div>
  <p><small>{{m_tv_hint}}</small></p>
  <p><small>{{m_tv_ha}}</small></p>
  <button onclick='tvClose()'>{{m_close}}</button>
</div>

<div id='erasebox'>
  <h3>{{m_erase}}</h3>
  <pre id='eraseout'></pre>
  <button id='eraseclose' onclick='document.getElementById("erasebox").style.display="none"'>{{m_close}}</button>
</div>

<div class='logbar'>
  <label title='{{m_log_tip}}'>
    <input type='checkbox' id='dbg' onchange='setDebug(this.checked)'><span id='dbglbl'>{{m_log}}</span>
  </label>
  <a href='/debug.log' download='slideshow-debug.log'>{{m_log_dl}}</a>
  <span id='logsize'></span>
  <a href='#' onclick='clearLog();return false;'>{{m_log_clr}}</a>
</div>

<div id='weblog'><b>{{m_weblog}}</b></div>

<footer>
  <span id='wifi'>{{m_wifi}}: -</span>
  <span id='signal'>{{m_signal}}: -</span>
  <span>🌐 IP: <a id='ip' href='/'>-</a></span>
  <span class='copy'>&copy; 2026 by <a href='https://github.com/jeng37' title='github.com/jeng37'>Girst Patrick</a></span>
  <span title='{{VERDATE}}'>🏷️ v{{VER}}</span>
</footer>

<script>
let sliderBusy = false;
let dbgBusy = false;
// Zuletzt gesetzte Vorschau-Adresse selbst merken: der Browser schreibt img.src um
// (z.B. ":80" wird entfernt), ein Vergleich mit img.src loest sonst staendig neu aus
let shownUrl = '';
function showPreview(url){
  if (url == shownUrl) return;
  shownUrl = url;
  const preview = document.getElementById('preview');
  preview.style.opacity = 0;
  setTimeout(() => { preview.src = url; preview.style.opacity = 1; }, 200);
}
async function setDebug(on){
  dbgBusy = true;
  try{ await fetch('/control?cmd=debug&val='+(on?1:0)); }catch(e){}
  setTimeout(()=>{ dbgBusy = false; }, 800);
}
async function clearLog(){
  if(!confirm('{{m_log_clr_q}}')) return;
  try{ await fetch('/debug.clear'); }catch(e){}
}
async function update(){
  try{
    let r=await fetch('/state.json',{cache:'no-store'});
    let j=await r.json();
    const preview=document.getElementById('preview');
    const rel = (j.path ? j.path + '/' : '') + j.current + '.jpg';
    if (j.src == 'sd' && j.total > 0) {
      showPreview('/sd/file?path=' + encodeURIComponent('/' + rel));
    } else if (j.host && j.total > 0) {
      showPreview('http://' + j.host + '/' + rel);
    } else if (!j.host) {
      preview.alt = '{{m_no_host}}';
    } else {
      preview.alt = '{{m_no_img}}';
    }
    document.getElementById('status').innerText=
      '{{m_img}} '+j.current+' / '+j.total+' | {{m_interval}}: '+j.interval+'s'+(j.active?'':' | {{m_stopped}}')+
      ' | {{m_src}}: '+(j.src=='sd'?'💾 SD':'{{s_srv}}')+(j.srccfg=='sd'&&j.src!='sd'?' {{m_sd_missing}}':'')+
      (j.copy?' | {{m_copying}}':'');
    if(!sliderBusy){
      document.getElementById('slider').value=j.interval;
      document.getElementById('ival').innerText=j.interval;
    }
    if(!dbgBusy){
      document.getElementById('dbg').checked=!!j.debug;
      document.getElementById('dbglbl').className=j.debug?'dbgon':'';
      document.getElementById('weblog').className=j.debug?'debug':'';
    }
    document.getElementById('logsize').innerText='('+j.logkb+' {{m_kb_ram}}'+(j.crash?', {{m_crash}}':'')+')';
    // SD-Dateien nur mit eingelegter Karte, Server-Dateien nur mit eingetragenem Server
    const lsd=document.getElementById('lsd');
    lsd.className=j.sd?'':'off'; lsd.title=j.sd?'':'{{f_nosd_s}}';
    document.getElementById('lsrv').style.display=j.host?'':'none';
    document.getElementById('wifi').innerText='{{m_wifi}}: '+j.ssid;
    document.getElementById('signal').innerText='{{m_signal}}: '+j.rssi+' dBm';
    const ipa=document.getElementById('ip');
    ipa.textContent=j.ip;
    ipa.href='http://'+j.ip+'/';
  }catch(e){}
  setTimeout(update,1500);
}
async function weblog(){
  try{
    let r=await fetch('/log.txt',{cache:'no-store'});
    let t=await r.text();
    const logDiv=document.getElementById('weblog');
    const atBottom = logDiv.scrollTop + logDiv.clientHeight >= logDiv.scrollHeight - 20;
    if (logDiv.textContent !== t) {
      logDiv.textContent = t;
      if (atBottom) logDiv.scrollTop = logDiv.scrollHeight;
    }
  }catch(e){}
  setTimeout(weblog,1500);
}
async function send(cmd){ try{ await fetch('/control?cmd='+cmd); }catch(e){} }
async function setIntervalTime(v){
  sliderBusy = true;
  try{ await fetch('/control?cmd=setinterval&val='+v); }catch(e){}
  sliderBusy = false;
}
document.getElementById('slider').addEventListener('input',()=>{ sliderBusy = true; });
function showOTA(){
  const input=document.createElement('input');
  input.type='file'; input.accept='.bin';
  input.onchange=()=>{const file=input.files[0]; if(!file)return; uploadOTA(file);};
  input.click();
}
function uploadOTA(file){
  const box=document.getElementById('progress');
  const bar=document.getElementById('bar');
  const pct=document.getElementById('pct');
  box.style.display='block';
  bar.value=0; pct.innerText='0%';
  const xhr=new XMLHttpRequest();
  xhr.open('POST','/update',true);
  xhr.upload.onprogress=(e)=>{
    if(e.lengthComputable){
      const percent=Math.round((e.loaded/e.total)*100);
      bar.value=percent; pct.innerText=percent+'%';
    }
  };
  xhr.onload=()=>{
    if (xhr.status==200 && !/error/i.test(xhr.responseText)) {
      pct.innerText='{{m_restarting}}';
      setTimeout(()=>{location.reload();},8000);
    } else {
      pct.innerText='{{err}}: '+(xhr.status==401?'{{m_login_fail}}':'{{m_upd_fail}} ('+xhr.status+')');
      setTimeout(()=>{box.style.display='none';},6000);
    }
  };
  xhr.onerror=()=>{ pct.innerText='{{conn_lost}}'; };
  const formData=new FormData();
  formData.append('update',file,file.name);
  xhr.send(formData);
}
// ---------- FERNSEHER (DLNA) ----------
let tvTimer = null;
function tvOpen(){ document.getElementById('tvbox').style.display = 'block'; tvPoll(); }
function tvClose(){ document.getElementById('tvbox').style.display = 'none'; clearTimeout(tvTimer); tvTimer = null; }
async function tvPoll(){
  clearTimeout(tvTimer);
  try{
    const j = await (await fetch('/tv/state', {cache:'no-store'})).json();
    const sel = document.getElementById('tvsel');
    let h = '';
    if (!j.devices.length) h = '<option value="-1">' + (j.name ? j.name + ' ✓' : (j.scanning ? '{{m_tv_scanning}}' : '{{m_tv_nodev}}')) + '</option>';
    j.devices.forEach((d, i) => { h += '<option value="' + i + '"' + (d.sel ? ' selected' : '') + '>' + d.n.replace(/[<>&]/g, '') + (d.sel ? ' ✓' : '') + '</option>'; });
    if (j.devices.length && !j.devices.some(d => d.sel)) h = '<option value="-1" selected>{{m_tv_choose}}</option>' + h;
    if (sel.innerHTML != h && document.activeElement != sel) sel.innerHTML = h;
    const st = document.getElementById('tvstat');
    let t;
    if (!j.sta) t = '⚠️ {{m_tv_nosta}}';
    else if (j.scanning) t = '🔍 {{m_tv_scanning}}';
    else if (!j.name) t = '{{m_tv_nosel}}';
    else if (!j.active) t = '⏸ ' + j.name + ' – {{m_tv_off}}';
    else t = (j.ok ? '✅ ' : '⚠️ ') + (j.status || j.name);
    st.textContent = t;
    st.style.color = j.active ? (j.ok ? '#6f6' : '#fc6') : '#aaa';
    document.getElementById('tvscan').disabled = j.scanning || !j.sta;
    document.getElementById('tvgo').disabled = !j.name || j.active;
    document.getElementById('tvend').disabled = !j.active;
    document.getElementById('tvbtn').className = j.active ? 'tvon' : '';
  }catch(e){}
  if (document.getElementById('tvbox').style.display == 'block') tvTimer = setTimeout(tvPoll, 1500);
}
async function tvScan(){ try{ await fetch('/tv/scan'); }catch(e){} tvPoll(); }
async function tvSelect(i){ if (i < 0) return; try{ await fetch('/tv/select?i=' + i); }catch(e){} tvPoll(); }
async function tvCmd(c){
  try{ const r = await (await fetch('/tv/' + c)).text(); if (r != 'OK') alert(r); }catch(e){}
  tvPoll();
}
// Knopf gruen, wenn der TV mitlaeuft
(async () => { try{ const j = await (await fetch('/tv/state', {cache:'no-store'})).json(); document.getElementById('tvbtn').className = j.active ? 'tvon' : ''; }catch(e){} })();

// ---------- ALLES LOESCHEN: Server-Bilder loeschen + SD-Karte formatieren ----------
async function eraseAll(){
  let st = {}, sdi = {};
  try{ st = await (await fetch('/state.json',{cache:'no-store'})).json(); }catch(e){}
  try{ sdi = await (await fetch('/sd/info',{cache:'no-store'})).json(); }catch(e){}
  const hasSd = !!(sdi.present || sdi.unformatted);
  const dir = st.path ? '/' + st.path : '/';
  const srvUrl = st.host ? 'http://' + st.host + (dir == '/' ? '/' : dir + '/') : '';
  let msg = '{{m_erase_q}}' + '\n\n';
  if (hasSd) msg += '{{m_erase_q_sd}}' + '\n';
  if (srvUrl) msg += '{{m_erase_q_srv}}'.replace('%1', srvUrl) + '\n';
  msg += '{{m_erase_q_cfg}}' + '\n';
  msg += '\n' + '{{m_erase_q_end}}';
  if (!confirm(msg)) return;
  const word = '{{m_erase_word}}';
  const t = prompt('{{m_erase_prompt}}'.replace('%1', word));
  if (t === null || t.trim().toUpperCase() !== word.toUpperCase()){ alert('{{m_erase_abort}}'); return; }

  const box = document.getElementById('erasebox'), out = document.getElementById('eraseout');
  const close = document.getElementById('eraseclose');
  const line = s => { out.textContent += s + '\n'; };
  out.textContent = ''; close.style.display = 'none'; box.style.display = 'block';
  line('{{m_erase_run}}');

  // 1. Server: alle Bilder im Bildordner loeschen (nur mit dem ESP32-Bildserver moeglich)
  if (srvUrl){
    try{
      // Bildserver auf dem eingestellten Port oder (neben Apache & Co.) auf Port 8080 / 8099
      let api = '';
      const ip = st.host.replace(/:\d+$/, '');
      for (const b of ['http://' + st.host, 'http://' + ip + ':8080', 'http://' + ip + ':8099']){
        try{
          const c0 = new AbortController(), t0 = setTimeout(() => c0.abort(), 2500);
          const j = await (await fetch(b + '/api/info', {signal:c0.signal})).json();
          clearTimeout(t0);
          if (j.app == 'esp32-bildserver'){ api = b; break; }
        }catch(e){}
      }
      if (!api) throw new Error('noapi');
      const c = new AbortController(), tm = setTimeout(() => c.abort(), 8000);
      const r = await fetch(api + '/api/clear?dir=' + encodeURIComponent(dir), {method:'POST', signal:c.signal});
      clearTimeout(tm);
      const tx = await r.text();
      // 4K-Versionen fuer den Fernseher im Unterordner tv/ ebenfalls loeschen
      let ntv = 0;
      try{
        const r2 = await fetch(api + '/api/clear?dir=' + encodeURIComponent((dir == '/' ? '' : dir) + '/tv'), {method:'POST'});
        ntv = parseInt((await r2.text()).replace(/^OK\s*/, ''), 10) || 0;
      }catch(e){}
      if (r.ok && /^OK/.test(tx)) line('{{m_erase_srv_ok}}'.replace('%1', (parseInt(tx.replace(/^OK\s*/, ''), 10) || 0) + ntv));
      else line('{{m_erase_srv_no}}'.replace('%1', st.host) + ' (' + tx + ')');
    }catch(e){ line('{{m_erase_srv_no}}'.replace('%1', st.host)); }
  }

  // 2. Im Geraet: Einstellungen zuruecksetzen + SD formatieren + Neustart
  const fr = new FormData();
  fr.append('confirm', 'WERKSRESET');
  fr.append('sd', hasSd ? '1' : '0');
  let r2 = '';
  try{ r2 = await (await fetch('/factoryreset', {method:'POST', body:fr})).text(); }catch(e){ r2 = '{{conn_lost}}'; }
  if (/^OK/.test(r2)){
    line('{{m_erase_cfg_ok}}');
    if (r2 == 'OK FMT'){
      line('{{m_erase_sd_wait}}');
      // warten, bis die Formatierung fertig ist (danach startet das Geraet neu)
      for (let i = 0; i < 900; i++){
        await new Promise(res => setTimeout(res, 1000));
        let j = null;
        try{ j = await (await fetch('/sd/info',{cache:'no-store'})).json(); }catch(e){ break; }
        if (!j.fmt.running){ line('{{m_erase_sd_ok}}' + (j.fmt.msg ? ' – ' + j.fmt.msg : '')); break; }
      }
    } else if (hasSd) line('{{m_erase_sd_err}}'.replace('%1', ''));
    line('{{m_erase_restart}}');
    line('');
    line('{{m_erase_after}}');
  } else {
    line('{{m_erase_cfg_err}}'.replace('%1', r2));
  }
  line('{{m_erase_done}}');
  close.style.display = 'inline-block';
}

update(); weblog();
</script>
</body></html>
)rawliteral";

// ============================================================
// 📶 SETUP-SEITE (Ersteinrichtung + WLAN/Server aendern)
// ============================================================
static const char SETUP_CSS[] PROGMEM = R"css(
body{background:#0b0b0b;color:#8aff8a;font-family:'Segoe UI',sans-serif;margin:0;padding:16px}
.box{max-width:620px;margin:auto}
h2{color:#7fffd4;text-align:center;margin:8px 0 4px}
.hint{text-align:center;color:#888;font-size:13px;margin:0 0 6px}
label{display:block;margin-top:10px;font-size:14px}
input,select{width:100%;box-sizing:border-box;padding:9px;margin-top:4px;background:#222;color:#fff;border:1px solid #555;border-radius:6px;font-size:16px}
input:focus,select:focus{outline:none;border-color:#2a2}
fieldset{border:1px solid #2f2f2f;border-radius:10px;margin-top:16px;padding:6px 14px 14px;background:#111}
legend{color:#7fffd4;padding:0 8px;font-size:17px;font-weight:600}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:0 12px}
.sub{margin-top:14px;padding-top:8px;border-top:1px dashed #333;color:#7fffd4;font-size:15px}
.hi{display:inline-block;width:17px;height:17px;line-height:17px;text-align:center;border-radius:50%;background:#1d3a2c;color:#7fffd4;font-size:12px;cursor:help;margin-left:4px;font-style:normal;font-weight:normal;user-select:none}
.hi:hover{background:#2a5a40}
.ht,.gt{display:none;color:#9cb;font-size:12.5px;margin:4px 0 2px;line-height:1.4}
.gt{margin:0 0 6px}
.net{display:flex;justify-content:space-between;padding:8px;margin:4px 0;background:#161616;border:1px solid #333;border-radius:6px;cursor:pointer}
.net:hover{background:#222}
button{width:100%;margin-top:18px;padding:12px;background:#143;color:#8aff8a;border:1px solid #2a2;border-radius:8px;font-size:17px;cursor:pointer}
button:hover{background:#1a5a2a}
small{color:#888}
a{color:#5f5}
.err{color:#f66}.ok{color:#6f6}
.rad{display:flex;align-items:center;gap:10px;padding:10px;margin:6px 0;background:#161616;border:1px solid #333;border-radius:6px;cursor:pointer}
.rad input{width:auto;margin:0;transform:scale(1.3)}
.rad.dis{opacity:.4;cursor:not-allowed}
.rad small{margin-left:auto}
input[type=range]{padding:0;accent-color:#2a2;background:transparent;border:0}
.rl{display:flex;justify-content:space-between;font-size:12px;color:#888;margin-top:-2px}
)css";

// ------------------------------------------------------------
// Copyright – unten auf jeder Seite, Name oeffnet eine E-Mail
// ------------------------------------------------------------
static const char COPYRIGHT_HTML[] PROGMEM =
  "<div class='copy' style='text-align:center;font-size:12px;color:#888;margin:14px 0 6px'>"
  "&copy; 2026 by <a href='https://github.com/jeng37' "
  "style='color:#5f5' title='github.com/jeng37'>Girst Patrick</a> &middot; v" FW_VERSION "</div>";

// ------------------------------------------------------------
// Sprachauswahl (wird auf allen Seiten gleich eingesetzt)
// ------------------------------------------------------------
String langSelect(const char *cls) {
  String h = String("<select class='") + cls + "' title='Sprache / Language / Langue' "
             "onchange=\"fetch('/lang?l='+this.value).then(()=>location.reload())\">";
  for (int i = 0; i < LANG_COUNT; i++) {
    h += String("<option value='") + LANG_CODES[i] + "'" + (uiLang == i ? " selected" : "") + ">" +
         LANG_NAMES[i] + "</option>";
  }
  h += "</select>";
  return h;
}

// Datei-Manager-Seite: "sd" (/files) oder "srv" (/srvfiles)
static const char *fmMode = "sd";

// Vorlage senden: {{schluessel}} -> Text in der eingestellten Sprache
void sendTemplate(const char *tpl) {
  String out;
  out.reserve(strlen(tpl) + 3072);
  const char *p = tpl;
  char key[32];
  for (;;) {
    const char *a = strstr(p, "{{");
    if (!a) { out += p; break; }
    const char *b = strstr(a + 2, "}}");
    if (!b || b - a - 2 >= (int)sizeof(key)) { out += p; break; }
    out.concat(p, a - p);
    memcpy(key, a + 2, b - a - 2);
    key[b - a - 2] = 0;
    if (!strcmp(key, "LANG")) out += LANG_CODES[uiLang];
    else if (!strcmp(key, "LANGSEL")) out += langSelect("langsel");
    else if (!strcmp(key, "ROT")) out += String(ROTATION);   // Display-Rotation (Bilder vorbereiten)
    else if (!strcmp(key, "COPY")) out += COPYRIGHT_HTML;     // (c) unten auf der Seite
    else if (!strcmp(key, "FMODE")) out += fmMode;            // Datei-Manager: SD oder Server
    else if (!strcmp(key, "VER")) out += FW_VERSION;           // Firmware-Version
    else if (!strcmp(key, "BLUR")) out += String(blurLevel);   // Hintergrund-Unschaerfe 1..3
    else if (!strcmp(key, "VERDATE")) out += FW_DATE;
    else out += T(key);
    p = b + 2;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html", out);
}

String pageHead(const String &title) {
  String h;
  h.reserve(1400);
  h += String("<!DOCTYPE html><html lang='") + LANG_CODES[uiLang] + "'><head><meta charset='UTF-8'>"
       "<meta name='viewport' content='width=device-width,initial-scale=1'><title>";
  h += title;
  h += "</title><style>";
  h += SETUP_CSS;
  h += "</style></head><body><div class='box'>";
  return h;
}

// ---- Konfiguration: Feld / Gruppe mit Erklaerung (Maus darueber oder ⓘ antippen) ----
static String helpIcon() { return "<span class='hi' onclick='return hlp(this)'>i</span>"; }

static String cfgField(const char *label, const char *tipKey, const String &input) {
  const String t = htmlEscape(T(tipKey));
  return String("<label title='") + t + "'>" + label + helpIcon() + input + "<small class='ht'>" + t + "</small></label>";
}

static String cfgInput(const char *label, const char *tipKey, const char *name, const String &value,
                       const char *extra = "") {
  return cfgField(label, tipKey, String("<input name='") + name + "' value='" + htmlEscape(value) + "' " + extra + ">");
}

static String cfgGroup(const char *legendKey, const char *tipKey) {
  const String t = htmlEscape(T(tipKey));
  return String("<fieldset><legend title='") + t + "'>" + T(legendKey) + helpIcon() + "</legend><small class='gt'>" + t + "</small>";
}

// Erste Seite, solange keine Sprache gewaehlt ist (Ersteinrichtung / nach "Alles loeschen")
void sendLangPage() {
  String h = pageHead("Sprache / Language / Langue");
  h += "<h2>🌐 Sprache wählen<br>Choose your language<br>Choisissez la langue</h2>";
  for (int i = 0; i < LANG_COUNT; i++) {
    h += String("<button onclick=\"fetch('/lang?l=") + LANG_CODES[i] +
         "').then(()=>location.reload())\">" + LANG_NAMES[i] + "</button>";
  }
  h += "</div>";
  h += COPYRIGHT_HTML;
  h += "</body></html>";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html", h);
}

void sendSetupPage(const String &msg) {
  if (!langChosen) { sendLangPage(); return; }
  String h = pageHead(T("s_title"));
  h.reserve(14000);
  h += String("<h2>") + T("s_h") + "</h2>";
  h += String("<p class='hint'>") + T("s_help_hint") + "</p>";
  if (firstSetup) h += String("<p>") + T("s_welcome") + "</p>";
  h += msg;

  // ---- 1. Sprache (sofort aktiv, nicht Teil des Formulars) ----
  h += cfgGroup("lang3", "s_tip_lang") + langSelect("") + "</fieldset>";

  h += "<form method='post' action='/setupsave'>";

  // ---- 2. WLAN ----
  h += cfgGroup("s_g_wifi", "s_tip_wifi");
  h += String("<div class='sub' style='border:0;margin-top:4px;padding-top:0'>") + T("s_nets") + "</div>";
  if (scanListHtml.length()) h += scanListHtml;
  else h += String("<small>") + (scanDone ? T("s_no_nets") : T("s_not_scanned")) + "</small>";
  h += String("<p style='margin:6px 0'><a href='/scan'>") + T("s_rescan") + "</a></p>";
  h += "<div class='grid'>";
  h += cfgInput("SSID", "s_tip_ssid", "ssid", WIFI_SSID, "id='ssid' required maxlength='32'");
  h += cfgField(T("s_pass"), "s_tip_pass", String("<input name='pass' id='pass' type='password' maxlength='64' placeholder='") +
                (WIFI_PASSWORD.length() ? T("s_pass_keep") : T("s_pass_open")) + "'>");
  h += "</div></fieldset>";

  // ---- 3. Bilder: Quelle + Server + Ordner ----
  const bool sdNow = sdReady;
  h += cfgGroup("s_g_img", "s_tip_img");
  {
    const String t = htmlEscape(T("s_tip_src"));
    h += String("<div class='sub' style='border:0;margin-top:4px;padding-top:0' title='") + t + "'>" + T("s_src") + helpIcon() +
         "<small class='ht'>" + t + "</small></div>";
  }
  h += String("<label class='rad'><input type='radio' name='src' value='server'") +
       (!sourceSD || !sdNow ? " checked" : "") + ">" + T("s_srv") + " <small>" + T("s_srv_sub") + "</small></label>";
  h += String("<label class='rad") + (sdNow ? "" : " dis") + "' id='sdrad'><input type='radio' name='src' value='sd' id='srcsd'" +
       (sourceSD && sdNow ? " checked" : "") + (sdNow ? "" : " disabled") + ">" + T("s_sd") + " <small id='sdstate'>" +
       (sdNow ? htmlEscape(sdTypeText) + ", " + String((double)sdTotalBytes / 1073741824.0, 1) + " " + T("f_gb")
              : String(sdUnformatted ? T("s_sd_unf") : T("s_sd_none"))) + "</small></label>";
  h += String("<div class='sub'>") + T("s_server") + "</div><div class='grid'>";
  h += cfgInput(T("s_host"), "s_tip_host", "host", HOST_IP, "placeholder='192.168.1.174'");
  h += cfgInput(T("s_port"), "s_tip_port", "port", String(HOST_PORT), "type='number' min='1' max='65535'");
  h += "</div>";
  h += String("<div class='sub'>") + T("s_g_folder") + "</div><div class='grid'>";
  h += cfgInput(T("s_path"), "s_tip_path", "path", HOST_PATH, (String("placeholder='") + T("s_path_ph") + "'").c_str());
  h += cfgInput(T("s_maxi"), "s_tip_maxi", "maxi", String(MAX_IMAGES), "type='number' min='1' max='999'");
  h += "</div>";
  h += String("<small>") + T("s_sd_hint") + " <a href='/files'>" + T("s_fm") + "</a>";
  if (HOST_IP.length()) h += String(" · <a href='/srvfiles'>") + T("m_l_srvfiles") + "</a>";
  h += "</small></fieldset>";

  // ---- 4. Anzeige ----
  h += cfgGroup("s_g_disp", "s_tip_disp");
  h += "<div class='grid'>";
  h += cfgInput(T("s_ival"), "s_tip_ival", "ival", String(slideInterval), "type='number' min='1' max='3600'");
  {
    String sel = "<select name='rot'>";
    const char *rotKeys[] = {"s_rot0", "s_rot1", "s_rot2", "s_rot3"};
    for (int i = 0; i < 4; i++)
      sel += "<option value='" + String(i) + "'" + (ROTATION == i ? " selected" : "") + ">" + T(rotKeys[i]) + "</option>";
    sel += "</select>";
    h += cfgField(T("s_rot"), "s_tip_rot", sel);
  }
  h += "</div>";
  {
    String sel = "<select name='fill'>";
    const char *fk[] = {"s_fill0", "s_fill1", "s_fill2"};
    const int order[] = {2, 1, 0};
    for (int k = 0; k < 3; k++) {
      const int i = order[k];
      sel += "<option value='" + String(i) + "'" + (fitMode == i ? " selected" : "") + ">" + T(fk[i]) + "</option>";
    }
    sel += "</select>";
    h += cfgField(T("s_fill"), "s_tip_fill", sel);
  }
  {
    // Schieber: Hintergrund-Unschaerfe (nur fuer "ganzes Bild + unscharfer Hintergrund")
    String r = String("<input type='range' name='blur' min='1' max='3' step='1' value='") + String(blurLevel) +
               "' oninput='blurLbl(this.value)'><div class='rl'><span>" + T("s_blur1") + "</span><span>" + T("s_blur2") +
               "</span><span>" + T("s_blur3") + "</span></div>";
    h += String("<div id='blurrow'>") + cfgField((String(T("s_blur")) + ": <b id='blurv'></b>").c_str(), "s_tip_blur", r) + "</div>";
  }
  h += "</fieldset>";

  // ---- 5. Geraet & Netzwerk ----
  h += cfgGroup("s_g_dev", "s_tip_dev");
  h += cfgInput(T("s_name"), "s_tip_name", "name", DEVICE_NAME, "maxlength='31'");
  {
    const String t = htmlEscape(T("s_tip_static"));
    h += String("<div class='sub' title='") + t + "'>" + T("s_static") + " <small>" + T("s_static_hint") + "</small>" + helpIcon() +
         "<small class='ht'>" + t + "</small></div>";
  }
  h += "<div class='grid'>";
  h += cfgInput(T("s_ip"), "s_tip_ip", "lip", LOCAL_IP, "placeholder='192.168.1.185'");
  h += cfgInput(T("s_gw"), "s_tip_gw", "gw", GATEWAY, "placeholder='192.168.1.1'");
  h += cfgInput(T("s_sn"), "s_tip_sn", "sn", SUBNET, "placeholder='255.255.255.0'");
  h += "</div></fieldset>";

  h += String("<button title='") + htmlEscape(T("s_tip_save")) + "'>" + T("s_save") + "</button></form>";
  h += String("<p style='text-align:center'><small><a href='/edit' title='") + htmlEscape(T("s_tip_edit")) + "'>" + T("s_edit") + "</a>";
  if (!apMode) h += String(" | <a href='/'>") + T("s_to_show") + "</a>";
  h += "</small></p></div>";
  h += "<script>"
       // ⓘ antippen (Handy): Erklaerung auf-/zuklappen
       // Unschaerfe-Schieber: Beschriftung + nur bei "ganzes Bild + Hintergrund" sichtbar
       "const BL=['','" + String(T("s_blur1")) + "','" + String(T("s_blur2")) + "','" + String(T("s_blur3")) + "'];"
       "function blurLbl(v){document.getElementById('blurv').textContent=BL[v];}"
       "function blurShow(){document.getElementById('blurrow').style.display="
       "document.querySelector('select[name=fill]').value=='2'?'':'none';}"
       "blurLbl(document.querySelector('input[name=blur]').value);blurShow();"
       "document.querySelector('select[name=fill]').onchange=blurShow;"
       "function hlp(e){const l=e.closest('label')||e.closest('.sub');"
       "const s=l?l.querySelector('.ht'):e.closest('fieldset').querySelector('.gt');"
       "if(s)s.style.display=s.style.display=='block'?'none':'block';return false;}"
       "document.querySelectorAll('.net').forEach(e=>e.onclick=()=>{"
       "document.getElementById('ssid').value=e.dataset.s;"
       "document.getElementById('pass').focus();});"
       // SD-Karte live pruefen: Schalter aktivieren/deaktivieren
       "async function sdPoll(){try{const j=await(await fetch('/sd/info',{cache:'no-store'})).json();"
       "const r=document.getElementById('srcsd'),l=document.getElementById('sdrad');"
       "r.disabled=!j.present;l.className='rad'+(j.present?'':' dis');"
       "if(!j.present&&r.checked){r.checked=false;document.querySelector('input[value=server]').checked=true;}"
       "document.getElementById('sdstate').textContent=j.present?(j.type+', '+(j.total/1024).toFixed(1)+' ";
  h += T("f_gb");
  h += "'):(j.unformatted?'";
  h += T("s_sd_unf");
  h += "':(j.fmt.running?'";
  h += T("s_sd_fmt");
  h += "':'";
  h += T("s_sd_none");
  h += "'));}catch(e){}setTimeout(sdPoll,3000);}sdPoll();</script>";
  h += COPYRIGHT_HTML;
  h += "</body></html>";

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html", h);
}

static int argInt(const char *name, int def, int lo, int hi) {
  String v = server.arg(name);
  v.trim();
  if (v.isEmpty()) return def;
  int x = v.toInt();
  return x < lo ? lo : (x > hi ? hi : x);
}

void handleSetupSave() {
  String ssid = cleanLine(server.arg("ssid"));
  if (ssid.isEmpty() || ssid.length() > 32) {
    sendSetupPage(String("<p class='err'>") + T("s_e_ssid") + "</p>");
    return;
  }
  String pass = server.arg("pass");
  pass.replace("\r", "");
  pass.replace("\n", "");
  bool keepPass = pass.isEmpty() && ssid == WIFI_SSID;
  if (!keepPass && pass.length() > 0 && pass.length() < 8) {
    sendSetupPage(String("<p class='err'>") + T("s_e_pass") + "</p>");
    return;
  }

  String lip = cleanLine(server.arg("lip"));
  String gw  = cleanLine(server.arg("gw"));
  String sn  = cleanLine(server.arg("sn"));
  IPAddress test;
  if ((lip.length() && !test.fromString(lip)) || (gw.length() && !test.fromString(gw)) ||
      (sn.length() && !test.fromString(sn))) {
    sendSetupPage(String("<p class='err'>") + T("s_e_ip") + "</p>");
    return;
  }

  String name = cleanLine(server.arg("name"));

  if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
    if (!keepPass) WIFI_PASSWORD = pass;
    WIFI_SSID     = ssid;
    HOST_IP       = cleanLine(server.arg("host"));
    HOST_PORT     = argInt("port", 8080, 1, 65535);
    HOST_PATH     = trimSlashes(cleanLine(server.arg("path")));
    MAX_IMAGES    = argInt("maxi", 50, 1, 999);
    slideInterval = argInt("ival", 10, 1, 3600);
    ROTATION      = argInt("rot", 0, 0, 3);
    fitMode       = argInt("fill", PIPE_FIT_BLUR, 0, 2);
    blurLevel     = argInt("blur", 2, 1, 3);
    if (name.length()) DEVICE_NAME = name;
    LOCAL_IP = lip;
    GATEWAY  = gw;
    SUBNET   = sn;
    sourceSD = server.arg("src") == "sd" && sdReady;   // SD nur mit eingelegter Karte
    xSemaphoreGive(dataMutex);
  }

  logln(TF("l_setup_recv", {ssid}));
  if (!saveConfig()) {
    sendSetupPage(String("<p class='err'>") + T("s_e_save") + "</p>");
    return;
  }

  String target = staticIpConfigured()
                    ? String("<a href='http://" + LOCAL_IP + "/'>http://" + LOCAL_IP + "</a>")
                    : String(T("s_saved_dhcp"));

  String h = pageHead(T("s_saved_t"));
  h += String("<h2>") + T("s_saved_h") + "</h2>"
       "<p>" + T("s_saved_1") + " <b>" + htmlEscape(ssid) + "</b>.</p>"
       "<p>" + T("s_saved_2") + "<br>" + T("s_saved_3") + " " + target + ".</p>"
       "<p><small>" + T("s_saved_4") + " <b>" + String(AP_SSID) + "</b> " + T("s_saved_5") +
       "</small></p></div>" + String(COPYRIGHT_HTML) + "</body></html>";
  server.send(200, "text/html", h);

  scheduleRestart(4000);
}

// ============================================================
// 📁 DATEI-MANAGER fuer die SD-Karte (/files)
// ============================================================
static const char FILES_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='{{LANG}}'>
<head>
<meta charset='UTF-8'>
<meta name='viewport' content='width=device-width,initial-scale=1'>
<title>{{f_title}}</title>
<style>
body{background:#0b0b0b;color:#8aff8a;font-family:'Segoe UI',sans-serif;margin:0;padding:14px}
.box{max-width:960px;margin:auto}
h2{color:#7fffd4;margin:6px 0 10px}
a{color:#5f5;text-decoration:none}a:hover{text-decoration:underline}
a.off{color:#666;pointer-events:none;cursor:default}
.card{background:#121212;border:1px solid #2a2a2a;border-radius:10px;padding:12px;margin-bottom:12px}
.bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
button,.btn{background:#222;color:#8aff8a;border:1px solid #555;border-radius:8px;padding:8px 12px;cursor:pointer;font-size:14px}
button:hover:not(:disabled){background:#333}
button:disabled{opacity:.4;cursor:not-allowed}
button.del{color:#f88;border-color:#733}
.crumbs a{margin-right:4px}
table{width:100%;border-collapse:collapse;margin-top:8px}
td,th{padding:7px 6px;border-bottom:1px solid #222;text-align:left;font-size:14px;vertical-align:middle}
th{color:#7fffd4;font-weight:normal}
td.sz{text-align:right;white-space:nowrap;color:#aaa}
td.tv{white-space:nowrap;font-size:13px}
td.act{text-align:right;white-space:nowrap}
td.act button,td.act a.btn{padding:4px 8px;margin-left:4px;display:inline-block;font-size:14px}
td img.th{width:64px;height:38px;object-fit:cover;border-radius:4px;background:#000;vertical-align:middle;margin-right:8px}
tr:hover td{background:#151515}
.meter{height:10px;background:#222;border-radius:5px;overflow:hidden;margin-top:6px}
.meter div{height:100%;background:#2a2;width:0}
#drop{border:2px dashed #444;border-radius:10px;padding:16px;text-align:center;color:#888;margin-top:10px;cursor:pointer}
#drop.over{border-color:#2f2;color:#8f8}
#uplist div{font-size:13px;margin-top:4px}
.chk{display:block;margin-top:8px;cursor:pointer}
.chk input{accent-color:#0f0;transform:scale(1.2);margin-right:6px}
.err{color:#f66}.ok{color:#6f6}.warn{color:#fc6}
small{color:#888}
.hide{display:none}
.langsel{background:#222;color:#8aff8a;border:1px solid #555;border-radius:8px;padding:5px 8px;font-size:14px;cursor:pointer;float:right}
@media (max-width:600px){ td img.th{display:none} th.tvh,td.tv{font-size:12px} }
</style>
</head>
<body><div class='box'>
{{LANGSEL}}
<h2 id='h2'></h2>
<p><a href='/'>{{f_back}}</a> | <a href='/setup'>{{f_setup}}</a> | <a href='/prep'>{{m_l_prep}}</a><span id='other'></span></p>

<div class='card'>
  <div id='info'>{{f_checking}}</div>
  <div class='meter' id='meterbox'><div id='usage'></div></div>
  <div id='srcinfo' style='margin-top:8px'></div>
</div>

<div id='nosd' class='card warn hide'>{{f_nosd}}</div>
<div id='unf' class='card warn hide'></div>
<div id='nosrv' class='card warn hide'></div>

<div class='card' id='main'>
  <div class='bar'><span class='crumbs' id='crumbs'></span></div>
  <div class='bar' style='margin-top:10px'>
    <button id='bup' onclick='pick()'>{{f_up}}</button>
    <button id='bdir' onclick='mkdir()'>{{f_mkdir}}</button>
    <button id='bref' onclick='list()'>{{f_refresh}}</button>
    <button id='bdelall' class='del' onclick='delAll()'>{{f_delall}}</button>
  </div>
  <label class='chk'><input type='checkbox' id='prep' checked><span id='lprep'></span></label>
  <label class='chk' id='ltv'><input type='checkbox' id='tv4k' checked>{{f_tv4k}}</label>
  <div id='drop'>{{f_drop}}</div>
  <div id='uplist'></div>
  <div id='tvnote' style='margin-top:8px'></div>
  <table><thead><tr><th>{{f_name}}</th><th style='text-align:right'>{{f_size}}</th><th class='tvh'>{{f_tv_col}}</th><th></th></tr></thead>
  <tbody id='rows'></tbody></table>
</div>

<div class='card' id='cardcopy'>
  <b>{{f_copy_h}}</b><br>
  <small>{{f_copy_1}} <span id='cpinfo'>1.jpg … n.jpg</span> {{f_copy_2}}</small>
  <div class='bar' style='margin-top:8px'>
    <button id='bcopy' onclick='copyStart()'>{{f_copy_btn}}</button>
    <button id='bcancel' onclick='copyStop()' style='display:none'>{{f_cancel}}</button>
    <span id='cpstate'></span>
  </div>
  <div class='meter'><div id='cpbar'></div></div>
</div>

<div class='card' id='cardfmt'>
  <b>{{f_fmt_h}}</b><br>
  <small>{{f_fmt_txt}}</small>
  <div class='bar' style='margin-top:8px'>
    <button id='bfmt' class='del' onclick='format()'>{{f_fmt_btn}}</button>
    <span id='fmtstate'></span>
  </div>
</div>
</div>

<script>
// Gleiche Seite fuer SD-Karte (/files) und PC-Server (/srvfiles).
// Display-Bild [Ordner]/N.jpg und TV-Bild [Ordner]/tv/N.jpg werden als Paar behandelt.
const MODE = '{{FMODE}}';                       // 'sd' oder 'srv'
const SRV = MODE == 'srv';
const TVDIR = 'tv';
let dir = null, present = false, st = null, api = '', apiTried = 0, nums = [];
const $ = id => document.getElementById(id);
const enc = encodeURIComponent;
function fmt(b){ if(b<1024) return b+' B'; if(b<1048576) return (b/1024).toFixed(1)+' KB'; return (b/1048576).toFixed(1)+' MB'; }
function esc(s){ return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c])); }
function join(d,n){ return d=='/' ? '/'+n : d+'/'+n; }
function jsq(s){ return JSON.stringify(s).replace(/'/g,"&#39;"); }
function encPath(p){ return p.split('/').map(enc).join('/'); }
function nextNum(){ return (nums.length ? Math.max.apply(null, nums) : 0) + 1; }

document.title = SRV ? '{{f_srv_title}}' : '{{f_title}}';
$('h2').textContent = SRV ? '{{f_srv_h}}' : '{{f_h}}';
if (SRV){ $('cardcopy').classList.add('hide'); $('cardfmt').classList.add('hide'); $('meterbox').classList.add('hide'); }

// ---------- Speicher-Zugriff: SD (Display) oder Bildserver (PC) ----------
async function postTxt(u, body){ const r = await fetch(u, {method:'POST', body: body || ''}); return r.text(); }
const B = SRV ? {
  list: async d => (await fetch(api + '/api/list?dir=' + enc(d), {cache:'no-store'})).json(),
  del:  async p => postTxt(api + '/api/delete?path=' + enc(p)),
  delAll: async d => { await postTxt(api + '/api/clear?dir=' + enc(d)); await postTxt(api + '/api/clear?dir=' + enc(join(d, TVDIR))); return 'OK'; },
  mkdir: async p => postTxt(api + '/api/mkdir?path=' + enc(p)),
  url:  p => 'http://' + st.host + encPath(p),
  dl:   p => 'http://' + st.host + encPath(p),
  upload: (d, name, blob, onp) => xhr(api + '/api/upload?dir=' + enc(d) + '&name=' + enc(name), blob, onp)
} : {
  list: async d => (await fetch('/sd/list?dir=' + enc(d), {cache:'no-store'})).json(),
  del:  async p => (await fetch('/sd/delete?path=' + enc(p))).text(),
  delAll: async d => (await fetch('/sd/delete?all=1&path=' + enc(d))).text(),
  mkdir: async p => (await fetch('/sd/mkdir?path=' + enc(p))).text(),
  url:  p => '/sd/file?path=' + enc(p),
  dl:   p => '/sd/file?dl=1&path=' + enc(p),
  upload: (d, name, blob, onp) => { const fd = new FormData(); fd.append('file', blob, name); return xhr('/sd/upload?dir=' + enc(d), fd, onp); }
};
function xhr(url, body, onp){
  return new Promise((res, rej) => {
    const x = new XMLHttpRequest();
    x.open('POST', url, true);
    x.timeout = 120000;
    x.upload.onprogress = e => { if (e.lengthComputable && onp) onp(e.loaded / e.total); };
    x.onload = () => (x.status == 200 && x.responseText == 'OK') ? res() : rej(new Error(x.responseText || ('HTTP ' + x.status)));
    x.onerror = x.ontimeout = () => rej(new Error('{{conn_lost}}'));
    x.send(body);
  });
}
// Bildserver suchen: eingestellter Port, sonst 8080 / 8099 (neben Apache & Co.)
async function findApi(){
  const ip = st.host.replace(/:\d+$/, '');
  for (const b of ['http://' + st.host, 'http://' + ip + ':8080', 'http://' + ip + ':8099']){
    try{
      const c = new AbortController(), t = setTimeout(() => c.abort(), 2500);
      const j = await (await fetch(b + '/api/info', {signal:c.signal})).json();
      clearTimeout(t);
      if (j.app == 'esp32-bildserver' && !j.readonly) return b;
    }catch(e){}
  }
  return '';
}

// ---------- Status ----------
function setEnabled(on){
  $('main').style.opacity = on ? 1 : .4;
  ['bup','bdir','bref','bdelall'].forEach(id => $(id).disabled = !on);
}
async function info(){
  let j = null;
  try{ j = await (await fetch('/sd/info',{cache:'no-store'})).json(); }catch(e){}
  try{ st = await (await fetch('/state.json',{cache:'no-store'})).json(); }catch(e){}
  if (j){
    const was = present;
    const p = j.path ? '/'+j.path+'/' : '/';
    if (dir === null) dir = j.path ? '/' + j.path : '/';      // direkt im Bildordner starten
    $('srcinfo').innerHTML = '{{f_srcinfo}}: <b>'+(j.src=='sd'?'{{s_sd}}':'{{s_srv}}')+'</b>'
      + (j.srccfg=='sd'&&j.src!='sd' ? ' <span class=err>{{f_sd_missing}}</span>' : '')
      + ' – {{f_read_from}} <b>'+esc(p)+'</b>1.jpg, 2.jpg, … + <b>'+esc(p)+'tv/</b> (4K)';
    // Link zur jeweils anderen Ansicht
    let o = '';
    if (SRV) o = ' | <a href=\'/files\'' + (j.present ? '' : ' class=off title=\'{{f_nosd_s}}\'') + '>{{m_l_files}}</a>';
    else if (st && st.host) o = ' | <a href=\'/srvfiles\'>{{m_l_srvfiles}}</a>';
    if ($('other').innerHTML != o) $('other').innerHTML = o;

    if (!SRV){
      present = j.present;
      $('nosd').classList.toggle('hide', !!(present || j.unformatted || j.fmt.running));
      $('unf').classList.toggle('hide', !(j.unformatted && !j.fmt.running));
      $('unf').innerHTML = '{{f_unf_1}} ('+esc(j.type)+', '+(j.raw/1024).toFixed(1)+' {{f_gb}}), {{f_unf_2}}';
      $('bfmt').disabled = j.fmt.running || j.copy.running || !(present || j.unformatted);
      $('fmtstate').innerHTML = j.fmt.running ? '⏳ '+esc(j.fmt.msg) : esc(j.fmt.msg||'');
      if (j.fmt.running) window._fmtWas = true;
      else if (window._fmtWas) { window._fmtWas = false; list(); }
      $('info').innerHTML = present
        ? '💾 <b>'+esc(j.type)+'</b> – '+(j.total/1024).toFixed(2)+' {{f_gb}}, {{f_used}} '+(j.used/1024).toFixed(2)+' {{f_gb}}, {{f_free}} '+((j.total-j.used)/1024).toFixed(2)+' {{f_gb}}'
        : '💾 <span class=err>{{f_nosd_s}}</span>';
      $('usage').style.width = present && j.total ? (100*j.used/j.total)+'%' : '0';
      $('cpinfo').textContent = p+'1.jpg … '+p+j.max+'.jpg';
      const c = j.copy;
      $('bcopy').disabled = !present || c.running;
      $('bcancel').style.display = c.running ? '' : 'none';
      $('cpbar').style.width = c.running ? (100*c.pos/j.max)+'%' : (c.msg?'100%':'0');
      $('cpstate').innerHTML = c.running
        ? '{{f_img}} '+c.pos+' / '+j.max+' – '+c.ok+' {{f_copied}}, '+c.missing+' {{f_not_srv}}, '+c.fail+' {{f_errors}}'
        : esc(c.msg||'');
      if (c.running) window._copyWas = true;
      else if (window._copyWas) { window._copyWas = false; list(); }
      setEnabled(present);
      if (present && !was) list();
      if (!present) $('rows').innerHTML = '';
    }
  }
  if (SRV && st){
    const was = present;
    if (!st.host){
      present = false;
      $('info').innerHTML = '🌐 <span class=warn>{{p_srv_none}}</span>';
    } else {
      if (!api && Date.now() - apiTried > 10000){ apiTried = Date.now(); api = await findApi(); }
      present = !!api;
      $('info').innerHTML = '🌐 {{f_srv_info}} <b>' + esc(st.host) + '</b>'
        + (api ? ' · {{f_srv_api}} <b>' + esc(api.replace('http://','')) + '</b>' : '');
      $('nosrv').innerHTML = '{{p_srv_noapi}}'.replace('%1', esc(st.host)) + ' <a href=\'/prep\'>{{m_l_prep}}</a>';
    }
    $('nosrv').classList.toggle('hide', present || !st.host);
    setEnabled(present);
    if (present && !was) list();
  }
  setTimeout(info, present ? 3000 : 2000);
}

// ---------- Liste: Display-Bild + TV-Bild als Paar ----------
function crumbs(){
  let h = "<a href='#' onclick=\"cd('/');return false\">" + (SRV ? '🌐 ' + esc(st && st.host ? st.host : '{{s_srv}}') : '💾 SD') + "</a>";
  let acc = '';
  (dir || '/').split('/').filter(x=>x).forEach(part=>{
    acc += '/'+part;
    h += " / <a href='#' onclick='cd(" + jsq(acc) + ");return false'>"+esc(part)+"</a>";
  });
  $('crumbs').innerHTML = h;
}
function cd(d){ dir = d; list(); }
function inTv(){ return /\/tv$/i.test(dir); }

async function list(){
  crumbs();
  if (!present) return;
  const rows = $('rows');
  try{
    const j = await B.list(dir);
    if (j.error){ rows.innerHTML = '<tr><td colspan=4 class=err>'+esc(j.error)+'</td></tr>'; nums = []; showPrep(); return; }
    let tv = {}, tvCount = 0;
    const hasTvDir = !inTv() && j.entries.some(e => e.d && e.n.toLowerCase() == TVDIR);
    if (hasTvDir){
      try{ const t = await B.list(join(dir, TVDIR)); if (!t.error) for (const e of t.entries) if (!e.d){ tv[e.n.toLowerCase()] = e; tvCount++; } }catch(e){}
    }
    const files = j.entries.filter(e => !e.d), dirs = j.entries.filter(e => e.d && !(hasTvDir && e.n.toLowerCase() == TVDIR));
    const sortN = (a,b) => a.n.localeCompare(b.n, undefined, {numeric:true});
    dirs.sort(sortN); files.sort(sortN);
    nums = files.map(e => /^(\d+)\.jpg$/i.exec(e.n)).filter(m => m).map(m => parseInt(m[1], 10));
    let h = '';
    if (dir != '/') {
      const up = dir.substring(0, dir.lastIndexOf('/')) || '/';
      h += "<tr><td colspan=4><a href='#' onclick='cd(" + jsq(up) + ");return false'>⬆️ ..</a></td></tr>";
    }
    for (const e of dirs){
      const p = join(dir, e.n);
      h += "<tr><td>📂 <a href='#' onclick='cd("+jsq(p)+");return false'>"+esc(e.n)+"</a></td><td class=sz>{{f_folder}}</td><td></td>"
         + "<td class=act>" + (SRV ? '' : "<button class=del onclick='del("+jsq(p)+",1)'>🗑</button>") + "</td></tr>";
    }
    const seen = {};
    for (const e of files){
      const p = join(dir, e.n), isImg = /\.(jpe?g|png|gif|bmp)$/i.test(e.n);
      const t = tv[e.n.toLowerCase()];
      seen[e.n.toLowerCase()] = 1;
      let tvc = '';
      if (t) tvc = "<a href='" + B.url(join(join(dir, TVDIR), t.n)) + "' target='_blank'>✅ " + fmt(t.s) + "</a>";
      else if (isImg && !inTv()) tvc = "<span class=warn>– {{f_tv_missing}}</span>";
      h += "<tr><td>" + (isImg ? "<img class=th loading=lazy src='" + B.url(p) + "'>" : '📄 ')
         + "<a href='" + B.url(p) + "' target='_blank'>"+esc(e.n)+"</a></td>"
         + "<td class=sz>"+fmt(e.s)+"</td><td class=tv>" + tvc + "</td><td class=act>"
         + "<a class=btn title='{{f_dl}}' href='" + B.dl(p) + "' download='" + esc(e.n) + "'>⬇️</a>"
         + "<button class=del title='{{f_del}}' onclick='del("+jsq(p)+",0," + (t ? 1 : 0) + ")'>🗑</button></td></tr>";
    }
    // nur als TV-Version vorhanden
    for (const k in tv){
      if (seen[k]) continue;
      const t = tv[k], p = join(join(dir, TVDIR), t.n);
      h += "<tr><td><small>{{f_tv_only}}</small> <a href='" + B.url(p) + "' target='_blank'>"+esc(t.n)+"</a></td><td class=sz>—</td>"
         + "<td class=tv>✅ " + fmt(t.s) + "</td><td class=act><button class=del title='{{f_del}}' onclick='del("+jsq(p)+",0,0)'>🗑</button></td></tr>";
    }
    if (!dirs.length && !files.length && !tvCount) h += '<tr><td colspan=4><small>{{f_empty}}</small></td></tr>';
    if (j.more) h += '<tr><td colspan=4 class=warn>'+'{{f_only_first}}'.replace('%1', j.entries.length)+'</td></tr>';
    rows.innerHTML = h;
    $('tvnote').innerHTML = hasTvDir
      ? "<small>📺 <a href='#' onclick='cd(" + jsq(join(dir, TVDIR)) + ");return false'>" + esc(join(dir, TVDIR)) + "/</a> – " + '{{f_tvnote}}'.replace('%1', tvCount) + "</small>" : '';
  }catch(e){ rows.innerHTML = '<tr><td colspan=4 class=err>{{f_load_err}}</td></tr>'; }
  showPrep();
}
function showPrep(){
  $('lprep').textContent = '{{f_prep}}'.replace('%1', nextNum());
  $('ltv').style.display = $('prep').checked && !inTv() ? '' : 'none';
}
$('prep').onchange = showPrep;

// ---------- Loeschen (immer beide Versionen) ----------
async function del(p, isDir, withTv){
  if (isDir){
    if (!confirm('{{f_del_dir_q}}'.replace('%1', p))) return;
  } else if (!confirm((withTv ? '{{f_del_pair_q}}' : '{{f_del_file_q}}').replace('%1', p))) return;
  let r = await B.del(p);
  if (withTv){
    const tvp = join(join(p.substring(0, p.lastIndexOf('/')) || '/', TVDIR), p.substring(p.lastIndexOf('/') + 1));
    const r2 = await B.del(tvp);
    if (r == 'OK' && r2 != 'OK') r = r2;
  }
  if (r != 'OK') alert(r);
  list();
}
async function delAll(){
  if (!confirm('{{f_delall_q}}'.replace('%1', dir) + (inTv() ? '' : '\n' + '{{f_delall_tv}}'))) return;
  const r = await B.delAll(dir);
  if (r != 'OK') alert(r);
  list();
}
async function mkdir(){
  const n = prompt('{{f_mkdir_q}}');
  if (!n) return;
  if (/[\/\\]|\.\./.test(n)) { alert('{{f_bad_name}}'); return; }
  const r = await B.mkdir(join(dir,n));
  if (r != 'OK') alert(r);
  list();
}

// ---------- Hinzufuegen: Display-Bild + 4K-TV-Bild ----------
function pick(){
  if (!present) return;
  const i = document.createElement('input');
  i.type = 'file'; i.multiple = true;
  if ($('prep').checked) i.accept = 'image/*';
  i.onchange = () => upload([...i.files]);
  i.click();
}
const ROT = {{ROT}};
const DW = (ROT & 1) ? 480 : 800, DH = (ROT & 1) ? 800 : 480;   // Display
const TVW = 3840, TVH = 2160;                                     // Fernseher (4K)
// Hintergrund: dasselbe Foto bildschirmfuellend, weichgezeichnet, abgedunkelt
const BG_DIV = [0, 10, 20, 56][{{BLUR}}] || 20;   // Hintergrund-Unschaerfe (Konfiguration): leicht / mittel / stark
function drawBlurBg(x, img, sw, sh, W, H){
  const s = Math.max(W / sw, H / sh), rw = W / s, rh = H / s;
  const t = document.createElement('canvas');
  t.width = Math.max(1, Math.round(W / BG_DIV)); t.height = Math.max(1, Math.round(H / BG_DIV));
  const tx = t.getContext('2d'); tx.imageSmoothingEnabled = true; tx.imageSmoothingQuality = 'high';
  tx.drawImage(img, (sw - rw) / 2, (sh - rh) / 2, rw, rh, 0, 0, t.width, t.height);
  const m = document.createElement('canvas'); m.width = t.width * 4; m.height = t.height * 4;
  const mx = m.getContext('2d'); mx.imageSmoothingEnabled = true; mx.imageSmoothingQuality = 'high';
  mx.drawImage(t, 0, 0, m.width, m.height);
  x.imageSmoothingEnabled = true; x.imageSmoothingQuality = 'high';
  x.drawImage(m, 0, 0, W, H);
  x.fillStyle = 'rgba(0,0,0,0.45)'; x.fillRect(0, 0, W, H);
}
// ganzes Bild + unscharfer Hintergrund, genau W x H, Baseline-JPG ohne EXIF
async function renderTo(img, W, H, q){
  const sw = img.naturalWidth, sh = img.naturalHeight;
  const s = Math.min(W / sw, H / sh);
  const tw = Math.max(1, Math.round(sw * s)), th = Math.max(1, Math.round(sh * s));
  let rw = sw, rh = sh, src = img;
  while (rw >= tw * 2 && rh >= th * 2){                 // in Halbierungsschritten -> scharf
    const c = document.createElement('canvas');
    c.width = Math.max(tw, Math.round(rw / 2)); c.height = Math.max(th, Math.round(rh / 2));
    const x = c.getContext('2d'); x.imageSmoothingQuality = 'high';
    x.drawImage(src, 0, 0, rw, rh, 0, 0, c.width, c.height);
    src = c; rw = c.width; rh = c.height;
  }
  const out = document.createElement('canvas'); out.width = W; out.height = H;
  const x = out.getContext('2d');
  x.fillStyle = '#000'; x.fillRect(0, 0, W, H);
  if (tw < W || th < H) drawBlurBg(x, img, sw, sh, W, H);
  x.imageSmoothingQuality = 'high';
  x.drawImage(src, 0, 0, rw, rh, Math.floor((W - tw) / 2), Math.floor((H - th) / 2), tw, th);
  return new Promise((res, rej) => out.toBlob(b => b ? res(b) : rej(new Error('JPG')), 'image/jpeg', q));
}
async function upload(files){
  if (!present || !files.length) return;
  const ul = $('uplist');
  const doPrep = $('prep').checked, doTv = doPrep && $('tv4k').checked && !inTv();
  const d = dir;
  let num = nextNum();
  if (doTv){ try{ await B.mkdir(join(d, TVDIR)); }catch(e){} }
  const imgs = files.filter(f => /^image\//.test(f.type) || /\.(jpe?g|png|webp|gif|bmp|heic|heif|avif)$/i.test(f.name));
  for (const f0 of (doPrep ? imgs.sort((a, b) => a.name.localeCompare(b.name, undefined, {numeric:true})) : files)){
    const row = document.createElement('div');
    ul.prepend(row);
    try{
      if (doPrep){
        const name = num + '.jpg';
        row.textContent = '⏳ ' + f0.name + ' → ' + name + ' …';
        const url = URL.createObjectURL(f0);
        let img;
        try { img = new Image(); img.src = url; await img.decode(); } catch(e){ URL.revokeObjectURL(url); throw new Error('{{p_e_fmt}}'); }
        const small = await renderTo(img, DW, DH, 0.85);
        await B.upload(d, name, small, p => row.textContent = '⬆️ ' + f0.name + ' → ' + name + ' – ' + Math.round(100 * p * (doTv ? .2 : 1)) + '%');
        let info = DW + '×' + DH;
        if (doTv){
          const big = await renderTo(img, TVW, TVH, 0.92);
          await B.upload(join(d, TVDIR), name, big, p => row.textContent = '⬆️ ' + f0.name + ' → ' + name + ' – ' + Math.round(20 + 80 * p) + '%');
          info += ' + 📺 ' + TVW + '×' + TVH + ' (' + fmt(big.size) + ')';
        }
        URL.revokeObjectURL(url);
        row.className = 'ok';
        row.textContent = '✅ ' + f0.name + ' → ' + name + ' (' + info + ')';
        num++;
      } else {
        let name = f0.name;
        if (SRV){                                   // Bildserver nimmt nur JPG-Namen aus Buchstaben/Ziffern an
          if (!/\.jpe?g$/i.test(name)) throw new Error('{{f_srv_onlyjpg}}');
          name = name.replace(/\.[^.]+$/, '').replace(/[^A-Za-z0-9_-]/g, '_') + '.jpg';
        }
        await B.upload(d, name, f0, p => row.textContent = '⬆️ ' + name + ' – ' + Math.round(100 * p) + '%');
        row.className = 'ok';
        row.textContent = '✅ ' + name;
      }
    }catch(e){
      row.className = 'err';
      row.textContent = '❌ ' + f0.name + ' – ' + e.message;
    }
  }
  try{ await fetch('/control?cmd=recount'); }catch(e){}
  list();
}
const drop = $('drop');
drop.onclick = pick;
drop.ondragover = e => { e.preventDefault(); if (present) drop.classList.add('over'); };
drop.ondragleave = () => drop.classList.remove('over');
drop.ondrop = e => { e.preventDefault(); drop.classList.remove('over'); if (present) upload([...e.dataTransfer.files]); };

// ---------- nur SD ----------
async function copyStart(){
  if (!confirm('{{f_copy_q}}')) return;
  const r = await (await fetch('/sd/copyserver')).text();
  if (r != 'OK') alert(r);
}
async function copyStop(){ await fetch('/sd/copycancel'); }
async function format(){
  if (!confirm('{{f_fmt_q1}}' + '\n\n' + '{{f_fmt_q2}}')) return;
  const word = '{{f_fmt_word}}';
  const t = prompt('{{f_fmt_prompt}}'.replace('%1', word));
  if (t === null || t.trim().toUpperCase() !== word) { alert('{{f_fmt_abort}}'); return; }
  const fd = new FormData();
  fd.append('confirm', 'FORMATIEREN');
  const r = await (await fetch('/sd/format', {method:'POST', body:fd})).text();
  if (r != 'OK') alert(r);
  $('rows').innerHTML = '';
}

setEnabled(false);
showPrep();
info();
</script>
{{COPY}}
</body></html>
)rawliteral";

// Ordner rekursiv loeschen (nur unter SD_LOCK)
static bool sdRemoveRecursive(const String &path, bool keepSelf) {
  File d = SD.open(path);
  if (!d) return false;
  if (!d.isDirectory()) { d.close(); return SD.remove(path); }
  bool ok = true;
  for (;;) {
    File e = d.openNextFile();
    if (!e) break;
    String p = joinPath(path, String(e.name()));
    bool isDir = e.isDirectory();
    e.close();
    if (isDir) ok &= sdRemoveRecursive(p, false);
    else ok &= SD.remove(p);
  }
  d.close();
  if (!keepSelf && path != "/") ok &= SD.rmdir(path);
  return ok;
}

static String contentTypeFor(const String &p) {
  String l = p; l.toLowerCase();
  if (l.endsWith(".jpg") || l.endsWith(".jpeg")) return "image/jpeg";
  if (l.endsWith(".png")) return "image/png";
  if (l.endsWith(".gif")) return "image/gif";
  if (l.endsWith(".bmp")) return "image/bmp";
  if (l.endsWith(".txt") || l.endsWith(".log") || l.endsWith(".csv")) return "text/plain; charset=utf-8";
  if (l.endsWith(".htm") || l.endsWith(".html")) return "text/html";
  if (l.endsWith(".json")) return "application/json";
  return "application/octet-stream";
}

// Upload-Zustand (WebServer ruft den Handler stueckweise auf)
static File upFile;
static String upError;
static String upPath;

void setupFileManager() {
  server.on("/files", HTTP_GET, []() { fmMode = "sd"; sendTemplate(FILES_HTML); });
  server.on("/srvfiles", HTTP_GET, []() { fmMode = "srv"; sendTemplate(FILES_HTML); });   // Bilder auf dem PC-Server

  // SD-Status + Kopierauftrag
  server.on("/sd/info", HTTP_GET, []() {
    String j = "{\"present\":" + String(sdReady ? "true" : "false");
    j += ",\"type\":\"" + jsonEscape(sdTypeText) + "\"";
    j += ",\"total\":" + String((double)sdTotalBytes / 1048576.0, 1);
    j += ",\"used\":" + String((double)sdUsedBytes / 1048576.0, 1);
    j += ",\"src\":\"" + String(useSD() ? "sd" : "server") + "\"";
    j += ",\"srccfg\":\"" + String(sourceSD ? "sd" : "server") + "\"";
    j += ",\"path\":\"" + jsonEscape(HOST_PATH) + "\",\"max\":" + String(MAX_IMAGES);
    j += ",\"unformatted\":" + String(sdUnformatted ? "true" : "false");
    j += ",\"raw\":" + String((double)sdRawBytes / 1048576.0, 1);
    j += ",\"fmt\":{\"running\":" + String(formatRunning ? "true" : "false") + ",\"msg\":\"" + jsonEscape(formatMsg) + "\"}";
    j += ",\"copy\":{\"running\":" + String(copyRunning || copyRequest ? "true" : "false") +
         ",\"pos\":" + String(copyPos) + ",\"ok\":" + String(copyOk) + ",\"missing\":" + String(copyMissing) +
         ",\"fail\":" + String(copyFail) + ",\"msg\":\"" + jsonEscape(copyStatus) + "\"}}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j);
  });

  // Verzeichnis auflisten
  server.on("/sd/list", HTTP_GET, []() {
    String dir = cleanPath(server.arg("dir"));
    if (dir.isEmpty()) { server.send(200, "application/json", String("{\"error\":\"") + T("e_badpath") + "\"}"); return; }
    if (!sdReady) { server.send(200, "application/json", String("{\"error\":\"") + T("e_nosd") + "\"}"); return; }
    String j;
    j.reserve(4096);
    j = "{\"dir\":\"" + jsonEscape(dir) + "\",\"entries\":[";
    int count = 0;
    bool more = false, okDir = false;
    SD_LOCK();
    File d = SD.open(dir);
    if (d && d.isDirectory()) {
      okDir = true;
      for (;;) {
        File e = d.openNextFile();
        if (!e) break;
        if (count >= 500) { e.close(); more = true; break; }
        if (count++) j += ",";
        j += "{\"n\":\"" + jsonEscape(String(e.name())) + "\",\"d\":" + String(e.isDirectory() ? 1 : 0) +
             ",\"s\":" + String((unsigned long)e.size()) + "}";
        e.close();
      }
    }
    if (d) d.close();
    SD_UNLOCK();
    if (!okDir) { server.send(200, "application/json", String("{\"error\":\"") + T("e_dirnf") + "\"}"); return; }
    j += "],\"more\":" + String(more ? "true" : "false") + "}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j);
  });

  // Datei anzeigen / herunterladen (stueckweise unter Mutex)
  server.on("/sd/file", HTTP_GET, []() {
    String path = cleanPath(server.arg("path"));
    if (path.isEmpty() || !sdReady) { server.send(404, "text/plain", T("e_nf")); return; }
    SD_LOCK();
    File f = SD.open(path, FILE_READ);
    bool ok = f && !f.isDirectory();
    size_t size = ok ? f.size() : 0;
    if (f && !ok) f.close();
    SD_UNLOCK();
    if (!ok) { server.send(404, "text/plain", T("e_nf")); return; }

    if (server.hasArg("dl"))
      server.sendHeader("Content-Disposition", "attachment; filename=\"" + path.substring(path.lastIndexOf('/') + 1) + "\"");
    server.sendHeader("Cache-Control", "no-cache");
    server.setContentLength(size);
    server.send(200, contentTypeFor(path), "");
    static uint8_t buf[2048];
    size_t sent = 0;
    while (sent < size) {
      SD_LOCK();
      size_t n = f.read(buf, sizeof(buf));
      SD_UNLOCK();
      if (n == 0) break;
      server.client().write(buf, n);
      sent += n;
    }
    SD_LOCK();
    f.close();
    SD_UNLOCK();
  });

  // Loeschen (Datei, Ordner rekursiv oder Inhalt eines Ordners)
  server.on("/sd/delete", HTTP_GET, []() {
    String path = cleanPath(server.arg("path"));
    bool all = server.hasArg("all");
    if (path.isEmpty() || (path == "/" && !all)) { server.send(200, "text/plain", T("e_badpath")); return; }
    if (!sdReady) { server.send(200, "text/plain", T("e_nosd")); return; }
    if (copyRunning) { server.send(200, "text/plain", T("e_wait_copy")); return; }
    SD_LOCK();
    bool exists = SD.exists(path);
    bool ok = exists && sdRemoveRecursive(path, all);
    SD_UNLOCK();
    sdStatsDirty = true;
    sdChanged = true;                             // Bilder neu zaehlen
    logln(TF(all ? "l_sd_delall" : "l_sd_del", {path, ok ? String("") : String(T("l_failed_tag"))}));
    server.send(200, "text/plain", ok ? "OK" : (exists ? T("e_delfail") : T("e_nf")));
  });

  // Ordner anlegen
  server.on("/sd/mkdir", HTTP_GET, []() {
    String path = cleanPath(server.arg("path"));
    if (path.isEmpty() || path == "/") { server.send(200, "text/plain", T("f_bad_name")); return; }
    if (!sdReady) { server.send(200, "text/plain", T("e_nosd")); return; }
    SD_LOCK();
    bool ok = SD.mkdir(path);
    SD_UNLOCK();
    logln(TF("l_sd_mkdir", {path, ok ? String("") : String(T("l_failed_tag"))}));
    server.send(200, "text/plain", ok ? "OK" : T("e_mkdir"));
  });

  // Upload (eine Datei pro Anfrage, das Webinterface schickt sie nacheinander)
  server.on("/sd/upload", HTTP_POST,
    []() {                                        // Antwort nach dem Upload
      if (upError.length()) server.send(200, "text/plain", upError);
      else server.send(200, "text/plain", "OK");
    },
    []() {                                        // Daten stueckweise schreiben
      HTTPUpload &u = server.upload();
      if (u.status == UPLOAD_FILE_START) {
        upError = "";
        String dir = cleanPath(server.arg("dir"));
        String name = u.filename;
        name.replace("\\", "/");
        name = name.substring(name.lastIndexOf('/') + 1);
        if (dir.isEmpty() || name.isEmpty() || name.indexOf("..") >= 0) { upError = T("e_badfile"); return; }
        if (!sdReady) { upError = T("e_nosd"); return; }
        upPath = joinPath(dir, name);
        SD_LOCK();
        upFile = SD.open(upPath, FILE_WRITE, true);
        SD_UNLOCK();
        if (!upFile) upError = T("e_create");
      } else if (u.status == UPLOAD_FILE_WRITE) {
        if (upFile && upError.isEmpty()) {
          SD_LOCK();
          size_t w = upFile.write(u.buf, u.currentSize);
          SD_UNLOCK();
          if (w != u.currentSize) upError = T("e_write");
        }
      } else if (u.status == UPLOAD_FILE_END || u.status == UPLOAD_FILE_ABORTED) {
        if (upFile) {
          SD_LOCK();
          upFile.close();
          if (u.status == UPLOAD_FILE_ABORTED || upError.length()) SD.remove(upPath);
          SD_UNLOCK();
        }
        if (u.status == UPLOAD_FILE_ABORTED && upError.isEmpty()) upError = T("e_upabort");
        if (upError.isEmpty()) logln(TF("l_sd_up", {upPath, String((unsigned)u.totalSize)}));
        else logln(TF("l_sd_upfail", {upPath, upError}));
        sdStatsDirty = true;
        sdChanged = true;                         // Bilder neu zaehlen
      }
    });

  // Formatieren (FAT32) – nur per POST mit Bestaetigung
  server.on("/sd/format", HTTP_POST, []() {
    if (server.arg("confirm") != "FORMATIEREN") { server.send(200, "text/plain", T("e_confirm")); return; }
    String why;
    if (!sdStartFormat(why)) { server.send(200, "text/plain", why); return; }
    server.send(200, "text/plain", "OK");
  });

  // Kopierauftrag Server -> SD
  server.on("/sd/copyserver", HTTP_GET, []() {
    if (!sdReady) { server.send(200, "text/plain", T("e_nosd_ins")); return; }
    if (formatRunning) { server.send(200, "text/plain", T("e_wait_fmt")); return; }
    if (WiFi.status() != WL_CONNECTED) { server.send(200, "text/plain", T("e_nowifi")); return; }
    if (HOST_IP.isEmpty()) { server.send(200, "text/plain", T("e_nohost")); return; }
    if (copyRunning || copyRequest) { server.send(200, "text/plain", T("e_copy_run")); return; }
    copyStatus = T("cp_starting");
    copyRequest = true;
    server.send(200, "text/plain", "OK");
  });
  server.on("/sd/copycancel", HTTP_GET, []() {
    copyCancel = true;
    server.send(200, "text/plain", "OK");
  });
}

// Bilder vorbereiten (/prep) + PC-Werkzeuge zum Herunterladen
#include "PrepTool.h"

// ============================================================
// 🧨 WERKSRESET ("Alles loeschen") – laeuft komplett im Geraet:
//    1. Einstellungen auf Standard (ohne WLAN-Daten, ohne Sprache)
//    2. SD-Karte formatieren (falls eingelegt) und auf das Ende warten
//    3. Neustart -> Sprachauswahl am Display, danach Setup-AP + Anleitung
//    (Bilder auf dem PC-Server loescht die Webseite vorher)
// ============================================================
static bool factoryReset(bool formatSd, String &why) {
  logln(T("l_factory"));
  if (!fsReady) { why = T("e_reset"); return false; }
  if (formatRunning) { why = T("e_wait_fmt"); return false; }
  factoryResetPending = true;                     // ab jetzt kein saveConfig() mehr
  if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
    slideshowActive = false;                      // bis zum Neustart nichts mehr laden
    xSemaphoreGive(dataMutex);
  }
  if (FFat.exists(CRASH_FILE)) FFat.remove(CRASH_FILE);
  File f = FFat.open("/config.txt", "w");
  if (!f) { factoryResetPending = false; why = T("e_reset"); logln(T("l_cfg_savefail")); return false; }
  f.print(DEFAULT_CONFIG);                        // ohne WLAN-Daten, Sprache leer
  f.close();
  logln(T("l_factory_cfg"));

  bool fmt = false;
  if (formatSd && (sdReady || sdUnformatted)) {
    String w;
    fmt = sdStartFormat(w);
    if (!fmt) logln("[SD] " + w);
  }
  // Neustart erst, wenn das Formatieren fertig ist (max. 15 Minuten)
  xTaskCreate([](void *p) {
    vTaskDelay(pdMS_TO_TICKS(1500));
    unsigned long t0 = millis();
    while (formatRunning && millis() - t0 < 15UL * 60UL * 1000UL) vTaskDelay(pdMS_TO_TICKS(250));
    logln(T("l_factory_boot"));
    vTaskDelay(pdMS_TO_TICKS(1500));
    ESP.restart();
  }, "factoryReset", 6144, nullptr, 5, nullptr);
  why = fmt ? "OK FMT" : "OK";
  return true;
}

// ============================================================
// 🌐 WEB-SERVER & OTA-Setup (thread-sicher)
// ============================================================
void setupWeb() {
  // Hauptseite – im AP-Modus direkt die Setup-Seite
  server.on("/", HTTP_GET, []() {
    if (apMode) sendSetupPage("");
    else sendTemplate(INDEX_HTML);
  });

  server.on("/setup", HTTP_GET, []() { sendSetupPage(""); });

  server.on("/scan", HTTP_GET, []() {
    scanWifi();
    server.sendHeader("Location", "/setup", true);
    server.send(302, "text/plain", "");
  });

  server.on("/setupsave", HTTP_POST, handleSetupSave);

  // Sprache umschalten (Hauptseite, Setup/Ersteinrichtung, Datei-Manager)
  server.on("/lang", HTTP_GET, []() {
    int l = langFromCode(server.arg("l").c_str());
    if (!langChosen && apMode && !slideshowScreenReady) {
      chooseLanguage(l);                          // Sprachauswahl am Display beenden + Anleitung zeigen
    } else if (l != uiLang || !langChosen) {
      uiLang = l;
      langChosen = true;
      logln(TF("l_lang", {LANG_NAMES[uiLang]}));
      if (configLoaded) saveConfig();
      if (apMode && !slideshowScreenReady) showApScreen();   // Anleitung am Display neu zeichnen
    }
    server.send(200, "text/plain", "OK");
  });

  server.on("/state.json", []() {
    String json;
    json.reserve(300);
    json = "{";

    // Kritischer Abschnitt: geteilte Variablen lesen
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
      json += "\"current\":" + String(currentImage) + ",";
      json += "\"total\":" + String(totalImages) + ",";
      json += "\"interval\":" + String(slideInterval) + ",";
      json += "\"active\":" + String(slideshowActive ? "true" : "false") + ",";
      if (HOST_IP.length() > 0)
        json += "\"host\":\"" + jsonEscape(HOST_IP) + ":" + String(HOST_PORT) + "\",";
      json += "\"path\":\"" + jsonEscape(HOST_PATH) + "\",";
      xSemaphoreGive(dataMutex);
    }

    bool sta = WiFi.status() == WL_CONNECTED;
    json += "\"ap\":" + String(apMode ? "true" : "false") + ",";
    json += "\"debug\":" + String(debugLog ? "true" : "false") + ",";
    json += "\"src\":\"" + String(useSD() ? "sd" : "server") + "\",";
    json += "\"srccfg\":\"" + String(sourceSD ? "sd" : "server") + "\",";
    json += "\"sd\":" + String(sdReady ? "true" : "false") + ",";
    json += "\"copy\":" + String(copyRunning ? "true" : "false") + ",";
    json += "\"logkb\":" + String((unsigned)((ringUsed(RAMLOG_SIZE, ramHead, ramWrapped) + 1023) / 1024)) + ",";
    json += "\"crash\":" + String(fsReady && FFat.exists(CRASH_FILE) ? "true" : "false") + ",";
    json += "\"ssid\":\"" + jsonEscape(sta ? WiFi.SSID() : (apMode ? WiFi.softAPSSID() : String(T("disconnected")))) + "\",";
    json += "\"ip\":\"" + (sta ? WiFi.localIP().toString() : WiFi.softAPIP().toString()) + "\",";
    json += "\"rssi\":" + String(sta ? WiFi.RSSI() : 0) + ",";
    json += "\"version\":\"" FW_VERSION "\"";
    json += "}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
  });

  server.on("/log.txt", []() {
    String logData;
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
      logData = logBuffer;
      xSemaphoreGive(dataMutex);
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain; charset=utf-8", logData);
  });

  server.on("/control", []() {
    String cmd = server.arg("cmd");
    String logMsg;
    bool save = false;

    // Kritischer Abschnitt: geteilte Variablen SCHREIBEN (kein logln() hier drin!)
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
      if (cmd == "start") {
        slideshowActive = true;
        logMsg = T("l_c_start");
      } else if (cmd == "stop") {
        slideshowActive = false;
        logMsg = T("l_c_stop");
      } else if (cmd == "next") {
        if (totalImages > 0) {
          currentImage++;
          if (currentImage > totalImages) currentImage = 1;
          forceImageChange = true;
          abortPreload = true;                    // laufendes Vorladen abbrechen
          logMsg = TF("l_c_next", {String(currentImage)});
        }
      } else if (cmd == "prev") {
        if (totalImages > 0) {
          currentImage--;
          if (currentImage < 1) currentImage = totalImages;
          forceImageChange = true;
          abortPreload = true;                    // laufendes Vorladen abbrechen
          logMsg = TF("l_c_prev", {String(currentImage)});
        }
      } else if (cmd == "debug") {
        debugLog = server.arg("val").toInt() != 0 && ensureRamLog();
        logMsg = T(debugLog ? "l_log_on" : "l_log_off");
        save = true;
      } else if (cmd == "flip") {
        ROTATION ^= 2;                            // 0<->2 (quer), 1<->3 (hoch): gleiche Groesse, 180 Grad gedreht
        flipRequest = true;                       // Foto-Task setzt die Drehung und zeichnet neu
        abortPreload = true;                      // laufendes Vorbereiten hat noch die alte Lage
        logMsg = TF("l_c_flip", {String(ROTATION)});
        save = true;
      } else if (cmd == "recount") {
        sdChanged = true;                         // Hauptschleife zaehlt die Bilder neu (SD oder Server)
        logMsg = T("l_c_recount");
      } else if (cmd == "setinterval") {
        int v = server.arg("val").toInt();
        slideInterval = v < 1 ? 1 : (v > 3600 ? 3600 : v);
        logMsg = TF("l_ival", {String(slideInterval)});
        save = true;
      }
      xSemaphoreGive(dataMutex);
    }

    DBG(TF("l_web_cmd", {cmd, server.client().remoteIP().toString()}));
    if (logMsg.length() > 0) logln(logMsg);
    if (cmd == "debug" && debugLog) DBG(memStats());
    if (save && configLoaded) saveConfig();

    if (cmd == "reboot") {
      logln(T("l_reboot"));
      server.send(200, "text/plain", T("m_restarting"));
      delay(500);
      ESP.restart();
      return;
    }
    server.send(200, "text/plain", "OK");
  });

  server.on("/edit", []() {
    String txt;
    File f = FFat.open("/config.txt", "r");
    if (f) { txt = f.readString(); f.close(); }
    else txt = T("c_nf");

    String html = String("<html lang='") + LANG_CODES[uiLang] + "'><head><meta charset='UTF-8'>"
                  "<meta name='viewport' content='width=device-width,initial-scale=1'></head>"
                  "<body style='background:#111;color:#8aff8a;font-family:sans-serif;'>"
                  "<h3>" + T("c_h") + "</h3>"
                  "<form method='post' action='/save'>"
                  "<textarea name='cfg' spellcheck='false' style='width:90%;height:60vh;background:#222;color:#fff;border:1px solid #555;'>" +
                  htmlEscape(txt) +
                  "</textarea><br><br>"
                  "<button style='padding:10px 20px;font-size:1.1em;'>" + T("c_btn") + "</button></form>"
                  "<p>" + T("c_note") + "</p>"
                  "<p><a style='color:#5f5' href='/'>" + T("back") + "</a> | <a style='color:#5f5' href='/setup'>" +
                  T("m_l_setup") + "</a></p>" + COPYRIGHT_HTML + "</body></html>";
    server.send(200, "text/html", html);
  });

  server.on("/save", []() {
    File f = FFat.open("/config.txt", "w");
    if (f) {
      f.print(server.arg("cfg"));
      f.close();
      logln(T("l_web_cfgok"));
      loadConfig();
    } else {
      logln(T("l_web_cfgfail"));
    }

    server.send(200, "text/html",
      String("<html><head><meta charset='UTF-8'></head>"
             "<body style='background:#111;color:#8aff8a;font-family:sans-serif;font-size:1.5em;padding-top:50px;text-align:center;'>")
      + T("c_ok1") + "<br><br>" + T("c_ok2") + "<br>" + T("c_ok3")
      + "</body></html>");

    scheduleRestart(5000);
  });

  // ---------- Log herunterladen: Absturzberichte + Detail-Log aus dem RAM ----------
  server.on("/debug.log", HTTP_GET, []() {
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.sendHeader("Content-Disposition", "attachment; filename=\"slideshow-debug.log\"");
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain; charset=utf-8", "");

    static char buf[1024];
    server.sendContent(TF("l_dl_head", {String(millis() / 1000), memStats()}) + "\n\n");

    // 1. gespeicherte Absturzberichte (Flash)
    if (fsReady && FFat.exists(CRASH_FILE)) {
      server.sendContent(TF("l_dl_crash", {CRASH_FILE}) + "\n");
      File f = FFat.open(CRASH_FILE, "r");
      if (f) {
        size_t n;
        while ((n = f.read((uint8_t *)buf, sizeof(buf))) > 0) server.sendContent(buf, n);
        f.close();
      }
      server.sendContent("\n");
    } else {
      server.sendContent(String(T("l_dl_nocrash")) + "\n\n");
    }

    // 2. Detail-Log aus dem PSRAM (stueckweise unter Mutex kopieren)
    uint32_t used = 0;
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
      used = ringUsed(RAMLOG_SIZE, ramHead, ramWrapped);
      xSemaphoreGive(dataMutex);
    }
    if (ramLog && used > 0) {
      server.sendContent(String(T("l_dl_detail")) + "\n");
      for (size_t pos = 0; pos < used; ) {
        size_t n = 0;
        if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
          n = ringRead(ramLog, RAMLOG_SIZE, ramHead, ramWrapped, pos, buf, sizeof(buf));
          xSemaphoreGive(dataMutex);
        }
        if (!n) break;
        server.sendContent(buf, n);
        pos += n;
      }
    } else {
      String fallback = String(T("l_dl_fallback")) + "\n";
      if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
        fallback += logBuffer;
        xSemaphoreGive(dataMutex);
      }
      server.sendContent(fallback);
    }
    server.sendContent("");                 // Ende der Uebertragung
  });

  // Werksreset – nur per POST mit Bestaetigung
  server.on("/factoryreset", HTTP_POST, []() {
    if (server.arg("confirm") != "WERKSRESET") { server.send(200, "text/plain", T("e_confirm")); return; }
    String r;
    factoryReset(server.arg("sd") == "1", r);     // Antwort: "OK" / "OK FMT" oder Fehlertext
    server.send(200, "text/plain", r);
  });

  server.on("/debug.clear", HTTP_GET, []() {
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
      ramHead = ramWrapped = 0;
      xSemaphoreGive(dataMutex);
    }
    if (fsReady && FFat.exists(CRASH_FILE)) FFat.remove(CRASH_FILE);
    logln(T("l_log_cleared"));
    server.send(200, "text/plain", "OK");
  });

  // SD-Datei-Manager
  setupFileManager();

  // Fernseher per DLNA (/tv/...)
  setupDlnaWeb();

  // Bilder vorbereiten (Browser) + PC-Werkzeuge
  setupPrepTool();

  // Firmware-Upload per Browser (Basic-Auth). Die einfache Upload-Seite der Bibliothek
  // gibt es nur auf Englisch -> GET /update fuehrt zur Hauptseite (Upload ueber "OTA-Update")
  server.on("/update", HTTP_GET, []() {
    server.sendHeader("Location", "/", true);
    server.send(302, "text/plain", "");
  });
  httpUpdater.setup(&server, "/update", OTA_USER, OTA_PASS);

  // Captive Portal: im AP-Modus alles auf die Setup-Seite umleiten
  server.onNotFound([]() {
    if (dlnaServeFile()) return;            // /dlna/... -> Bild fuer den Fernseher
    if (apMode) {
      server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
      server.send(302, "text/plain", "");
    } else {
      server.send(404, "text/plain", T("e_nf"));
    }
  });

  server.begin();
  logln(T("l_http_start"));
}
