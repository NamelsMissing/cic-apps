#!/usr/bin/env python3
"""Erzeugt base/imath_tables.h: Sinus- und Arkustangens-Tabellen fuer Ganzzahl-Mathematik.

Auf dem CIC wird kein Gleitkomma benutzt; die Tabellen werden hier einmal berechnet.
Aufruf: python3 tools/gen_tables.py  (schreibt die Datei neu, Ergebnis ist deterministisch)
"""
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main() -> None:
    sin_tab = [round(math.sin(math.radians(d)) * 16384) for d in range(91)]
    # atan(i/256) in Zehntelgrad, i = 0..256
    atan_tab = [round(math.degrees(math.atan(i / 256.0)) * 10) for i in range(257)]
    out = ["/* Erzeugt von tools/gen_tables.py - nicht von Hand aendern. */",
           "#ifndef IMATH_TABLES_H", "#define IMATH_TABLES_H", "",
           "/* sin(Grad) * 16384, Grad = 0..90 */",
           "static const short k_sin_q14[91] = {"]
    for i in range(0, 91, 12):
        out.append("    " + ", ".join(str(v) for v in sin_tab[i:i + 12]) + ",")
    out.append("};")
    out.append("")
    out.append("/* atan(i/256) in Zehntelgrad, i = 0..256 */")
    out.append("static const short k_atan_d10[257] = {")
    for i in range(0, 257, 16):
        out.append("    " + ", ".join(str(v) for v in atan_tab[i:i + 16]) + ",")
    out.append("};")
    out.append("")
    out.append("#endif")
    (ROOT / "base" / "imath_tables.h").write_text("\n".join(out) + "\n", encoding="ascii")


if __name__ == "__main__":
    main()
