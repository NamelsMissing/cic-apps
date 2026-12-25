#!/usr/bin/env python3
"""Stellt die Store-Seite zusammen: store/* + cic-repo.json + out/previews -> out/store."""
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cic_lib  # noqa: E402

ROOT = cic_lib.ROOT
OUT = ROOT / "out" / "store"


def main() -> int:
    prev = ROOT / "out" / "previews"
    if not (prev / "index.json").exists():
        print("Vorschaubilder fehlen: make previews", file=sys.stderr)
        return 2
    if OUT.exists():
        shutil.rmtree(OUT)
    shutil.copytree(ROOT / "store", OUT)
    (OUT / "cic-repo.json").write_text(cic_lib.catalog_text(), encoding="utf-8")
    shutil.copytree(prev, OUT / "previews")
    print(f"Store: {OUT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
