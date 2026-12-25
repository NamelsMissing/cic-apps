#!/usr/bin/env python3
"""Kleiner Store-Server (nur Python-Standardbibliothek): zeigt out/store und baut Stick-ZIPs.

  python3 tools/store_server.py [--host 127.0.0.1 --host 100.x.y.z] [--port 8795]
                                [--bin DIR] [--sticks DIR]

  GET  /                 Store-Seite (out/store)
  GET  /api/status       ob das CIC-Programm vorliegt
  POST /api/stick        {"apps": [...], "notfall": false} -> baut ZIP, Antwort mit Download-Pfad
  GET  /sticks/<datei>   fertiges ZIP

Es werden nur bekannte App-Kennungen angenommen; Dateinamen erzeugt der Server selbst.
"""
import argparse
import json
import re
import sys
import threading
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cic_lib  # noqa: E402
import stick_build  # noqa: E402

ROOT = cic_lib.ROOT
DEF_BIN = Path("/mnt/bmw-data/Projekte/CIC-Arbeit/build-out/cic/current")
DEF_STICKS = Path("/mnt/bmw-data/Projekte/CIC-Arbeit/build-out/sticks")
DEF_PROBE = Path("/mnt/bmw-data/Projekte/CIC-Arbeit/build-out/probe")
LOCK = threading.Lock()


class Handler(SimpleHTTPRequestHandler):
    server_version = "CicStore/0.1"

    def __init__(self, *a, **kw):
        super().__init__(*a, directory=str(ROOT / "out" / "store"), **kw)

    def log_message(self, fmt, *args):
        sys.stderr.write("%s %s\n" % (self.address_string(), fmt % args))

    def send_json(self, code, obj):
        body = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        cfg = self.server.cfg
        if self.path == "/api/status":
            b = cfg["bin"]
            return self.send_json(200, {
                "stick_version": cic_lib.stick_version(),
                "cic_bin": (b / "cicapps").is_file(),
                "freedoom": (b / "freedoom").is_file() and (b / "freedoom1.wad").is_file(),
                "probe": (cfg["probe"] / "probe").is_file(),
                "bin_dir": str(b),
            })
        m = re.fullmatch(r"/sticks/([A-Za-z0-9._-]+\.zip)", self.path)
        if m:
            f = cfg["sticks"] / m.group(1)
            if not f.is_file():
                return self.send_json(404, {"error": "nicht gefunden"})
            data = f.read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "application/zip")
            self.send_header("Content-Disposition", f'attachment; filename="{m.group(1)}"')
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return None
        return super().do_GET()

    def do_POST(self):
        cfg = self.server.cfg
        if self.path != "/api/stick":
            return self.send_json(404, {"error": "unbekannt"})
        n = int(self.headers.get("Content-Length") or 0)
        if n <= 0 or n > 4096:
            return self.send_json(400, {"error": "Anfrage zu gross oder leer"})
        try:
            req = json.loads(self.rfile.read(n))
            apps = [str(a) for a in req.get("apps", [])]
            notfall = bool(req.get("notfall"))
            probe = bool(req.get("probe"))
        except (ValueError, AttributeError):
            return self.send_json(400, {"error": "ungueltige Anfrage"})
        known = {a["id"] for a in cic_lib.load_apps()}
        if any(a not in known for a in apps) or (not apps and not notfall and not probe):
            return self.send_json(400, {"error": "unbekannte oder keine Apps"})
        if probe or (notfall and not (cfg["bin"] / "cicapps").is_file()):
            if not (cfg["probe"] / "probe").is_file():
                return self.send_json(409, {"error": "Testprogramm fehlt (tools/qnxfree/build_probe.py)"})
            tag = "test-machbarkeit" if probe else "notfall"
            name = f"cicapps-{cic_lib.stick_version()}-{tag}.zip"
            with LOCK:
                try:
                    res = stick_build.build(cfg["probe"], cfg["sticks"] / name, ["all"], notfall=notfall, probe=probe)
                except SystemExit as e:
                    return self.send_json(500, {"error": str(e)})
            return self.send_json(200, {"url": f"sticks/{name}", "file": name, "size": res["size"], "apps": [],
                                        "mode": res["mode"], "sha256": res["sha256"]})
        if not (cfg["bin"] / "cicapps").is_file():
            return self.send_json(409, {"error": "CIC-Programm fehlt noch: der QNX-Compiler ist offen (siehe STATUS). "
                                                  "Ohne CIC-Build kann kein Stick fuers Auto entstehen."})
        order = [a["id"] for a in cic_lib.load_apps() if a["id"] in apps]
        tag = "notfall" if notfall else f"{len(order)}apps"
        name = f"cicapps-{cic_lib.stick_version()}-{tag}-{cic_lib.sha256(','.join(order).encode())[:8]}.zip"
        with LOCK:
            try:
                res = stick_build.build(cfg["bin"], cfg["sticks"] / name, order or ["all"], notfall)
            except SystemExit as e:
                return self.send_json(500, {"error": str(e)})
        return self.send_json(200, {"url": f"sticks/{name}", "file": name, "size": res["size"], "apps": res["apps"],
                                    "sha256": res["sha256"]})


def main(argv) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", action="append")
    ap.add_argument("--port", type=int, default=8795)
    ap.add_argument("--bin", type=Path, default=DEF_BIN)
    ap.add_argument("--sticks", type=Path, default=DEF_STICKS)
    ap.add_argument("--probe", type=Path, default=DEF_PROBE)
    a = ap.parse_args(argv)
    if not (ROOT / "out" / "store" / "index.html").exists():
        print("Store-Seite fehlt: make store", file=sys.stderr)
        return 2
    a.sticks.mkdir(parents=True, exist_ok=True)
    cfg = {"bin": a.bin, "sticks": a.sticks, "probe": a.probe}
    servers = []
    for h in a.host or ["127.0.0.1"]:
        s = ThreadingHTTPServer((h, a.port), Handler)
        s.cfg = cfg
        servers.append(s)
        print(f"CIC App-Store: http://{h}:{a.port}/", flush=True)
    for s in servers[1:]:
        threading.Thread(target=s.serve_forever, daemon=True).start()
    servers[0].serve_forever()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
