#!/usr/bin/env python3
"""Kodiert/dekodiert copie_scr.sh fuer den CIC-Stickstart (eigene Umsetzung des bekannten Verfahrens).

Verfahren (aus der Beschreibung in WISSEN_CIC.md, kein uebernommener Code): jedes Byte wird mit dem
unteren Byte eines 32-Bit-Zustands verknuepft (XOR). Der Zustand startet bei 0x001BE3AC und wird vor
jedem Byte einmal weitergeschaltet: um 1 Bit nach rechts rotieren, Bits 16..23 addieren, Bits 8..15
um 16 nach links verschoben abziehen. Kodieren und Dekodieren sind dieselbe Operation.

Aufruf:  python3 tools/cicenc.py EINGABE AUSGABE
"""
import sys
from pathlib import Path

START = 0x001BE3AC
M32 = 0xFFFFFFFF


def _advance(state: int) -> int:
    rot = ((state >> 1) | (state << 31)) & M32
    added = (rot + ((rot >> 16) & 0xFF)) & M32
    return (added - (((added >> 8) & 0xFF) << 16)) & M32


def transform(data: bytes) -> bytes:
    out = bytearray(len(data))
    state = START
    for i, b in enumerate(data):
        state = _advance(state)
        out[i] = b ^ (state & 0xFF)
    return bytes(out)


def main(argv) -> int:
    if len(argv) != 3:
        print(__doc__.strip().splitlines()[-1], file=sys.stderr)
        return 2
    src, dst = Path(argv[1]), Path(argv[2])
    if src.resolve() == dst.resolve():
        print("Eingabe und Ausgabe muessen verschieden sein.", file=sys.stderr)
        return 2
    dst.write_bytes(transform(src.read_bytes()))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
