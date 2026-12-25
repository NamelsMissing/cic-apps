/* xdrive.c: "xDrive" - prueft, ob xDrive verbaut ist, und schaltet die Laengsmomentverteilung aus/ein.
 *
 * Weg (F-Reihe, belegt in den DSC-Beschreibungen dsc_01/DSC_10, wie bei der G-Reihe):
 *   $22 DB E1 an DSC 0x29 -> LMV_FUNKTION 1 aktiv / 0 inaktiv; Ablehnung "requestOutOfRange" = kein xDrive.
 *   $2E DB E1 00 -> aus, $2E DB E1 01 -> ein. Gilt nur bis zum naechsten Klemme-15-Wechsel.
 *   Danach steht im DSC 0x480684 "Codierung - Notlaufregler aktiv oder LMV inaktiv" (im Fehlerspeicher loeschbar).
 * Vorpruefung wie im E91-VTG-Projekt (dort KWP DXC_90 STEUERN_KUPPLUNG): Stand, Funktion lesbar und aktiv,
 * Rueckfrage. Ausschalten nur im Stand; Einschalten (Serienzustand) geht immer.
 * Am E91 fielen im Passivzustand ABS/DSC aus - ob das beim F11 auch so ist: unbekannt (erst im Stand pruefen). */
#include "app.h"
#include "icons.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "ui.h"
#include "vdata.h"
#include "vdiag.h"

#define XD_VERSION "0.2.2"

enum { X_CHECK = 0, X_NODIAG, X_NONE, X_READY };
static int g_state, g_lmv, g_sel, g_dialog, g_dsel, g_msg;
static u32 g_last_read;
static char g_msgtxt[2][96];

static void read_state(void) {
    int r = vd_lmv_read();
    if (r == VD_E_NOTRANSPORT) { g_state = X_NODIAG; return; }
    if (r == VD_E_TIMEOUT || (r == VD_E_NEG && vdiag_last_nrc() == 0x31)) { g_state = X_NONE; return; }
    if (r < 0) { g_state = X_READY; g_lmv = -1; return; } /* DSC antwortet, Wert unklar */
    g_state = X_READY;
    g_lmv = r;
}

static void x_open(void) {
    g_state = X_CHECK;
    g_sel = g_dialog = g_msg = 0;
    g_lmv = -1;
    g_last_read = 0;
}

static void x_tick(u32 now) {
    if (g_state == X_CHECK || (g_state == X_READY && !g_dialog && now - g_last_read > 3000)) {
        read_state();
        g_last_read = now;
    }
}

static int stand_ok(void) { return vdata_parked() || !vdata_speed_known(); } /* unbekannt: Bestaetigung per Knopf */
static int precheck_ok(void) { return stand_ok() && g_lmv == 1; }

static void result(int rc, int want) {
    read_state();
    if (rc == VD_OK && g_lmv == want) {
        fmt_s(g_msgtxt[0], sizeof g_msgtxt[0], TR("xDrive ist %s.", "xDrive is %s."), want ? TR("wieder an", "back on") : TR("aus", "off"));
        str_cpy(g_msgtxt[1], want ? TR("Serienzustand.", "Factory setting.") : TR("Bis Zündung aus. Danach automatisch wieder an.", "Until ignition off. Then back on automatically."), sizeof g_msgtxt[1]);
    } else {
        fmt_s(g_msgtxt[0], sizeof g_msgtxt[0], TR("Nicht umgeschaltet (%s).", "Not switched (%s)."), rc == VD_OK ? TR("Rückmeldung passt nicht", "unexpected response") : vdiag_err(rc));
        fmt_s(g_msgtxt[1], sizeof g_msgtxt[1], TR("Status jetzt: %s.", "Status now: %s."), g_lmv == 1 ? TR("an", "on") : g_lmv == 0 ? TR("aus", "off") : TR("unbekannt", "unknown"));
    }
    g_msg = 1;
}

static int x_input(const ev *e) {
    if (g_msg) { if (e->type == EV_PRESS || e->type == EV_BACK) g_msg = 0; return 1; }
    if (g_dialog) {
        if (e->type == EV_TURN) g_dsel = CLAMP(g_dsel + (e->v > 0 ? 1 : -1), 0, 1);
        else if (e->type == EV_BACK || (e->type == EV_PRESS && g_dsel == 1)) g_dialog = 0;
        else if (e->type == EV_PRESS && g_dsel == 0) {
            g_dialog = 0;
            if (precheck_ok()) {
                if (!vdata_parked()) vdata_confirm_parked(1); /* TR("Steht - ausschalten", "Parked - switch off") */
                result(vd_lmv_set(0), 0);
            }
        }
        return 1;
    }
    if (e->type == EV_TURN) g_sel = CLAMP(g_sel + (e->v > 0 ? 1 : -1), 0, 1);
    else if (e->type == EV_PRESS) {
        if (g_state != X_READY) return 0;
        if (g_sel == 0) result(vd_lmv_set(1), 1);
        else { g_dialog = 1; g_dsel = 1; }
    } else if (e->type == EV_BACK) return 0;
    return 1;
}

static void check_line(canvas *c, int y, const char *txt, int ok) {
    cv_disc(c, 300, y + 14, 9, ok ? COL_OK : COL_BAD);
    txt_draw(c, F_BODY, 320, y, txt, ok ? COL_TEXT : COL_BAD, AL_LEFT);
}

static void x_draw(canvas *c) {
    int f, ok = vget(V_FRONT_PCT, &f), i;
    char b[48];
    const char *const btn[2] = {TR("xDrive - EIN", "xDrive - ON"), TR("xDrive - AUS", "xDrive - OFF")};
    const char *head = g_state == X_NODIAG ? TR("kein Diagnosezugang", "no diagnostic connection") : g_state == X_NONE ? TR("nicht verbaut", "not fitted") :
                       g_state == X_CHECK ? TR("prüfe ...", "checking ...") : g_lmv == 1 ? TR("xDrive an", "xDrive on") : g_lmv == 0 ? TR("xDrive AUS", "xDrive OFF") : TR("Status unklar", "Status unclear");
    cv_fill(c, COL_BG);
    ui_header(c, "xDrive", head);
    ui_panel(c, 20, CONTENT_Y, 520, CONTENT_H);
    ui_car_top(c, 280, CONTENT_Y + CONTENT_H / 2, 320, -1, -1);
    if (g_state == X_NONE || g_state == X_NODIAG) txt_draw(c, F_SMALL, 280, CONTENT_Y + 16, "-", COL_DIM, AL_CENTER);
    else if (ok && g_lmv != 0) {
        int fw = imap(f, 0, 100, 0, 180), rw = 180 - fw;
        cv_rrect(c, 280 - fw / 2, CONTENT_Y + 92, fw, 16, 8, COL_ACCENT2);
        cv_rrect(c, 280 - rw / 2, CONTENT_Y + CONTENT_H - 104, rw, 16, 8, COL_SPORT);
        fmt_s(b, sizeof b, "%d %%", f);
        txt_draw(c, F_BODYB, 470, CONTENT_Y + 84, b, COL_ACCENT2, AL_RIGHT);
        fmt_s(b, sizeof b, "%d %%", 100 - f);
        txt_draw(c, F_BODYB, 470, CONTENT_Y + CONTENT_H - 112, b, COL_SPORT, AL_RIGHT);
    } else if (g_lmv == 0) {
        cv_rrect(c, 190, CONTENT_Y + CONTENT_H - 104, 180, 16, 8, COL_SPORT);
        txt_draw(c, F_BODYB, 470, CONTENT_Y + CONTENT_H - 112, "100 %", COL_SPORT, AL_RIGHT);
        txt_draw(c, F_SMALL, 280, CONTENT_Y + 16, TR("Hinterradantrieb", "Rear-wheel drive"), COL_WARN, AL_CENTER);
    } else txt_draw(c, F_SMALL, 280, CONTENT_Y + 16, TR("Momentverteilung: keine Daten", "Torque split: no data"), COL_DIM, AL_CENTER);

    if (g_state == X_NODIAG || g_state == X_NONE) {
        ui_panel(c, 570, CONTENT_Y, 690, CONTENT_H);
        txt_draw(c, F_TITLE, 600, CONTENT_Y + 30, g_state == X_NONE ? TR("Kein xDrive erkannt", "No xDrive detected") : TR("Kein Diagnosezugang", "No diagnostic connection"), COL_WARN, AL_LEFT);
        txt_draw(c, F_BODY, 600, CONTENT_Y + 90, g_state == X_NONE ? TR("Das DSC kennt die Funktion LMV nicht", "The DSC does not know the LMV function") : TR("Der Weg vom CIC zum DSC ist noch", "The connection from the CIC to the DSC"), COL_DIM, AL_LEFT);
        txt_draw(c, F_BODY, 600, CONTENT_Y + 124, g_state == X_NONE ? TR("oder antwortet nicht.", "or does not answer.") : TR("nicht belegt (Auto-Test nötig).", "is not available yet."), COL_DIM, AL_LEFT);
        return;
    }
    for (i = 0; i < 2; i++) {
        int y = CONTENT_Y + 10 + i * 96, on = (i == 0 && g_lmv == 1) || (i == 1 && g_lmv == 0);
        cv_rrect(c, 570, y, 690, 84, 14, i == g_sel ? COL_ACCENT : COL_PANEL);
        txt_draw_vc(c, F_TITLE, 600, y, 84, btn[i], COL_TEXT, AL_LEFT);
        if (on) ui_badge(c, 1130, y + 28, TR("aktuell", "current"), COL_OK);
    }
    ui_panel(c, 570, CONTENT_Y + 206, 690, 194);
    txt_draw(c, F_BODYB, 596, CONTENT_Y + 222, TR("Nur für Schnee/Testgelände, nicht für den Alltag.", "For snow and closed areas only."), COL_WARN, AL_LEFT);
    txt_draw(c, F_BODY, 596, CONTENT_Y + 262, TR("AUS gilt bis Zündung aus, dann wieder an.", "OFF lasts until the ignition is switched off."), COL_DIM, AL_LEFT);
    txt_draw(c, F_BODY, 596, CONTENT_Y + 296, TR("Ausschalten nur im Stand. DSC speichert 480684.", "Switch off only while parked. The DSC stores a fault."), COL_DIM, AL_LEFT);
    txt_draw(c, F_BODY, 596, CONTENT_Y + 330, TR("Am E91 fielen dabei ABS/DSC aus - F11: ungeprüft.", "Stability control may be limited while off."), COL_DIM, AL_LEFT);
    if (g_dialog) {
        const char *const bt[2] = {TR("Ausschalten", "Switch off"), TR("Abbrechen", "Cancel")};
        const char *const btc[2] = {TR("Steht - ausschalten", "Parked - switch off"), TR("Abbrechen", "Cancel")};
        const char *const bt1[1] = {TR("Abbrechen", "Cancel")};
        int conf = !vdata_parked();
        ui_dialog(c, TR("xDrive ausschalten?", "Switch xDrive off?"), 0, precheck_ok() ? (conf ? btc : bt) : bt1, precheck_ok() ? 2 : 1, precheck_ok() ? g_dsel : 0);
        check_line(c, 205, vdata_parked() ? TR("Fahrzeug steht", "Car parked") : vdata_speed_known() ? TR("Fahrzeug fährt", "Car moving") : TR("Tempo unbekannt - Stand bestätigen", "Speed unknown - confirm parked"), stand_ok());
        check_line(c, 245, TR("xDrive ist an (LMV_FUNKTION = 1)", "xDrive is on"), g_lmv == 1);
        if (!precheck_ok()) { g_dsel = 1; }
    }
    if (g_msg) {
        static const char *const okb[1] = {"OK"};
        ui_dialog(c, g_msgtxt[0], g_msgtxt[1], okb, 1, 0);
    }
}


const app_def g_app_xdrive = {"xdrive", "xDrive", XD_VERSION,
    "Prüft, ob xDrive verbaut ist, und schaltet auf Hinterradantrieb (bis Zündung aus).",
    APP_ALPHA | APP_NEEDS_DATA, x_open, x_input, x_tick, x_draw, 0, 0, icon_xdrive, 0,
    "Detects xDrive and switches to rear-wheel drive."};
