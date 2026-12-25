#!/usr/bin/env python3
"""Webseite des Telefon-Terminals als C-Text: apps/telefon/page.html -> apps/telefon/page_data.c.
  python3 tools/gen_page.py [--check]
"""
import sys
from pathlib import Path

D = Path(__file__).resolve().parent.parent / "apps" / "telefon"


def make() -> str:
    data = (D / "page.html").read_bytes()
    out = ["/* page_data.c: erzeugt von tools/gen_page.py aus page.html - nicht von Hand aendern */", '#include "termsrv.h"', "",
           "const char g_term_page[] ="]
    for line in data.splitlines(keepends=True):
        for i in range(0, len(line), 96):
            s = ""
            for b in line[i:i + 96]:
                ch = chr(b)
                s += "\\n" if ch == "\n" else "\\" + ch if ch in '"\\?' else ch if 32 <= b < 127 else "\\%03o" % b
            out.append(f'    "{s}"')
    out[-1] += ";"
    out += [f"const int g_term_page_len = {len(data)};", ""]
    return "\n".join(out)


if __name__ == "__main__":
    f = D / "page_data.c"
    if "--check" in sys.argv:
        ok = f.exists() and f.read_text(encoding="ascii") == make()
        print("page_data.c aktuell" if ok else "page_data.c veraltet: python3 tools/gen_page.py")
        sys.exit(0 if ok else 1)
    f.write_text(make(), encoding="ascii")
    print(f"{f}: {len(f.read_bytes())} Bytes")
