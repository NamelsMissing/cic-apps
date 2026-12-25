#!/usr/bin/env python3
"""Lokale Vorschau der Store-Seite docs/ (dieselbe Seite wie auf GitHub Pages; der Stick entsteht im Browser).

  python3 tools/store_server.py [--host 127.0.0.1] [--port 8795]
"""
import argparse
import functools
import sys
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main(argv) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=8795)
    a = ap.parse_args(argv)
    handler = functools.partial(SimpleHTTPRequestHandler, directory=str(ROOT / "docs"))
    print(f"CIC App-Store (lokal): http://{a.host}:{a.port}/", flush=True)
    ThreadingHTTPServer((a.host, a.port), handler).serve_forever()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
