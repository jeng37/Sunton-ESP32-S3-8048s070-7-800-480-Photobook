#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32 Bildserver  –  für die Sunton-Slideshow (ESP32-8048S070)
==================================================================
Ersetzt den bisherigen einfachen Bilder-Server und kann zusätzlich
Bilder vom Webinterface des Displays annehmen („Bilder vorbereiten“).

  • liefert Bilder wie bisher:   http://PC-IP:8080/[Pfad/]1.jpg, 2.jpg …
  • nimmt fertige Bilder an:     POST /api/upload?dir=/pfad&name=12.jpg
  • listet / löscht / legt an:   /api/list, /api/delete, /api/mkdir
  • „Alles löschen“:             /api/clear?dir=/pfad  (alle .jpg/.png im Ordner)
  • nur Python-Standardbibliothek, läuft unter Linux, Windows und macOS

Start:
    python3 bildserver.py                     -> Ordner des Skripts, Port 8080
    python3 bildserver.py /pfad/zum/ordner    -> anderer Bildordner
    python3 bildserver.py /pfad --port 8090   -> anderer Port

Der Ordner ist das HAUPTVERZEICHNIS des Servers. Steht im Display-Setup
unter „Pfad“ z. B. „bilder“, liegen die Bilder in <Ordner>/bilder/.

Hinweis: Jeder im Heimnetz kann über das Webinterface Bilder (nur .jpg)
in diesen Ordner schreiben und löschen. Mit --readonly ist das aus.
"""

import argparse
import json
import os
import re
import socket
import sys
import time
import urllib.parse
from functools import partial
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler

APP = "esp32-bildserver"
VERSION = 1
MAX_UPLOAD = 20 * 1024 * 1024
NAME_OK = re.compile(r"^[A-Za-z0-9_\-]+\.jpg$", re.I)
DEL_OK = re.compile(r"\.(jpe?g|png)$", re.I)


def safe_path(root, rel):
    """Pfad aus der Anfrage -> absoluter Pfad innerhalb von root (sonst None)."""
    rel = (rel or "").replace("\\", "/").strip("/")
    if any(p in ("..",) for p in rel.split("/")) or ":" in rel:
        return None
    full = os.path.realpath(os.path.join(root, *[p for p in rel.split("/") if p]))
    if full != root and not full.startswith(root + os.sep):
        return None
    return full


class Handler(SimpleHTTPRequestHandler):
    server_version = "ESP32-Bildserver/1"
    root = "."
    readonly = False

    # ---------- gemeinsame Header (CORS: Webinterface liegt auf der Display-IP) ----------
    def end_headers(self):
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, HEAD, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.send_header("Access-Control-Allow-Private-Network", "true")
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

    def log_message(self, fmt, *args):
        sys.stdout.write("[%s] %s  %s\n" % (time.strftime("%H:%M:%S"), self.client_address[0], fmt % args))
        sys.stdout.flush()

    def list_directory(self, path):          # keine Verzeichnisanzeige
        self.send_error(404)
        return None

    def reply(self, code, body, ctype="text/plain; charset=utf-8"):
        data = body.encode("utf-8") if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(data)

    def reply_json(self, obj):
        self.reply(200, json.dumps(obj, ensure_ascii=False), "application/json; charset=utf-8")

    # ---------- Anfragen ----------
    def do_OPTIONS(self):
        self.send_response(204)
        self.send_header("Content-Length", "0")
        self.end_headers()

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        if u.path.startswith("/api/"):
            return self.api_get(u.path, dict(urllib.parse.parse_qsl(u.query)))
        return super().do_GET()

    def do_POST(self):
        u = urllib.parse.urlparse(self.path)
        q = dict(urllib.parse.parse_qsl(u.query))
        length = int(self.headers.get("Content-Length") or 0)
        if length > MAX_UPLOAD:
            return self.reply(413, "Datei zu groß")
        body = self.rfile.read(length) if length else b""
        if self.readonly:
            return self.reply(403, "Server ist schreibgeschützt (--readonly)")
        if u.path == "/api/upload":
            return self.api_upload(q, body)
        if u.path == "/api/delete":
            return self.api_delete(q)
        if u.path == "/api/mkdir":
            return self.api_mkdir(q)
        if u.path == "/api/clear":
            return self.api_clear(q)
        self.reply(404, "Unbekannt")

    # ---------- API ----------
    def api_get(self, path, q):
        if path == "/api/info":
            return self.reply_json({"app": APP, "version": VERSION, "readonly": self.readonly,
                                    "root": os.path.basename(self.root) or self.root})
        if path == "/api/list":
            d = safe_path(self.root, q.get("dir", "/"))
            if not d or not os.path.isdir(d):
                return self.reply_json({"error": "Ordner nicht gefunden", "entries": []})
            entries = []
            for n in sorted(os.listdir(d)):
                p = os.path.join(d, n)
                try:
                    entries.append({"n": n, "d": 1 if os.path.isdir(p) else 0,
                                    "s": 0 if os.path.isdir(p) else os.path.getsize(p)})
                except OSError:
                    pass
            return self.reply_json({"dir": q.get("dir", "/"), "entries": entries})
        self.reply(404, "Unbekannt")

    def api_upload(self, q, body):
        name = q.get("name", "")
        d = safe_path(self.root, q.get("dir", "/"))
        if not d or not NAME_OK.match(name):
            return self.reply(400, "Ungültiger Name")
        if len(body) < 100 or body[:2] != b"\xff\xd8":
            return self.reply(400, "Keine JPG-Datei")
        try:
            os.makedirs(d, exist_ok=True)
            tmp = os.path.join(d, ".upload_" + name)
            with open(tmp, "wb") as f:
                f.write(body)
            os.replace(tmp, os.path.join(d, name))
        except OSError as e:
            return self.reply(500, "Schreibfehler: %s" % e)
        self.reply(200, "OK")

    def api_delete(self, q):
        p = safe_path(self.root, q.get("path", ""))
        if not p or p == self.root or not DEL_OK.search(p) or not os.path.isfile(p):
            return self.reply(200, "Nicht gefunden")
        try:
            os.remove(p)
        except OSError as e:
            return self.reply(500, "Fehler: %s" % e)
        self.reply(200, "OK")

    def api_clear(self, q):
        """Alle Bilder (.jpg/.jpeg/.png) im Ordner loeschen – Unterordner und andere Dateien bleiben."""
        d = safe_path(self.root, q.get("dir", "/"))
        if not d or not os.path.isdir(d):
            return self.reply(200, "OK 0")
        n = 0
        for name in os.listdir(d):
            p = os.path.join(d, name)
            if os.path.isfile(p) and DEL_OK.search(name):
                try:
                    os.remove(p)
                    n += 1
                except OSError:
                    pass
        self.log_message("ALLES LÖSCHEN: %d Bilder in %s gelöscht", n, q.get("dir", "/"))
        self.reply(200, "OK %d" % n)

    def api_mkdir(self, q):
        p = safe_path(self.root, q.get("path", ""))
        if not p or p == self.root:
            return self.reply(400, "Ungültiger Ordner")
        try:
            os.makedirs(p, exist_ok=True)
        except OSError as e:
            return self.reply(500, "Fehler: %s" % e)
        self.reply(200, "OK")


def local_ips():
    ips = set()
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("10.255.255.255", 1))
        ips.add(s.getsockname()[0])
        s.close()
    except OSError:
        pass
    try:
        for i in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
            ips.add(i[4][0])
    except OSError:
        pass
    return sorted(ip for ip in ips if not ip.startswith("127."))


def main():
    here = os.path.dirname(os.path.abspath(sys.executable if getattr(sys, "frozen", False) else __file__))
    ap = argparse.ArgumentParser(description="ESP32 Bildserver (liefert Bilder + nimmt Uploads an)")
    ap.add_argument("ordner", nargs="?", default=here, help="Hauptverzeichnis (Standard: Ordner des Skripts)")
    ap.add_argument("--port", type=int, default=8080, help="Port (Standard 8080)")
    ap.add_argument("--readonly", action="store_true", help="keine Uploads/Löschen erlauben")
    a = ap.parse_args()

    root = os.path.realpath(a.ordner)
    if not os.path.isdir(root):
        sys.exit("Ordner nicht gefunden: %s" % root)
    Handler.root = root
    Handler.readonly = a.readonly
    try:
        srv = ThreadingHTTPServer(("0.0.0.0", a.port), partial(Handler, directory=root))
    except OSError as e:
        sys.exit("Port %d nicht verfügbar (%s). Läuft schon ein anderer Server?" % (a.port, e))

    print("=" * 62)
    print(" ESP32 Bildserver  –  Strg+C beendet")
    print("=" * 62)
    print(" Ordner : %s" % root)
    print(" Port   : %d%s" % (a.port, "   (schreibgeschützt)" if a.readonly else ""))
    for ip in local_ips() or ["<PC-IP>"]:
        print(" Im Display-Setup eintragen:  Server-IP %s  Port %d" % (ip, a.port))
    print("-" * 62)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        print("\nBeendet.")


if __name__ == "__main__":
    main()
