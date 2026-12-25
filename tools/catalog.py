#!/usr/bin/env python3
"""Schreibt cic-repo.json (App-Katalog, Gegenstueck zu mgu-repo.json) aus apps/*/app.ini.

  python3 tools/catalog.py          -> Datei neu schreiben
  python3 tools/catalog.py --check  -> nur pruefen, ob die Datei aktuell ist (Exit 1 wenn nicht)
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cic_lib  # noqa: E402


def main(argv) -> int:
    text = cic_lib.catalog_text()
    if "--check" in argv:
        cur = cic_lib.CATALOG.read_text(encoding="utf-8") if cic_lib.CATALOG.exists() else ""
        if cur != text:
            print("cic-repo.json ist nicht aktuell: python3 tools/catalog.py", file=sys.stderr)
            return 1
        return 0
    cic_lib.CATALOG.write_text(text, encoding="utf-8")
    print(f"{cic_lib.CATALOG.name}: {len(cic_lib.load_apps())} Apps")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
