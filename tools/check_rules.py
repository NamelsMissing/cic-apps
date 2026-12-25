#!/usr/bin/env python3
"""Regelpruefung des Quellcodes (Teil von 'make test').

- Kein Gleitkomma (float/double) im CIC-Code (base, launcher, apps): das CIC bekommt nur Ganzzahl-Code.
- /proc/<pid>/as nur lesend; kein Schreiben in fremde Prozesse; kein /dev/fs0 im C-Code.
- Version und Name jeder App: app.ini == C-Quelle; Flags (alpha, parked, external) passen.
- cic-repo.json ist aktuell.
- Keine verbotenen Dateien im Repo-Baum (Schluessel, Firmware, Images).
"""
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cic_lib  # noqa: E402

ROOT = cic_lib.ROOT
errors = []


def c_files():
    for d in ("base", "launcher", "apps"):
        for p in sorted((ROOT / d).rglob("*.c")) + sorted((ROOT / d).rglob("*.h")):
            if p.name in ("font_data.c",):
                continue
            yield p


def strip_comments(t: str) -> str:
    t = re.sub(r"/\*.*?\*/", " ", t, flags=re.S)
    t = re.sub(r"//[^\n]*", " ", t)
    return re.sub(r'"(\\.|[^"\\])*"', '""', t)


for p in c_files():
    code = strip_comments(p.read_text(encoding="utf-8"))
    rel = p.relative_to(ROOT)
    if re.search(r"\b(float|double)\b", code):
        errors.append(f"{rel}: Gleitkomma im CIC-Code")
    if "fs0" in code:
        errors.append(f"{rel}: /dev/fs0 im Code")
    if re.search(r"O_(RDWR|WRONLY)[^;]*/proc|/proc[^;]*O_(RDWR|WRONLY)", code):
        errors.append(f"{rel}: /proc schreibend geoeffnet")

main_cic = (ROOT / "base/cic/main_cic.c").read_text(encoding="utf-8")
if re.search(r"\bwrite\s*\(\s*fd\b|\bpwrite\b", strip_comments(main_cic)):
    errors.append("base/cic/main_cic.c: Schreiben auf den HmiMain-Deskriptor")
if "->write" in (ROOT / "base/cic/knob_core.c").read_text(encoding="utf-8"):
    errors.append("knob_core.c: Schreibzugriff")

FLAG = {"APP_ALPHA": 2, "APP_PARKED": 1, "APP_EXTERNAL": 8}
for app in cic_lib.load_apps():
    srcs = list((ROOT / "apps" / app["id"]).glob("*.c"))
    text = "\n".join(s.read_text(encoding="utf-8") for s in srcs)
    m = re.search(r'#define\s+\w+_VERSION\s+"([^"]+)"', text)
    if not m or m.group(1) != app["version"]:
        errors.append(f"{app['id']}: Version app.ini {app['version']} != C {m.group(1) if m else '?'}")
    d = re.search(r"const app_def g_app_\w+\s*=\s*\{([^;]*)\};", text, re.S)
    if not d:
        errors.append(f"{app['id']}: app_def fehlt")
        continue
    body = d.group(1)
    if f'"{app["name"]}"' not in body:
        errors.append(f"{app['id']}: Name app.ini '{app['name']}' nicht in app_def")
    for key, want in (("APP_ALPHA", app["stage"] == "alpha"), ("APP_PARKED", app["parked"]), ("APP_EXTERNAL", app["external"])):
        if (key in body) != want:
            errors.append(f"{app['id']}: {key} passt nicht zu app.ini")

r = subprocess.run([sys.executable, "-I", str(ROOT / "tools/catalog.py"), "--check"], capture_output=True, text=True)
if r.returncode:
    errors.append(r.stderr.strip())

tracked = subprocess.run(["git", "ls-files", "--others", "--cached", "--exclude-standard"], cwd=ROOT, capture_output=True, text=True).stdout.split()
for name in tracked:
    for pat in cic_lib.FORBIDDEN_FILES:
        if re.search(pat, name, re.I):
            errors.append(f"verbotene Datei im Repo: {name}")

if errors:
    print("Regelpruefung: FEHLER\n  " + "\n  ".join(errors))
    sys.exit(1)
print("Regelpruefung ok")
