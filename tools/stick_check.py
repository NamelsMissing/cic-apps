#!/usr/bin/env python3
"""Prueft ein Stick-ZIP vor der Benutzung (Paketpruefung).

  python3 tools/stick_check.py STICK.zip

Prueft: Pflichtdateien, Dateinamen (FAT32, nichts Verbotenes wie Schluessel/Firmware), Kodierung von
copie_scr.sh (dekodiert = ksh-Skript), verbotene Befehle im Skript, Programme sind SH4-ELF, Pruefsummen,
Manifest passt zum Katalog.
"""
import io
import re
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cic_lib  # noqa: E402
import cicenc  # noqa: E402

REQUIRED = ["copie_scr.sh", "CICAPPS/MANIFEST.TXT", "CICAPPS/SHA256.TXT", "CICAPPS/README.TXT"]


def check_zip_bytes(data: bytes) -> list:
    p = []
    try:
        z = zipfile.ZipFile(io.BytesIO(data))
    except zipfile.BadZipFile:
        return ["kein gueltiges ZIP"]
    names = [n for n in z.namelist() if not n.endswith("/")]
    for r in REQUIRED:
        if r not in names:
            p.append(f"fehlt: {r}")
    if "CICAPPS/MANIFEST.TXT" in names:
        mode = "apps"
        for line in z.read("CICAPPS/MANIFEST.TXT").decode("ascii", "replace").splitlines():
            if line.startswith("mode="):
                mode = line[5:]
        langs = [l[5:] for l in z.read("CICAPPS/MANIFEST.TXT").decode("ascii", "replace").splitlines() if l.startswith("lang=")]
        if len(langs) > 1 or (langs and langs[0] not in ("en", "de")):
            p.append("Manifest: Sprache ungueltig")
        progs = {"probe": ["CICAPPS/bin/probe"], "analyse": ["CICAPPS/bin/probe"], "apps": ["CICAPPS/bin/cicapps"],
                 "notfall": ["CICAPPS/bin/cicapps", "CICAPPS/bin/probe"]}.get(mode)
        if mode not in ("apps", "start", "probe", "analyse", "notfall", "uninstall"):
            p.append(f"unbekannter Modus {mode}")
        elif progs and not any(x in names for x in progs):
            p.append("fehlt: " + " oder ".join(progs))
    allowed = ("copie_scr.sh", "CICAPPS/MANIFEST.TXT", "CICAPPS/SHA256.TXT", "CICAPPS/README.TXT", "CICAPPS/bin/cicapps",
               "CICAPPS/bin/probe", "CICAPPS/bin/doom")
    for n in names:
        why = cic_lib.check_filename(n)
        if why:
            p.append(why)
        elif n not in allowed and not re.fullmatch(r"CICAPPS/bilder/[A-Za-z0-9_.-]+\.gif", n, re.I) \
                and not re.fullmatch(r"CICAPPS/doom/[A-Za-z0-9_.-]+\.wad", n, re.I):
            p.append(f"unerwartete Datei: {n}")
    if p:
        return p
    plain = cicenc.transform(z.read("copie_scr.sh"))
    try:
        text = plain.decode("utf-8")
    except UnicodeDecodeError:
        return ["copie_scr.sh: nicht richtig kodiert (dekodiert kein Text)"]
    if not text.startswith("#!/bin/ksh"):
        p.append("copie_scr.sh: dekodiert kein ksh-Skript")
    p += ["copie_scr.sh " + x for x in cic_lib.check_script(text)]
    if "@VERSION@" in text or "@MODE@" in text:
        p.append("copie_scr.sh: Platzhalter nicht ersetzt")
    for n in names:
        if n.startswith("CICAPPS/bin/"):
            info = cic_lib.elf_info(z.read(n))
            if not info["ok"]:
                p.append(f"{n}: {info['why']}")
    sums = {}
    for line in z.read("CICAPPS/SHA256.TXT").decode("ascii").splitlines():
        h, _, n = line.partition("  ")
        sums[n] = h
    for n in names:
        if n == "CICAPPS/SHA256.TXT":
            continue
        if n not in sums:
            p.append(f"ohne Pruefsumme: {n}")
        elif sums[n] != cic_lib.sha256(z.read(n)):
            p.append(f"Pruefsumme falsch: {n}")
    catalog = {a["id"]: a for a in cic_lib.load_apps()}
    for line in z.read("CICAPPS/MANIFEST.TXT").decode("ascii").splitlines():
        if line.startswith("app=") or line.startswith("has="):
            aid, _, ver = line[4:].partition("|")
            if aid not in catalog:
                p.append(f"Manifest: unbekannte App {aid}")
            elif catalog[aid]["version"] != ver:
                p.append(f"Manifest: {aid} {ver} passt nicht zum Katalog {catalog[aid]['version']}")
            if aid == "doom" and line.startswith("app=") and "CICAPPS/bin/doom" not in names:
                p.append("Manifest nennt doom, Programm fehlt")
    return p


def main(argv) -> int:
    if len(argv) != 1:
        print(__doc__.strip().splitlines()[2], file=sys.stderr)
        return 2
    problems = check_zip_bytes(Path(argv[0]).read_bytes())
    if problems:
        print("FEHLER:\n  " + "\n  ".join(problems))
        return 1
    print("Stick ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
