/* fehler.c: "Fehlerspeicher" - Fehler aller Steuergeraete lesen und loeschen: einzelner Fehler,
 * ein Steuergeraet oder alle. Loeschen nur im Stand, mit Rueckfrage; vorher wird die Liste als CSV auf den
 * Stick gesichert, danach neu gelesen. Diagnose ueber base/vdiag (UDS $19 / $14).
 * Drehen: waehlen, Druecken: oeffnen/loeschen, Langdruck: zurueck. */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"
#include "vdiag.h"

#define FE_VERSION "0.2.1"
#define MAX_ECU 40
#define ROWS 5

enum { S_SCAN = 0, S_LIST, S_DETAIL, S_NODIAG, S_ASK, S_MSG };
enum { A_ONE = 0, A_ECU, A_ALL };

typedef struct { int addr; int n; vd_dtc d[VD_MAX_DTC]; } ecu_faults;

static ecu_faults g_e[MAX_ECU];
static int g_ne, g_state, g_scan_i, g_answered, g_sel, g_top, g_dsel, g_dtop;
static int g_ask_kind, g_ask_sel, g_prev_state;
static char g_msg[2][96];

static void f_open(void) {
    g_state = vdiag_available() ? S_SCAN : S_NODIAG;
    g_scan_i = g_ne = g_answered = 0;
    g_sel = g_top = g_dsel = g_dtop = 0;
}

static int total_faults(void) {
    int i, n = 0;
    for (i = 0; i < g_ne; i++) n += g_e[i].n;
    return n;
}

/* ein Steuergeraet neu lesen (nach dem Loeschen) */
static void reread(int i) {
    int n = vd_read_dtcs(g_e[i].addr, g_e[i].d, VD_MAX_DTC);
    g_e[i].n = n < 0 ? 0 : n;
}

static void f_tick(u32 now) {
    (void)now;
    if (g_state != S_SCAN) return;
    if (g_scan_i < g_vd_necus) { /* ein Steuergeraet je Schritt: Bild bleibt bedienbar */
        int addr = g_vd_ecus[g_scan_i++].addr, n;
        vd_dtc tmp[VD_MAX_DTC];
        n = vd_read_dtcs(addr, tmp, VD_MAX_DTC);
        if (n >= 0) g_answered++;
        if (n > 0 && g_ne < MAX_ECU) {
            int k;
            g_e[g_ne].addr = addr;
            g_e[g_ne].n = n;
            for (k = 0; k < n; k++) g_e[g_ne].d[k] = tmp[k];
            g_ne++;
        }
        return;
    }
    g_state = S_LIST;
}

/* Sicherung vor dem Loeschen: CICAPPS/data/fehler_JJJJMMTT_HHMM.csv */
static int backup(void) {
    static char buf[MAX_ECU * VD_MAX_DTC * 64];
    char p[256], name[48];
    wall_time t;
    int pos, i, k;
    host_time(&t);
    pos = fmt_s(buf, sizeof buf, "Steuergeraet;Adresse;Fehlercode;Status;Text\n");
    for (i = 0; i < g_ne; i++)
        for (k = 0; k < g_e[i].n && pos < (int)sizeof buf - 160; k++)
            pos += fmt_s(buf + pos, (int)sizeof buf - pos, "%s;%02X;%06X;%s;%s\n", vd_ecu_name(g_e[i].addr), g_e[i].addr,
                         g_e[i].d[k].code, vd_status_text(g_e[i].d[k].status), vd_dtc_text(g_e[i].addr, g_e[i].d[k].code));
    fmt_s(name, sizeof name, "fehler_%04d%02d%02d_%02d%02d.csv", t.year, t.mon, t.day, t.hour, t.min);
    path_join(p, sizeof p, host_data_dir(), name);
    return file_write_all(p, buf, pos);
}

static void do_delete(void) {
    int rc = VD_OK, ok = 0, fail = 0, i, before = total_faults(), saved = backup() == 0;
    if (g_ask_kind == A_ONE) {
        rc = vd_clear_dtcs(g_e[g_sel].addr, g_e[g_sel].d[g_dsel].code);
        if (rc == VD_OK) ok++; else fail++;
        reread(g_sel);
    } else if (g_ask_kind == A_ECU) {
        rc = vd_clear_dtcs(g_e[g_sel].addr, VD_DTC_ALL);
        if (rc == VD_OK) ok++; else fail++;
        reread(g_sel);
    } else {
        for (i = 0; i < g_ne; i++) {
            int r = vd_clear_dtcs(g_e[i].addr, VD_DTC_ALL);
            if (r == VD_OK) ok++; else { fail++; rc = r; }
            reread(i);
        }
    }
    if (rc == VD_E_MOVING) fmt_s(g_msg[0], sizeof g_msg[0], "Nicht gelöscht: nur im Stand.");
    else if (fail) fmt_s(g_msg[0], sizeof g_msg[0], "%d Aufträge ok, %d abgelehnt (%s).", ok, fail, vdiag_err(rc));
    else fmt_s(g_msg[0], sizeof g_msg[0], "Gelöscht. Vorher %d, jetzt %d Fehler.", before, total_faults());
    fmt_s(g_msg[1], sizeof g_msg[1], "%s Aktive Fehler kommen wieder.", saved ? "Vorher gesichert." : "Sicherung fehlgeschlagen.");
    if (g_sel >= g_ne) g_sel = 0;
    if (g_dsel >= g_e[g_sel].n) g_dsel = 0;
    g_state = S_MSG;
}

static void ask(int kind) {
    g_ask_kind = kind;
    g_ask_sel = 1; /* Standard: Abbrechen */
    g_prev_state = g_state;
    g_state = S_ASK;
}

static int f_input(const ev *e) {
    if (g_state == S_ASK) {
        if (e->type == EV_TURN) g_ask_sel = CLAMP(g_ask_sel + (e->v > 0 ? 1 : -1), 0, 1);
        else if (e->type == EV_PRESS) {
            if (g_ask_sel == 0) {
                if (!vdata_parked() && !vdata_speed_known()) vdata_confirm_parked(1); /* Druck auf "Steht - löschen" */
                do_delete();
            } else g_state = g_prev_state;
        }
        else if (e->type == EV_BACK) g_state = g_prev_state;
        return 1;
    }
    if (g_state == S_MSG) {
        if (e->type == EV_PRESS || e->type == EV_BACK) g_state = g_prev_state == S_DETAIL && g_e[g_sel].n ? S_DETAIL : S_LIST;
        return 1;
    }
    if (g_state == S_LIST) {
        int rows = g_ne + (g_ne ? 1 : 0); /* letzte Zeile: alle loeschen */
        if (e->type == EV_TURN) {
            g_sel = CLAMP(g_sel + e->v, 0, IMAX(0, rows - 1));
            if (g_sel < g_top) g_top = g_sel;
            if (g_sel >= g_top + ROWS) g_top = g_sel - ROWS + 1;
        } else if (e->type == EV_PRESS && rows) {
            if (g_sel == g_ne) ask(A_ALL);
            else if (g_e[g_sel].n) { g_state = S_DETAIL; g_dsel = g_dtop = 0; }
        } else if (e->type == EV_BACK) return 0;
        return 1;
    }
    if (g_state == S_DETAIL) {
        int rows = g_e[g_sel].n + 1;
        if (e->type == EV_TURN) {
            g_dsel = CLAMP(g_dsel + e->v, 0, rows - 1);
            if (g_dsel < g_dtop) g_dtop = g_dsel;
            if (g_dsel >= g_dtop + ROWS) g_dtop = g_dsel - ROWS + 1;
        } else if (e->type == EV_PRESS) ask(g_dsel == g_e[g_sel].n ? A_ECU : A_ONE);
        else if (e->type == EV_BACK) g_state = S_LIST;
        return 1;
    }
    if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static void action_row(canvas *c, int y, const char *label, int sel) {
    cv_rrect(c, 30, y, c->w - 60, 60, 12, sel ? COL_BAD : COL_PANEL);
    txt_draw_vc(c, F_BODYB, 56, y, 60, label, sel ? 0xffffff : COL_BAD, AL_LEFT);
}

static void draw_list(canvas *c) {
    char b[80];
    int i;
    fmt_s(b, sizeof b, "%d Steuergeräte antworten, %d mit Fehlern, %d Fehler", g_answered, g_ne, total_faults());
    txt_draw(c, F_BODY, 40, CONTENT_Y + 4, b, COL_DIM, AL_LEFT);
    if (!g_ne) { ui_center_msg(c, "Keine Fehler gespeichert", 0, 0, COL_OK); return; }
    for (i = 0; i < ROWS && g_top + i <= g_ne; i++) {
        int k = g_top + i, y = CONTENT_Y + 44 + i * 68;
        if (k == g_ne) { action_row(c, y, "Alle Fehler aller Steuergeräte löschen", k == g_sel); continue; }
        cv_rrect(c, 30, y, c->w - 60, 60, 12, k == g_sel ? COL_ACCENT : COL_PANEL);
        txt_draw_vc(c, F_BODYB, 56, y, 60, vd_ecu_name(g_e[k].addr), COL_TEXT, AL_LEFT);
        fmt_s(b, sizeof b, "Adresse %02X", g_e[k].addr);
        txt_draw_vc(c, F_BODY, 260, y, 60, b, k == g_sel ? COL_TEXT : COL_DIM, AL_LEFT);
        fmt_s(b, sizeof b, "%d", g_e[k].n);
        txt_draw_vc(c, F_TITLE, c->w - 60, y, 60, b, COL_WARN, AL_RIGHT);
    }
}

static void draw_detail(canvas *c) {
    const ecu_faults *f = &g_e[g_sel];
    char b[64];
    int i;
    fmt_s(b, sizeof b, "%s (Adresse %02X)", vd_ecu_name(f->addr), f->addr);
    txt_draw(c, F_TITLE, 40, CONTENT_Y + 2, b, COL_TEXT, AL_LEFT);
    for (i = 0; i < ROWS && g_dtop + i <= f->n; i++) {
        int k = g_dtop + i, y = CONTENT_Y + 52 + i * 68;
        const char *txt;
        if (k == f->n) { action_row(c, y, "Alle Fehler dieses Steuergeräts löschen", k == g_dsel); continue; }
        txt = vd_dtc_text(f->addr, f->d[k].code);
        cv_rrect(c, 30, y, c->w - 60, 60, 12, k == g_dsel ? COL_ACCENT : COL_PANEL);
        fmt_s(b, sizeof b, "%06X", f->d[k].code);
        txt_draw_vc(c, F_BODYB, 56, y, 60, b, k == g_dsel ? COL_TEXT : COL_ACCENT2, AL_LEFT);
        txt_draw_max(c, F_BODY, 200, y + 16, c->w - 470, txt[0] ? txt : "Fehlercode (Klartext nicht verfügbar)", txt[0] ? COL_TEXT : COL_DIM, AL_LEFT);
        ui_badge(c, c->w - 220, y + 16, vd_status_text(f->d[k].status), (f->d[k].status & 1) ? COL_BAD : COL_DIM);
    }
    txt_draw(c, F_SMALL, 640, CIC_H - 28, "Drücken: diesen Fehler löschen", COL_FAINT, AL_CENTER);
}

static void f_draw(canvas *c) {
    char b[96];
    cv_fill(c, COL_BG);
    ui_header(c, "Fehlerspeicher", vdiag_available() ? vdiag_name() : 0);
    if (g_state == S_NODIAG) {
        ui_center_msg(c, "Kein Diagnosezugang", "Der Weg vom CIC zu den anderen Steuergeräten", "ist noch nicht belegt (Auto-Test nötig).", COL_WARN);
        return;
    }
    if (g_state == S_SCAN) {
        fmt_s(b, sizeof b, "Steuergerät %d von %d ...", g_scan_i, g_vd_necus);
        ui_center_msg(c, "Fehlerspeicher wird gelesen", b, "Zündung an, Motor aus.", COL_TEXT);
        ui_hbar(c, 340, CONTENT_Y + CONTENT_H - 60, 600, 14, g_scan_i, g_vd_necus, COL_ACCENT2);
        return;
    }
    if (g_state == S_DETAIL || ((g_state == S_ASK || g_state == S_MSG) && g_prev_state == S_DETAIL)) draw_detail(c);
    else draw_list(c);
    if (g_state == S_ASK) {
        static const char *const btn[2] = {"Löschen", "Abbrechen"};
        static const char *const btn_c[2] = {"Steht - löschen", "Abbrechen"};
        const char *t = g_ask_kind == A_ONE ? "Diesen Fehler löschen?" : g_ask_kind == A_ECU ? "Alle Fehler dieses Steuergeräts löschen?" : "Alle Fehler aller Steuergeräte löschen?";
        int unknown = !vdata_parked() && !vdata_speed_known();
        ui_dialog(c, t, vdata_parked() ? "Liste wird vorher auf dem Stick gesichert."
                        : unknown ? "Tempo unbekannt: nur löschen, wenn das Auto steht." : "Nur im Stand möglich - das Fahrzeug fährt.",
                  unknown ? btn_c : btn, 2, g_ask_sel);
    }
    if (g_state == S_MSG) {
        static const char *const ok[1] = {"OK"};
        ui_dialog(c, g_msg[0], g_msg[1], ok, 1, 0);
    }
}

static void f_icon(canvas *c, int x, int y, int s) {
    int m = s / 2;
    cv_tri(c, x + m, y + s / 8, x + s / 10, y + s * 85 / 100, x + s * 9 / 10, y + s * 85 / 100, COL_WARN);
    cv_rrect(c, x + m - s / 26, y + s * 36 / 100, s / 13, s * 28 / 100, s / 30, 0x101418);
    cv_disc(c, x + m, y + s * 74 / 100, s / 22, 0x101418);
}

const app_def g_app_fehler = {"fehler", "Fehlerspeicher", FE_VERSION,
                              "Fehler aller Steuergeräte lesen und löschen: einzeln, je Steuergerät oder alle.",
                              0, f_open, f_input, f_tick, f_draw, 0, 0, f_icon};
