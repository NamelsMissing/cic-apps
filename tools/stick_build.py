#!/usr/bin/env python3
"""Baut ein Stick-ZIP fuer das CIC (Weg A): copie_scr.sh (kodiert) + CICAPPS/ mit Programm, Manifest,
Pruefsummen und Anleitung. Nichts davon wird auf dem CIC installiert.

  python3 tools/stick_build.py --bin DIR --out STICK.zip [--apps all|id,id,...] [--notfall | --probe]

--probe: Machbarkeitstest (nur das Programm "probe": Hallo-Ausgabe und 15 s Testbild), siehe docs/AUTO_CHECKLISTE.md.

DIR enthaelt die CIC-Programme: cicapps (Pflicht), freedoom + freedoom1.wad (nur fuer Freedoom).
Der Stick wird danach mit tools/stick_check.py geprueft; bei Fehlern entsteht kein ZIP.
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

LIESMICH = """CIC Apps - Stick {version} ({mode})
==============================

So geht's:
1. Inhalt dieses ZIP in die Wurzel eines FAT32-Sticks kopieren (MBR, 4-32 GB).
2. Auto im Stand, Zuendung an. CIC vollstaendig hochfahren lassen.
3. Stick ins Handschuhfach-USB stecken. Das CIC startet copie_scr.sh.
4. Bedienung: Drehen = Auswahl, Druecken = Start, lang Druecken = zurueck/Ende.
   Nach 2 Minuten ohne Eingabe gibt CIC Apps den Bildschirm von selbst zurueck.
5. Abbruch jederzeit: Stick abziehen. Notfalls CIC neu starten (Ein/Aus lange druecken).

Es wird nichts installiert und nichts am CIC geaendert. Protokolle: CICAPPS/LOG/.
Enthaltene Apps: {apps}
"""


def build(bin_dir: Path, out: Path, app_ids, notfall: bool = False, probe: bool = False) -> dict:
    catalog = cic_lib.build_catalog()
    by_id = {a["id"]: a for a in catalog["apps"]}
    if app_ids == ["all"]:
        app_ids = [a["id"] for a in catalog["apps"]]
    unknown = [a for a in app_ids if a not in by_id]
    if unknown:
        raise SystemExit("Unbekannte Apps: " + ", ".join(unknown))
    files = {}
    prog = "probe" if probe else "cicapps"
    if notfall and not (bin_dir / "cicapps").is_file() and (bin_dir / "probe").is_file():
        prog = "probe"  # Notfall-Stick geht auch mit dem Testprogramm ("probe restore")
    cic = bin_dir / prog
    if not cic.is_file():
        raise SystemExit(f"CIC-Programm fehlt: {cic} (erst CIC-Build, siehe docs/BAUEN.md)")
    data = cic.read_bytes()
    info = cic_lib.elf_info(data)
    if not info["ok"]:
        raise SystemExit(f"{cic}: kein SH4-Programm ({info['why']})")
    files[f"CICAPPS/bin/{prog}"] = data
    chosen = [] if (notfall or probe) else list(app_ids)
    if "freedoom" in chosen:
        fd, wad = bin_dir / "freedoom", bin_dir / "freedoom1.wad"
        if fd.is_file() and wad.is_file():
            fdata = fd.read_bytes()
            if not cic_lib.elf_info(fdata)["ok"]:
                raise SystemExit(f"{fd}: kein SH4-Programm")
            files["CICAPPS/bin/freedoom"] = fdata
            files["CICAPPS/data/freedoom1.wad"] = wad.read_bytes()
        else:
            chosen.remove("freedoom")
            print("Hinweis: Freedoom-Programm/WAD fehlt - App nicht auf dem Stick", file=sys.stderr)
    version = catalog["stick_version"]
    mode = "probe" if probe else "notfall" if notfall else "apps"
    plain = (cic_lib.ROOT / "stick" / "copie_scr.tmpl.sh").read_text(encoding="utf-8")
    plain = plain.replace("@VERSION@", version).replace("@MODE@", mode)
    files["copie_scr.sh"] = cicenc.transform(plain.encode("utf-8"))
    built = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
    manifest = [f"stick={version}", f"mode={mode}", f"built={built}"]
    manifest += [f"app={a}|{by_id[a]['version']}" for a in chosen]
    files["CICAPPS/MANIFEST.TXT"] = ("\n".join(manifest) + "\n").encode("ascii")
    names = ", ".join(by_id[a]["name"] for a in chosen) if chosen else ("keine (Machbarkeitstest: Hallo + Testbild)" if probe else "keine (Notfall-Stick)")
    files["CICAPPS/LIESMICH.TXT"] = LIESMICH.format(version=version, mode=mode, apps=names).encode("utf-8")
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
            if not any(n.startswith(d) for n in files):
                z.writestr(zipfile.ZipInfo(d, date_time=(2026, 1, 1, 0, 0, 0)), b"")
    problems = stick_check.check_zip_bytes(buf.getvalue())
    if problems:
        raise SystemExit("Stick-Pruefung fehlgeschlagen:\n  " + "\n  ".join(problems))
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(buf.getvalue())
    return {"zip": str(out), "size": out.stat().st_size, "apps": chosen, "mode": mode, "version": version,
            "sha256": cic_lib.sha256(buf.getvalue())}


def main(argv) -> int:
    ap = argparse.ArgumentParser(description="Stick-ZIP fuer CIC Apps bauen")
    ap.add_argument("--bin", required=True, type=Path)
    ap.add_argument("--out", required=True, type=Path)
    ap.add_argument("--apps", default="all")
    ap.add_argument("--notfall", action="store_true")
    ap.add_argument("--probe", action="store_true")
    a = ap.parse_args(argv)
    res = build(a.bin, a.out, a.apps.split(","), a.notfall, a.probe)
    print(json.dumps(res, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
