/* main_cic.c: "cicapps" auf dem CIC (QNX 6.3, SH4) - Weg A: laeuft aus /tmp, nichts wird installiert.
 *
 *   cicapps --stick /fs/usb0 [--app ID] [--data DIR] [--inst FILE]
 *   (--data: App-Daten, auf dem CIC installiert /mnt/hbdebug/cicapps/data; --inst: installiertes Manifest)
 *   Rueckgabe 20: Installationsauftrag in /tmp/cicapps/install.req (pkg.h), das Stick-Skript fuehrt ihn aus.
 *
 * Ablauf: Protokoll auf dem Stick -> Systeminfo aus /tmp/cicapps/sysinfo.txt -> HmiMain finden und den
 * Drehknopf-Aufbau LESEN (knob_core) -> eigene Bildschirmebene (Layer-Manager, libgf) -> Hauptschleife
 * -> Bildschirm IMMER an HmiMain zurueck (Ebene 256) -> Ende.
 * Es wird nie in HmiMain oder /dev/fs0* geschrieben. Prioritaet 9 (nicht ueber HmiMain).
 * Ende: Langdruck/Schliessen, 2 min ohne Eingabe, Stick entfernt, SIGTERM.
 * Externe App (Freedoom): Name nach /tmp/cicapps/next, das Stick-Skript startet sie.
 *
 * Belege fuer die Schnittstellen: WISSEN_CIC.md Abschn. 3 und 4. Vieles hier ist VERMUTUNG bis zum
 * ersten Auto-Test (siehe docs/TESTING.md). */
#include "../app.h"
#include "../fileio.h"
#include "../fmt.h"
#include "../host.h"
#include "../log.h"
#include "../vdata.h"
#include "../vdiag.h"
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
#define TMPDIR "/tmp/cicapps"

static char g_stick[128] = "/fs/usb0", g_appdir[160], g_datadir[180], g_instfile[180] = "/mnt/hbdebug/cicapps/INSTALLED.TXT";
static char g_stickman[200], g_picdir[200];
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
    case HP_REQUEST: return TMPDIR "/install.req";
    case HP_PICTURES: return g_picdir;
    default: return TMPDIR "/install.res";
    }
}

/* ---- HmiMain lesen ---- */
typedef struct { int fd; } as_ctx;
static pthread_mutex_t g_as_lock = PTHREAD_MUTEX_INITIALIZER;

static int as_read(void *ctx, kc_u32 addr, void *buf, kc_u32 n) {
    as_ctx *a = (as_ctx *)ctx;
    int r;
    if (addr >= 0x7fff0000u || n > 0x7fff0000u - addr) return -1;
    pthread_mutex_lock(&g_as_lock);
    if (lseek(a->fd, (off_t)addr, SEEK_SET) == (off_t)-1) r = -1;
    else r = (int)read(a->fd, buf, n);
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
#define KNOB_STATE "/tmp/cicapps/knob.state"
static int g_hmi_pid;

static void state_write(void);

/* Prozess mit ausfuehrbarer Datei "HmiMain"; 0 keiner, -1 mehrere */
static int find_hmi(kc_u32 *base) {
    DIR *d = opendir("/proc");
    struct dirent *de;
    int pid = 0, seen = 0;
    if (!d) return 0;
    while ((de = readdir(d)) != 0) {
        int p = atoi(de->d_name), fd;
        char path[40];
        union { procfs_debuginfo i; char room[1100]; } u;
        if (p <= 1) continue;
        fmt_s(path, sizeof path, "/proc/%d/as", p);
        if ((fd = open(path, O_RDONLY)) < 0) continue;
        memset(&u, 0, sizeof u);
        if (devctl(fd, DCMD_PROC_MAPDEBUG_BASE, &u, sizeof u, 0) == EOK) {
            const char *s;
            u.room[sizeof u.room - 1] = 0;
            s = strrchr(u.i.path, '/');
            if (str_eq(s ? s + 1 : u.i.path, "HmiMain")) { seen++; pid = p; *base = (kc_u32)u.i.vaddr; }
        }
        close(fd);
    }
    closedir(d);
    return seen > 1 ? -1 : pid;
}

#define MAX_MAPS 2048
static procfs_mapinfo g_maps[MAX_MAPS];
static unsigned char g_scanbuf[65536];

static int scan_controllers(int fd, const kc_mem *m, const kc_layout *l, kc_ctrl *out, int *n) {
    int nm = 0, i, bad = 0, more = 0;
    *n = 0;
    if (devctl(fd, DCMD_PROC_MAPINFO, g_maps, sizeof g_maps, &nm) != EOK) { log_line("MAPINFO errno %d", errno); return KC_E_READ; }
    if (nm > MAX_MAPS) nm = MAX_MAPS;
    for (i = 0; i < nm; i++) {
        kc_u32 a = (kc_u32)g_maps[i].vaddr, s = (kc_u32)g_maps[i].size, off = 0;
        unsigned f = g_maps[i].flags;
        if (!(f & PROT_WRITE) || (f & (PROT_NOCACHE | MAP_PHYS)) || g_maps[i].vaddr >= 0x7fff0000ULL || !s) continue;
        if (s > 0x7fff0000u - a) s = 0x7fff0000u - a;
        while (off < s) {
            kc_u32 len = s - off < sizeof g_scanbuf ? s - off : (kc_u32)sizeof g_scanbuf;
            if (as_read((void *)m->ctx, a + off, g_scanbuf, len) != (int)len) { bad++; break; }
            more += kc_scan(m, l, a + off, g_scanbuf, len, out, n, KC_MAX);
            off += len;
        }
    }
    log_line("Suche: %d Bereiche, %d nicht lesbar, %d Regler, %d ueberzaehlig", nm, bad, *n, more);
    return *n ? KC_OK : KC_E_NONE;
}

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
    fmt_s(p, sizeof p, "%s/next", TMPDIR);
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
    if (pid <= 0 || find_hmi(&base) != pid) { unlink(KNOB_STATE); return 0; } /* HmiMain neu gestartet: nichts zu tun */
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

int main(int argc, char **argv) {
    const char *start = 0;
    char p[220];
    int i, pid, rc, fd = -1, exit_code = 0;
    kc_u32 base = 0;
    as_ctx as;
    pthread_t th;
    int th_ok = 0;
    canvas c;
    u32 last_frame = 0, last_stick = 0;
    const char *what = "";

    clock_gettime(CLOCK_MONOTONIC, &g_t0);
    for (i = 1; i < argc; i++) {
        if (str_eq(argv[i], "--stick") && i + 1 < argc) str_cpy(g_stick, argv[++i], sizeof g_stick);
        else if (str_eq(argv[i], "--app") && i + 1 < argc) start = argv[++i];
        else if (str_eq(argv[i], "--data") && i + 1 < argc) str_cpy(g_datadir, argv[++i], sizeof g_datadir);
        else if (str_eq(argv[i], "--inst") && i + 1 < argc) str_cpy(g_instfile, argv[++i], sizeof g_instfile);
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
    fmt_s(p, sizeof p, "%s/LOG/CICAPPS.TXT", g_appdir);
    log_open(p, 512 * 1024);
    log_line("=== cicapps %s Start (pid %d)", CICAPPS_VERSION, (int)getpid());
    setprio(0, PRIO_MAIN);
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGHUP, on_signal);
    signal(SIGPIPE, SIG_IGN);
    fmt_s(p, sizeof p, "%s/sysinfo.txt", TMPDIR);
    kv_load(&g_info, p);
    load_apps(&g_manifest, g_stickman);
    load_apps(&g_installed, g_instfile);
    {   /* Sprache: Stick-Manifest, sonst installiertes Manifest, sonst Deutsch */
        int l = read_lang(g_stickman);
        if (l < 0) l = read_lang(g_instfile);
        g_lang = l < 0 ? LANG_DE : l;
        log_line("Sprache: %s", g_lang == LANG_EN ? "en" : "de");
    }
    log_line("Apps: %d auf dem Stick, %d installiert, Daten %s", g_manifest.n, g_installed.n, g_datadir);
    write_next(0);
    vdata_init(VSRC_NONE, 0);
    vdiag_init(VDT_NONE); /* Diagnoseweg vom CIC aus noch nicht belegt */

    /* Drehknopf: HmiMain finden und Aufbau lesen (nur lesen) */
    pid = find_hmi(&base);
    if (pid <= 0) { log_line("HmiMain: %s - Ende", pid < 0 ? "mehrere" : "nicht gefunden"); kv_set(&g_info, "knob", TR("HmiMain nicht gefunden", "HmiMain not found")); return 3; }
    log_line("HmiMain pid %d, Basis 0x%08x", pid, base);
    fmt_s(p, sizeof p, "/proc/%d/as", pid);
    g_hmi_pid = pid;
    if ((fd = open(p, O_RDWR)) >= 0) g_mem.write = as_write; /* Stummschalten moeglich */
    else if ((fd = open(p, O_RDONLY)) >= 0) log_line("%s nur lesbar: Knopf wird nicht stummgeschaltet", p);
    else { log_line("%s: errno %d - Ende", p, errno); return 3; }
    as.fd = fd;
    g_mem.ctx = &as;
    g_mem.read = as_read;
    if ((rc = kc_layout_find(&g_mem, base, &g_layout, &what)) != KC_OK) {
        log_line("Drehknopf-Aufbau: %s bei %s - unbekannter Build, nichts angefasst, Ende", kc_err(rc), what);
        kv_set(&g_info, "hmi_known", "nein");
        close(fd);
        return 4;
    }
    log_line("CCS ok=%d proxy 0x%x gate 0x%x turn 0x%x push 0x%x | EC ok=%d gate 0x%x", g_layout.k[0].ok, g_layout.k[0].off_proxy,
             g_layout.k[0].off_gate, g_layout.k[0].off_turn, g_layout.k[0].off_push, g_layout.k[1].ok, g_layout.k[1].off_gate);
    if ((rc = scan_controllers(fd, &g_mem, &g_layout, g_ctrl, &g_nctrl)) != KC_OK) {
        log_line("Regler: %s - Ende", kc_err(rc));
        close(fd);
        return 4;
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
    kv_set(&g_info, "knob", g_ctrl[0].kind == KC_CCS ? (g_mem.write ? TR("HmiMain (CCS), stumm", "HmiMain (CCS), muted") : TR("HmiMain lesen (CCS)", "HmiMain read (CCS)"))
                                                    : (g_mem.write ? TR("HmiMain (EC), stumm", "HmiMain (EC), muted") : TR("HmiMain lesen (EC)", "HmiMain read (EC)")));

    if (scr_open(scr_log, OUR_CID, 0, 0) != 0) { log_line("Bildschirm nicht verfuegbar - Ende"); scr_close(); unmute_all(); close(fd); return 5; }
    g_knob_run = 1;
    if (pthread_create(&th, 0, knob_main, 0) == 0) th_ok = 1;
    else log_line("Thread: errno %d", errno);

    cv_init(&c, g_fb, CIC_W, CIC_H);
    shell_init(start ? app_find(start) : 0, host_ms());
    while (!shell_exit()) {
        ev e;
        u32 now = host_ms();
        int had = 0;
        while (evq_get(&e)) { shell_event(&e, now); had = 1; }
        vdata_update(now);
        shell_tick(now);
        if (g_sig) { log_line("Signal %d", (int)g_sig); shell_quit(EXIT_SIGNAL); break; }
        if (now - last_stick >= 1000) {
            last_stick = now;
            if (!file_exists(g_stickman)) { shell_quit(EXIT_STICK); break; }
        }
        if (had || now - last_frame >= FRAME_MS) {
            shell_draw(&c);
            scr_present(&c);
            last_frame = now;
        }
        usleep(20000);
    }
    shell_stop_all();
    g_knob_run = 0;
    if (th_ok) pthread_join(th, 0);
    unmute_all();
    scr_close();
    close(fd);
    if (shell_exit() == EXIT_EXTERNAL && shell_external()) { write_next(shell_external()); exit_code = 10; }
    if (shell_exit() == EXIT_INSTALL) exit_code = 20;
    log_line("=== Ende: %s, Lesefehler Knopf %d", shell_exit_name(shell_exit()), (int)g_knob_err);
    return exit_code;
}
