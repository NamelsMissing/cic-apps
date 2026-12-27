#!/bin/sh
# sh4check.sh: uebersetzt jede CIC-Quelldatei mit dem freien SH4-GCC (Debian gcc-sh4-linux-gnu, lokal entpackt)
# und prueft den Maschinencode auf Gleitkomma-Befehle. Das ist NUR eine Pruefung von Syntax und Code-Erzeugung
# fuer SH4 - es entsteht kein lauffaehiges QNX-Programm (dafuer: docs/BUILD.md).
#   TC=<entpackter Debian-Baum>  (Standard: /mnt/bmw-data/Projekte/CIC-Arbeit/toolchain/root)
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
TC=${TC:-/mnt/bmw-data/Projekte/CIC-Arbeit/toolchain/root}
GCC=$TC/usr/bin/sh4-linux-gnu-gcc-14
OBJDUMP=$TC/usr/bin/sh4-linux-gnu-objdump
if [ ! -x "$GCC" ]; then echo "SH4-GCC fehlt unter $TC (siehe docs/BUILD.md)"; exit 2; fi
export LD_LIBRARY_PATH=$TC/usr/lib/aarch64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
OUT=$ROOT/out/sh4
mkdir -p "$OUT"
FLAGS="-m4 -ml -Os -std=gnu99 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-missing-field-initializers -D_QNX_SOURCE
 -B$TC/usr/lib/gcc-cross/sh4-linux-gnu/14/ -B$TC/usr/sh4-linux-gnu/bin/ --sysroot=$TC/usr/sh4-linux-gnu -isystem $TC/usr/sh4-linux-gnu/include"
n=0
for f in $(cd "$ROOT" && ls base/*.c launcher/*.c apps/*.c apps/*/*.c base/cic/knob_core.c base/cic/hmi_data.c base/cic/screen_cic.c); do
    o=$OUT/$(echo "$f" | tr '/' '_' | sed 's/\.c$/.o/')
    $GCC $FLAGS -I"$ROOT/base" -I"$ROOT/apps" -c "$ROOT/$f" -o "$o"
    $GCC $FLAGS -I"$ROOT/base" -I"$ROOT/apps" -S "$ROOT/$f" -o "${o%.o}.s"
    n=$((n + 1))
done
# CIC-Hauptprogramm mit Ersatz-Headern (nur Syntax)
$GCC $FLAGS -I"$ROOT/base" -I"$ROOT/tests/qnx_shim" -include "$ROOT/tests/qnx_shim/devctl.h" -c "$ROOT/base/cic/main_cic.c" -o "$OUT/main_cic.o"
$GCC $FLAGS -I"$ROOT/base" -I"$ROOT/tests/qnx_shim" -include "$ROOT/tests/qnx_shim/devctl.h" -S "$ROOT/base/cic/main_cic.c" -o "$OUT/main_cic.s"
$GCC $FLAGS -I"$ROOT/base" -I"$ROOT/tests/qnx_shim" -include "$ROOT/tests/qnx_shim/devctl.h" -c "$ROOT/base/cic/hmi_read.c" -o "$OUT/hmi_read.o"
$GCC $FLAGS -I"$ROOT/base" -I"$ROOT/tests/qnx_shim" -include "$ROOT/tests/qnx_shim/devctl.h" -S "$ROOT/base/cic/hmi_read.c" -o "$OUT/hmi_read.s"
n=$((n + 1))
n=$((n + 1))
# Assembler-Text: Befehle stehen nach einem Tabulator, Daten als .long/.short (Literal-Pools zaehlen nicht)
# Erlaubt: nur das Sichern der Argumentregister fr4..fr11 in Funktionen mit variabler Argumentliste (SH4-ABI).
FPU=$( (grep -hE '^\s+(fadd|fsub|fmul|fdiv|fsqrt|flds|fsts|float|ftrc|fcmp|fabs|fneg|fsca|fsrra|fipr|ftrv|fschg|frchg|fldi|lds\s+r[0-9]+,fpscr|sts\s+fpscr)' "$OUT"/*.s;
       grep -hE '^\s+fmov' "$OUT"/*.s | grep -vE '^\s+fmov\.s\s+fr([4-9]|1[01]),@-?r[0-9]+$') | head -5 || true)
: "$OBJDUMP"
if [ -n "$FPU" ]; then echo "Gleitkomma-Befehle gefunden:"; echo "$FPU"; exit 1; fi
SIZE=$(cat "$OUT"/*.o | wc -c)
echo "SH4: $n Dateien uebersetzt, keine Gleitkomma-Rechnung, Objekte zusammen $SIZE Bytes"
