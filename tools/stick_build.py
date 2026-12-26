#!/usr/bin/env python3
"""Baut ein Stick-ZIP fuer das CIC: copie_scr.sh (kodiert) + CICAPPS/ mit Programm(en), Manifest, Pruefsummen.

  python3 tools/stick_build.py --bin DIR --out STICK.zip [--apps all|id,id,...]
                               [--mode apps|start|probe|analyse|notfall|uninstall]

Modi:  apps      Startmenue + "Apps verwalten" (installieren/aktualisieren/deinstallieren); braucht bin/cicapps
       start     nur Start der auf dem CIC installierten Apps (kein Programm auf dem Stick)
       probe     Machbarkeitstest (bin/probe), analyse: dazu Flash-Kopie (nur lesen)
       notfall   Bildschirm/Knopf zurueck, Sperre weg;  uninstall: dazu alles vom CIC entfernen
DIR enthaelt die CIC-Programme: cicapps, probe, doom (+ freedoom1.wad oder eigene DOOM*.WAD).
Jeder Stick wird mit tools/stick_check.py geprueft; bei Fehlern entsteht kein ZIP.
"""
import argparse
import datetime
import io
import json
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cic_lib  # noqa: E402
import cicenc  # noqa: E402
import stick_check  # noqa: E402

README = {"en": (cic_lib.ROOT / "stick" / "README.tmpl.txt").read_text(encoding="utf-8"),
          "de": (cic_lib.ROOT / "stick" / "README.de.tmpl.txt").read_text(encoding="utf-8")}
MODES = ("apps", "start", "probe", "analyse", "notfall", "uninstall")
MODE_NAME = {"en": {"apps": "app stick", "start": "start stick", "probe": "test stick", "analyse": "analysis stick",
                    "notfall": "emergency stick", "uninstall": "uninstall stick"},
             "de": {"apps": "App-Stick", "start": "Start-Stick", "probe": "Test-Stick", "analyse": "Analyse-Stick",
                    "notfall": "Notfall-Stick", "uninstall": "Deinstallations-Stick"}}
WADS = ("DOOM2.WAD", "DOOM.WAD", "DOOM1.WAD", "doom2.wad", "doom.wad", "doom1.wad", "freedoom1.wad")
MODE_TEXT = {"en": {"start": "start stick (starts the apps installed on the CIC)", "probe": "test stick (15 s test image)",
                    "analyse": "analysis stick (test + read-only copy of the CIC flash)", "notfall": "emergency stick",
                    "uninstall": "uninstall stick (removes CIC Apps from the CIC)"},
             "de": {"start": "Start-Stick (startet die installierten Apps)", "probe": "Test-Stick (15 s Testbild)",
                    "analyse": "Analyse-Stick (Test + Kopie des CIC-Flash, nur lesen)", "notfall": "Notfall-Stick",
                    "uninstall": "Deinstallations-Stick (entfernt CIC Apps vom CIC)"}}


def _elf(path: Path) -> bytes:
    data = path.read_bytes()
    info = cic_lib.elf_info(data)
    if not info["ok"]:
        raise SystemExit(f"{path}: kein SH4-Programm ({info['why']})")
    return data


def build(bin_dir: Path, out: Path, app_ids, notfall: bool = False, probe: bool = False, analyse: bool = False,
          mode: str = None, pictures: Path = None, lang: str = "en") -> dict:
    mode = mode or ("analyse" if analyse else "probe" if probe else "notfall" if notfall else "apps")
    if mode not in MODES:
        raise SystemExit(f"Unbekannter Modus {mode}")
    if lang not in ("en", "de"):
        raise SystemExit(f"Unbekannte Sprache {lang}")
    catalog = cic_lib.build_catalog()
    by_id = {a["id"]: a for a in catalog["apps"]}
    if app_ids == ["all"]:
        app_ids = [a["id"] for a in catalog["apps"]]
    unknown = [a for a in app_ids if a not in by_id]
    if unknown:
        raise SystemExit("Unbekannte Apps: " + ", ".join(unknown))
    files = {}
    chosen = []
    if mode == "apps":
        if not (bin_dir / "cicapps").is_file():
            raise SystemExit(f"CIC-Programm fehlt: {bin_dir / 'cicapps'} (siehe docs/BUILD.md)")
        files["CICAPPS/bin/cicapps"] = _elf(bin_dir / "cicapps")
        chosen = [a for a in app_ids if a != "doom"]
        if "doom" in app_ids:
            wad = next((bin_dir / w for w in WADS if (bin_dir / w).is_file()), None)
            if (bin_dir / "doom").is_file() and wad:
                files["CICAPPS/bin/doom"] = _elf(bin_dir / "doom")
                files[f"CICAPPS/doom/{wad.name}"] = wad.read_bytes()
                chosen.append("doom")
            else:
                print("Hinweis: Doom-Programm/WAD fehlt - Doom nicht auf dem Stick", file=sys.stderr)
        if not chosen:
            raise SystemExit("Keine App gewählt")
        if pictures and "bilder" in chosen:
            for f in sorted(pictures.glob("*.gif")) + sorted(pictures.glob("*.GIF")):
                files[f"CICAPPS/bilder/{f.name}"] = f.read_bytes()
    elif mode in ("probe", "analyse"):
        if not (bin_dir / "probe").is_file():
            raise SystemExit(f"Testprogramm fehlt: {bin_dir / 'probe'}")
        files["CICAPPS/bin/probe"] = _elf(bin_dir / "probe")
    elif mode in ("notfall", "uninstall"):
        prog = "cicapps" if (bin_dir / "cicapps").is_file() else "probe" if (bin_dir / "probe").is_file() else None
        if prog:
            files[f"CICAPPS/bin/{prog}"] = _elf(bin_dir / prog)
        elif mode == "notfall":
            raise SystemExit("Notfall-Stick braucht cicapps oder probe")
    version = catalog["stick_version"]
    plain = (cic_lib.ROOT / "stick" / "copie_scr.tmpl.sh").read_text(encoding="utf-8")
    plain = plain.replace("@VERSION@", version).replace("@MODE@", mode)
    files["copie_scr.sh"] = cicenc.transform(plain.encode("utf-8"))
    built = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
    manifest = [f"stick={version}", f"mode={mode}", f"lang={lang}", f"built={built}"]
    if mode == "apps":
        manifest += [f"has={a['id']}|{a['version']}" for a in catalog["apps"] if a["id"] != "doom"]
        if "doom" in chosen:
            manifest.append(f"has=doom|{by_id['doom']['version']}")
        manifest += [f"app={a}|{by_id[a]['version']}" for a in [x["id"] for x in catalog["apps"]] if a in chosen]
    files["CICAPPS/MANIFEST.TXT"] = ("\n".join(manifest) + "\n").encode("ascii")
    names = ", ".join(by_id[a]["name"] for a in [x["id"] for x in catalog["apps"]] if a in chosen) if chosen else MODE_TEXT[lang][mode]
    files["CICAPPS/README.TXT"] = README[lang].format(version=version, mode=MODE_NAME[lang][mode], apps=names).encode("utf-8")
    sums = "".join(f"{cic_lib.sha256(d)}  {n}\n" for n, d in sorted(files.items()))
    files["CICAPPS/SHA256.TXT"] = sums.encode("ascii")
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for name in sorted(files):
            zi = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0o644 << 16
            z.writestr(zi, files[name])
        for d in ("CICAPPS/LOG/", "CICAPPS/data/"):
            zi = zipfile.ZipInfo(d, date_time=(2026, 1, 1, 0, 0, 0))
            zi.external_attr = (0o40755 << 16) | 0x10  # wie docs/stickbuilder.js: Ordner muessen sich oeffnen lassen
            z.writestr(zi, b"")
    problems = stick_check.check_zip_bytes(buf.getvalue())
    if problems:
        raise SystemExit("Stick-Pruefung fehlgeschlagen:\n  " + "\n  ".join(problems))
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(buf.getvalue())
    return {"zip": str(out), "size": out.stat().st_size, "apps": [a for a in [x["id"] for x in catalog["apps"]] if a in chosen],
            "mode": mode, "version": version, "sha256": cic_lib.sha256(buf.getvalue())}


def main(argv) -> int:
    ap = argparse.ArgumentParser(description="Stick-ZIP fuer CIC Apps bauen")
    ap.add_argument("--bin", required=True, type=Path)
    ap.add_argument("--out", required=True, type=Path)
    ap.add_argument("--apps", default="all")
    ap.add_argument("--mode", default="apps", choices=MODES)
    ap.add_argument("--notfall", action="store_true", help="= --mode notfall")
    ap.add_argument("--probe", action="store_true", help="= --mode probe")
    ap.add_argument("--analyse", action="store_true", help="= --mode analyse")
    ap.add_argument("--pictures", type=Path, help="GIF-Bilder fuer den Bilderrahmen")
    ap.add_argument("--lang", default="en", choices=("en", "de"), help="Sprache im Auto")
    a = ap.parse_args(argv)
    mode = "analyse" if a.analyse else "probe" if a.probe else "notfall" if a.notfall else a.mode
    res = build(a.bin, a.out, a.apps.split(","), mode=mode, pictures=a.pictures, lang=a.lang)
    print(json.dumps(res, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
