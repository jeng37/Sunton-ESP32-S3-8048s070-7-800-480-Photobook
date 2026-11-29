<div align="center">

# 🖼️ Sunton ESP32-S3 7" Fotobuch – Slideshow Pro

**WLAN-Bilderrahmen für das Sunton ESP32-8048S070 / 8048S070C (800 × 480)**
Bilder vom Server oder von der SD-Karte · Webinterface · Touch & Zoom · 4K-Slideshow per DLNA auf dem Fernseher

[🇬🇧 English](README.md) · **🇩🇪 Deutsch**

<!-- label-dev:badges:start -->
<p>
  <img alt="views" src="https://komarev.com/ghpvc/?username=jeng37-sunton-esp32-s3-8048s070-7-800-4&label=Aufrufe&color=0e75b6&style=flat">
  <a href="https://github.com/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/releases"><img alt="downloads" src="https://img.shields.io/github/downloads/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/total?label=Downloads&color=2ea44f"></a>
  <a href="https://buymeacoffee.com/jeng37"><img alt="Buy Me a Coffee" src="https://img.shields.io/badge/Buy%20me%20a%20coffee-FFDD00?style=flat&logo=buymeacoffee&logoColor=black"></a>
  <a href="https://github.com/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/releases/latest"><img alt="version" src="https://img.shields.io/badge/Version-2.0.0-blue?style=flat"></a>
  <img alt="Platform" src="https://img.shields.io/badge/ESP32--S3-Arduino-00979D?style=flat&logo=arduino&logoColor=white">
  <img alt="UI languages" src="https://img.shields.io/badge/UI-DE%20%7C%20EN%20%7C%20FR-success?style=flat">
</p>
<!-- label-dev:badges:end -->

</div>

---

## 📑 Inhalt

- [Funktionen](#-funktionen)
- [Galerie](#-galerie)
- [Hardware](#-hardware)
- [Aufbau des Repositorys](#-aufbau-des-repositorys)
- [Installation (Arduino IDE)](#-installation-arduino-ide)
- [Ersteinrichtung](#-ersteinrichtung)
- [Bildquelle: Server oder SD-Karte](#-bildquelle-server-oder-sd-karte)
- [Webinterface](#-webinterface)
- [Bedienung am Display](#-bedienung-am-display)
- [Slideshow auf dem Fernseher (DLNA)](#-slideshow-auf-dem-fernseher-dlna)
- [PC-Werkzeuge](#-pc-werkzeuge)
- [Home Assistant](#-home-assistant)
- [Konfiguration (`config.txt`)](#-konfiguration-configtxt)
- [Fehlersuche](#-fehlersuche)
- [Versionen](#-versionen)
- [Unterstützen](#-unterstützen)

---

## ✨ Funktionen

| | |
|---|---|
| 🖼️ **Slideshow** | JPEGs von einem HTTP-Server **oder** der SD-Karte, im Setup umschaltbar |
| 🎨 **Schöne Darstellung** | Ganzes Bild + unscharfer Hintergrund (Standard), zuschneiden oder schwarzer Rand · EXIF-Drehung · kleine Bilder werden vergrößert |
| 👆 **Touch** | Antippen = Pause, Leiste `< · Zoom− · Zoom+ · TV · >`, Zoom 1× / 1,5× / 2× / 3×, Ausschnitt mit dem Finger verschieben |
| 📺 **4K auf dem Fernseher** | Zeigt per DLNA synchron dasselbe Bild auf dem TV (z. B. LG webOS) – 3840 × 2160 |
| 🌐 **Webinterface** | Steuerung, gegliedertes Setup mit Erklärung zu jedem Feld, Datei-Manager, Log, OTA-Update |
| 🛠️ **Bilder vorbereiten im Browser** | Auf Displaygröße bringen + 4K-Version für den TV, direkt auf SD oder Server hochladen oder als ZIP |
| 🗂️ **Datei-Manager** | SD-Karte und Server – Display- und TV-Bild immer als Paar |
| 🌍 **3 Sprachen** | Deutsch / English / Français – am Display wählbar (Touch oder BOOT-Taste) oder im Browser |
| 📶 **Setup-AP + Captive Portal** | Eigenes WLAN `ESP32-Slideshow-Setup` für die Ersteinrichtung und als Fallback |
| 🧨 **Werksreset** | SD formatieren, Server-Ordner leeren, alle Einstellungen zurücksetzen (mit Sicherheitsabfrage) |
| ⚡ **Stabil** | Dual-Core, nicht blockierend, Bilder werden offscreen berechnet, Anti-Flacker-Puffer, Absturz-Log |

---

## 📸 Galerie

Bilder aus dem Ordner [`docs/bilder/`](docs/bilder/) – werden automatisch eingefügt.

<!-- gallery:start -->
_Noch keine Bilder – einfach `.jpg` / `.png` in den Ordner [`docs/bilder/`](docs/bilder/) legen, sie werden hier automatisch eingefügt._
<!-- gallery:end -->

---

## 🔧 Hardware

- **Sunton ESP32-8048S070** (7", 800 × 480, ESP32-S3, 16 MB Flash, 8 MB OPI-PSRAM)
- **ESP32-8048S070C** – dasselbe mit kapazitivem Touch (GT911). Ohne Touch geht alles über Webinterface und BOOT-Taste.
- optional: **microSD-Karte** (FAT32) – Pins: CS 10 · MOSI 11 · SCK 12 · MISO 13
- optional: ein **DLNA-fähiger Fernseher** (getestet mit LG webOS)

---

## 📁 Aufbau des Repositorys

```
├── README.md / README.de.md         Dokumentation (EN / DE)
├── CHANGELOG.md
├── docs/bilder/                    Fotos → Galerie im README (automatisch)
├── tools/                          sunton-dev (Upload / Release), gen-docs.py, privat-filter.py
└── src/
    ├── Sunton_Nonblocking_Photobook/      ← Arduino-Sketch (diesen Ordner öffnen)
    │   ├── Sunton_Nonblocking_Photobook.ino   Hauptprogramm (Display, WLAN, SD, Slideshow, Touch)
    │   ├── ImagePipeline.h        JPEG → fertiges Displaybild (EXIF, Skalierung, Unschärfe)
    │   ├── WebUI_and_Config_Block.h   Webinterface, Setup, Datei-Manager, OTA, Werksreset
    │   ├── PrepTool.h             „Bilder vorbereiten“ im Browser
    │   ├── Dlna.h                 Bilder per DLNA auf den Fernseher
    │   ├── PcTools.h              PC-Werkzeuge zum Download über das Webinterface
    │   ├── Lang.h                 Texte DE / EN / FR
    │   └── partitions.csv         2 × 3 MB App (OTA) + FFat
    └── PC-Tools/
        ├── ESP32_Bildtool.cmd     Bild-Tool Windows (Doppelklick)
        ├── esp32_bildtool.py      Bild-Tool Linux / macOS (Python 3 + Tk + Pillow)
        ├── Bildserver.cmd         Bildserver Windows (Doppelklick)
        ├── bildserver.py          Bildserver Linux / Windows / macOS (Python 3)
        ├── bildserver_installieren.sh   Bildserver als systemd-Dienst (neben Apache)
        └── HomeAssistant_TV.yaml  Home-Assistant-Knöpfe für den TV-Modus
```

---

## 🚀 Installation (Arduino IDE)

<!-- sunton-dev:download:start -->
**Download:** [`Sunton_Photobook_v2.0.0.zip`](https://github.com/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/releases/latest) auf der Seite **[Releases](https://github.com/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/releases)** (Firmware **v2.0.0** vom 2026-10-29 + PC-Werkzeuge) herunterladen und entpacken – oder dieses Repository klonen.
<!-- sunton-dev:download:end -->

### 1. Bibliotheken & Core

| Komponente | Getestete Version |
|---|---|
| ESP32 Arduino Core (Espressif) | **3.3.2** |
| GFX Library for Arduino (`Arduino_GFX_Library`) | **1.6.9** |
| JPEGDEC | **1.8.4** |

`WiFi`, `WebServer`, `HTTPClient`, `DNSServer`, `FFat`, `SD`, `Update`, `ArduinoOTA`, `ESPmDNS` sind im ESP32-Core enthalten.

### 2. Board-Einstellungen

| Einstellung | Wert |
|---|---|
| Board | **ESP32S3 Dev Module** |
| PSRAM | **OPI PSRAM** (Pflicht!) |
| Flash Size | **16MB (128Mb)**, QIO 80 MHz |
| USB CDC On Boot | Disabled |
| Partition Scheme | **Custom** (`partitions.csv` im Sketch-Ordner) |

### 3. Flashen

1. `src/Sunton_Nonblocking_Photobook/Sunton_Nonblocking_Photobook.ino` öffnen (alle `.h`-Dateien und `partitions.csv` müssen in diesem Ordner bleiben).
2. Port wählen → **Hochladen**.
3. Spätere Updates gehen **kabellos (OTA)**: Webinterface → OTA-Update (Benutzer `admin`, Passwort `ChangeMe-OTA`) mit der `.bin` aus *Sketch → Kompilierte Binärdatei exportieren*.
   > 🔒 Vor dem Flashen bitte ein eigenes OTA-Passwort setzen: `OTA_PASS` oben in `Sunton_Nonblocking_Photobook.ino`.

---

## 🏁 Ersteinrichtung

Gilt auch nach **🧨 Alles löschen**.

1. **Sprache am Display wählen** – antippen, oder ohne Touch: **BOOT-Taste** kurz = weiter, 1 s halten = OK. (Alternativ später im Browser.)
2. Handy / PC mit dem WLAN **`ESP32-Slideshow-Setup`** verbinden, Passwort **`12345678`**.
3. Die Setup-Seite öffnet sich automatisch (Captive Portal), sonst **http://192.168.4.1** aufrufen.
4. **WLAN** und **Bildquelle** eintragen → speichern → das Gerät startet neu und verbindet sich.

> Klappt die WLAN-Verbindung später nicht, startet derselbe Setup-AP als Fallback. Ohne Client gibt es nach 5 Minuten einen neuen WLAN-Versuch / Neustart.

---

## 📂 Bildquelle: Server oder SD-Karte

Gleiche Ordnerstruktur auf Server und SD-Karte (`HOST_PATH` leer = Hauptordner):

```
/[HOST_PATH/]1.jpg, 2.jpg, 3.jpg …        Display-Bilder (800 × 480)
/[HOST_PATH/]tv/1.jpg, 2.jpg, 3.jpg …     4K-Bilder für den Fernseher (3840 × 2160)
```

- Bilder fortlaufend nummerieren (`1.jpg`, `2.jpg` …), max. 4 MB pro Datei.
- Nur **Baseline-JPEGs** – Progressive-JPEGs werden übersprungen. Die PC-Werkzeuge und das Browser-Tool erzeugen automatisch das richtige Format.
- Die Bildanzahl wird nach jedem Durchlauf automatisch neu gezählt (ohne gefundene Bilder alle 30 s).
- **Darstellung** (`FILL_MODE`): `2` = ganzes Bild + unscharfer Hintergrund (Standard) · `1` = zuschneiden · `0` = schwarzer Rand.
- **Unschärfe** (`BLUR_LEVEL`): `1` leicht · `2` mittel · `3` stark.

**Server:** Zum reinen Anzeigen reicht jeder Webserver (Apache, nginx …). Zum Hochladen, Löschen und für *Alles löschen* aus dem Webinterface den mitgelieferten **Bildserver** verwenden ([PC-Werkzeuge](#-pc-werkzeuge)).

---

## 🌐 Webinterface

Im Browser `http://<Display-IP>/` öffnen:

| Seite | Funktion |
|---|---|
| `/` | Slideshow steuern (Zurück / Start / Stop / Weiter), Intervall, 180°-Drehung, 📺 TV, 🧨 Alles löschen, Live-Log, OTA-Update |
| `/setup` | Konfiguration, gegliedert: Sprache · WLAN · Bilder (Quelle, Server, Ordner) · Anzeige (Intervall, Drehung, Darstellung, Unschärfe) · Gerät & Netzwerk – zu jedem Feld eine Erklärung (Maus darüber / ⓘ antippen) |
| `/prep` | **Bilder vorbereiten:** im Browser auf 800 × 480 bringen + 4K-Version für den TV, auf SD oder Server hochladen oder als ZIP · PC-Werkzeuge herunterladen |
| `/files` | SD-Datei-Manager (nur mit Karte) – hochladen, löschen, Ordner anlegen, formatieren, vom Server kopieren |
| `/srvfiles` | Server-Datei-Manager – Display- und TV-Bild als Paar |
| `/edit` | `config.txt` direkt bearbeiten |
| `/update` | OTA-Firmware-Update (`admin` / `ChangeMe-OTA`) |
| `/tv/start` · `/tv/stop` · `/tv/scan` · `/tv/state` | Fernseher steuern (auch für Home Assistant) |

---

## 👆 Bedienung am Display

| Aktion | Ergebnis |
|---|---|
| Display antippen | Slideshow hält an, Leiste erscheint: `<` · `Zoom−` · `Zoom+` · `TV` · `> WEITER` |
| Zoom | 1× / 1,5× / 2× / 3× – Ausschnitt mit dem Finger verschieben |
| Ins Bild tippen | Leiste aus / ein |
| **WEITER** | Slideshow läuft weiter (auch automatisch nach 5 Min. ohne Berührung) |
| **BOOT-Taste 1 s** | TV-Modus an / aus |

---

## 📺 Slideshow auf dem Fernseher (DLNA)

1. Webinterface → **📺 TV** → **Fernseher suchen** → Fernseher auswählen.
2. **Auf TV zeigen** – der Fernseher zeigt **synchron dasselbe Bild in 4K** (aus dem Ordner `tv/`).
3. Der TV-Modus geht **von selbst aus**, wenn am Fernseher etwas anderes gewählt (Netflix …) oder er ausgeschaltet wird, und ist nach einem Neustart immer aus.

---

## 💻 PC-Werkzeuge

Alle Werkzeuge lassen sich auch direkt im Webinterface des Displays herunterladen (`/prep`).

### Bild-Tool – Fotos vorbereiten
Analysiert (Größe, Format, Progressive, EXIF, Farbtiefe), wandelt in genau **800 × 480** Baseline-JPEG ohne EXIF um (PNG → JPG, Transparenz → schwarz), benennt in `1.jpg, 2.jpg …` um und erzeugt auf Wunsch die **4K-Version** in `tv/`.

| System | Start |
|---|---|
| Windows | Doppelklick auf `ESP32_Bildtool.cmd` (keine Installation – PowerShell + .NET) |
| Linux / macOS | `sudo apt install python3-tk python3-pil` → `python3 esp32_bildtool.py [Ordner]` |

### Bildserver – Bilder liefern & annehmen
Liefert Bilder wie jeder Webserver **und** nimmt Uploads aus dem Webinterface an („Bilder vorbereiten“, Datei-Manager, *Alles löschen*). Nur Python-Standardbibliothek.

| System | Start |
|---|---|
| Windows | Doppelklick auf `Bildserver.cmd` (Ordner der Datei = Hauptverzeichnis, Port 8080). Anderer Ordner: per Drag & Drop auf die Datei ziehen. In der Firewall *Private Netzwerke* erlauben. |
| Linux / macOS / Windows | `python3 bildserver.py [Ordner] [--port 8080] [--readonly]` |
| Als Dienst (neben Apache) | `sudo bash bildserver_installieren.sh [Ordner]` → Port **8099**, startet beim Hochfahren · entfernen: `--entfernen` |

> ⚠️ Jeder im Heimnetz kann über das Webinterface `.jpg`-Dateien im Bildordner schreiben/löschen. Mit `--readonly` ist das aus.

---

## 🏠 Home Assistant

`src/PC-Tools/HomeAssistant_TV.yaml` enthält fertige `rest_command`s, Skripte und eine Dashboard-Karte (*Slideshow auf TV* / *TV frei*). Nur die IP durch die IP deines Displays ersetzen.

> Tipp: Die TV-Slideshow **nicht** automatisch beim Einschalten des Fernsehers starten – sonst drängt sie sich vor Netflix & Co. Besser ein Knopf auf dem Dashboard.

---

## 🧾 Konfiguration (`config.txt`)

Liegt in der internen FFat-Partition und wird beim ersten Start mit Standardwerten angelegt. Normalerweise über `/setup`, für Profis über `/edit`.

```cpp
// ####### config start #######
String WIFI_SSID = "";              // dein WLAN (2,4 GHz)
String WIFI_PASSWORD = "";
String HOST_IP = "192.168.1.100";   // IP des Bildservers
int HOST_PORT = 8080;               // Port des Bildservers
String HOST_PATH = "";              // Unterordner auf Server/SD ("" = Hauptordner)
int MAX_IMAGES = 50;                // max. Anzahl Bilder
int SLIDE_INTERVAL = 10;            // Sekunden pro Bild
int ROTATION = 0;                   // 0 = normal, 2 = auf dem Kopf (180°)
String DEVICE_NAME = "ESP32-Slideshow_1";  // Hostname (mDNS / OTA)
String LOCAL_IP = "";  // feste IP – alle drei "" = DHCP
String GATEWAY = "";
String SUBNET = "255.255.255.0";
int DEBUG_LOG = 0;                  // 1 = Detail-Log (nur im RAM)
String IMAGE_SOURCE = "server";     // "server" oder "sd"
int LCD_BOUNCE = 1;                 // Anti-Flacker-Puffer (0 = aus)
String LANGUAGE = "";               // "de" / "en" / "fr" ("" = am Display fragen)
int FILL_MODE = 2;                  // 2 = unscharfer Hintergrund, 1 = zuschneiden, 0 = schwarzer Rand
int BLUR_LEVEL = 2;                 // 1 leicht, 2 mittel, 3 stark
String TV_NAME = "";                // gewählter Fernseher (per Webinterface)
String TV_URL = "";
int TV_ACTIVE = 0;
// ####### config end #######
```

---

## 🩺 Fehlersuche

| Problem | Lösung |
|---|---|
| Bild wird übersprungen / Display hängt | Bild ist **Progressive-JPEG** oder > 4 MB → mit dem Bild-Tool oder `/prep` umwandeln |
| Bootschleife / schwarzer Bildschirm | **PSRAM = OPI PSRAM** und **Partition Scheme = Custom** eingestellt? |
| Kein WLAN | Nur **2,4 GHz** wird unterstützt. SSID/Passwort im Setup-AP prüfen |
| Display flackert | `LCD_BOUNCE = 1` lassen; Detail-Log ausschalten |
| Hochladen / Löschen am Server geht nicht | Mitgelieferten **Bildserver** verwenden (Apache allein kann nur Bilder liefern) |
| Fernseher wird nicht gefunden | TV und Display im selben Netz, TV eingeschaltet, DLNA/Medienfreigabe aktiv → erneut *Fernseher suchen* |
| Absturz analysieren | Im Webinterface *LOG* aktivieren – nach einem Absturz wird das letzte Log in `/crash.log` gesichert |

---

## 📝 Versionen

Siehe [CHANGELOG.md](CHANGELOG.md).

- **2.0.0** (29.10.2026) – 4K-TV per DLNA, Touch-Leiste & Zoom, Datei-Manager für SD und Server, Bilder vorbereiten im Browser, unscharfer Hintergrund, Sprachauswahl am Display, Werksreset, gegliederte Konfiguration mit Erklärungen
- **1.x** – Slideshow von Server/SD, Webinterface, OTA, 3 Sprachen

---

## ☕ Unterstützen

<!-- sunton-dev:coffee:start -->
Wenn dir das Projekt gefällt, freue ich mich über einen Kaffee! 😊

<a href="https://buymeacoffee.com/jeng37"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-☕-FFDD00?style=for-the-badge&logo=buymeacoffee&logoColor=black" alt="Buy Me a Coffee"></a>
<!-- sunton-dev:coffee:end -->

---

<div align="center">

© 2026 Girst Patrick (jeng37)

</div>
