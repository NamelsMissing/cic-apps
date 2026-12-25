#!/bin/ksh
# CIC Apps - Startskript fuer den Stick (Weg A). Version @VERSION@
# Nichts wird installiert: das Programm laeuft aus /tmp und zeichnet auf einer eigenen Ebene.
# Es wird nichts im Flash, an HmiMain oder an BMW-Dateien geaendert. Codierung wird nur gelesen.
# Wird beim Paketbau kodiert (tools/cicenc.py). @MODE@
USB=/fs/usb0
APP=$USB/CICAPPS
LOGD=$APP/LOG
LOG=$LOGD/START.TXT
T=/tmp/cicapps
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot:$PATH
export PATH
LIBS=/usr/lib:/lib:/lib/dll:/proc/boot
MODE=@MODE@

[ -d "$APP/bin" ] || exit 0
mkdir -p "$LOGD" "$APP/data" 2>/dev/null

say() { echo "$(date 2>/dev/null) $*" >>"$LOG" 2>/dev/null; }
flush() { sync 2>/dev/null; }
size() { set -- $(ls -l "$1" 2>/dev/null); echo "$5"; }

# Kopie nach /tmp mit Vergleich; Rueckgabe 0 = ok
copy_ok() {
    cp "$1" "$2" 2>>"$LOG" || return 1
    chmod 755 "$2" 2>/dev/null
    if cmp -s "$1" "$2" 2>/dev/null; then say "Vergleich ok: $2"; return 0; fi
    if command -v cmp >/dev/null 2>&1; then say "FEHLER Kopie unterscheidet sich: $2"; return 1; fi
    if [ "$(size "$1")" = "$(size "$2")" ] && [ -n "$(size "$2")" ]; then say "cmp fehlt, Groesse gleich: $2"; return 0; fi
    say "FEHLER Groesse unterschiedlich: $2"
    return 1
}

cleanup() {
    rm -f "$T/cicapps" "$T/freedoom" "$T/next" "$T/sysinfo.txt" 2>/dev/null
    [ "$KEEPLOCK" = "1" ] || rm -f "$T/lock" 2>/dev/null
    rmdir "$T" 2>/dev/null
    flush
}

say "=== CIC Apps @VERSION@ ($MODE)"

# Notfall-Stick: nur Bildschirm an HmiMain zurueckgeben und die Sperre aufheben
if [ "$MODE" = "notfall" ]; then
    mkdir -p "$T" 2>/dev/null
    if [ -f "$APP/bin/cicapps" ] && copy_ok "$APP/bin/cicapps" "$T/cicapps"; then
        LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$T/cicapps" --restore </dev/null >>"$LOG" 2>&1
        say "restore rc=$?"
    elif [ -f "$APP/bin/probe" ] && copy_ok "$APP/bin/probe" "$T/probe"; then
        LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$T/probe" restore </dev/null >>"$LOG" 2>&1
        say "restore rc=$?"
        rm -f "$T/probe" 2>/dev/null
    fi
    rm -f "$T/lock" 2>/dev/null
    say "Sperre aufgehoben"
    cleanup
    exit 0
fi

# Machbarkeitstest: laeuft ein selbst gebautes Programm? Zeigt die eigene Ebene ein Testbild?
if [ "$MODE" = "probe" ] || [ "$MODE" = "analyse" ]; then
    if [ -f "$T/lock" ]; then say "Sperre vorhanden - kein Test"; flush; exit 0; fi
    mkdir -p "$T" 2>/dev/null || { say "FEHLER $T"; flush; exit 80; }
    echo $$ >"$T/lock"
    KEEPLOCK=0
    say "uname: $(uname -a 2>/dev/null)"
    say "Lader: $(ls -l /usr/lib/ldqnx.so.2 2>&1)"
    # Systemlisten fuer die Auswertung (nur lesen)
    {
        echo "== pidin"; pidin -f na 2>&1 | head -300
        echo "== /dev"; ls -l /dev /dev/* 2>&1 | head -400
        echo "== libs"; ls -l /lib /lib/dll /usr/lib /proc/boot 2>&1 | head -600
        echo "== mnt"; ls -l /mnt /mnt/hbdebug /mnt/EFS_RO/Hmi/data/ro/Plugins 2>&1 | head -200
        echo "== df"; df -k 2>&1
        echo "== coding"; /opt/bin/codingtool get gHMI fREMOTE_HMI 2>&1 | head -5
    } >"$LOGD/SYSTEM.TXT" 2>&1
    if [ "$MODE" = "analyse" ]; then
        # Kopie des Flash-Inhalts NUR LESEN, fuer die Auswertung am PC (enthaelt private Daten: nicht teilen)
        say "Flash lesen nach $LOGD/fs0.img ..."
        cat /dev/fs0 >"$LOGD/fs0.img" 2>>"$LOG"
        say "Flash-Kopie Ende rc=$? Groesse $(size "$LOGD/fs0.img")"
        flush
    fi
    for L in libc.so.2 libgf.so.1 libproject_qnxapp_collect_srvlayermanager_client.so; do
        say "$L: $(ls /lib/$L /usr/lib/$L /proc/boot/$L /lib/dll/$L 2>/dev/null)"
    done
    if copy_ok "$APP/bin/probe" "$T/probe"; then
        LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$T/probe" hallo >"$LOGD/HALLO.TXT" 2>&1
        RC=$?
        say "probe hallo rc=$RC"
        if [ $RC -eq 0 ]; then
            LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$T/probe" bild 15 >"$LOGD/BILD.TXT" 2>&1
            RC=$?
            say "probe bild rc=$RC"
            if [ $RC -ne 0 ]; then
                LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$T/probe" restore >>"$LOGD/BILD.TXT" 2>&1
                say "restore rc=$?"
            fi
        fi
    fi
    rm -f "$T/probe" 2>/dev/null
    cleanup
    say "=== Test Ende"
    exit 0
fi

# Sperre: laeuft schon oder ist abgestuerzt -> kein neuer Start bis zum CIC-Neustart (oder Notfall-Stick)
if [ -f "$T/lock" ]; then
    say "Sperre $T/lock vorhanden (laeuft schon oder letzter Lauf abgestuerzt) - kein Start"
    flush
    exit 0
fi
mkdir -p "$T" 2>/dev/null || { say "FEHLER $T nicht anlegbar"; flush; exit 80; }
echo $$ >"$T/lock"
KEEPLOCK=0

# Speicher (nur protokollieren)
say "Speicher /tmp: $(df -k /tmp 2>/dev/null | tail -1 2>/dev/null)"

# Systeminfo - nur lesen
{
    echo "cicapps=@VERSION@"
    echo "script=copie_scr.sh @VERSION@"
    echo "uname=$(uname -a 2>/dev/null)"
    echo "started=$(date 2>/dev/null)"
    if [ -x /opt/bin/codingtool ]; then
        R=$(/opt/bin/codingtool get gHMI fREMOTE_HMI 2>/dev/null)
        set -- $R
        V=$5
        echo "remote_hmi=${V#v}"
    fi
    if [ -d /mnt/hbdebug/cpl ]; then echo "cpl_installed=ja"; else echo "cpl_installed=nein"; fi
    if [ -d /mnt/hbdebug/aap ]; then echo "aa_installed=ja"; else echo "aa_installed=nein"; fi
    echo "tmp_free=$(df -k /tmp 2>/dev/null | tail -1 2>/dev/null)"
    echo "stick_free=$(df -k $USB 2>/dev/null | tail -1 2>/dev/null)"
} >"$T/sysinfo.txt" 2>/dev/null
say "Systeminfo: $(cat "$T/sysinfo.txt" 2>/dev/null | tr '\n' ' ' 2>/dev/null)"

if ! copy_ok "$APP/bin/cicapps" "$T/cicapps"; then
    say "Abbruch: Programm nicht sauber kopiert"
    cleanup
    exit 81
fi

ARGS=""
RUNS=0
while :; do
    RUNS=$((RUNS + 1))
    if [ $RUNS -gt 20 ]; then say "Schleifenschutz: Ende"; break; fi
    LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$T/cicapps" --stick "$USB" $ARGS </dev/null >>"$LOGD/STDOUT.TXT" 2>&1
    RC=$?
    say "cicapps Ende rc=$RC"
    case $RC in
    0) break ;;
    3 | 4 | 5) say "sauber beendet (siehe CICAPPS.TXT)"; break ;;
    10)
        N=$(cat "$T/next" 2>/dev/null)
        say "externe App: $N"
        if [ "$N" = "freedoom" ] && [ -f "$APP/bin/freedoom" ] && [ -f "$APP/data/freedoom1.wad" ]; then
            if copy_ok "$APP/bin/freedoom" "$T/freedoom"; then
                LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$T/freedoom" -iwad "$APP/data/freedoom1.wad" -stick "$USB" </dev/null >>"$LOGD/STDOUT.TXT" 2>&1
                RC2=$?
                say "freedoom Ende rc=$RC2"
                rm -f "$T/freedoom"
                if [ $RC2 -ne 0 ]; then
                    LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$T/cicapps" --restore </dev/null >>"$LOG" 2>&1
                    say "unnormales Ende von freedoom - Bildschirm zurueck, Sperre bleibt"
                    KEEPLOCK=1
                    break
                fi
            fi
        else
            say "externe App fehlt auf dem Stick"
        fi
        rm -f "$T/next"
        ARGS="--app launcher"
        ;;
    *)
        LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$T/cicapps" --restore </dev/null >>"$LOG" 2>&1
        say "unnormales Ende - Bildschirm zurueck (rc=$?), Sperre bleibt bis CIC-Neustart"
        KEEPLOCK=1
        break
        ;;
    esac
done

cleanup
say "=== Ende"
exit 0
