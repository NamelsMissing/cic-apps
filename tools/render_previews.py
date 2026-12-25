#!/usr/bin/env python3
"""Erzeugt Vorschaubilder aller Apps mit der PC-Vorschau (out/pc/cicsim).

Ergebnis: out/previews/<id>/NN.png, out/previews/<id>/icon.png, out/previews/index.json
Alle Werte stammen aus der Simulation bzw. aus tools/preview_data (Beispiele, keine Fahrzeugdaten).
"""
import json
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SIM = ROOT / "out" / "pc" / "cicsim"
OUT = ROOT / "out" / "previews"
PDATA = ROOT / "tools" / "preview_data"

# je App: Liste von (Bildunterschrift, Szenario, Quelle, Skript); Skript endet mit "shot NN"
SHOTS = {
    "launcher": [("Startmenü", "parked", "sim", "wait 300; shot 01"),
                 ("Startmenü, weiter rechts", "parked", "sim", "wait 300; turn 17; shot 02")],
    "manager": [("Apps verwalten: Versionen auf Stick und CIC", "parked", "sim", "MAN wait 300; shot 01"),
                ("Auswahl: alle installieren / aktualisieren", "parked", "sim", "MAN wait 300; turn 7; press; turn -7; shot 02"),
                ("Rückfrage vor dem Ausführen", "parked", "sim", "MAN wait 300; turn 7; press; turn 1; press; shot 03"),
                ("Ergebnis nach der Installation", "parked", "sim", "MANRES wait 300; shot 04")],
    "schaltblitz": [("Vorwarnung (Simulation)", "dyno", "sim", "wait 7000; shot 01"),
                    ("Schaltblitz", "dyno", "sim", "wait 8580; shot 03"),
                    ("Einstellungen", "parked", "sim", "wait 300; turn 1; shot 02")],
    "gkraft": [("Kurvenfahrt (Simulation)", "city", "sim", "wait 11000; shot 01")],
    "leistung": [("Messung mit Kurve (Simulation)", "dyno", "sim", "wait 2500; press; wait 40000; shot 01"),
                 ("Masse einstellen", "parked", "sim", "wait 300; turn 1; shot 02")],
    "warmlauf": [("Kaltstart (Simulation)", "cold", "sim", "wait 300000; shot 01")],
    "service": [("Übersicht (Beispieldaten)", "parked", "sim", "wait 300; shot 01"),
                ("Eintrag bearbeiten", "parked", "sim", "wait 300; press; shot 02")],
    "eco": [("Wertung (Simulation)", "city", "sim", "wait 60000; shot 01")],
    "bilder": [("Animiertes GIF (eigenes Beispiel)", "parked", "sim", "wait 3500; shot 01"),
               ("Nächstes Bild", "parked", "sim", "wait 3000; turn 1; wait 3000; shot 02")],
    "bloecke": [("Im Spiel", "parked", "sim", "wait 2500; press; wait 3000; turn -3; tilt down; wait 1500; turn 2; press; wait 3500; shot 01"),
                ("Tempo unbekannt: Stand bestätigen", "parked", "none", "wait 500; shot 02")],
    "cockpit": [("Standard, Stadtfahrt (Simulation)", "city", "sim", "wait 9000; shot 01"),
                ("Sport", "highway", "sim", "wait 3000; turn 1; shot 02"),
                ("Fahrt", "city", "sim", "wait 30000; turn 1; turn 1; shot 03"),
                ("xDrive", "launch", "sim", "wait 9000; turn 1; turn 1; turn 1; shot 04"),
                ("Ohne Datenquelle (heute im Auto)", "parked", "none", "wait 300; shot 05")],
    "sport": [("Leistung und Drehmoment (Simulation)", "launch", "sim", "wait 9000; shot 01"),
              ("Große Werte", "launch", "sim", "wait 9000; turn 1; shot 02"),
              ("Optionen", "parked", "sim", "wait 300; turn 1; turn 1; press; shot 03")],
    "timer": [("Messung mit Ergebnissen (Simulation)", "launch", "sim", "wait 34000; shot 01"),
              ("Verlauf", "launch", "sim", "wait 34000; turn 1; shot 02")],
    "ambient": [("Uhr", "parked", "sim", "wait 300; shot 01"),
                ("Leiste", "parked", "sim", "wait 300; turn 1; shot 02")],
    "miniview": [("Einstellungen mit Vorschau", "city", "sim", "wait 9000; shot 01"),
                 ("Vollbild", "city", "sim", "wait 9000; turn 3; press; shot 02")],
    "dpf": [("Regeneration läuft (Simulation)", "regen", "sim", "wait 6000; shot 01"),
            ("Normalbetrieb", "parked", "sim", "wait 500; shot 02"),
            ("Grenzwerte", "parked", "sim", "wait 500; turn 1; shot 03")],
    "fehler": [("Steuergeräte mit Fehlern (Simulation)", "parked", "sim", "wait 2500; shot 01"),
               ("Fehler eines Steuergeräts", "parked", "sim", "wait 2500; press; shot 02"),
               ("Rückfrage vor dem Löschen", "parked", "sim", "wait 2500; press; press; shot 03"),
               ("Nach dem Löschen", "parked", "sim", "wait 2500; press; press; turn -1; press; shot 04"),
               ("Ohne Diagnosezugang (heute im Auto)", "parked", "none", "wait 2500; shot 05")],
    "sysinfo": [("CIC", "parked", "sim", "wait 300; shot 01"),
                ("Codierung (nur gelesen)", "parked", "sim", "wait 300; turn 1; shot 02"),
                ("Stick", "parked", "sim", "wait 300; turn 1; turn 1; shot 03")],
    "daten": [("Simulation", "city", "sim", "wait 9000; shot 01"),
              ("Heute im Auto: keine Quelle", "parked", "none", "wait 300; shot 02")],
    "tanken": [("Übersicht (Beispieldaten)", "parked", "sim", "wait 300; shot 01"),
               ("Neuer Eintrag", "parked", "sim", "wait 300; press; shot 02"),
               ("Einträge", "parked", "sim", "wait 300; turn 1; press; shot 03")],
    "fahrten": [("Aufzeichnung läuft (Simulation)", "city", "sim", "wait 20000; shot 01"),
                ("Fahrten (Beispieldaten)", "parked", "sim", "wait 300; turn 1; press; shot 02"),
                ("Details", "parked", "sim", "wait 300; turn 1; press; turn 1; press; shot 03")],
    "snake": [("Start", "parked", "sim", "wait 2500; shot 01"),
              ("Im Spiel", "parked", "sim", "wait 2500; press; wait 1500; turn -1; wait 800; turn 1; wait 1500; shot 02"),
              ("Gesperrt während der Fahrt", "city", "sim", "wait 9000; shot 03")],
    "doom": [("Bedienung", "parked", "sim", "wait 2500; shot 01")],
    "xdrive": [("xDrive erkannt (Simulation)", "launch", "sim", "wait 9000; shot 01"),
               ("Vorprüfung vor dem Ausschalten", "parked", "sim", "wait 3000; turn 1; press; shot 02"),
               ("xDrive aus - Hinterradantrieb", "parked", "sim", "wait 3000; turn 1; press; turn -1; press; shot 03"),
               ("Fahrzeug ohne xDrive", "parked", "sim", "noxdrive; wait 3500; shot 04")],
}


def run(args):
    r = subprocess.run([str(SIM)] + args, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"cicsim {' '.join(args)}: {r.stderr.strip()}")
    return r.stdout


def apps_list():
    out = []
    for line in run(["--list"]).splitlines():
        aid, name, ver, flags, blurb = line.split("|", 4)
        out.append({"id": aid, "name": name, "version": ver, "flags": int(flags), "blurb": blurb})
    return out


def to_png(ppm: Path, png: Path, thumb: Path = None):
    im = Image.open(ppm)
    im.save(png, optimize=True)
    if thumb:
        im.resize((640, 240), Image.LANCZOS).save(thumb, quality=85)
    ppm.unlink()


def main() -> int:
    if not SIM.exists():
        print("cicsim fehlt: erst 'make' ausfuehren", file=sys.stderr)
        return 2
    if OUT.exists():
        shutil.rmtree(OUT)
    OUT.mkdir(parents=True)
    index = {"apps": {}}
    apps = apps_list()
    known = {a["id"] for a in apps} | {"launcher", "manager"}
    missing = known - set(SHOTS)
    if missing:
        print("Ohne Vorschau-Skript:", ", ".join(sorted(missing)), file=sys.stderr)
        return 1
    for aid, shots in SHOTS.items():
        d = OUT / aid
        d.mkdir()
        data = OUT / "_data" / aid
        if data.exists():
            shutil.rmtree(data)
        shutil.copytree(PDATA, data)
        entry = []
        for caption, scn, src, script in shots:
            name = script.rsplit("shot", 1)[1].strip()
            extra = []
            if script.startswith("MAN"):
                extra = ["--stickman", str(PDATA / "manager_stick.txt"), "--inst", str(PDATA / "manager_inst.txt")]
                if script.startswith("MANRES"):
                    extra += ["--result", str(PDATA / "install_res.txt")]
                script = script.split(" ", 1)[1]
            run(["--app", aid, "--scn", scn, "--src", src, "--data", str(data), "--info", str(PDATA / "sysinfo.txt"),
                 "--out", str(d), "--script", script] + extra)
            to_png(d / f"{name}.ppm", d / f"{name}.png", d / f"{name}_s.jpg")
            entry.append({"file": f"{aid}/{name}.png", "thumb": f"{aid}/{name}_s.jpg", "caption": caption})
        if aid not in ("launcher",):
            run(["--icon", aid, "192", str(d / "icon.ppm")])
            to_png(d / "icon.ppm", d / "icon.png")
        if aid == "doom":  # optional: echte Engine (tools/freedoom/build_pc.sh), falls gebaut
            for name, cap in (("02", "Titel - echte Engine, PC-Vorschau"), ("03", "Demo-Spielszene - echte Engine, PC-Vorschau")):
                src = ROOT / "out" / "pc" / "freedoom" / f"{name}.ppm"
                if src.exists():
                    im = Image.open(src)
                    im.save(d / f"{name}.png", optimize=True)
                    im.resize((640, 240), Image.LANCZOS).save(d / f"{name}_s.jpg", quality=85)
                    entry.insert(0, {"file": f"{aid}/{name}.png", "thumb": f"{aid}/{name}_s.jpg", "caption": cap})
        index["apps"][aid] = entry
    shutil.rmtree(OUT / "_data")
    (OUT / "index.json").write_text(json.dumps(index, ensure_ascii=False, indent=1), encoding="utf-8")
    print(f"Vorschau: {sum(len(v) for v in index['apps'].values())} Bilder in {OUT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
