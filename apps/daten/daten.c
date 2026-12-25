/* daten.c: "Live Data" - zeigt, welche Fahrzeugwerte gerade ankommen (Gegenstueck zum
 * "Live Data Reader"). Hilft beim Auto-Test: sofort sichtbar, was die Quelle liefert. Nur lesen.
 * Drehen: Seite, Druecken: zurueck. */
#include "app.h"
#include "icons.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"

#define DQ_VERSION "0.1.1"
#define PER_PAGE 12

static int g_page;

static void q_open(void) { g_page = 0; }

static int q_input(const ev *e) {
    int pages = (V_COUNT + PER_PAGE - 1) / PER_PAGE;
    if (e->type == EV_TURN) g_page = CLAMP(g_page + (e->v > 0 ? 1 : -1), 0, pages - 1);
    else if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static void q_draw(canvas *c) {
    char b[48], pg[8];
    int i, n = vdata_count_valid(), pages = (V_COUNT + PER_PAGE - 1) / PER_PAGE;
    cv_fill(c, COL_BG);
    fmt_s(pg, sizeof pg, "%d/%d", g_page + 1, pages + 0);
    ui_header(c, "Live Data", pg);
    ui_panel(c, 20, CONTENT_Y, 360, CONTENT_H);
    txt_draw(c, F_BODY, 44, CONTENT_Y + 20, TR("Quelle", "Source"), COL_DIM, AL_LEFT);
    txt_draw(c, F_TITLE, 44, CONTENT_Y + 54, vdata_source_name(), COL_TEXT, AL_LEFT);
    txt_draw(c, F_BODY, 44, CONTENT_Y + 124, "Status", COL_DIM, AL_LEFT);
    cv_disc(c, 60, CONTENT_Y + 178, 12, n ? COL_OK : COL_BAD);
    txt_draw(c, F_TITLE, 84, CONTENT_Y + 158, n ? TR("An", "On") : TR("Aus", "Off"), n ? COL_OK : COL_BAD, AL_LEFT);
    fmt_s(b, sizeof b, TR("%d von %d Werten", "%d of %d values"), n, V_COUNT);
    txt_draw(c, F_BODY, 44, CONTENT_Y + 224, b, COL_DIM, AL_LEFT);
    if (!n) {
        txt_draw(c, F_SMALL, 44, CONTENT_Y + 290, TR("Auf diesem Weg ist noch", "No vehicle data source is"), COL_FAINT, AL_LEFT);
        txt_draw(c, F_SMALL, 44, CONTENT_Y + 314, TR("kein Lesezugang bekannt.", "available from the stick yet."), COL_FAINT, AL_LEFT);
    }
    for (i = 0; i < PER_PAGE; i++) {
        int k = g_page * PER_PAGE + i, col = i % 2, row = i / 2, x = 400 + col * 440, y = CONTENT_Y + row * 67;
        char v[24];
        int ok;
        if (k >= V_COUNT) break;
        ok = vfmt(k, v, sizeof v);
        cv_rrect(c, x, y, 424, 59, 12, COL_PANEL);
        cv_disc(c, x + 22, y + 29, 7, ok ? COL_OK : COL_FAINT);
        txt_draw_vc(c, F_BODY, x + 40, y, 59, vname(k), COL_DIM, AL_LEFT);
        fmt_s(b, sizeof b, "%s %s", v, ok ? vunit(k) : "");
        txt_draw_vc(c, F_BODYB, x + 406, y, 59, b, ok ? COL_TEXT : COL_FAINT, AL_RIGHT);
    }
}


const app_def g_app_daten = {"daten", "Live Data", DQ_VERSION,
    "Zeigt, welche Fahrzeugwerte ankommen - wichtig für den Test im Auto.",
    0, q_open, q_input, 0, q_draw, 0, 0, icon_livedata, 0,
    "Shows which vehicle values are coming in."};
