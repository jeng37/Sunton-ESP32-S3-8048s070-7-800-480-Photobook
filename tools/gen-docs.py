#!/usr/bin/env python3
"""Aktualisiert README.md (EN) + README.de.md (DE) des Sunton-Photobooks.
Updates README.md (EN) + README.de.md (DE) of the Sunton Photobook.

Aufruf / usage:  gen-docs.py <dev-ordner> <user/repo>
Buy-Me-a-Coffee-Name kommt aus der Umgebung (COFFEE), wie bei label-dev.

Ersetzt nur die markierten Bloecke – der restliche Text der READMEs wird
direkt in den Dateien gepflegt:
  <!-- label-dev:badges:start -->   … end     Zaehler, Downloads, Version, Kaffee
  <!-- sunton-dev:download:start --> … end    Download-Hinweis mit aktueller Version
  <!-- gallery:start -->            … end     alle Bilder aus docs/bilder/
  <!-- sunton-dev:coffee:start -->  … end     Kaffee-Button unten
Ausserdem: .github/FUNDING.yml (♥ Sponsor-Button).
"""
import os, re, sys, urllib.parse

work, slug = sys.argv[1:3]
COFFEE = os.environ.get("COFFEE", "").strip() or "jeng37"
INO = os.path.join(work, "src", "Sunton_Nonblocking_Photobook", "Sunton_Nonblocking_Photobook.ino")
src = open(INO, encoding="utf-8").read()
VER = re.search(r'#define\s+FW_VERSION\s+"([^"]+)"', src).group(1)
DATE = re.search(r'#define\s+FW_DATE\s+"([^"]+)"', src).group(1)
ASSET = f"Sunton_Photobook_v{VER}.zip"
REL = f"https://github.com/{slug}/releases"

# Zaehler-Schluessel genau wie label-dev / all-repos.py -> Zaehlerstand bleibt erhalten
COUNTER_KEY = re.sub(r"[^a-z0-9-]", "-", slug.lower().replace("/", "-"))[:39]
COFFEE_URL = f"https://buymeacoffee.com/{COFFEE}"

IMG_DIR = "docs/bilder"
IMG_EXT = (".jpg", ".jpeg", ".png", ".gif", ".webp")
COLS = 3

T = {
    "README.md": dict(
        views="views", ver="version", dl="downloads",
        download=(f"**Download:** [`{ASSET}`]({REL}/latest) from the **[Releases]({REL})** page "
                  f"(firmware **v{VER}** from {DATE} + PC tools) and unzip it – or clone this repository."),
        empty=f"<i>📸 No pictures yet – put .jpg / .png files into <a href=\"{IMG_DIR}/\">{IMG_DIR}/</a>, they appear here automatically.</i>",
        coffee="If you like the project, I'd be happy about a coffee! 😊",
    ),
    "README.de.md": dict(
        views="Aufrufe", ver="Version", dl="Downloads",
        download=(f"**Download:** [`{ASSET}`]({REL}/latest) auf der Seite **[Releases]({REL})** "
                  f"(Firmware **v{VER}** vom {DATE} + PC-Werkzeuge) herunterladen und entpacken – oder dieses Repository klonen."),
        empty=f"<i>📸 Noch keine Bilder – einfach .jpg / .png in den Ordner <a href=\"{IMG_DIR}/\">{IMG_DIR}/</a> legen, sie erscheinen hier automatisch.</i>",
        coffee="Wenn dir das Projekt gefällt, freue ich mich über einen Kaffee! 😊",
    ),
}


def badges(t):
    return ("<p>\n"
            f'  <img alt="views" src="https://komarev.com/ghpvc/?username={COUNTER_KEY}&label={t["views"]}&color=0e75b6&style=flat">\n'
            f'  <a href="{REL}"><img alt="downloads" src="https://img.shields.io/github/downloads/{slug}/total?label={t["dl"]}&color=2ea44f"></a>\n'
            f'  <a href="{COFFEE_URL}"><img alt="Buy Me a Coffee" src="https://img.shields.io/badge/Buy%20me%20a%20coffee-FFDD00?style=flat&logo=buymeacoffee&logoColor=black"></a>\n'
            f'  <a href="{REL}/latest"><img alt="version" src="https://img.shields.io/badge/{t["ver"]}-{VER}-blue?style=flat"></a>\n'
            '  <img alt="Platform" src="https://img.shields.io/badge/ESP32--S3-Arduino-00979D?style=flat&logo=arduino&logoColor=white">\n'
            '  <img alt="UI languages" src="https://img.shields.io/badge/UI-DE%20%7C%20EN%20%7C%20FR-success?style=flat">\n'
            "</p>")


def caption(fn):
    name = re.sub(r"^\d+[_\-. ]+", "", os.path.splitext(fn)[0])
    return re.sub(r"[_\-]+", " ", name).strip() or fn


def gallery(t):
    """Alle Bilder aus docs/bilder/ – steht GANZ OBEN im README, vor der Doku.
    1 Bild = groß, 2 Bilder = nebeneinander, ab 3 Bildern = Raster mit 3 Spalten."""
    d = os.path.join(work, IMG_DIR)
    files = sorted(f for f in os.listdir(d) if f.lower().endswith(IMG_EXT)) if os.path.isdir(d) else []
    if not files:
        return '<p align="center">' + t["empty"] + "</p>"
    cols = min(COLS, len(files))
    width = {1: 820, 2: 420, 3: 280}[cols]
    rows = []
    for i in range(0, len(files), cols):
        cells = []
        for f in files[i:i + cols]:
            url = IMG_DIR + "/" + urllib.parse.quote(f)
            cap = caption(f)
            cells.append(f'    <td align="center" width="{100 // cols}%"><a href="{url}"><img src="{url}" alt="{cap}" width="{width}"></a><br><sub>{cap}</sub></td>')
        rows.append("  <tr>\n" + "\n".join(cells) + "\n  </tr>")
    return '<div align="center">\n<table>\n' + "\n".join(rows) + "\n</table>\n</div>"


def coffee(t):
    return (f'{t["coffee"]}\n\n<a href="{COFFEE_URL}"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-☕-FFDD00'
            f'?style=for-the-badge&logo=buymeacoffee&logoColor=black" alt="Buy Me a Coffee"></a>')


def put(text, start, end, body, fn):
    if start not in text or end not in text:
        sys.exit(f"Markierung {start} fehlt in {fn}")
    return re.sub(re.escape(start) + r".*?" + re.escape(end),
                  lambda m: f"{start}\n{body}\n{end}", text, flags=re.S)


for fn, t in T.items():
    p = os.path.join(work, fn)
    old = open(p, encoding="utf-8").read()
    new = put(old, "<!-- label-dev:badges:start -->", "<!-- label-dev:badges:end -->", badges(t), fn)
    new = put(new, "<!-- sunton-dev:download:start -->", "<!-- sunton-dev:download:end -->", t["download"], fn)
    new = put(new, "<!-- gallery:start -->", "<!-- gallery:end -->", gallery(t), fn)
    new = put(new, "<!-- sunton-dev:coffee:start -->", "<!-- sunton-dev:coffee:end -->", coffee(t), fn)
    if new != old:
        open(p, "w", encoding="utf-8").write(new)

fund = os.path.join(work, ".github", "FUNDING.yml")
os.makedirs(os.path.dirname(fund), exist_ok=True)
open(fund, "w").write(f"buy_me_a_coffee: {COFFEE}\n")
n = len([f for f in os.listdir(os.path.join(work, IMG_DIR)) if f.lower().endswith(IMG_EXT)]) if os.path.isdir(os.path.join(work, IMG_DIR)) else 0
print(f"    README.md + README.de.md: v{VER}, {n} Bild(er) in der Galerie")
