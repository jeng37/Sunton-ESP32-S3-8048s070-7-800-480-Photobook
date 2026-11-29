// ============================================================
// 📺 DLNA – Bilder synchron zur Slideshow auf den Fernseher schicken
// ------------------------------------------------------------
// Das Display ist "Control Point" (Fernbedienung) und Bildquelle,
// der Fernseher (z. B. LG webOS) ist "Media Renderer":
//   1. Suche (SSDP): M-SEARCH an 239.255.255.250:1900 nach
//      urn:schemas-upnp-org:device:MediaRenderer:1
//   2. Geraetebeschreibung (XML) laden -> Name + Steueradresse
//      des Dienstes AVTransport
//   3. Je Bildwechsel: SOAP SetAVTransportURI (Bildadresse + DIDL-
//      Beschreibung "Foto, JPEG") und Play
//   4. Der Fernseher holt das Bild selbst per HTTP:
//      - Bildquelle SD    : http://<Display-IP>/dlna/[Pfad/]tv/N.jpg
//      - Bildquelle Server: http://<Server>/[Pfad/]tv/N.jpg (direkt vom PC)
//      Fehlt die 4K-Version in tv/, wird die Display-Version genommen.
//
// Bedienung im Webinterface (Knopf "📺 TV") oder per HTTP, z. B. aus
// Home Assistant:  /tv/start  /tv/stop  /tv/scan  /tv/state
//
// Wird nach den Bild-/SD-Funktionen und vor WebUI_and_Config_Block.h
// eingebunden. Config: TV_NAME, TV_URL, TV_ACTIVE (config.txt)
// ============================================================
#pragma once
#include <WiFiUdp.h>
#include <HTTPClient.h>

#define DLNA_MAX_DEVS     8
#define DLNA_SCAN_MS      3500UL                // so lange auf Antworten warten
#define DLNA_RETRY_MS     15000UL               // TV nicht erreichbar -> erneut versuchen
// protocolInfo wie Home Assistant (async-upnp-client), das so u. a. LG-TVs ansteuert:
// "*" = keine feste DLNA-Profilangabe -> wird von den meisten Fernsehern angenommen
#define DLNA_PROTO        "http-get:*:image/jpeg:*"
#define DLNA_FEATURES     "DLNA.ORG_PN=JPEG_LRG;DLNA.ORG_OP=00;DLNA.ORG_FLAGS=00900000000000000000000000000000"

struct DlnaDev { String name, ctrl, loc; };
static DlnaDev dlnaDevs[DLNA_MAX_DEVS];
static int dlnaDevCount = 0;
static volatile bool dlnaScanReq = false, dlnaScanning = false, dlnaStopReq = false;
static volatile bool dlnaResend = false;        // Start: aktuelles Bild sofort schicken
static volatile int dlnaShown = 0;              // zuletzt erfolgreich auf dem TV
static String dlnaStatus;                       // Text fuer das Webinterface (unter dataMutex)
static bool dlnaStatusOk = false;

static void dlnaSetStatus(const String &s, bool ok) {
  if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
    dlnaStatus = s;
    dlnaStatusOk = ok;
    xSemaphoreGive(dataMutex);
  }
}

// ---------- kleine Helfer ----------
static String xmlEscape(const String &s) {
  String o;
  o.reserve(s.length() + 16);
  for (size_t i = 0; i < s.length(); i++) {
    const char c = s[i];
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else if (c == '\'') o += "&apos;";
    else o += c;
  }
  return o;
}

static String xmlUnescape(String s) {
  s.replace("&lt;", "<");
  s.replace("&gt;", ">");
  s.replace("&quot;", "\"");
  s.replace("&apos;", "'");
  s.replace("&amp;", "&");
  return s;
}

// Inhalt des ersten <tag>...</tag> ab Position from (ohne Namensraum-Praefix-Pruefung)
static String xmlTag(const String &x, const char *tag, int from = 0, int to = -1) {
  const String a = String("<") + tag + ">", b = String("</") + tag + ">";
  int i = x.indexOf(a, from);
  if (i < 0 || (to >= 0 && i > to)) return "";
  i += a.length();
  int j = x.indexOf(b, i);
  if (j < 0 || (to >= 0 && j > to)) return "";
  String v = x.substring(i, j);
  v.trim();
  return xmlUnescape(v);
}

// Pfad fuer eine URL kodieren ('/' bleibt)
static String urlPath(const String &p) {
  static const char *hex = "0123456789ABCDEF";
  String o;
  for (size_t i = 0; i < p.length(); i++) {
    const uint8_t c = (uint8_t)p[i];
    if (isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
  }
  return o;
}

static String urlDecodePath(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    if (s[i] == '%' && i + 2 < s.length()) {
      char h[3] = {s[i + 1], s[i + 2], 0};
      o += (char)strtol(h, nullptr, 16);
      i += 2;
    } else o += s[i];
  }
  return o;
}

// "http://host:port/a/b.xml" -> "http://host:port"
static String urlRoot(const String &u) {
  int p = u.indexOf("://");
  if (p < 0) return "";
  int s = u.indexOf('/', p + 3);
  return s < 0 ? u : u.substring(0, s);
}

// Pfad der 4K-Version: /[Pfad/]tv/N.jpg
static String tvRelPath(int num) {
  String p = "/";
  if (HOST_PATH.length() > 0) p += HOST_PATH + "/";
  return p + "tv/" + String(num) + ".jpg";
}

// ---------- 1. Suche (SSDP) + 2. Geraetebeschreibung ----------
static bool dlnaReadDevice(const String &loc, DlnaDev &d) {
  HTTPClient http;
  http.setConnectTimeout(2500);
  http.setTimeout(4000);
  if (!http.begin(loc)) return false;
  const int code = http.GET();
  if (code != 200) { http.end(); DBG(TF("l_dlna_descfail", {loc, String(code)})); return false; }
  const String x = http.getString();
  http.end();

  int svc = x.indexOf("urn:schemas-upnp-org:service:AVTransport:");
  if (svc < 0) return false;                       // kann keine Medien abspielen
  int sA = x.lastIndexOf("<service>", svc);
  int sB = x.indexOf("</service>", svc);
  if (sA < 0 || sB < 0) return false;
  String ctrl = xmlTag(x, "controlURL", sA, sB);
  if (ctrl.isEmpty()) return false;

  if (!ctrl.startsWith("http")) {                  // relative Adresse aufloesen
    String base = xmlTag(x, "URLBase");
    base = base.length() ? urlRoot(base) : urlRoot(loc);
    ctrl = base + (ctrl.startsWith("/") ? "" : "/") + ctrl;
  }
  d.name = xmlTag(x, "friendlyName");
  if (d.name.isEmpty()) d.name = urlRoot(loc);
  d.name.replace("\"", "'");                       // config.txt speichert in "..."
  d.ctrl = ctrl;
  d.loc = loc;
  return true;
}

static void dlnaScan() {
  dlnaScanning = true;
  logln(T("l_dlna_scan"));
  String locs[DLNA_MAX_DEVS * 2];
  int nloc = 0;

  WiFiUDP udp;
  if (udp.begin(0)) {
    static const char MSEARCH[] =
      "M-SEARCH * HTTP/1.1\r\n"
      "HOST: 239.255.255.250:1900\r\n"
      "MAN: \"ssdp:discover\"\r\n"
      "MX: 2\r\n"
      "ST: urn:schemas-upnp-org:device:MediaRenderer:1\r\n"
      "USER-AGENT: ESP32 UPnP/1.0 Slideshow/1.0\r\n\r\n";
    const IPAddress grp(239, 255, 255, 250);
    unsigned long t0 = millis(), lastSend = 0;
    int sent = 0;
    char buf[1024];
    while (millis() - t0 < DLNA_SCAN_MS) {
      if (sent < 3 && millis() - lastSend > 700) {   // UDP kann verloren gehen -> 3x senden
        udp.beginPacket(grp, 1900);
        udp.write((const uint8_t *)MSEARCH, sizeof(MSEARCH) - 1);
        udp.endPacket();
        lastSend = millis();
        sent++;
      }
      const int n = udp.parsePacket();
      if (n > 0) {
        const int len = udp.read(buf, sizeof(buf) - 1);
        if (len > 0) {
          buf[len] = 0;
          String r(buf), rl = r;
          rl.toLowerCase();
          int p = rl.indexOf("\nlocation:");
          if (p >= 0) {
            int e = r.indexOf('\r', p + 10);
            if (e < 0) e = r.indexOf('\n', p + 10);
            String loc = r.substring(p + 10, e);
            loc.trim();
            bool dup = false;
            for (int i = 0; i < nloc; i++) if (locs[i] == loc) dup = true;
            if (!dup && nloc < DLNA_MAX_DEVS * 2) locs[nloc++] = loc;
          }
        }
      }
      vTaskDelay(pdMS_TO_TICKS(20));
    }
    udp.stop();
  }

  DlnaDev found[DLNA_MAX_DEVS];
  int nf = 0;
  for (int i = 0; i < nloc && nf < DLNA_MAX_DEVS; i++) {
    DlnaDev d;
    if (dlnaReadDevice(locs[i], d)) {
      bool dup = false;
      for (int k = 0; k < nf; k++) if (found[k].ctrl == d.ctrl) dup = true;
      if (!dup) { found[nf++] = d; logln(TF("l_dlna_found", {d.name, d.ctrl})); }
    }
  }
  if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
    for (int i = 0; i < nf; i++) dlnaDevs[i] = found[i];
    dlnaDevCount = nf;
    xSemaphoreGive(dataMutex);
  }
  logln(TF("l_dlna_scandone", {String(nf)}));
  dlnaScanning = false;
}

// ---------- 3. Steuerbefehle (SOAP) ----------
static int dlnaSoap(const String &ctrl, const char *action, const String &args, String *errOut = nullptr, String *respOut = nullptr) {
  String body;
  body.reserve(args.length() + 400);
  body = "<?xml version=\"1.0\"?>"
         "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
         "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body>"
         "<u:";
  body += action;
  body += " xmlns:u=\"urn:schemas-upnp-org:service:AVTransport:1\"><InstanceID>0</InstanceID>";
  body += args;
  body += "</u:";
  body += action;
  body += "></s:Body></s:Envelope>";

  HTTPClient http;
  http.setConnectTimeout(2500);
  http.setTimeout(6000);
  if (!http.begin(ctrl)) return -1;
  http.addHeader("Content-Type", "text/xml; charset=\"utf-8\"");
  http.addHeader("SOAPAction", String("\"urn:schemas-upnp-org:service:AVTransport:1#") + action + "\"");
  const int code = http.POST(body);
  if (code == 200 && respOut) *respOut = http.getString();
  if (code != 200) {
    String r = code > 0 ? http.getString() : String("");
    String ec = xmlTag(r, "errorCode"), ed = xmlTag(r, "errorDescription");
    String e = String(code) + (ec.length() ? " UPnP " + ec + (ed.length() ? " " + ed : String("")) : String(""));
    if (errOut) *errOut = e;
    logln(TF("l_dlna_soapfail", {action, e}));
  }
  http.end();
  return code;
}

// Zustand des Foto-Betrachters am TV: PLAYING, STOPPED, NO_MEDIA_PRESENT ... ("" = nicht erreichbar)
static String dlnaState(const String &ctrl) {
  String r;
  if (dlnaSoap(ctrl, "GetTransportInfo", "", nullptr, &r) != 200) return "";
  return xmlTag(r, "CurrentTransportState");
}

static String dlnaPlayState;                    // Zustand direkt nach unserem Bild ("" = unbekannt)

// TV-Modus ein/aus (Webinterface, Touch am Display, BOOT-Taste, Home Assistant)
void tvSet(bool on) {
  if (on && TV_URL.isEmpty()) return;
  if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
    tvActive = on;
    if (on) dlnaWant = currentImage;
    xSemaphoreGive(dataMutex);
  }
  dlnaShown = 0;
  dlnaPlayState = "";
  if (on) { dlnaResend = true; dlnaSetStatus(TF("l_dlna_connecting", {TV_NAME}), true); logln(T("l_dlna_start")); }
  else dlnaStopReq = true;
  // NICHT speichern: nach einem Neustart ist der TV-Modus ohnehin aus, und Schreiben in den
  // Flash haelt den Speicherbus an -> das RGB-Display flackert
}

// TV-Modus von selbst beenden (TV aus / am TV andere App gewaehlt) – kein Stop an den TV senden,
// damit z. B. Netflix nicht unterbrochen wird
static void dlnaAutoOff(const char *why) {
  if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
    tvActive = false;
    xSemaphoreGive(dataMutex);
  }
  dlnaShown = 0;
  dlnaPlayState = "";
  dlnaSetStatus(T(why), false);
  logln(String("[TV] ") + T(why));
}

// Adresse, unter der der Fernseher Bild num holen soll (4K-Version, sonst Display-Version)
static String dlnaImageUrl(int num, bool &isTv) {
  isTv = true;
  if (useSD()) {
    String p = tvRelPath(num);
    SD_LOCK();
    const bool has = SD.exists(p);
    SD_UNLOCK();
    if (!has) { p = sdImagePath(num); isTv = false; }
    return "http://" + WiFi.localIP().toString() + "/dlna" + urlPath(p);
  }
  String u = "http://" + HOST_IP + ":" + String(HOST_PORT) + urlPath(tvRelPath(num));
  HTTPClient http;                                 // 4K-Version auf dem Server vorhanden?
  http.setConnectTimeout(2000);
  http.setTimeout(3000);
  int code = -1;
  if (http.begin(u)) { code = http.sendRequest("HEAD"); http.end(); }
  if (code != 200) {
    isTv = false;
    String p = "/";
    if (HOST_PATH.length() > 0) p += HOST_PATH + "/";
    u = "http://" + HOST_IP + ":" + String(HOST_PORT) + urlPath(p + String(num) + ".jpg");
  }
  return u;
}

static bool dlnaShow(const String &ctrl, int num, String &err, bool &unreach) {
  unreach = false;
  bool isTv;
  const String url = dlnaImageUrl(num, isTv);
  DBG(TF("l_dlna_url", {String(num), url}));
  const String didl =
    "<DIDL-Lite xmlns=\"urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/\" "
    "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:upnp=\"urn:schemas-upnp-org:metadata-1-0/upnp/\">"
    "<item id=\"0\" parentID=\"-1\" restricted=\"false\">"
    "<dc:title>" + xmlEscape(DEVICE_NAME + " " + String(num)) + "</dc:title>"
    "<upnp:class>object.item.imageItem</upnp:class>"
    "<res protocolInfo=\"" DLNA_PROTO "\">" + xmlEscape(url) + "</res>"
    "</item></DIDL-Lite>";
  const String args = "<CurrentURI>" + xmlEscape(url) + "</CurrentURI>"
                      "<CurrentURIMetaData>" + xmlEscape(didl) + "</CurrentURIMetaData>";

  int code = dlnaSoap(ctrl, "SetAVTransportURI", args, &err);
  if (code == 500) {                               // manche TVs: erst stoppen, dann neues Bild
    dlnaSoap(ctrl, "Stop", "");
    vTaskDelay(pdMS_TO_TICKS(300));
    code = dlnaSoap(ctrl, "SetAVTransportURI", args, &err);
  }
  if (code != 200) { if (code < 0) { err = T("l_dlna_off"); unreach = true; } return false; }
  code = dlnaSoap(ctrl, "Play", "<Speed>1</Speed>", &err);
  if (code != 200 && code != 701 && code != 500) { if (code < 0) { err = T("l_dlna_off"); unreach = true; } return false; }
  logln(TF(isTv ? "l_dlna_shown4k" : "l_dlna_shown", {String(num)}));
  return true;
}

// ---------- Hintergrund-Task ----------
static void dlnaTask(void *) {
  unsigned long nextTry = 0;
  int fails = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(150));
    if (otaActive || Update.isRunning() || factoryResetPending) continue;
    const bool sta = WiFi.status() == WL_CONNECTED;

    if (dlnaScanReq) {
      dlnaScanReq = false;
      if (sta) dlnaScan();
      continue;
    }

    String ctrl, name;
    bool active = false;
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
      ctrl = TV_URL; name = TV_NAME; active = tvActive;
      xSemaphoreGive(dataMutex);
    }

    if (dlnaStopReq) {
      dlnaStopReq = false;
      if (sta && ctrl.length()) dlnaSoap(ctrl, "Stop", "");
      dlnaShown = 0;
      dlnaSetStatus(T("l_dlna_stopped"), true);
      logln(T("l_dlna_stopped"));
      continue;
    }
    if (!active || !sta || ctrl.isEmpty()) continue;

    const int want = dlnaWant;
    const bool resend = dlnaResend;
    if (want <= 0 || (want == dlnaShown && !resend)) continue;
    if (millis() < nextTry && !dlnaResend) continue;
    dlnaResend = false;
    if (resend) fails = 0;

    // Wurde am Fernseher inzwischen etwas anderes gewaehlt (Netflix, TV, Zurueck-Taste)?
    // Dann den Foto-Betrachter NICHT wieder starten, sondern den TV-Modus beenden.
    if (!resend && dlnaShown > 0 && dlnaPlayState.length()) {
      String now = dlnaState(ctrl);
      if (now.isEmpty()) { vTaskDelay(pdMS_TO_TICKS(1000)); now = dlnaState(ctrl); }   // einmal nachfragen
      DBG(TF("l_dlna_state", {now.length() ? now : String("-"), dlnaPlayState}));
      if (now.isEmpty()) { dlnaAutoOff("l_dlna_tvoff"); continue; }
      if (now != dlnaPlayState && (now == "STOPPED" || now == "NO_MEDIA_PRESENT")) { dlnaAutoOff("l_dlna_userleft"); continue; }
    }

    String err;
    bool unreach;
    if (dlnaShow(ctrl, want, err, unreach)) {
      dlnaShown = want;
      fails = 0;
      dlnaSetStatus(TF("l_dlna_status_on", {name, String(want)}), true);
      // Zustand merken, den der TV mit unserem Bild meldet (Vergleich beim naechsten Wechsel)
      vTaskDelay(pdMS_TO_TICKS(2500));
      dlnaPlayState = dlnaState(ctrl);
      DBG(TF("l_dlna_state", {dlnaPlayState.length() ? dlnaPlayState : String("-"), String("(") + T("l_dlna_after") + ")"}));
    } else {
      dlnaShown = 0;
      fails++;
      nextTry = millis() + DLNA_RETRY_MS;
      dlnaSetStatus(TF("l_dlna_status_err", {name, err}), false);
      if (unreach && name.length()) {
        // LG & Co. wechseln nach jedem Einschalten den Port ihres DLNA-Dienstes:
        // sofort neu suchen (nach Name), neue Adresse uebernehmen und gleich nochmal senden
        dlnaScan();
        String nctrl;
        bool seen = false;
        if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
          for (int i = 0; i < dlnaDevCount; i++)
            if (dlnaDevs[i].name == name) {
              seen = true;
              if (dlnaDevs[i].ctrl != TV_URL) { TV_URL = dlnaDevs[i].ctrl; nctrl = TV_URL; }
            }
          xSemaphoreGive(dataMutex);
        }
        if (nctrl.length()) {
          logln(TF("l_dlna_newaddr", {name, nctrl}));
          if (configLoaded) saveConfig();
          fails = 0;
          nextTry = 0;
          dlnaResend = true;                        // sofort mit neuer Adresse senden
          continue;
        }
        if (!seen) dlnaSetStatus(TF("l_dlna_notfound", {name}), false);
      }
      // TV laenger nicht erreichbar (ausgeschaltet) -> TV-Modus beenden, damit er sich beim
      // naechsten Einschalten nicht ungefragt vor Netflix & Co. draengt
      if (unreach && fails >= 4) { dlnaAutoOff("l_dlna_tvoff"); fails = 0; continue; }
    }
  }
}

// ---------- 4. Bilder fuer den Fernseher ausliefern (/dlna/...) ----------
// Mit DLNA-Kopfzeilen, damit der TV das Foto annimmt. Wird aus onNotFound aufgerufen.
static bool dlnaServeFile() {
  const String uri = server.uri();
  if (!uri.startsWith("/dlna/")) return false;
  const String path = cleanPath(urlDecodePath(uri.substring(5)));
  if (path.isEmpty() || !sdReady) { server.send(404, "text/plain", T("e_nf")); return true; }
  SD_LOCK();
  File f = SD.open(path, FILE_READ);
  const bool ok = f && !f.isDirectory();
  const size_t size = ok ? f.size() : 0;
  if (f && !ok) f.close();
  SD_UNLOCK();
  if (!ok) { server.send(404, "text/plain", T("e_nf")); return true; }

  server.sendHeader("transferMode.dlna.org", "Interactive");
  server.sendHeader("contentFeatures.dlna.org", DLNA_FEATURES);
  server.sendHeader("Accept-Ranges", "none");
  server.sendHeader("Cache-Control", "no-cache");
  server.setContentLength(size);
  server.send(200, "image/jpeg", "");
  if (server.method() != HTTP_HEAD) {
    static uint8_t buf[4096];
    size_t sent = 0;
    while (sent < size) {
      SD_LOCK();
      const size_t n = f.read(buf, sizeof(buf));
      SD_UNLOCK();
      if (n == 0) break;
      if (server.client().write(buf, n) != n) break;   // TV hat abgebrochen
      sent += n;
    }
  }
  SD_LOCK();
  f.close();
  SD_UNLOCK();
  DBG(TF("l_dlna_served", {path, String((unsigned)size), server.client().remoteIP().toString()}));
  return true;
}

// ---------- Webinterface / Home Assistant ----------
void setupDlnaWeb() {
  server.on("/tv/state", HTTP_GET, []() {
    String j = "{";
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
      j += "\"active\":" + String(tvActive ? "true" : "false");
      j += ",\"name\":\"" + jsonEscape(TV_NAME) + "\"";
      j += ",\"status\":\"" + jsonEscape(dlnaStatus) + "\",\"ok\":" + String(dlnaStatusOk ? "true" : "false");
      j += ",\"shown\":" + String((int)dlnaShown);
      j += ",\"scanning\":" + String(dlnaScanning || dlnaScanReq ? "true" : "false");
      j += ",\"sta\":" + String(WiFi.status() == WL_CONNECTED ? "true" : "false");
      j += ",\"devices\":[";
      for (int i = 0; i < dlnaDevCount; i++) {
        if (i) j += ",";
        j += "{\"n\":\"" + jsonEscape(dlnaDevs[i].name) + "\",\"sel\":" + String(dlnaDevs[i].ctrl == TV_URL ? "true" : "false") + "}";
      }
      j += "]";
      xSemaphoreGive(dataMutex);
    }
    j += "}";
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.send(200, "application/json", j);
  });

  server.on("/tv/scan", HTTP_GET, []() {
    if (WiFi.status() != WL_CONNECTED) { server.send(200, "text/plain", T("e_nowifi")); return; }
    dlnaScanReq = true;
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.send(200, "text/plain", "OK");
  });

  server.on("/tv/select", HTTP_GET, []() {
    const int i = server.arg("i").toInt();
    bool ok = false;
    String name;
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
      if (i >= 0 && i < dlnaDevCount) {
        TV_NAME = dlnaDevs[i].name;
        TV_URL = dlnaDevs[i].ctrl;
        name = TV_NAME;
        ok = true;
      }
      xSemaphoreGive(dataMutex);
    }
    if (!ok) { server.send(200, "text/plain", T("e_badpath")); return; }
    logln(TF("l_dlna_selected", {name}));
    if (configLoaded) saveConfig();
    if (tvActive) { dlnaShown = 0; dlnaResend = true; }
    server.send(200, "text/plain", "OK");
  });

  server.on("/tv/start", HTTP_GET, []() {
    server.sendHeader("Access-Control-Allow-Origin", "*");
    if (TV_URL.isEmpty()) { server.send(200, "text/plain", T("l_dlna_notv")); return; }
    tvSet(true);
    server.send(200, "text/plain", "OK");
  });

  server.on("/tv/stop", HTTP_GET, []() {
    tvSet(false);
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.send(200, "text/plain", "OK");
  });
}

void dlnaInit() {
  // nach einem Neustart NICHT automatisch auf den TV senden (koennte Netflix & Co. verdraengen)
  if (tvActive) { tvActive = false; logln(T("l_dlna_bootoff")); }
  xTaskCreatePinnedToCore(dlnaTask, "dlna", 8192, nullptr, 1, nullptr, 1);
}
