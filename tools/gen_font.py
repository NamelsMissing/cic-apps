#!/usr/bin/env python3
"""Erzeugt base/font_data.c aus den DejaVu-Schriften (freie Lizenz, siehe THIRD_PARTY_NOTICES.md).

Jede Schrift wird einmal gerastert (4 Bit Deckkraft je Pixel) und als C-Tabelle abgelegt.
Zeichenvorrat: ASCII 0x20-0x7E plus deutsche Umlaute, ss, Grad, Mittelpunkt, hoch 2, Durchschnitt (O mit Strich).
Aufruf: python3 tools/gen_font.py [--fontdir /usr/share/fonts/truetype/dejavu]
"""
import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent

LATIN = [c for c in range(0x20, 0x7F)] + [0xB0, 0xB2, 0xB7, 0xC4, 0xD6, 0xD8, 0xDC, 0xDF, 0xE4, 0xF6, 0xFC]
DIGITS = [ord(c) for c in " 0123456789:.,-+%/"]

# Name, Datei, Pixelgroesse, Zeichenvorrat
FONTS = [
    ("small", "DejaVuSans.ttf", 18, LATIN),
    ("body", "DejaVuSans.ttf", 24, LATIN),
    ("bodyb", "DejaVuSans-Bold.ttf", 24, LATIN),
    ("title", "DejaVuSans-Bold.ttf", 32, LATIN),
    ("large", "DejaVuSans-Bold.ttf", 52, LATIN),
    ("huge", "DejaVuSans-Bold.ttf", 128, DIGITS),
]


def render(path: Path, size: int, chars):
    font = ImageFont.truetype(str(path), size)
    ascent, descent = font.getmetrics()
    glyphs = []
    data = bytearray()
    for cp in chars:
        ch = chr(cp)
        adv = int(round(font.getlength(ch)))
        box = font.getbbox(ch)  # relativ zum Ursprung oben links (Ascent-Linie = 0 + ascent)
        x0, y0, x1, y1 = box
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        off = len(data) * 2  # in Halb-Bytes
        if w and h:
            img = Image.new("L", (w, h), 0)
            ImageDraw.Draw(img).text((-x0, -y0), ch, font=font, fill=255)
            px = list(img.getdata())
            nib = [min(15, (v + 8) // 17) for v in px]
            if len(nib) % 2:
                nib.append(0)
            for i in range(0, len(nib), 2):
                data.append(nib[i] | (nib[i + 1] << 4))
        glyphs.append((cp, adv, x0, y0, w, h, off))
    return ascent, descent, glyphs, bytes(data)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--fontdir", default="/usr/share/fonts/truetype/dejavu")
    args = ap.parse_args()
    fontdir = Path(args.fontdir)
    out = ["/* Erzeugt von tools/gen_font.py aus DejaVu-Schriften - nicht von Hand aendern.",
           " * DejaVu-Lizenz: siehe THIRD_PARTY_NOTICES.md */",
           '#include "font.h"', ""]
    names = []
    for name, file, size, chars in FONTS:
        ascent, descent, glyphs, data = render(fontdir / file, size, chars)
        names.append(name)
        out.append(f"/* {name}: {file} {size}px, {len(glyphs)} Zeichen, {len(data)} Bytes */")
        out.append(f"static const unsigned char k_{name}_bits[{max(1, len(data))}] = {{")
        if not data:
            out.append("    0,")
        for i in range(0, len(data), 24):
            out.append("    " + ",".join(str(b) for b in data[i:i + 24]) + ",")
        out.append("};")
        out.append(f"static const font_glyph k_{name}_glyphs[{len(glyphs)}] = {{")
        for cp, adv, x0, y0, w, h, off in glyphs:
            out.append(f"    {{{adv}, {x0}, {y0}, {w}, {h}, {off}}}, /* {cp:#04x} */")
        out.append("};")
        index = [255] * 256
        for i, g in enumerate(glyphs):
            index[g[0]] = i
        out.append(f"static const unsigned char k_{name}_index[256] = {{")
        for i in range(0, 256, 32):
            out.append("    " + ",".join(str(v) for v in index[i:i + 32]) + ",")
        out.append("};")
        out.append(f"static const font_def k_{name} = {{ k_{name}_glyphs, k_{name}_bits, k_{name}_index, "
                   f"{ascent + descent}, {ascent} }};")
        out.append("")
    out.append("const font_def *const g_fonts[FONT_COUNT] = {")
    out.append("    " + ", ".join(f"&k_{n}" for n in names))
    out.append("};")
    (ROOT / "base" / "font_data.c").write_text("\n".join(out) + "\n", encoding="ascii")


if __name__ == "__main__":
    main()
