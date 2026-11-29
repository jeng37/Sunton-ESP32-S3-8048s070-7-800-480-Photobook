#!/usr/bin/env python3
"""Git-Filter: persönliche Werte nur für GitHub ersetzen – lokal bleibt alles.
Git filter: replace personal values only for GitHub – local files stay untouched.

  clean   (Datei -> Git):  LOKAL  -> ÖFFENTLICH
  smudge  (Git -> Datei):  ÖFFENTLICH -> LOKAL
  check <dateien…>          prüft, ob smudge(clean(x)) == x (verlustfrei)
  leaks                     gibt die lokalen Werte aus (für die Datenschutz-Prüfung)

Die Werte stehen NUR auf deinem Rechner:  ~/.config/sunton-dev.private
Format je Zeile:   LOKAL ==> ÖFFENTLICH      (# = Kommentar, Reihenfolge zählt)
"""
import os, sys

MAP = os.path.expanduser(os.environ.get("SUNTON_PRIVATE", "~/.config/sunton-dev.private"))


def pairs():
    out = []
    try:
        for line in open(MAP, encoding="utf-8"):
            line = line.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#") or "==>" not in line:
                continue
            a, b = line.split("==>", 1)
            a, b = a.strip(), b.strip()
            if a:
                out.append((a.encode(), b.encode()))
    except FileNotFoundError:
        pass
    return out


def clean(data, p):
    for a, b in p:
        data = data.replace(a, b)
    return data


def smudge(data, p):
    for a, b in p:
        if b:
            data = data.replace(b, a)
    return data


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else ""
    p = pairs()
    if mode in ("clean", "smudge"):
        data = sys.stdin.buffer.read()
        sys.stdout.buffer.write(clean(data, p) if mode == "clean" else smudge(data, p))
    elif mode == "check":
        bad = 0
        for f in sys.argv[2:]:
            try:
                x = open(f, "rb").read()
            except OSError:
                continue
            if smudge(clean(x, p), p) != x:
                print(f"      nicht verlustfrei: {f}")
                bad = 1
        sys.exit(bad)
    elif mode == "leaks":
        for a, _ in p:
            print(a.decode())
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
