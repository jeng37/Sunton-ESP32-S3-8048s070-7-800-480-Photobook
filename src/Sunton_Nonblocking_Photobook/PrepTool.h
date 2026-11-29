// ============================================================
// 🪄 BILDER VORBEREITEN (/prep)
// ------------------------------------------------------------
// Die komplette Bildbearbeitung laeuft im BROWSER (Windows, Linux,
// macOS, Handy) – nichts installieren:
//   - immer genau Displaygroesse 800x480 bzw. 480x800 (je nach ROTATION):
//     Standard = ganzes Bild + unscharfer Hintergrund aus demselben Foto
//     (nichts abgeschnitten, Display voll), alternativ zuschneiden oder
//     schwarzer Rand
//     Modi: Einpassen / exakt mit schwarzem Rand / Zuschneiden
//   - EXIF-Drehung anwenden, Transparenz -> schwarz
//   - als Baseline-JPG ohne EXIF speichern (ideal fuer JPEGDEC)
//   - fortlaufend nummerieren (anhaengen oder ersetzen)
//   - Ziel wird aus der Config gelesen (Bildquelle SD-Karte oder Server,
//     Server-IP/Port/Pfad) und kann auf der Seite umgeschaltet werden:
//       SD     -> vorhandener /sd/upload
//       Server -> direkt vom Browser an den ESP32-Bildserver auf dem PC
//                 (PcTools.h: Bildserver.cmd / bildserver.py, /api/upload)
//     danach zaehlt die Slideshow neu (/control?cmd=recount)
//   - zusaetzlich 4K-Version (3840x2160) fuer den Fernseher in [Pfad]/tv/
//     (gleicher Name, wird per DLNA an den TV geschickt, siehe Dlna.h)
//   - oder als ZIP herunterladen
// Der ESP32 liefert nur die Seite aus.
//
// Zusaetzlich die PC-Werkzeuge zum Herunterladen (PcTools.h):
//   /tools/ESP32_Bildtool.cmd   (Bild-Tool Windows, Doppelklick)
//   /tools/esp32_bildtool.py    (Bild-Tool Linux, Python + Tk)
//   /tools/Bildserver.cmd       (Bildserver Windows, Doppelklick)
//   /tools/bildserver.py        (Bildserver Linux/Windows, Python 3)
//
// Wird von WebUI_and_Config_Block.h eingebunden (nach sendTemplate()).
// ============================================================
#pragma once
#include "PcTools.h"

static const char PREP_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang='{{LANG}}'>
<head>
<meta charset='UTF-8'>
<meta name='viewport' content='width=device-width,initial-scale=1'>
<title>{{p_title}}</title>
<style>
body{background:#0b0b0b;color:#8aff8a;font-family:'Segoe UI',sans-serif;margin:0;padding:14px}
.box{max-width:900px;margin:auto}
h2{color:#7fffd4;margin:6px 0 10px}
a{color:#5f5;text-decoration:none}a:hover{text-decoration:underline}
a.off{color:#555;pointer-events:none}
.card{background:#121212;border:1px solid #2a2a2a;border-radius:10px;padding:12px;margin-bottom:12px}
.bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
button,.btn{background:#222;color:#8aff8a;border:1px solid #555;border-radius:8px;padding:8px 12px;cursor:pointer;font-size:14px;display:inline-block}
button:hover:not(:disabled),.btn:hover{background:#333;text-decoration:none}
button:disabled{opacity:.4;cursor:not-allowed}
button.main{background:#143;border-color:#2a2;font-size:15px}
.meter{height:10px;background:#222;border-radius:5px;overflow:hidden;margin-top:10px}
.meter div{height:100%;background:#2a2;width:0;transition:width .2s}
#drop{border:2px dashed #444;border-radius:10px;padding:22px;text-align:center;color:#888;margin-top:10px;cursor:pointer}
#drop.over{border-color:#2f2;color:#8f8}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(140px,1fr));gap:8px;margin-top:10px}
.it{background:#161616;border:1px solid #2a2a2a;border-radius:8px;padding:6px;font-size:12px;position:relative}
.it img{width:100%;height:80px;object-fit:contain;background:#000;border-radius:4px;display:block}
.it .nm{white-space:nowrap;overflow:hidden;text-overflow:ellipsis;color:#cfc;margin-top:4px}
.it .inf{color:#999;min-height:15px}
.it .x{position:absolute;top:2px;right:2px;padding:1px 6px;font-size:12px;color:#f88;border-color:#733}
.it.ok{border-color:#2a2}.it.bad{border-color:#a33}.it.work{border-color:#fc6}
.opt{display:grid;grid-template-columns:auto 1fr;gap:8px 12px;align-items:center}
select{background:#222;color:#fff;border:1px solid #555;border-radius:6px;padding:7px;font-size:14px;max-width:100%}
input[type=range]{accent-color:#0f0;width:100%}
input[type=checkbox],input[type=radio]{accent-color:#0f0;transform:scale(1.2);margin-right:6px}
.rad label,.chk{display:block;margin:6px 0;cursor:pointer}
#log{max-height:180px;overflow-y:auto;font-family:monospace;font-size:12px;margin-top:8px}
.err{color:#f66}.ok{color:#6f6}.warn{color:#fc6}
small{color:#888}
.rl{display:flex;justify-content:space-between;font-size:12px;color:#888}
.langsel{background:#222;color:#8aff8a;border:1px solid #555;border-radius:8px;padding:5px 8px;font-size:14px;cursor:pointer;float:right}
@media (max-width:600px){.opt{grid-template-columns:1fr}}
</style>
</head>
<body><div class='box'>
{{LANGSEL}}
<h2>{{p_h}}</h2>
<p><a href='/'>{{f_back}}</a> | <a href='/files' id='lsd'>{{m_l_files}}</a><span id='lsrv' style='display:none'> | <a href='/srvfiles'>{{m_l_srvfiles}}</a></span></p>
<p><small>{{p_intro}}</small></p>

<div class='card'>
  <div id='disp'></div>
  <div class='opt' style='margin-top:8px'>
    <span>{{p_dest}}</span>
    <select id='dest'>
      <option value='sd' id='osd'>{{p_dest_sd}}</option>
      <option value='srv' id='osrv'>{{p_dest_srv}}</option>
    </select>
  </div>
  <div id='target' style='margin-top:8px'>{{f_checking}}</div>
</div>

<div class='card'>
  <div class='opt'>
    <span>{{p_mode}}</span>
    <select id='mode'>
      <option value='blur' selected>{{p_m_blur}}</option>
      <option value='crop'>{{p_m_crop}}</option>
      <option value='pad'>{{p_m_pad}}</option>
    </select>
    <span>{{p_quality}} <b id='qv'>85</b></span>
    <input type='range' id='q' min='60' max='95' value='85'>
    <span class='blurrow' title='{{s_tip_blur}}'>{{s_blur}}: <b id='bv'></b></span>
    <div class='blurrow'><input type='range' id='blur' min='1' max='3' step='1' value='{{BLUR}}'>
      <div class='rl'><span>{{s_blur1}}</span><span>{{s_blur2}}</span><span>{{s_blur3}}</span></div></div>
  </div>
  <label class='chk'><input type='checkbox' id='tv4k' checked>{{p_tv4k}}</label>
  <div class='rad'>
    <label><input type='radio' name='num' value='append' checked><span id='lappend'></span></label>
    <label><input type='radio' name='num' value='replace'>{{p_replace}}</label>
  </div>
</div>

<div class='card'>
  <div class='bar'>
    <button id='bpick'>{{p_pick}}</button>
    <button id='bclear'>{{p_clear}}</button>
    <span id='cnt'></span>
  </div>
  <div id='drop'>{{p_drop}}</div>
  <div id='grid' class='grid'></div>
  <div class='bar' style='margin-top:12px'>
    <button id='bsd' class='main'>{{p_go_up}}</button>
    <button id='bzip'>{{p_go_zip}}</button>
  </div>
  <div class='meter'><div id='prog'></div></div>
  <div id='state' style='margin-top:6px'></div>
  <div id='log'></div>
</div>

<div class='card'>
  <b>{{p_pc_h}}</b><br>
  <small>{{p_pc_txt}}</small>
  <div class='bar' style='margin-top:8px'>
    <a class='btn' href='/tools/ESP32_Bildtool.cmd' download>{{p_pc_win}}</a>
    <a class='btn' href='/tools/esp32_bildtool.py' download>{{p_pc_lin}}</a>
  </div>
  <p style='margin:8px 0 0'><small>{{p_pc_hint}}</small></p>
</div>

<div class='card'>
  <b>{{p_srv_h}}</b><br>
  <small>{{p_srv_txt}}</small>
  <div class='bar' style='margin-top:8px'>
    <a class='btn' href='/tools/Bildserver.cmd' download>{{p_pc_win}}</a>
    <a class='btn' href='/tools/bildserver.py' download>{{p_srv_lin}}</a>
  </div>
  <p style='margin:8px 0 0'><small>{{p_srv_hint}}</small></p>
</div>
</div>

<script>
// Logische Displaygroesse aus der Rotation (wie ImagePipeline: ungerade = Hochformat)
const ROT = {{ROT}};
const DW = (ROT & 1) ? 480 : 800, DH = (ROT & 1) ? 800 : 480;
const $ = id => document.getElementById(id);
const enc = encodeURIComponent;
let items = [];          // ausgewaehlte Bilder: {file, el, img, inf}
let st = null;           // /state.json: Bildquelle laut Config (srccfg) + aktiv (src), Server, Pfad
let sd = null;           // /sd/info: SD-Karte, max. Bilder
let dest = 'sd';         // Ziel: 'sd' oder 'srv'
let userDest = false;    // Ziel von Hand umgeschaltet?
let srv = 'none';        // Server: 'api' | 'ro' | 'noapi' | 'down' | 'none'
let existing = [];       // vorhandene Nummern N.jpg im Zielordner
let busy = false;

function esc(s){ return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c])); }
function fmt(b){ if(b<1024) return b+' B'; if(b<1048576) return (b/1024).toFixed(1)+' KB'; return (b/1048576).toFixed(1)+' MB'; }
function fill(t, a){ a.forEach((v,i)=>{ t = t.split('%'+(i+1)).join(v); }); return t; }
function dirOf(j){ return j && j.path ? '/' + j.path : '/'; }
function destDir(){ return dirOf(st || sd); }
function srvBase(){ return 'http://' + (st && st.host ? st.host : ''); }
// Upload-Adresse: eingestellter Server oder – wenn dort z. B. Apache laeuft –
// der ESP32-Bildserver auf Port 8080 oder 8099 derselben IP (gleicher Ordner;
// 8099 = bildserver_installieren.sh, falls 8080 schon belegt ist)
let apiBase = '';
const API_PORTS = [8080, 8099];
// fetch mit Zeitlimit (nicht erreichbarer Server soll die Seite nicht blockieren)
function tfetch(url, opt, ms){
  const c = new AbortController(), t = setTimeout(() => c.abort(), ms || 4000);
  return fetch(url, Object.assign({cache:'no-store', signal:c.signal}, opt || {})).finally(() => clearTimeout(t));
}
function joinP(d, n){ return d == '/' ? '/' + n : d + '/' + n; }
function highest(){ return existing.length ? Math.max.apply(null, existing) : 0; }
function setProg(f){ $('prog').style.width = Math.max(0, Math.min(100, f*100)) + '%'; }
function setState(h){ $('state').innerHTML = h; }
function logl(t, cls){ const l = $('log'), d = document.createElement('div'); if (cls) d.className = cls; d.textContent = t; l.appendChild(d); l.scrollTop = l.scrollHeight; }

$('disp').innerHTML = '🖥️ {{p_disp}} <b>' + DW + ' × ' + DH + '</b> ' + ((ROT & 1) ? '{{p_portrait}}' : '{{p_landscape}}');
$('q').oninput = () => { $('qv').textContent = $('q').value; };

// ---------- Browser dreht JPGs selbst nach EXIF? (Testbild 2x1, Orientation 6) ----------
let AUTO_ORIENT = true;
(function(){
  const i = new Image();
  i.onload = () => { AUTO_ORIENT = i.naturalWidth === 1; };
  i.src = 'data:image/jpeg;base64,/9j/4AAQSkZJRgABAQAAAQABAAD/4QAiRXhpZgAATU0AKgAAAAgAAQESAAMAAAABAAYAAAAAAAD/2wBDABALDA4MChAODQ4SERATGCgaGBYWGDEjJR0oOjM9PDkzODdASFxOQERXRTc4UG1RV19iZ2hnPk1xeXBkeFxlZ2P/2wBDARESEhgVGC8aGi9jQjhCY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2P/wAARCAABAAIDASIAAhEBAxEB/8QAHwAAAQUBAQEBAQEAAAAAAAAAAAECAwQFBgcICQoL/8QAtRAAAgEDAwIEAwUFBAQAAAF9AQIDAAQRBRIhMUEGE1FhByJxFDKBkaEII0KxwRVS0fAkM2JyggkKFhcYGRolJicoKSo0NTY3ODk6Q0RFRkdISUpTVFVWV1hZWmNkZWZnaGlqc3R1dnd4eXqDhIWGh4iJipKTlJWWl5iZmqKjpKWmp6ipqrKztLW2t7i5usLDxMXGx8jJytLT1NXW19jZ2uHi4+Tl5ufo6erx8vP09fb3+Pn6/8QAHwEAAwEBAQEBAQEBAQAAAAAAAAECAwQFBgcICQoL/8QAtREAAgECBAQDBAcFBAQAAQJ3AAECAxEEBSExBhJBUQdhcRMiMoEIFEKRobHBCSMzUvAVYnLRChYkNOEl8RcYGRomJygpKjU2Nzg5OkNERUZHSElKU1RVVldYWVpjZGVmZ2hpanN0dXZ3eHl6goOEhYaHiImKkpOUlZaXmJmaoqOkpaanqKmqsrO0tba3uLm6wsPExcbHyMnK0tPU1dbX2Nna4uPk5ebn6Onq8vP09fb3+Pn6/9oADAMBAAIRAxEAPwDFoooryz7w/9k=';
})();

// EXIF-Orientation aus den ersten Bytes einer JPG-Datei lesen
function exifOrientation(buf){
  const v = new DataView(buf);
  if (v.byteLength < 4 || v.getUint16(0) != 0xFFD8) return 1;
  let p = 2;
  while (p + 4 <= v.byteLength){
    const m = v.getUint16(p);
    if ((m & 0xFF00) != 0xFF00) return 1;
    if (m == 0xFFDA) return 1;
    const len = v.getUint16(p + 2);
    if (m == 0xFFE1 && p + 18 <= v.byteLength && v.getUint32(p + 4) == 0x45786966){
      const t = p + 10;
      const le = v.getUint16(t) == 0x4949;
      const ifd = t + v.getUint32(t + 4, le);
      if (ifd + 2 > v.byteLength) return 1;
      const n = v.getUint16(ifd, le);
      for (let i = 0; i < n; i++){
        const e = ifd + 2 + i * 12;
        if (e + 12 > v.byteLength) break;
        if (v.getUint16(e, le) == 0x0112){ const o = v.getUint16(e + 8, le); return (o >= 1 && o <= 8) ? o : 1; }
      }
      return 1;
    }
    p += 2 + len;
  }
  return 1;
}

// ---------- Ziel pruefen: SD-Karte oder Server (aus der Config) ----------
async function listNums(url){
  const r = [];
  try {
    const j = await (await tfetch(url)).json();
    if (!j.error) for (const e of j.entries){
      const m = /^(\d+)\.jpg$/i.exec(e.n);
      if (!e.d && m) r.push(parseInt(m[1], 10));
    }
  } catch(e){}
  return r;
}
async function probeServer(){
  if (!st || !st.host) return 'none';
  const ip = st.host.replace(/:\d+$/, '');
  const cands = [srvBase()];
  for (const p of API_PORTS) if (srvBase() != 'http://' + ip + ':' + p) cands.push('http://' + ip + ':' + p);
  for (const b of cands){
    try {
      const j = await (await tfetch(b + '/api/info', null, 2500)).json();
      if (j.app == 'esp32-bildserver'){ apiBase = b; return j.readonly ? 'ro' : 'api'; }
    } catch(e){}
  }
  apiBase = srvBase();
  // erreichbar, aber ohne Upload (z. B. einfacher Dateiserver)?
  try { await tfetch(srvBase() + '/', {mode:'no-cors'}); return 'noapi'; } catch(e){ return 'down'; }
}
async function refreshTarget(){
  try { st = await (await tfetch('/state.json')).json(); } catch(e){ st = null; }
  try { sd = await (await tfetch('/sd/info')).json(); } catch(e){ sd = null; }
  // Standard: dorthin, wo die Slideshow laut Config gerade ihre Bilder holt
  if (!userDest && st){ dest = st.src == 'sd' ? 'sd' : 'srv'; $('dest').value = dest; }
  // Links: SD-Dateien nur mit Karte, Server-Dateien nur mit eingetragenem Server
  $('lsd').className = sd && sd.present ? '' : 'off';
  $('lsrv').style.display = st && st.host ? '' : 'none';
  if (st){
    $('osd').textContent = '{{p_dest_sd}}' + (st.src == 'sd' ? ' ✓ {{p_active}}' : '');
    $('osrv').textContent = '{{p_dest_srv}}' + (st.host ? ' (' + st.host + ')' : '') + (st.src != 'sd' ? ' ✓ {{p_active}}' : '');
  }
  existing = []; srv = 'none';
  if (dest == 'sd'){
    if (sd && sd.present) existing = await listNums('/sd/list?dir=' + enc(destDir()));
  } else {
    srv = await probeServer();
    if (srv == 'api' || srv == 'ro') existing = await listNums(apiBase + '/api/list?dir=' + enc(destDir()));
  }
  showTarget();
}
function canUpload(){
  if (!st || !sd) return false;
  if (dest == 'sd') return !!sd.present && !(sd.fmt && sd.fmt.running) && !(sd.copy && sd.copy.running);
  return srv == 'api';
}
function showTarget(){
  const t = $('target'), d = destDir(), dd = d == '/' ? '/' : d + '/';
  let h;
  if (!st || !sd) h = '<span class=err>{{f_load_err}}</span>';
  else if (dest == 'sd'){
    h = sd.present ? '💾 {{p_target}} <b>' + esc(dd) + '</b>1.jpg, 2.jpg, …' : '💾 <span class=warn>{{p_nosd}}</span>';
  } else if (srv == 'none') h = '🌐 <span class=warn>{{p_srv_none}}</span>';
  else if (srv == 'down') h = '🌐 <span class=err>' + fill('{{p_srv_down}}', [esc(st.host)]) + '</span>';
  else if (srv == 'noapi') h = '🌐 <span class=warn>' + fill('{{p_srv_noapi}}', [esc(st.host)]) + '</span>';
  else if (srv == 'ro') h = '🌐 <span class=warn>{{p_srv_ro}}</span>';
  else h = '🌐 {{p_srv_target}} <b>' + esc(srvBase() + dd) + '</b>1.jpg, 2.jpg, …'
          + (apiBase != srvBase() ? '<br><small>' + fill('{{p_srv_via}}', [esc(apiBase.replace('http://', ''))]) + '</small>' : '');
  if (canUpload()) h += '<br><small>' + fill('{{p_exist}}', [existing.length, highest()]) + ' · ' + fill('{{p_max}}', [sd.max]) + '</small>';
  if (st && sd){
    if (st.srccfg == 'sd' && st.src != 'sd') h += '<br><span class=warn>{{p_sd_fallback}}</span>';
    if ((dest == 'sd') != (st.src == 'sd')) h += '<br><span class=warn>' + (dest == 'sd' ? '{{p_src_srv}}' : '{{p_src_sd}}') + '</span>';
  }
  t.innerHTML = h;
  $('lappend').textContent = fill('{{p_append}}', [highest() + 1]);
  $('bsd').disabled = busy || !items.length || !canUpload();
  $('bzip').disabled = busy || !items.length;
  $('bclear').disabled = busy || !items.length;
  $('bpick').disabled = busy;
  $('dest').disabled = busy;
  $('cnt').textContent = items.length ? fill('{{p_count}}', [items.length]) : '';
}
$('dest').onchange = () => { userDest = true; dest = $('dest').value; $('target').textContent = '{{f_checking}}'; refreshTarget(); };

// ---------- Auswahl ----------
function addFiles(list){
  if (busy) return;
  const f = [...list].filter(x => /^image\//.test(x.type) || /\.(jpe?g|png|webp|gif|bmp|heic|heif|avif)$/i.test(x.name));
  for (const file of f){
    const it = { file };
    const el = document.createElement('div'); el.className = 'it';
    const img = document.createElement('img'); img.loading = 'lazy'; img.alt = ''; img.src = URL.createObjectURL(file);
    const nm = document.createElement('div'); nm.className = 'nm'; nm.textContent = file.name; nm.title = file.name;
    const inf = document.createElement('div'); inf.className = 'inf'; inf.textContent = fmt(file.size);
    const x = document.createElement('button'); x.className = 'x'; x.textContent = '✕';
    x.onclick = () => { if (busy) return; URL.revokeObjectURL(img.src); el.remove(); items = items.filter(i => i !== it); showTarget(); };
    el.append(img, nm, inf, x);
    Object.assign(it, { el, img, inf });
    items.push(it);
  }
  items.sort((a, b) => a.file.name.localeCompare(b.file.name, undefined, {numeric:true, sensitivity:'base'}));
  const g = $('grid');
  for (const it of items) g.appendChild(it.el);
  showTarget();
}
function clearAll(){
  if (busy) return;
  for (const it of items) URL.revokeObjectURL(it.img.src);
  items = []; $('grid').innerHTML = ''; $('log').innerHTML = ''; setState(''); setProg(0); showTarget();
}
function pick(){
  const i = document.createElement('input');
  i.type = 'file'; i.multiple = true; i.accept = 'image/*';
  i.onchange = () => addFiles(i.files);
  i.click();
}
$('bpick').onclick = pick;
$('bclear').onclick = clearAll;
$('bsd').onclick = () => run(true);
$('bzip').onclick = () => run(false);
const drop = $('drop');
drop.onclick = pick;
drop.ondragover = e => { e.preventDefault(); drop.classList.add('over'); };
drop.ondragleave = () => drop.classList.remove('over');
drop.ondrop = e => { e.preventDefault(); drop.classList.remove('over'); addFiles(e.dataTransfer.files); };

// Hintergrund fuer "ganzes Bild": dasselbe Foto bildschirmfuellend, stark
// verkleinert und wieder vergroessert (= weichgezeichnet), abgedunkelt
// Hintergrund-Unschaerfe: Schieber (Standard aus der Konfiguration) leicht / mittel / stark
const BL_NAMES = ['', '{{s_blur1}}', '{{s_blur2}}', '{{s_blur3}}'];
function blurDiv(){ return [0, 10, 20, 56][parseInt($('blur').value, 10)] || 20; }
function blurUi(){
  $('bv').textContent = BL_NAMES[$('blur').value];
  document.querySelectorAll('.blurrow').forEach(e => e.style.display = $('mode').value == 'blur' ? '' : 'none');
}
$('blur').oninput = blurUi; $('mode').onchange = blurUi; blurUi();
function drawBlurBg(x, img, sw, sh, W, H){
  W = W || DW; H = H || DH;
  const BG_DIV = blurDiv();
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

// ---------- Bild auf Zielgroesse bringen (Display 800x480 oder TV 3840x2160) ----------
const TVW = 3840, TVH = 2160;                 // 4K-Version fuer den Fernseher (Ordner tv/)
async function render(file, mode, q, W, H){
  W = W || DW; H = H || DH;
  const url = URL.createObjectURL(file);
  try {
    const img = new Image();
    img.src = url;
    try { await img.decode(); } catch(e){ throw new Error('{{p_e_fmt}}'); }
    let src = img, sw = img.naturalWidth, sh = img.naturalHeight;
    if (!sw || !sh) throw new Error('{{p_e_fmt}}');

    // Nur fuer alte Browser: EXIF-Drehung selbst anwenden
    if (!AUTO_ORIENT && (/jpe?g$/i.test(file.type) || /\.jpe?g$/i.test(file.name))){
      const o = exifOrientation(await file.slice(0, 131072).arrayBuffer());
      if (o > 1){
        const w = sw, h = sh, c = document.createElement('canvas');
        c.width = o >= 5 ? h : w; c.height = o >= 5 ? w : h;
        const x = c.getContext('2d');
        switch (o){
          case 2: x.transform(-1, 0, 0, 1, w, 0); break;
          case 3: x.transform(-1, 0, 0, -1, w, h); break;
          case 4: x.transform(1, 0, 0, -1, 0, h); break;
          case 5: x.transform(0, 1, 1, 0, 0, 0); break;
          case 6: x.transform(0, 1, -1, 0, h, 0); break;
          case 7: x.transform(0, -1, -1, 0, h, w); break;
          case 8: x.transform(0, -1, 1, 0, 0, w); break;
        }
        x.drawImage(img, 0, 0);
        src = c; sw = c.width; sh = c.height;
      }
    }
    const ow = sw, oh = sh;

    // Zielgeometrie: Quellausschnitt (rx,ry,rw,rh) -> (dx,dy,tw,th) auf Leinwand cw x ch
    let rx = 0, ry = 0, rw = sw, rh = sh, tw, th, cw, ch, dx = 0, dy = 0;
    if (mode == 'crop'){
      const s = Math.max(W / sw, H / sh);
      rw = Math.min(sw, Math.round(W / s)); rh = Math.min(sh, Math.round(H / s));
      rx = Math.floor((sw - rw) / 2); ry = Math.floor((sh - rh) / 2);
      tw = cw = W; th = ch = H;
    } else {
      const s = Math.min(W / sw, H / sh);      // immer maximal gross (auch vergroessern)
      tw = Math.max(1, Math.round(sw * s)); th = Math.max(1, Math.round(sh * s));
      if (mode == 'pad' || mode == 'blur'){ cw = W; ch = H; dx = Math.floor((W - tw) / 2); dy = Math.floor((H - th) / 2); }
      else { cw = tw; ch = th; }
    }

    const orig = src, origW = sw, origH = sh;    // fuer den Hintergrund
    // In Halbierungsschritten verkleinern -> scharfes Ergebnis ohne Treppchen
    while (rw >= tw * 2 && rh >= th * 2){
      const c = document.createElement('canvas');
      c.width = Math.max(tw, Math.round(rw / 2)); c.height = Math.max(th, Math.round(rh / 2));
      const x = c.getContext('2d');
      x.imageSmoothingEnabled = true; x.imageSmoothingQuality = 'high';
      x.drawImage(src, rx, ry, rw, rh, 0, 0, c.width, c.height);
      src = c; rx = 0; ry = 0; rw = c.width; rh = c.height;
    }
    const out = document.createElement('canvas');
    out.width = cw; out.height = ch;
    const x = out.getContext('2d');
    x.fillStyle = '#000'; x.fillRect(0, 0, cw, ch);       // Rand + Transparenz -> schwarz
    if (mode == 'blur' && (tw < cw || th < ch)) drawBlurBg(x, orig, origW, origH, W, H);
    x.imageSmoothingEnabled = true; x.imageSmoothingQuality = 'high';
    x.drawImage(src, rx, ry, rw, rh, dx, dy, tw, th);
    // Canvas -> JPG: immer Baseline, ohne EXIF/ICC
    const blob = await new Promise((res, rej) =>
      out.toBlob(b => b ? res(b) : rej(new Error('{{p_e_enc}}')), 'image/jpeg', q / 100));
    return { blob, w: cw, h: ch, ow, oh };
  } finally { URL.revokeObjectURL(url); }
}

// ---------- Upload einer fertigen Datei ----------
function xhrPost(url, body, onp){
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
function uploadBlob(dir, name, blob, onp){
  if (dest == 'srv')
    return xhrPost(apiBase + '/api/upload?dir=' + enc(dir) + '&name=' + enc(name), blob, onp);
  const fd = new FormData();
  fd.append('file', blob, name);
  return xhrPost('/sd/upload?dir=' + enc(dir), fd, onp);
}

// ---------- ZIP (ohne Kompression, JPGs sind schon komprimiert) ----------
const CRC = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++){ let c = n; for (let k = 0; k < 8; k++) c = (c & 1) ? (0xEDB88320 ^ (c >>> 1)) : (c >>> 1); t[n] = c >>> 0; } return t; })();
function crc32(d){ let c = 0xFFFFFFFF; for (let i = 0; i < d.length; i++) c = CRC[(c ^ d[i]) & 255] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0; }
function makeZip(files){
  const parts = [], cd = [];
  let off = 0;
  const now = new Date();
  const time = (now.getHours() << 11) | (now.getMinutes() << 5) | (now.getSeconds() >> 1);
  const date = ((now.getFullYear() - 1980) << 9) | ((now.getMonth() + 1) << 5) | now.getDate();
  for (const f of files){
    const nm = new TextEncoder().encode(f.name), crc = crc32(f.data), sz = f.data.length;
    const h = new DataView(new ArrayBuffer(30));
    h.setUint32(0, 0x04034b50, true); h.setUint16(4, 20, true);
    h.setUint16(10, time, true); h.setUint16(12, date, true);
    h.setUint32(14, crc, true); h.setUint32(18, sz, true); h.setUint32(22, sz, true);
    h.setUint16(26, nm.length, true);
    parts.push(h, nm, f.data);
    const c = new DataView(new ArrayBuffer(46));
    c.setUint32(0, 0x02014b50, true); c.setUint16(4, 20, true); c.setUint16(6, 20, true);
    c.setUint16(12, time, true); c.setUint16(14, date, true);
    c.setUint32(16, crc, true); c.setUint32(20, sz, true); c.setUint32(24, sz, true);
    c.setUint16(28, nm.length, true); c.setUint32(42, off, true);
    cd.push(c, nm);
    off += 30 + nm.length + sz;
  }
  let cdSize = 0;
  for (const p of cd) cdSize += p.byteLength;
  const e = new DataView(new ArrayBuffer(22));
  e.setUint32(0, 0x06054b50, true);
  e.setUint16(8, files.length, true); e.setUint16(10, files.length, true);
  e.setUint32(12, cdSize, true); e.setUint32(16, off, true);
  return new Blob(parts.concat(cd, [e]), {type:'application/zip'});
}

// ---------- Ablauf ----------
async function run(toSD){
  if (busy || !items.length) return;
  setState('');
  const mode = $('mode').value, q = parseInt($('q').value, 10);
  const replace = document.querySelector('input[name=num]:checked').value == 'replace';
  const tv = $('tv4k').checked;                 // zusaetzlich 4K-Version fuer den Fernseher
  let dir = '/', start = 1, existingTv = [];
  if (toSD){
    await refreshTarget();
    if (!canUpload()){ alert($('target').innerText); return; }
    dir = destDir();
    start = replace ? 1 : highest() + 1;
    const last = start + items.length - 1;
    const where = dest == 'srv' ? srvBase() + dir : 'SD: ' + dir;
    let msg = fill('{{p_q_up}}', [items.length, start, last, where]);
    if (replace){                                 // vorhandene TV-Versionen ebenfalls ersetzen
      const tvd = joinP(dir, 'tv');
      existingTv = await listNums(dest == 'srv' ? apiBase + '/api/list?dir=' + enc(tvd) : '/sd/list?dir=' + enc(tvd));
    }
    if (tv) msg += '\n' + fill('{{p_q_tv}}', [joinP(dir, 'tv')]);
    if (replace && (existing.length || existingTv.length)) msg += '\n' + fill('{{p_q_del}}', [existing.length + existingTv.length]);
    if (last > sd.max) msg += '\n\n' + fill('{{p_q_max}}', [sd.max]);
    if (!confirm(msg + '\n\n' + '{{p_q_go}}')) return;
  }
  busy = true; showTarget();
  $('log').innerHTML = ''; setState(''); setProg(0);
  const zip = [];
  let ok = 0, num = start;
  try {
    if (toSD && dest == 'sd'){
      // Zielordner anlegen (Fehler = existiert schon)
      let acc = '';
      for (const part of (dir + (tv ? '/tv' : '')).split('/').filter(x => x)){
        acc += '/' + part;
        try { await fetch('/sd/mkdir?path=' + enc(acc)); } catch(e){}
      }
      if (replace && (existing.length || existingTv.length)){
        setState('{{p_deleting}}');
        for (const k of existing){
          try { await fetch('/sd/delete?path=' + enc(joinP(dir, k + '.jpg'))); } catch(e){}
        }
        for (const k of existingTv){
          try { await fetch('/sd/delete?path=' + enc(joinP(joinP(dir, 'tv'), k + '.jpg'))); } catch(e){}
        }
      }
    }
    if (toSD && dest == 'srv'){
      const mk = tv ? joinP(dir, 'tv') : dir;
      if (mk != '/') { try { await tfetch(apiBase + '/api/mkdir?path=' + enc(mk), {method:'POST'}); } catch(e){} }
      if (replace && (existing.length || existingTv.length)){
        setState('{{p_deleting}}');
        for (const k of existing){
          try { await tfetch(apiBase + '/api/delete?path=' + enc(joinP(dir, k + '.jpg')), {method:'POST'}); } catch(e){}
        }
        for (const k of existingTv){
          try { await tfetch(apiBase + '/api/delete?path=' + enc(joinP(joinP(dir, 'tv'), k + '.jpg')), {method:'POST'}); } catch(e){}
        }
      }
    }
    for (let i = 0; i < items.length; i++){
      const it = items[i];
      const name = num + '.jpg';
      setState('{{f_img}} ' + (i + 1) + ' / ' + items.length + ' – ' + esc(it.file.name));
      setProg(i / items.length);
      it.el.className = 'it work';
      try {
        const r = await render(it.file, mode, q);
        URL.revokeObjectURL(it.img.src);
        it.img.src = URL.createObjectURL(r.blob);
        it.inf.textContent = r.ow + '×' + r.oh + ' → ' + r.w + '×' + r.h + ', ' + fmt(r.blob.size);
        const part = tv ? 0.3 : 1;                  // Fortschritt: Display-Bild klein, TV-Bild gross
        if (toSD) await uploadBlob(dir, name, r.blob, p => setProg((i + p * part) / items.length));
        else zip.push({ name, data: new Uint8Array(await r.blob.arrayBuffer()) });
        let tvInfo = '';
        if (tv){
          // 4K-Version fuer den Fernseher: immer ganzes Bild + unscharfer Hintergrund, hohe Qualitaet
          const t4 = await render(it.file, 'blur', 92, TVW, TVH);
          if (toSD) await uploadBlob(joinP(dir, 'tv'), name, t4.blob, p => setProg((i + part + p * (1 - part)) / items.length));
          else zip.push({ name: 'tv/' + name, data: new Uint8Array(await t4.blob.arrayBuffer()) });
          tvInfo = '  + 📺 tv/' + name + ' (' + t4.w + '×' + t4.h + ', ' + fmt(t4.blob.size) + ')';
        }
        it.el.className = 'it ok';
        logl('✅ ' + it.file.name + ' → ' + name + '  (' + r.w + '×' + r.h + ', ' + fmt(r.blob.size) + ')' + tvInfo, 'ok');
        ok++; num++;
      } catch(e){
        it.el.className = 'it bad';
        logl('❌ ' + it.file.name + ' – ' + e.message, 'err');
      }
    }
    if (!toSD && zip.length){
      const a = document.createElement('a');
      a.href = URL.createObjectURL(makeZip(zip));
      a.download = 'esp32_' + DW + 'x' + DH + '.zip';
      document.body.appendChild(a); a.click();
      setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 30000);
    }
    setProg(1);
    setState('<span class=' + (ok == items.length ? 'ok' : 'warn') + '>' + fill('{{p_done}}', [ok, items.length]) + '</span>');
    // Slideshow soll die neuen Bilder sofort zaehlen
    if (toSD && ok) { try { await fetch('/control?cmd=recount'); } catch(e){} }
  } finally {
    busy = false;
    await refreshTarget();
  }
}

refreshTarget();
</script>
{{COPY}}
</body></html>
)rawliteral";

// PC-Werkzeug als Download senden (aus dem Flash, stueckweise).
// crlf=true: Zeilenenden als CRLF (Pflicht fuer die Windows-.cmd)
static void sendPcTool(const char *data, const char *name, bool crlf) {
  const size_t len = strlen(data);
  size_t outLen = 0;
  for (size_t i = 0; i < len; i++) {
    if (data[i] == '\r') continue;                // Zeilenenden vereinheitlichen
    if (data[i] == '\n' && crlf) outLen++;
    outLen++;
  }
  server.sendHeader("Content-Disposition", String("attachment; filename=\"") + name + "\"");
  server.sendHeader("Cache-Control", "no-cache");
  server.setContentLength(outLen);
  server.send(200, "application/octet-stream", "");
  static uint8_t buf[1024];
  size_t n = 0;
  for (size_t i = 0; i < len; i++) {
    const char c = data[i];
    if (c == '\r') continue;
    if (c == '\n' && crlf) buf[n++] = '\r';
    buf[n++] = (uint8_t)c;
    if (n >= sizeof(buf) - 2) { server.client().write(buf, n); n = 0; }
  }
  if (n) server.client().write(buf, n);
}

void setupPrepTool() {
  server.on("/prep", HTTP_GET, []() { sendTemplate(PREP_HTML); });
  server.on("/tools/ESP32_Bildtool.cmd", HTTP_GET, []() { sendPcTool(PCTOOL_WIN_CMD, "ESP32_Bildtool.cmd", true); });
  server.on("/tools/esp32_bildtool.py", HTTP_GET, []() { sendPcTool(PCTOOL_LINUX_PY, "esp32_bildtool.py", false); });
  server.on("/tools/Bildserver.cmd", HTTP_GET, []() { sendPcTool(PCTOOL_SRV_CMD, "Bildserver.cmd", true); });
  server.on("/tools/bildserver.py", HTTP_GET, []() { sendPcTool(PCTOOL_SRV_PY, "bildserver.py", false); });
}
