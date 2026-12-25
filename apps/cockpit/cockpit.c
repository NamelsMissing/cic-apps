/* cockpit.c: "Cockpit" - Fahrdaten auf dem ganzen Bildschirm. Seiten: Standard, Sport, Fahrt, xDrive.
 * Drehen: Seite, Druecken/Langdruck: zurueck. Nur lesen. */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "ui.h"
#include "vdata.h"

#define CP_VERSION "0.1.0"
#define CP_PAGES 4

static int g_page;
static u32 g_t0, g_last, g_drive_ms;
static unsigned long long g_acc; /* Summe km/h x10 * ms; /3600 = dm */
static u32 g_dist_dm;            /* Strecke seit Start in dm */
static int g_vmax, g_have_t0;

static void c_open(void) {
    g_page = 0;
    g_have_t0 = 0;
    g_dist_dm = 0;
    g_acc = 0;
    g_drive_ms = 0;
    g_vmax = 0;
}

static int c_input(const ev *e) {
    if (e->type == EV_TURN) g_page = (g_page + (e->v > 0 ? 1 : CP_PAGES - 1)) % CP_PAGES;
    else if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static void c_tick(u32 now) {
    int spd;
    if (!g_have_t0) { g_have_t0 = 1; g_t0 = now; g_last = now; return; }
    if (vget(V_SPEED, &spd)) {
        u32 dt = now - g_last;
        if (dt < 2000) {
            g_acc += (unsigned long long)(u32)spd * dt;
            g_dist_dm = (u32)(g_acc / 3600u); /* km/h x10 * ms -> dm */
            if (spd > 0) g_drive_ms += dt;
        }
        if (spd > g_vmax) g_vmax = spd;
    }
    g_last = now;
}

static int temp_state(int key, int warn, int bad) {
    int v;
    if (!vget(key, &v)) return ST_NODATA;
    return v >= bad ? ST_BAD : v >= warn ? ST_WARN : ST_OK;
}

static void tile_k(canvas *c, int x, int y, int w, int h, int key, const char *label, int state) {
    char b[24];
    vfmt(key, b, sizeof b);
    ui_tile(c, x, y, w, h, label, b, vunit(key), state);
}

static void page_standard(canvas *c) {
    int spd, rpm, ok_s = vget(V_SPEED, &spd), ok_r = vget(V_RPM, &rpm), lights = -1, doors = -1;
    char b[24];
    ui_panel(c, 20, CONTENT_Y, 440, CONTENT_H);
    vfmt(V_SPEED, b, sizeof b);
    txt_draw(c, F_HUGE, 240, CONTENT_Y + 30, b, ok_s ? COL_TEXT : COL_FAINT, AL_CENTER);
    txt_draw(c, F_BODY, 240, CONTENT_Y + 176, "km/h", COL_DIM, AL_CENTER);
    vfmt(V_RPM, b, sizeof b);
    txt_draw(c, F_BODY, 50, CONTENT_Y + 236, "Drehzahl", COL_DIM, AL_LEFT);
    txt_draw(c, F_BODYB, 430, CONTENT_Y + 236, b, ok_r ? COL_TEXT : COL_FAINT, AL_RIGHT);
    ui_hbar(c, 50, CONTENT_Y + 276, 380, 22, ok_r ? rpm : 0, 6000, ok_r && rpm >= 4500 ? COL_SPORT : COL_ACCENT2);
    vfmt(V_GEAR, b, sizeof b);
    txt_draw(c, F_BODY, 50, CONTENT_Y + 322, "Gang", COL_DIM, AL_LEFT);
    txt_draw(c, F_TITLE, 430, CONTENT_Y + 314, b, COL_TEXT, AL_RIGHT);
    ui_panel(c, 476, CONTENT_Y, 300, CONTENT_H);
    vget(V_LIGHTS, &lights);
    vget(V_DOORS, &doors);
    cv_clip(c, 476, CONTENT_Y, 300, CONTENT_H);
    ui_car_top(c, 626, CONTENT_Y + CONTENT_H / 2 + 30, 290, lights, doors);
    cv_unclip(c);
    tile_k(c, 792, CONTENT_Y, 226, 128, V_COOLANT, "Kühlmittel", temp_state(V_COOLANT, 1080, 1150));
    tile_k(c, 1034, CONTENT_Y, 226, 128, V_OIL, "Öl", temp_state(V_OIL, 1250, 1400));
    tile_k(c, 792, CONTENT_Y + 140, 226, 128, V_BATT, "Batterie", ST_OK);
    tile_k(c, 1034, CONTENT_Y + 140, 226, 128, V_OUTSIDE, "Außen", ST_OK);
    tile_k(c, 792, CONTENT_Y + 280, 226, 120, V_FUEL, "Tank", ST_OK);
    tile_k(c, 1034, CONTENT_Y + 280, 226, 120, V_RANGE, "Reichweite", ST_OK);
    if (vdata_count_valid() == 0) txt_draw(c, F_SMALL, 626, CONTENT_Y + 12, "Keine Fahrzeugdaten", COL_DIM, AL_CENTER);
}

static void page_sport(canvas *c) {
    int spd, rpm, ok_s = vget(V_SPEED, &spd), ok_r = vget(V_RPM, &rpm);
    char b[24];
    cv_rect(c, 0, HEADER_H, c->w, c->h - HEADER_H, 0x050608);
    ui_gauge(c, 250, 280, 185, 0, 260, ok_s ? vdisp(V_SPEED, spd) : 0, ok_s, 0, "km/h", 0, 0, 20);
    ui_gauge(c, 1030, 280, 185, 0, 6000, ok_r ? rpm : 0, ok_r, 4500, "x1000 1/min", 0, 0, 1000);
    vfmt(V_GEAR, b, sizeof b);
    txt_draw(c, F_HUGE, 640, CONTENT_Y + 6, b, COL_SPORT, AL_CENTER);
    vfmt(V_COOLANT, b, sizeof b);
    ui_tile(c, 520, CONTENT_Y + 176, 240, 100, "Kühlmittel °C", b, 0, temp_state(V_COOLANT, 1080, 1150));
    vfmt(V_OIL, b, sizeof b);
    ui_tile(c, 520, CONTENT_Y + 290, 240, 100, "Öl °C", b, 0, temp_state(V_OIL, 1250, 1400));
}

static void page_trip(canvas *c, u32 now) {
    char b[24], u[16];
    u32 dur = g_have_t0 ? (now - g_t0) / 1000 : 0;
    int avg = g_drive_ms ? (int)((unsigned long long)g_dist_dm * 36000ULL / g_drive_ms / 10) : 0; /* km/h x10 */
    fmt_fixed(b, sizeof b, (int)(g_dist_dm / 100), 2); /* dm -> km mit 2 Stellen */
    ui_tile(c, 20, CONTENT_Y, 400, 190, "Strecke seit Start", b, "km", g_have_t0 ? ST_OK : ST_NODATA);
    fmt_s(b, sizeof b, "%u:%02u", dur / 3600, (dur / 60) % 60);
    ui_tile(c, 440, CONTENT_Y, 400, 190, "Dauer", b, "h", ST_OK);
    fmt_fixed(b, sizeof b, avg, 1);
    ui_tile(c, 860, CONTENT_Y, 400, 190, "Ø Tempo (fahrend)", g_drive_ms ? b : "--", "km/h", g_drive_ms ? ST_OK : ST_NODATA);
    vfmt(V_CONS, b, sizeof b);
    ui_tile(c, 20, CONTENT_Y + 206, 400, 190, "Ø Verbrauch (Fahrzeug)", b, "l/100 km", vget(V_CONS, 0) ? ST_OK : ST_NODATA);
    fmt_s(u, sizeof u, "%d", vdisp(V_SPEED, g_vmax));
    ui_tile(c, 440, CONTENT_Y + 206, 400, 190, "Höchsttempo", g_vmax ? u : "--", "km/h", g_vmax ? ST_OK : ST_NODATA);
    vfmt(V_RANGE, b, sizeof b);
    ui_tile(c, 860, CONTENT_Y + 206, 400, 190, "Reichweite", b, "km", vget(V_RANGE, 0) ? ST_OK : ST_NODATA);
}

static void page_xdrive(canvas *c) {
    int f, ok = vget(V_FRONT_PCT, &f);
    char b[24];
    ui_panel(c, 20, CONTENT_Y, 600, CONTENT_H);
    ui_car_top(c, 320, CONTENT_Y + CONTENT_H / 2, 330, -1, -1);
    if (ok) {
        int fw = imap(f, 0, 100, 0, 200), rw = 200 - fw;
        cv_rrect(c, 320 - fw / 2, CONTENT_Y + 96, fw, 18, 9, COL_ACCENT2);
        cv_rrect(c, 320 - rw / 2, CONTENT_Y + CONTENT_H - 108, rw, 18, 9, COL_SPORT);
    }
    ui_panel(c, 640, CONTENT_Y, 620, CONTENT_H);
    txt_draw(c, F_BODY, 670, CONTENT_Y + 24, "Momentverteilung", COL_DIM, AL_LEFT);
    if (ok) {
        fmt_s(b, sizeof b, "%d : %d", f, 100 - f);
        txt_draw(c, F_HUGE, 950, CONTENT_Y + 80, b, COL_TEXT, AL_CENTER);
        txt_draw(c, F_BODY, 950, CONTENT_Y + 240, "vorne : hinten (%)", COL_DIM, AL_CENTER);
    } else {
        txt_draw(c, F_LARGE, 950, CONTENT_Y + 120, "--", COL_FAINT, AL_CENTER);
        txt_draw(c, F_BODY, 950, CONTENT_Y + 210, "Keine Momentverteilung verfügbar.", COL_DIM, AL_CENTER);
    }
}

static void c_draw(canvas *c) {
    static const char *const names[CP_PAGES] = {"Cockpit", "Cockpit Sport", "Cockpit Fahrt", "Cockpit xDrive"};
    char pg[16];
    cv_fill(c, COL_BG);
    fmt_s(pg, sizeof pg, "%d/%d", g_page + 1, CP_PAGES);
    ui_header(c, names[g_page], pg);
    if (g_page == 0) page_standard(c);
    else if (g_page == 1) page_sport(c);
    else if (g_page == 2) page_trip(c, host_ms());
    else page_xdrive(c);
}

static void c_icon(canvas *c, int x, int y, int s) {
    int m = s / 2;
    cv_arc(c, x + m, y + m + s / 12, s * 44 / 100, s * 36 / 100, 2250, 4950, 0x2a3441);
    cv_arc(c, x + m, y + m + s / 12, s * 44 / 100, s * 36 / 100, 2250, 3900, COL_ACCENT2);
    {
        int x1, y1;
        ipolar(x + m, y + m + s / 12, s * 32 / 100, 3900, &x1, &y1);
        cv_line(c, x + m, y + m + s / 12, x1, y1, s / 24 + 1, COL_SPORT);
    }
    cv_disc(c, x + m, y + m + s / 12, s / 14, 0xdfe6ee);
}

const app_def g_app_cockpit = {"cockpit", "Cockpit", CP_VERSION,
                               "Tempo, Drehzahl, Temperaturen, Tank und Fahrt auf dem ganzen Bildschirm.",
                               APP_NEEDS_DATA, c_open, c_input, c_tick, c_draw, 0, 0, c_icon};
