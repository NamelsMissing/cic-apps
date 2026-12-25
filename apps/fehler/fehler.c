/* fehler.c: "Fehlerspeicher" - Steuergeraete und gespeicherte Fehler anzeigen. NUR LESEN.
 * Loeschen ist bewusst nicht enthalten (Sicherheitsregel). Ohne Diagnosequelle: Hinweis.
 * Drehen: waehlen, Druecken: oeffnen, Langdruck: zurueck. */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"

#define FE_VERSION "0.1.0"
#define MAX_ECU 16

static int g_state; /* 0 liest, 1 Liste, 2 Details, 3 keine Quelle */
static u32 g_t0;
static int g_have_t0, g_sel, g_top, g_nf, g_necu, g_ecu_first[MAX_ECU], g_ecu_n[MAX_ECU], g_dsel;
static const vfault *g_f;

static void f_open(void) {
    g_state = 0;
    g_have_t0 = 0;
    g_sel = g_top = g_dsel = 0;
}

static void build(void) {
    int i;
    g_nf = vdata_faults(&g_f);
    if (g_nf < 0) { g_state = 3; return; }
    g_necu = 0;
    for (i = 0; i < g_nf; i++) {
        if (g_necu == 0 || !str_eq(g_f[i].ecu, g_f[g_ecu_first[g_necu - 1]].ecu)) {
            if (g_necu >= MAX_ECU) break;
            g_ecu_first[g_necu] = i;
            g_ecu_n[g_necu] = 0;
            g_necu++;
        }
        g_ecu_n[g_necu - 1]++;
    }
    g_state = 1;
}

static void f_tick(u32 now) {
    if (g_state != 0) return;
    if (!g_have_t0) { g_have_t0 = 1; g_t0 = now; return; }
    if (now - g_t0 > 1500) build();
}

static int f_input(const ev *e) {
    if (g_state == 1) {
        if (e->type == EV_TURN) {
            g_sel = CLAMP(g_sel + e->v, 0, IMAX(0, g_necu - 1));
            if (g_sel < g_top) g_top = g_sel;
            if (g_sel >= g_top + 5) g_top = g_sel - 4;
        } else if (e->type == EV_PRESS && g_necu) { g_state = 2; g_dsel = 0; }
        else if (e->type == EV_BACK) return 0;
        return 1;
    }
    if (g_state == 2) {
        if (e->type == EV_TURN) g_dsel = CLAMP(g_dsel + e->v, 0, g_ecu_n[g_sel] - 1);
        else if (e->type == EV_PRESS || e->type == EV_BACK) g_state = 1;
        return 1;
    }
    if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static void f_draw(canvas *c) {
    char b[64];
    int i;
    cv_fill(c, COL_BG);
    ui_header(c, "Fehlerspeicher", g_state == 1 || g_state == 2 ? "nur lesen" : 0);
    if (g_state == 0) {
        ui_center_msg(c, "Steuergeräte werden gelesen ...", "Zündung an, Motor aus.", 0, COL_TEXT);
        return;
    }
    if (g_state == 3) {
        ui_center_msg(c, "Keine Diagnosequelle", "Fehler lesen braucht einen Diagnosezugang -", "der ist auf diesem Weg noch nicht vorhanden.", COL_WARN);
        return;
    }
    if (g_state == 1) {
        fmt_s(b, sizeof b, "%d Steuergeräte mit Einträgen, %d Fehler", g_necu, g_nf);
        txt_draw(c, F_BODY, 40, CONTENT_Y + 4, b, COL_DIM, AL_LEFT);
        for (i = 0; i < 5 && g_top + i < g_necu; i++) {
            int k = g_top + i, y = CONTENT_Y + 44 + i * 68;
            const vfault *f = &g_f[g_ecu_first[k]];
            cv_rrect(c, 30, y, c->w - 60, 60, 12, k == g_sel ? COL_ACCENT : COL_PANEL);
            txt_draw_vc(c, F_BODYB, 56, y, 60, f->ecu, COL_TEXT, AL_LEFT);
            txt_draw_vc(c, F_BODY, 220, y, 60, f->ecu_name, k == g_sel ? COL_TEXT : COL_DIM, AL_LEFT);
            fmt_s(b, sizeof b, "%d", g_ecu_n[k]);
            txt_draw_vc(c, F_TITLE, c->w - 60, y, 60, b, COL_WARN, AL_RIGHT);
        }
        if (!g_necu) ui_center_msg(c, "Keine Fehler gespeichert", 0, 0, COL_OK);
        return;
    }
    {
        const vfault *f0 = &g_f[g_ecu_first[g_sel]];
        fmt_s(b, sizeof b, "%s - %s", f0->ecu, f0->ecu_name);
        txt_draw(c, F_TITLE, 40, CONTENT_Y + 4, b, COL_TEXT, AL_LEFT);
        for (i = 0; i < g_ecu_n[g_sel] && i < 5; i++) {
            const vfault *f = &g_f[g_ecu_first[g_sel] + i];
            int y = CONTENT_Y + 60 + i * 68;
            cv_rrect(c, 30, y, c->w - 60, 60, 12, i == g_dsel ? COL_PANEL2 : COL_PANEL);
            fmt_s(b, sizeof b, "%04X", f->code);
            txt_draw_vc(c, F_BODYB, 56, y, 60, b, COL_ACCENT2, AL_LEFT);
            txt_draw_max(c, F_BODY, 180, y + 16, c->w - 420, f->text[0] ? f->text : "(kein Text bekannt)", f->text[0] ? COL_TEXT : COL_FAINT, AL_LEFT);
            if (f->active) ui_badge(c, c->w - 200, y + 16, "aktiv", COL_BAD);
            else ui_badge(c, c->w - 200, y + 16, "gespeichert", COL_DIM);
        }
    }
}

static void f_icon(canvas *c, int x, int y, int s) {
    int m = s / 2;
    cv_tri(c, x + m, y + s / 8, x + s / 10, y + s * 85 / 100, x + s * 9 / 10, y + s * 85 / 100, COL_WARN);
    cv_rrect(c, x + m - s / 26, y + s * 36 / 100, s / 13, s * 28 / 100, s / 30, 0x101418);
    cv_disc(c, x + m, y + s * 74 / 100, s / 22, 0x101418);
}

const app_def g_app_fehler = {"fehler", "Fehlerspeicher", FE_VERSION,
                              "Zeigt die Fehler der Steuergeräte - nur lesen, kein Löschen.",
                              0, f_open, f_input, f_tick, f_draw, 0, 0, f_icon};
