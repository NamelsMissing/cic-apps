#!/usr/bin/env python3
"""Freier Bau des Machbarkeitstests "probe" fuer das CIC mit Debian-GCC (sh4-linux-gnu, lokal entpackt).

Erzeugt ein QNX-6.3-SH4-Programm OHNE QNX-SDK: eigener Startcode (start.S), Ersatzbibliotheken nur zum
Linken (stubs.txt), Lader /usr/lib/ldqnx.so.2, SysV-Hash, Ladeadresse 0x08040000 (wie QNX-Programme).
Ob es auf dem CIC laeuft, ist VERMUTUNG bis zum Auto-Test (docs/AUTO_CHECKLISTE.md, Test 1).

  python3 tools/qnxfree/build_probe.py [--tc TOOLCHAIN_ROOT] [--out DIR]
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
import cic_lib  # noqa: E402

DEF_TC = Path("/mnt/bmw-data/Projekte/CIC-Arbeit/toolchain/root")
SRC = ["base/cic/probe.c", "base/cic/screen_cic.c", "base/gfx.c", "base/font.c", "base/font_data.c", "base/fmt.c", "base/imath.c"]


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


def main(argv) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--tc", type=Path, default=DEF_TC)
    ap.add_argument("--out", type=Path, default=ROOT / "out" / "qnxfree")
    a = ap.parse_args(argv)
    tc = a.tc
    gcc = tc / "usr/bin/sh4-linux-gnu-gcc-14"
    if not gcc.exists():
        print(f"SH4-GCC fehlt unter {tc}", file=sys.stderr)
        return 2
    env = dict(os.environ)
    env["LD_LIBRARY_PATH"] = str(tc / "usr/lib/aarch64-linux-gnu")
    a.out.mkdir(parents=True, exist_ok=True)
    (a.out / "stubs").mkdir(exist_ok=True)
    libs = stubs(tc, env, a.out / "stubs")
    base = ["-m4", "-ml", "-B", f"{tc}/usr/lib/gcc-cross/sh4-linux-gnu/14/", "-B", f"{tc}/usr/sh4-linux-gnu/bin/"]
    cflags = base + ["-Os", "-std=gnu99", "-ffreestanding", "-fno-builtin", "-fno-pic", "-fno-asynchronous-unwind-tables",
                     "-fno-stack-protector", "-Wall", "-Werror", "-Wno-unused-parameter", f"-I{ROOT}/base",
                     f'-DPROBE_VERSION="{cic_lib.stick_version()}"']
    objs = []
    o = a.out / "start.o"
    run([gcc] + base + ["-c", HERE / "start.S", "-o", o], env)
    objs.append(o)
    for s in SRC:
        o = a.out / (Path(s).stem + ".o")
        run([gcc] + cflags + ["-c", ROOT / s, "-o", o], env)
        objs.append(o)
    libgcc = run([gcc] + base + ["-print-libgcc-file-name"], env).strip()
    exe = a.out / "probe"
    ldflags = ["-nostdlib", "-nostartfiles", "-Wl,-e,_start", "-Wl,--dynamic-linker=/usr/lib/ldqnx.so.2",
               "-Wl,--hash-style=sysv", "-Wl,-Ttext-segment=0x08040000", "-Wl,-z,max-page-size=0x1000",
               "-Wl,-z,common-page-size=0x1000", "-Wl,-z,norelro", "-Wl,--build-id=none", "-Wl,--no-eh-frame-hdr",
               "-Wl,--export-dynamic-symbol=__fpscr_values", "-Wl,--export-dynamic-symbol=__set_fpscr",
               "-Wl,--export-dynamic-symbol=_btext", "-Wl,--no-as-needed"]
    run([gcc] + base + ldflags + ["-o", exe] + objs + libs + [libgcc], env)
    run([tc / "usr/bin/sh4-linux-gnu-strip", "--strip-unneeded", exe], env)
    neutralize_gnu_stack(exe)
    info = run([tc / "usr/bin/sh4-linux-gnu-readelf", "-h", "-l", "-d", "-r", "--dyn-syms", "-V", exe], env)
    problems = []
    if "ldqnx.so.2" not in info:
        problems.append("kein QNX-Lader")
    if "GNU_STACK" in info or "GNU_RELRO" in info or "GNU_EH_FRAME" in info:
        problems.append("GNU-Programmkopf vorhanden")
    if "GNU_HASH" in info or "VERNEED" in info or "VERSYM" in info:
        problems.append("GNU-Hash oder Symbolversionen (kennt ldqnx 6.3 vermutlich nicht)")
    for t in set(re.findall(r"\bR_SH_[A-Z0-9_]+", info)):
        if t not in ("R_SH_JMP_SLOT", "R_SH_GLOB_DAT", "R_SH_RELATIVE", "R_SH_COPY", "R_SH_DIR32"):
            problems.append(f"Relokation {t}")
    for need in ("libc.so.2", "libgf.so.1", "libproject_qnxapp_collect_srvlayermanager_client.so"):
        if f"[{need}]" not in info:
            problems.append(f"NEEDED {need} fehlt")
    if "0x08040000" not in info:
        problems.append("Ladeadresse nicht 0x08040000")
    data = exe.read_bytes()
    if not cic_lib.elf_info(data)["ok"]:
        problems.append("kein SH4-ELF")
    (a.out / "probe.readelf.txt").write_text(info, encoding="utf-8")
    if problems:
        print("probe gebaut, aber Pruefung: " + "; ".join(problems), file=sys.stderr)
        return 1
    print(f"probe: {exe} ({len(data)} Bytes), sha256 {cic_lib.sha256(data)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
