/* timer.c: "Beschleunigung" - 0-50/100/150/200, 80-120, 100-200, 1/8 und 1/4 Meile, Bremsen 100-0.
 * Alle Laeufe gleichzeitig. Bestzeiten auf dem Stick. Drehen: Seite, Druecken: Ergebnisse leeren,
 * Langdruck: zurueck. Zeiten aus der vom Fahrzeug gemeldeten Geschwindigkeit. */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "perf.h"
#include "ui.h"
#include "vdata.h"

#define TM_VERSION "0.1.0"
#define HIST 12

static perf g_p;
static int g_best[PERF_RUNS], g_page, g_hist[HIST], g_nhist;
static int g_last[PERF_RUNS];

static void cfg(char *p, int n) { path_join(p, n, host_data_dir(), "timer.ini"); }

static void load(void) {
    kv k;
    char p[256], key[16];
    int i;
    cfg(p, sizeof p);
    kv_load(&k, p);
    for (i = 0; i < PERF_RUNS; i++) { fmt_s(key, sizeof key, "best%d", i); g_best[i] = kv_geti(&k, key, -1); }
    g_nhist = CLAMP(kv_geti(&k, "nhist", 0), 0, HIST);
    for (i = 0; i < g_nhist; i++) { fmt_s(key, sizeof key, "h%d", i); g_hist[i] = kv_geti(&k, key, 0); }
}

static void save(void) {
    kv k;
    char p[256], key[16];
    int i;
    kv_clear(&k);
    for (i = 0; i < PERF_RUNS; i++) { fmt_s(key, sizeof key, "best%d", i); kv_seti(&k, key, g_best[i]); }
    kv_seti(&k, "nhist", g_nhist);
    for (i = 0; i < g_nhist; i++) { fmt_s(key, sizeof key, "h%d", i); kv_seti(&k, key, g_hist[i]); }
    cfg(p, sizeof p);
    kv_save(&k, p);
}

static void t_open(void) {
    int i;
    perf_reset(&g_p);
    for (i = 0; i < PERF_RUNS; i++) g_last[i] = -1;
    g_page = 0;
    load();
}

static int t_input(const ev *e) {
    int i;
    if (e->type == EV_TURN) g_page = CLAMP(g_page + (e->v > 0 ? 1 : -1), 0, 1);
    else if (e->type == EV_PRESS) for (i = 0; i < PERF_RUNS; i++) g_last[i] = -1;
    else if (e->type == EV_BACK) return 0;
    return 1;
}

static void t_tick(u32 now) {
    int v, i, changed = 0;
    if (!vget(V_SPEED, &v)) return;
    perf_feed(&g_p, v, now);
    for (i = 0; i < PERF_RUNS; i++) {
        if (!(g_p.finished & (1u << i))) continue;
        g_last[i] = g_p.result_ms[i];
        if (g_best[i] < 0 || g_last[i] < g_best[i]) g_best[i] = g_last[i];
        if (i == 1) {
            int k;
            for (k = HIST - 1; k > 0; k--) g_hist[k] = g_hist[k - 1];
            g_hist[0] = g_last[i];
            if (g_nhist < HIST) g_nhist++;
        }
        changed = 1;
    }
    if (changed) save();
}

static void graph(canvas *c, int x, int y, int w, int h) {
    int i, vmax = 1000;
    cv_rrect(c, x, y, w, h, 12, COL_PANEL2);
    for (i = 0; i < g_p.trace_n; i++) if (g_p.trace[i] > vmax) vmax = g_p.trace[i];
    vmax = (vmax + 499) / 500 * 500;
    for (i = 1; i < 4; i++) cv_rect(c, x + 8, y + h - h * i / 4, w - 16, 1, COL_LINE);
    for (i = 1; i < g_p.trace_n; i++) {
        int span = g_p.trace_n < 100 ? 100 : g_p.trace_n; /* mindestens 10 s Breite */
        int x0 = x + 10 + (i - 1) * (w - 20) / span, x1 = x + 10 + i * (w - 20) / span;
        int y0 = y + h - 8 - imap(g_p.trace[i - 1], 0, vmax, 0, h - 16), y1 = y + h - 8 - imap(g_p.trace[i], 0, vmax, 0, h - 16);
        cv_line(c, x0, y0, x1, y1, 3, COL_ACCENT2);
    }
    if (g_p.trace_n < 2) txt_draw_vc(c, F_SMALL, x + w / 2, y, h, "Verlauf erscheint bei der Messung", COL_FAINT, AL_CENTER);
}

static void t_draw(canvas *c) {
    char b[32], pg[8];
    int i, v, ok = vget(V_SPEED, &v);
    cv_fill(c, COL_BG);
    fmt_s(pg, sizeof pg, "%d/2", g_page + 1);
    ui_header(c, "Beschleunigung", pg);
    if (g_page == 0) {
        ui_panel(c, 20, CONTENT_Y, 420, CONTENT_H);
        vfmt(V_SPEED, b, sizeof b);
        txt_draw(c, F_HUGE, 230, CONTENT_Y + 10, b, ok ? COL_TEXT : COL_FAINT, AL_CENTER);
        txt_draw(c, F_BODY, 230, CONTENT_Y + 156, "km/h", COL_DIM, AL_CENTER);
        txt_draw(c, F_BODYB, 230, CONTENT_Y + 196, perf_state(&g_p, ok), g_p.st_running ? COL_OK : g_p.st_armed ? COL_ACCENT2 : COL_WARN, AL_CENTER);
        graph(c, 40, CONTENT_Y + 240, 380, 110);
        txt_draw(c, F_SMALL, 230, CONTENT_Y + 364, "Nur wo erlaubt und sicher.", COL_FAINT, AL_CENTER);
        ui_panel(c, 456, CONTENT_Y, 804, CONTENT_H);
        txt_draw(c, F_SMALL, 820, CONTENT_Y + 10, "Letzte", COL_DIM, AL_RIGHT);
        txt_draw(c, F_SMALL, 1000, CONTENT_Y + 10, "Beste", COL_DIM, AL_RIGHT);
        txt_draw(c, F_SMALL, 1230, CONTENT_Y + 10, "Info", COL_DIM, AL_RIGHT);
        for (i = 0; i < PERF_RUNS; i++) {
            int y = CONTENT_Y + 38 + i * 40;
            txt_draw(c, F_BODY, 486, y, k_perf[i].name, COL_TEXT, AL_LEFT);
            if (g_last[i] >= 0) { fmt_secs(b, sizeof b, g_last[i], 2); str_cpy(b + str_len(b), " s", 4); }
            else str_cpy(b, "--", sizeof b);
            txt_draw(c, F_BODYB, 820, y, b, g_last[i] >= 0 ? COL_OK : COL_FAINT, AL_RIGHT);
            if (g_best[i] >= 0) { fmt_secs(b, sizeof b, g_best[i], 2); str_cpy(b + str_len(b), " s", 4); }
            else str_cpy(b, "--", sizeof b);
            txt_draw(c, F_BODY, 1000, y, b, COL_DIM, AL_RIGHT);
            b[0] = 0;
            if (k_perf[i].kind == PK_DIST && g_last[i] >= 0) fmt_s(b, sizeof b, "%d km/h", vdisp(V_SPEED, g_p.trap_kmh10[i]));
            if (k_perf[i].kind == PK_BRAKE && g_last[i] >= 0 && g_p.brake_dm >= 0) {
                char m[16];
                fmt_fixed(m, sizeof m, g_p.brake_dm, 1);
                fmt_s(b, sizeof b, "%s m", m);
            }
            txt_draw(c, F_SMALL, 1230, y + 3, b, COL_DIM, AL_RIGHT);
        }
    } else {
        graph(c, 20, CONTENT_Y, 820, CONTENT_H);
        ui_panel(c, 856, CONTENT_Y, 404, CONTENT_H);
        txt_draw(c, F_BODYB, 880, CONTENT_Y + 16, "0-100 Verlauf", COL_TEXT, AL_LEFT);
        for (i = 0; i < g_nhist && i < 8; i++) {
            fmt_secs(b, sizeof b, g_hist[i], 2);
            str_cpy(b + str_len(b), " s", 4);
            txt_draw(c, F_BODY, 880, CONTENT_Y + 62 + i * 40, b, i == 0 ? COL_OK : COL_DIM, AL_LEFT);
        }
        if (!g_nhist) txt_draw(c, F_BODY, 880, CONTENT_Y + 62, "Noch keine Läufe", COL_FAINT, AL_LEFT);
    }
}

static void t_icon(canvas *c, int x, int y, int s) {
    int m = s / 2;
    cv_ring(c, x + m, y + m + s / 16, s * 38 / 100, s * 31 / 100, 0xdfe6ee);
    cv_rrect(c, x + m - s / 14, y + s / 14, s / 7, s / 12, 3, 0xdfe6ee);
    cv_arc(c, x + m, y + m + s / 16, s * 28 / 100, 0, 0, 1200, COL_OK);
}

const app_def g_app_timer = {"timer", "Beschleunigung", TM_VERSION,
                             "0-100, Durchzug, Viertelmeile und Bremsweg - mit Bestzeiten.",
                             APP_NEEDS_DATA, t_open, t_input, t_tick, t_draw, 0, 0, t_icon};
