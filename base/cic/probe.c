/* probe.c: Machbarkeitstest fuer das CIC (freier Bau). Ohne libc-Strukturen, nur einfache Aufrufe.
 *
 *   probe hallo        schreibt ein paar Zeilen auf stdout (das Stick-Skript leitet in eine Datei um)
 *   probe bild [SEK]   zeigt SEK Sekunden (Standard 15, hoechstens 60) ein Testbild auf eigener Ebene,
 *                      dann Bildschirm zurueck an HmiMain
 *   probe check        Kompatibilitaetspruefung (hmi_read.h): nur lesen, nichts anzeigen
 *   probe status VERLAUF de|en [DATEI|-] [SEK] [MARKE]
 *                      Status-Bildschirm aus der Verlaufsdatei des Skripts (status.h), bis dort "end=" steht, dann noch
 *                      SEK Sekunden oder bis der Stick (Datei MARKE) fehlt; DATEI: Groesse waehrend des Kopierens
 *   probe daten SEK MARKE  Fahrzeugwerte SEK Sekunden live zeigen; jede Aenderung als Zeile auf stdout.
 *                      BMW hat Vorrang. 0 ok, 6 keine Daten, 7 ohne erneute Anzeige beendet
 *   probe --verify A B Dateien vergleichen (0 = gleich); das CIC hat kein cmp
 *   probe restore      nur HmiMains Ebene wieder zeigen (nach einem Absturz)
 *
 * Der Drehknopf wird nur bei "check" gesucht, nie bedient; das Testbild endet von selbst. Nichts wird geschrieben ausser stdout. */
#include "../fmt.h"
#include "../font.h"
#include "../gfx.h"
#include "../status.h"
#include "hmi_read.h"
#include "screen_cic.h"

extern int write(int fd, const void *buf, unsigned n);
extern int getpid(void);
extern long time(long *t);
extern int usleep(unsigned us);
extern int open(const char *path, int flags, ...);
extern int read(int fd, void *buf, unsigned n);
extern long lseek(int fd, long off, int whence);
extern int close(int fd);

extern int clock_gettime(int id, void *t);

#ifndef PROBE_VERSION
#define PROBE_VERSION "0.1.0"
#endif

static void out(const char *s) {
    char b[200];
    int n = fmt_s(b, sizeof b, "%s\n", s);
    write(1, b, (unsigned)(n < (int)sizeof b ? n : (int)sizeof b - 1));
}

static int num(const char *s) { return str_atoi(s); }

static u32 g_fb[CIC_W * CIC_H];

static void pattern(canvas *c, int left) {
    static const u32 bars[8] = {0xffffff, 0xffff00, 0x00ffff, 0x00ff00, 0xff00ff, 0xff0000, 0x0000ff, 0x000000};
    char b[64];
    int i;
    cv_fill(c, 0x090c10);
    for (i = 0; i < 8; i++) cv_rect(c, i * 160, 0, 160, 120, bars[i]);
    cv_hgrad(c, 0, 120, 1280, 40, 0x000000, 0xffffff);
    cv_rrect(c, 140, 190, 1000, 220, 20, 0x131920);
    cv_rect(c, 140, 190, 8, 220, 0x1c69d4);
    txt_draw(c, F_TITLE, 640, 215, "CIC Apps - Testbild", 0xf1f4f7, AL_CENTER);
    txt_draw(c, F_BODY, 640, 270, "Eigene Ebene neben HmiMain (Weg A). Ä Ö Ü ß °", 0x8b97a6, AL_CENTER);
    fmt_s(b, sizeof b, "%d", left);
    txt_draw(c, F_LARGE, 640, 312, b, 0x34c759, AL_CENTER);
    cv_disc(c, 1180, 300, 40, 0xff9f0a);
    cv_ring(c, 100, 300, 40, 30, 0x5aa9ff);
}

static int read_text(const char *path, char *b, int max) {
    int fd = open(path, 0), got = 0, r;
    if (fd < 0) return -1;
    while (got < max - 1 && (r = read(fd, b + got, (unsigned)(max - 1 - got))) > 0) got += r;
    close(fd);
    b[got] = 0;
    return got;
}

/* 0 = gleich */
static int verify(const char *a, const char *b) {
    static char x[8192], y[8192];
    int fa = open(a, 0), fb = open(b, 0), rc = 1;
    while (fa >= 0 && fb >= 0) {
        int n = 0, m = 0, r = 1, i;
        while (n < (int)sizeof x && (r = read(fa, x + n, sizeof x - (unsigned)n)) > 0) n += r;
        if (r < 0) break;
        while (m < (int)sizeof y && (r = read(fb, y + m, sizeof y - (unsigned)m)) > 0) m += r;
        if (r < 0) break;
        for (i = 0; i < n && i < m && x[i] == y[i]; i++) {}
        if (n != m || i != n) break;
        if (n < (int)sizeof x) { rc = 0; break; }
    }
    if (fa >= 0) close(fa);
    if (fb >= 0) close(fb);
    return rc;
}

/* laufende Notiz "123 MB kopiert" am Schritt "flash" */
static void show_size(st_view *v, const char *path) {
    char b[40];
    int i, fd;
    long n;
    for (i = 0; i < v->n; i++) if (str_eq(v->s[i].id, "flash") && v->s[i].state == SS_RUN) break;
    if (i == v->n || (fd = open(path, 0)) < 0) return;
    n = lseek(fd, 0, 2);
    close(fd);
    if (n < 0) return;
    fmt_s(b, sizeof b, TR("%d MB kopiert", "%d MB copied"), (int)(n >> 20));
    st_set(v, "flash", SS_RUN, b);
}

static int gone(const char *path) {
    int fd = path ? open(path, 0) : 0;
    if (fd > 0) close(fd);
    return fd < 0;
}

/* Gleicher, nur lesender Schutz fuer Status, Testbild, Live-Daten und Ende.
 * Rueckgabe 7: BMW behaelt den Bildschirm auch in den Folgeschritten. */
static hd_map map;
static hd_frame frame;
static kc_mem mem;
static int data_fd = -1;

static int prepare(void) {
    kc_u32 base = 0;
    int n;
    if (hmi_open(&mem, &data_fd, &base) != 0) return 0;
    n = hmi_data_find(data_fd, &mem, base, &map);
    if (!n) { close(data_fd); data_fd = -1; }
    return n;
}

static int blocked(void) {
    char line[80];
    hd_sample(&mem, &map, &frame);
    if (!frame.reasons) return 0;
    fmt_s(line, sizeof line, "BMW priority=%u app=%d", frame.reasons, frame.app);
    out(line);
    return 1;
}

static int guarded_open(int cid) {
    if (!prepare() || blocked()) return 0;
    if (scr_open(out, cid, 0, 0) == 0) return 1;
    scr_close();
    return 0;
}

static int status_mode(const char *path, const char *size_of, int hold, const char *marker) {
    static st_view v;
    static char buf[4096];
    canvas c;
    u32 tick = 0;
    long t0 = time(0), ended = 0; /* Zeit statt Bildzaehler: ein Bild dauert auf dem CIC laenger als der Takt */
    int missing = 0;
    cv_init(&c, g_fb, CIC_W, CIC_H);
    if (!guarded_open(303)) return 7;
    for (; time(0) - t0 < 3600; tick++) { /* spaetestens nach einer Stunde Ende */
        if (read_text(path, buf, sizeof buf) < 0) { if (++missing > 20) break; }
        else { missing = 0; st_follow(&v, buf); }
        if (size_of) show_size(&v, size_of);
        if (v.end) {
            if (!ended) ended = time(0);
            v.left_s = hold - (int)(time(0) - ended);
            if (v.left_s <= 0 || (tick % 5 == 0 && gone(marker))) break;
        }
        st_draw(&c, &v, tick * 100);
        if (blocked() || scr_present(&c)) { scr_close(); return 7; }
        usleep(100000);
    }
    scr_close();
    return 0;
}

static u32 ms_now(void) {
    unsigned t[2]; /* QNX: Sekunden, Nanosekunden (je 32 Bit) */
    clock_gettime(2, t);
    return t[0] * 1000u + t[1] / 1000000u;
}

static u32 rawnum(const hd_raw *r) { return (u32)r->raw[0] | ((u32)r->raw[1] << 8) | ((u32)r->raw[2] << 16) | ((u32)r->raw[3] << 24); }

/* eine Kachel: Name, Wert */
static void tile(canvas *c, int i, const char *name, int ok, const char *val) {
    int x = 30 + (i % 4) * 307, y = 128 + (i / 4) * 96;
    cv_rrect(c, x, y, 299, 88, 12, 0x131920);
    txt_draw(c, F_BODY, x + 16, y + 8, name, 0x8b97a6, AL_LEFT);
    txt_draw(c, F_TITLE, x + 16, y + 40, ok ? val : "--", ok ? 0xf1f4f7 : 0x4a5564, AL_LEFT);
}

static void data_draw(canvas *c, const hd_values *v, hd_raw *raw, int left) {
    char b[48];
    cv_fill(c, 0x090c10);
    cv_rect(c, 0, 0, c->w, 62, 0x131920);
    cv_rect(c, 0, 0, 6, 62, 0x1c69d4);
    txt_draw_vc(c, F_TITLE, 28, 0, 62, TR("Datentest", "Data test"), 0xf1f4f7, AL_LEFT);
    fmt_s(b, sizeof b, TR("noch %d s", "%d s left"), left);
    txt_draw_vc(c, F_TITLE, c->w - 28, 0, 62, b, 0x34c759, AL_RIGHT);
    txt_draw(c, F_BODY, 30, 78, TR("Im Stand: Licht an/aus  ·  Fahrertür auf/zu",
                                   "While parked: lights on/off  ·  driver's door"), 0xff9f0a, AL_LEFT);
    fmt_s(b, sizeof b, "%d km/h", v->speed_x10 / 10); tile(c, 0, TR("Tempo", "Speed"), v->ok & HV_SPEED, b);
    fmt_s(b, sizeof b, "%d", v->rpm); tile(c, 1, TR("Drehzahl", "RPM"), v->ok & HV_RPM, b);
    fmt_s(b, sizeof b, "%d °C", v->coolant); tile(c, 2, TR("Motor", "Engine"), v->ok & HV_COOLANT, b);
    fmt_s(b, sizeof b, "%d °C", v->oil); tile(c, 3, TR("Öl", "Oil"), v->ok & HV_OIL, b);
    fmt_s(b, sizeof b, "%d Nm", v->torque); tile(c, 4, TR("Drehmoment", "Torque"), v->ok & HV_TORQUE, b);
    fmt_s(b, sizeof b, "%d l", v->fuel_l); tile(c, 5, "Tank", v->ok & HV_FUEL, b);
    fmt_s(b, sizeof b, "%d km", v->range_km); tile(c, 6, TR("Reichweite", "Range"), v->ok & HV_RANGE, b);
    fmt_fixed(b, sizeof b - 8, v->outside_x10, 1); tile(c, 7, TR("Außen °C", "Outside °C"), v->ok & HV_OUTSIDE, b);
    fmt_s(b, sizeof b, "%d", v->gear); tile(c, 8, TR("Getriebe (Zahl)", "Gearbox (number)"), v->ok & HV_GEAR, b);
    fmt_s(b, sizeof b, "%d", v->reverse); tile(c, 9, TR("R-Gang (Zahl)", "Reverse (number)"), v->ok & HV_REVERSE, b);
    fmt_s(b, sizeof b, "%u %u", rawnum(&raw[HI_DOORS]), raw[HI_DOORS].raw[4]); tile(c, 10, TR("Türen (Zahl)", "Doors (number)"), raw[HI_DOORS].ok == 1, b);
    fmt_s(b, sizeof b, "%u %u", raw[HI_LIGHTS].raw[4], raw[HI_LIGHTS].raw[8]); tile(c, 11, TR("Licht (Zahl)", "Lights (number)"), raw[HI_LIGHTS].ok == 1, b);
    txt_draw(c, F_BODY, 30, 428, TR("BMW hat Vorrang. Messung läuft im Hintergrund weiter.",
                                    "BMW takes priority. Recording continues in the background."), 0x8b97a6, AL_LEFT);
}

/* Pro Quelle nur Aenderungen; keine Adressen, keine ungueltigen Nutzbytes.
 * Downsampling nur fuer laufende Messwerte, nicht fuer Vorrangwechsel. */
typedef struct { hd_raw raw; u32 at; int seen; } history;
static history before[HI_COUNT + HX_COUNT][HD_INST + 1];

static void record(u32 now, int i, int k, const hd_raw *r, int len, int urgent) {
    history *prev = &before[i][k];
    const char *name = i < HI_COUNT ? g_hd_items[i].name : hd_extra_name[i - HI_COUNT];
    char line[180];
    int j, n;
    if (prev->seen && prev->raw.ok == r->ok) {
        for (j = 0; j < len && prev->raw.raw[j] == r->raw[j]; j++) {}
        if (j == len || (!urgent && now - prev->at < 250)) return;
    }
    prev->seen = 1; prev->raw = *r; prev->at = now;
    if (k == HD_INST) n = fmt_s(line, sizeof line, "%u %s %d", now, name, r->ok);
    else n = fmt_s(line, sizeof line, "%u %s.%d %d", now, name, k, r->ok);
    if (r->ok == 1) {
        for (j = 0; j < len && n < (int)sizeof line - 4; j++)
            n += fmt_s(line + n, sizeof line - n, "%s%02x", j ? "" : " ", r->raw[j]);
    }
    out(line);
}

static void record_frame(u32 now) {
    int i, k;
    for (i = 0; i < HI_COUNT; i++) {
        int count = map.n[g_hd_items[i].cls], len = g_hd_items[i].len;
        int urgent = i == HI_GEAR || i == HI_REVERSE || i == HI_PDC;
        if (!len || i == HI_ODO) continue;
        record(now, i, HD_INST, &frame.selected[i], len, urgent);
        for (k = 0; k < count; k++) record(now, i, k, &frame.sources[i][k], len, urgent);
    }
    for (i = 0; i < HX_COUNT; i++) {
        for (k = 0; k < map.extra[i].n; k++) {
            hd_raw r = frame.extra[i][k];
            int len = 4;
            /* Nur die untersuchten Felder exportieren, keine Zwischenraeume. */
            if (i == HX_TEMP) {
                r.raw[0] = r.raw[4]; r.raw[1] = r.raw[5];
                for (len = 2; len < 6; len++) r.raw[len] = r.raw[len + 6];
            } else if (i == HX_PARK) len = 8;
            else if (i >= HX_REAR && i <= HX_SIDE) {
                int at = i == HX_REAR ? 20 : i == HX_TOP ? 16 : 12;
                for (len = 4; len < 8; len++) r.raw[len] = r.raw[at + len - 4];
            }
            record(now, HI_COUNT + i, k, &r, len, 1);
        }
    }
}

static int data_mode(int secs, const char *marker, int quiet) {
    canvas c;
    char b[150];
    int i, n, shown = 0, app = -2;
    u32 t0 = ms_now(), now, last = 0, reason = ~0u;
    n = prepare();
    fmt_s(b, sizeof b, "daten: %d classes in %u ms, rejected %d, incomplete %d", n, ms_now() - t0, map.rejected, map.incomplete);
    out(b);
    if (!n) { out("No verified data layout"); return 6; }
    for (i = 0; i < HC_COUNT; i++) {
        fmt_s(b, sizeof b, "class %d symbols=%d sources=%d", i, map.cls_ok[i], map.n[i]); out(b);
    }
    for (i = 0; i < HX_COUNT; i++) {
        fmt_s(b, sizeof b, "%s sources=%d overflow=%d", hd_extra_name[i], map.extra[i].n, map.extra[i].overflow); out(b);
    }
    if (quiet) out("BMW priority carried over");
    cv_init(&c, g_fb, CIC_W, CIC_H);
    t0 = ms_now();
    while ((now = ms_now() - t0) < (u32)secs * 1000) {
        hd_values v;
        hd_sample(&mem, &map, &frame);
        if (frame.reasons) {
            if (shown) { scr_close(); shown = 0; out("Live layer closed"); }
            quiet = 1;
        }
        if (app != frame.app || reason != frame.reasons) {
            app = frame.app; reason = frame.reasons;
            fmt_s(b, sizeof b, "%u app=%d priority=%u quiet=%d", now, app, reason, quiet); out(b);
        }
        if (!quiet && !shown) {
            if (scr_open(out, 304, 0, 0) != 0) { scr_close(); quiet = 1; out("Live open failed"); }
            else shown = 1;
        }
        if (shown && (!last || now - last >= 400)) {
            hd_decode(&frame, &v);
            data_draw(&c, &v, frame.selected, secs - (int)(now / 1000));
            if (scr_present(&c) != 0) { scr_close(); quiet = 1; shown = 0; out("Live show failed"); }
            last = now | 1;
        }
        record_frame(now);
        if (gone(marker)) { out("Stick removed"); quiet = 1; break; }
        usleep(50000);
    }
    if (shown) scr_close();
    close(data_fd);
    out(quiet ? "daten Ende: BMW" : "daten Ende");
    return quiet ? 7 : 0;
}

int main(int argc, char **argv) {
    char b[120];
    if (argc < 2 || str_eq(argv[1], "hallo")) {
        fmt_s(b, sizeof b, "probe %s hallo ok", PROBE_VERSION);
        out(b);
        fmt_s(b, sizeof b, "argc=%d pid=%d time=%u", argc, getpid(), (unsigned)time(0));
        out(b);
        return 0;
    }
    if (str_eq(argv[1], "--verify") && argc > 3) return verify(argv[2], argv[3]);
    if (str_eq(argv[1], "status") && argc > 3) {
        g_lang = str_eq(argv[3], "en") ? LANG_EN : LANG_DE;
        return status_mode(argv[2], argc > 4 && argv[4][0] == '/' ? argv[4] : 0, argc > 5 ? num(argv[5]) : 1, argc > 6 ? argv[6] : 0);
    }
    if (str_eq(argv[1], "daten")) {
        if (argc > 4) g_lang = str_eq(argv[4], "en") ? LANG_EN : LANG_DE;
        return data_mode(argc > 2 ? num(argv[2]) : 60, argc > 3 ? argv[3] : 0, argc > 5 && str_eq(argv[5], "quiet"));
    }
    if (str_eq(argv[1], "check")) return compat_check(out);
    if (str_eq(argv[1], "restore")) {
        int r = scr_restore_hmi();
        fmt_s(b, sizeof b, "restore %d", r);
        out(b);
        return r == 0 ? 0 : 1;
    }
    if (str_eq(argv[1], "bild")) {
        canvas c;
        int secs = argc > 2 ? num(argv[2]) : 15, t;
        if (secs < 3) secs = 3;
        if (secs > 60) secs = 60;
        cv_init(&c, g_fb, CIC_W, CIC_H);
        if (!guarded_open(302)) return 7;
        for (t = secs * 10; t > 0; t--) {
            if (blocked()) { scr_close(); return 7; }
            if (t % 10 == 0) {
                pattern(&c, t / 10);
                if (scr_present(&c)) { scr_close(); return 7; }
            }
            usleep(100000);
        }
        scr_close();
        out("bild ok");
        return 0;
    }
    out("probe: hallo | check | daten | bild [sek] | restore");
    return 2;
}
