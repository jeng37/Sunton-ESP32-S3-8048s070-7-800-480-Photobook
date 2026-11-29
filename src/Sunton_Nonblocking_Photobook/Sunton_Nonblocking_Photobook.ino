// ============================================================
// 🖼️ Sunton ESP32-S3 7" Slideshow Pro  (ESP32-8048S070 / 8048S070C)
//    Version 2.0.0 – 2026-10-29        © 2026 by Girst Patrick
// ------------------------------------------------------------
// Arduino-IDE:  Board            = ESP32S3 Dev Module
//               PSRAM            = OPI PSRAM   (Pflicht!)
//               Flash Size       = 16MB (128Mb), QIO 80MHz
//               USB CDC On Boot  = Disabled
//               Partition Scheme = Custom (partitions.csv im Sketch-Ordner)
//   Getestet mit ESP32-Core 3.3.2, GFX Library for Arduino 1.6.9,
//   JPEGDEC 1.8.4
// ------------------------------------------------------------
// Dateien im Sketch-Ordner:
//   Sunton_Nonblocking_Photobook.ino  Hauptprogramm (Display, WLAN, SD, Slideshow, Touch)
//   ImagePipeline.h       JPEG -> fertiges Displaybild (EXIF-Drehung, Skalierung,
//                         unscharfer Hintergrund), offscreen
//   WebUI_and_Config_Block.h  Webinterface: Hauptseite, Setup, Datei-Manager,
//                         Config-Editor, OTA, Werksreset
//   PrepTool.h            "Bilder vorbereiten" (Bildbearbeitung im Browser)
//   Dlna.h                Bilder per DLNA auf den Fernseher (z. B. LG webOS)
//   PcTools.h             PC-Werkzeuge zum Herunterladen (Bild-Tool + Bildserver,
//                         Windows .cmd / Linux .py)
//   Lang.h                Texte Deutsch / English / Français
//   partitions.csv        2x 3 MB App (OTA) + FFat fuer config.txt
// ------------------------------------------------------------
// Ersteinrichtung / nach "Alles loeschen":
//   1. Am Display Sprache waehlen (antippen, ohne Touch: BOOT-Taste
//      kurz = weiter, 1 s halten = OK) – oder am Handy.
//   2. Mit dem WLAN "ESP32-Slideshow-Setup" (Passwort 12345678)
//      verbinden. Die Setup-Seite oeffnet sich automatisch (Captive
//      Portal), sonst http://192.168.4.1 im Browser aufrufen.
//   3. WLAN + Bildquelle eintragen und speichern -> Neustart.
//   Klappt die WLAN-Verbindung spaeter nicht, startet derselbe AP als
//   Fallback (Neustart/neuer WLAN-Versuch nach 5 Min. ohne Client).
// ------------------------------------------------------------
// Bildquelle: Server (HTTP) oder SD-Karte (umschaltbar im Setup).
//   Gleiche Ordnerstruktur auf Server und SD (HOST_PATH leer = Hauptordner):
//     /[HOST_PATH/]1.jpg, 2.jpg, ...      Display-Bilder (800x480)
//     /[HOST_PATH/]tv/1.jpg, 2.jpg, ...   4K-Bilder fuer den Fernseher (3840x2160)
//   Darstellung (config FILL_MODE): 2 = ganzes Bild + unscharfer Hintergrund
//   (Standard), 1 = zuschneiden, 0 = schwarzer Rand. Kleine Bilder werden
//   vergroessert, EXIF-Drehung wird beachtet. Unschaerfe des Hintergrunds:
//   BLUR_LEVEL 1 = leicht, 2 = mittel, 3 = stark (Konfiguration -> Anzeige).
// ------------------------------------------------------------
// Webinterface (http://<Display-IP>/):
//   /          Slideshow steuern (Zurueck/Start/Stop/Weiter, Intervall,
//              180°-Drehung, 📺 TV, Alles loeschen, Log, OTA-Update)
//   /setup     Konfiguration, gegliedert: Sprache | WLAN | Bilder (Quelle, Server,
//              Ordner) | Anzeige (Intervall, Drehung, Darstellung) | Geraet &
//              Netzwerk – zu jedem Feld eine Erklaerung (Maus darueber / ⓘ antippen)
//   /prep      Bilder vorbereiten: im Browser auf Displaygroesse bringen,
//              + 4K-Version fuer den TV, hochladen auf SD oder Server, ZIP
//   /files     SD-Datei-Manager (nur mit Karte), /srvfiles Server-Dateien –
//              Display- und TV-Bild immer als Paar
//   /edit      config.txt bearbeiten
//   /tv/start, /tv/stop, /tv/scan, /tv/state   Fernseher (auch fuer Home Assistant)
//   /tools/... PC-Werkzeuge (Bild-Tool, Bildserver)
// ------------------------------------------------------------
// Am Display: antippen -> Slideshow haelt an, Leiste  < | Zoom- | Zoom+ | TV | > WEITER
//   Zoom 1x/1.5x/2x/3x, Ausschnitt mit dem Finger verschieben; ins Bild tippen =
//   Leiste aus/ein; angehalten bis WEITER (oder 5 Min. ohne Beruehrung).
//   BOOT-Taste 1 s = TV an/aus
// Fernseher (DLNA): zeigt synchron dasselbe Bild in 4K. Der TV-Modus geht
//   von selbst aus, wenn am TV etwas anderes gewaehlt (Netflix ...) oder der
//   TV ausgeschaltet wird, und ist nach einem Neustart immer aus.
// PC-Server: ESP32-Bildserver (bildserver.py / Bildserver.cmd) nimmt Uploads an,
//   neben Apache & Co. auf Port 8080 oder 8099 (bildserver_installieren.sh).
// ------------------------------------------------------------
// Versionen:
//   2.0.0 (2026-10-29)  4K-TV per DLNA, Touch-Leiste, Datei-Manager fuer SD
//                       und Server (Display/TV-Paare), Bilder vorbereiten im
//                       Browser, unscharfer Hintergrund, Sprachauswahl am
//                       Display, Werksreset, Versionsanzeige, Konfiguration
//                       gegliedert mit Erklaerungen, Unschaerfe-Regler,
//                       Anhalten + Zoom per Touch
//   1.x                 Slideshow von Server/SD, Webinterface, OTA, 3 Sprachen
// ============================================================

#define FW_VERSION "2.0.0"
#define FW_DATE    "2026-10-29"

#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <DNSServer.h>
#include <FFat.h>
#include <SPI.h>
#include <SD.h>
#include "sd_diskio.h"                        // Low-Level-Zugriff fuer Formatieren
#include "ff.h"
#include "diskio.h"
#include <Update.h>
#include <Wire.h>                               // Touch-Controller GT911 (Sprachauswahl)
#include <Arduino_GFX_Library.h>
#include <JPEGDEC.h>
#define PIPE_YIELD()  vTaskDelay(1)
#define PIPE_MILLIS() millis()
#include "ImagePipeline.h"                      // JPEG -> fertiges Displaybild (offscreen)
#include "Lang.h"                               // Deutsch / English / Francais
#include <ArduinoOTA.h>
#include <HTTPUpdateServer.h>
#include <ESPmDNS.h>
#include <esp_heap_caps.h>
#include <esp_system.h>

// Farbnamen: GFX Library >= 1.5 nutzt RGB565_xxx, aeltere Versionen BLACK/RED/...
// -> funktioniert mit beiden Versionen
#ifndef BLACK
  #define BLACK  RGB565_BLACK
  #define RED    RGB565_RED
  #define GREEN  RGB565_GREEN
  #define CYAN   RGB565_CYAN
  #define YELLOW RGB565_YELLOW
  #define WHITE  RGB565_WHITE
#endif

// ============================================================
// ⚙️ Konstanten
// ============================================================
#define GFX_BL            2
// Touch (GT911, nur Variante ESP32-8048S070C) – ohne INT-Leitung, wird abgefragt
#define TOUCH_SDA         19
#define TOUCH_SCL         20
#define TOUCH_RST         38
#define BOOT_BTN          0                       // BOOT-Taste: Sprachauswahl ohne Touch
#define MAX_JPEG_SIZE     (4UL * 1024UL * 1024UL) // max. Dateigroesse eines Bildes (4 MB)
#define LCD_BOUNCE_PX     (800 * 10)              // Display-Bounce-Buffer (gegen Flackern)
#define LOG_MAX           8192                    // WebLog-Puffer (Bytes)
#define WIFI_TIMEOUT_MS   15000UL                 // WLAN-Verbindungsversuch beim Boot
#define AP_IDLE_RESTART   (5UL * 60UL * 1000UL)   // AP-Fallback: Neustart ohne Client
#define RECOUNT_MS        (10UL * 60UL * 1000UL)  // nach Durchlauf Bilder neu zaehlen
#define RETRY_COUNT_MS    30000UL                 // keine Bilder -> erneut zaehlen
#define WIFI_RECONNECT_MS 60000UL                 // WLAN weg -> reconnect-Intervall

static const char *AP_SSID  = "ESP32-Slideshow-Setup";
static const char *AP_PASS  = "12345678";         // min. 8 Zeichen
static const char *OTA_USER = "admin";
static const char *OTA_PASS = "ChangeMe-OTA";

// ============================================================
// 🐞 Detail-Log (WebUI-Checkbox "LOG")
//    - laeuft komplett im RAM (PSRAM-Ringpuffer, 512 KB) -> KEINE
//      Flash-Schreibzugriffe im Betrieb (die liessen das Display flackern)
//    - die letzten ~6 KB stehen zusaetzlich im RTC-Speicher; der
//      ueberlebt einen Absturz und wird beim naechsten Start einmalig
//      nach /crash.log gesichert
// ============================================================
#define RAMLOG_SIZE     (256UL * 1024UL)          // PSRAM-Ringpuffer (nur bei aktivem LOG)
#define RTCLOG_SIZE     6144                      // absturzsicherer Ringpuffer
#define CRASH_FILE      "/crash.log"
#define CRASH_FILE_MAX  (64UL * 1024UL)
#define DEBUG_STATS_MS  30000UL                   // Speicher-Statistik im Detail-Log

bool debugLog = false;          // wird in config.txt gespeichert (DEBUG_LOG)
bool fsReady = false;           // FFat gemountet
TaskHandle_t webLoopTaskHandle = nullptr;

// Detail-Meldung: kostet nichts, wenn LOG aus ist
#define DBG(x) do { if (debugLog) logln(String("[DBG] ") + (x)); } while (0)

// ---------- Ringpuffer-Hilfen ----------
static void ringWrite(char *buf, uint32_t cap, uint32_t *head, uint32_t *wrapped,
                      const char *src, size_t n) {
  while (n) {
    size_t k = cap - *head;
    if (k > n) k = n;
    memcpy(buf + *head, src, k);
    *head += k; src += k; n -= k;
    if (*head >= cap) { *head = 0; *wrapped = 1; }
  }
}
static inline uint32_t ringUsed(uint32_t cap, uint32_t head, uint32_t wrapped) {
  return wrapped ? cap : head;
}
// Byte an logischer Position pos (0 = aeltestes Byte) kopieren
static size_t ringRead(const char *buf, uint32_t cap, uint32_t head, uint32_t wrapped,
                       size_t pos, char *dst, size_t n) {
  size_t used = ringUsed(cap, head, wrapped);
  if (pos >= used) return 0;
  if (n > used - pos) n = used - pos;
  size_t start = wrapped ? head : 0;
  for (size_t i = 0; i < n; ) {
    size_t p = (start + pos + i) % cap;
    size_t k = cap - p;
    if (k > n - i) k = n - i;
    memcpy(dst + i, buf + p, k);
    i += k;
  }
  return n;
}

// PSRAM-Log
static char *ramLog = nullptr;
static uint32_t ramHead = 0, ramWrapped = 0;

// RTC-Log (ueberlebt Absturz-Neustarts, nicht aber Stromausfall)
#define RTCLOG_MAGIC 0x10C5AFE1UL
struct RtcLog {
  uint32_t magic;
  uint32_t head;
  uint32_t wrapped;
  char buf[RTCLOG_SIZE];
};
RTC_NOINIT_ATTR static RtcLog rtcLog;

// PSRAM-Log erst anlegen, wenn LOG eingeschaltet wird (spart Speicher fuer grosse Bilder)
static bool ensureRamLog() {
  if (ramLog) return true;
  ramLog = (char *)heap_caps_malloc(RAMLOG_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  ramHead = ramWrapped = 0;
  return ramLog != nullptr;
}

static void rtcLogReset() {
  rtcLog.head = 0;
  rtcLog.wrapped = 0;
  rtcLog.magic = RTCLOG_MAGIC;
}

// ============================================================
// 🧭 "Brotkrumen": letzter Arbeitsschritt im RTC-Speicher.
//    Ueberlebt Absturz-Neustarts (nicht Stromausfall) – auch
//    ohne Detail-Log und ohne Flash-Schreibzugriffe.
// ============================================================
RTC_NOINIT_ATTR static uint32_t crumbMagic;
RTC_NOINIT_ATTR static char crumbText[96];
#define CRUMB_MAGIC 0xC0FFEE42UL

static void breadcrumb(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(crumbText, sizeof(crumbText), fmt, ap);
  va_end(ap);
  crumbMagic = CRUMB_MAGIC;
}

// ============================================================
// 🧠 Tasks & Synchronisation
// ============================================================
void mainLoopTask(void *param);
bool slideTouchPoll(int shownNum, int &readyNum);   // Touch: anhalten, Zoom, TV (Leiste)
extern int canvasNum;                           // welches Bild gerade in canvas steht
void tvSet(bool on);                            // TV (DLNA) an/aus, siehe Dlna.h
TaskHandle_t photoTaskHandle = nullptr;
SemaphoreHandle_t dataMutex;                      // schuetzt geteilte Daten
volatile bool forceImageChange = false;           // Button-Klick -> Bild sofort wechseln
volatile bool flipRequest = false;                // Webinterface: Display um 180 Grad drehen
volatile bool factoryResetPending = false;        // "Alles loeschen": Config nicht mehr ueberschreiben
volatile bool otaActive = false;                  // ArduinoOTA laeuft

// ============================================================
// DISPLAY
// ============================================================
Arduino_ESP32RGBPanel *rgbpanel = nullptr;      // wird in setup() erzeugt (Bounce-Buffer per Config)
bool lcdBounce = true;                          // config: LCD_BOUNCE

Arduino_RGB_Display *display = nullptr;
JPEGDEC jpeg;
WebServer server(80);
HTTPUpdateServer httpUpdater;
DNSServer dnsServer;

// ============================================================
// VARIABLEN
// ============================================================
String WIFI_SSID, WIFI_PASSWORD, HOST_IP, HOST_PATH, DEVICE_NAME;
int HOST_PORT = 8080, MAX_IMAGES = 50;
String LOCAL_IP, GATEWAY, SUBNET;
String TV_NAME, TV_URL;                         // DLNA-Fernseher (Dlna.h)
bool tvActive = false;                          // Bilder auch auf dem TV zeigen
volatile int dlnaWant = 0;                      // Bild, das der TV zeigen soll (= Display)
String logBuffer;
int currentImage = 1;
int totalImages = 0;
bool slideshowActive = true;
unsigned long lastSlide = 0;
int slideInterval = 10;
int ROTATION = 1;
bool configLoaded = false;

bool apMode = false;          // Setup-/Fallback-AP aktiv
bool firstSetup = false;      // keine WLAN-Daten vorhanden
bool langChosen = true;       // false: LANGUAGE in config.txt leer -> zuerst Sprache waehlen
volatile bool langScreenActive = false;   // Sprachauswahl wird gerade am Display angezeigt
unsigned long lastApClient = 0;
unsigned long lastWifiOk = 0;
String scanListHtml;          // Ergebnis der WLAN-Suche (HTML)
bool scanDone = false;        // WLAN-Suche wurde schon ausgefuehrt

// Bildpuffer: einmalig im PSRAM reserviert (keine Fragmentierung)
uint8_t *imgBuffer = nullptr;                   // geladene JPEG-Datei (PSRAM, 4 MB)
size_t imgSize = 0;
uint16_t *decodeBuf = nullptr;                  // Zwischenpuffer Dekodierung (PSRAM, 2 MB)
uint16_t *canvas = nullptr;                     // fertig berechnetes naechstes Bild (PSRAM, 750 KB)
volatile bool abortPreload = false;             // Weiter/Zurueck: Vorladen abbrechen

// ============================================================
// 💾 SD-Karte (Sunton 7": SPI-Slot, CS=10, MOSI=11, SCK=12, MISO=13)
// ============================================================
#define SD_CS    10
#define SD_MOSI  11
#define SD_SCK   12
#define SD_MISO  13
#define SD_FREQ  20000000UL
#define SD_CHECK_MS 3000UL                       // Karte einlegen/entnehmen erkennen

SPIClass sdSPI(FSPI);
SemaphoreHandle_t sdMutex;                      // ALLE SD-Zugriffe nur unter diesem Mutex
#define SD_LOCK()   xSemaphoreTake(sdMutex, portMAX_DELAY)
#define SD_UNLOCK() xSemaphoreGive(sdMutex)

volatile bool sdReady = false;                  // Karte eingelegt und gemountet
volatile bool sdChanged = false;                // Karte eingelegt/entnommen -> neu zaehlen
volatile bool sdStatsDirty = true;              // Belegung neu berechnen
String sdTypeText = "-";
uint64_t sdTotalBytes = 0, sdUsedBytes = 0;
bool sourceSD = false;                          // config: IMAGE_SOURCE = "sd"
int blurLevel = 2;                              // config: BLUR_LEVEL 1 = leicht, 2 = mittel, 3 = stark
int fitMode = PIPE_FIT_BLUR;                    // config: FILL_MODE  2 = ganzes Bild + unscharfer Hintergrund,
                                                //                    1 = zuschneiden, 0 = schwarzer Rand
volatile bool sdUnformatted = false;            // Karte steckt, aber kein lesbares FAT-Dateisystem
uint64_t sdRawBytes = 0;                        // Kapazitaet einer unformatierten Karte
volatile bool formatRunning = false;
String formatMsg = "";

// Bildschirm fuer Slideshow vorbereitet (Rotation gesetzt)?
volatile bool slideshowScreenReady = false;
unsigned long offlineSdStartAt = 0;             // SD-Slideshow ohne WLAN: Startzeit

// "Bilder vom Server auf SD kopieren" (laeuft im Foto-Task)
volatile bool copyRequest = false, copyCancel = false, copyRunning = false;
int copyPos = 0, copyOk = 0, copyMissing = 0, copyFail = 0;      // nur der Foto-Task schreibt
String copyStatus = "";

// ============================================================
// LOG (thread-sicher, nicht rekursiv!)
// WICHTIG: niemals aufrufen, waehrend dataMutex gehalten wird.
// ============================================================
void logln(const String &msg) {
  if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
    char ts[20];
    unsigned long m = millis();
    snprintf(ts, sizeof(ts), "[%6lu.%03lu] ", m / 1000, m % 1000);
    String line = debugLog ? String(ts) + msg : msg;

    Serial.println(line);
    logBuffer += line;
    logBuffer += '\n';
    if (logBuffer.length() > LOG_MAX)
      logBuffer = logBuffer.substring(logBuffer.length() - LOG_MAX);

    // RTC-Ringpuffer: immer (mit Zeitstempel), kostet keine Flash-Zugriffe
    if (rtcLog.magic == RTCLOG_MAGIC) {
      if (!debugLog) ringWrite(rtcLog.buf, RTCLOG_SIZE, &rtcLog.head, &rtcLog.wrapped, ts, strlen(ts));
      ringWrite(rtcLog.buf, RTCLOG_SIZE, &rtcLog.head, &rtcLog.wrapped, line.c_str(), line.length());
      ringWrite(rtcLog.buf, RTCLOG_SIZE, &rtcLog.head, &rtcLog.wrapped, "\n", 1);
    }
    // PSRAM-Ringpuffer: nur bei aktivem Detail-Log
    if (debugLog && ramLog) {
      ringWrite(ramLog, RAMLOG_SIZE, &ramHead, &ramWrapped, line.c_str(), line.length());
      ringWrite(ramLog, RAMLOG_SIZE, &ramHead, &ramWrapped, "\n", 1);
    }
    xSemaphoreGive(dataMutex);
  }
}

// RTC-Log beim Start sichern, BEVOR neue Meldungen ihn ueberschreiben
static char crashSnap[RTCLOG_SIZE + 1];
static size_t takeRtcSnapshot() {
  size_t n = 0;
  if (rtcLog.magic == RTCLOG_MAGIC && rtcLog.head < RTCLOG_SIZE && rtcLog.wrapped <= 1) {
    uint32_t used = ringUsed(RTCLOG_SIZE, rtcLog.head, rtcLog.wrapped);
    n = ringRead(rtcLog.buf, RTCLOG_SIZE, rtcLog.head, rtcLog.wrapped, 0, crashSnap, used);
    if (rtcLog.wrapped) {                     // erste (angeschnittene) Zeile ueberspringen
      char *nl = (char *)memchr(crashSnap, '\n', n);
      if (nl) { size_t skip = nl + 1 - crashSnap; memmove(crashSnap, nl + 1, n - skip); n -= skip; }
    }
  }
  crashSnap[n] = 0;
  rtcLogReset();
  return n;
}

// Nach einem Absturz: Bericht einmalig beim Booten nach /crash.log schreiben
// (passiert vor der Slideshow – ein kurzes Flackern stoert hier nicht)
static String saveCrashLog(const char *reason, const String &lastStep, size_t snapLen) {
  if (!fsReady) return T("l_crash_nofs");
  if (FFat.exists(CRASH_FILE)) {              // Groesse begrenzen: aeltere Berichte verwerfen
    File chk = FFat.open(CRASH_FILE, "r");
    size_t sz = chk ? chk.size() : 0;
    if (chk) chk.close();
    if (sz > CRASH_FILE_MAX) FFat.remove(CRASH_FILE);
  }
  File f = FFat.open(CRASH_FILE, FILE_APPEND);
  if (!f) return TF("l_crash_nowr", {CRASH_FILE});
  f.print(String("\n========== ") + T("l_crash_head") + ": ");
  f.print(reason);
  f.print(String(" ==========\n") + T("l_crash_step") + ": ");
  f.print(lastStep.length() ? lastStep : String(T("l_unknown")));
  f.print(String("\n") + T("l_crash_lines") + "\n");
  if (snapLen) f.write((const uint8_t *)crashSnap, snapLen);
  else f.print(String(T("l_crash_none")) + "\n");
  f.print(String("========== ") + T("l_crash_end") + " ==========\n");
  f.close();
  return TF("l_crash_saved", {CRASH_FILE, String((unsigned)snapLen)});
}


// Speicher-/Systemzustand fuer das Detail-Log
String memStats() {
  String s = TF("l_mem", {String(ESP.getFreeHeap() / 1024), String(ESP.getMinFreeHeap() / 1024),
                          String(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
                          String(ESP.getFreePsram() / 1024)});
  if (photoTaskHandle)
    s += TF("l_mem_stack", {String(uxTaskGetStackHighWaterMark(photoTaskHandle))});
  if (webLoopTaskHandle)
    s += TF("l_mem_loop", {String(uxTaskGetStackHighWaterMark(webLoopTaskHandle))});
  return s;
}

const char *resetReasonText(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:   return T("l_rr_power");
    case ESP_RST_EXT:       return T("l_rr_ext");
    case ESP_RST_SW:        return T("l_rr_sw");
    case ESP_RST_PANIC:     return T("l_rr_panic");
    case ESP_RST_INT_WDT:   return T("l_rr_intwdt");
    case ESP_RST_TASK_WDT:  return T("l_rr_taskwdt");
    case ESP_RST_WDT:       return T("l_rr_wdt");
    case ESP_RST_DEEPSLEEP: return T("l_rr_sleep");
    case ESP_RST_BROWNOUT:  return T("l_rr_brown");
    case ESP_RST_SDIO:      return T("l_rr_sdio");
    default:                return T("l_unknown");
  }
}

// HTTPClient-Fehlercodes (-1 .. -11) in der eingestellten Sprache
String httpErrText(int code) {
  if (code <= -1 && code >= -11) {
    char key[8];
    snprintf(key, sizeof(key), "l_he%d", -code);
    return T(key);
  }
  return T("l_unknown");
}

const char *pipeErrText(int err) {
  switch (err) {
    case PIPE_ERR_OPEN:    return T("l_pe_open");
    case PIPE_ERR_TOO_BIG: return T("l_pe_big");
    case PIPE_ERR_DECODE:  return T("l_je2");
    case PIPE_ERR_ABORTED: return T("l_pe_abort");
    default:               return T("l_unknown");
  }
}

static bool isCrashReset(esp_reset_reason_t r) {
  return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT ||
         r == ESP_RST_WDT || r == ESP_RST_BROWNOUT;
}

const char *jpegErrText(int e) {
  switch (e) {
    case 1:  return T("l_je1");
    case 2:  return T("l_je2");
    case 3:  return T("l_je3");
    case 4:  return T("l_je4");
    default: return T("l_je_unk");
  }
}

// ============================================================
// 🔧 Hilfsfunktionen
// ============================================================
String htmlEscape(const String &s) {
  String o;
  o.reserve(s.length() + 16);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    switch (c) {
      case '&':  o += "&amp;";  break;
      case '<':  o += "&lt;";   break;
      case '>':  o += "&gt;";   break;
      case '"':  o += "&quot;"; break;
      case '\'': o += "&#39;";  break;
      default:   o += c;
    }
  }
  return o;
}

String jsonEscape(const String &s) {
  String o;
  o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c >= 0x20) o += c;
  }
  return o;
}

// Zeilenumbrueche entfernen (config.txt ist zeilenbasiert)
String cleanLine(String s) {
  s.replace("\r", "");
  s.replace("\n", "");
  s.trim();
  return s;
}

String trimSlashes(String p) {
  p.trim();
  while (p.startsWith("/")) p.remove(0, 1);
  while (p.endsWith("/")) p.remove(p.length() - 1);
  return p;
}

bool staticIpConfigured() {
  return LOCAL_IP.length() > 7 && GATEWAY.length() > 7 && SUBNET.length() > 7;
}

String imageUrl(int num) {
  String url = "http://" + HOST_IP + ":" + String(HOST_PORT) + "/";
  if (HOST_PATH.length() > 0) url += HOST_PATH + "/";
  url += String(num) + ".jpg";
  return url;
}

// Pfad eines Bildes auf der SD – gleiche Struktur wie auf dem Server
String sdImagePath(int num) {
  String p = "/";
  if (HOST_PATH.length() > 0) p += HOST_PATH + "/";
  return p + String(num) + ".jpg";
}

// Aktive Bildquelle: SD nur, wenn gewaehlt UND Karte vorhanden
inline bool useSD() { return sourceSD && sdReady; }

// Pfad aus dem Webinterface bereinigen ("" = ungueltig)
String cleanPath(String p) {
  p.trim();
  p.replace("\\", "/");
  if (!p.startsWith("/")) p = "/" + p;
  while (p.indexOf("//") >= 0) p.replace("//", "/");
  if (p.indexOf("..") >= 0) return "";
  if (p.length() > 1 && p.endsWith("/")) p.remove(p.length() - 1);
  return p;
}

String joinPath(const String &dir, const String &name) {
  return dir == "/" ? "/" + name : dir + "/" + name;
}

static const char *sdTypeName(uint8_t t) {
  switch (t) {
    case CARD_MMC:  return "MMC";
    case CARD_SD:   return "SDSC";
    case CARD_SDHC: return "SDHC/SDXC";
    default:        return T("l_unknown");
  }
}

// Karte mounten (nur unter SD_LOCK aufrufen)
static bool sdMountLocked() {
  if (!SD.begin(SD_CS, sdSPI, SD_FREQ, "/sd", 5, false)) return false;
  if (SD.cardType() == CARD_NONE) { SD.end(); return false; }
  sdTypeText = sdTypeName(SD.cardType());
  return true;
}

String sdSizeText() {
  return sdTypeText + ", " + String((double)SD.cardSize() / 1073741824.0, 1) + " GB";
}

// Steckt eine Karte ohne lesbares Dateisystem (exFAT/NTFS/unformatiert)?
// (nur unter SD_LOCK, wenn die Karte NICHT gemountet ist)
static bool sdProbeRawLocked(uint64_t *bytes, String *type) {
  uint8_t pdrv = sdcard_init(SD_CS, &sdSPI, SD_FREQ);
  if (pdrv == 0xFF) return false;
  bool present = false;
  if (!(disk_initialize(pdrv) & STA_NOINIT)) {
    DWORD cnt = 0;
    if (disk_ioctl(pdrv, GET_SECTOR_COUNT, &cnt) == RES_OK && cnt > 0) {
      present = true;
      *bytes = (uint64_t)cnt * 512ULL;
      *type = sdTypeName((uint8_t)sdcard_type(pdrv));
    }
  }
  sdcard_uninit(pdrv);
  return present;
}

static void sdSetUnformatted(bool unf, uint64_t bytes, const String &type) {
  if (unf == sdUnformatted) return;
  sdUnformatted = unf;
  if (unf) {
    sdRawBytes = bytes;
    sdTypeText = type;
    logln(TF("l_sd_unf", {type, String((double)bytes / 1073741824.0, 1)}));
  }
}

// ============================================================
// 🧹 SD-Karte als FAT32 formatieren (auch 64 GB und groesser)
//    laeuft als eigener Task, damit das Webinterface erreichbar bleibt
// ============================================================
void sdFormatTask(void *param) {
  logln(T("l_sd_fmt"));
  formatMsg = T("fmt_running");
  unsigned long t0 = millis();
  String err;
  bool ok = false;

  SD_LOCK();
  SD.end();                                     // Karte aushaengen (falls gemountet)
  uint8_t pdrv = sdcard_init(SD_CS, &sdSPI, SD_FREQ);
  if (pdrv == 0xFF) {
    err = T("l_fe_drive");
  } else if (disk_initialize(pdrv) & STA_NOINIT) {
    err = T("l_fe_noresp");
  } else {
    DWORD sectors = 0;
    disk_ioctl(pdrv, GET_SECTOR_COUNT, &sectors);
    uint64_t bytes = (uint64_t)sectors * 512ULL;
    char drv[3] = {(char)('0' + pdrv), ':', 0};
    const UINT WORK = 64 * 1024;                // grosser Puffer = schnelleres Formatieren
    uint8_t *work = (uint8_t *)heap_caps_malloc(WORK, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!work) {
      err = T("l_fe_mem");
    } else {
      // FAT32 mit MBR-Partition (PC-kompatibel); ab 32 GB 32-KB-Cluster
      MKFS_PARM opt = {FM_FAT32, 0, 0, 0, bytes >= 32ULL * 1073741824ULL ? 32768UL : 0UL};
      FRESULT r = f_mkfs(drv, &opt, work, WORK);
      if (r != FR_OK) {                         // sehr kleine Karten: FAT16 zulassen
        MKFS_PARM any = {FM_ANY, 0, 0, 0, 0};
        r = f_mkfs(drv, &any, work, WORK);
      }
      free(work);
      if (r != FR_OK) {
        err = TF("l_fe_mkfs", {String((int)r)});
      } else {
        // Datentraegername setzen
        FATFS *fs = (FATFS *)heap_caps_malloc(sizeof(FATFS), MALLOC_CAP_8BIT);
        if (fs && f_mount(fs, drv, 1) == FR_OK) {
          String label = String(drv) + "SLIDESHOW";
          f_setlabel(label.c_str());
          f_mount(NULL, drv, 0);
        }
        if (fs) free(fs);
        ok = true;
      }
    }
    sdcard_uninit(pdrv);
  }

  bool mounted = ok && sdMountLocked();
  if (mounted) {
    sdTotalBytes = SD.totalBytes();
    sdUsedBytes = SD.usedBytes();
    sdStatsDirty = false;
  }
  SD_UNLOCK();

  sdReady = mounted;
  sdUnformatted = !mounted && ok;
  sdChanged = true;
  if (mounted) {
    formatMsg = String(T("fmt_done")) + " (" + String((millis() - t0) / 1000) + " s): " + sdSizeText();
  } else if (ok) {
    formatMsg = T("fmt_mountfail");
  } else {
    formatMsg = String(T("fmt_fail")) + ": " + err;
  }
  logln("[SD] " + formatMsg);
  formatRunning = false;
  vTaskDelete(NULL);
}

bool sdStartFormat(String &why) {
  if (formatRunning) { why = T("e_fmt_run"); return false; }
  if (copyRunning || copyRequest) { why = T("e_wait_copy"); return false; }
  if (!sdReady && !sdUnformatted) { why = T("e_nosd_ins"); return false; }
  formatRunning = true;
  sdReady = false;                              // sofort fuer alle anderen sperren
  sdUnformatted = false;
  sdChanged = true;
  if (xTaskCreatePinnedToCore(sdFormatTask, "sdFormat", 8192, NULL, 1, NULL, 1) != pdPASS) {
    formatRunning = false;
    why = T("e_task");
    return false;
  }
  return true;
}

// Ueberwachung: erkennt Einlegen/Entnehmen, aktualisiert Belegung
void sdMonitorTask(void *param) {
  static uint8_t sector[512];
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(SD_CHECK_MS));
    if (Update.isRunning() || otaActive || formatRunning) continue;

    bool was = sdReady, now;
    bool unf = false;
    uint64_t rawBytes = 0;
    String rawType, info;
    SD_LOCK();
    if (formatRunning) { SD_UNLOCK(); continue; }
    if (was) {
      now = SD.readRAW(sector, 0);               // echter Lesezugriff auf die Karte
      if (!now) SD.end();
    } else {
      now = sdMountLocked();
      if (now) info = sdSizeText();
      else unf = sdProbeRawLocked(&rawBytes, &rawType);
    }
    if (now && sdStatsDirty) {
      sdTotalBytes = SD.totalBytes();
      sdUsedBytes = SD.usedBytes();
      sdStatsDirty = false;
    }
    SD_UNLOCK();

    if (now) sdUnformatted = false;
    else if (!was) sdSetUnformatted(unf, rawBytes, rawType);
    if (now != was) {
      sdReady = now;
      sdChanged = true;
      if (now) { sdStatsDirty = true; logln(TF("l_sd_in", {info})); }
      else     logln(T("l_sd_out"));
    }
  }
}

void sdInit() {
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  SD_LOCK();
  bool ok = sdMountLocked();
  String info = ok ? sdSizeText() : String("");
  bool unf = false;
  uint64_t rawBytes = 0;
  String rawType;
  if (ok) {
    sdTotalBytes = SD.totalBytes();
    sdUsedBytes = SD.usedBytes();
    sdStatsDirty = false;
  } else {
    unf = sdProbeRawLocked(&rawBytes, &rawType);
  }
  SD_UNLOCK();
  sdReady = ok;
  if (ok) logln(TF("l_sd_found", {info}));
  else if (unf) sdSetUnformatted(true, rawBytes, rawType);
  else logln(T("l_sd_none"));
  xTaskCreatePinnedToCore(sdMonitorTask, "sdMonitor", 5120, NULL, 1, NULL, 1);
}

// Neustart nach Verzoegerung (Antwort kann vorher noch gesendet werden)
void scheduleRestart(uint32_t ms) {
  xTaskCreate([](void *p) {
    uint32_t wait = (uint32_t)(uintptr_t)p;
    logln(TF("l_restart_in", {String(wait / 1000)}));
    vTaskDelay(pdMS_TO_TICKS(wait));
    ESP.restart();
  }, "rebootTask", 6144, (void *)(uintptr_t)ms, 5, nullptr);
}

// ============================================================
// 💾 CONFIG SYSTEM (FFat) – Format bleibt kompatibel
// ============================================================
static const char DEFAULT_CONFIG[] = R"cfg(// ####### config start #######
String WIFI_SSID = "";
String WIFI_PASSWORD = "";
String HOST_IP = "192.168.1.100";
int HOST_PORT = 8080;
String HOST_PATH = "";
int MAX_IMAGES = 50;
int SLIDE_INTERVAL = 10;
int ROTATION = 0;
String DEVICE_NAME = "ESP32-Slideshow_1";
String LOCAL_IP = "";
String GATEWAY = "";
String SUBNET = "255.255.255.0";
int DEBUG_LOG = 0;
String IMAGE_SOURCE = "server";
int LCD_BOUNCE = 1;
String LANGUAGE = "";
int FILL_MODE = 2;
int BLUR_LEVEL = 2;
String TV_NAME = "";
String TV_URL = "";
int TV_ACTIVE = 0;
// ####### config end #######
)cfg";

bool writeDefaultConfig() {
  File f = FFat.open("/config.txt", "w");
  if (!f) {
    logln(T("l_cfg_crfail"));
    return false;
  }
  f.print(DEFAULT_CONFIG);
  f.close();
  logln(T("l_cfg_default"));
  return true;
}

static String cfgStr(const String &line) {
  int a = line.indexOf('"');
  int b = line.lastIndexOf('"');
  return (a >= 0 && b > a) ? line.substring(a + 1, b) : String("");
}

static int cfgInt(const String &line) {
  int a = line.indexOf('=');
  int b = line.indexOf(';');
  if (b < 0) b = line.length();
  return line.substring(a + 1, b).toInt();
}

bool loadConfig() {
  if (!FFat.exists("/config.txt")) {
    logln(T("l_cfg_creating"));
    if (!writeDefaultConfig()) return false;
  }

  File f = FFat.open("/config.txt", "r");
  if (!f) { logln(T("l_cfg_openfail")); return false; }

  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (line.isEmpty() || line.startsWith("//")) continue;

    if      (line.startsWith("String WIFI_SSID"))     WIFI_SSID     = cfgStr(line);
    else if (line.startsWith("String WIFI_PASSWORD")) WIFI_PASSWORD = cfgStr(line);
    else if (line.startsWith("String HOST_IP"))       HOST_IP       = cfgStr(line);
    else if (line.startsWith("int HOST_PORT"))        HOST_PORT     = cfgInt(line);
    else if (line.startsWith("String HOST_PATH"))     HOST_PATH     = cfgStr(line);
    else if (line.startsWith("int MAX_IMAGES"))       MAX_IMAGES    = cfgInt(line);
    else if (line.startsWith("String DEVICE_NAME"))   DEVICE_NAME   = cfgStr(line);
    else if (line.startsWith("String LOCAL_IP"))      LOCAL_IP      = cfgStr(line);
    else if (line.startsWith("String GATEWAY"))       GATEWAY       = cfgStr(line);
    else if (line.startsWith("String SUBNET"))        SUBNET        = cfgStr(line);
    else if (line.startsWith("int SLIDE_INTERVAL"))   slideInterval = cfgInt(line);
    else if (line.startsWith("int ROTATION"))         ROTATION      = cfgInt(line);
    else if (line.startsWith("int DEBUG_LOG"))        debugLog      = cfgInt(line) != 0;
    else if (line.startsWith("String IMAGE_SOURCE"))  sourceSD      = cfgStr(line).equalsIgnoreCase("sd");
    else if (line.startsWith("int LCD_BOUNCE"))       lcdBounce     = cfgInt(line) != 0;
    else if (line.startsWith("int FILL_MODE"))        fitMode       = cfgInt(line);
    else if (line.startsWith("int BLUR_LEVEL"))       blurLevel     = cfgInt(line);
    else if (line.startsWith("String TV_NAME"))       TV_NAME       = cfgStr(line);
    else if (line.startsWith("String TV_URL"))        TV_URL        = cfgStr(line);
    else if (line.startsWith("int TV_ACTIVE"))        tvActive      = cfgInt(line) != 0;
    else if (line.startsWith("String LANGUAGE")) {    // leer = noch keine Sprache gewaehlt
      uiLang     = langFromCode(cfgStr(line).c_str());
      langChosen = cfgStr(line).length() > 0;
    }
  }
  f.close();

  // Plausibilitaetspruefung
  HOST_PATH = trimSlashes(HOST_PATH);
  if (slideInterval <= 0) slideInterval = 10;
  if (slideInterval > 3600) slideInterval = 3600;
  if (ROTATION < 0 || ROTATION > 3) ROTATION = 1;
  if (MAX_IMAGES <= 0) MAX_IMAGES = 50;
  if (fitMode < PIPE_FIT_BLACK || fitMode > PIPE_FIT_BLUR) fitMode = PIPE_FIT_BLUR;
  if (blurLevel < 1 || blurLevel > 3) blurLevel = 2;
  if (HOST_PORT <= 0 || HOST_PORT > 65535) HOST_PORT = 8080;
  if (DEVICE_NAME.isEmpty()) DEVICE_NAME = "ESP32-Slideshow_1";

  logln(T("l_cfg_read"));
  logln(TF("l_cfg_sum", {String(slideInterval), String(ROTATION), T(sourceSD ? "d_src_sd" : "d_src_srv"),
                         LANG_NAMES[uiLang]}));
  configLoaded = true;
  return true;
}

// ============================================================
// 💾 CONFIG SPEICHERN
// ============================================================
bool saveConfig() {
  if (factoryResetPending) return true;           // Werksreset laeuft -> Standard-Config behalten
  String c;
  c.reserve(700);

  // Werte unter Mutex einsammeln, Datei danach ohne Mutex schreiben
  if (xSemaphoreTake(dataMutex, portMAX_DELAY) != pdTRUE) return false;
  c += "// ####### config start #######\n";
  c += "String WIFI_SSID = \"" + WIFI_SSID + "\";\n";
  c += "String WIFI_PASSWORD = \"" + WIFI_PASSWORD + "\";\n";
  c += "String HOST_IP = \"" + HOST_IP + "\";\n";
  c += "int HOST_PORT = " + String(HOST_PORT) + ";\n";
  c += "String HOST_PATH = \"" + HOST_PATH + "\";\n";
  c += "int MAX_IMAGES = " + String(MAX_IMAGES) + ";\n";
  c += "int SLIDE_INTERVAL = " + String(slideInterval) + ";\n";
  c += "int ROTATION = " + String(ROTATION) + ";\n";
  c += "String DEVICE_NAME = \"" + DEVICE_NAME + "\";\n";
  c += "String LOCAL_IP = \"" + LOCAL_IP + "\";\n";
  c += "String GATEWAY = \"" + GATEWAY + "\";\n";
  c += "String SUBNET = \"" + SUBNET + "\";\n";
  c += "int DEBUG_LOG = " + String(debugLog ? 1 : 0) + ";\n";
  c += "String IMAGE_SOURCE = \"" + String(sourceSD ? "sd" : "server") + "\";\n";
  c += "int LCD_BOUNCE = " + String(lcdBounce ? 1 : 0) + ";\n";
  c += "String LANGUAGE = \"" + String(langChosen ? LANG_CODES[uiLang] : "") + "\";\n";
  c += "int FILL_MODE = " + String(fitMode) + ";\n";
  c += "int BLUR_LEVEL = " + String(blurLevel) + ";\n";
  c += "String TV_NAME = \"" + TV_NAME + "\";\n";
  c += "String TV_URL = \"" + TV_URL + "\";\n";
  c += "int TV_ACTIVE = " + String(tvActive ? 1 : 0) + ";\n";
  c += "// ####### config end #######\n";
  xSemaphoreGive(dataMutex);

  File f = FFat.open("/config.txt", "w");
  if (!f) {
    logln(T("l_cfg_savefail"));
    return false;
  }
  f.print(c);
  f.close();

  logln(T("l_cfg_saved"));
  return true;
}

// ============================================================
// CountImages – per HEAD-Request (laedt keine Bilder herunter)
// Rueckgabe: hoechste vorhandene Bildnummer (Luecken werden beim
// Abspielen automatisch uebersprungen)
// ============================================================
int countImagesServer() {
  if (WiFi.status() != WL_CONNECTED) {
    logln(T("l_cnt_nowifi"));
    return 0;
  }

  breadcrumb(T("b_count"));
  unsigned long t0 = millis();
  int found = 0, highest = 0;
  String missing;
  HTTPClient http;
  for (int i = 1; i <= MAX_IMAGES; i++) {
    if (otaActive || Update.isRunning()) break;
    String url = imageUrl(i);
    http.setConnectTimeout(2000);
    http.setTimeout(3000);
    http.begin(url);
    int code = http.sendRequest("HEAD");
    http.end();
    if (code == 405 || code == 501) {          // Server kann kein HEAD -> GET
      DBG(TF("l_nohead", {String(code)}));
      http.begin(url);
      code = http.GET();
      http.end();
    }
    if (code == 200) { found++; highest = i; }
    else if (debugLog) missing += " " + String(i) + "(" + String(code) + ")";
  }
  logln(TF("l_cnt_found", {String(found)}) +
        (highest != found ? TF("l_cnt_high", {String(highest)}) : String("")));
  DBG(TF("l_cnt_dur", {String(millis() - t0), missing.length() ? missing : String(T("l_none"))}));
  return highest;
}

// ============================================================
// Bild per HTTP in den RAM-Puffer laden
// ============================================================
// httpCode != nullptr: "stiller" Modus fuer die Kopierfunktion (404 nicht loggen)
bool loadFromServer(int num, int *httpCode = nullptr, bool abortable = false) {
  if (!imgBuffer) {
    logln(T("l_nobuf"));
    return false;
  }

  String url = imageUrl(num);
  logln(TF("l_dl_load", {String(num), url}));
  DBG(TF("l_before", {memStats(), String(WiFi.RSSI())}));

  breadcrumb(T("b_http"), num);
  unsigned long t0 = millis();
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(5000);
  http.begin(url);
  int code = http.GET();
  if (httpCode) *httpCode = code;

  if (code != HTTP_CODE_OK) {
    if (!(httpCode && code == 404))
      logln(TF("l_dl_err", {String(code)}) + (code < 0 ? String(" (") + httpErrText(code) + ")" : String("")));
    http.end();
    return false;
  }

  int len = http.getSize();
  DBG(TF("l_http200", {String(millis() - t0), String(len)}));
  if (len <= 0 || len > MAX_JPEG_SIZE) {
    logln(TF("l_badsize", {String(len)}) + (len > (int)MAX_JPEG_SIZE ? TF("l_max", {String(MAX_JPEG_SIZE)}) : String("")));
    http.end();
    return false;
  }

  breadcrumb(T("b_dl"), num, len);
  WiFiClient *stream = http.getStreamPtr();
  size_t total = 0;
  const size_t want = (size_t)len;
  unsigned long lastData = millis();

  unsigned long lastYield = millis();
  while (total < want) {
    if (abortable && abortPreload) { logln(T("l_pre_abort")); break; }
    size_t avail = stream->available();
    if (avail) {
      size_t remain = want - total;
      if (remain > 16384) remain = 16384;
      size_t n = stream->readBytes(imgBuffer + total, avail < remain ? avail : remain);
      total += n;
      lastData = millis();
      if (millis() - lastYield > 50) { lastYield = millis(); vTaskDelay(1); }   // Watchdog
    } else if (!stream->connected()) {
      break;
    } else if (millis() - lastData > 5000) {
      logln(T("l_timeout"));
      break;
    } else {
      vTaskDelay(1);
    }
  }
  http.end();

  if (total != want) {
    if (!(abortable && abortPreload))
      logln(TF("l_incomplete", {String(total), String(want)}));
    return false;
  }
  imgSize = total;
  if (imgSize < 500) {
    logln(TF("l_small", {String(imgSize)}));
    return false;
  }

  logln(TF("l_loaded", {String(imgSize)}));
  if (debugLog) {
    unsigned long dt = millis() - t0;
    char hdr[40];
    snprintf(hdr, sizeof(hdr), "%02X %02X %02X %02X ... %02X %02X", imgBuffer[0], imgBuffer[1], imgBuffer[2],
             imgBuffer[3], imgBuffer[imgSize - 2], imgBuffer[imgSize - 1]);
    DBG(TF("l_dlstat", {String(dt), String(dt ? (imgSize / dt) : 0), String(hdr),
                        T(imgBuffer[imgSize - 2] == 0xFF && imgBuffer[imgSize - 1] == 0xD9 ? "l_eoi_ok" : "l_eoi_miss")}));
  }
  return true;
}

// ============================================================
// 💾 Bilder von der SD-Karte
// ============================================================
int countImagesSD() {
  breadcrumb(T("b_sdcount"));
  int found = 0, highest = 0;
  String missing;
  SD_LOCK();
  for (int i = 1; i <= MAX_IMAGES; i++) {
    if (SD.exists(sdImagePath(i))) { found++; highest = i; }
    else if (debugLog) missing += " " + String(i);
  }
  SD_UNLOCK();
  logln(TF("l_cnt_sd", {sdImagePath(1).substring(0, sdImagePath(1).lastIndexOf('/') + 1), String(found)}) +
        (highest != found ? TF("l_cnt_high", {String(highest)}) : String("")));
  DBG(TF("l_sd_missing", {missing.length() ? missing : String(T("l_none"))}));
  return highest;
}

bool loadFromSD(int num, bool abortable = false) {
  if (!imgBuffer) {
    logln(T("l_nobuf"));
    return false;
  }
  String path = sdImagePath(num);
  logln(TF("l_sd_load", {String(num), path}));
  breadcrumb(T("b_sdread"), num);
  unsigned long t0 = millis();

  SD_LOCK();
  File f = SD.open(path, FILE_READ);
  if (!f) {
    SD_UNLOCK();
    logln(T("l_sd_nf"));
    return false;
  }
  size_t sz = f.size();
  if (sz < 500 || sz > MAX_JPEG_SIZE) {
    f.close();
    SD_UNLOCK();
    logln(TF("l_badsize", {String((unsigned)sz)}) + (sz > MAX_JPEG_SIZE ? TF("l_max", {String(MAX_JPEG_SIZE)}) : String("")));
    return false;
  }
  size_t got = 0;
  while (got < sz) {
    if (abortable && abortPreload) break;
    size_t want = sz - got;
    if (want > 32768) want = 32768;
    size_t n = f.read(imgBuffer + got, want);
    if (n == 0) break;
    got += n;
    vTaskDelay(1);                                // Watchdog / andere Tasks
  }
  f.close();
  SD_UNLOCK();

  if (got != sz) {
    logln(TF("l_sd_readerr", {String((unsigned)got), String((unsigned)sz)}));
    return false;
  }
  imgSize = got;
  logln(TF("l_loaded", {String((unsigned)imgSize)}));
  DBG(TF("l_sd_readtime", {String(millis() - t0)}));
  return true;
}

// ============================================================
// Quelle waehlen: Zaehlen / Laden + Anzeigen
// ============================================================
int countImages() {
  return useSD() ? countImagesSD() : countImagesServer();
}

// ------------------------------------------------------------
// Naechstes Bild komplett im Hintergrund vorbereiten (unsichtbar):
// laden -> dekodieren -> EXIF-Drehung -> skalieren -> Leinwand
// preload = true: darf durch Weiter/Zurueck abgebrochen werden
// ------------------------------------------------------------
int canvasNum = 0;                              // Bild in canvas (0/-1 = keins / unvollstaendig)

bool prepareFrame(int num, bool preload) {
  if (!imgBuffer || !decodeBuf || !canvas) {
    logln(T("l_bufs_miss"));
    return false;
  }
  if (preload) DBG(TF("l_preload", {String(num)}));
  unsigned long t0 = millis();
  bool ok = useSD() ? loadFromSD(num, preload) : loadFromServer(num, nullptr, preload);
  if (!ok) return false;
  if (preload && abortPreload) return false;

  breadcrumb(T("b_calc"), num, (unsigned)imgSize);
  PipeResult r;
  canvasNum = -1;                               // canvas wird jetzt ueberschrieben
  ok = imgpipe::render(jpeg, imgBuffer, (int)imgSize, decodeBuf, PIPE_MAX_DECODE_PX, canvas,
                    800, 480, display->getRotation(), preload ? &abortPreload : nullptr, r, fitMode, blurLevel);
  breadcrumb(T("b_calcd"), num);
  if (ok) canvasNum = num;
  if (!ok) {
    if (r.err != PIPE_ERR_ABORTED)
      logln(TF("l_img_err", {String(num), pipeErrText(r.err)}) +
            (r.jpegErr ? TF("l_jpeg_err", {String(r.jpegErr), jpegErrText(r.jpegErr)}) : String("")) +
            (r.w ? ", " + String(r.w) + "x" + String(r.h) : String("")));
    else DBG(TF("l_calc_abort", {String(num)}));
    return false;
  }
  logln(TF("l_ready", {String(num),
                       String(r.w) + "x" + String(r.h) + (r.orient != 1 ? TF("l_exif", {String(r.orient)}) : String("")),
                       String(r.tw) + "x" + String(r.th), String(millis() - t0)}));
  DBG(TF("l_jpeginfo", {String(r.scale), String(r.iw) + "x" + String(r.ih), String(r.subsample, HEX),
                        r.progressive ? String(T("l_prog")) : String(""), String(r.msDecode), String(r.msCompose),
                        String(r.ox) + "," + String(r.oy)}));
  return true;
}

// Fertiges Bild in einem Rutsch anzeigen (~15 ms, kein Loeschen, kein Aufbau)
void blitCanvas() {
  uint16_t *fb = display->getFramebuffer();
  unsigned long t0 = micros();
  memcpy(fb, canvas, 800 * 480 * 2);
  display->flush(true);                           // Cache -> Bildspeicher
  DBG(TF("l_switch", {String((micros() - t0) / 1000.0, 1)}));
}

// ============================================================
// 📥 Alle Bilder vom Server auf die SD kopieren (gleiche Struktur)
//    laeuft im Foto-Task, die Slideshow pausiert solange
// ============================================================
// Datei vom Server direkt (stueckweise) auf die SD schreiben – fuer grosse 4K-Bilder
// Rueckgabe: HTTP-Code (200 = kopiert), -2 = Schreibfehler
static int copyUrlToSd(const String &url, const String &path) {
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(8000);
  if (!http.begin(url)) return -1;
  int code = http.GET();
  if (code != HTTP_CODE_OK) { http.end(); return code; }
  const int len = http.getSize();
  WiFiClient *s = http.getStreamPtr();
  static uint8_t buf[4096];
  SD_LOCK();
  File f = SD.open(path, FILE_WRITE, true);         // legt Ordner bei Bedarf an
  SD_UNLOCK();
  if (!f) { http.end(); return -2; }
  int got = 0;
  unsigned long last = millis();
  bool ok = true;
  while ((len < 0 || got < len) && !copyCancel) {
    const size_t a = s->available();
    if (a) {
      const int n = s->readBytes(buf, a < sizeof(buf) ? a : sizeof(buf));
      SD_LOCK();
      ok = f.write(buf, n) == (size_t)n;
      SD_UNLOCK();
      if (!ok) break;
      got += n;
      last = millis();
    } else if (!s->connected()) break;
    else if (millis() - last > 8000) { ok = false; break; }
    else vTaskDelay(1);
  }
  SD_LOCK();
  f.close();
  if (!ok || copyCancel || (len > 0 && got != len)) SD.remove(path);
  SD_UNLOCK();
  http.end();
  if (copyCancel) return -1;
  return ok && (len < 0 || got == len) ? 200 : -2;
}

void runCopyJob() {
  int copyTv = 0;                                 // 4K-Versionen fuer den Fernseher (Ordner tv/)
  copyRunning = true;
  copyCancel = false;
  copyPos = copyOk = copyMissing = copyFail = 0;

  if (WiFi.status() != WL_CONNECTED || HOST_IP.isEmpty()) {
    copyStatus = T("cp_ab_wifi");
  } else if (!sdReady) {
    copyStatus = T("cp_ab_sd");
  } else {
    copyStatus = T("cp_running");
    logln(TF("l_copy_start", {sdImagePath(1).substring(0, sdImagePath(1).lastIndexOf('/') + 1)}));
    for (int i = 1; i <= MAX_IMAGES && !copyCancel && sdReady; i++) {
      copyPos = i;
      breadcrumb(T("b_copy"), i);
      int code = 0;
      if (!loadFromServer(i, &code)) {
        if (code == 404) copyMissing++;
        else copyFail++;
        continue;
      }
      SD_LOCK();
      File f = SD.open(sdImagePath(i), FILE_WRITE, true);   // legt Ordner bei Bedarf an
      bool ok = f && f.write(imgBuffer, imgSize) == imgSize;
      if (f) f.close();
      SD_UNLOCK();
      if (ok) copyOk++;
      else { copyFail++; logln(TF("l_copy_wfail", {sdImagePath(i)})); }
      // dazu die 4K-Version fuer den Fernseher: [Pfad/]tv/N.jpg
      String tvp = "/";
      if (HOST_PATH.length() > 0) tvp += HOST_PATH + "/";
      tvp += "tv/" + String(i) + ".jpg";
      const int tc = copyUrlToSd("http://" + HOST_IP + ":" + String(HOST_PORT) + tvp, tvp);
      if (tc == 200) copyTv++;
      else if (tc != 404) DBG(TF("l_copy_tvfail", {tvp, String(tc)}));
    }
    sdStatsDirty = true;
    copyStatus = String(copyCancel ? T("cp_cancelled") : T("cp_done")) + ": " + String(copyOk) + " " + T("f_copied") +
                 ", " + String(copyMissing) + " " + T("f_not_srv") + ", " + String(copyFail) + " " + T("f_errors") +
                 ", " + TF("cp_tv", {String(copyTv)});
  }
  logln("[COPY] " + copyStatus);
  copyRunning = false;
}

// ============================================================
// Hauptloop auf Core 0 (Bilder zaehlen, laden, anzeigen)
// ============================================================
void mainLoopTask(void *param) {
  logln(TF("l_task_start", {String(xPortGetCoreID())}));

  bool needCount = true, needPreload = false;
  unsigned long countWaitStart = 0, countWait = 0, lastCount = 0, lastStats = 0;
  int lastSrc = -1;                               // 0 = Server, 1 = SD
  int shownNum = 0;                               // aktuell angezeigtes Bild (0 = keins)
  int readyNum = 0;                               // fertig vorbereitet in canvas (0 = keins)

  for (;;) {
    if (debugLog && millis() - lastStats >= DEBUG_STATS_MS) {
      lastStats = millis();
      DBG(TF("l_status", {memStats(), WiFi.status() == WL_CONNECTED ? String(WiFi.RSSI()) + " dBm"
                                                                     : String(T("disconnected"))}));
    }
    breadcrumb(T("b_wait"));

    if (otaActive || Update.isRunning()) {          // Pause waehrend Firmware-Update
      vTaskDelay(pdMS_TO_TICKS(250));
      continue;
    }

    // Auftrag aus dem Datei-Manager: Bilder vom Server auf SD kopieren
    if (copyRequest) {
      copyRequest = false;
      runCopyJob();
      needCount = true;
      countWait = 0;
      continue;
    }

    // 180-Grad-Drehung aus dem Webinterface: neue Lage setzen, aktuelles Bild neu berechnen
    // (nur hier im Foto-Task, damit nie gleichzeitig ins Display geschrieben wird)
    if (flipRequest) {
      flipRequest = false;
      if (slideshowScreenReady) {
        display->setRotation(ROTATION);
        readyNum = 0;                               // vorbereitetes Bild hat noch die alte Lage
        if (shownNum == 0) display->fillScreen(BLACK);
        else if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
          currentImage = shownNum;                  // dasselbe Bild in neuer Lage neu berechnen
          forceImageChange = true;
          xSemaphoreGive(dataMutex);
        }
      }
      logln(TF("l_rot", {String(ROTATION)}));
    }

    // Touch / BOOT-Taste: angehalten (Leiste < | Zoom- | Zoom+ | TV | Weiter) -> kein Bildwechsel
    if (slideTouchPoll(shownNum, readyNum)) {
      vTaskDelay(pdMS_TO_TICKS(20));
      continue;
    }

    // Bildquelle bestimmen; Wechsel (oder SD rein/raus) -> neu zaehlen
    const bool srcSD = useSD();
    if ((int)srcSD != lastSrc || sdChanged) {
      if ((int)srcSD != lastSrc) {
        if (srcSD) logln(T("l_src_sd"));
        else if (sourceSD) logln(T("l_src_sdmiss"));
        else logln(T("l_src_srv"));
      }
      lastSrc = srcSD;
      sdChanged = false;
      needCount = true;
      countWait = 0;
      readyNum = 0;
    }

    // Quelle erreichbar? (Server braucht WLAN, SD nicht)
    if (!srcSD && WiFi.status() != WL_CONNECTED) {
      vTaskDelay(pdMS_TO_TICKS(250));
      continue;
    }

    // SD-Slideshow ohne WLAN: erst nach der AP-Infoseite starten, dann Rotation setzen
    if (!slideshowScreenReady) {
      if (!srcSD || millis() < offlineSdStartAt) {
        vTaskDelay(pdMS_TO_TICKS(250));
        continue;
      }
      display->setRotation(ROTATION);
      display->fillScreen(BLACK);
      slideshowScreenReady = true;
      logln(T("l_sd_offline"));
    }

    // Bilder (neu) zaehlen – das angezeigte Bild bleibt dabei stehen
    if (needCount) {
      if (millis() - countWaitStart < countWait) {
        vTaskDelay(pdMS_TO_TICKS(250));
        continue;
      }
      int n = countImages();
      lastCount = millis();
      readyNum = 0;
      if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
        totalImages = n;
        if (currentImage < 1 || currentImage > n) currentImage = 1;
        // nur neu anzeigen, wenn noch nichts (Gueltiges) zu sehen ist
        if (n > 0 && (shownNum == 0 || shownNum > n)) forceImageChange = true;
        xSemaphoreGive(dataMutex);
      }
      needPreload = n > 1 && shownNum > 0 && shownNum <= n;
      needCount = (n == 0);
      if (needCount) {
        logln(T("l_noimg_retry"));
        countWaitStart = millis();
        countWait = RETRY_COUNT_MS;
      }
      continue;
    }

    // ---------- Was ist zu tun? ----------
    bool doSwitch = false, forced = false;
    int target = 0, total = 0;
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
      total = totalImages;
      const unsigned long interval = (unsigned long)slideInterval * 1000UL;
      if (total > 0) {
        if (forceImageChange) {                      // Weiter/Zurueck oder erstes Bild
          forceImageChange = false;
          abortPreload = false;
          target = currentImage;
          doSwitch = forced = true;
        } else if (slideshowActive && millis() - lastSlide >= interval) {
          target = readyNum ? readyNum : (shownNum % total) + 1;
          doSwitch = true;
        }
      }
      xSemaphoreGive(dataMutex);
    }

    // ---------- Bildwechsel: fertiges Bild in einem Rutsch anzeigen ----------
    if (doSwitch) {
      int t = target;
      bool ok = false;
      for (int tries = 0; tries < total; tries++) {
        if (readyNum == t) { ok = true; break; }    // schon vorbereitet -> sofort
        readyNum = 0;
        if (prepareFrame(t, false)) { readyNum = t; ok = true; break; }
        logln(TF("l_img_skip", {String(t)}));
        if (forceImageChange) break;                 // neuer Tastendruck hat Vorrang
        t = t % total + 1;
      }
      if (ok) {
        const bool wrapped = !forced && shownNum > 0 && t <= shownNum;
        breadcrumb(T("b_switch"), t);
        blitCanvas();                                // altes Bild -> neues Bild, ohne Zwischenschritt
        readyNum = 0;
        shownNum = t;
        dlnaWant = t;                                // Fernseher (DLNA) zeigt dasselbe Bild
        if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
          currentImage = t;
          lastSlide = millis();
          xSemaphoreGive(dataMutex);
        }
        logln(TF("l_shown", {String(t)}));
        if (wrapped && millis() - lastCount >= RECOUNT_MS) {   // gelegentlich neue Bilder suchen
          needCount = true;
          countWait = 0;
          continue;
        }
        needPreload = total > 1;
      } else if (!forceImageChange) {
        logln(T("l_none_load"));
        needCount = true;
        countWaitStart = millis();
        countWait = RETRY_COUNT_MS;
      }
      continue;
    }

    // ---------- Naechstes Bild im Hintergrund vorbereiten ----------
    if (needPreload && shownNum > 0 && total > 1) {
      needPreload = false;
      bool start = false;
      if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
        if (!forceImageChange) { abortPreload = false; start = true; }
        xSemaphoreGive(dataMutex);
      }
      if (start) {
        int n = shownNum % total + 1;
        for (int tries = 0; tries < total - 1 && n != shownNum; tries++) {
          if (prepareFrame(n, true)) { readyNum = n; break; }
          if (abortPreload || forceImageChange) break;
          logln(TF("l_skipped", {String(n)}));
          n = n % total + 1;
        }
      }
      continue;
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// ============================================================
// 📶 WLAN-Suche fuer die Setup-Seite
// ============================================================
void scanWifi() {
  logln(T("l_scan"));
  int n = WiFi.scanNetworks();
  String html;

  if (n <= 0) {
    html = "";                                    // Text "keine Netzwerke" kommt sprachabhaengig von der Seite
  } else {
    const int MAXN = 40;
    int cnt = n < MAXN ? n : MAXN;
    int idx[MAXN];
    for (int i = 0; i < cnt; i++) idx[i] = i;
    // nach Signalstaerke sortieren
    for (int i = 1; i < cnt; i++) {
      int k = idx[i], j = i - 1;
      while (j >= 0 && WiFi.RSSI(idx[j]) < WiFi.RSSI(k)) { idx[j + 1] = idx[j]; j--; }
      idx[j + 1] = k;
    }
    for (int a = 0; a < cnt; a++) {
      String s = WiFi.SSID(idx[a]);
      if (s.isEmpty()) continue;
      bool dup = false;
      for (int b = 0; b < a && !dup; b++) dup = (WiFi.SSID(idx[b]) == s);
      if (dup) continue;
      String e = htmlEscape(s);
      html += "<div class='net' data-s='" + e + "'><span>" +
              (WiFi.encryptionType(idx[a]) == WIFI_AUTH_OPEN ? String("") : String("🔒 ")) +
              e + "</span><span>" + String(WiFi.RSSI(idx[a])) + " dBm</span></div>";
    }
  }
  WiFi.scanDelete();
  scanListHtml = html;
  scanDone = true;
  logln(TF("l_scan_n", {String(n < 0 ? 0 : n)}));
}

// ============================================================
// 📡 Setup-Access-Point + Captive Portal starten
// ============================================================
void startConfigAP() {
  WiFi.disconnect(true);
  delay(100);
  WiFi.mode(WIFI_AP_STA);                 // STA-Teil wird fuer die WLAN-Suche gebraucht
  WiFi.setAutoReconnect(false);
  WiFi.softAP(AP_SSID, AP_PASS);
  delay(200);

  IPAddress apIP = WiFi.softAPIP();
  dnsServer.start(53, "*", apIP);         // alle DNS-Anfragen -> Setup-Seite
  apMode = true;
  lastApClient = millis();
  logln(TF("l_ap_start", {AP_SSID, apIP.toString()}));

  scanWifi();
}

// ============================================================
// 🧭 Boot-Diagnoseanzeige auf Display – mit Titelschutz
// ============================================================
void showBootStatus(const String &msg, bool error = false) {
  static int line = 0;
  const int titleAreaHeight = 40;
  const int lineHeight = 20;

  if (!display) return;

  display->setTextColor(error ? RED : GREEN);
  display->setTextSize(2);

  int y = titleAreaHeight + (line * lineHeight);
  if (y >= display->height() - lineHeight) {
    display->fillRect(0, titleAreaHeight, display->width(), display->height() - titleAreaHeight, BLACK);
    line = 0;
    y = titleAreaHeight;
  }

  display->setCursor(10, y);
  display->println(msg);
  line++;
}

// ============================================================
// 📺 Infobildschirm im AP-Modus (Ersteinrichtung / kein WLAN)
// ============================================================
// ============================================================
// 🌐 SPRACHAUSWAHL AM DISPLAY (Ersteinrichtung / nach "Alles loeschen")
//    Erscheint VOR allem anderen. Auswahl per Touch (GT911), per BOOT-Taste
//    (kurz = naechste Sprache, 1 s halten = OK) oder auf der Setup-Seite.
//    Nur ASCII-Text (Display-Schrift ohne Umlaute).
// ============================================================
static uint8_t gtAddr = 0;                        // 0 = kein Touch-Controller gefunden
static int gtMaxX = 800, gtMaxY = 480;
static int langSel = 0;                           // markierte Sprache (BOOT-Taste)
static const int LANG_BOX_Y[LANG_COUNT] = {120, 225, 330};
static const int LANG_BOX_H = 90;
static const char *const LANG_BOX_TXT[LANG_COUNT] = {"Deutsch", "English", "Francais"};

static bool gtRead(uint16_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(gtAddr);
  Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)(reg & 0xFF));
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)gtAddr, (int)n) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

static void gtWrite(uint16_t reg, uint8_t v) {
  Wire.beginTransmission(gtAddr);
  Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)(reg & 0xFF));
  Wire.write(v);
  Wire.endTransmission();
}

void touchInit() {
  pinMode(BOOT_BTN, INPUT_PULLUP);
  pinMode(TOUCH_RST, OUTPUT);                     // GT911 zuruecksetzen
  digitalWrite(TOUCH_RST, LOW);
  delay(10);
  digitalWrite(TOUCH_RST, HIGH);
  delay(80);
  Wire.begin(TOUCH_SDA, TOUCH_SCL, 400000);
  const uint8_t addrs[] = {0x5D, 0x14};
  for (uint8_t a : addrs) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { gtAddr = a; break; }
  }
  if (gtAddr) {
    uint8_t r[4];
    if (gtRead(0x8048, r, 4)) {                   // eingestellte Aufloesung des Touch-Panels
      int mx = r[0] | (r[1] << 8), my = r[2] | (r[3] << 8);
      if (mx > 0 && my > 0) { gtMaxX = mx; gtMaxY = my; }
    }
    logln(TF("l_touch_ok", {String(gtAddr, HEX), String(gtMaxX) + "x" + String(gtMaxY)}));
  } else {
    logln(T("l_touch_none"));
  }
}

// Finger auf dem Display? -> Position in Displaykoordinaten (Rotation 0)
static bool touchRead(int &x, int &y) {
  if (!gtAddr) return false;
  uint8_t st;
  if (!gtRead(0x814E, &st, 1) || !(st & 0x80)) return false;
  bool ok = false;
  if ((st & 0x0F) > 0) {
    uint8_t p[4];
    if (gtRead(0x8150, p, 4)) {
      x = (int)(p[0] | (p[1] << 8)) * 800 / gtMaxX;
      y = (int)(p[2] | (p[3] << 8)) * 480 / gtMaxY;
      ok = true;
    }
  }
  gtWrite(0x814E, 0);                             // Puffer freigeben
  return ok;
}

static void drawLangBoxes() {
  for (int i = 0; i < LANG_COUNT; i++) {
    const bool on = i == langSel;
    display->fillRoundRect(60, LANG_BOX_Y[i], 680, LANG_BOX_H, 16, on ? 0x0320 : 0x2104);
    display->drawRoundRect(60, LANG_BOX_Y[i], 680, LANG_BOX_H, 16, on ? YELLOW : 0x7BEF);
    if (on) display->drawRoundRect(62, LANG_BOX_Y[i] + 2, 676, LANG_BOX_H - 4, 14, YELLOW);
    display->setTextSize(5);
    display->setTextColor(WHITE);
    const int w = strlen(LANG_BOX_TXT[i]) * 30;
    display->setCursor(400 - w / 2, LANG_BOX_Y[i] + 27);
    display->print(LANG_BOX_TXT[i]);
  }
  display->flush();
}

static void showLangScreen() {
  langScreenActive = true;
  display->fillScreen(BLACK);
  display->setTextSize(3);
  display->setTextColor(CYAN);
  const char *h = "SPRACHE / LANGUAGE / LANGUE";
  display->setCursor(400 - (int)strlen(h) * 9, 30);
  display->println(h);
  display->setTextSize(2);
  display->setTextColor(GREEN);
  const char *s = gtAddr ? "Bitte antippen / Please tap / Touchez" : "BOOT: kurz = weiter, 1 s halten = OK";
  display->setCursor(400 - (int)strlen(s) * 6, 75);
  display->println(s);
  drawLangBoxes();
  display->setTextSize(2);
  display->setTextColor(0x7BEF);
  display->setCursor(20, 438);
  display->print(String("oder / or / ou:  WLAN ") + AP_SSID + "  (" + AP_PASS + ")");
  display->flush();
}

void showApScreen();

// Sprache festlegen -> speichern -> Anleitung in dieser Sprache anzeigen
void chooseLanguage(int l) {
  if (l < 0 || l >= LANG_COUNT) return;
  uiLang = l;
  langChosen = true;
  langScreenActive = false;
  logln(TF("l_lang", {LANG_NAMES[uiLang]}));
  if (configLoaded) saveConfig();
  showApScreen();
}

// Laeuft in loop(): Touch + BOOT-Taste auswerten, solange die Auswahl sichtbar ist
void langSelectPoll() {
  if (!langScreenActive) return;
  static unsigned long lastPoll = 0, btnAt = 0;
  static bool btnDown = false, longDone = false;
  if (millis() - lastPoll < 25) return;
  lastPoll = millis();

  int x, y;
  if (touchRead(x, y)) {
    for (int i = 0; i < LANG_COUNT; i++) {
      if (y >= LANG_BOX_Y[i] - 8 && y < LANG_BOX_Y[i] + LANG_BOX_H + 8) {
        langSel = i;
        drawLangBoxes();                          // kurz sichtbar machen, was gewaehlt wurde
        delay(250);
        chooseLanguage(i);
        return;
      }
    }
  }

  const bool down = digitalRead(BOOT_BTN) == LOW;
  if (down && !btnDown) { btnDown = true; longDone = false; btnAt = millis(); }
  else if (down && btnDown && !longDone && millis() - btnAt > 1000) { longDone = true; chooseLanguage(langSel); }
  else if (!down && btnDown) {
    btnDown = false;
    if (!longDone && millis() - btnAt > 40) { langSel = (langSel + 1) % LANG_COUNT; drawLangBoxes(); }
  }
}

static void tmStep(int dir) {
  if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
    if (totalImages > 0) {
      currentImage += dir;
      if (currentImage > totalImages) currentImage = 1;
      if (currentImage < 1) currentImage = totalImages;
      forceImageChange = true;
      abortPreload = true;
    }
    xSemaphoreGive(dataMutex);
  }
}

// ============================================================
// 👆 TOUCH IN DER SLIDESHOW
//   Antippen  -> Slideshow haelt an, unten erscheint die Leiste (halbtransparent):
//                <  |  Lupe-  |  Lupe+  |  TV AN/AUS  |  > WEITER
//   Zoom 1x / 1.5x / 2x / 3x aus dem angezeigten Bild, Ausschnitt mit dem Finger verschieben
//   Antippen ins Bild -> Leiste aus/ein (angehalten bleibt es bis WEITER)
//   <        -> vorheriges Bild, bleibt angehalten
//   > WEITER -> naechstes Bild, Slideshow laeuft weiter
//   5 Min. ohne Beruehrung -> Slideshow laeuft von selbst weiter
//   BOOT-Taste 1 s halten -> TV an/aus (fuer Displays ohne Touch)
//   Laeuft im Foto-Task, damit nie gleichzeitig ins Display geschrieben wird.
//   Alles wird unsichtbar vorgezeichnet und in einem Schritt in den Bildspeicher
//   kopiert (direktes Zeichnen mit auto_flush laesst das RGB-Display flackern).
// ============================================================
#define TM_BAND_H       65                      // Hoehe der Leiste (logische Pixel)
#define TM_BAR_HIDE     8000UL                  // Leiste blendet sich aus (bleibt angehalten)
#define TM_IDLE_RESUME  (5UL * 60UL * 1000UL)   // so lange ohne Beruehrung -> weiter
#define TM_KEY          0x0020                  // "durchsichtig" in der Leinwand
#define TM_PILL_W       112
#define TM_PILL_H       34
static Arduino_Canvas *tmCanvas = nullptr, *tmPill = nullptr;
static int tmCanW = 0;
static uint16_t *tmUnder = nullptr;             // Bild unter der Leiste (logisch dw x TM_BAND_H)
static uint16_t tmPillUnder[TM_PILL_W * TM_PILL_H];
static bool tmPaused = false, tmBarOn = false, tmPillOn = false, tmPendingPause = false;
static int tmPendTarget = 0;                    // nach "<": bei diesem Bild wieder anhalten
static unsigned long tmPendAt = 0;
static unsigned long tmLastTouch = 0, tmBarAt = 0;
static const float TM_ZOOMS[] = {1.0f, 1.5f, 2.0f, 3.0f};
static const char *const TM_ZOOM_TXT[] = {"1x", "1.5x", "2x", "3x"};
static int tmZoomIdx = 0;
static float tmCx = 0, tmCy = 0;                // Mitte des Ausschnitts (logische Bildkoordinaten)
static int tmBtnX[6];                           // Grenzen der 5 Knoepfe (logisch x)

// logische Koordinate -> Index im nativen Bildspeicher (800x480, wie Arduino_GFX-Rotation)
static inline size_t tmNat(int lx, int ly, int rot) {
  switch (rot) {
    case 1:  return (size_t)lx * 800 + (799 - ly);
    case 2:  return (size_t)(479 - ly) * 800 + (799 - lx);
    case 3:  return (size_t)(479 - lx) * 800 + ly;
    default: return (size_t)ly * 800 + lx;
  }
}

// Touch-Position (Panel, Rotation 0) -> logische Displaykoordinate
static void tmToLogical(int px, int py, int &lx, int &ly) {
  const int W = 800, H = 480;
  switch (display->getRotation() & 3) {
    case 1:  lx = py;         ly = W - 1 - px; break;
    case 2:  lx = W - 1 - px; ly = H - 1 - py; break;
    case 3:  lx = H - 1 - py; ly = px;         break;
    default: lx = px;         ly = py;         break;
  }
}

static bool tmAlloc() {
  const int dw = display->width();
  if (!tmCanvas || tmCanW != dw) {
    if (tmCanvas) { delete tmCanvas; tmCanvas = nullptr; }
    if (tmUnder) { free(tmUnder); tmUnder = nullptr; }
    tmCanvas = new Arduino_Canvas(dw, TM_BAND_H, nullptr);
    if (!tmCanvas || !tmCanvas->begin(GFX_SKIP_OUTPUT_BEGIN)) { delete tmCanvas; tmCanvas = nullptr; }
    tmUnder = (uint16_t *)heap_caps_malloc((size_t)dw * TM_BAND_H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    tmCanW = dw;
  }
  if (!tmPill) {
    tmPill = new Arduino_Canvas(TM_PILL_W, TM_PILL_H, nullptr);
    if (!tmPill || !tmPill->begin(GFX_SKIP_OUTPUT_BEGIN)) { delete tmPill; tmPill = nullptr; }
  }
  if (!tmCanvas || !tmUnder || !tmPill) { logln(T("l_tm_nomem")); return false; }
  return true;
}

// ---------- Zeichenhilfen ----------
static void tmText(Arduino_GFX *g, const String &t, int cx, int cy, int size, uint16_t col) {
  g->setTextSize(size);
  g->setTextColor(col);
  g->setCursor(cx - (int)t.length() * 3 * size + size / 2, cy - 4 * size + 1);
  g->print(t);
}

// "Glas"-Knopf: Pille mit hellerem oberen Drittel und feinem Rand
static void tmPillBtn(Arduino_GFX *g, int x, int y, int w, int h, uint16_t base, uint16_t gloss, uint16_t edge) {
  const int r = h / 2;
  g->fillRoundRect(x, y, w, h, r, base);
  g->fillRoundRect(x + 3, y + 2, w - 6, h / 2 - 2, (h / 2 - 2) / 2, gloss);
  g->drawRoundRect(x, y, w, h, r, edge);
}

static void tmMagnifier(Arduino_GFX *g, int cx, int cy, int r, bool plus, uint16_t fg, uint16_t bg) {
  const int ox = cx - 3, oy = cy - 3;
  g->fillCircle(ox, oy, r, fg);
  g->fillCircle(ox, oy, r - 3, bg);
  for (int d = -1; d <= 1; d++)                  // Griff, 3 px dick
    g->drawLine(ox + r * 7 / 10 + d, oy + r * 7 / 10, ox + r * 7 / 10 + r * 7 / 10 + d, oy + r * 7 / 10 + r * 7 / 10, fg);
  for (int d = -1; d <= 1; d++)
    g->drawLine(ox + r * 7 / 10, oy + r * 7 / 10 + d, ox + r * 7 / 10 + r * 7 / 10, oy + r * 7 / 10 + r * 7 / 10 + d, fg);
  g->fillRect(ox - r / 2, oy - 1, r, 3, fg);     // minus
  if (plus) g->fillRect(ox - 1, oy - r / 2, 3, r, fg);
}

static void tmTvIcon(Arduino_GFX *g, int x, int y, uint16_t col) {
  g->drawRoundRect(x, y, 26, 18, 3, col);
  g->drawRoundRect(x + 1, y + 1, 24, 16, 3, col);
  g->drawLine(x + 9, y + 21, x + 17, y + 21, col);
  g->drawLine(x + 13, y + 18, x + 13, y + 21, col);
}

// Leiste in die Leinwand zeichnen (pressed = gedrueckter Knopf fuer kurze Rueckmeldung)
static void tmDrawBar(int pressed) {
  Arduino_GFX *g = tmCanvas;
  const int dw = display->width(), H = TM_BAND_H, m = 8, gap = dw > 600 ? 10 : 6;
  g->fillScreen(TM_KEY);
  g->drawFastHLine(0, 0, dw, 0x2DF6);           // feine Akzentlinie oben
  // Breiten: 3 kleine (zurueck, zoom-, zoom+), 2 grosse (TV, weiter)
  const float wsum = 1 + 1 + 1 + 2.2f + 2.2f;
  const float unit = (dw - 2 * m - 4 * gap) / wsum;
  const float wts[5] = {1, 1, 1, 2.2f, 2.2f};
  float x = m;
  for (int i = 0; i < 5; i++) { tmBtnX[i] = (int)x; x += wts[i] * unit + gap; }
  tmBtnX[5] = dw - m + gap;
  const int by = 8, bh = H - 14;
  const bool hasTv = TV_URL.length() > 0;
  for (int i = 0; i < 5; i++) {
    const int bx = tmBtnX[i], bw = tmBtnX[i + 1] - gap - bx, cx = bx + bw / 2, cy = by + bh / 2;
    uint16_t base = 0x18E3, gloss = 0x2945, edge = 0x4A69;
    if (i == 3) {                                // TV an/aus
      if (!hasTv)          { base = 0x18C3; gloss = 0x2104; edge = 0x31A6; }
      else if (tvActive)   { base = 0x03A0; gloss = 0x04E0; edge = 0x07E0; }
      else                 { base = 0x5000; gloss = 0x6800; edge = 0xA000; }
    } else if (i == 4)     { base = 0x0451; gloss = 0x0596; edge = 0x2DF6; }   // weiter (Akzent)
    const bool dis = (i == 1 && tmZoomIdx == 0) || (i == 2 && tmZoomIdx == 3);
    if (dis) { gloss = base; edge = 0x31A6; }
    if (i == pressed) { base = 0x7BEF; gloss = 0xAD75; edge = WHITE; }
    tmPillBtn(g, bx, by, bw, bh, base, gloss, edge);
    const uint16_t fg = dis ? 0x630C : WHITE;
    const int s = bh * 2 / 9;                     // Symbolgroesse
    if (i == 0) g->fillTriangle(cx + s, cy - s - 2, cx + s, cy + s + 2, cx - s - 2, cy, fg);
    else if (i == 1 || i == 2) tmMagnifier(g, cx, cy, s + 4, i == 2, fg, base);
    else if (i == 3) {
      String t = hasTv ? String(T(tvActive ? "d_tv_on" : "d_tv_off")) : String("TV");
      int ts = 3;
      if ((int)t.length() * 18 + 34 > bw - 16) ts = 2;
      if ((int)t.length() * 12 > bw - 16) t = "TV";   // Hochformat: Zustand zeigt die Farbe
      const int tw = (int)t.length() * 6 * ts;
      const bool icon = tw + 34 <= bw - 12;
      const int x0 = cx - (tw + (icon ? 34 : 0)) / 2;
      if (icon) tmTvIcon(g, x0, cy - 11, hasTv ? WHITE : 0x7BEF);
      tmText(g, t, x0 + (icon ? 34 : 0) + tw / 2, cy, ts, hasTv ? WHITE : 0x7BEF);
    } else {
      const String t = T("d_next");
      int ts = ((int)t.length() * 18 + 30 <= bw - 16) ? 3 : 2;
      const int tw = (int)t.length() * 6 * ts, x0 = cx - (tw + 24) / 2;
      g->fillTriangle(x0, cy - 10, x0, cy + 10, x0 + 16, cy, WHITE);
      tmText(g, t, x0 + 24 + tw / 2, cy, ts, WHITE);
    }
  }
}

// ---------- Ueberlagerungen setzen / entfernen ----------
static void tmSaveBand() {
  uint16_t *fb = display->getFramebuffer();
  const int dw = display->width(), y0 = display->height() - TM_BAND_H, rot = display->getRotation() & 3;
  for (int r = 0; r < TM_BAND_H; r++)
    for (int x = 0; x < dw; x++) tmUnder[(size_t)r * dw + x] = fb[tmNat(x, y0 + r, rot)];
}

// Leiste ueber das Bild legen: Hintergrund abgedunkelt durchscheinend, Knoepfe deckend
static void tmShowBar(int pressed = -1) {
  if (!tmAlloc()) return;
  if (!tmBarOn) tmSaveBand();
  tmDrawBar(pressed);
  uint16_t *fb = display->getFramebuffer();
  const uint16_t *cv = tmCanvas->getFramebuffer();
  const int dw = display->width(), y0 = display->height() - TM_BAND_H, rot = display->getRotation() & 3;
  for (int r = 0; r < TM_BAND_H; r++) {
    const int k = 70 + r;                         // nach unten etwas dunkler (Verlauf)
    for (int x = 0; x < dw; x++) {
      uint16_t c = cv[(size_t)r * dw + x];
      if (c == TM_KEY) {
        const uint16_t u = tmUnder[(size_t)r * dw + x];
        const int rr = ((u >> 11) * (256 - k - 60)) >> 8, gg = (((u >> 5) & 63) * (256 - k - 60)) >> 8, bb = ((u & 31) * (256 - k - 50)) >> 8;
        c = (uint16_t)((rr << 11) | (gg << 5) | (bb + 1 > 31 ? 31 : bb + 1));
      }
      fb[tmNat(x, y0 + r, rot)] = c;
    }
  }
  display->flush(true);
  tmBarOn = true;
  tmBarAt = millis();
}

static void tmHideBar() {
  if (!tmBarOn) return;
  uint16_t *fb = display->getFramebuffer();
  const int dw = display->width(), y0 = display->height() - TM_BAND_H, rot = display->getRotation() & 3;
  for (int r = 0; r < TM_BAND_H; r++)
    for (int x = 0; x < dw; x++) fb[tmNat(x, y0 + r, rot)] = tmUnder[(size_t)r * dw + x];
  display->flush(true);
  tmBarOn = false;
}

// Schild oben rechts: "II 2x" = angehalten + Zoomstufe
static void tmShowPill() {
  if (!tmAlloc()) return;
  uint16_t *fb = display->getFramebuffer();
  const int dw = display->width(), x0 = dw - TM_PILL_W - 10, y0 = 10, rot = display->getRotation() & 3;
  if (!tmPillOn)
    for (int r = 0; r < TM_PILL_H; r++)
      for (int x = 0; x < TM_PILL_W; x++) tmPillUnder[r * TM_PILL_W + x] = fb[tmNat(x0 + x, y0 + r, rot)];
  Arduino_GFX *g = tmPill;
  g->fillScreen(TM_KEY);
  tmPillBtn(g, 0, 0, TM_PILL_W, TM_PILL_H, 0x10A2, 0x2104, 0x2DF6);
  g->fillRect(16, 9, 5, 16, WHITE);
  g->fillRect(25, 9, 5, 16, WHITE);
  tmText(g, TM_ZOOM_TXT[tmZoomIdx], 72, TM_PILL_H / 2, 2, tmZoomIdx ? 0x2DF6 : WHITE);
  const uint16_t *cv = tmPill->getFramebuffer();
  for (int r = 0; r < TM_PILL_H; r++)
    for (int x = 0; x < TM_PILL_W; x++) {
      const uint16_t c = cv[r * TM_PILL_W + x];
      fb[tmNat(x0 + x, y0 + r, rot)] = c == TM_KEY ? tmPillUnder[r * TM_PILL_W + x] : c;
    }
  display->flush(true);
  tmPillOn = true;
}

// ---------- Zoom: Ausschnitt aus dem fertigen Displaybild (canvas) ----------
static void tmClampCenter() {
  const int dw = display->width(), dh = display->height();
  const float z = TM_ZOOMS[tmZoomIdx], hw = dw / z / 2, hh = dh / z / 2;
  if (tmCx < hw) tmCx = hw;
  if (tmCx > dw - hw) tmCx = dw - hw;
  if (tmCy < hh) tmCy = hh;
  if (tmCy > dh - hh) tmCy = dh - hh;
}

// fine = true: bilinear (weich), false: schnell (beim Verschieben)
static void tmRenderZoom(bool fine) {
  uint16_t *fb = display->getFramebuffer();
  if (!fb || !canvas) return;
  const bool bar = tmBarOn, pill = tmPillOn;
  tmBarOn = tmPillOn = false;                    // werden nach dem Neuzeichnen neu gesetzt
  if (tmZoomIdx == 0) {
    memcpy(fb, canvas, 800 * 480 * 2);           // 1x: Originalbild
  } else {
    const int dw = display->width(), dh = display->height(), rot = display->getRotation() & 3;
    tmClampCenter();
    const float z = TM_ZOOMS[tmZoomIdx];
    const float ox = tmCx - dw / z / 2, oy = tmCy - dh / z / 2;
    static int32_t col[800];
    for (int lx = 0; lx < dw; lx++) col[lx] = (int32_t)((ox + (lx + 0.5f) / z - 0.5f) * 65536.0f);
    for (int ly = 0; ly < dh; ly++) {
      const int32_t sy = (int32_t)((oy + (ly + 0.5f) / z - 0.5f) * 65536.0f);
      int y0 = sy >> 16, fy = (sy >> 8) & 0xFF;
      if (y0 < 0) { y0 = 0; fy = 0; }
      if (y0 >= dh - 1) { y0 = dh - 1; fy = 0; }
      const int y1 = y0 < dh - 1 ? y0 + 1 : y0;
      for (int lx = 0; lx < dw; lx++) {
        int x0 = col[lx] >> 16, fx = (col[lx] >> 8) & 0xFF;
        if (x0 < 0) { x0 = 0; fx = 0; }
        if (x0 >= dw - 1) { x0 = dw - 1; fx = 0; }
        uint16_t c;
        if (!fine) c = canvas[tmNat(fx > 127 && x0 < dw - 1 ? x0 + 1 : x0, fy > 127 ? y1 : y0, rot)];
        else {
          const int x1 = x0 < dw - 1 ? x0 + 1 : x0;
          const uint16_t p00 = canvas[tmNat(x0, y0, rot)], p01 = canvas[tmNat(x1, y0, rot)];
          const uint16_t p10 = canvas[tmNat(x0, y1, rot)], p11 = canvas[tmNat(x1, y1, rot)];
          const int w00 = (256 - fx) * (256 - fy), w01 = fx * (256 - fy), w10 = (256 - fx) * fy, w11 = fx * fy;
          const int r = ((p00 >> 11) * w00 + (p01 >> 11) * w01 + (p10 >> 11) * w10 + (p11 >> 11) * w11 + 32768) >> 16;
          const int g = (((p00 >> 5) & 63) * w00 + ((p01 >> 5) & 63) * w01 + ((p10 >> 5) & 63) * w10 + ((p11 >> 5) & 63) * w11 + 32768) >> 16;
          const int b = ((p00 & 31) * w00 + (p01 & 31) * w01 + (p10 & 31) * w10 + (p11 & 31) * w11 + 32768) >> 16;
          c = (uint16_t)((r << 11) | (g << 5) | b);
        }
        fb[tmNat(lx, ly, rot)] = c;
      }
      if ((ly & 63) == 63) vTaskDelay(1);        // Watchdog
    }
  }
  display->flush(true);
  if (pill) tmShowPill();
  if (bar) tmShowBar();
}

// ---------- Anhalten / Weiter ----------
static void tmPause(int shownNum, int &readyNum) {
  if (!tmAlloc()) return;
  // Leinwand muss das angezeigte Bild enthalten (Vorladen kann schon das naechste hineingeschrieben haben)
  if (canvasNum != shownNum && shownNum > 0) {
    abortPreload = false;
    prepareFrame(shownNum, false);
    readyNum = 0;
  }
  tmPaused = true;
  tmZoomIdx = 0;
  tmCx = display->width() / 2.0f;
  tmCy = display->height() / 2.0f;
  tmLastTouch = millis();
  tmShowPill();
  tmShowBar();
  logln(TF("l_tm_pause", {String(shownNum)}));
}

// Weiter: Anzeige frei machen und Slideshow (mit naechstem / vorigem Bild) fortsetzen
static void tmResume(int step, bool stayPaused) {
  tmBarOn = tmPillOn = false;                    // wird beim Bildwechsel komplett ueberschrieben
  tmPaused = false;
  tmZoomIdx = 0;
  tmPendingPause = stayPaused;
  if (step) {
    tmStep(step);
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) { tmPendTarget = currentImage; xSemaphoreGive(dataMutex); }
    tmPendAt = millis();
  } else tmRenderZoom(true);                     // ohne Bildwechsel: Original wiederherstellen
  if (!stayPaused) logln(T("l_tm_resume"));
}

static void tmButton(int i) {
  tmShowBar(i);                                  // kurz aufleuchten lassen
  vTaskDelay(pdMS_TO_TICKS(90));
  switch (i) {
    case 0: tmResume(-1, true); return;          // zurueck, bleibt angehalten
    case 1: if (tmZoomIdx > 0) { tmZoomIdx--; tmRenderZoom(true); } break;
    case 2: if (tmZoomIdx < 3) { tmZoomIdx++; tmRenderZoom(true); } break;
    case 3:
      if (TV_URL.length()) {
        tvSet(!tvActive);
        logln(TF("l_tv_touch", {T(tvActive ? "d_tv_on" : "d_tv_off")}));
      }
      break;
    case 4: tmResume(+1, false); return;         // weiter
  }
  if (tmPaused) { tmShowPill(); tmShowBar(); }
}

// Rueckgabe true: angehalten -> Foto-Task wechselt kein Bild und laedt nichts vor
bool slideTouchPoll(int shownNum, int &readyNum) {
  if (!slideshowScreenReady || langScreenActive) return false;
  static bool down = false, moved = false, ignoreUp = false, btnDown = false, btnDone = false;
  static int sx = 0, sy = 0, lx0 = 0, ly0 = 0;
  static unsigned long lastSeen = 0, lastPan = 0, btnAt = 0, lastPoll = 0;

  // nach "<": sobald das vorige Bild angezeigt wird, wieder anhalten
  if (tmPendingPause && (shownNum == tmPendTarget || millis() - tmPendAt > 15000)) {
    tmPendingPause = false;
    tmPause(shownNum, readyNum);
  }
  // Weiter/Zurueck/Drehen aus dem Webinterface beendet das Anhalten
  if (tmPaused && forceImageChange) {
    tmPaused = false; tmBarOn = tmPillOn = false; tmZoomIdx = 0;
    logln(T("l_tm_resume"));
  }

  // BOOT-Taste 1 s halten: TV an/aus
  const bool b = digitalRead(BOOT_BTN) == LOW;
  if (b && !btnDown) { btnDown = true; btnDone = false; btnAt = millis(); }
  else if (b && btnDown && !btnDone && millis() - btnAt > 1000) {
    btnDone = true;
    if (TV_URL.length()) tvSet(!tvActive);
    logln(TF("l_tv_touch", {T(tvActive ? "d_tv_on" : "d_tv_off")}));
    if (tmPaused) tmShowBar();
  } else if (!b) btnDown = false;

  if (millis() - lastPoll >= 20) {
    lastPoll = millis();
    int px, py;
    if (touchRead(px, py)) {
      int x, y;
      tmToLogical(px, py, x, y);
      lastSeen = millis();
      tmLastTouch = millis();
      if (!down) {                               // Finger aufgesetzt
        down = true; moved = false; sx = lx0 = x; sy = ly0 = y;
        if (!tmPaused) { tmPause(shownNum, readyNum); ignoreUp = true; }
      } else if (tmPaused && !ignoreUp && tmZoomIdx > 0) {
        const bool onBar = tmBarOn && sy >= display->height() - TM_BAND_H;
        if (!onBar && (moved || abs(x - sx) > 10 || abs(y - sy) > 10)) {   // Ausschnitt verschieben
          moved = true;
          const float z = TM_ZOOMS[tmZoomIdx];
          tmCx -= (x - lx0) / z;
          tmCy -= (y - ly0) / z;
          lx0 = x; ly0 = y;
          if (millis() - lastPan > 60) { lastPan = millis(); tmRenderZoom(false); }
        }
      }
    } else if (down && millis() - lastSeen > 90) {   // Finger losgelassen
      down = false;
      if (ignoreUp) ignoreUp = false;
      else if (tmPaused) {
        if (moved) tmRenderZoom(true);           // nach dem Verschieben sauber nachzeichnen
        else if (tmBarOn && sy >= display->height() - TM_BAND_H) {
          for (int i = 0; i < 5; i++)
            if (sx >= tmBtnX[i] && sx < tmBtnX[i + 1]) { tmButton(i); break; }
        } else if (tmBarOn) tmHideBar();         // ins Bild getippt: Leiste weg ...
        else tmShowBar();                        // ... oder wieder da
      }
    }
  }

  if (tmPaused) {
    if (tmBarOn && !down && millis() - tmBarAt > TM_BAR_HIDE) tmHideBar();
    if (millis() - tmLastTouch > TM_IDLE_RESUME) { logln(T("l_tm_idle")); tmResume(0, false); }
  }
  return tmPaused;
}


void showApScreen() {
  if (firstSetup && !langChosen) { showLangScreen(); return; }
  langScreenActive = false;
  display->fillScreen(BLACK);

  display->setTextSize(3);
  display->setTextColor(firstSetup ? CYAN : RED);
  display->setCursor(20, 30);
  display->println(T(firstSetup ? "d_first" : "d_nowifi"));

  display->setTextSize(2);
  int y = 100;
  auto line = [&](const String &t, uint16_t col) {
    display->setTextColor(col);
    display->setCursor(20, y);
    display->println(t);
    y += 30;
  };

  line(T("d_1"), GREEN);
  line(String(T("d_name")) + AP_SSID, YELLOW);
  line(String(T("d_pass")) + AP_PASS, YELLOW);
  line(T("d_2"), GREEN);
  line(String(T("d_ifnot")) + "http://" + WiFi.softAPIP().toString() + T("d_inbrowser"), YELLOW);
  line(T("d_3"), GREEN);
  line(T("d_4"), GREEN);
  if (firstSetup) {                       // Ersteinrichtung / nach "Alles loeschen": wie geht es weiter?
    line(T("d_5"), GREEN);
    line(T("d_6"), YELLOW);
  }
  if (!firstSetup) {
    y += 20;
    line(String(T("d_wifi_q")) + WIFI_SSID + T("d_unreach"), RED);
    if (useSD()) {
      line(T("d_sd20"), YELLOW);
      line(T("d_retry_bg"), YELLOW);
    } else {
      line(T("d_retry"), RED);
    }
  }
  display->setTextColor(CYAN);
  display->setCursor(20, 445);
  display->println(T("d_langhint"));
  display->flush();
}

// ============================================================
// 🧭 Vollstaendiger Bootcheck (FFat + config.txt + WLAN)
// Rueckgabe: true = mit WLAN verbunden
// ============================================================
bool runBootDiagnostics() {
  // Ersteinrichtung ohne gewaehlte Sprache: nichts in einer Sprache anzeigen,
  // direkt Setup-AP + dreisprachige Sprachauswahl
  if (firstSetup && !langChosen) {
    showLangScreen();                     // zuerst Sprache – vor allem anderen
    startConfigAP();                      // AP laeuft schon (Auswahl auch am Handy moeglich)
    return false;
  }
  display->fillScreen(BLACK);
  display->setTextSize(2);
  display->setCursor(10, 10);
  display->setTextColor(CYAN);
  display->println(T("d_bootcheck"));

  showBootStatus(T(configLoaded ? "d_cfg_ok" : "d_cfg_err"), !configLoaded);
  showBootStatus(sdReady ? String(T("d_sd")) + sdTypeText + ", " + String((double)sdTotalBytes / 1073741824.0, 1) + " GB"
                         : String(T(sdUnformatted ? "d_sd_unf" : "d_sd_none")), sdUnformatted);
  showBootStatus(String(T("d_src")) + T(sourceSD ? (sdReady ? "d_src_sd" : "d_src_miss") : "d_src_srv"),
                 sourceSD && !sdReady);

  // Ersteinrichtung: keine WLAN-Daten -> direkt Setup-AP
  if (firstSetup) {
    showBootStatus(T("d_nocreds"), true);
    startConfigAP();
    return false;
  }

  showBootStatus(String(T("d_connecting")) + WIFI_SSID + ")...", false);

  WiFi.mode(WIFI_STA);

  // Statische IP setzen, WENN sie konfiguriert ist
  if (staticIpConfigured()) {
    IPAddress ip, gw, sn;
    ip.fromString(LOCAL_IP);
    gw.fromString(GATEWAY);
    sn.fromString(SUBNET);
    if (!WiFi.config(ip, gw, sn, gw)) {   // Gateway auch als DNS
      logln(T("l_ip_fail"));
      showBootStatus(T("d_ipfail"), true);
    } else {
      logln(TF("l_ip_ok", {LOCAL_IP}));
      showBootStatus(String(T("d_ipok")) + LOCAL_IP, false);
    }
  } else {
    logln(T("l_dhcp"));
    showBootStatus(T("d_dhcp"), false);
  }

  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID.c_str(), WIFI_PASSWORD.length() ? WIFI_PASSWORD.c_str() : nullptr);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_TIMEOUT_MS) {
    delay(200);
    display->print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setSleep(false);                 // schnellere WebUI / Downloads
    lastWifiOk = millis();
    logln(TF("l_connected", {WiFi.localIP().toString(), String(WiFi.RSSI())}));
    showBootStatus(String(T("d_conn")) + WiFi.localIP().toString(), false);
    showBootStatus("------------------------------", false);
    showBootStatus(T("d_sysok"), false);
    display->setTextColor(YELLOW);
    for (int i = 5; i >= 1; i--) {
      display->fillRect(280, 400, 160, 40, BLACK);
      display->setCursor(300, 420);
      display->println(String(i) + "s");
      delay(1000);
    }
    return true;
  }

  // Keine Verbindung -> Fallback-AP
  logln(TF("l_conn_fail", {WIFI_SSID}));
  showBootStatus(T("d_wfail"), true);
  showBootStatus("------------------------------", true);
  showBootStatus(T("d_startap"), true);
  startConfigAP();
  delay(2000);
  return false;
}

// ============================================================
// 🛡️ WLAN-/AP-Ueberwachung (laeuft in loop() auf Core 1)
// ============================================================
void wifiWatchdog() {
  if (apMode) {
    if (firstSetup) return;               // Ersteinrichtung: AP bleibt dauerhaft
    static bool staTry = false;
    static unsigned long staTryAt = 0;
    if (staTry) {                         // Hintergrund-Versuch laeuft
      if (WiFi.status() == WL_CONNECTED) {
        logln(T("l_wifi_back"));
        delay(300);
        ESP.restart();
      } else if (millis() - staTryAt > 20000) {
        WiFi.disconnect(false);
        staTry = false;
        DBG(T("l_bg_fail"));
      }
      return;
    }
    if (WiFi.softAPgetStationNum() > 0) {
      lastApClient = millis();
    } else if (millis() - lastApClient > AP_IDLE_RESTART) {
      lastApClient = millis();
      if (useSD()) {                      // SD-Slideshow laeuft -> nicht neu starten
        logln(TF("l_bg_try", {WIFI_SSID}));
        if (staticIpConfigured()) {
          IPAddress ip, gw, sn;
          ip.fromString(LOCAL_IP); gw.fromString(GATEWAY); sn.fromString(SUBNET);
          WiFi.config(ip, gw, sn, gw);
        }
        WiFi.begin(WIFI_SSID.c_str(), WIFI_PASSWORD.length() ? WIFI_PASSWORD.c_str() : nullptr);
        staTry = true;
        staTryAt = millis();
      } else {
        logln(T("l_ap_idle"));
        delay(200);
        ESP.restart();
      }
    }
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    lastWifiOk = millis();
  } else if (millis() - lastWifiOk > WIFI_RECONNECT_MS) {
    logln(T("l_lost"));
    WiFi.reconnect();
    lastWifiOk = millis();
  }
}

// ============================================================
// 📶 WLAN-Ereignisse (nur Flags setzen – Ausgabe erfolgt in loop(),
//    weil der Event-Task wenig Stack hat und nicht ins Flash schreiben soll)
// ============================================================
volatile int wifiDiscReason = -1;
volatile bool wifiGotIp = false;

void onWiFiEvent(arduino_event_id_t event, arduino_event_info_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) wifiDiscReason = info.wifi_sta_disconnected.reason;
  else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) wifiGotIp = true;
}

void logWiFiEvents() {
  static bool hadIp = false;
  if (wifiGotIp) {
    wifiGotIp = false;
    if (hadIp || debugLog) logln(TF("l_connected", {WiFi.localIP().toString(), String(WiFi.RSSI())}));
    hadIp = true;
  }
  int r = wifiDiscReason;
  if (r >= 0) {
    wifiDiscReason = -1;
    if (hadIp) logln(TF("l_disc", {String(r)}));
    else DBG(TF("l_try_fail", {String(r)}));
    hadIp = false;
  }
}

// ============================================================
// CONFIG + WEBUI
// ============================================================
#include "Dlna.h"                               // Bilder per DLNA auf den Fernseher
#include "WebUI_and_Config_Block.h"

// ============================================================
// 🟢 SETUP
// ============================================================
void setup() {
  Serial.begin(115200);
  dataMutex = xSemaphoreCreateMutex();      // vor dem ersten logln()!
  sdMutex = xSemaphoreCreateMutex();
  logBuffer.reserve(LOG_MAX + 256);

  webLoopTaskHandle = xTaskGetCurrentTaskHandle();

  // Neustart-Grund, letzten Arbeitsschritt und RTC-Log sichern,
  // BEVOR die erste neue Meldung etwas ueberschreibt
  esp_reset_reason_t rr = esp_reset_reason();
  bool crashed = isCrashReset(rr);
  String lastStep = (crumbMagic == CRUMB_MAGIC) ? String(crumbText) : String("");
  crumbMagic = 0;
  size_t snapLen = takeRtcSnapshot();        // setzt den RTC-Log danach zurueck
  if (!crashed) snapLen = 0;


  // ---------- FFat mounten (bei Bedarf formatieren) ----------
  bool fsReformatted = false;                // Meldung erst nach dem Laden der Sprache
  if (!FFat.begin(false)) {
    fsReformatted = true;
    fsReady = FFat.begin(true);
  } else {
    fsReady = true;
  }

  // ---------- Config frueh laden (entscheidet, ob Detail-Log aktiv ist) ----------
  if (fsReady) {
    loadConfig();
    // Dateien der vorigen Version (Log direkt im Flash) entfernen
    if (FFat.exists("/debug.log")) FFat.remove("/debug.log");
    if (FFat.exists("/debug_old.log")) FFat.remove("/debug_old.log");
  }

  logln("");
  logln(T("l_boot"));
  logln(TF("l_version", {FW_VERSION, FW_DATE}));
  logln(TF("l_reason", {resetReasonText(rr), String((int)rr)}));
  if (crashed) {
    logln(TF("l_laststep", {lastStep.length() ? lastStep : String(T("l_unknown"))}));
    logln("[BOOT] " + saveCrashLog(resetReasonText(rr), lastStep, snapLen));
  }
  if (fsReformatted) logln(T("l_fs_warn"));
  logln(T(!fsReady ? "l_fs_fail" : (fsReformatted ? "l_fs_fmtok" : "l_fs_ok")));
  if (debugLog && !ensureRamLog()) logln(T("l_nopsram_log"));
  if (debugLog) {
    logln(T("l_dbg_active"));
    DBG(TF("l_chip", {ESP.getChipModel(), String(ESP.getChipRevision()), String(ESP.getCpuFreqMHz()),
                      String(ESP.getFlashChipSize() / 1048576), ESP.getSdkVersion(),
                      String(ESP.getSketchSize() / 1024)}));
    DBG(memStats());
  }

  // ---------- Backlight + Display ----------
  pinMode(GFX_BL, OUTPUT);
  digitalWrite(GFX_BL, LOW);                // Backlight AUS beim Init
  delay(100);

  // Rotation 0 (Landscape) fuer Boot-Meldungen
  // Bounce-Buffer: das Display liest seine Pixel aus kleinen internen Puffern statt
  // direkt aus dem PSRAM -> kein Flackern/Verrutschen, wenn im Hintergrund grosse
  // Bilder geladen und berechnet werden. (LCD_BOUNCE = 0 in config.txt schaltet ab)
  rgbpanel = new Arduino_ESP32RGBPanel(
    41, 40, 39, 42,
    14, 21, 47, 48, 45,
    9, 46, 3, 8, 16, 1,
    15, 7, 6, 5, 4,
    0, 180, 30, 32,
    0, 12, 13, 20,
    0, GFX_NOT_DEFINED, false, 0, 0,
    lcdBounce ? LCD_BOUNCE_PX : 0);
  display = new Arduino_RGB_Display(800, 480, rgbpanel, 0, true);
  if (!display->begin()) logln(T("l_disp_fail"));
  delay(200);
  display->fillScreen(BLACK);
  delay(50);

  digitalWrite(GFX_BL, HIGH);

  display->setTextSize(2);
  display->setTextColor(GREEN);
  display->setCursor(20, 200);
  if (langChosen) display->println(T("d_init"));   // ohne gewaehlte Sprache: noch kein Text
  display->setTextColor(0x7BEF);
  display->setCursor(20, 450);
  display->print("ESP32 Slideshow Pro v" FW_VERSION);   // Version unten links
  touchInit();                                     // Touch + BOOT-Taste (Sprachauswahl, TV an/aus)
  display->flush();
  delay(500);

  // ---------- Bildpuffer einmalig im PSRAM ----------
  if (psramFound()) {
    logln(TF("l_psram", {String(ESP.getPsramSize() / 1024), String(ESP.getFreePsram() / 1024),
                         lcdBounce ? String(T("l_bounce")) : String("")}));
    imgBuffer = (uint8_t *)heap_caps_malloc(MAX_JPEG_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    decodeBuf = (uint16_t *)heap_caps_malloc(PIPE_MAX_DECODE_PX * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    canvas = (uint16_t *)heap_caps_malloc(800 * 480 * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    logln(TF("l_bufs", {String(MAX_JPEG_SIZE / 1048576), String(PIPE_MAX_DECODE_PX * 2 / 1048576),
                        String(ESP.getFreePsram() / 1024)}));
  } else {
    logln(T("l_nopsram"));
  }
  if (!imgBuffer || !decodeBuf || !canvas) logln(T("l_buf_fail"));

  // ---------- Config wurde oben geladen ----------
  if (!configLoaded) loadConfig();
  firstSetup = WIFI_SSID.isEmpty();

  // ---------- SD-Karte ----------
  sdInit();
  WiFi.onEvent(onWiFiEvent);

  WiFi.persistent(false);                   // keine WLAN-Daten in NVS schreiben
  WiFi.setHostname(DEVICE_NAME.c_str());

  // ---------- Bootcheck (WLAN oder Setup-AP) ----------
  bool online = runBootDiagnostics();

  if (online) {
    display->setRotation(ROTATION);
    logln(TF("l_rot", {String(ROTATION)}));
    display->fillScreen(BLACK);
    slideshowScreenReady = true;
    logln(T("l_bootok"));
  } else {
    logln(T(firstSetup ? "l_firstap" : "l_apmode"));
    if (!firstSetup && useSD()) {
      offlineSdStartAt = millis() + 20000;  // AP-Infoseite 20 s zeigen, dann SD-Slideshow
      logln(T("l_sd20"));
    } else {
      offlineSdStartAt = 0xFFFFFFFFUL;      // im AP-Modus keine Slideshow
      logln(T("l_stopped"));
    }
    showApScreen();                         // bleibt im Querformat gut lesbar
  }

  // ---------- OTA + Webserver (laufen immer, auch im AP-Modus) ----------
  ArduinoOTA.setHostname(DEVICE_NAME.c_str());
  ArduinoOTA.onStart([]() { otaActive = true; logln(T("l_ota_start")); });
  ArduinoOTA.onEnd([]() { logln(T("l_ota_end")); });
  ArduinoOTA.onError([](ota_error_t e) {
    otaActive = false;
    static const char *const OE[] = {"l_oe0", "l_oe1", "l_oe2", "l_oe3", "l_oe4"};
    logln(TF("l_ota_err", {String((int)e), T((int)e >= 0 && (int)e <= 4 ? OE[(int)e] : "l_unknown")}));
  });
  ArduinoOTA.begin();
  if (online) MDNS.addService("http", "tcp", 80);
  setupWeb();
  if (online) dlnaInit();                   // DLNA-Fernseher (laeuft im Hintergrund)

  // ---------- Foto-Task auf Core 0 ----------
  xTaskCreatePinnedToCore(mainLoopTask, "photoTask", 65536, NULL, 1, &photoTaskHandle, 0);
  logln(T("l_task_core"));
}

// ============================================================
// LOOP (Core 1): WebUI, OTA, Captive-DNS, WLAN-Ueberwachung
// ============================================================
void loop() {
  ArduinoOTA.handle();
  server.handleClient();
  if (apMode) dnsServer.processNextRequest();
  langSelectPoll();                               // Sprachauswahl am Display (Touch / BOOT)
  logWiFiEvents();
  wifiWatchdog();
  vTaskDelay(pdMS_TO_TICKS(apMode ? 5 : 20));
}
