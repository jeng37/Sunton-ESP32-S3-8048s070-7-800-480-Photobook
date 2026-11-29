#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32 Bild-Tool  –  für Sunton 7" TFT 800x480 (ESP32-8048S070)
==================================================================
Alles in einer Datei:
  • Analysieren   (Größe, Format, Progressive/Interlace, EXIF-Rotation, Farbtiefe)
  • Aufbereiten   (immer genau 800x480, bildschirmfüllend zugeschnitten, EXIF-Drehung anwenden,
                   Baseline-JPG ohne EXIF, PNG -> JPG, Transparenz -> schwarz)
  • Umbenennen    (fortlaufend 1.jpg, 2.jpg, 3.jpg … – kollisionssicher)
  • Fernseher     (zusätzlich 4K-Version 3840x2160 im Unterordner tv/ –
                   wird vom Display per DLNA an den Fernseher geschickt)

Voraussetzungen (Debian / Ubuntu / Raspberry Pi OS / Mint):
    sudo apt install python3-tk python3-pil
  (alternativ: pip install pillow)

Start:
    python3 esp32_bildtool.py            -> Ordner des Skripts
    python3 esp32_bildtool.py /pfad/ordner
"""

import os
import re
import sys
import queue
import threading
import subprocess
import tkinter as tk
from tkinter import ttk, filedialog, messagebox

try:
    from PIL import Image, ImageOps, ImageFilter, ImageEnhance
except ImportError:
    _r = tk.Tk()
    _r.withdraw()
    messagebox.showerror(
        "Pillow fehlt",
        "Das Python-Modul 'Pillow' ist nicht installiert.\n\n"
        "Installieren mit:\n  sudo apt install python3-pil\n"
        "oder:\n  pip install pillow",
    )
    sys.exit(1)

# ------------------------------------------------------------------
# Einstellungen
# ------------------------------------------------------------------
DISPLAY_W, DISPLAY_H = 800, 480
TV_W, TV_H = 3840, 2160                 # 4K-Version fuer den Fernseher (Unterordner tv/, DLNA)
TV_SUBDIR = "tv"
EXTS = (".jpg", ".jpeg", ".png")
OUT_SUBDIR = "esp32_800x480"
TMP_PREFIX = "__esp32tmp_"
LANCZOS = getattr(Image, "Resampling", Image).LANCZOS

BLURS = {"leicht": 1, "mittel": 2, "stark": 3}   # Hintergrund-Unschaerfe (wie am Display)

MODES = {
    "Ganzes Bild + unscharfer Hintergrund – nichts abgeschnitten (empfohlen)": "blur",
    "Zuschneiden – mittig, füllt das Display": "crop",
    "Ganzes Bild – mit schwarzem Rand": "pad",
}


# ------------------------------------------------------------------
# Bildfunktionen
# ------------------------------------------------------------------
def natural_key(name):
    """Sortiert 2.jpg vor 10.jpg."""
    return [int(t) if t.isdigit() else t.lower() for t in re.split(r"(\d+)", name)]


def list_images(folder):
    try:
        names = os.listdir(folder)
    except OSError:
        return []
    files = [
        n for n in names
        if n.lower().endswith(EXTS)
        and not n.startswith(TMP_PREFIX)
        and os.path.isfile(os.path.join(folder, n))
    ]
    return sorted(files, key=natural_key)


def analyze(path):
    info = {"w": 0, "h": 0, "fmt": "?", "prog": False, "orient": None,
            "mode": "?", "kb": round(os.path.getsize(path) / 1024, 1), "problems": []}
    try:
        with Image.open(path) as im:
            info["w"], info["h"] = im.size
            info["fmt"] = im.format or "?"
            info["prog"] = bool(im.info.get("progressive") or im.info.get("progression"))
            info["mode"] = im.mode
            try:
                info["orient"] = im.getexif().get(0x0112)
            except Exception:
                info["orient"] = None
    except Exception:
        info["problems"].append("nicht lesbar")
        return info

    p = info["problems"]
    if info["w"] > DISPLAY_W or info["h"] > DISPLAY_H:
        p.append("zu groß")
    elif (info["w"], info["h"]) != (DISPLAY_W, DISPLAY_H):
        p.append("nicht bildschirmfüllend")
    if info["fmt"] != "JPEG":
        p.append(info["fmt"])
    if info["prog"]:
        p.append("progressive")
    if info["orient"] not in (None, 1):
        p.append(f"EXIF-Drehung {info['orient']}")
    if info["mode"] not in ("RGB", "L"):
        p.append(f"Farbmodus {info['mode']}")
    return info


def convert_image(src, dst, mode, quality, as_jpeg, W=DISPLAY_W, H=DISPLAY_H, blur=2):
    """Bringt ein Bild auf Display-Größe (oder TV-Größe) und speichert es ESP32-tauglich."""
    with Image.open(src) as im:
        im = ImageOps.exif_transpose(im)          # EXIF-Drehung anwenden

        # Transparenz auf schwarzen Hintergrund legen, sonst RGB
        if im.mode in ("RGBA", "LA") or (im.mode == "P" and "transparency" in im.info):
            im = im.convert("RGBA")
            bg = Image.new("RGB", im.size, (0, 0, 0))
            bg.paste(im, mask=im.getchannel("A"))
            im = bg
        else:
            im = im.convert("RGB")

        if mode == "crop":
            im = ImageOps.fit(im, (W, H), LANCZOS)
        else:
            # immer auf die maximale Groesse bringen (verkleinern UND vergroessern)
            scale = min(W / im.width, H / im.height)
            if scale != 1:
                nw = max(1, round(im.width * scale))
                nh = max(1, round(im.height * scale))
                im = im.resize((nw, nh), LANCZOS)
            if mode in ("pad", "blur"):
                canvas = Image.new("RGB", (W, H), (0, 0, 0))
                if mode == "blur" and (im.width < W or im.height < H):
                    # Hintergrund: dasselbe Bild bildschirmfuellend, weich + abgedunkelt
                    # Staerke: 1 = leicht, 2 = mittel, 3 = stark
                    div = {1: 6, 2: 10, 3: 16}.get(blur, 10)
                    rad = {1: 260, 2: 130, 3: 45}.get(blur, 130)
                    bg = ImageOps.fit(im, (max(1, W // div), max(1, H // div)), LANCZOS)
                    bg = bg.filter(ImageFilter.GaussianBlur(1.5 if blur == 1 else 2.5)).resize((W, H), Image.BICUBIC)
                    canvas = ImageEnhance.Brightness(bg.filter(ImageFilter.GaussianBlur(max(3, W // rad)))).enhance(0.55)
                canvas.paste(im, ((W - im.width) // 2, (H - im.height) // 2))
                im = canvas

        # Ohne exif/icc speichern -> Metadaten sind weg; Baseline (nicht progressive)
        if as_jpeg:
            im.save(dst, "JPEG", quality=quality, progressive=False,
                    optimize=False, subsampling=2)
        else:
            im.save(dst, "PNG")
        return im.size


# ------------------------------------------------------------------
# GUI
# ------------------------------------------------------------------
class App(tk.Tk):
    def __init__(self, start_folder):
        super().__init__()
        self.title("ESP32 Bild-Tool – 800x480 (ESP32-8048S070)")
        self.geometry("1020x740")
        self.minsize(860, 580)

        self.q = queue.Queue()
        self.busy = False
        self.last_out = None

        self.folder = tk.StringVar(value=start_folder)
        self.mode = tk.StringVar(value=list(MODES)[0])
        self.quality = tk.StringVar(value="90")
        self.rename = tk.BooleanVar(value=True)
        self.png2jpg = tk.BooleanVar(value=True)
        self.overwrite = tk.BooleanVar(value=False)
        self.clear_out = tk.BooleanVar(value=True)
        self.tv4k = tk.BooleanVar(value=True)
        self.blur = tk.StringVar(value="mittel")

        self._build()
        self.after(100, self._poll)
        self.analyze_folder(self.folder.get())

    # ---------- Aufbau ----------
    def _build(self):
        top = ttk.Frame(self, padding=8)
        top.pack(side="top", fill="x")
        ttk.Label(top, text="Bildordner:").pack(side="left")
        ttk.Entry(top, textvariable=self.folder).pack(side="left", fill="x", expand=True, padx=6)
        ttk.Button(top, text="Durchsuchen…", command=self.browse).pack(side="left")
        ttk.Button(top, text="Analysieren",
                   command=lambda: self.analyze_folder(self.folder.get())).pack(side="left", padx=(6, 0))

        self.view_label = ttk.Label(self, text="", padding=(8, 0))
        self.view_label.pack(side="top", anchor="w")

        # --- unten: Log ---
        logf = ttk.Frame(self, padding=(8, 0, 8, 8))
        logf.pack(side="bottom", fill="x")
        self.log_txt = tk.Text(logf, height=9, wrap="none", font=("monospace", 9))
        lsb = ttk.Scrollbar(logf, command=self.log_txt.yview)
        self.log_txt.configure(yscrollcommand=lsb.set)
        self.log_txt.pack(side="left", fill="both", expand=True)
        lsb.pack(side="right", fill="y")

        # --- Buttons + Fortschritt ---
        bf = ttk.Frame(self, padding=8)
        bf.pack(side="bottom", fill="x")
        self.btn_run = ttk.Button(bf, text="▶  Für Display aufbereiten", command=self.run_process)
        self.btn_run.pack(side="left")
        self.btn_ren = ttk.Button(bf, text="Nur umbenennen (1, 2, 3 …)", command=self.run_rename)
        self.btn_ren.pack(side="left", padx=6)
        ttk.Button(bf, text="Ausgabeordner öffnen", command=self.open_out).pack(side="left")
        self.pbar = ttk.Progressbar(bf, mode="determinate")
        self.pbar.pack(side="left", fill="x", expand=True, padx=(10, 0))

        # --- Optionen ---
        of = ttk.LabelFrame(self, text="Optionen", padding=8)
        of.pack(side="bottom", fill="x", padx=8)
        ttk.Label(of, text="Modus:").grid(row=0, column=0, sticky="w")
        ttk.Combobox(of, textvariable=self.mode, values=list(MODES), state="readonly",
                     width=48).grid(row=0, column=1, columnspan=2, sticky="w", padx=6)
        ttk.Label(of, text="JPG-Qualität:").grid(row=0, column=3, sticky="e", padx=(16, 4))
        ttk.Spinbox(of, from_=50, to=100, textvariable=self.quality, width=5).grid(row=0, column=4, sticky="w")

        ttk.Checkbutton(of, text="Fortlaufend umbenennen (1.jpg, 2.jpg …)",
                        variable=self.rename).grid(row=1, column=0, columnspan=2, sticky="w", pady=(6, 0))
        ttk.Checkbutton(of, text="PNG in JPG umwandeln",
                        variable=self.png2jpg).grid(row=1, column=2, sticky="w", pady=(6, 0))
        ttk.Checkbutton(of, text=f"Ausgabe in Unterordner „{OUT_SUBDIR}“ vorher leeren",
                        variable=self.clear_out).grid(row=2, column=0, columnspan=2, sticky="w")
        ttk.Checkbutton(of, text="Originale überschreiben (kein Unterordner)",
                        variable=self.overwrite).grid(row=2, column=2, columnspan=3, sticky="w")
        ttk.Checkbutton(of, text=f"📺 Zusätzlich 4K-Version für den Fernseher ({TV_W}x{TV_H}, Unterordner „{TV_SUBDIR}“)",
                        variable=self.tv4k).grid(row=3, column=0, columnspan=5, sticky="w")
        ttk.Label(of, text="Hintergrund-Unschärfe:").grid(row=4, column=0, sticky="w", pady=(6, 0))
        ttk.Combobox(of, textvariable=self.blur, values=list(BLURS), state="readonly",
                     width=10).grid(row=4, column=1, sticky="w", padx=6, pady=(6, 0))

        # --- Tabelle (füllt den Rest) ---
        tf = ttk.Frame(self, padding=(8, 4))
        tf.pack(side="top", fill="both", expand=True)
        cols = [("datei", "Datei", 260), ("groesse", "Größe", 90), ("format", "Format", 70),
                ("prog", "Progressive", 85), ("modus", "Farbmodus", 80),
                ("orient", "EXIF-Orient.", 85), ("kb", "KB", 70), ("status", "Status", 220)]
        self.tree = ttk.Treeview(tf, columns=[c[0] for c in cols], show="headings")
        for key, title, w in cols:
            self.tree.heading(key, text=title)
            self.tree.column(key, width=w, anchor="w" if key in ("datei", "status") else "center")
        tsb = ttk.Scrollbar(tf, command=self.tree.yview)
        self.tree.configure(yscrollcommand=tsb.set)
        self.tree.pack(side="left", fill="both", expand=True)
        tsb.pack(side="right", fill="y")
        self.tree.tag_configure("ok", foreground="#1a7f37")
        self.tree.tag_configure("bad", foreground="#c62828")

    # ---------- Hilfen ----------
    def log(self, text):
        self.log_txt.insert("end", text + "\n")
        self.log_txt.see("end")

    def set_busy(self, busy):
        self.busy = busy
        state = "disabled" if busy else "normal"
        self.btn_run.configure(state=state)
        self.btn_ren.configure(state=state)
        self.configure(cursor="watch" if busy else "")

    def browse(self):
        d = filedialog.askdirectory(initialdir=self.folder.get() or os.getcwd())
        if d:
            self.folder.set(d)
            self.analyze_folder(d)

    def valid_folder(self):
        f = self.folder.get().strip()
        if not os.path.isdir(f):
            messagebox.showwarning("Ordner", "Bitte einen gültigen Bildordner wählen.")
            return None
        return f

    def analyze_folder(self, folder):
        self.tree.delete(*self.tree.get_children())
        if not os.path.isdir(folder):
            self.view_label.configure(text="Kein gültiger Ordner gewählt.")
            return
        files = list_images(folder)
        ok = 0
        for name in files:
            i = analyze(os.path.join(folder, name))
            good = not i["problems"]
            ok += good
            self.tree.insert("", "end", tags=("ok" if good else "bad",), values=(
                name, f"{i['w']}x{i['h']}", i["fmt"], "ja" if i["prog"] else "nein",
                i["mode"], i["orient"] if i["orient"] is not None else "–", i["kb"],
                "✔ ESP32-tauglich" if good else "✘ " + ", ".join(i["problems"])))
        self.view_label.configure(
            text=f"Ansicht: {folder}   —   {len(files)} Bilder, {ok} ESP32-tauglich")

    def open_out(self):
        base = self.folder.get().strip()
        path = self.last_out or os.path.join(base, OUT_SUBDIR)
        if not os.path.isdir(path):
            path = base
        if not os.path.isdir(path):
            return
        try:
            if sys.platform.startswith("win"):
                os.startfile(path)
            elif sys.platform == "darwin":
                subprocess.Popen(["open", path])
            else:
                subprocess.Popen(["xdg-open", path])
        except Exception as e:
            messagebox.showerror("Fehler", str(e))

    # ---------- Aufbereiten ----------
    def run_process(self):
        if self.busy:
            return
        folder = self.valid_folder()
        if not folder:
            return
        if not list_images(folder):
            messagebox.showinfo("Keine Bilder", "Im Ordner sind keine JPG/JPEG/PNG-Dateien.")
            return
        try:
            quality = max(50, min(100, int(self.quality.get())))
        except ValueError:
            quality = 90
        opts = dict(mode=MODES[self.mode.get()], quality=quality, rename=self.rename.get(),
                    png2jpg=self.png2jpg.get(),
                    overwrite=self.overwrite.get(), clear_out=self.clear_out.get(),
                    tv4k=self.tv4k.get(), blur=BLURS.get(self.blur.get(), 2))
        if opts["overwrite"] and not messagebox.askyesno(
                "Originale überschreiben?",
                "Die Originalbilder werden ersetzt und können nicht wiederhergestellt werden.\n\nFortfahren?"):
            return
        self.set_busy(True)
        self.log_txt.delete("1.0", "end")
        threading.Thread(target=self._worker, args=(folder, opts), daemon=True).start()

    def _worker(self, folder, o):
        put = self.q.put
        files = list_images(folder)
        outdir = folder if o["overwrite"] else os.path.join(folder, OUT_SUBDIR)
        tvdir = os.path.join(outdir, TV_SUBDIR)
        try:
            os.makedirs(outdir, exist_ok=True)
            if o["tv4k"]:
                os.makedirs(tvdir, exist_ok=True)
            if not o["overwrite"] and o["clear_out"]:
                for n in list_images(outdir):
                    os.remove(os.path.join(outdir, n))
                for n in list_images(tvdir):
                    os.remove(os.path.join(tvdir, n))
                put(("log", f"Ausgabeordner geleert: {outdir}"))
        except OSError as e:
            put(("log", f"FEHLER Ausgabeordner: {e}"))
            put(("done", None))
            return

        put(("log", f"Verarbeite {len(files)} Bilder → {outdir}"))
        done, used = [], set()
        for i, name in enumerate(files, 1):
            src = os.path.join(folder, name)
            stem, ext = os.path.splitext(name)
            as_jpeg = ext.lower() != ".png" or o["png2jpg"]
            out_ext = ".jpg" if as_jpeg else ".png"
            final = f"{i}{out_ext}" if o["rename"] else stem + out_ext
            base, n = os.path.splitext(final)[0], 2
            while final.lower() in used:
                final = f"{base}_{n}{out_ext}"
                n += 1
            used.add(final.lower())
            tmp = os.path.join(outdir, f"{TMP_PREFIX}{i}{out_ext}")
            try:
                w, h = convert_image(src, tmp, o["mode"], o["quality"], as_jpeg, blur=o["blur"])
                done.append((tmp, final, src))
                tvinfo = ""
                if o["tv4k"]:
                    # 4K-Version fuer den Fernseher: ganzes Bild + unscharfer Hintergrund, gleicher Name
                    tvname = os.path.splitext(final)[0] + ".jpg"
                    convert_image(src, os.path.join(tvdir, tvname), "blur", 92, True, TV_W, TV_H, o["blur"])
                    tvinfo = f"  + {TV_SUBDIR}/{tvname} ({TV_W}x{TV_H})"
                put(("log", f"OK      {name}  →  {final}  ({w}x{h}){tvinfo}"))
            except Exception as e:
                put(("log", f"FEHLER  {name}: {e}"))
            put(("progress", i, len(files)))

        # Abschluss: erst Originale entfernen (bei Überschreiben), dann Temp-Dateien umbenennen
        try:
            if o["overwrite"]:
                for _, _, src in done:
                    os.remove(src)
            for tmp, final, _ in done:
                target = os.path.join(outdir, final)
                if o["overwrite"] and os.path.exists(target):
                    b, e = os.path.splitext(target)
                    os.replace(target, f"{b}_alt{e}")
                    put(("log", f"Hinweis: vorhandene Datei {final} gesichert als {os.path.basename(b)}_alt{e}"))
                os.replace(tmp, target)
        except OSError as e:
            put(("log", f"FEHLER beim Abschluss: {e}"))
        put(("log", f"✅ Fertig: {len(done)} von {len(files)} Bildern aufbereitet."))
        put(("done", outdir))

    # ---------- Nur umbenennen ----------
    def run_rename(self):
        if self.busy:
            return
        folder = self.valid_folder()
        if not folder:
            return
        files = list_images(folder)
        if not files:
            messagebox.showinfo("Keine Bilder", "Im Ordner sind keine JPG/JPEG/PNG-Dateien.")
            return
        if not messagebox.askyesno(
                "Umbenennen",
                f"{len(files)} Bilder in\n{folder}\nwerden in 1, 2, 3 … umbenannt "
                "(Reihenfolge: natürlich sortiert).\n\nFortfahren?"):
            return
        self.log_txt.delete("1.0", "end")
        moved = []
        try:
            for i, name in enumerate(files, 1):
                ext = os.path.splitext(name)[1].lower()
                tmp = f"{TMP_PREFIX}{i}{ext}"
                os.rename(os.path.join(folder, name), os.path.join(folder, tmp))
                moved.append((tmp, f"{i}{ext}", name))
            for tmp, final, orig in moved:
                os.replace(os.path.join(folder, tmp), os.path.join(folder, final))
                self.log(f"Umbenannt: {orig}  →  {final}")
            self.log(f"✅ Fertig! {len(moved)} Dateien umbenannt.")
        except OSError as e:
            self.log(f"FEHLER: {e}")
        self.analyze_folder(folder)

    # ---------- Queue ----------
    def _poll(self):
        try:
            while True:
                msg = self.q.get_nowait()
                if msg[0] == "log":
                    self.log(msg[1])
                elif msg[0] == "progress":
                    self.pbar.configure(maximum=msg[2], value=msg[1])
                elif msg[0] == "done":
                    self.set_busy(False)
                    if msg[1]:
                        self.last_out = msg[1]
                        self.analyze_folder(msg[1])
        except queue.Empty:
            pass
        self.after(100, self._poll)


def main():
    if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]):
        start = os.path.abspath(sys.argv[1])
    elif getattr(sys, "frozen", False):
        start = os.path.dirname(sys.executable)
    else:
        start = os.path.dirname(os.path.abspath(__file__))
    App(start).mainloop()


if __name__ == "__main__":
    main()
