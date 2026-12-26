#!/bin/ksh
# CIC Apps - Startskript fuer den Stick. Version @VERSION@, Modus @MODE@
# Modi: apps (Menue + Apps verwalten), start (installierte Apps starten), probe/analyse (Tests),
#       notfall (Bildschirm/Knopf zurueck, Sperre weg), uninstall (alles vom CIC entfernen).
# Schreibt nur: /tmp/cicapps (Programmkopie, Auftraege), den Stick (Protokolle) und - nur nach Auftrag aus
# "Apps verwalten" oder im Modus uninstall - den eigenen Ordner /mnt/hbdebug/cicapps (Festplatte).
# Nie Flash, nie BMW-Dateien, Codierung nur lesen. Wird beim Paketbau kodiert (tools/cicenc.py).
USB=${CA_USB:-/fs/usb0}
HB=${CA_HB:-/mnt/hbdebug}
CA=$HB/cicapps
T=${CA_TMP:-/tmp/cicapps}
APP=$USB/CICAPPS
LOGD=$APP/LOG
LOG=$LOGD/START.TXT
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot:$PATH
export PATH
LIBS=/usr/lib:/lib:/lib/dll:/proc/boot
MODE=@MODE@
VERSION=@VERSION@

[ -d "$APP" ] || exit 0
mkdir -p "$LOGD" "$APP/data" 2>/dev/null

say() { echo "$(date 2>/dev/null) $*" >>"$LOG" 2>/dev/null; }
flush() { sync 2>/dev/null; }
size() { set -- $(ls -l "$1" 2>/dev/null); echo "${5:-0}"; }
run() { LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$@"; }

# Kopie mit Vergleich; Rueckgabe 0 = ok
copy_ok() {
    cp "$1" "$2" 2>>"$LOG" || return 1
    chmod 755 "$2" 2>/dev/null
    if cmp -s "$1" "$2" 2>/dev/null; then say "Vergleich ok: $2"; return 0; fi
    if command -v cmp >/dev/null 2>&1; then say "FEHLER Kopie unterscheidet sich: $2"; return 1; fi
    if [ "$(size "$1")" = "$(size "$2")" ] && [ "$(size "$2")" != 0 ]; then say "cmp fehlt, Groesse gleich: $2"; return 0; fi
    say "FEHLER Groesse unterschiedlich: $2"
    return 1
}

cleanup() {
    rm -f "$T/cicapps" "$T/doom" "$T/probe" "$T/next" "$T/sysinfo.txt" "$T/install.req" "$T/install.res" 2>/dev/null
    [ "$KEEPLOCK" = "1" ] || rm -f "$T/lock" 2>/dev/null
    [ "$KEEPLOCK" = "1" ] || rm -f "$T/knob.state" 2>/dev/null
    rmdir "$T" 2>/dev/null
    flush
}

restore() {
    if [ -f "$T/cicapps" ]; then run "$T/cicapps" --restore </dev/null >>"$LOG" 2>&1
    elif [ -f "$CA/bin/cicapps" ]; then run "$CA/bin/cicapps" --restore </dev/null >>"$LOG" 2>&1
    elif [ -f "$T/probe" ]; then run "$T/probe" restore </dev/null >>"$LOG" 2>&1
    fi
    say "restore rc=$?"
}

# ---------- Versionen und installiertes Manifest ($CA/INSTALLED.TXT) ----------
ok_id() { case "$1" in '' | *[!a-z0-9_]*) return 1 ;; esac; return 0; }
ok_ver() { case "$1" in '' | *[!0-9.]*) return 1 ;; esac; return 0; }

# 0, wenn Version $1 neuer als $2 ist (numerisch je Teil)
ver_gt() {
    a=$1
    b=$2
    while [ -n "$a$b" ]; do
        x=${a%%.*}
        y=${b%%.*}
        if [ "$a" = "$x" ]; then a=""; else a=${a#*.}; fi
        if [ "$b" = "$y" ]; then b=""; else b=${b#*.}; fi
        [ "${x:-0}" -gt "${y:-0}" ] && return 0
        [ "${x:-0}" -lt "${y:-0}" ] && return 1
    done
    return 1
}

# Wert aus einer Manifest-Datei: man_get DATEI core|stick|<id>   (app=<id>|<ver>, has=<id>|<ver>)
man_get() {
    v=""
    [ -f "$1" ] || { echo ""; return; }
    while IFS= read -r l; do
        case "$l" in
        "$2="*) v=${l#*=} ;;
        "app=$2|"*) v=${l#*|} ;;
        esac
    done <"$1"
    echo "$v"
}

# installiertes Manifest aendern: inst_set core|lang|<id> <wert>  (leer = Eintrag entfernen)
inst_set() {
    n="$CA/INSTALLED.TXT.new"
    : >"$n" 2>/dev/null || return 1
    if [ -f "$CA/INSTALLED.TXT" ]; then
        while IFS= read -r l; do
            case "$l" in
            "core="*) [ "$1" = core ] && continue ;;
            "lang="*) [ "$1" = lang ] && continue ;;
            "app=$1|"*) continue ;;
            "") continue ;;
            esac
            echo "$l" >>"$n"
        done <"$CA/INSTALLED.TXT"
    fi
    if [ -n "$2" ]; then
        case "$1" in core | lang) echo "$1=$2" >>"$n" ;; *) echo "app=$1|$2" >>"$n" ;; esac
    fi
    mv -f "$n" "$CA/INSTALLED.TXT" 2>>"$LOG"
}

# freier Platz in KB oder leer, wenn df nicht auswertbar ist (dann schuetzt der Vergleich nach dem Kopieren)
free_kb() {
    set -- $(df -k "$1" 2>/dev/null | tail -1 2>/dev/null)
    case "$4" in '' | *[!0-9]*) echo "" ;; *) echo "$4" ;; esac
}

space_ok() { # space_ok <benoetigte KB>
    f=$(free_kb "$CA")
    if [ -z "$f" ]; then say "Speicher nicht lesbar - Kopie wird verglichen"; return 0; fi
    say "Speicher frei ${f} KB, benoetigt $1 KB"
    [ "$f" -gt "$1" ]
}

res() { echo "$*" >>"$T/install.res"; say "Ergebnis: $*"; }

inst_core() { # inst_core <ver>
    need=$(( $(size "$APP/bin/cicapps") / 1024 * 2 + 1024 ))
    space_ok "$need" || { res "ERR core $1 zu wenig Speicher"; return 1; }
    mkdir -p "$CA/bin" "$CA/data" 2>>"$LOG" || { res "ERR core $1 Ordner nicht anlegbar"; return 1; }
    if ! copy_ok "$APP/bin/cicapps" "$CA/bin/cicapps.new"; then
        rm -f "$CA/bin/cicapps.new"
        res "ERR core $1 Kopie fehlerhaft"
        return 1
    fi
    [ -f "$CA/bin/cicapps" ] && mv -f "$CA/bin/cicapps" "$CA/bin/cicapps.old"
    if ! mv -f "$CA/bin/cicapps.new" "$CA/bin/cicapps"; then
        [ -f "$CA/bin/cicapps.old" ] && mv -f "$CA/bin/cicapps.old" "$CA/bin/cicapps"
        res "ERR core $1 Umbenennen fehlgeschlagen"
        return 1
    fi
    rm -f "$CA/bin/cicapps.old"
    # beim ersten Mal: Daten vom Stick uebernehmen (Tankbuch, Fahrten, Einstellungen)
    if [ ! -f "$CA/data/uebernommen.txt" ]; then
        for F in "$APP"/data/*.ini "$APP"/data/*.csv; do [ -f "$F" ] && cp "$F" "$CA/data/" 2>>"$LOG"; done
        echo "$VERSION" >"$CA/data/uebernommen.txt"
    fi
    inst_set core "$1" || { res "ERR core $1 Manifest"; return 1; }
    # der Kern enthaelt den Code aller eingebauten Apps: installierte auf deren Stand setzen
    while IFS= read -r l; do
        case "$l" in
        has=*)
            i=${l#has=}
            v=${i#*|}
            i=${i%%|*}
            if ok_id "$i" && ok_ver "$v" && [ -n "$(man_get "$CA/INSTALLED.TXT" "$i")" ]; then inst_set "$i" "$v"; fi
            ;;
        esac
    done <"$APP/MANIFEST.TXT"
    res "OK core $1"
}

inst_doom() { # Programm und Spieldaten (WAD) auf die Festplatte
    [ -f "$APP/bin/doom" ] || { res "ERR install doom Programm fehlt auf dem Stick"; return 1; }
    need=$(( $(size "$APP/bin/doom") / 1024 + 1024 ))
    for W in "$APP"/doom/*.wad "$APP"/doom/*.WAD; do [ -f "$W" ] && need=$(( need + $(size "$W") / 1024 )); done
    space_ok "$need" || { res "ERR install doom zu wenig Speicher"; return 1; }
    mkdir -p "$CA/bin" "$CA/doom" 2>>"$LOG" || { res "ERR install doom Ordner"; return 1; }
    copy_ok "$APP/bin/doom" "$CA/bin/doom" || { rm -f "$CA/bin/doom"; res "ERR install doom Kopie fehlerhaft"; return 1; }
    for W in "$APP"/doom/*.wad "$APP"/doom/*.WAD; do
        [ -f "$W" ] || continue
        copy_ok "$W" "$CA/doom/${W##*/}" || { res "ERR install doom Kopie ${W##*/}"; return 1; }
    done
    return 0
}

install_run() {
    rm -f "$T/install.res"
    if [ "$COMPAT" != ok ]; then rm -f "$T/install.req"; res "ERR - - CIC nicht als kompatibel geprueft"; return; fi
    [ -f "$T/install.req" ] || { res "ERR - - kein Auftrag"; return; }
    say "Auftrag: $(cat "$T/install.req" 2>/dev/null | tr '\n' ';' 2>/dev/null)"
    mkdir -p "$CA" 2>>"$LOG"
    while read -r A I V; do
        case "$A" in
        core)
            ok_ver "$I" && [ "$I" = "$(man_get "$APP/MANIFEST.TXT" stick)" ] || { res "ERR core $I passt nicht zum Stick"; continue; }
            [ -f "$APP/bin/cicapps" ] || { res "ERR core $I Programm fehlt auf dem Stick"; continue; }
            inst_core "$I"
            ;;
        install | update)
            ok_id "$I" && ok_ver "$V" || { res "ERR $A ? ungueltig"; continue; }
            [ "$V" = "$(man_get "$APP/MANIFEST.TXT" "$I")" ] || { res "ERR $A $I Version nicht auf dem Stick"; continue; }
            [ -n "$(man_get "$CA/INSTALLED.TXT" core)" ] || { res "ERR $A $I Kern nicht installiert"; continue; }
            if [ "$I" = doom ]; then inst_doom || continue; fi
            if inst_set "$I" "$V"; then res "OK $A $I $V"; else res "ERR $A $I Manifest"; fi
            ;;
        uninstall)
            ok_id "$I" || { res "ERR uninstall ? ungueltig"; continue; }
            if [ "$I" = doom ]; then rm -f "$CA/bin/doom"; rm -rf "$CA/doom"; fi
            if inst_set "$I" ""; then res "OK uninstall $I (Daten bleiben)"; else res "ERR uninstall $I Manifest"; fi
            ;;
        uninstall-all)
            remove_all && res "OK uninstall-all alles entfernt" || res "ERR uninstall-all nicht vollstaendig"
            ;;
        '') ;;
        *) res "ERR $A unbekannt" ;;
        esac
    done <"$T/install.req"
    rm -f "$T/install.req"
    # Sprache des Sticks fuer die installierten Apps merken
    L=$(man_get "$APP/MANIFEST.TXT" lang)
    case "$L" in en | de) [ -f "$CA/INSTALLED.TXT" ] && inst_set lang "$L" ;; esac
    flush
}

remove_all() {
    case "$CA" in */cicapps) ;; *) say "FEHLER Zielpfad $CA"; return 1 ;; esac
    [ -d "$CA" ] || { say "nichts installiert"; return 0; }
    rm -rf "$CA" 2>>"$LOG"
    [ ! -d "$CA" ]
}

# Programm fuer das Menue: Stick-Programm (Kopie in /tmp) oder das installierte
select_prog() {
    PROG=""
    if [ -f "$APP/bin/cicapps" ]; then
        [ -f "$T/cicapps" ] || copy_ok "$APP/bin/cicapps" "$T/cicapps" || return 1
        PROG=$T/cicapps
    elif [ -f "$CA/bin/cicapps" ]; then
        PROG=$CA/bin/cicapps
    fi
    if [ -n "$(man_get "$CA/INSTALLED.TXT" core)" ]; then DATA=$CA/data; else DATA=$APP/data; fi
    [ -n "$PROG" ]
}

run_doom() {
    D=""
    if [ -f "$APP/bin/doom" ] && copy_ok "$APP/bin/doom" "$T/doom"; then D=$T/doom; elif [ -f "$CA/bin/doom" ]; then D=$CA/bin/doom; fi
    W=""
    for C in "$APP"/doom/DOOM2.WAD "$APP"/doom/doom2.wad "$APP"/doom/DOOM.WAD "$APP"/doom/doom.wad "$APP"/doom/DOOM1.WAD "$APP"/doom/doom1.wad \
        "$CA"/doom/DOOM2.WAD "$CA"/doom/doom2.wad "$CA"/doom/DOOM.WAD "$CA"/doom/doom.wad "$CA"/doom/DOOM1.WAD "$CA"/doom/doom1.wad \
        "$APP"/doom/freedoom1.wad "$CA"/doom/freedoom1.wad; do
        if [ -f "$C" ]; then W=$C; break; fi
    done
    if [ -z "$D" ] || [ -z "$W" ]; then say "Doom: Programm oder WAD fehlt"; return 0; fi
    say "Doom: $D mit $W"
    run "$D" -iwad "$W" -stick "$USB" </dev/null >>"$LOGD/STDOUT.TXT" 2>&1
    R=$?
    rm -f "$T/doom"
    say "doom Ende rc=$R"
    return $R
}

# ---------- Kompatibilitaetspruefung ----------
# Laeuft beim Einstecken vor Menue und Installation. Das Programm liest nur (Bildschirm, HmiMain, Drehknopf) und
# aendert nichts. COMPAT=ok gibt die Apps auf dem Stick frei; Ergebnis in LOG/COMPAT.TXT.
COMPAT=no
compat_run() { # compat_run <programm> <argument>
    COMPAT=no
    C=$LOGD/COMPAT.TXT
    OS=${CA_OS:-$(uname -s 2>/dev/null)}
    echo "stick=$VERSION" >"$C" 2>/dev/null
    echo "system=$(uname -a 2>/dev/null)" >>"$C" 2>/dev/null
    case "$OS" in
    QNX | '') # leer: uname fehlt - dann entscheidet das Programm, das nur auf QNX/SH4 startet
        run "$1" "$2" </dev/null >>"$C" 2>&1
        CR=$?
        ;;
    *)
        echo "reason=not QNX ($OS)" >>"$C" 2>/dev/null
        CR=90
        ;;
    esac
    [ $CR -eq 0 ] && COMPAT=ok
    case $CR in 0 | 3 | 4 | 5 | 90) ;; *) echo "reason=check program did not run (rc $CR)" >>"$C" 2>/dev/null ;; esac
    echo "result=$COMPAT" >>"$C" 2>/dev/null
    say "Kompatibilitaet: $COMPAT (rc $CR, siehe COMPAT.TXT)"
    flush
    [ "$COMPAT" = ok ]
}

say "=== CIC Apps $VERSION ($MODE)"

# ---------- Notfall / Deinstallation ----------
if [ "$MODE" = "notfall" ] || [ "$MODE" = "uninstall" ]; then
    mkdir -p "$T" 2>/dev/null
    if [ -f "$APP/bin/cicapps" ]; then copy_ok "$APP/bin/cicapps" "$T/cicapps"; fi
    if [ -f "$APP/bin/probe" ]; then copy_ok "$APP/bin/probe" "$T/probe"; fi
    restore
    if [ "$MODE" = "uninstall" ]; then
        if remove_all; then say "CIC Apps vom CIC entfernt"; else say "FEHLER beim Entfernen"; fi
    fi
    rm -f "$T/lock" "$T/knob.state" 2>/dev/null
    say "Sperre aufgehoben"
    KEEPLOCK=0
    cleanup
    exit 0
fi

# ---------- Machbarkeitstest / Analyse ----------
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
        # Netzwerk fuer das Telefon-Terminal; Geraeteadressen (MAC) werden entfernt
        echo "== net"; ifconfig -a 2>&1 | sed 's/address: .*/address: -/'
        netstat -an 2>&1 | head -60
        ls -l /lib/libsocket* /usr/lib/libsocket* /proc/boot/libsocket* /dev/socket /dev/io-net 2>&1
        echo "== usb"; usb 2>&1 | head -80
        echo "== coding"; /opt/bin/codingtool get gHMI fREMOTE_HMI 2>&1 | head -5
    } >"$LOGD/SYSTEM.TXT" 2>&1
    if [ "$MODE" = "analyse" ]; then
        # Kopie des Flash-Inhalts NUR LESEN, fuer die Auswertung am PC (enthaelt private Daten: nicht teilen)
        say "Flash lesen nach $LOGD/fs0.img, frei auf dem Stick: $(free_kb "$USB") KB"
        cat /dev/fs0 >"$LOGD/fs0.img" 2>>"$LOG"
        RC=$?
        say "Flash-Kopie Ende rc=$RC Groesse $(size "$LOGD/fs0.img")"
        if [ $RC -ne 0 ]; then # z. B. Stick voll: Teilkopie weg, damit die Protokolle noch Platz haben
            rm -f "$LOGD/fs0.img" 2>/dev/null
            say "FEHLER Flash-Kopie unvollstaendig (Stick voll?) - geloescht, Test geht weiter"
        fi
        flush
    fi
    for L in libc.so.2 libgf.so.1 libproject_qnxapp_collect_srvlayermanager_client.so; do
        say "$L: $(ls /lib/$L /usr/lib/$L /proc/boot/$L /lib/dll/$L 2>/dev/null)"
    done
    if copy_ok "$APP/bin/probe" "$T/probe"; then
        run "$T/probe" hallo >"$LOGD/HALLO.TXT" 2>&1
        RC=$?
        say "probe hallo rc=$RC"
        [ $RC -eq 0 ] && compat_run "$T/probe" check
        if [ $RC -eq 0 ]; then
            run "$T/probe" bild 15 >"$LOGD/BILD.TXT" 2>&1
            RC=$?
            say "probe bild rc=$RC"
            if [ $RC -ne 0 ]; then
                run "$T/probe" restore >>"$LOGD/BILD.TXT" 2>&1
                say "restore rc=$?"
            fi
        fi
    fi
    cleanup
    say "=== Test Ende"
    exit 0
fi

# ---------- Menue (apps / start) ----------
# Sperre: laeuft schon oder ist abgestuerzt -> kein neuer Start bis zum CIC-Neustart (oder Notfall-Stick)
if [ -f "$T/lock" ]; then
    say "Sperre $T/lock vorhanden (laeuft schon oder letzter Lauf abgestuerzt) - kein Start"
    flush
    exit 0
fi
mkdir -p "$T" 2>/dev/null || { say "FEHLER $T nicht anlegbar"; flush; exit 80; }
echo $$ >"$T/lock"
KEEPLOCK=0

say "Speicher /tmp: $(df -k /tmp 2>/dev/null | tail -1 2>/dev/null)"
say "Installiert: Kern $(man_get "$CA/INSTALLED.TXT" core)"

# Systeminfo - nur lesen
{
    echo "cicapps=$VERSION"
    echo "script=copie_scr.sh $VERSION ($MODE)"
    echo "installed=$(man_get "$CA/INSTALLED.TXT" core)"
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
    A=""
    for W in $(ifconfig -a 2>/dev/null | while read -r K V R; do [ "$K" = inet ] && echo "$V"; done); do
        case "$W" in 127.* | 0.*) ;; *) A="$A $W" ;; esac
    done
    echo "net_addr=${A# }"
    echo "stick_free=$(df -k $USB 2>/dev/null | tail -1 2>/dev/null)"
} >"$T/sysinfo.txt" 2>/dev/null

if ! select_prog; then
    say "Kein Programm: weder auf dem Stick noch installiert"
    cleanup
    exit 81
fi

# Erst pruefen, dann freigeben: ohne Freigabe weder Menue noch Installation
if ! compat_run "$PROG" --check; then
    say "CIC nicht kompatibel - Apps bleiben gesperrt, nichts installiert, nichts geaendert"
    cleanup
    exit 0
fi
echo "compat=ok" >>"$T/sysinfo.txt" 2>/dev/null

ARGS=""
RUNS=0
while :; do
    RUNS=$((RUNS + 1))
    if [ $RUNS -gt 20 ]; then say "Schleifenschutz: Ende"; break; fi
    say "Start $PROG (Daten $DATA) $ARGS"
    run "$PROG" --stick "$USB" --data "$DATA" --inst "$CA/INSTALLED.TXT" $ARGS </dev/null >>"$LOGD/STDOUT.TXT" 2>&1
    RC=$?
    say "cicapps Ende rc=$RC"
    case $RC in
    0) break ;;
    3 | 4 | 5) say "sauber beendet (siehe CICAPPS.TXT)"; break ;;
    10)
        N=$(cat "$T/next" 2>/dev/null)
        rm -f "$T/next"
        if [ "$N" = "doom" ]; then
            if ! run_doom; then
                restore
                say "unnormales Ende von Doom - Bildschirm zurueck, Sperre bleibt"
                KEEPLOCK=1
                break
            fi
        fi
        ARGS="--app launcher"
        ;;
    20)
        install_run
        select_prog || break
        ARGS="--app manager"
        ;;
    *)
        restore
        say "unnormales Ende - Bildschirm zurueck, Sperre bleibt bis CIC-Neustart"
        KEEPLOCK=1
        break
        ;;
    esac
done

cleanup
say "=== Ende"
exit 0
