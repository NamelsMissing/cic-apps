/* miniview.c: "Mini-Anzeige" - ein oder zwei Werte. Ziel: neben der BMW-Uhr in den normalen Menues.
 * Das braucht eine kleine Ebene neben HmiMain (host_overlay); auf dem CIC ist das noch nicht belegt
 * (EXPERIMENTELL). Bis dahin: Vorschau und Vollbild-Ansicht der zwei Werte.
 * Zeilen: Wert 1, Wert 2, Bei der Uhr zeigen, Vollbild. Drehen/Druecken, Langdruck: zurueck. */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"

#define MV_VERSION "0.1.0"

static const int k_choice[] = {V_COOLANT, V_OIL, V_BOOST, V_SPEED, V_RPM, V_POWER, V_TORQUE, V_RANGE, V_FUEL, V_OUTSIDE, V_BATT};
#define NCHOICE ARRAY_N(k_choice)

static int g_v1, g_v2, g_clock, g_row, g_edit, g_full, g_msg;

static void cfg(char *p, int n) { path_join(p, n, host_data_dir(), "miniview.ini"); }

static void m_open(void) {
    kv k;
    char p[256];
    cfg(p, sizeof p);
    kv_load(&k, p);
    g_v1 = CLAMP(kv_geti(&k, "v1", 0), 0, NCHOICE - 1);
    g_v2 = CLAMP(kv_geti(&k, "v2", 2), -1, NCHOICE - 1);
    g_clock = kv_geti(&k, "clock", 0) ? 1 : 0;
    g_row = g_edit = g_full = g_msg = 0;
}

static void save(void) {
    kv k;
    char p[256];
    kv_clear(&k);
    kv_seti(&k, "v1", g_v1);
    kv_seti(&k, "v2", g_v2);
    kv_seti(&k, "clock", g_clock);
    cfg(p, sizeof p);
    kv_save(&k, p);
}

static int m_input(const ev *e) {
    if (g_full) { if (e->type == EV_PRESS || e->type == EV_BACK) g_full = 0; return 1; }
    if (g_msg) { if (e->type == EV_PRESS || e->type == EV_BACK) g_msg = 0; return 1; }
    if (g_edit) {
        if (e->type == EV_TURN) {
            int d = e->v > 0 ? 1 : -1;
            if (g_row == 0) g_v1 = (g_v1 + d + NCHOICE) % NCHOICE;
            else g_v2 = (g_v2 + 1 + d + NCHOICE + 1) % (NCHOICE + 1) - 1; /* -1 = aus */
        } else if (e->type == EV_PRESS || e->type == EV_BACK) { g_edit = 0; save(); }
        return 1;
    }
    if (e->type == EV_TURN) g_row = CLAMP(g_row + e->v, 0, 3);
    else if (e->type == EV_PRESS) {
        if (g_row <= 1) g_edit = 1;
        else if (g_row == 2) {
            g_clock ^= 1;
            if (g_clock && !host_overlay(1)) { g_clock = 0; g_msg = 1; }
            if (!g_clock) host_overlay(0);
            save();
        } else g_full = 1;
    } else if (e->type == EV_BACK) return 0;
    return 1;
}

static void val_text(int idx, char *b, int n) {
    char v[24];
    if (idx < 0) { b[0] = 0; return; }
    vfmt(k_choice[idx], v, sizeof v);
    fmt_s(b, n, "%s %s", v, vunit(k_choice[idx]));
}

static void m_draw(canvas *c) {
    char b[40], b2[40];
    cv_fill(c, COL_BG);
    if (g_full) {
        int k;
        for (k = 0; k < 2; k++) {
            int idx = k == 0 ? g_v1 : g_v2, x = g_v2 < 0 ? c->w / 2 : (k == 0 ? 330 : 950);
            char v[24];
            if (idx < 0) continue;
            vfmt(k_choice[idx], v, sizeof v);
            txt_draw(c, F_HUGE, x, 100, v, COL_TEXT, AL_CENTER);
            fmt_s(b, sizeof b, "%s %s", vname(k_choice[idx]), vunit(k_choice[idx]));
            txt_draw(c, F_BODY, x, 270, b, COL_DIM, AL_CENTER);
        }
        return;
    }
    ui_header(c, "Mini-Anzeige", 0);
    /* Vorschau: nachempfundene Statuszeile mit Uhr */
    cv_rrect(c, 20, CONTENT_Y, c->w - 40, 70, 12, 0x0e1a2a);
    txt_draw_vc(c, F_SMALL, 40, CONTENT_Y, 70, "Vorschau", COL_FAINT, AL_LEFT);
    val_text(g_v1, b, sizeof b);
    val_text(g_v2, b2, sizeof b2);
    txt_draw_vc(c, F_BODYB, c->w - 140, CONTENT_Y, 70, "14:30", COL_TEXT, AL_LEFT);
    {
        int w2 = b2[0] ? txt_width(F_BODY, b2) + 30 : 0;
        txt_draw_vc(c, F_BODY, c->w - 160 - w2, CONTENT_Y, 70, b, COL_ACCENT2, AL_RIGHT);
        if (b2[0]) txt_draw_vc(c, F_BODY, c->w - 160, CONTENT_Y, 70, b2, COL_ACCENT2, AL_RIGHT);
    }
    fmt_s(b, sizeof b, "%s", vname(k_choice[g_v1]));
    fmt_s(b2, sizeof b2, "%s", g_v2 < 0 ? "aus" : vname(k_choice[g_v2]));
    ui_row(c, 200, CONTENT_Y + 96, 880, 64, "Wert 1", b, g_row == 0, g_edit && g_row == 0);
    ui_row(c, 200, CONTENT_Y + 166, 880, 64, "Wert 2", b2, g_row == 1, g_edit && g_row == 1);
    ui_row(c, 200, CONTENT_Y + 236, 880, 64, "Bei der Uhr zeigen", g_clock ? "An" : "Aus", g_row == 2, 0);
    ui_row(c, 200, CONTENT_Y + 306, 880, 64, "Vollbild", 0, g_row == 3, 0);
    if (g_msg) {
        static const char *const ok[1] = {"OK"};
        ui_dialog(c, "Noch nicht möglich", "Neben der BMW-Uhr braucht eine noch ungetestete Ebene (Weg B).", ok, 1, 0);
    }
}

static void m_icon(canvas *c, int x, int y, int s) {
    cv_rrect(c, x + s / 10, y + s * 3 / 10, s * 8 / 10, s * 4 / 10, s / 10, 0x0e1a2a);
    cv_rrect(c, x + s * 16 / 100, y + s * 42 / 100, s * 26 / 100, s / 6, 4, COL_ACCENT2);
    cv_rrect(c, x + s * 46 / 100, y + s * 42 / 100, s * 18 / 100, s / 6, 4, COL_ACCENT2);
    cv_rrect(c, x + s * 68 / 100, y + s * 42 / 100, s * 16 / 100, s / 6, 4, 0xdfe6ee);
}

const app_def g_app_miniview = {"miniview", "Mini-Anzeige", MV_VERSION,
                                "Ein oder zwei Werte gross - Ziel: neben der Uhr im BMW-Menü (experimentell).",
                                APP_NEEDS_DATA | APP_EXPERIMENTAL, m_open, m_input, 0, m_draw, 0, 0, m_icon};
