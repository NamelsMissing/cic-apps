#!/bin/ksh
# CIC Apps - Startskript fuer den Stick. Version @VERSION@, Modus @MODE@
# Modi: apps (Menue + Apps verwalten), start (installierte Apps starten), probe/analyse (Tests),
#       notfall (Bildschirm/Knopf zurueck, Sperre weg), uninstall (alles vom CIC entfernen).
# Schreibt nur: /tmp/cicapps_* (Programmkopie, Auftraege), den Stick (Protokolle, Backup) und - nur nach Auftrag aus
# "Apps verwalten", fuer Updates oder im Modus uninstall - den eigenen Ordner /mnt/hbdebug/cicapps (Festplatte).
# Nie Flash, nie BMW-Dateien, Codierung nur lesen. Wird beim Paketbau kodiert (tools/cicenc.py).
#
# Eigenheiten des CIC (Auto-Test 1 und docs/INSTALLATION.md), tools/cic_lib.py prueft das:
#  - /tmp ist RAM (shmem): keine Ordner, kein Umbenennen, kein Anhaengen -> nur Einzeldateien, immer ganz schreiben
#  - mkdir nur eine Ebene (kein -p), kein rmdir, kein expr
#  - ksh: "|" in ${x#muster} immer in Anfuehrungszeichen
#  - nur Befehle, die auf dem CIC belegt sind: kein head, tail, sed, grep, tr, cmp, cat, date
USB=${CA_USB:-/fs/usb0}
HB=${CA_HB:-/mnt/hbdebug}
CA=$HB/cicapps
T=${CA_TMP:-/tmp/cicapps}
APP=$USB/CICAPPS
LOGD=$APP/LOG
LOG=$LOGD/START.TXT
PATH=${CA_PATH:-/bin:/usr/bin:/sbin:/usr/sbin:/opt/bin:/mnt/EFS_RO/opt/bin:/mnt/EFS_RO/bin:/proc/boot:$PATH}
export PATH
LIBS=/usr/lib:/lib:/lib/dll:/proc/boot
MODE=@MODE@
VERSION=@VERSION@

[ -d "$APP" ] || exit 0
md() { [ -d "$1" ] || mkdir "$1"; } # eine Ebene
md "$LOGD" 2>/dev/null
exec 2>>"$LOGD/ERRORS.TXT" # Fehlermeldungen aller Befehle

say() { echo "[${SECONDS:-?} s] $*" >>"$LOG"; }
flush() { sync; }
size() { set -- $(ls -l "$1" 2>/dev/null); echo "${5:-0}"; }
run() { LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$@"; }
line1() { # erste Zeile einer Datei
    L1=""
    [ -f "$1" ] && read -r L1 <"$1"
    echo "$L1"
}

# Byte-Vergleich macht das eigene Programm (--verify A B: 0 gleich, 1 verschieden); VP = gepruefte Kopie in /tmp
VP=""
verify() { # verify <quelle> <kopie>
    if [ -n "$VP" ]; then
        run "$VP" --verify "$1" "$2" </dev/null >/dev/null
        return $?
    fi
    [ "$(size "$1")" = "$(size "$2")" ] && [ "$(size "$2")" != 0 ]
}
copy_ok() { # Kopie mit Vergleich; 0 = ok
    cp "$1" "$2" || { say "FEHLER Kopieren $2"; return 1; }
    chmod 755 "$2"
    if verify "$1" "$2"; then say "Vergleich ok: $2"; return 0; fi
    say "FEHLER Kopie unterscheidet sich: $2"
    return 1
}
# Programm nach /tmp kopieren; es prueft zuerst seine eigene Kopie
copy_prog() { # copy_prog <quelle> <ziel in /tmp>
    VP=""
    rm -f "$2"
    copy_ok "$1" "$2" || return 1
    run "$2" --verify "$1" "$2" </dev/null >/dev/null
    PR=$?
    case $PR in
    0) VP=$2; say "Programm startet: $2" ;;
    1) say "FEHLER Programmkopie unterscheidet sich"; return 1 ;;
    *) say "FEHLER Programm startet nicht (rc $PR): $2"; return 2 ;;
    esac
    return 0
}

cleanup() {
    for F in cicapps doom probe next sysinfo.txt install.req install.res progress compat auto; do rm -f "${T}_$F"; done
    if [ "$KEEPLOCK" != "1" ]; then rm -f "${T}_lock" "${T}_knob.state"; fi
    flush
}

restore() {
    if [ -f "${T}_cicapps" ]; then run "${T}_cicapps" --restore </dev/null >>"$LOG"
    elif [ -f "$CA/bin/cicapps" ]; then run "$CA/bin/cicapps" --restore </dev/null >>"$LOG"
    elif [ -f "${T}_probe" ]; then run "${T}_probe" restore </dev/null >>"$LOG"
    fi
    say "restore rc=$?"
}

# ---------- Status-Bildschirm waehrend das Skript arbeitet ----------
# Das Programm zeigt ${T}_progress an (base/status.h): title=, step=<id>|<stand>|<notiz>, end=<ok|fail>|<code>|<text>
# Der Text steht in PT und wird jedes Mal ganz geschrieben.
BG=""
PT=""
prog() {
    PT="$PT$*
"
    echo "$PT" >"${T}_progress"
}
bg_start() { # bg_start <programm> <argumente...>
    P=$1
    shift
    LD_LIBRARY_PATH=$LIBS:$LD_LIBRARY_PATH "$P" "$@" </dev/null >>"$LOGD/STDOUT.TXT" &
    BG=$!
}
bg_stop() { # bg_stop <sekunden>: nach "end=" auf das Ende warten; haengt es, beenden und Bildschirm zuruecksetzen
    [ -n "$BG" ] || return 0
    N=0
    while kill -0 "$BG" 2>/dev/null && [ $N -lt "$1" ]; do sleep 1; N=$((N + 1)); done
    if kill -0 "$BG" 2>/dev/null; then
        say "Status-Bildschirm reagiert nicht - wird beendet"
        kill "$BG"
        sleep 2
        kill -0 "$BG" 2>/dev/null && kill -9 "$BG"
    fi
    wait "$BG"
    BR=$?
    BG=""
    [ $BR -eq 0 ] && return 0
    say "Status-Bildschirm Ende rc=$BR"
    case $BR in 5 | 7) ;; *) restore ;; esac
}

# ---------- Versionen und installiertes Manifest ($CA/INSTALLED.TXT) ----------
ok_id() { case "$1" in '' | *[!a-z0-9_]*) return 1 ;; esac; return 0; }
ok_ver() { case "$1" in '' | *[!0-9.]*) return 1 ;; esac; return 0; }

# Wert aus einer Manifest-Datei: man_get DATEI core|stick|<id>   (app=<id>|<ver>, has=<id>|<ver>)
man_get() {
    v=""
    [ -f "$1" ] || { echo ""; return; }
    while IFS= read -r l; do
        case "$l" in
        "$2="*) v=${l#*=} ;;
        "app=$2|"*) v=${l#*"|"} ;;
        esac
    done <"$1"
    echo "$v"
}

# installiertes Manifest aendern: inst_set core|lang|<id> <wert>  (leer = Eintrag entfernen)
inst_set() {
    n="$CA/INSTALLED.TXT.new"
    : >"$n" || return 1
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
    mv -f "$n" "$CA/INSTALLED.TXT"
}

# freier Platz in KB: die Zahl vor "nn%" in df -k; leer, wenn nicht auswertbar (jede Kopie wird ohnehin verglichen)
free_kb() {
    PW=""
    for W in $(df -k "$1" 2>/dev/null); do
        case "$W" in
        [0-9]*%)
            case "$PW" in '' | *[!0-9]*) ;; *) echo "$PW" ;; esac
            return
            ;;
        esac
        PW=$W
    done
}

space_ok() { # space_ok <benoetigte KB>
    f=$(free_kb "$CA")
    if [ -z "$f" ]; then say "Speicher nicht lesbar - Kopie wird verglichen"; return 0; fi
    say "Speicher frei ${f} KB, benoetigt $1 KB"
    [ "$f" -gt "$1" ]
}

JOB=""
RT=""
ERRS=0
res() {
    RT="$RT$*
"
    echo "$RT" >"${T}_install.res"
    say "Ergebnis: $*"
    case "$1" in
    OK*) [ -n "$JOB" ] && prog "step=$JOB|ok|" ;;
    *)
        ERRS=$((ERRS + 1))
        [ -n "$JOB" ] && prog "step=$JOB|fail|"
        ;;
    esac
    return 0
}

inst_core() { # inst_core <ver>
    md "$CA" && md "$CA/bin" && md "$CA/data" || { res "ERR core $1 Ordner nicht anlegbar"; return 1; }
    need=$(( $(size "$APP/bin/cicapps") / 1024 * 2 + 1024 ))
    space_ok "$need" || { res "ERR core $1 zu wenig Speicher"; return 1; }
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
        for F in "$APP"/data/*.ini "$APP"/data/*.csv; do [ -f "$F" ] && cp "$F" "$CA/data/${F##*/}"; done
        echo "$VERSION" >"$CA/data/uebernommen.txt"
    fi
    inst_set core "$1" || { res "ERR core $1 Manifest"; return 1; }
    # der Kern enthaelt den Code aller eingebauten Apps: installierte auf deren Stand setzen
    while IFS= read -r l; do
        case "$l" in
        has=*)
            i=${l#has=}
            v2=${i#*"|"}
            i=${i%%"|"*}
            if ok_id "$i" && ok_ver "$v2" && [ -n "$(man_get "$CA/INSTALLED.TXT" "$i")" ]; then inst_set "$i" "$v2"; fi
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
    md "$CA/bin" && md "$CA/doom" || { res "ERR install doom Ordner"; return 1; }
    copy_ok "$APP/bin/doom" "$CA/bin/doom" || { rm -f "$CA/bin/doom"; res "ERR install doom Kopie fehlerhaft"; return 1; }
    for W in "$APP"/doom/*.wad "$APP"/doom/*.WAD; do
        [ -f "$W" ] || continue
        copy_ok "$W" "$CA/doom/${W##*/}" || { res "ERR install doom Kopie ${W##*/}"; return 1; }
    done
    return 0
}

# Backup-Platz vom Stick zurueckspielen: Programm, Daten, zuletzt INSTALLED.TXT (backup.h)
restore_backup() { # restore_backup <1|2>
    case "$1" in 1 | 2) ;; *) res "ERR restore ? ungueltig"; return 1 ;; esac
    B=$APP/BACKUP/$1
    V=$(man_get "$B/INSTALLED.TXT" core)
    ok_ver "$V" && [ -f "$B/cicapps" ] || { res "ERR restore Backup unvollstaendig"; return 1; }
    md "$CA" && md "$CA/bin" && md "$CA/data" || { res "ERR restore Ordner nicht anlegbar"; return 1; }
    space_ok $(( $(size "$B/cicapps") / 1024 * 2 + 4096 )) || { res "ERR restore zu wenig Speicher"; return 1; }
    if ! copy_ok "$B/cicapps" "$CA/bin/cicapps.new"; then rm -f "$CA/bin/cicapps.new"; res "ERR restore Kopie fehlerhaft"; return 1; fi
    for F in "$B"/data/*; do
        [ -f "$F" ] || continue
        if ! copy_ok "$F" "$CA/data/${F##*/}.new" || ! mv -f "$CA/data/${F##*/}.new" "$CA/data/${F##*/}"; then
            rm -f "$CA/data/${F##*/}.new" "$CA/bin/cicapps.new"
            res "ERR restore Daten ${F##*/}"
            return 1
        fi
    done
    copy_ok "$B/INSTALLED.TXT" "$CA/INSTALLED.TXT.new" && mv -f "$CA/bin/cicapps.new" "$CA/bin/cicapps" \
        && mv -f "$CA/INSTALLED.TXT.new" "$CA/INSTALLED.TXT" || { res "ERR restore Abschluss"; return 1; }
    [ -f "$CA/bin/doom" ] || inst_set doom "" # Doom ist nicht im Backup (Stick)
    res "OK restore $V"
}

# geplante Schritte fuer den Status-Bildschirm
plan_jobs() {
    PT=""
    prog "title=install"
    while read -r A I V; do
        case "$A" in
        core) prog "step=core|wait|" ;;
        install | update | uninstall) ok_id "$I" && prog "step=$A:$I|wait|" ;;
        uninstall-all) prog "step=remove|wait|" ;;
        restore) prog "step=restore|wait|" ;;
        esac
    done <"${T}_install.req"
}

# Auftrag ausfuehren, daneben den Verlauf zeigen
install_show() {
    if [ -f "${T}_install.req" ] && [ "$COMPAT" = ok ]; then
        plan_jobs
        bg_start "$PROG" --status --stick "$USB" --inst "$CA/INSTALLED.TXT"
    fi
    install_run
    JOB=""
    prog "end=ok|done|"
    bg_stop 20
    rm -f "${T}_progress"
}

install_run() {
    rm -f "${T}_install.res"
    RT=""
    ERRS=0
    if [ "$COMPAT" != ok ]; then rm -f "${T}_install.req"; res "ERR - - CIC nicht als kompatibel geprueft"; return; fi
    [ -f "${T}_install.req" ] || { res "ERR - - kein Auftrag"; return; }
    md "$CA"
    while read -r A I V; do
        say "Auftrag: $A $I $V"
        case "$A" in
        core) JOB=core ;;
        install | update | uninstall) if ok_id "$I"; then JOB="$A:$I"; else JOB=""; fi ;;
        uninstall-all) JOB=remove ;;
        restore) JOB=restore ;;
        *) JOB="" ;;
        esac
        [ -n "$JOB" ] && prog "step=$JOB|run|"
        case "$A" in
        restore) restore_backup "$I" ;;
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
    done <"${T}_install.req"
    rm -f "${T}_install.req"
    # Sprache des Sticks fuer die installierten Apps merken
    L=$(man_get "$APP/MANIFEST.TXT" lang)
    case "$L" in en | de) [ -f "$CA/INSTALLED.TXT" ] && inst_set lang "$L" ;; esac
    flush
}

remove_all() {
    case "$CA" in */cicapps) ;; *) say "FEHLER Zielpfad $CA"; return 1 ;; esac
    [ -d "$CA" ] || { say "nichts installiert"; return 0; }
    rm -rf "$CA"
    [ -d "$CA" ] && sleep 1 && rm -rf "$CA"
    [ ! -d "$CA" ]
}

# Programm fuer das Menue: vom Stick oder das installierte. Laeuft immer als Kopie aus /tmp, damit es den Verlauf
# auch dann zeigen kann, wenn das installierte Programm gerade ersetzt oder entfernt wird.
select_prog() {
    PROG=${T}_cicapps
    if [ ! -f "$PROG" ]; then
        if [ -f "$APP/bin/cicapps" ]; then copy_prog "$APP/bin/cicapps" "$PROG" || return 1
        elif [ -f "$CA/bin/cicapps" ]; then copy_prog "$CA/bin/cicapps" "$PROG" || return 1
        else return 1
        fi
    fi
    if [ -n "$(man_get "$CA/INSTALLED.TXT" core)" ]; then DATA=$CA/data; else DATA=$APP/data; fi
}

run_doom() {
    D=""
    if [ -f "$APP/bin/doom" ] && copy_ok "$APP/bin/doom" "${T}_doom"; then D=${T}_doom; elif [ -f "$CA/bin/doom" ]; then D=$CA/bin/doom; fi
    W=""
    for C in "$APP"/doom/DOOM2.WAD "$APP"/doom/doom2.wad "$APP"/doom/DOOM.WAD "$APP"/doom/doom.wad "$APP"/doom/DOOM1.WAD "$APP"/doom/doom1.wad \
        "$CA"/doom/DOOM2.WAD "$CA"/doom/doom2.wad "$CA"/doom/DOOM.WAD "$CA"/doom/doom.wad "$CA"/doom/DOOM1.WAD "$CA"/doom/doom1.wad \
        "$APP"/doom/freedoom1.wad "$CA"/doom/freedoom1.wad; do
        if [ -f "$C" ]; then W=$C; break; fi
    done
    if [ -z "$D" ] || [ -z "$W" ]; then say "Doom: Programm oder WAD fehlt"; return 0; fi
    say "Doom: $D mit $W"
    run "$D" -iwad "$W" -stick "$USB" </dev/null >>"$LOGD/STDOUT.TXT"
    R=$?
    rm -f "${T}_doom"
    say "doom Ende rc=$R"
    return $R
}

# ---------- Kompatibilitaetspruefung ----------
# Das Programm prueft beim Start sichtbar (Bildschirm, BMW-Oberflaeche, Drehknopf) und schreibt das Ergebnis nach
# LOG/COMPAT.TXT und ${T}_compat. Nur mit "ok" fuehrt dieses Skript Installationsauftraege aus.
COMPAT=no
compat_begin() { # Kopf von COMPAT.TXT; falsches System: gar nichts starten
    COMPAT=no
    C=$LOGD/COMPAT.TXT
    rm -f "${T}_compat"
    OS=${CA_OS:-$(uname -s 2>/dev/null)}
    echo "stick=$VERSION" >"$C"
    echo "system=$(uname -a 2>/dev/null)" >>"$C"
    case "$OS" in
    QNX | '') return 0 ;; # leer: uname fehlt - das Programm startet ohnehin nur auf QNX/SH4
    esac
    echo "reason=not QNX ($OS)" >>"$C"
    echo "result=no" >>"$C"
    say "Kompatibilitaet: kein QNX ($OS)"
    return 1
}

say "=== CIC Apps $VERSION ($MODE)"

# ---------- Notfall / Deinstallation ----------
if [ "$MODE" = "notfall" ] || [ "$MODE" = "uninstall" ]; then
    if [ -f "$APP/bin/cicapps" ]; then copy_prog "$APP/bin/cicapps" "${T}_cicapps"; fi
    if [ -f "$APP/bin/probe" ]; then copy_prog "$APP/bin/probe" "${T}_probe"; fi
    restore
    if [ "$MODE" = "uninstall" ]; then
        if remove_all; then say "CIC Apps vom CIC entfernt"; else say "FEHLER beim Entfernen"; fi
    fi
    KEEPLOCK=0
    cleanup
    say "Sperre aufgehoben, fertig"
    flush
    exit 0
fi

# Sperre: laeuft schon oder ist abgestuerzt -> kein neuer Start bis zum CIC-Neustart (oder Notfall-Stick)
if [ -f "${T}_lock" ]; then
    say "Sperre ${T}_lock vorhanden (laeuft schon oder letzter Lauf abgestuerzt) - kein Start"
    flush
    exit 0
fi
echo $$ >"${T}_lock" || { say "FEHLER ${T}_lock nicht schreibbar"; flush; exit 80; }
KEEPLOCK=0

# ---------- Machbarkeitstest / Analyse ----------
if [ "$MODE" = "probe" ] || [ "$MODE" = "analyse" ]; then
    LG=$(man_get "$APP/MANIFEST.TXT" lang)
    say "Lader: $(ls -l /usr/lib/ldqnx.so.2)"
    for L in libc.so.2 libgf.so.1 libproject_qnxapp_collect_srvlayermanager_client.so; do
        say "$L: $(ls /lib/$L /usr/lib/$L /proc/boot/$L /lib/dll/$L 2>/dev/null)"
    done
    flush
    # Zuerst das eigene Programm: startet es, zeigt es ab hier jeden Schritt an
    RC=99
    copy_prog "$APP/bin/probe" "${T}_probe"
    if [ -f "${T}_probe" ]; then
        run "${T}_probe" hallo </dev/null >"$LOGD/HALLO.TXT" 2>&1
        RC=$?
        say "probe hallo rc=$RC"
        flush
    fi
    PT=""
    prog "title=test"
    prog "step=start|ok|"
    prog "step=compat|run|"
    prog "step=system|wait|"
    [ "$MODE" = "analyse" ] && prog "step=flash|wait|"
    prog "step=picture|wait|"
    prog "step=data|wait|"
    [ $RC -eq 0 ] && bg_start "${T}_probe" status "${T}_progress" "${LG:-de}" "$LOGD/fs0.img"
    if compat_begin && [ $RC -eq 0 ]; then
        run "${T}_probe" check </dev/null >>"$LOGD/COMPAT.TXT"
        CR=$?
        case $CR in 0) COMPAT=ok ;; 3 | 4 | 5) ;; *) echo "reason=check program did not run (rc $CR)" >>"$LOGD/COMPAT.TXT" ;; esac
        echo "result=$COMPAT" >>"$LOGD/COMPAT.TXT"
        say "Kompatibilitaet: $COMPAT (rc $CR)"
    fi
    if [ "$COMPAT" = ok ]; then prog "step=compat|ok|ok"; else prog "step=compat|fail|LOG/COMPAT.TXT"; fi
    flush
    # Systemlisten fuer die Auswertung (nur lesen); fehlt ein Befehl, steht der Fehler in der Datei
    prog "step=system|run|"
    {
        echo "== tools"
        for X in cat head tail sed grep tr cmp cut awk date mkdir rmdir mv cp rm ls df uname sleep sync pidin kill sloginfo use dumpifs io-net route ping; do type $X; done
        echo "== uname"; uname -a
        echo "== mount"; mount
        echo "== tmp"; ls -l /tmp /dev/shmem
        echo "== pidin"; pidin -f na
        echo "== pidin info"; pidin info
        echo "== /dev"; ls -l /dev
        for X in /dev/*; do [ -d "$X" ] && { echo "== $X"; ls -l "$X"; }; done
        echo "== libs"; ls -l /lib /lib/dll /usr/lib /proc/boot
        echo "== bin"; ls -l /bin /usr/bin /sbin /usr/sbin /opt/bin /mnt/EFS_RO/opt/bin /mnt/EFS_RO/bin
        echo "== mnt"; ls -l /mnt /mnt/hbdebug /mnt/EFS_RO/Hmi/data/ro/Plugins
        echo "== df"; df -k
        # Netzwerk fuer das Telefon-Terminal; Geraeteadressen (MAC) werden weggelassen
        echo "== net"
        ifconfig -a | while IFS= read -r X; do case "$X" in *address:*) echo "        address: -" ;; *) echo "$X" ;; esac; done
        netstat -an
        ls -l /dev/socket /dev/io-net
        echo "== usb"; usb
        echo "== coding"; /opt/bin/codingtool get gHMI fREMOTE_HMI
    } >"$LOGD/SYSTEM.TXT" 2>&1
    prog "step=system|ok|LOG/SYSTEM.TXT"
    flush
    if [ "$MODE" = "analyse" ]; then
        # Kopie des Flash-Inhalts NUR LESEN, fuer die Auswertung am PC (enthaelt private Daten: nicht teilen)
        prog "step=flash|run|"
        say "Flash lesen nach $LOGD/fs0.img, frei auf dem Stick: $(free_kb "$USB") KB"
        rm -f "$LOGD/fs0.img"
        cp /dev/fs0 "$LOGD/fs0.img"
        FR=$?
        FS=$(size "$LOGD/fs0.img")
        say "Flash-Kopie Ende rc=$FR Groesse $FS"
        if [ $FR -ne 0 ] || [ "$FS" = 0 ]; then # z. B. Stick voll: Teilkopie weg, damit die Protokolle noch Platz haben
            rm -f "$LOGD/fs0.img"
            say "FEHLER Flash-Kopie unvollstaendig (Stick voll?) - geloescht, Test geht weiter"
            prog "step=flash|fail|"
        else
            prog "step=flash|ok|$((FS / 1048576)) MB"
        fi
        flush
    fi
    if [ $RC -eq 0 ]; then
        KT=$PT
        prog "end=ok|picture|"
        BR=0
        bg_stop 25
        VIEW=quiet
        DR=99
        if [ "$BR" = 0 ]; then
            run "${T}_probe" bild 15 </dev/null >"$LOGD/BILD.TXT" 2>&1
            RC=$?
            say "probe bild rc=$RC"
            case $RC in
                0) VIEW=live ;;
                7) ;;
                *) run "${T}_probe" restore </dev/null >>"$LOGD/BILD.TXT" 2>&1 ;;
            esac
        else
            echo "BMW priority or status error: $BR" >"$LOGD/BILD.TXT"
        fi
        if [ "$COMPAT" = ok ]; then
            flush
            run "${T}_probe" daten 90 "$APP/MANIFEST.TXT" "${LG:-de}" "$VIEW" </dev/null >"$LOGD/DATEN.TXT" 2>&1
            DR=$?
            say "probe daten rc=$DR"
            case $DR in 0 | 3 | 5 | 6 | 7) ;; *) run "${T}_probe" restore </dev/null >>"$LOGD/DATEN.TXT" 2>&1 ;; esac
            [ "$DR" = 0 ] || VIEW=quiet
        fi
        if [ "$VIEW" = quiet ]; then
            say "=== Test Ende (BMW retains display)"
            cleanup
            exit 0
        fi
        # Ergebnis stehen lassen, bis der Stick abgezogen wird (hoechstens 60 s)
        PT=$KT
        if [ $RC -eq 0 ]; then prog "step=picture|ok|"; else prog "step=picture|fail|"; fi
        if [ $DR -eq 0 ]; then prog "step=data|ok|LOG/DATEN.TXT"; else prog "step=data|warn|LOG/DATEN.TXT"; fi
        if [ "$COMPAT" = ok ]; then prog "end=ok|test_ok|"; else prog "end=fail|test_no|$(man_get "$LOGD/COMPAT.TXT" reason)"; fi
        say "=== Test Ende"
        flush
        bg_start "${T}_probe" status "${T}_progress" "${LG:-de}" - 60 "$APP/MANIFEST.TXT"
        bg_stop 75
    else
        say "=== Test Ende (eigenes Programm startet nicht)"
    fi
    cleanup
    exit 0
fi

# ---------- Menue (apps / start) ----------
for F in data BACKUP BACKUP/1 BACKUP/1/data BACKUP/2 BACKUP/2/data; do md "$APP/$F"; done
say "Installiert: Kern $(man_get "$CA/INSTALLED.TXT" core)"

# Systeminfo - nur lesen
{
    echo "cicapps=$VERSION"
    echo "script=copie_scr.sh $VERSION ($MODE)"
    echo "mode=$MODE"
    echo "hb_free=$(free_kb /mnt/hbdebug)"
    echo "hb_need=$(( $(size "$APP/bin/cicapps") / 1024 * 2 + 1024 ))"
    echo "installed=$(man_get "$CA/INSTALLED.TXT" core)"
    echo "uname=$(uname -a 2>/dev/null)"
    if [ -x /opt/bin/codingtool ]; then
        R=$(/opt/bin/codingtool get gHMI fREMOTE_HMI 2>/dev/null)
        set -- $R
        V=$5
        echo "remote_hmi=${V#v}"
    fi
    if [ -d /mnt/hbdebug/cpl ]; then echo "cpl_installed=ja"; else echo "cpl_installed=nein"; fi
    if [ -d /mnt/hbdebug/aap ]; then echo "aa_installed=ja"; else echo "aa_installed=nein"; fi
    echo "tmp_free=$(free_kb /tmp)"
    A=""
    for W in $(ifconfig -a 2>/dev/null | while read -r K V R; do [ "$K" = inet ] && echo "$V"; done); do
        case "$W" in 127.* | 0.*) ;; *) A="$A $W" ;; esac
    done
    echo "net_addr=${A# }"
    echo "stick_free=$(free_kb "$USB")"
} >"${T}_sysinfo.txt"

if ! compat_begin; then
    cleanup
    exit 0
fi

if ! select_prog; then
    say "Kein Programm: weder auf dem Stick noch installiert, oder es startet nicht"
    cleanup
    exit 81
fi

ARGS=""
RUNS=0
while :; do
    RUNS=$((RUNS + 1))
    if [ $RUNS -gt 20 ]; then say "Schleifenschutz: Ende"; break; fi
    say "Start $PROG (Daten $DATA) $ARGS"
    flush
    run "$PROG" --stick "$USB" --data "$DATA" --inst "$CA/INSTALLED.TXT" $ARGS </dev/null >>"$LOGD/STDOUT.TXT"
    RC=$?
    say "cicapps Ende rc=$RC"
    case $RC in
    0) break ;;
    3 | 4 | 5 | 6 | 7) say "sauber beendet (3-5 nicht kompatibel, 6 Backup, 7 abgebrochen; siehe COMPAT.TXT, CICAPPS.TXT)"; break ;;
    10)
        N=$(line1 "${T}_next")
        rm -f "${T}_next"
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
        COMPAT=$(line1 "${T}_compat")
        install_show
        select_prog || break
        ARGS="--app manager"
        # automatische Updates ohne Fehler: direkt ins Menue; sonst zeigt "Verwalten" das Ergebnis
        if [ -f "${T}_auto" ]; then
            rm -f "${T}_auto"
            if [ $ERRS -eq 0 ]; then rm -f "${T}_install.res"; ARGS="--app launcher"; fi
        fi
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
flush
exit 0
