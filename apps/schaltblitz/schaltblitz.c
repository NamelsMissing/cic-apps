/* schaltblitz.c: "Shift Light" - Drehzahl als LED-Leiste, blinkt ab der Schaltdrehzahl. Einstellbar.
 * Drehen: Seite (Anzeige / Einstellungen), Druecken: zurueck bzw. Wert aendern. Nur lesen. */
#include "app.h"
#include "icons.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "ui.h"
#include "vdata.h"

#define SB_VERSION "0.1.1"
#define LEDS 15

static int g_shift = 4200, g_pre = 1200, g_page, g_row, g_edit;
static ui_num g_num;
static u32 g_now;

static void cfg(char *p, int n) { path_join(p, n, host_data_dir(), "schaltblitz.ini"); }

static void b_open(void) {
    kv k;
    char p[256];
    cfg(p, sizeof p);
    kv_load(&k, p);
    g_shift = CLAMP(kv_geti(&k, "shift", 4200), 2000, 8000);
    g_pre = CLAMP(kv_geti(&k, "pre", 1200), 300, 3000);
    g_page = g_row = g_edit = 0;
}

static void save(void) {
    kv k;
    char p[256];
    kv_clear(&k);
    kv_seti(&k, "shift", g_shift);
    kv_seti(&k, "pre", g_pre);
    cfg(p, sizeof p);
    kv_save(&k, p);
}

static int b_input(const ev *e) {
    if (g_page == 1) {
        if (g_edit) {
            if (e->type == EV_TURN) ui_num_turn(&g_num, e->v, host_ms());
            else if (e->type == EV_PRESS) { if (g_row == 0) g_shift = g_num.value; else g_pre = g_num.value; save(); g_edit = 0; }
            else if (e->type == EV_BACK) g_edit = 0;
            return 1;
        }
        if (e->type == EV_TURN) { int r = g_row + e->v; if (r < 0) g_page = 0; else g_row = CLAMP(r, 0, 1); }
        else if (e->type == EV_PRESS) {
            g_edit = 1;
            g_num.value = g_row == 0 ? g_shift : g_pre;
            g_num.min = g_row == 0 ? 2000 : 300;
            g_num.max = g_row == 0 ? 8000 : 3000;
            g_num.step = 50;
            g_num.last_ms = 0;
        } else if (e->type == EV_BACK) g_page = 0;
        return 1;
    }
    if (e->type == EV_TURN && e->v > 0) { g_page = 1; g_row = 0; }
    else if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static void b_tick(u32 now) { g_now = now; }

static void b_draw(canvas *c) {
    int rpm, ok = vget(V_RPM, &rpm), i, on, flash;
    char b[32];
    cv_fill(c, COL_BG);
    ui_header(c, "Shift Light", g_page ? TR("Einstellungen", "Settings") : 0);
    if (g_page == 1) {
        fmt_s(b, sizeof b, TR("%d 1/min", "%d rpm"), g_edit && g_row == 0 ? g_num.value : g_shift);
        ui_row(c, 200, CONTENT_Y + 40, 880, 70, TR("Blitz ab", "Flash at"), b, g_row == 0, g_edit && g_row == 0);
        fmt_s(b, sizeof b, TR("%d 1/min davor", "%d rpm before"), g_edit && g_row == 1 ? g_num.value : g_pre);
        ui_row(c, 200, CONTENT_Y + 120, 880, 70, TR("Leiste beginnt", "Bar starts"), b, g_row == 1, g_edit && g_row == 1);
        return;
    }
    on = ok ? imap(rpm, g_shift - g_pre, g_shift, 0, LEDS) : 0;
    flash = ok && rpm >= g_shift && (g_now / 110) % 2 == 0;
    for (i = 0; i < LEDS; i++) {
        int x = 52 + i * 79, lit = i < on;
        u32 col = i < LEDS * 5 / 10 ? COL_OK : i < LEDS * 8 / 10 ? COL_WARN : COL_BAD;
        if (ok && rpm >= g_shift) col = flash ? 0x4a8cff : 0x0d1f3c;
        cv_disc(c, x + 30, CONTENT_Y + 62, 28, lit || (ok && rpm >= g_shift) ? col : COL_PANEL2);
    }
    if (flash) cv_rframe(c, 8, HEADER_H + 4, c->w - 16, c->h - HEADER_H - 12, 18, 10, 0x4a8cff);
    vfmt(V_RPM, b, sizeof b);
    txt_draw(c, F_HUGE, 640, CONTENT_Y + 130, b, ok ? (rpm >= g_shift ? 0x6aa8ff : COL_TEXT) : COL_FAINT, AL_CENTER);
    txt_draw(c, F_BODY, 640, CONTENT_Y + 276, TR("1/min", "rpm"), COL_DIM, AL_CENTER);
    vfmt(V_GEAR, b, sizeof b);
    txt_draw(c, F_BODY, 180, CONTENT_Y + 150, TR("Gang", "Gear"), COL_DIM, AL_CENTER);
    txt_draw(c, F_HUGE, 180, CONTENT_Y + 180, b, COL_SPORT, AL_CENTER);
    fmt_s(b, sizeof b, TR("Blitz ab %d", "Flash at %d"), g_shift);
    txt_draw(c, F_BODY, 1100, CONTENT_Y + 230, b, COL_DIM, AL_CENTER);
}


const app_def g_app_schaltblitz = {"schaltblitz", "Shift Light", SB_VERSION,
    "Drehzahl als Lichtleiste, die ab der Schaltdrehzahl blinkt - Schwelle einstellbar.",
    APP_NEEDS_DATA, b_open, b_input, b_tick, b_draw, 0, 0, icon_shiftlight, 0,
    "RPM light bar that flashes at your shift point."};
