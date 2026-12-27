#!/usr/bin/env python3
"""Freier Bau fuer das CIC mit Debian-GCC (sh4-linux-gnu, lokal entpackt): Machbarkeitstest "probe" und,
mit --cicapps, das App-Programm "cicapps" (Menue und alle Apps ausser Doom).

Erzeugt ein QNX-6.3-SH4-Programm OHNE QNX-SDK: eigener Startcode (start.S), Ersatzbibliotheken nur zum
Linken (stubs.txt), Lader /usr/lib/ldqnx.so.2, SysV-Hash, Ladeadresse 0x08040000 (wie QNX-Programme).
QNX-Werte: include/qnx63.h (Nachweise in docs/QNX_VALUES.md), Linux-Header sind ausgeschlossen.
Ob es auf dem CIC laeuft, ist VERMUTUNG bis zum Auto-Test (docs/TESTING.md, Test 1).

  python3 tools/qnxfree/build_probe.py [--cicapps] [--tc TOOLCHAIN_ROOT] [--out DIR]
"""
import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import build_cic  # noqa: E402
import cic_lib  # noqa: E402

DEF_TC = Path("/mnt/bmw-data/Projekte/CIC-Arbeit/toolchain/root")
SRC = ["base/cic/probe.c", "base/status.c", "base/cic/hmi_read.c", "base/cic/hmi_data.c", "base/cic/knob_core.c", "base/cic/screen_cic.c", "base/gfx.c", "base/font.c", "base/font_data.c", "base/fmt.c", "base/imath.c"]


def run(cmd, env):
    r = subprocess.run([str(c) for c in cmd], env=env, capture_output=True, text=True)
    if r.returncode:
        raise SystemExit(f"Fehler: {' '.join(map(str, cmd))}\n{r.stdout}{r.stderr}")
    return r.stdout


def stubs(tc, env, out: Path):
    libs, cur = {}, None
    for line in (HERE / "stubs.txt").read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        m = re.fullmatch(r"\[(.+)\]", line)
        if m:
            cur = m.group(1)
            libs[cur] = []
        else:
            libs[cur].append(line)
    paths = []
    for soname, syms in libs.items():
        asm = out / (soname + ".s")
        body = ["\t.text", "\t.align 2"]
        for s in syms:
            body += [f"\t.global {s}", f"\t.type {s}, @function", f"{s}:", "\trts", "\tnop"]
        asm.write_text("\n".join(body) + "\n", encoding="ascii")
        obj = out / (soname + ".o")
        so = out / soname
        run([tc / "usr/bin/sh4-linux-gnu-as", "-little", "-o", obj, asm], env)
        run([tc / "usr/bin/sh4-linux-gnu-ld", "-EL", "-shared", "--hash-style=sysv", "-soname", soname, "-o", so, obj], env)
        paths.append(so)
    return paths


def neutralize_gnu_stack(exe: Path) -> None:
    """PT_GNU_STACK (0x6474e551) -> PT_NULL: QNX-Programme haben diesen Eintrag nicht; PT_NULL ignoriert jeder Lader."""
    d = bytearray(exe.read_bytes())
    phoff = int.from_bytes(d[28:32], "little")
    phentsize = int.from_bytes(d[42:44], "little")
    phnum = int.from_bytes(d[44:46], "little")
    for i in range(phnum):
        o = phoff + i * phentsize
        if int.from_bytes(d[o:o + 4], "little") == 0x6474E551:
            d[o:o + 4] = (0).to_bytes(4, "little")
    exe.write_bytes(bytes(d))


HEADERS = ["devctl.h", "dlfcn.h", "spawn.h", "sys/wait.h", "dirent.h", "errno.h", "fcntl.h", "pthread.h", "sched.h", "signal.h", "stdio.h", "stdlib.h",
           "string.h", "time.h", "unistd.h", "sys/mman.h", "sys/procfs.h", "sys/stat.h", "sys/types.h"]
RELOCS = ("R_SH_JMP_SLOT", "R_SH_GLOB_DAT", "R_SH_RELATIVE", "R_SH_COPY", "R_SH_DIR32")


def headers(out: Path) -> Path:
    """Standardnamen (<fcntl.h> ...) auf qnx63.h umleiten."""
    inc = out / "inc"
    for h in HEADERS:
        f = inc / h
        f.parent.mkdir(parents=True, exist_ok=True)
        f.write_text('#include "qnx63.h"\n', encoding="ascii")
    return inc


def check(info: str, data: bytes, allowed) -> list:
    problems = []
    if "ldqnx.so.2" not in info:
        problems.append("kein QNX-Lader")
    if "GNU_STACK" in info or "GNU_RELRO" in info or "GNU_EH_FRAME" in info:
        problems.append("GNU-Programmkopf vorhanden")
    if "GNU_HASH" in info or "VERNEED" in info or "VERSYM" in info:
        problems.append("GNU-Hash oder Symbolversionen (kennt ldqnx 6.3 vermutlich nicht)")
    for t in sorted(set(re.findall(r"\bR_SH_[A-Z0-9_]+", info))):
        if t not in RELOCS:
            problems.append(f"Relokation {t}")
    for need in ("libc.so.2", "libgf.so.1", "libproject_qnxapp_collect_srvlayermanager_client.so"):
        if f"[{need}]" not in info:
            problems.append(f"NEEDED {need} fehlt")
    if "0x08040000" not in info:
        problems.append("Ladeadresse nicht 0x08040000")
    for s in re.findall(r" UND +(\S+)", info):
        if s not in allowed:
            problems.append(f"Symbol {s} nicht belegt")
    if not cic_lib.elf_info(data)["ok"]:
        problems.append("kein SH4-ELF")
    return problems


def main(argv) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--tc", type=Path, default=DEF_TC)
    ap.add_argument("--out", type=Path, default=ROOT / "out" / "qnxfree")
    ap.add_argument("--cicapps", action="store_true", help="auch das App-Programm bauen")
    a = ap.parse_args(argv)
    tc = a.tc
    gcc = tc / "usr/bin/sh4-linux-gnu-gcc-14"
    if not gcc.exists():
        print(f"SH4-GCC fehlt unter {tc}", file=sys.stderr)
        return 2
    env = dict(os.environ)
    env["LD_LIBRARY_PATH"] = str(tc / "usr/lib/aarch64-linux-gnu")
    (a.out / "stubs").mkdir(parents=True, exist_ok=True)
    libs = stubs(tc, env, a.out / "stubs")
    allowed = {l.strip() for l in (HERE / "stubs.txt").read_text(encoding="utf-8").splitlines() if l.strip() and l[0] not in "#["}
    ver = cic_lib.stick_version()
    base = ["-m4", "-ml", "-B", f"{tc}/usr/lib/gcc-cross/sh4-linux-gnu/14/", "-B", f"{tc}/usr/sh4-linux-gnu/bin/"]
    cflags = base + ["-Os", "-std=gnu99", "-ffreestanding", "-fno-builtin", "-fno-pic", "-fno-asynchronous-unwind-tables",
                     "-fno-stack-protector", "-fno-strict-aliasing", "-Wall", "-Werror", "-Wno-unused-parameter",
                     "-nostdinc", "-U_FILE_OFFSET_BITS", "-U_TIME_BITS", "-U__linux__", "-D_QNX_SOURCE",
                     "-isystem", tc / "usr/lib/gcc-cross/sh4-linux-gnu/14/include", "-isystem", headers(a.out),
                     "-isystem", HERE / "include", f"-I{ROOT}/base", f"-I{ROOT}/apps",
                     f'-DPROBE_VERSION="{ver}"', f'-DCICAPPS_VERSION="{ver}"']
    ldflags = ["-nostdlib", "-nostartfiles", "-Wl,-e,_start", "-Wl,--dynamic-linker=/usr/lib/ldqnx.so.2",
               "-Wl,--hash-style=sysv", "-Wl,-Ttext-segment=0x08040000", "-Wl,-z,max-page-size=0x1000",
               "-Wl,-z,common-page-size=0x1000", "-Wl,-z,norelro", "-Wl,--build-id=none", "-Wl,--no-eh-frame-hdr",
               "-Wl,--export-dynamic-symbol=__fpscr_values", "-Wl,--export-dynamic-symbol=__set_fpscr",
               "-Wl,--export-dynamic-symbol=_btext", "-Wl,--no-as-needed"]
    start = a.out / "start.o"
    run([gcc] + base + ["-c", HERE / "start.S", "-o", start], env)
    libgcc = run([gcc] + base + ["-print-libgcc-file-name"], env).strip()
    progs = {"probe": SRC}
    if a.cicapps:
        apps = sorted(str(p.relative_to(ROOT)) for p in (ROOT / "apps").glob("*/*.c"))
        progs["cicapps"] = build_cic.CORE + apps + ["base/cic/main_cic.c", "base/cic/knob_core.c", "base/cic/hmi_read.c", "base/cic/hmi_data.c", "base/cic/screen_cic.c", "base/cic/net_cic.c"]
    rc = 0
    for name, srcs in progs.items():
        objs = [start]
        for s in srcs:
            o = a.out / "obj" / (s.replace("/", "_")[:-2] + ".o")
            o.parent.mkdir(exist_ok=True)
            run([gcc] + cflags + ["-c", ROOT / s, "-o", o], env)
            objs.append(o)
        exe = a.out / name
        run([gcc] + base + ldflags + ["-o", exe] + objs + libs + [libgcc], env)
        run([tc / "usr/bin/sh4-linux-gnu-strip", "--strip-unneeded", exe], env)
        neutralize_gnu_stack(exe)
        info = run([tc / "usr/bin/sh4-linux-gnu-readelf", "-W", "-h", "-l", "-d", "-r", "--dyn-syms", "-V", exe], env)
        (a.out / (name + ".readelf.txt")).write_text(info, encoding="utf-8")
        data = exe.read_bytes()
        problems = check(info, data, allowed)
        if problems:
            print(f"{name} gebaut, aber Pruefung: " + "; ".join(problems), file=sys.stderr)
            rc = 1
        else:
            print(f"{name}: {exe} ({len(data)} Bytes), sha256 {cic_lib.sha256(data)}")
    return rc


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
