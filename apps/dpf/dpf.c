/* dpf.c: "DPF" - Dieselpartikelfilter: Russ, Asche, Abgastemperatur, Strecke seit Regeneration,
 * laufende Regeneration. Nur lesen, startet keine Regeneration. Grenzwerte motorabhaengig -> einstellbar.
 * Drehen: Seite (Anzeige / Grenzwerte), Druecken: zurueck bzw. Grenzwert aendern. */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "ui.h"
#include "vdata.h"

#define DPF_VERSION "0.1.0"

static int g_page, g_soot_max = 280, g_ash_max = 600, g_row, g_edit;
static ui_num g_num;
static u32 g_now;

static void cfg(char *p, int n) { path_join(p, n, host_data_dir(), "dpf.ini"); }

static void d_open(void) {
    kv k;
    char p[256];
    cfg(p, sizeof p);
    kv_load(&k, p);
    g_soot_max = CLAMP(kv_geti(&k, "soot_max", 280), 50, 800);
    g_ash_max = CLAMP(kv_geti(&k, "ash_max", 600), 100, 2000);
    g_page = g_row = g_edit = 0;
}

static void save(void) {
    kv k;
    char p[256];
    kv_clear(&k);
    kv_seti(&k, "soot_max", g_soot_max);
    kv_seti(&k, "ash_max", g_ash_max);
    cfg(p, sizeof p);
    kv_save(&k, p);
}

static int d_input(const ev *e) {
    if (g_page == 1 && g_edit) {
        if (e->type == EV_TURN) ui_num_turn(&g_num, e->v, host_ms());
        else if (e->type == EV_PRESS) { if (g_row == 0) g_soot_max = g_num.value; else g_ash_max = g_num.value; save(); g_edit = 0; }
        else if (e->type == EV_BACK) g_edit = 0;
        return 1;
    }
    if (g_page == 1) {
        if (e->type == EV_TURN) {
            int r = g_row + e->v;
            if (r < 0) { g_page = 0; return 1; }
            g_row = CLAMP(r, 0, 1);
        } else if (e->type == EV_PRESS) {
            g_edit = 1;
            g_num.value = g_row == 0 ? g_soot_max : g_ash_max;
            g_num.min = g_row == 0 ? 50 : 100;
            g_num.max = g_row == 0 ? 800 : 2000;
            g_num.step = 10;
            g_num.dec = 1;
            g_num.last_ms = 0;
        } else if (e->type == EV_BACK) g_page = 0;
        return 1;
    }
    if (e->type == EV_TURN && e->v > 0) { g_page = 1; g_row = 0; }
    else if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static void d_tick(u32 now) { g_now = now; }

static void d_draw(canvas *c) {
    char b[32], pg[8];
    int soot, ash, regen = 0, oks = vget(V_SOOT, &soot), oka = vget(V_ASH, &ash);
    cv_fill(c, COL_BG);
    fmt_s(pg, sizeof pg, "%d/2", g_page + 1);
    ui_header(c, "DPF", pg);
    if (g_page == 1) {
        char v[16];
        fmt_fixed(v, sizeof v, g_edit && g_row == 0 ? g_num.value : g_soot_max, 1);
        fmt_s(b, sizeof b, "%s g", v);
        ui_row(c, 200, CONTENT_Y + 40, 880, 70, "Ruß: Regeneration ab", b, g_row == 0, g_edit && g_row == 0);
        fmt_fixed(v, sizeof v, g_edit && g_row == 1 ? g_num.value : g_ash_max, 1);
        fmt_s(b, sizeof b, "%s g", v);
        ui_row(c, 200, CONTENT_Y + 120, 880, 70, "Asche: Filter voll bei", b, g_row == 1, g_edit && g_row == 1);
        txt_draw(c, F_SMALL, 640, CONTENT_Y + 220, "Grenzwerte hängen vom Motor ab. Nur für die Balken.", COL_DIM, AL_CENTER);
        return;
    }
    vget(V_REGEN, &regen);
    /* Filter als Gefaess */
    ui_panel(c, 20, CONTENT_Y, 520, CONTENT_H);
    txt_draw(c, F_BODY, 50, CONTENT_Y + 18, "Rußbeladung", COL_DIM, AL_LEFT);
    {
        int x = 60, y = CONTENT_Y + 70, w = 440, h = 160, pct = oks ? imap(soot, 0, g_soot_max, 0, 100) : 0;
        int fw = (w - 12) * pct / 100;
        cv_rrect(c, x, y, w, h, 24, COL_PANEL2);
        cv_rframe(c, x, y, w, h, 24, 3, COL_LINE);
        if (fw > 0) cv_rrect(c, x + 6, y + 6, IMAX(fw, 30), h - 12, 20, pct >= 90 ? COL_WARN : 0x5c6670);
        fmt_s(b, sizeof b, oks ? "%d %%" : "--", pct);
        txt_draw_vc(c, F_LARGE, x + w / 2, y, h, b, oks ? COL_TEXT : COL_FAINT, AL_CENTER);
    }
    {
        char v[16];
        vfmt(V_SOOT, v, sizeof v);
        fmt_s(b, sizeof b, oks ? "%s g" : "%s", v);
        txt_draw(c, F_BODY, 60, CONTENT_Y + 260, "Ruß", COL_DIM, AL_LEFT);
        txt_draw(c, F_BODYB, 500, CONTENT_Y + 260, b, oks ? COL_TEXT : COL_FAINT, AL_RIGHT);
        vfmt(V_ASH, v, sizeof v);
        fmt_s(b, sizeof b, oka ? "%s g" : "%s", v);
        txt_draw(c, F_BODY, 60, CONTENT_Y + 300, "Asche", COL_DIM, AL_LEFT);
        txt_draw(c, F_BODYB, 500, CONTENT_Y + 300, b, oka ? COL_TEXT : COL_FAINT, AL_RIGHT);
    }
    ui_hbar(c, 60, CONTENT_Y + 344, 440, 14, oka ? ash : 0, g_ash_max, COL_DIM);
    {
        char v[16];
        vfmt(V_EGT, v, sizeof v);
        ui_tile(c, 556, CONTENT_Y, 340, 190, "Abgastemperatur", v, "°C", vget(V_EGT, 0) ? ST_OK : ST_NODATA);
        vfmt(V_REGEN_KM, v, sizeof v);
        ui_tile(c, 920, CONTENT_Y, 340, 190, "Seit Regeneration", v, "km", vget(V_REGEN_KM, 0) ? ST_OK : ST_NODATA);
    }
    ui_panel(c, 556, CONTENT_Y + 206, 704, 190);
    if (!vget(V_REGEN, 0)) {
        txt_draw(c, F_TITLE, 908, CONTENT_Y + 260, "Regeneration: --", COL_FAINT, AL_CENTER);
    } else if (regen) {
        int pulse = 120 + (isin_d10((int)(g_now / 3)) + Q14) * 135 / (2 * Q14);
        cv_disc(c, 620, CONTENT_Y + 300, 18, rgb_mix(COL_PANEL, COL_WARN, pulse));
        txt_draw(c, F_TITLE, 660, CONTENT_Y + 280, "Regeneration läuft", COL_WARN, AL_LEFT);
        txt_draw(c, F_BODY, 660, CONTENT_Y + 330, "Motor möglichst nicht abstellen.", COL_DIM, AL_LEFT);
    } else {
        cv_disc(c, 620, CONTENT_Y + 300, 18, COL_OK);
        txt_draw(c, F_TITLE, 660, CONTENT_Y + 280, "Keine Regeneration", COL_TEXT, AL_LEFT);
    }
}

static void d_icon(canvas *c, int x, int y, int s) {
    cv_rrect(c, x + s / 8, y + s * 3 / 10, s * 3 / 4, s * 4 / 10, s / 8, 0x5c6670);
    cv_rrect(c, x + s / 8 + 4, y + s * 3 / 10 + 4, s * 45 / 100, s * 4 / 10 - 8, s / 10, 0x2b3138);
    cv_disc(c, x + s * 30 / 100, y + s * 22 / 100, s / 16, 0x8a96a3);
    cv_disc(c, x + s * 42 / 100, y + s * 14 / 100, s / 20, 0x6a7683);
    cv_disc(c, x + s * 76 / 100, y + s * 80 / 100, s / 22, 0x8a96a3);
}

const app_def g_app_dpf = {"dpf", "DPF", DPF_VERSION,
                           "Partikelfilter: Ruß, Asche, Abgastemperatur und Regeneration (Diesel).",
                           APP_NEEDS_DATA, d_open, d_input, d_tick, d_draw, 0, 0, d_icon};
