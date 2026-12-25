/* leistung.c: "Leistungsmessung" - schaetzt Leistung und Drehmoment aus Tempo, Drehzahl und Masse
 * (Rollpruefstand-Prinzip: P = m*a*v + Luft- und Rollwiderstand). Ergebnis am Rad, geschaetzt.
 * Ablauf: 3. oder 4. Gang, ab etwa 1500 1/min Vollgas, Messung endet beim Gaswegnehmen.
 * Drehen: Seite (Messung / Masse), Druecken: Messung starten/beenden bzw. Wert aendern. Nur wo erlaubt. */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "logic.h"
#include "ui.h"
#include "vdata.h"

#define LM_VERSION "0.1.0"
enum { L_IDLE = 0, L_RUN, L_DONE };

static dyno g_d;
static int g_state, g_page, g_mass = 1900, g_edit, g_max_rpm;
static ui_num g_num;

static void cfg(char *p, int n) { path_join(p, n, host_data_dir(), "leistung.ini"); }

static void l_open(void) {
    kv k;
    char p[256];
    cfg(p, sizeof p);
    kv_load(&k, p);
    g_mass = CLAMP(kv_geti(&k, "mass", 1900), 800, 3500);
    g_state = L_IDLE;
    g_page = g_edit = 0;
    dyno_reset(&g_d, g_mass, 680);
}

static void save(void) {
    kv k;
    char p[256];
    kv_clear(&k);
    kv_seti(&k, "mass", g_mass);
    cfg(p, sizeof p);
    kv_save(&k, p);
}

static int l_input(const ev *e) {
    if (g_page == 1) {
        if (g_edit) {
            if (e->type == EV_TURN) ui_num_turn(&g_num, e->v, host_ms());
            else if (e->type == EV_PRESS) { g_mass = g_num.value; save(); g_edit = 0; }
            else if (e->type == EV_BACK) g_edit = 0;
            return 1;
        }
        if (e->type == EV_TURN && e->v < 0) g_page = 0;
        else if (e->type == EV_PRESS) { g_edit = 1; g_num.value = g_mass; g_num.min = 800; g_num.max = 3500; g_num.step = 10; g_num.last_ms = 0; }
        else if (e->type == EV_BACK) g_page = 0;
        return 1;
    }
    if (e->type == EV_TURN && e->v > 0 && g_state != L_RUN) g_page = 1;
    else if (e->type == EV_PRESS) {
        if (g_state == L_RUN) g_state = L_DONE;
        else { dyno_reset(&g_d, g_mass, 680); g_max_rpm = 0; g_state = L_RUN; }
    } else if (e->type == EV_BACK) { if (g_state == L_RUN) g_state = L_DONE; else return 0; }
    return 1;
}

static void l_tick(u32 now) {
    int v, rpm;
    if (g_state != L_RUN || !vget(V_SPEED, &v) || !vget(V_RPM, &rpm)) return;
    dyno_feed(&g_d, now, v, rpm);
    if (rpm > g_max_rpm) g_max_rpm = rpm;
    if (g_d.n > 20 && rpm + 400 < g_max_rpm) g_state = L_DONE; /* Gas weg oder geschaltet */
}

static void curve(canvas *c, int x, int y, int w, int h) {
    int i, pmax = 50000, prev_x = -1, prev_yp = 0, prev_yt = 0, tmax = 100;
    cv_rrect(c, x, y, w, h, 12, COL_PANEL2);
    for (i = 0; i < DYNO_BINS; i++) {
        int nm = g_d.power_w[i] ? (int)((long long)g_d.power_w[i] * 95493 / 10000 / dyno_bin_rpm(i)) : 0;
        if (g_d.power_w[i] > pmax) pmax = g_d.power_w[i];
        if (nm > tmax) tmax = nm;
    }
    pmax = (pmax / 50000 + 1) * 50000;
    tmax = (tmax / 100 + 1) * 100;
    for (i = 1; i < 5; i++) cv_rect(c, x + 10, y + h - h * i / 5, w - 20, 1, COL_LINE);
    for (i = 0; i < DYNO_BINS; i++) {
        int px, yp, yt, nm;
        if (!g_d.power_w[i] || g_d.power_w[i] < g_d.peak_w / 5) continue; /* Ausreisser beim Gaswegnehmen */
        nm = (int)((long long)g_d.power_w[i] * 95493 / 10000 / dyno_bin_rpm(i));
        px = x + 14 + i * (w - 28) / (DYNO_BINS - 1);
        yp = y + h - 10 - imap(g_d.power_w[i], 0, pmax, 0, h - 20);
        yt = y + h - 10 - imap(nm, 0, tmax, 0, h - 20);
        if (prev_x >= 0) { cv_line(c, prev_x, prev_yp, px, yp, 4, COL_SPORT); cv_line(c, prev_x, prev_yt, px, yt, 3, COL_ACCENT2); }
        prev_x = px; prev_yp = yp; prev_yt = yt;
    }
    txt_draw(c, F_SMALL, x + 16, y + 10, "kW", COL_SPORT, AL_LEFT);
    txt_draw(c, F_SMALL, x + 56, y + 10, "Nm", COL_ACCENT2, AL_LEFT);
    txt_draw(c, F_SMALL, x + 14, y + h - 30, "1000", COL_DIM, AL_LEFT);
    txt_draw(c, F_SMALL, x + w - 14, y + h - 30, "6500 1/min", COL_DIM, AL_RIGHT);
    if (prev_x < 0) txt_draw_vc(c, F_BODY, x + w / 2, y, h, "Kurve erscheint während der Messung", COL_FAINT, AL_CENTER);
}

static void l_draw(canvas *c) {
    char b[48];
    cv_fill(c, COL_BG);
    ui_header(c, "Leistungsmessung", g_page ? "Einstellungen" : "geschätzt, am Rad");
    if (g_page == 1) {
        fmt_s(b, sizeof b, "%d kg", g_edit ? g_num.value : g_mass);
        ui_row(c, 200, CONTENT_Y + 40, 880, 70, "Masse mit Fahrer und Tank", b, 1, g_edit);
        txt_draw(c, F_SMALL, 640, CONTENT_Y + 140, "Luftwiderstand fest: cw·A 0,68 m² (5er Touring).", COL_DIM, AL_CENTER);
        return;
    }
    ui_panel(c, 20, CONTENT_Y, 380, CONTENT_H);
    txt_draw(c, F_BODY, 44, CONTENT_Y + 16, "Leistung", COL_DIM, AL_LEFT);
    fmt_s(b, sizeof b, "%d", (g_d.peak_w + 500) / 1000);
    txt_draw(c, F_LARGE, 44, CONTENT_Y + 46, g_d.peak_w ? b : "--", g_d.peak_w ? COL_TEXT : COL_FAINT, AL_LEFT);
    fmt_s(b, sizeof b, "kW  (%d PS)", (g_d.peak_w * 136 / 100 + 500) / 1000);
    txt_draw(c, F_BODY, 210, CONTENT_Y + 70, b, COL_DIM, AL_LEFT);
    if (g_d.peak_rpm) { fmt_s(b, sizeof b, "bei %d 1/min", g_d.peak_rpm); txt_draw(c, F_SMALL, 44, CONTENT_Y + 110, b, COL_DIM, AL_LEFT); }
    txt_draw(c, F_BODY, 44, CONTENT_Y + 150, "Drehmoment", COL_DIM, AL_LEFT);
    fmt_s(b, sizeof b, "%d", g_d.peak_nm);
    txt_draw(c, F_LARGE, 44, CONTENT_Y + 180, g_d.peak_nm ? b : "--", g_d.peak_nm ? COL_TEXT : COL_FAINT, AL_LEFT);
    txt_draw(c, F_BODY, 210, CONTENT_Y + 204, "Nm", COL_DIM, AL_LEFT);
    if (g_d.peak_nm_rpm) { fmt_s(b, sizeof b, "bei %d 1/min", g_d.peak_nm_rpm); txt_draw(c, F_SMALL, 44, CONTENT_Y + 244, b, COL_DIM, AL_LEFT); }
    txt_draw(c, F_BODYB, 44, CONTENT_Y + 296, g_state == L_RUN ? "Messung läuft - Vollgas" : g_state == L_DONE ? "Fertig. Drücken: neu" : "Drücken: Messung starten",
             g_state == L_RUN ? COL_OK : COL_ACCENT2, AL_LEFT);
    txt_draw(c, F_SMALL, 44, CONTENT_Y + 340, "3./4. Gang, nur wo erlaubt und sicher.", COL_FAINT, AL_LEFT);
    curve(c, 416, CONTENT_Y, 844, CONTENT_H);
}

static void l_icon(canvas *c, int x, int y, int s) {
    int i;
    cv_rrect(c, x + s / 10, y + s / 10, s * 8 / 10, s * 8 / 10, s / 10, 0x1b232d);
    for (i = 0; i < 6; i++) {
        int x0 = x + s / 6 + i * s / 9, x1 = x0 + s / 9;
        int y0 = y + s * 75 / 100 - (i * (12 - i)) * s / 90, y1 = y + s * 75 / 100 - ((i + 1) * (11 - i)) * s / 90;
        cv_line(c, x0, y0, x1, y1, s / 22 + 1, COL_SPORT);
    }
}

const app_def g_app_leistung = {"leistung", "Leistungsmessung", LM_VERSION,
                                "Schätzt Leistung und Drehmoment aus Tempo, Drehzahl und Masse - mit Kurve.",
                                APP_ALPHA | APP_NEEDS_DATA, l_open, l_input, l_tick, l_draw, 0, 0, l_icon};
