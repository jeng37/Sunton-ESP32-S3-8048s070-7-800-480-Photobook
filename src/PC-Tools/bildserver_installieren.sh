#!/bin/bash
# ============================================================
# ESP32 Bildserver als Dienst einrichten (Ubuntu / Debian)
# ------------------------------------------------------------
# Läuft NEBEN Apache: Apache liefert weiter die Bilder (Port 80),
# der Bildserver nimmt auf Port 8099 Uploads vom Display-
# Webinterface an ("Bilder vorbereiten", 4K-TV-Ordner, Alles löschen)
# – im SELBEN Ordner. Startet automatisch beim Hochfahren.
#
# Aufruf (bildserver.py muss im selben Ordner liegen):
#   sudo bash bildserver_installieren.sh              -> Apache-Ordner automatisch
#   sudo bash bildserver_installieren.sh /pfad/ordner -> anderer Ordner
#   sudo bash bildserver_installieren.sh --entfernen  -> Dienst wieder entfernen
# ============================================================
set -e
PORT=8099                     # 8080 ist oft schon belegt (z. B. von Apache)
DIENST=esp32-bildserver
ZIEL=/opt/esp32-bildserver

if [ "$(id -u)" != "0" ]; then
  echo "Bitte mit sudo starten:  sudo bash $0 $*"
  exit 1
fi

if [ "$1" = "--entfernen" ]; then
  systemctl disable --now "$DIENST" 2>/dev/null || true
  rm -f "/etc/systemd/system/$DIENST.service"
  systemctl daemon-reload
  rm -rf "$ZIEL"
  echo "✅ Dienst $DIENST entfernt. Apache und deine Bilder sind unverändert."
  exit 0
fi

HIER="$(cd "$(dirname "$0")" && pwd)"
if [ ! -f "$HIER/bildserver.py" ]; then
  echo "❌ bildserver.py nicht gefunden – bitte in denselben Ordner wie dieses Skript legen."
  exit 1
fi

# ---- Bildordner bestimmen ----
if [ -n "$1" ]; then
  ORDNER="$1"
else
  # Ordner der aktiven Apache-Seite auf Port 8080 bzw. 80 (dort holt das Display die Bilder),
  # erst danach der allgemeine Standardordner
  ORDNER=""
  for P in 8080 80; do
    CONF="$(apache2ctl -S 2>/dev/null | sed -n "s/^\*:$P .*(\(.*\):[0-9]*)$/\1/p" | head -1)"
    if [ -n "$CONF" ] && [ -f "$CONF" ]; then
      ORDNER="$(sed -n 's/^[[:space:]]*DocumentRoot[[:space:]]\+"\?\([^"]*\)"\?[[:space:]]*$/\1/p' "$CONF" | head -1)"
      [ -n "$ORDNER" ] && [ -d "$ORDNER" ] && break
      ORDNER=""
    fi
  done
  [ -z "$ORDNER" ] && ORDNER="$(apache2ctl -S 2>/dev/null | sed -n 's/^Main DocumentRoot: "\(.*\)"$/\1/p' | head -1)"
  [ -z "$ORDNER" ] && ORDNER=/var/www/html
fi
ORDNER="$(realpath -m "$ORDNER")"
if [ ! -d "$ORDNER" ]; then
  echo "❌ Ordner $ORDNER existiert nicht."
  echo "   Ordner angeben:  sudo bash $0 /pfad/zum/bildordner"
  exit 1
fi

# Dienst läuft als Besitzer des Ordners -> neue Bilder gehören demselben Benutzer
BENUTZER="$(stat -c %U "$ORDNER")"
echo "Bildordner : $ORDNER"
echo "Benutzer   : $BENUTZER"
echo "Port       : $PORT"

if ss -ltn 2>/dev/null | grep -q ":$PORT "; then
  if ! systemctl is-active --quiet "$DIENST"; then
    echo "⚠️  Port $PORT ist schon belegt (anderes Programm). Bitte freimachen oder Skript anpassen."
    exit 1
  fi
fi

# ---- installieren ----
mkdir -p "$ZIEL"
cp "$HIER/bildserver.py" "$ZIEL/bildserver.py"
chmod 755 "$ZIEL/bildserver.py"

cat > "/etc/systemd/system/$DIENST.service" <<EOF
[Unit]
Description=ESP32 Bildserver (Uploads fuer die Sunton-Slideshow, Port $PORT)
After=network-online.target
Wants=network-online.target

[Service]
User=$BENUTZER
ExecStart=/usr/bin/python3 $ZIEL/bildserver.py "$ORDNER" --port $PORT
Restart=on-failure
RestartSec=5

[Install]
WantedBy=multi-user.target
EOF

systemctl daemon-reload
systemctl enable --now "$DIENST"
systemctl restart "$DIENST"

# Firewall (nur falls ufw aktiv ist)
if command -v ufw >/dev/null && ufw status 2>/dev/null | grep -q "Status: active"; then
  ufw allow $PORT/tcp >/dev/null && echo "Firewall   : Port $PORT freigegeben"
fi

sleep 1
if curl -fs "http://127.0.0.1:$PORT/api/info" >/dev/null 2>&1 || python3 -c "import urllib.request;urllib.request.urlopen('http://127.0.0.1:$PORT/api/info',timeout=3)" 2>/dev/null; then
  echo ""
  echo "✅ Bildserver läuft und startet ab jetzt automatisch."
  echo "   Im Display-Setup NICHTS ändern (Server-IP + Port 80 bleiben)."
  echo "   'Bilder vorbereiten' findet den Bildserver auf Port $PORT von selbst."
  echo ""
  echo "   Status:   systemctl status $DIENST"
  echo "   Log:      journalctl -u $DIENST -f"
  echo "   Entfernen: sudo bash $0 --entfernen"
else
  echo "❌ Bildserver antwortet nicht. Log ansehen:  journalctl -u $DIENST -n 30"
  exit 1
fi
