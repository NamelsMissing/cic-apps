#!/bin/sh
# build_pc.sh: baut die Freedoom-PC-Vorschau (doomgeneric + apps/freedoom/port/dg_cicapps.c) -> out/pc/freedoom_sim
# und erzeugt zwei Vorschaubilder (Titel, Demo-Spielszene). Voraussetzung: tools/freedoom/fetch.sh
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
WORK=${WORK:-/home/bmwdev/cic-work/freedoom}
DG=$WORK/doomgeneric/doomgeneric
WAD=$WORK/dl/freedoom-0.13.0/freedoom1.wad
OUT=$ROOT/out/pc/freedoom
mkdir -p "$OUT/obj"
SRC=$(sed -n 's/^SRC_DOOM = //p' "$DG/Makefile" | tr ' ' '\n' | grep -v doomgeneric_xlib | sed 's/\.o$/.c/')
CF="-O2 -w -DNORMALUNIX -DLINUX -D_DEFAULT_SOURCE -DCICAPPS_PC -I$DG -I$ROOT/base"
for s in $SRC; do
    o=$OUT/obj/$(basename "$s" .c).o
    [ "$o" -nt "$DG/$s" ] || gcc $CF -c "$DG/$s" -o "$o"
done
gcc $CF -c "$ROOT/apps/freedoom/port/dg_cicapps.c" -o "$OUT/obj/dg_cicapps.o"
for b in gfx font font_data fmt imath; do gcc -O2 -I"$ROOT/base" -c "$ROOT/base/$b.c" -o "$OUT/obj/cic_$b.o"; done
gcc -o "$ROOT/out/pc/freedoom_sim" "$OUT/obj"/*.o -lm
echo "gebaut: out/pc/freedoom_sim"
mkdir -p "$OUT/run" && cd "$OUT/run"
"$ROOT/out/pc/freedoom_sim" -iwad "$WAD" -cicout "$OUT" -cicshot 4000 02 -cicshot 26000 03 -cicend 27000 >"$OUT/run.log" 2>&1 || { tail -20 "$OUT/run.log"; exit 1; }
grep '^shot' "$OUT/run.log"
