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
 *                      Rueckwaertsgang: Bild sofort an HmiMain (Kamera), danach wieder da. 0 ok, 6 nichts gefunden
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

static int status_mode(const char *path, const char *size_of, int hold, const char *marker) {
    static st_view v;
    static char buf[4096];
    canvas c;
    u32 tick = 0;
    long t0 = time(0), ended = 0; /* Zeit statt Bildzaehler: ein Bild dauert auf dem CIC laenger als der Takt */
    int missing = 0;
    cv_init(&c, g_fb, CIC_W, CIC_H);
    if (scr_open(out, 303, 0, 0) != 0) { scr_close(); return 5; }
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
        scr_present(&c);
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
    txt_draw(c, F_BODY, 30, 78, TR("Nacheinander: Gas bis 2000  ·  Licht an/aus  ·  Fahrertür auf/zu  ·  Bremse + kurz R",
                                   "One by one: rev to 2000  ·  lights on/off  ·  driver's door  ·  brake + briefly R"), 0xff9f0a, AL_LEFT);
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
    fmt_s(b, sizeof b, "%u %u", rawnum(&raw[HI_DOORS]), raw[HI_DOORS].raw[4]); tile(c, 10, TR("Türen (Zahl)", "Doors (number)"), raw[HI_DOORS].ok, b);
    fmt_s(b, sizeof b, "%u %u", raw[HI_LIGHTS].raw[4], raw[HI_LIGHTS].raw[8]); tile(c, 11, TR("Licht (Zahl)", "Lights (number)"), raw[HI_LIGHTS].ok, b);
    txt_draw(c, F_BODY, 30, 428, TR("Bei R wechselt das Bild zur Kamera und kommt nach P von selbst zurück.",
                                    "In R the screen switches to the camera and returns by itself in P."), 0x8b97a6, AL_LEFT);
}

static int data_mode(int secs, const char *marker) {
    static hd_map h;
    static hd_raw cur[HI_COUNT], old[HI_COUNT];
    static u32 at[HI_COUNT];
    canvas c;
    kc_mem m;
    kc_u32 base = 0;
    char b[200];
    int fd, i, k, n, shown, rev0 = -1;
    u32 t0, now, last = 0, back = 0;
    if (hmi_open(&m, &fd, &base) != 0) { out("daten: HmiMain nicht lesbar"); return 3; }
    t0 = ms_now();
    n = hmi_data_find(fd, &m, base, &h);
    fmt_s(b, sizeof b, "daten: %d Klassen in %u ms, verworfen %d", n, ms_now() - t0, h.rejected);
    out(b);
    for (i = 0; i < HC_COUNT; i++) {
        fmt_s(b, sizeof b, "klasse %d: symbole %d objekte %d benutzt %d", i, h.cls_ok[i], h.n[i], h.use[i]);
        out(b);
    }
    if (!n) { close(fd); return 6; }
    cv_init(&c, g_fb, CIC_W, CIC_H);
    shown = scr_open(out, 304, 0, 0) == 0;
    if (!shown) scr_close();
    t0 = ms_now();
    for (i = 0; i < HI_COUNT; i++) old[i].ok = -2;
    while ((now = ms_now() - t0) < (u32)secs * 1000) {
        hd_values v;
        for (i = 0; i < HI_COUNT; i++) {
            int same = 1, len = g_hd_items[i].len;
            cur[i].ok = hd_get(&m, &h, i, &cur[i]);
            for (k = 0; k < len; k++) if (cur[i].raw[k] != old[i].raw[k]) same = 0;
            if ((same && cur[i].ok == old[i].ok) || (old[i].ok != -2 && now - at[i] < 250)) continue;
            at[i] = now;
            n = fmt_s(b, sizeof b, "%u %s %d", now, g_hd_items[i].name, cur[i].ok);
            for (k = 0; k < len && n < (int)sizeof b - 4; k++) n += fmt_s(b + n, (int)sizeof b - n, "%s%02x", k ? "" : " ", cur[i].raw[k]);
            out(b);
            old[i] = cur[i];
        }
        hd_read(&m, &h, &v);
        if (v.ok & HV_REVERSE) {
            if (rev0 < 0) rev0 = v.reverse; /* Test beginnt auf P */
            if (v.reverse != rev0) {
                back = now;
                if (shown) { scr_close(); shown = 0; out("R-Gang: Bild an HmiMain"); }
            } else if (!shown && back && now - back > 1500) {
                back = 0;
                shown = scr_open(out, 304, 0, 0) == 0;
                if (!shown) scr_close();
            }
        }
        if (shown && (now - last > 400 || !last)) {
            last = now | 1;
            data_draw(&c, &v, cur, secs - (int)(now / 1000));
            scr_present(&c);
        }
        if (gone(marker)) { out("Stick entfernt"); break; }
        usleep(50000);
    }
    if (shown) scr_close();
    close(fd);
    out("daten Ende");
    return 0;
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
        return data_mode(argc > 2 ? num(argv[2]) : 60, argc > 3 ? argv[3] : 0);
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
        if (scr_open(out, 302, 0, 0) != 0) {
            out("bild: Bildschirm nicht verfuegbar");
            scr_close();
            return 5;
        }
        for (t = secs * 2; t > 0; t--) {
            pattern(&c, (t + 1) / 2);
            scr_present(&c);
            usleep(500000);
        }
        scr_close();
        out("bild ok");
        return 0;
    }
    out("probe: hallo | check | daten | bild [sek] | restore");
    return 2;
}
