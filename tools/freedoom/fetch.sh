#!/bin/sh
# fetch.sh: holt doomgeneric (GPL-2.0, fester Commit) und Freedoom 0.13.0 (BSD-3) in einen Arbeitsordner
# AUSSERHALB des Repos und prueft die Pruefsummen. Nichts davon wird eingecheckt.
#   WORK=/home/bmwdev/cic-work/freedoom sh tools/freedoom/fetch.sh
set -e
WORK=${WORK:-/home/bmwdev/cic-work/freedoom}
DG_COMMIT=e257a09527062bfb986b6e5e0780839b6cbd5b71
FD_ZIP_SHA=3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59
FD_WAD_SHA=7323bcc168c5a45ff10749b339960e98314740a734c30d4b9f3337001f9e703d
mkdir -p "$WORK/dl"
if [ ! -d "$WORK/doomgeneric/.git" ]; then git clone -q https://github.com/ozkl/doomgeneric.git "$WORK/doomgeneric"; fi
git -C "$WORK/doomgeneric" checkout -q "$DG_COMMIT"
if [ ! -f "$WORK/dl/freedoom-0.13.0.zip" ]; then
    curl -sSL -o "$WORK/dl/freedoom-0.13.0.zip" https://github.com/freedoom/freedoom/releases/download/v0.13.0/freedoom-0.13.0.zip
fi
echo "$FD_ZIP_SHA  $WORK/dl/freedoom-0.13.0.zip" | sha256sum -c -
(cd "$WORK/dl" && unzip -o -q freedoom-0.13.0.zip freedoom-0.13.0/freedoom1.wad freedoom-0.13.0/COPYING.txt)
echo "$FD_WAD_SHA  $WORK/dl/freedoom-0.13.0/freedoom1.wad" | sha256sum -c -
echo "ok: $WORK"
