/* sport.c: "Sportanzeigen" - Leistung und Drehmoment als grosse Rundinstrumente, darunter Ladedruck
 * und Temperaturen. Seite 2: Drehzahl, Gang, Ladedruck gross. Seite 3: Optionen (Skalenenden).
 * Drehen: Seite, Druecken: zurueck (auf der Optionsseite: Zeile waehlen/aendern). Nur lesen. */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"

#define SP_VERSION "0.1.0"

static int g_page, g_pmax = 300, g_tmax = 700, g_peak_p, g_peak_t;
static int g_row, g_edit, g_in_rows;
static ui_num g_num;

static void cfg_path(char *p, int n) { path_join(p, n, host_data_dir(), "sport.ini"); }

static void s_open(void) {
    kv k;
    char p[256];
    cfg_path(p, sizeof p);
    kv_load(&k, p);
    g_pmax = CLAMP(kv_geti(&k, "power_max", 300), 100, 600);
    g_tmax = CLAMP(kv_geti(&k, "torque_max", 700), 200, 1200);
    g_page = 0;
    g_row = 0;
    g_edit = 0;
    g_in_rows = 0;
    g_peak_p = g_peak_t = 0;
}

static void save(void) {
    kv k;
    char p[256];
    cfg_path(p, sizeof p);
    kv_clear(&k);
    kv_seti(&k, "power_max", g_pmax);
    kv_seti(&k, "torque_max", g_tmax);
    kv_save(&k, p);
}

static int s_input(const ev *e) {
    if (g_page == 2 && g_in_rows) {
        if (g_edit) {
            if (e->type == EV_TURN) ui_num_turn(&g_num, e->v, host_ms());
            else if (e->type == EV_PRESS || e->type == EV_BACK) {
                if (e->type == EV_PRESS) {
                    if (g_row == 0) g_pmax = g_num.value; else g_tmax = g_num.value;
                    save();
                }
                g_edit = 0;
            }
            return 1;
        }
        if (e->type == EV_TURN) g_row = CLAMP(g_row + e->v, 0, 2);
        else if (e->type == EV_PRESS) {
            if (g_row == 2) { g_in_rows = 0; g_page = 0; return 1; }
            g_edit = 1;
            g_num.value = g_row == 0 ? g_pmax : g_tmax;
            g_num.min = g_row == 0 ? 100 : 200;
            g_num.max = g_row == 0 ? 600 : 1200;
            g_num.step = g_row == 0 ? 10 : 50;
            g_num.last_ms = 0;
        } else if (e->type == EV_BACK) g_in_rows = 0;
        return 1;
    }
    if (e->type == EV_TURN) g_page = CLAMP(g_page + (e->v > 0 ? 1 : -1), 0, 2);
    else if (e->type == EV_PRESS) {
        if (g_page == 2) { g_in_rows = 1; g_row = 0; return 1; }
        return 0;
    } else if (e->type == EV_BACK) return 0;
    return 1;
}

static void s_tick(u32 now) {
    int v;
    (void)now;
    if (vget(V_POWER, &v) && v > g_peak_p) g_peak_p = v;
    if (vget(V_TORQUE, &v) && v > g_peak_t) g_peak_t = v;
}

static void small_tile(canvas *c, int x, int key, const char *label) {
    char b[24];
    int ok = vfmt(key, b, sizeof b);
    ui_tile(c, x, 372, 200, 96, label, b, vunit(key), ok ? ST_OK : ST_NODATA);
}

static void page_dials(canvas *c) {
    int p, t, okp = vget(V_POWER, &p), okt = vget(V_TORQUE, &t);
    char b[32];
    ui_gauge(c, 300, 212, 136, 0, g_pmax, okp ? p : 0, okp, g_pmax * 9 / 10, "Leistung", "kW", 0, g_pmax / 6);
    ui_gauge(c, 980, 212, 136, 0, g_tmax, okt ? t : 0, okt, g_tmax * 9 / 10, "Drehmoment", "Nm", 0, g_tmax / 7);
    vfmt(V_GEAR, b, sizeof b);
    txt_draw(c, F_BODY, 640, CONTENT_Y + 4, "Gang", COL_DIM, AL_CENTER);
    txt_draw(c, F_LARGE, 640, CONTENT_Y + 36, b, COL_SPORT, AL_CENTER);
    fmt_s(b, sizeof b, g_peak_p ? "Max %d kW" : "Max -- kW", g_peak_p);
    txt_draw(c, F_BODY, 640, CONTENT_Y + 150, b, COL_DIM, AL_CENTER);
    fmt_s(b, sizeof b, g_peak_t ? "Max %d Nm" : "Max -- Nm", g_peak_t);
    txt_draw(c, F_BODY, 640, CONTENT_Y + 186, b, COL_DIM, AL_CENTER);
    small_tile(c, 20, V_BOOST, "Ladedruck");
    small_tile(c, 232, V_INTAKE, "Ansaugluft");
    small_tile(c, 444, V_COOLANT, "Kühlmittel");
    small_tile(c, 656, V_OIL, "Öl");
    small_tile(c, 868, V_LOAD, "Last");
    small_tile(c, 1080, V_EGT, "Abgas");
}

static void page_big(canvas *c) {
    int p, t, okp = vget(V_POWER, &p), okt = vget(V_TORQUE, &t);
    char b[24];
    ui_panel(c, 20, CONTENT_Y, 520, CONTENT_H);
    vfmt(V_RPM, b, sizeof b);
    txt_draw(c, F_BODY, 50, CONTENT_Y + 20, "Drehzahl 1/min", COL_DIM, AL_LEFT);
    txt_draw(c, F_HUGE, 280, CONTENT_Y + 60, b, vget(V_RPM, 0) ? COL_TEXT : COL_FAINT, AL_CENTER);
    vfmt(V_BOOST, b, sizeof b);
    txt_draw(c, F_BODY, 50, CONTENT_Y + 250, "Ladedruck bar", COL_DIM, AL_LEFT);
    txt_draw(c, F_LARGE, 280, CONTENT_Y + 290, b, vget(V_BOOST, 0) ? COL_TEXT : COL_FAINT, AL_CENTER);
    ui_panel(c, 556, CONTENT_Y, 220, CONTENT_H);
    txt_draw(c, F_BODY, 666, CONTENT_Y + 20, "Gang", COL_DIM, AL_CENTER);
    vfmt(V_GEAR, b, sizeof b);
    txt_draw(c, F_HUGE, 666, CONTENT_Y + 110, b, COL_SPORT, AL_CENTER);
    ui_gauge(c, 920, 200, 110, 0, g_pmax, okp ? p : 0, okp, g_pmax * 9 / 10, "kW", 0, 0, 0);
    ui_gauge(c, 1150, 200, 110, 0, g_tmax, okt ? t : 0, okt, g_tmax * 9 / 10, "Nm", 0, 0, 0);
    small_tile(c, 800, V_COOLANT, "Kühlmittel");
    small_tile(c, 1030, V_OIL, "Öl");
}

static void page_opts(canvas *c) {
    char b[24];
    int i;
    static const char *const lbl[3] = {"Leistung: Skalenende", "Drehmoment: Skalenende", "Fertig"};
    for (i = 0; i < 3; i++) {
        int v = i == 0 ? g_pmax : g_tmax;
        if (g_edit && i == g_row) v = g_num.value;
        if (i < 2) fmt_s(b, sizeof b, "%d %s", v, i == 0 ? "kW" : "Nm");
        ui_row(c, 200, CONTENT_Y + 30 + i * 80, 880, 70, lbl[i], i < 2 ? b : 0, g_in_rows && i == g_row, g_edit && i == g_row);
    }
    txt_draw(c, F_SMALL, 640, CIC_H - 44, g_in_rows ? "Drücken: ändern  ·  Lang: fertig" : "Drücken: Optionen bearbeiten", COL_DIM, AL_CENTER);
}

static void s_draw(canvas *c) {
    static const char *const t[3] = {"Sportanzeigen", "Sportanzeigen", "Sportanzeigen: Optionen"};
    char pg[8];
    cv_fill(c, COL_BG);
    fmt_s(pg, sizeof pg, "%d/3", g_page + 1);
    ui_header(c, t[g_page], pg);
    if (g_page == 0) page_dials(c);
    else if (g_page == 1) page_big(c);
    else page_opts(c);
}

static void s_icon(canvas *c, int x, int y, int s) {
    cv_arc(c, x + s * 32 / 100, y + s / 2, s * 28 / 100, s * 22 / 100, 2250, 4950, 0x2a3441);
    cv_arc(c, x + s * 32 / 100, y + s / 2, s * 28 / 100, s * 22 / 100, 2250, 4300, COL_SPORT);
    cv_arc(c, x + s * 70 / 100, y + s / 2, s * 28 / 100, s * 22 / 100, 2250, 4950, 0x2a3441);
    cv_arc(c, x + s * 70 / 100, y + s / 2, s * 28 / 100, s * 22 / 100, 2250, 3600, COL_ACCENT2);
}

const app_def g_app_sport = {"sport", "Sportanzeigen", SP_VERSION,
                             "Leistung und Drehmoment als Rundinstrumente, Ladedruck, Temperaturen.",
                             APP_NEEDS_DATA, s_open, s_input, s_tick, s_draw, 0, 0, s_icon};
