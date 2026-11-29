<div align="center">

# 🖼️ Sunton ESP32-S3 7" Photobook – Slideshow Pro

**WiFi photo frame for the Sunton ESP32-8048S070 / 8048S070C (800 × 480)**
Images from your server or SD card · web interface · touch & zoom · 4K slideshow on your TV via DLNA

**🇬🇧 English** · [🇩🇪 Deutsch](README.de.md)

<!-- label-dev:badges:start -->
<p>
  <img alt="views" src="https://komarev.com/ghpvc/?username=jeng37-sunton-esp32-s3-8048s070-7-800-4&label=views&color=0e75b6&style=flat">
  <a href="https://github.com/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/releases"><img alt="downloads" src="https://img.shields.io/github/downloads/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/total?label=downloads&color=2ea44f"></a>
  <a href="https://buymeacoffee.com/jeng37"><img alt="Buy Me a Coffee" src="https://img.shields.io/badge/Buy%20me%20a%20coffee-FFDD00?style=flat&logo=buymeacoffee&logoColor=black"></a>
  <a href="https://github.com/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/releases/latest"><img alt="version" src="https://img.shields.io/badge/version-2.0.0-blue?style=flat"></a>
  <img alt="Platform" src="https://img.shields.io/badge/ESP32--S3-Arduino-00979D?style=flat&logo=arduino&logoColor=white">
  <img alt="UI languages" src="https://img.shields.io/badge/UI-DE%20%7C%20EN%20%7C%20FR-success?style=flat">
</p>
<!-- label-dev:badges:end -->

</div>

<!-- gallery:start -->
<div align="center">
<table>
  <tr>
    <td align="center" width="100%"><a href="docs/bilder/01_Webinterface.png"><img src="docs/bilder/01_Webinterface.png" alt="Webinterface" width="820"></a><br><sub>Webinterface</sub></td>
  </tr>
</table>
</div>
<!-- gallery:end -->

---

## 📑 Contents

- [Features](#-features)
- [Hardware](#-hardware)
- [Repository layout](#-repository-layout)
- [Installation (Arduino IDE)](#-installation-arduino-ide)
- [First setup](#-first-setup)
- [Image source: server or SD card](#-image-source-server-or-sd-card)
- [Web interface](#-web-interface)
- [Using the display](#-using-the-display)
- [TV slideshow (DLNA)](#-tv-slideshow-dlna)
- [PC tools](#-pc-tools)
- [Home Assistant](#-home-assistant)
- [Configuration (`config.txt`)](#-configuration-configtxt)
- [Troubleshooting](#-troubleshooting)
- [Changelog](#-changelog)
- [Support](#-support)

---

## ✨ Features

| | |
|---|---|
| 🖼️ **Slideshow** | JPEGs from an HTTP server **or** the SD card, switchable in the setup |
| 🎨 **Smart display** | Whole image + blurred background (default), crop, or black border · EXIF rotation · small images are upscaled |
| 👆 **Touch** | Tap to pause, toolbar `< · Zoom− · Zoom+ · TV · >`, zoom 1× / 1.5× / 2× / 3×, pan with your finger |
| 📺 **4K on the TV** | Shows the same picture in sync on your TV via DLNA (e.g. LG webOS) – 3840 × 2160 |
| 🌐 **Web interface** | Control, structured setup with an explanation for every field, file manager, log, OTA update |
| 🛠️ **Prepare images in the browser** | Resize to display size + 4K version for the TV, upload straight to SD or server, or download as ZIP |
| 🗂️ **File manager** | SD card and server – display and TV image always handled as a pair |
| 🌍 **3 languages** | Deutsch / English / Français – selectable on the display (touch or BOOT button) or in the browser |
| 📶 **Setup AP + captive portal** | Own Wi-Fi `ESP32-Slideshow-Setup` for first setup and as fallback |
| 🧨 **Factory reset** | Formats SD, clears the server folder, resets all settings (with safety prompt) |
| ⚡ **Stable** | Dual-core, non-blocking, images rendered off-screen, anti-flicker bounce buffer, crash log |

---

## 🔧 Hardware

- **Sunton ESP32-8048S070** (7", 800 × 480, ESP32-S3, 16 MB flash, 8 MB OPI PSRAM)
- **ESP32-8048S070C** – the same with capacitive touch (GT911). Without touch everything works via web interface and BOOT button.
- optional: **microSD card** (FAT32) – pins: CS 10 · MOSI 11 · SCK 12 · MISO 13
- optional: a **DLNA-capable TV** (tested with LG webOS)

---

## 📁 Repository layout

```
├── README.md / README.de.md         Documentation (EN / DE)
├── CHANGELOG.md
├── docs/bilder/                    photos → gallery in the README (automatic)
├── tools/                          sunton-dev (upload / release), gen-docs.py, privat-filter.py
└── src/
    ├── Sunton_Nonblocking_Photobook/      ← Arduino sketch (open this folder)
    │   ├── Sunton_Nonblocking_Photobook.ino   main program (display, Wi-Fi, SD, slideshow, touch)
    │   ├── ImagePipeline.h        JPEG → finished display image (EXIF, scaling, blur)
    │   ├── WebUI_and_Config_Block.h   web interface, setup, file manager, OTA, reset
    │   ├── PrepTool.h             "Prepare images" in the browser
    │   ├── Dlna.h                 images on the TV via DLNA
    │   ├── PcTools.h              PC tools for download via the web interface
    │   ├── Lang.h                 texts DE / EN / FR
    │   └── partitions.csv         2 × 3 MB app (OTA) + FFat
    └── PC-Tools/
        ├── ESP32_Bildtool.cmd     image tool Windows (double-click)
        ├── esp32_bildtool.py      image tool Linux / macOS (Python 3 + Tk + Pillow)
        ├── Bildserver.cmd         image server Windows (double-click)
        ├── bildserver.py          image server Linux / Windows / macOS (Python 3)
        ├── bildserver_installieren.sh   image server as systemd service (next to Apache)
        └── HomeAssistant_TV.yaml  Home Assistant buttons for the TV mode
```

---

## 🚀 Installation (Arduino IDE)

<!-- sunton-dev:download:start -->
**Download:** [`Sunton_Photobook_v2.0.0.zip`](https://github.com/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/releases/latest) from the **[Releases](https://github.com/jeng37/Sunton-ESP32-S3-8048s070-7-800-480-Photobook/releases)** page (firmware **v2.0.0** from 2026-10-29 + PC tools) and unzip it – or clone this repository.
<!-- sunton-dev:download:end -->

### 1. Libraries & core

| Component | Tested version |
|---|---|
| ESP32 Arduino Core (Espressif) | **3.3.2** |
| GFX Library for Arduino (`Arduino_GFX_Library`) | **1.6.9** |
| JPEGDEC | **1.8.4** |

`WiFi`, `WebServer`, `HTTPClient`, `DNSServer`, `FFat`, `SD`, `Update`, `ArduinoOTA`, `ESPmDNS` come with the ESP32 core.

### 2. Board settings

| Setting | Value |
|---|---|
| Board | **ESP32S3 Dev Module** |
| PSRAM | **OPI PSRAM** (required!) |
| Flash Size | **16MB (128Mb)**, QIO 80 MHz |
| USB CDC On Boot | Disabled |
| Partition Scheme | **Custom** (`partitions.csv` in the sketch folder) |

### 3. Flash

1. Open `src/Sunton_Nonblocking_Photobook/Sunton_Nonblocking_Photobook.ino` (all `.h` files and `partitions.csv` must stay in that folder).
2. Select the port → **Upload**.
3. Later updates can be done **over the air**: web interface → OTA update (user `admin`, password `ChangeMe-OTA`) with the `.bin` from *Sketch → Export compiled binary*.
   > 🔒 Please set your own OTA password before flashing: `OTA_PASS` near the top of `Sunton_Nonblocking_Photobook.ino`.

---

## 🏁 First setup

Also applies after **🧨 Erase all**.

1. **Choose the language on the display** – tap it, or without touch: **BOOT button** short = next, hold 1 s = OK. (Alternatively later in the browser.)
2. Connect your phone / PC to the Wi-Fi **`ESP32-Slideshow-Setup`**, password **`12345678`**.
3. The setup page opens automatically (captive portal), otherwise open **http://192.168.4.1**.
4. Enter **Wi-Fi** and **image source** → save → the device restarts and connects.

> If the Wi-Fi connection fails later, the same setup AP starts as a fallback. Without a client it retries Wi-Fi / restarts after 5 minutes.

---

## 📂 Image source: server or SD card

Same folder structure on the server and the SD card (`HOST_PATH` empty = root folder):

```
/[HOST_PATH/]1.jpg, 2.jpg, 3.jpg …        display images (800 × 480)
/[HOST_PATH/]tv/1.jpg, 2.jpg, 3.jpg …     4K images for the TV (3840 × 2160)
```

- Images are numbered consecutively (`1.jpg`, `2.jpg` …), max. 4 MB per file.
- **Baseline JPEGs** only – progressive JPEGs are skipped. The PC tools and the browser tool create the right format automatically.
- The image count is re-checked automatically after each pass (and every 30 s if no images were found).
- **Display mode** (`FILL_MODE`): `2` = whole image + blurred background (default) · `1` = crop to fill · `0` = black border.
- **Blur** (`BLUR_LEVEL`): `1` light · `2` medium · `3` strong.

**Server:** any web server (Apache, nginx …) works for display only. To upload, delete and *Erase all* from the web interface, use the included **image server** ([PC tools](#-pc-tools)).

---

## 🌐 Web interface

Open `http://<display-IP>/` in your browser:

| Page | Function |
|---|---|
| `/` | Slideshow control (Back / Start / Stop / Next), interval, 180° rotation, 📺 TV, 🧨 Erase all, live log, OTA update |
| `/setup` | Configuration in sections: Language · Wi-Fi · Images (source, server, folder) · Display (interval, rotation, mode, blur) · Device & network – every field explained (hover / tap ⓘ) |
| `/prep` | **Prepare images:** resize in the browser to 800 × 480 + 4K version for the TV, upload to SD or server, or download as ZIP · download PC tools |
| `/files` | SD file manager (only with card) – upload, delete, create folders, format, copy from server |
| `/srvfiles` | Server file manager – display and TV images as pairs |
| `/edit` | Edit `config.txt` directly |
| `/update` | OTA firmware update (`admin` / `ChangeMe-OTA`) |
| `/tv/start` · `/tv/stop` · `/tv/scan` · `/tv/state` | TV control (also for Home Assistant) |

---

## 👆 Using the display

| Action | Result |
|---|---|
| Tap the screen | Slideshow pauses, toolbar appears: `<` · `Zoom−` · `Zoom+` · `TV` · `> NEXT` |
| Zoom | 1× / 1.5× / 2× / 3× – drag the section with your finger |
| Tap inside the image | Toolbar off / on |
| **NEXT** | Slideshow continues (also automatically after 5 min without touch) |
| **BOOT button 1 s** | TV mode on / off |

---

## 📺 TV slideshow (DLNA)

1. Web interface → **📺 TV** → **Search for TVs** → select your TV.
2. **Show on TV** – the TV shows the same image **in sync in 4K** (from the `tv/` folder).
3. The TV mode ends **automatically** when you choose something else on the TV (Netflix …) or switch it off, and it is always off after a restart.

---

## 💻 PC tools

All tools can also be downloaded directly from the display's web interface (`/prep`).

### Image tool – prepare photos
Analyses (size, format, progressive, EXIF, colour depth), converts to exactly **800 × 480** baseline JPEG without EXIF (PNG → JPG, transparency → black), renames to `1.jpg, 2.jpg …` and optionally creates the **4K version** in `tv/`.

| System | Start |
|---|---|
| Windows | Double-click `ESP32_Bildtool.cmd` (no installation – PowerShell + .NET) |
| Linux / macOS | `sudo apt install python3-tk python3-pil` → `python3 esp32_bildtool.py [folder]` |

### Image server – deliver & receive images
Serves images like any web server **and** accepts uploads from the web interface ("Prepare images", file manager, *Erase all*). Python standard library only.

| System | Start |
|---|---|
| Windows | Double-click `Bildserver.cmd` (folder of the file = root, port 8080). Other folder: drag & drop it onto the file. Allow *private networks* in the firewall. |
| Linux / macOS / Windows | `python3 bildserver.py [folder] [--port 8080] [--readonly]` |
| As a service (next to Apache) | `sudo bash bildserver_installieren.sh [folder]` → port **8099**, starts at boot · remove: `--entfernen` |

> ⚠️ Anyone in your home network can write/delete `.jpg` files in the image folder via the web interface. Use `--readonly` to disable that.

---

## 🏠 Home Assistant

`src/PC-Tools/HomeAssistant_TV.yaml` contains ready-made `rest_command`s, scripts and a dashboard card (*Slideshow on TV* / *TV free*). Just replace the IP with your display's IP.

> Tip: do **not** start the TV slideshow automatically when the TV turns on – otherwise it pushes in front of Netflix & Co. Use a dashboard button instead.

---

## 🧾 Configuration (`config.txt`)

Stored in the internal FFat partition, created with defaults on first start. Normally you use `/setup`; experts can use `/edit`.

```cpp
// ####### config start #######
String WIFI_SSID = "";              // your Wi-Fi (2.4 GHz)
String WIFI_PASSWORD = "";
String HOST_IP = "192.168.1.100";   // image server IP
int HOST_PORT = 8080;               // image server port
String HOST_PATH = "";              // subfolder on server/SD ("" = root)
int MAX_IMAGES = 50;                // max. number of images
int SLIDE_INTERVAL = 10;            // seconds per image
int ROTATION = 0;                   // 0 = normal, 2 = upside down (180°)
String DEVICE_NAME = "ESP32-Slideshow_1";  // hostname (mDNS / OTA)
String LOCAL_IP = "";  // static IP – leave all three "" for DHCP
String GATEWAY = "";
String SUBNET = "255.255.255.0";
int DEBUG_LOG = 0;                  // 1 = detailed log (RAM only)
String IMAGE_SOURCE = "server";     // "server" or "sd"
int LCD_BOUNCE = 1;                 // anti-flicker bounce buffer (0 = off)
String LANGUAGE = "";               // "de" / "en" / "fr" ("" = ask on display)
int FILL_MODE = 2;                  // 2 = blur background, 1 = crop, 0 = black border
int BLUR_LEVEL = 2;                 // 1 light, 2 medium, 3 strong
String TV_NAME = "";                // selected TV (set via web interface)
String TV_URL = "";
int TV_ACTIVE = 0;
// ####### config end #######
```

---

## 🩺 Troubleshooting

| Problem | Solution |
|---|---|
| Image is skipped / display hangs | Image is a **progressive JPEG** or > 4 MB → convert with the image tool or `/prep` |
| Boot loop / black screen | **PSRAM = OPI PSRAM** and **Partition Scheme = Custom** set? |
| No Wi-Fi | Only **2.4 GHz** is supported. Check SSID/password in the setup AP |
| Display flickers | Keep `LCD_BOUNCE = 1`; disable detailed log |
| Upload / delete on server fails | Use the included **image server** (Apache alone can only deliver images) |
| TV not found | TV and display in the same network, TV switched on, DLNA/media sharing enabled → *Search for TVs* again |
| Crash analysis | Activate *LOG* in the web interface – after a crash the last log is saved to `/crash.log` |

---

## 📝 Changelog

See [CHANGELOG.md](CHANGELOG.md).

- **2.0.0** (2026-10-29) – 4K TV via DLNA, touch toolbar & zoom, file manager for SD and server, prepare images in the browser, blurred background, language selection on the display, factory reset, structured setup with explanations
- **1.x** – slideshow from server/SD, web interface, OTA, 3 languages

---

## ☕ Support

<!-- sunton-dev:coffee:start -->
If you like the project, I'd be happy about a coffee! 😊

<a href="https://buymeacoffee.com/jeng37"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-☕-FFDD00?style=for-the-badge&logo=buymeacoffee&logoColor=black" alt="Buy Me a Coffee"></a>
<!-- sunton-dev:coffee:end -->

---

<div align="center">

© 2026 Girst Patrick (jeng37)

</div>
