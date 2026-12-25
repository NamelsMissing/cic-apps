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
    "launcher": [("Launcher", "parked", "sim", "wait 300; shot 01"),
                 ("Launcher, scrolled right", "parked", "sim", "wait 300; turn 17; shot 02")],
    "manager": [("Manage apps: versions on stick and CIC", "parked", "sim", "MAN wait 300; shot 01"),
                ("Install / update all selected", "parked", "sim", "MAN wait 300; turn 7; press; turn -7; shot 02"),
                ("Confirmation before running", "parked", "sim", "MAN wait 300; turn 7; press; turn 1; press; shot 03"),
                ("Result after installing", "parked", "sim", "MANRES wait 300; shot 04")],
    "schaltblitz": [("Approaching the shift point", "dyno", "sim", "wait 7000; shot 01"),
                    ("Flashing at the shift point", "dyno", "sim", "wait 8580; shot 03"),
                    ("Settings", "parked", "sim", "wait 300; turn 1; shot 02")],
    "gkraft": [("Cornering (simulated data)", "city", "sim", "wait 11000; shot 01")],
    "leistung": [("Power and torque curve (simulated data)", "dyno", "sim", "wait 2500; press; wait 40000; shot 01"),
                 ("Vehicle mass", "parked", "sim", "wait 300; turn 1; shot 02")],
    "warmlauf": [("Cold start (simulated data)", "cold", "sim", "wait 300000; shot 01")],
    "service": [("Overview (sample data)", "parked", "sim", "wait 300; shot 01"),
                ("Edit an item", "parked", "sim", "wait 300; press; shot 02")],
    "eco": [("Scores (simulated data)", "city", "sim", "wait 60000; shot 01")],
    "bilder": [("Animated GIF", "parked", "sim", "wait 3500; shot 01"),
               ("Next picture", "parked", "sim", "wait 3000; turn 1; wait 3000; shot 02")],
    "bloecke": [("Playing", "parked", "sim", "wait 2500; press; wait 3000; turn -3; tilt down; wait 1500; turn 2; press; wait 3500; shot 01"),
                ("Speed unknown: confirm the car is parked", "parked", "none", "wait 500; shot 02")],
    "cockpit": [("Standard page (simulated data)", "city", "sim", "wait 9000; shot 01"),
                ("Sport page", "highway", "sim", "wait 3000; turn 1; shot 02"),
                ("Trip page", "city", "sim", "wait 30000; turn 1; turn 1; shot 03"),
                ("xDrive page", "launch", "sim", "wait 9000; turn 1; turn 1; turn 1; shot 04"),
                ("Without vehicle data", "parked", "none", "wait 300; shot 05")],
    "sport": [("Power and torque (simulated data)", "launch", "sim", "wait 9000; shot 01"),
              ("Large digits", "launch", "sim", "wait 9000; turn 1; shot 02"),
              ("Options", "parked", "sim", "wait 300; turn 1; turn 1; press; shot 03")],
    "timer": [("Results (simulated data)", "launch", "sim", "wait 34000; shot 01"),
              ("History", "launch", "sim", "wait 34000; turn 1; shot 02")],
    "ambient": [("Clock", "parked", "sim", "wait 300; shot 01"),
                ("Top bar", "parked", "sim", "wait 300; turn 1; shot 02")],
    "miniview": [("Settings with preview", "city", "sim", "wait 9000; shot 01"),
                 ("Full screen", "city", "sim", "wait 9000; turn 3; press; shot 02")],
    "dpf": [("Regeneration running (simulated data)", "regen", "sim", "wait 6000; shot 01"),
            ("Normal operation", "parked", "sim", "wait 500; shot 02"),
            ("Limits", "parked", "sim", "wait 500; turn 1; shot 03")],
    "fehler": [("Modules with faults (simulated data)", "parked", "sim", "wait 2500; shot 01"),
               ("Faults of one module", "parked", "sim", "wait 2500; press; shot 02"),
               ("Confirmation before clearing", "parked", "sim", "wait 2500; press; press; shot 03"),
               ("After clearing", "parked", "sim", "wait 2500; press; press; turn -1; press; shot 04"),
               ("Without diagnostic connection", "parked", "none", "wait 2500; shot 05")],
    "sysinfo": [("CIC software", "parked", "sim", "wait 300; shot 01"),
                ("Coding (read-only)", "parked", "sim", "wait 300; turn 1; shot 02"),
                ("USB stick", "parked", "sim", "wait 300; turn 1; turn 1; shot 03")],
    "daten": [("Simulated data", "city", "sim", "wait 9000; shot 01"),
              ("Without vehicle data", "parked", "none", "wait 300; shot 02")],
    "tanken": [("Overview (sample data)", "parked", "sim", "wait 300; shot 01"),
               ("New refuel", "parked", "sim", "wait 300; press; shot 02"),
               ("Refuel history", "parked", "sim", "wait 300; turn 1; press; shot 03")],
    "fahrten": [("Recording a trip (simulated data)", "city", "sim", "wait 20000; shot 01"),
                ("Trip list (sample data)", "parked", "sim", "wait 300; turn 1; press; shot 02"),
                ("Trip details", "parked", "sim", "wait 300; turn 1; press; turn 1; press; shot 03")],
    "snake": [("Start screen", "parked", "sim", "wait 2500; shot 01"),
              ("Playing", "parked", "sim", "wait 2500; press; wait 1500; turn -1; wait 800; turn 1; wait 1500; shot 02"),
              ("Locked while driving", "city", "sim", "wait 9000; shot 03")],
    "doom": [("Controls", "parked", "sim", "wait 2500; shot 01")],
    "xdrive": [("xDrive detected (simulated data)", "launch", "sim", "wait 9000; shot 01"),
               ("Check before switching off", "parked", "sim", "wait 3000; turn 1; press; shot 02"),
               ("xDrive off – rear-wheel drive", "parked", "sim", "wait 3000; turn 1; press; turn -1; press; shot 03"),
               ("Car without xDrive", "parked", "sim", "noxdrive; wait 3500; shot 04")],
    "telefon": [("QR code for the phone (sample address)", "parked", "sim", "wait 2500; shot 01")],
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
            run(["--lang", "en", "--app", aid, "--scn", scn, "--src", src, "--data", str(data), "--info", str(PDATA / "sysinfo.txt"),
                 "--out", str(d), "--script", script] + extra)
            to_png(d / f"{name}.ppm", d / f"{name}.png", d / f"{name}_s.jpg")
            entry.append({"file": f"{aid}/{name}.png", "thumb": f"{aid}/{name}_s.jpg", "caption": caption})
        if aid not in ("launcher",):
            run(["--icon", aid, "192", str(d / "icon.ppm")])
            to_png(d / "icon.ppm", d / "icon.png")
        if aid == "doom":  # optional: echte Engine (tools/freedoom/build_pc.sh), falls gebaut
            for name, cap in (("02", "Title screen (real engine, PC preview)"), ("03", "Demo gameplay (real engine, PC preview)")):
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
