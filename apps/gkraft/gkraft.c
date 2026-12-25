/* gkraft.c: "G-Kraft" - Laengs- und Querbeschleunigung als Punkt im Kreis, Spur, Hoechstwerte.
 * Laengs aus dem Fahrzeugwert oder aus der Tempo-Aenderung. Druecken: Hoechstwerte loeschen, Langdruck: zurueck. */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "ui.h"
#include "vdata.h"

#define GK_VERSION "0.1.0"
#define TRAIL 40
#define R 190
#define FULL 1200 /* mg am Rand */

static int g_lon, g_lat, g_ok, g_tx[TRAIL], g_ty[TRAIL], g_tn, g_pk[4]; /* vor, brems, links, rechts */
static int g_prev_spd, g_have_prev;
static u32 g_prev_t, g_next;

static void g_open(void) { int i; g_tn = 0; g_have_prev = 0; for (i = 0; i < 4; i++) g_pk[i] = 0; }

static int g_input(const ev *e) {
    int i;
    if (e->type == EV_PRESS) for (i = 0; i < 4; i++) g_pk[i] = 0;
    else if (e->type == EV_BACK) return 0;
    return 1;
}

static void g_tick(u32 now) {
    int v, lat;
    if (now < g_next) return;
    g_next = now + 50;
    g_ok = 0;
    if (vget(V_ACC_LON, &g_lon)) g_ok = 1;
    else if (vget(V_SPEED, &v)) {
        if (g_have_prev && now - g_prev_t >= 200) {
            g_lon = (v - g_prev_spd) * 1000 * 1000 / 36 / (int)(now - g_prev_t) * 100 / 981;
            g_prev_spd = v;
            g_prev_t = now;
            g_ok = 1;
        } else if (!g_have_prev) { g_have_prev = 1; g_prev_spd = v; g_prev_t = now; }
    }
    g_lat = vget(V_ACC_LAT, &lat) ? lat : 0;
    if (!g_ok) return;
    if (g_lon > g_pk[0]) g_pk[0] = g_lon;
    if (-g_lon > g_pk[1]) g_pk[1] = -g_lon;
    if (-g_lat > g_pk[2]) g_pk[2] = -g_lat;
    if (g_lat > g_pk[3]) g_pk[3] = g_lat;
    if (g_tn == TRAIL) { int i; for (i = 1; i < TRAIL; i++) { g_tx[i - 1] = g_tx[i]; g_ty[i - 1] = g_ty[i]; } g_tn--; }
    g_tx[g_tn] = g_lat;
    g_ty[g_tn] = g_lon;
    g_tn++;
}

static void peak(canvas *c, int x, int y, const char *label, int mg) {
    char b[16];
    fmt_fixed(b, sizeof b, mg / 10, 2);
    txt_draw(c, F_BODY, x, y, label, COL_DIM, AL_LEFT);
    txt_draw(c, F_TITLE, x + 560, y - 4, b, COL_TEXT, AL_RIGHT);
    txt_draw(c, F_BODY, x + 570, y, "g", COL_DIM, AL_LEFT);
}

static void g_draw(canvas *c) {
    int cx = 330, cy = CONTENT_Y + CONTENT_H / 2 + 4, i;
    char b[32];
    cv_fill(c, COL_BG);
    ui_header(c, "G-Kraft", 0);
    cv_disc(c, cx, cy, R + 8, COL_PANEL);
    cv_ring(c, cx, cy, R, R - 2, COL_LINE);
    cv_ring(c, cx, cy, R * 500 / FULL, R * 500 / FULL - 2, COL_LINE);
    cv_ring(c, cx, cy, R * 1000 / FULL, R * 1000 / FULL - 2, COL_FAINT);
    cv_rect(c, cx - R, cy, 2 * R, 1, COL_LINE);
    cv_rect(c, cx, cy - R, 1, 2 * R, COL_LINE);
    txt_draw(c, F_SMALL, cx + 6, cy - R * 1000 / FULL - 22, "1 g", COL_DIM, AL_LEFT);
    txt_draw(c, F_SMALL, cx + 6, cy - R * 500 / FULL - 22, "0,5", COL_DIM, AL_LEFT);
    for (i = 1; i < g_tn; i++)
        cv_line(c, cx + CLAMP(g_tx[i - 1], -FULL, FULL) * R / FULL, cy - CLAMP(g_ty[i - 1], -FULL, FULL) * R / FULL,
                cx + CLAMP(g_tx[i], -FULL, FULL) * R / FULL, cy - CLAMP(g_ty[i], -FULL, FULL) * R / FULL, 3, rgb_mix(COL_PANEL, COL_ACCENT2, 60 + i * 190 / TRAIL));
    if (g_ok) cv_disc(c, cx + CLAMP(g_lat, -FULL, FULL) * R / FULL, cy - CLAMP(g_lon, -FULL, FULL) * R / FULL, 16, COL_SPORT);
    else txt_draw(c, F_BODY, cx, cy - 12, "keine Daten", COL_FAINT, AL_CENTER);
    ui_panel(c, 580, CONTENT_Y, 680, CONTENT_H);
    {
        int tot = (int)isqrt32((u32)(g_lon * g_lon + g_lat * g_lat));
        fmt_fixed(b, sizeof b, g_ok ? tot / 10 : 0, 2);
        txt_draw(c, F_BODY, 610, CONTENT_Y + 18, "Gesamt", COL_DIM, AL_LEFT);
        txt_draw(c, F_HUGE, 1180, CONTENT_Y + 6, g_ok ? b : "--", g_ok ? COL_TEXT : COL_FAINT, AL_RIGHT);
        txt_draw(c, F_TITLE, 1194, CONTENT_Y + 92, "g", COL_DIM, AL_LEFT);
    }
    peak(c, 610, CONTENT_Y + 176, "Max Beschleunigen", g_pk[0]);
    peak(c, 610, CONTENT_Y + 224, "Max Bremsen", g_pk[1]);
    peak(c, 610, CONTENT_Y + 272, "Max links", g_pk[2]);
    peak(c, 610, CONTENT_Y + 320, "Max rechts", g_pk[3]);
    txt_draw(c, F_SMALL, 920, CONTENT_Y + 366, "Drücken: Höchstwerte löschen", COL_FAINT, AL_CENTER);
}

static void g_icon(canvas *c, int x, int y, int s) {
    int m = s / 2;
    cv_ring(c, x + m, y + m, s * 40 / 100, s * 37 / 100, 0x8b97a6);
    cv_ring(c, x + m, y + m, s * 20 / 100, s * 18 / 100, 0x5b6673);
    cv_rect(c, x + s / 10, y + m, s * 8 / 10, 2, 0x5b6673);
    cv_rect(c, x + m, y + s / 10, 2, s * 8 / 10, 0x5b6673);
    cv_disc(c, x + m + s / 6, y + m - s / 9, s / 12, COL_SPORT);
}

const app_def g_app_gkraft = {"gkraft", "G-Kraft", GK_VERSION,
                              "Längs- und Querbeschleunigung im Kreis mit Spur und Höchstwerten.",
                              APP_NEEDS_DATA, g_open, g_input, g_tick, g_draw, 0, 0, g_icon};
