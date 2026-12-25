/* manager.c: "Apps verwalten" - zeigt je App die Version auf dem Stick und auf dem CIC und waehlt
 * Installieren / Aktualisieren / Deinstallieren. "Ausführen" schreibt den Auftrag (pkg.h) und beendet das Programm;
 * das Stick-Skript kopiert, prueft (Vergleich, Speicher) und startet die Verwaltung mit dem Ergebnis neu.
 * Installiert wird nur nach /mnt/hbdebug/cicapps (Festplatte): nichts im Flash, keine BMW-Dateien. */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "pkg.h"
#include "ui.h"

#define ROWS 6
#define ROW_H 58

static pkg_state g_s;
static int g_sel, g_top, g_ask, g_ask_sel, g_res_shown, g_ask_all;
static pkg_result g_res;
static char g_err[96];

enum { R_ALL = 0, R_RUN, R_REMOVE, R_EXTRA };

static int nrows(void) { return g_s.n + R_EXTRA; }

static void m_open(void) {
    static char sm[4096], inst[4096], res[4096];
    const char *order[64];
    int i, n = 0;
    for (i = 0; i < g_napps && n < 64; i++) order[n++] = g_apps[i]->id;
    if (file_read_all(host_path(HP_STICK_MANIFEST), sm, sizeof sm) < 0) sm[0] = 0;
    if (file_read_all(host_path(HP_INSTALLED), inst, sizeof inst) < 0) inst[0] = 0;
    pkg_load(&g_s, sm, inst, order, n);
    g_sel = g_top = g_ask = 0;
    g_err[0] = 0;
    g_res_shown = 0;
    if (file_read_all(host_path(HP_RESULT), res, sizeof res) > 0) {
        pkg_parse_result(res, &g_res);
        g_res_shown = 1;
    }
}

static void run(void) {
    char req[2048];
    int n = pkg_request(&g_s, req, sizeof req);
    if (n <= 0) { str_cpy(g_err, n < 0 ? "Auftrag zu groß" : "Nichts ausgewählt", sizeof g_err); return; }
    if (file_write_all(host_path(HP_REQUEST), req, n) != 0) { str_cpy(g_err, "Auftrag nicht schreibbar", sizeof g_err); return; }
    shell_quit(EXIT_INSTALL);
}

static int m_input(const ev *e) {
    if (g_res_shown) { if (e->type == EV_PRESS || e->type == EV_BACK) g_res_shown = 0; return 1; }
    if (g_err[0]) { if (e->type == EV_PRESS || e->type == EV_BACK) g_err[0] = 0; return 1; }
    if (g_ask) {
        if (e->type == EV_TURN) g_ask_sel = CLAMP(g_ask_sel + (e->v > 0 ? 1 : -1), 0, 1);
        else if (e->type == EV_PRESS) {
            g_ask = 0;
            if (g_ask_sel == 0) {
                if (g_ask_all) { int i; for (i = 0; i < g_s.n; i++) g_s.it[i].action = PA_NONE; g_s.uninstall_all = 1; }
                run();
                g_s.uninstall_all = 0;
            }
        } else if (e->type == EV_BACK) g_ask = 0;
        return 1;
    }
    if (e->type == EV_TURN) {
        g_sel = CLAMP(g_sel + e->v, 0, nrows() - 1);
        if (g_sel < g_top) g_top = g_sel;
        if (g_sel >= g_top + ROWS) g_top = g_sel - ROWS + 1;
    } else if (e->type == EV_PRESS) {
        if (g_sel < g_s.n) pkg_cycle(&g_s.it[g_sel]);
        else if (g_sel == g_s.n + R_ALL) pkg_select_all(&g_s);
        else if (g_sel == g_s.n + R_RUN) {
            if (!pkg_pending(&g_s)) str_cpy(g_err, "Nichts ausgewählt", sizeof g_err);
            else { g_ask = 1; g_ask_sel = 1; g_ask_all = 0; }
        } else if (g_sel == g_s.n + R_REMOVE) {
            if (!g_s.inst_core[0]) str_cpy(g_err, "Auf dem CIC ist nichts installiert", sizeof g_err);
            else { g_ask = 1; g_ask_sel = 1; g_ask_all = 1; }
        }
    } else if (e->type == EV_BACK) return 0;
    return 1;
}

static const char *app_name(const char *id) {
    int i;
    for (i = 0; i < g_napps; i++) if (str_eq(g_apps[i]->id, id)) return g_apps[i]->name;
    return id;
}

static void m_draw(canvas *c) {
    char b[96], hdr[64];
    int i;
    cv_fill(c, COL_BG);
    fmt_s(hdr, sizeof hdr, "Stick %s  ·  CIC %s", g_s.stick_core[0] ? g_s.stick_core : "-", g_s.inst_core[0] ? g_s.inst_core : "nichts installiert");
    ui_header(c, "Apps verwalten", hdr);
    for (i = 0; i < ROWS && g_top + i < nrows(); i++) {
        int k = g_top + i, y = CONTENT_Y + 4 + i * ROW_H, sel = k == g_sel;
        if (k < g_s.n) {
            const pkg_item *it = &g_s.it[k];
            u32 col = it->status == PK_UPDATE ? COL_WARN : it->status == PK_STICK_ONLY ? COL_DIM : COL_OK;
            cv_rrect(c, 30, y, c->w - 60, ROW_H - 6, 12, sel ? COL_ACCENT : COL_PANEL);
            txt_draw_vc(c, F_BODYB, 56, y, ROW_H - 6, app_name(it->id), COL_TEXT, AL_LEFT);
            txt_draw_vc(c, F_BODY, 380, y, ROW_H - 6, pkg_status_text(it, b, sizeof b), sel ? COL_TEXT : col, AL_LEFT);
            if (it->action != PA_NONE) {
                u32 ac = it->action == PA_UNINSTALL ? COL_BAD : COL_OK;
                int w = txt_width(F_SMALL, pkg_action_text(it->action)) + 20;
                ui_badge(c, c->w - 60 - w, y + 13, pkg_action_text(it->action), ac);
            }
        } else {
            static const char *const lbl[R_EXTRA] = {"Alle installieren / aktualisieren", "Ausführen", "Alles deinstallieren"};
            const char *l = lbl[k - g_s.n];
            if (k - g_s.n == R_RUN) { fmt_s(b, sizeof b, "Ausführen (%d Änderungen)", pkg_pending(&g_s)); l = b; }
            cv_rrect(c, 30, y, c->w - 60, ROW_H - 6, 12, sel ? (k - g_s.n == R_REMOVE ? COL_BAD : COL_ACCENT) : COL_PANEL);
            txt_draw_vc(c, F_BODYB, 56, y, ROW_H - 6, l, sel ? COL_TEXT : (k - g_s.n == R_REMOVE ? COL_BAD : COL_ACCENT2), AL_LEFT);
        }
    }
    if (!g_s.n) ui_center_msg(c, "Keine Apps gefunden", "Weder auf dem Stick noch auf dem CIC.", 0, COL_DIM);
    txt_draw(c, F_SMALL, 640, CIC_H - 26, "Drücken: Aktion wählen  ·  Ziel: Festplatte des CIC (/mnt/hbdebug/cicapps)", COL_FAINT, AL_CENTER);
    if (g_ask) {
        static const char *const bt[2] = {"Ja", "Abbrechen"};
        if (g_ask_all) ui_dialog(c, "Alles deinstallieren?", "Entfernt alle Apps, Daten und Einstellungen vom CIC.", bt, 2, g_ask_sel);
        else {
            fmt_s(b, sizeof b, "%d Änderungen. Das CIC-Bild zeigt währenddessen kurz das BMW-Menü.", pkg_pending(&g_s));
            ui_dialog(c, "Änderungen ausführen?", b, bt, 2, g_ask_sel);
        }
    }
    if (g_res_shown) {
        static const char *const ok[1] = {"OK"};
        fmt_s(b, sizeof b, "%d erledigt, %d Fehler", g_res.ok, g_res.err);
        ui_dialog(c, b, g_res.err ? g_res.first_err : "Alles geprüft (Vergleich nach dem Kopieren).", ok, 1, 0);
    }
    if (g_err[0]) {
        static const char *const ok[1] = {"OK"};
        ui_dialog(c, "Apps verwalten", g_err, ok, 1, 0);
    }
}

static void m_icon(canvas *c, int x, int y, int s) {
    int m = s / 2, i;
    for (i = 0; i < 8; i++) {
        int x1, y1, x2, y2;
        ipolar(x + m, y + m, s * 40 / 100, i * 450, &x1, &y1);
        ipolar(x + m, y + m, s * 28 / 100, i * 450, &x2, &y2);
        cv_line(c, x1, y1, x2, y2, s / 9, 0x8b97a6);
    }
    cv_ring(c, x + m, y + m, s * 32 / 100, s * 14 / 100, 0x8b97a6);
    cv_tri(c, x + s * 62 / 100, y + s * 60 / 100, x + s * 92 / 100, y + s * 60 / 100, x + s * 77 / 100, y + s * 82 / 100, COL_OK);
    cv_rect(c, x + s * 74 / 100, y + s * 40 / 100, s * 6 / 100, s * 22 / 100, COL_OK);
}

const app_def g_manager = {"manager", "Apps verwalten", "0.1.0", "Apps installieren, aktualisieren oder deinstallieren.",
                           0, m_open, m_input, 0, m_draw, 0, 0, m_icon};
