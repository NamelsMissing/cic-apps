/* main_cic.c: "cicapps" auf dem CIC (QNX 6.3, SH4) - Weg A: laeuft aus /tmp, nichts wird installiert.
 *
 *   cicapps --stick /fs/usb0 [--app ID] [--data DIR] [--inst FILE]
 *   (--data: App-Daten, auf dem CIC installiert /mnt/hbdebug/cicapps/data; --inst: installiertes Manifest)
 *   Rueckgabe 20: Installationsauftrag in /tmp/cicapps_install.req (pkg.h), das Stick-Skript fuehrt ihn aus.
 *
 *   cicapps --verify A B: Dateien vergleichen (0 = gleich); das CIC hat kein cmp.
 *   cicapps --status: zeigt neben der Installation den Verlauf aus /tmp/cicapps_progress (status.h).
 *
 * Ablauf: eigene Bildschirmebene (Layer-Manager, libgf) -> Status-Bildschirm mit Pruefung und Backup (boot.h)
 * -> Menue -> vor einer Installation nochmals Backup -> Knopf an HmiMain zurueck
 * -> Bildschirm IMMER an HmiMain zurueck (Ebene 256) -> Ende.
 * In HmiMain wird nur das Knopf-Gate geschrieben (as_write), nie etwas in /dev/fs0*. Prioritaet 9 (nicht ueber HmiMain).
 * Ende: Langdruck/Schliessen, 2 min ohne Eingabe, Stick entfernt, SIGTERM.
 * Externe App (Freedoom): Name nach /tmp/cicapps_next, das Stick-Skript startet sie.
 *
 * Belege fuer die Schnittstellen: WISSEN_CIC.md Abschn. 3 und 4. Vieles hier ist VERMUTUNG bis zum
 * ersten Auto-Test (siehe docs/TESTING.md). */
#include "../app.h"
#include "../boot.h"
#include "../fileio.h"
#include "../fmt.h"
#include "../host.h"
#include "../log.h"
#include "../pkg.h"
#include "../vdata.h"
#include "../vdiag.h"
#include "hmi_read.h"
#include "knob_core.h"
#include "screen_cic.h"
#include <devctl.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/procfs.h>
#include <time.h>
#include <unistd.h>

#ifndef CICAPPS_VERSION
#define CICAPPS_VERSION "0.1.0"
#endif

#define OUR_CID 301      /* eigene Kennung (instmenu nutzt 300) */
#define PRIO_MAIN 9
#define PRIO_KNOB 10
#define POLL_US 10000
#define FRAME_MS 100
#define TMPF "/tmp/cicapps_" /* Vorsatz: /tmp ist auf dem CIC RAM ohne Ordner und ohne Umbenennen */
#define STATUS_MAX_MS 900000 /* Status-Bildschirm endet spaetestens nach 15 min */

static char g_stick[128] = "/fs/usb0", g_appdir[160], g_datadir[180], g_instfile[180] = "/mnt/hbdebug/cicapps/INSTALLED.TXT";
static char g_stickman[200], g_picdir[200], g_bkdir[200];
static kv g_info, g_manifest, g_installed;
static volatile sig_atomic_t g_sig;
static struct timespec g_t0;

/* ---- Host-Dienste ---- */
u32 host_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (u32)((t.tv_sec - g_t0.tv_sec) * 1000 + (t.tv_nsec - g_t0.tv_nsec) / 1000000);
}

void host_time(wall_time *w) {
    time_t now = time(0);
    struct tm tm;
    memset(w, 0, sizeof *w);
    if (now < 1600000000 || !localtime_r(&now, &tm)) return; /* Uhr nicht gestellt */
    w->year = tm.tm_year + 1900; w->mon = tm.tm_mon + 1; w->day = tm.tm_mday;
    w->hour = tm.tm_hour; w->min = tm.tm_min; w->sec = tm.tm_sec; w->wday = tm.tm_wday;
    w->valid = 1;
}

const char *host_data_dir(void) { return g_datadir; }
int host_is_cic(void) { return 1; }
int host_overlay(int on) { (void)on; return 0; } /* noch nicht belegt: siehe Mini-Anzeige */
const char *host_info(const char *key) { return kv_get(&g_info, key, 0); }
int host_app_enabled(const char *id) { return kv_get(&g_manifest, id, 0) != 0 || kv_get(&g_installed, id, 0) != 0; }
const char *host_path(int which) {
    switch (which) {
    case HP_STICK_MANIFEST: return g_stickman;
    case HP_INSTALLED: return g_instfile;
    case HP_REQUEST: return TMPF "install.req";
    case HP_PICTURES: return g_picdir;
    case HP_BACKUP: return g_bkdir;
    default: return TMPF "install.res";
    }
}

/* ---- HmiMain lesen ---- */
typedef struct { int fd; } as_ctx;
static pthread_mutex_t g_as_lock = PTHREAD_MUTEX_INITIALIZER;

static int as_read(void *ctx, kc_u32 addr, void *buf, kc_u32 n) {
    as_ctx *a = (as_ctx *)ctx;
    int r;
    pthread_mutex_lock(&g_as_lock);
    r = hmi_read(a->fd, addr, buf, n);
    pthread_mutex_unlock(&g_as_lock);
    return r;
}

/* Schreiben in HmiMain: NUR 4 Bytes an eine Gate-Adresse aus gate_allowed (gefundene Reglerobjekte). */
#define MAX_GATES 8
static kc_u32 g_gates[MAX_GATES];
static int g_ngates;

static int gate_allowed(kc_u32 addr) {
    int i;
    for (i = 0; i < g_ngates; i++) if (g_gates[i] == addr) return 1;
    return 0;
}

static int as_write(void *ctx, kc_u32 addr, const void *buf, kc_u32 n) {
    as_ctx *a = (as_ctx *)ctx;
    int r;
    if (n != 4 || !gate_allowed(addr)) { log_line("FEHLER: Schreiben 0x%08x (%u Bytes) verweigert", addr, n); return -1; }
    pthread_mutex_lock(&g_as_lock);
    if (lseek(a->fd, (off_t)addr, SEEK_SET) == (off_t)-1) r = -1;
    else r = (int)write(a->fd, buf, n);
    pthread_mutex_unlock(&g_as_lock);
    return r;
}

/* Zustand fuer --restore: "pid", dann je Zeile "gate wert" */
#define KNOB_STATE TMPF "knob.state"
static int g_hmi_pid;

static void state_write(void);

/* ---- Drehknopf-Thread: liest alle POLL_US, wandelt in Ereignisse, Ringpuffer zum Hauptthread ---- */
#define EVQ 128
static ev g_evq[EVQ];
static volatile unsigned g_evh, g_evt;
static kc_mem g_mem;
static kc_layout g_layout;
static kc_ctrl g_ctrl[KC_MAX];
static int g_nctrl;
static volatile int g_knob_run, g_knob_err;
static int g_keep_n;

static void evq_put(const ev *e) {
    unsigned h = g_evh;
    if (h - g_evt >= EVQ) return; /* voll: verwerfen */
    g_evq[h % EVQ] = *e;
    g_evh = h + 1;
}

static int evq_get(ev *e) {
    unsigned t = g_evt;
    if (t == g_evh) return 0;
    *e = g_evq[t % EVQ];
    g_evt = t + 1;
    return 1;
}

static void *knob_main(void *arg) {
    knob_dec dec[KC_MAX];
    struct sched_param sp;
    int i, logged = 0;
    (void)arg;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = PRIO_KNOB;
    pthread_setschedparam(pthread_self(), SCHED_RR, &sp);
    for (i = 0; i < KC_MAX; i++) knob_reset(&dec[i]);
    while (g_knob_run) {
        u32 now = host_ms();
        if (g_mem.write && ++g_keep_n >= 20) { /* etwa alle 200 ms */
            int changed = 0;
            g_keep_n = 0;
            for (i = 0; i < g_nctrl; i++) {
                kc_u32 before = g_ctrl[i].saved;
                int was = g_ctrl[i].muted;
                if (kc_keep_muted(&g_mem, &g_ctrl[i]) != KC_OK) g_knob_err++;
                if (before != g_ctrl[i].saved || was != g_ctrl[i].muted) changed = 1;
            }
            if (changed) state_write();
        }
        for (i = 0; i < g_nctrl; i++) {
            ev out[4];
            int n, k;
            if (kc_read(&g_mem, &g_layout, &g_ctrl[i]) != KC_OK) { g_knob_err++; continue; }
            n = knob_decode(&dec[i], g_ctrl[i].pos, g_ctrl[i].push, now, out, 4);
            for (k = 0; k < n; k++) evq_put(&out[k]);
            if (n && logged < 200) {
                logged++;
                log_line("Regler %d: pos %d push %d tilt %d", i, g_ctrl[i].pos, g_ctrl[i].push, g_ctrl[i].tilt);
            }
        }
        usleep(POLL_US);
    }
    return 0;
}

/* ---- Bildschirm: base/cic/screen_cic.c ---- */
static void scr_log(const char *line) { log_line("%s", line); }

/* ---- Hilfen ---- */
static void on_signal(int s) { g_sig = s; }

static void write_next(const char *id) {
    char p[64];
    fmt_s(p, sizeof p, "%snext", TMPF);
    if (!id) { unlink(p); return; }
    file_write_all(p, id, str_len(id)); /* /tmp: rename kann scheitern, file_write_all faellt zurueck */
}

static int read_lang(const char *path) {
    static char buf[4096];
    char *cur = buf, *line;
    if (file_read_all(path, buf, sizeof buf) < 0) return -1;
    while ((line = line_next(&cur)) != 0) if (str_starts(line, "lang=")) return lang_parse(line + 5);
    return -1;
}

static void load_apps(kv *k, const char *path) {
    static char buf[4096];
    char *cur = buf, *line;
    kv_clear(k);
    if (file_read_all(path, buf, sizeof buf) < 0) return;
    while ((line = line_next(&cur)) != 0) {
        char id[24], ver[24];
        if (!str_starts(line, "app=")) continue;
        csv_field(line + 4, '|', 0, id, sizeof id);
        csv_field(line + 4, '|', 1, ver, sizeof ver);
        if (id[0]) kv_set(k, id, ver);
    }
}

static void state_write(void) {
    char buf[400];
    int pos, i;
    pos = fmt_s(buf, sizeof buf, "%d\n", g_hmi_pid);
    for (i = 0; i < g_nctrl && pos < (int)sizeof buf - 40; i++)
        if (g_ctrl[i].muted) pos += fmt_s(buf + pos, (int)sizeof buf - pos, "%u %u\n", g_ctrl[i].gate, g_ctrl[i].saved);
    file_write_all(KNOB_STATE, buf, pos);
}

static void unmute_all(void) {
    int i, bad = 0;
    if (!g_mem.write) return;
    for (i = 0; i < g_nctrl; i++) if (kc_unmute(&g_mem, &g_ctrl[i]) != KC_OK) bad++;
    log_line("Knopf an HmiMain zurueck (%d Fehler)", bad);
    if (!bad) unlink(KNOB_STATE);
}

/* nach Absturz: Gates aus KNOB_STATE zuruecksetzen (nur wenn HmiMain noch derselbe Prozess ist) */
static int restore_knob(void) {
    static char buf[400];
    char *cur = buf, *line, path[40];
    int pid, fd, bad = 0;
    kc_u32 base = 0;
    as_ctx as;
    if (file_read_all(KNOB_STATE, buf, sizeof buf) <= 0) return 0;
    line = line_next(&cur);
    pid = line ? str_atoi(line) : 0;
    if (pid <= 0 || hmi_find(&base) != pid) { unlink(KNOB_STATE); return 0; } /* HmiMain neu gestartet: nichts zu tun */
    fmt_s(path, sizeof path, "/proc/%d/as", pid);
    if ((fd = open(path, O_RDWR)) < 0) return 1;
    as.fd = fd;
    g_mem.ctx = &as;
    g_mem.read = as_read;
    g_mem.write = as_write;
    while ((line = line_next(&cur)) != 0) {
        kc_u32 gate = 0, val = 0;
        char *s = line;
        while (*s >= '0' && *s <= '9') gate = gate * 10 + (kc_u32)(*s++ - '0');
        while (*s == ' ') s++;
        while (*s >= '0' && *s <= '9') val = val * 10 + (kc_u32)(*s++ - '0');
        if (!gate) continue;
        if (g_ngates < MAX_GATES) g_gates[g_ngates++] = gate;
        if (kc_restore_gate(&g_mem, gate, val) != KC_OK) bad++;
    }
    close(fd);
    if (!bad) unlink(KNOB_STATE);
    return bad ? 1 : 0;
}

static u32 g_fb[CIC_W * CIC_H];
static canvas g_cv;
static st_view g_sv;
static as_ctx g_as = {-1};
static kc_u32 g_base;
static pthread_t g_th;
static int g_th_ok;
static hd_map g_hd;
static int g_hd_n;
static char g_ca[180];

/* ---- Start-Pruefungen fuer boot.c: 0 = passt ---- */
static int ck_hmi(char *note, int n) {
    char p[40];
    int pid = hmi_find(&g_base);
    if (pid <= 0) { str_cpy(note, pid < 0 ? "HmiMain x2" : TR("HmiMain fehlt", "HmiMain missing"), n); return -1; }
    log_line("HmiMain pid %d, Basis 0x%08x", pid, g_base);
    fmt_s(p, sizeof p, "/proc/%d/as", pid);
    g_hmi_pid = pid;
    if ((g_as.fd = open(p, O_RDWR)) >= 0) g_mem.write = as_write; /* Stummschalten moeglich */
    else if ((g_as.fd = open(p, O_RDONLY)) >= 0) log_line("%s nur lesbar: Knopf wird nicht stummgeschaltet", p);
    else { fmt_s(note, n, TR("nicht lesbar (Fehler %d)", "not readable (error %d)"), errno); return -1; }
    g_mem.ctx = &g_as;
    g_mem.read = as_read;
    return 0;
}

static int ck_layout(char *note, int n) {
    const char *what = "";
    int rc = kc_layout_find(&g_mem, g_base, &g_layout, &what);
    if (rc != KC_OK) {
        fmt_s(note, n, "%s: %s", what, kc_err(rc));
        kv_set(&g_info, "hmi_known", TR("nein", "no"));
        return -1;
    }
    log_line("CCS ok=%d proxy 0x%x gate 0x%x turn 0x%x push 0x%x | EC ok=%d gate 0x%x", g_layout.k[0].ok, g_layout.k[0].off_proxy,
             g_layout.k[0].off_gate, g_layout.k[0].off_turn, g_layout.k[0].off_push, g_layout.k[1].ok, g_layout.k[1].off_gate);
    return 0;
}

/* Regler suchen, Knopf fuer HmiMain stummschalten, Lese-Thread starten */
static int ck_knob(char *note, int n) {
    hmi_scan_info si;
    int i, rc, ccs, nc = hd_prepare(&g_mem, g_base, &g_hd);
    if (!nc) { str_cpy(note, "Unknown data layout", n); return -1; }
    rc = hmi_scan(g_as.fd, &g_mem, &g_layout, g_ctrl, &g_nctrl, &si, nc ? &g_hd : 0);
    if (si.bad) g_hd.incomplete = 1;
    g_hd_n = hd_choose(&g_mem, &g_hd);
    log_line("Fahrzeugdaten: %d Klassen bekannt, %d gefunden, %d verworfen", nc, g_hd_n, g_hd.rejected);
    log_line("Suche: %d Bereiche, %d nicht lesbar, %d Regler, %d ueberzaehlig", si.maps, si.bad, g_nctrl, si.more);
    if (rc != KC_OK) { str_cpy(note, kc_err(rc), n); return -1; }
    {
        static hd_frame initial;
        hd_sample(&g_mem, &g_hd, &initial);
        if (!g_hd_n || initial.reasons) {
            str_cpy(note, TR("BMW hat Vorrang", "BMW takes priority"), n);
            return -1;
        }
    }
    for (i = 0; i < g_nctrl; i++)
        log_line("Regler %d: Art %s obj 0x%08x von 0x%x an 0x%x", i, g_ctrl[i].kind == KC_CCS ? "CCS" : "EC", g_ctrl[i].obj, g_ctrl[i].from, g_ctrl[i].to);
    kv_set(&g_info, "hmi_known", TR("ja (Drehknopf gefunden)", "yes (controller found)"));
    for (i = 0; i < g_nctrl && g_ngates < MAX_GATES; i++) g_gates[g_ngates++] = g_ctrl[i].gate;
    if (g_mem.write) {
        int muted = 0;
        for (i = 0; i < g_nctrl; i++) {
            rc = kc_mute(&g_mem, &g_ctrl[i]);
            if (rc == KC_OK && g_ctrl[i].muted) muted++;
            else if (rc != KC_OK) log_line("Regler %d stummschalten: %s", i, kc_err(rc));
        }
        state_write();
        log_line("Knopf stummgeschaltet: %d von %d Reglern", muted, g_nctrl);
    }
    ccs = g_ctrl[0].kind == KC_CCS;
    kv_set(&g_info, "knob", ccs ? (g_mem.write ? TR("HmiMain (CCS), stumm", "HmiMain (CCS), muted") : TR("HmiMain lesen (CCS)", "HmiMain read (CCS)"))
                                : (g_mem.write ? TR("HmiMain (EC), stumm", "HmiMain (EC), muted") : TR("HmiMain lesen (EC)", "HmiMain read (EC)")));
    g_knob_run = 1;
    if ((rc = pthread_create(&g_th, 0, knob_main, 0)) != 0) {
        g_knob_run = 0;
        log_line("Thread: Fehler %d", rc);
        fmt_s(note, n, "Thread %d", rc);
        return -1;
    }
    g_th_ok = 1;
    return 0;
}

static int ck_data(char *note, int n) {
    if (g_hd_n == HC_COUNT) { str_cpy(note, TR("gefunden", "found"), n); return 0; }
    str_cpy(note, g_hd_n ? TR("teilweise gefunden", "partly found") : TR("nicht gefunden - Apps zeigen --", "not found - apps show --"), n);
    return 1;
}

/* Werte aus HmiMain an die Apps geben. 1 = BMW hat Vorrang oder Status unklar */
static int feed(u32 now) {
    static hd_frame sample;
    hd_values v;
    if (!g_hd_n) return 1;
    hd_sample(&g_mem, &g_hd, &sample);
    if (sample.reasons) {
        log_line("BMW priority: %u", sample.reasons);
        return 1;
    }
    hd_decode(&sample, &v);
    vdata_inject(V_SPEED, v.speed_x10, (v.ok & HV_SPEED) != 0, now);
    vdata_inject(V_RPM, v.rpm, (v.ok & HV_RPM) != 0, now);
    vdata_inject(V_COOLANT, v.coolant * 10, (v.ok & HV_COOLANT) != 0, now);
    vdata_inject(V_OIL, v.oil * 10, (v.ok & HV_OIL) != 0, now);
    vdata_inject(V_TORQUE, v.torque, (v.ok & HV_TORQUE) != 0, now);
    vdata_inject(V_POWER, v.torque > 0 ? v.torque * v.rpm / 9549 : 0, (v.ok & (HV_TORQUE | HV_RPM)) == (HV_TORQUE | HV_RPM), now); /* berechnet */
    vdata_inject(V_FUEL, v.fuel_l * 10, (v.ok & HV_FUEL) != 0, now);
    vdata_inject(V_RANGE, v.range_km, (v.ok & HV_RANGE) != 0, now);
    vdata_inject(V_ODO, v.odo_km, (v.ok & HV_ODO) != 0, now);
    vdata_inject(V_OUTSIDE, v.outside_x10, (v.ok & HV_OUTSIDE) != 0, now);
    return 0;
}

/* Stick-Manifest mit INSTALLED.TXT vergleichen; warnt, wenn das installierte Programm fehlt */
static int ck_apps(char *note, int n) {
    static pkg_state ps;
    static char sm[4096], inst[4096];
    char p[220];
    if (file_read_all(g_stickman, sm, sizeof sm) < 0) sm[0] = 0;
    if (file_read_all(g_instfile, inst, sizeof inst) < 0) inst[0] = 0;
    pkg_load(&ps, sm, inst, 0, 0);
    pkg_summary(&ps, note, n);
    log_line("Apps: %s", note);
    fmt_s(p, sizeof p, "%s/bin/cicapps", g_ca);
    if (!ps.inst_core[0] || file_exists(p)) return 0;
    str_cpy(note, TR("Programm fehlt auf dem CIC - bitte neu installieren", "program missing on the CIC - please reinstall"), n);
    return 1;
}

/* App-Stick: Auftrag fuer Updates installierter Apps schreiben; das Skript fuehrt ihn sofort aus */
static int ck_updates(char *note, int n) {
    static pkg_state ps;
    static char sm[4096], inst[4096], req[2048];
    int cnt, len;
    if (file_read_all(g_stickman, sm, sizeof sm) < 0 || file_read_all(g_instfile, inst, sizeof inst) < 0) return 0;
    pkg_load(&ps, sm, inst, 0, 0);
    cnt = pkg_select_updates(&ps);
    if (!ps.inst_core[0] || !pkg_pending(&ps)) return 0;
    if (cnt) fmt_s(note, n, "%d Apps", cnt);
    else fmt_s(note, n, "%s -> %s", ps.inst_core, ps.stick_core);
    len = pkg_request(&ps, req, sizeof req);
    if (len <= 0 || file_write_all(TMPF "install.req", req, len) != 0 || file_write_all(TMPF "auto", "1\n", 2) != 0) {
        unlink(TMPF "install.req");
        str_cpy(note, TR("Auftrag nicht schreibbar", "Cannot write the job"), n);
        return -1;
    }
    log_line("Automatische Updates: %s", note);
    return 1;
}

/* Ergebnis: LOG/COMPAT.TXT fuer den Nutzer, /tmp/cicapps_compat als Freigabe fuer das Stick-Skript */
static void checked(int ok, const char *code, const char *why) {
    char p[220], b[200];
    int n = ok ? fmt_s(b, sizeof b, "display=%dx%d\ncontroller=%d\nresult=ok\n", CIC_W, CIC_H, g_nctrl)
               : fmt_s(b, sizeof b, "reason=%s\nresult=no\n", why);
    fmt_s(p, sizeof p, "%s/LOG/COMPAT.TXT", g_appdir);
    file_append(p, b, n < (int)sizeof b ? n : (int)sizeof b - 1);
    file_write_all(TMPF "compat", ok ? "ok\n" : "no\n", 3);
    kv_set(&g_info, "compat", ok ? "ok" : "no");
    log_line("Kompatibel: %s (%s)", ok ? "ja" : "nein", code);
}

static void present(const st_view *v) { st_draw(&g_cv, v, host_ms()); scr_present(&g_cv); }
static int stick_there(void) { return file_exists(g_stickman); }
static int want_quit(void) { return g_sig != 0; }
static void wait_ms(int ms) { usleep((unsigned)ms * 1000); }
static const char *app_name_of(const char *id) { const app_def *a = app_find(id); return a ? app_title(a) : id; }

/* immer der letzte Schritt: Knopf und Bildschirm an HmiMain zurueck */
static int finish(int code) {
    g_knob_run = 0;
    if (g_th_ok) pthread_join(g_th, 0);
    g_th_ok = 0;
    unmute_all();
    scr_close();
    if (g_as.fd >= 0) close(g_as.fd);
    log_line("=== Ende %d, Lesefehler Knopf %d", code, (int)g_knob_err);
    return code;
}

/* Fortschritt des Stick-Skripts zeigen, bis es "end=" schreibt (laeuft neben der Installation) */
static int status_mode(void) {
    static char buf[8192];
    char note[72];
    u32 t0 = host_ms(), ended = 0;
    if (ck_hmi(note, sizeof note) == 0 && ck_layout(note, sizeof note) == 0) ck_knob(note, sizeof note); /* nur zum Stummschalten */
    while (!g_sig && host_ms() - t0 < STATUS_MAX_MS) {
        ev e;
        while (evq_get(&e)) {}
        if (file_read_all(TMPF "progress", buf, sizeof buf) >= 0) st_follow(&g_sv, buf);
        present(&g_sv);
        if (g_sv.end && !ended) ended = host_ms() | 1;
        if (ended && host_ms() - ended > 900) break;
        wait_ms(100);
    }
    return finish(0);
}

int main(int argc, char **argv) {
    const char *start = 0;
    char p[220];
    int i, rc, exit_code = 0, status = 0, again = 0;
    u32 last_frame = 0, last_stick = 0, last_data = 0;
    boot_ops bo;

    clock_gettime(CLOCK_MONOTONIC, &g_t0);
    for (i = 1; i < argc; i++) {
        if (str_eq(argv[i], "--stick") && i + 1 < argc) str_cpy(g_stick, argv[++i], sizeof g_stick);
        else if (str_eq(argv[i], "--app") && i + 1 < argc) { start = argv[++i]; again = 1; }
        else if (str_eq(argv[i], "--data") && i + 1 < argc) str_cpy(g_datadir, argv[++i], sizeof g_datadir);
        else if (str_eq(argv[i], "--inst") && i + 1 < argc) str_cpy(g_instfile, argv[++i], sizeof g_instfile);
        else if (str_eq(argv[i], "--verify") && i + 2 < argc) return file_same(argv[i + 1], argv[i + 2]) == 1 ? 0 : 1;
        else if (str_eq(argv[i], "--status")) status = 1;
        else if (str_eq(argv[i], "--restore")) {
            /* nach einem Absturz: HmiMains Ebene wieder zeigen (nur vom Stick-Skript bei unnormalem Ende) */
            int rk = restore_knob(), rs = scr_restore_hmi();
            return rk == 0 && rs == 0 ? 0 : 1;
        }
    }
    fmt_s(g_appdir, sizeof g_appdir, "%s/CICAPPS", g_stick);
    if (!g_datadir[0]) fmt_s(g_datadir, sizeof g_datadir, "%s/data", g_appdir);
    fmt_s(g_stickman, sizeof g_stickman, "%s/MANIFEST.TXT", g_appdir);
    fmt_s(g_picdir, sizeof g_picdir, "%s/bilder", g_appdir);
    fmt_s(g_bkdir, sizeof g_bkdir, "%s/BACKUP", g_appdir);
    str_cpy(g_ca, g_instfile, sizeof g_ca); /* Installationsordner = Ordner von INSTALLED.TXT */
    for (i = str_len(g_ca); i > 0 && g_ca[i] != '/'; i--) {}
    g_ca[i] = 0;
    fmt_s(p, sizeof p, "%s/LOG/%s", g_appdir, status ? "STATUS.TXT" : "CICAPPS.TXT");
    log_open(p, 512 * 1024);
    log_line("=== cicapps %s Start (pid %d)%s", CICAPPS_VERSION, (int)getpid(), status ? " Status" : "");
    setprio(0, PRIO_MAIN);
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGHUP, on_signal);
    signal(SIGPIPE, SIG_IGN);
    fmt_s(p, sizeof p, "%ssysinfo.txt", TMPF);
    kv_load(&g_info, p);
    load_apps(&g_manifest, g_stickman);
    load_apps(&g_installed, g_instfile);
    {   /* Sprache: Stick-Manifest, sonst installiertes Manifest, sonst Deutsch */
        int l = read_lang(g_stickman);
        if (l < 0) l = read_lang(g_instfile);
        g_lang = l < 0 ? LANG_DE : l;
        log_line("Sprache: %s", g_lang == LANG_EN ? "en" : "de");
    }
    g_sv.app_name = app_name_of;

    /* Zuerst der Bildschirm: ab hier sieht man immer, was passiert */
    if (scr_open(scr_log, OUR_CID, 0, 0) != 0) {
        log_line("Bildschirm nicht verfuegbar - Ende");
        if (!status) checked(0, "screen", "screen is not 1280x480 or not available");
        return finish(5);
    }
    cv_init(&g_cv, g_fb, CIC_W, CIC_H);
    if (status) return status_mode();

    write_next(0);
    memset(&bo, 0, sizeof bo);
    bo.hmi = ck_hmi; bo.layout = ck_layout; bo.knob = ck_knob; bo.apps = ck_apps; bo.data = ck_data;
    if (str_eq(kv_get(&g_info, "mode", ""), "apps")) bo.updates = ck_updates;
    bo.checked = checked; bo.present = present; bo.event = evq_get;
    bo.stick = stick_there; bo.quit = want_quit; bo.wait = wait_ms; bo.ms = host_ms;
    bo.ca = g_ca; bo.backup_dir = g_bkdir;
    bo.free_kb = kv_geti(&g_info, "hb_free", -1);
    bo.need_kb = kv_geti(&g_info, "hb_need", 0);
    bo.must_backup = !str_eq(kv_get(&g_info, "mode", "apps"), "start");
    bo.quick = again;
    if ((rc = boot_run(&bo, &g_sv)) != BOOT_OK) return finish(rc); /* auch BOOT_UPDATE = 20: Auftrag ausfuehren */

    vdata_init(g_hd_n ? VSRC_HMI : VSRC_NONE, 0);
    vdiag_init(VDT_NONE); /* Diagnoseweg vom CIC aus noch nicht belegt */
    { ev e; while (evq_get(&e)) {} } /* Eingaben waehrend der Pruefung verwerfen */
    shell_init(start ? app_find(start) : 0, host_ms());
    while (!shell_exit()) {
        ev e;
        u32 now = host_ms();
        int had = 0;
        while (evq_get(&e)) { shell_event(&e, now); had = 1; }
        if (now - last_data >= 100) {
            last_data = now;
            if (feed(now)) { shell_quit(EXIT_REVERSE); break; } /* Rueckfahrkamera hat Vorrang: Bild sofort zurueck */
        }
        vdata_update(now);
        shell_tick(now);
        if (g_sig) { log_line("Signal %d", (int)g_sig); shell_quit(EXIT_SIGNAL); break; }
        if (now - last_stick >= 1000) {
            last_stick = now;
            if (!stick_there()) { shell_quit(EXIT_STICK); break; }
        }
        if (had || now - last_frame >= FRAME_MS) {
            shell_draw(&g_cv);
            scr_present(&g_cv);
            last_frame = now;
        }
        usleep(20000);
    }
    shell_stop_all();
    if (shell_exit() == EXIT_EXTERNAL && shell_external()) { write_next(shell_external()); exit_code = 10; }
    if (shell_exit() == EXIT_INSTALL) {
        /* vor jeder Aenderung sichern. Nicht vor "restore": das wuerde den Stand ueberschreiben, der zurueck soll;
         * der heutige Stand ist seit dem Einstecken gesichert. */
        char req[16];
        exit_code = 20;
        bo.must_backup = 1;
        file_read_all(TMPF "install.req", req, sizeof req); /* Anfang genuegt */
        if (!str_starts(req, "restore") && (rc = boot_backup(&bo, &g_sv)) != BOOT_OK) {
            unlink(TMPF "install.req");
            exit_code = rc;
        }
    }
    return finish(exit_code);
}
