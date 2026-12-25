#!/usr/bin/env python3
"""Fuellt die statische Store-Seite docs/ (GitHub Pages) mit den erzeugten Teilen:
cic-repo.json, Vorschaubilder (out/previews), Stick-Vorlagen und CIC-Programme (bin/ mit Pruefsummen).

  python3 tools/build_store.py [--bin DIR ...]   (Standard: out/qnxfree/probe und build-out/cic/current/cicapps)
"""
import argparse
import json
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cic_lib  # noqa: E402

ROOT = cic_lib.ROOT
SITE = ROOT / "docs"
CANDIDATES = {
    "probe": [ROOT / "out/qnxfree/probe"],
    "cicapps": [Path("/mnt/bmw-data/Projekte/CIC-Arbeit/build-out/cic/current/cicapps")],
}


def main(argv) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", type=Path, action="append", default=[])
    a = ap.parse_args(argv)
    prev = ROOT / "out" / "previews"
    if not (prev / "index.json").exists():
        print("Vorschaubilder fehlen: make previews", file=sys.stderr)
        return 2
    (SITE / "cic-repo.json").write_text(cic_lib.catalog_text(), encoding="utf-8")
    if (SITE / "previews").exists():
        shutil.rmtree(SITE / "previews")
    shutil.copytree(prev, SITE / "previews")
    (SITE / "stick").mkdir(exist_ok=True)
    for f in ("copie_scr.tmpl.sh", "README.tmpl.txt", "README.de.tmpl.txt"):
        shutil.copyfile(ROOT / "stick" / f, SITE / "stick" / f)
    bindir = SITE / "bin"
    bindir.mkdir(exist_ok=True)
    index = {"files": {}}
    for name, cands in CANDIDATES.items():
        cands = [d / name for d in a.bin] + cands
        src = next((c for c in cands if c.is_file()), None)
        dst = bindir / name
        if not src:
            if dst.exists():
                dst.unlink()
            continue
        data = src.read_bytes()
        info = cic_lib.elf_info(data)
        if not info["ok"]:
            raise SystemExit(f"{src}: {info['why']}")
        dst.write_bytes(data)
        index["files"][name] = {"size": len(data), "sha256": cic_lib.sha256(data)}
    (bindir / "index.json").write_text(json.dumps(index, indent=1) + "\n", encoding="utf-8")
    (SITE / ".nojekyll").write_text("", encoding="ascii")
    print(f"Store-Seite: {SITE} (Programme: {', '.join(index['files']) or 'keine'})")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
