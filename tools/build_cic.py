#!/usr/bin/env python3
"""CIC-Bau mit dem QNX-Momentics-6.3.0-SP3-Werkzeug (ntosh-gcc-3.3.5) - der bewaehrte Weg.

  QNX_HOST=... QNX_TARGET=... python3 tools/build_cic.py [--out DIR]

Baut cicapps (Menue + alle Apps) und probe (Machbarkeitstest). libgf und der Layer-Manager werden gegen
Ersatzbibliotheken gelinkt (nur Symbolnamen, tools/qnxfree/stubs.txt); auf dem CIC laedt QNX die echten.
Das QNX-SDK ist proprietaer: es gehoert nie ins Repo. Ergebnis: DIR/cicapps, DIR/probe, DIR/build-info.json.
"""
import argparse
import datetime
import json
import os
import platform
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cic_lib  # noqa: E402

ROOT = cic_lib.ROOT
EXE = ".exe" if platform.system() == "Windows" else ""
CORE = ["base/imath.c", "base/gfx.c", "base/font.c", "base/font_data.c", "base/fmt.c", "base/fileio.c", "base/log.c",
        "base/input.c", "base/vdata.c", "base/vdiag.c", "base/pkg.c", "base/qr.c", "base/sha256.c", "base/gif.c", "base/icon.c", "base/ui.c", "base/status.c", "base/backup.c", "base/boot.c", "base/shell.c", "apps/applist.c", "apps/logic.c", "apps/icons.c", "launcher/launcher.c", "launcher/manager.c"]
PROBE = ["base/cic/probe.c", "base/status.c", "base/cic/hmi_read.c", "base/cic/hmi_data.c", "base/cic/knob_core.c", "base/cic/screen_cic.c", "base/gfx.c", "base/font.c", "base/font_data.c", "base/fmt.c", "base/imath.c"]


class Tc:
    def __init__(self, host: Path, target: Path):
        self.bin = host / "usr" / "bin"
        self.env = dict(os.environ, QNX_HOST=str(host), QNX_TARGET=str(target))
        self.env["PATH"] = str(self.bin) + os.pathsep + self.env.get("PATH", "")
        if not (self.bin / ("ntosh-gcc-3.3.5" + EXE)).exists():
            raise SystemExit(f"ntosh-gcc-3.3.5 fehlt unter {self.bin} (QNX_HOST richtig?)")

    def run(self, tool, args):
        cmd = [str(self.bin / (tool + EXE))] + [str(a) for a in args]
        r = subprocess.run(cmd, env=self.env, capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(f"FEHLER {' '.join(cmd)}\n{r.stdout}{r.stderr}")
        return r.stdout


def stubs(t: Tc, out: Path):
    libs, cur = {}, None
    for line in (ROOT / "tools/qnxfree/stubs.txt").read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        m = re.fullmatch(r"\[(.+)\]", line)
        if m:
            cur = m.group(1)
            libs[cur] = []
        elif cur:
            libs[cur].append(line)
    paths = []
    for soname, syms in libs.items():
        if soname == "libc.so.2":
            continue  # die echte libc kommt aus dem SDK
        asm = out / (soname + ".s")
        asm.write_text("".join(f"\t.text\n\t.global {s}\n\t.type {s},@function\n{s}:\n\trts\n\tnop\n" for s in syms), encoding="ascii")
        t.run("ntosh-as", ["-little", "-o", out / (soname + ".o"), asm])
        t.run("ntosh-ld", ["-EL", "-shared", "-soname", soname, "-o", out / soname, out / (soname + ".o")])
        paths.append(out / soname)
    return paths


def compile_all(t: Tc, srcs, obj: Path, extra):
    objs = []
    for s in srcs:
        o = obj / (s.replace("/", "_")[:-2] + ".o")
        t.run("ntosh-gcc-3.3.5", ["-m4", "-ml", "-std=gnu99", "-D_QNX_SOURCE", "-Os", "-Wall", "-fno-strict-aliasing",
                                  f"-I{ROOT / 'base'}", f"-I{ROOT / 'apps'}"] + extra + ["-c", ROOT / s, "-o", o])
        objs.append(o)
    return objs


def main(argv) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=Path("/mnt/bmw-data/Projekte/CIC-Arbeit/build-out/cic/current"))
    a = ap.parse_args(argv)
    host, target = os.environ.get("QNX_HOST"), os.environ.get("QNX_TARGET")
    if not host or not target:
        print("QNX_HOST und QNX_TARGET setzen (QNX Momentics 6.3.0 SP3)", file=sys.stderr)
        return 2
    t = Tc(Path(host), Path(target))
    ver = cic_lib.stick_version()
    obj = a.out / "obj"
    (obj / "stubs").mkdir(parents=True, exist_ok=True)
    libs = stubs(t, obj / "stubs")
    apps = sorted(str(p.relative_to(ROOT)).replace("\\", "/") for p in (ROOT / "apps").glob("*/*.c"))
    cic_src = CORE + apps + ["base/cic/main_cic.c", "base/cic/knob_core.c", "base/cic/hmi_read.c", "base/cic/hmi_data.c", "base/cic/screen_cic.c", "base/cic/net_cic.c"]
    o1 = compile_all(t, cic_src, obj, [f'-DCICAPPS_VERSION="{ver}"'])
    t.run("ntosh-gcc-3.3.5", ["-m4", "-ml"] + o1 + libs + ["-o", a.out / "cicapps"])
    t.run("ntosh-strip", [a.out / "cicapps"])
    o2 = compile_all(t, PROBE, obj, [f'-DPROBE_VERSION="{ver}"'])
    t.run("ntosh-gcc-3.3.5", ["-m4", "-ml"] + o2 + libs + ["-o", a.out / "probe"])
    t.run("ntosh-strip", [a.out / "probe"])
    info = {"version": ver, "built": datetime.datetime.now().isoformat(timespec="seconds"), "toolchain": "QNX 6.3.0 SP3 ntosh-gcc-3.3.5"}
    for name in ("cicapps", "probe"):
        data = (a.out / name).read_bytes()
        e = cic_lib.elf_info(data)
        if not e["ok"]:
            raise SystemExit(f"{name}: {e['why']}")
        info[name] = {"size": len(data), "sha256": cic_lib.sha256(data)}
    (a.out / "build-info.json").write_text(json.dumps(info, indent=1), encoding="utf-8")
    print(json.dumps(info))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
