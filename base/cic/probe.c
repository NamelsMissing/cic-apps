/* probe.c: Machbarkeitstest fuer das CIC (freier Bau). Ohne libc-Strukturen, nur einfache Aufrufe.
 *
 *   probe hallo        schreibt ein paar Zeilen auf stdout (das Stick-Skript leitet in eine Datei um)
 *   probe bild [SEK]   zeigt SEK Sekunden (Standard 15, hoechstens 60) ein Testbild auf eigener Ebene,
 *                      dann Bildschirm zurueck an HmiMain
 *   probe check        Kompatibilitaetspruefung (hmi_read.h): nur lesen, nichts anzeigen
 *   probe restore      nur HmiMains Ebene wieder zeigen (nach einem Absturz)
 *
 * Der Drehknopf wird nur bei "check" gesucht, nie bedient; das Testbild endet von selbst. Nichts wird geschrieben ausser stdout. */
#include "../fmt.h"
#include "../font.h"
#include "../gfx.h"
#include "hmi_read.h"
#include "screen_cic.h"

extern int write(int fd, const void *buf, unsigned n);
extern int getpid(void);
extern long time(long *t);
extern int usleep(unsigned us);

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

int main(int argc, char **argv) {
    char b[120];
    if (argc < 2 || str_eq(argv[1], "hallo")) {
        fmt_s(b, sizeof b, "probe %s hallo ok", PROBE_VERSION);
        out(b);
        fmt_s(b, sizeof b, "argc=%d pid=%d time=%u", argc, getpid(), (unsigned)time(0));
        out(b);
        return 0;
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
    out("probe: hallo | check | bild [sek] | restore");
    return 2;
}
