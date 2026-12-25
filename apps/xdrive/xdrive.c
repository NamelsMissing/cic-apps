/* xdrive.c: "xDrive" - Momentverteilung anzeigen. Das Umschalten auf Hinterradantrieb waere ein
 * Steuerbefehl an das Verteilergetriebe (Diagnose-Routine/Stellgliedtest) und ist GESPERRT:
 * nach den Projektregeln nur mit Einzelfreigabe des Nutzers, im Stand, und erst nach Recherche des
 * genauen Befehls. Hier ist kein Sendeweg eingebaut. */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "ui.h"
#include "vdata.h"

#define XD_VERSION "0.1.0"

static int g_sel, g_info;

static void x_open(void) { g_sel = 0; g_info = 0; }

static int x_input(const ev *e) {
    if (g_info) { if (e->type == EV_PRESS || e->type == EV_BACK) g_info = 0; return 1; }
    if (e->type == EV_TURN) g_sel = CLAMP(g_sel + (e->v > 0 ? 1 : -1), 0, 1);
    else if (e->type == EV_PRESS) g_info = 1;
    else if (e->type == EV_BACK) return 0;
    return 1;
}

static void x_draw(canvas *c) {
    int f, ok = vget(V_FRONT_PCT, &f), i;
    char b[32];
    static const char *const btn[2] = {"xDrive - EIN", "xDrive - AUS"};
    cv_fill(c, COL_BG);
    ui_header(c, "xDrive", "Umschalten gesperrt");
    ui_panel(c, 20, CONTENT_Y, 520, CONTENT_H);
    ui_car_top(c, 280, CONTENT_Y + CONTENT_H / 2, 320, -1, -1);
    if (ok) {
        int fw = imap(f, 0, 100, 0, 180), rw = 180 - fw;
        cv_rrect(c, 280 - fw / 2, CONTENT_Y + 92, fw, 16, 8, COL_ACCENT2);
        cv_rrect(c, 280 - rw / 2, CONTENT_Y + CONTENT_H - 104, rw, 16, 8, COL_SPORT);
        fmt_s(b, sizeof b, "%d %%", f);
        txt_draw(c, F_BODYB, 470, CONTENT_Y + 84, b, COL_ACCENT2, AL_RIGHT);
        fmt_s(b, sizeof b, "%d %%", 100 - f);
        txt_draw(c, F_BODYB, 470, CONTENT_Y + CONTENT_H - 112, b, COL_SPORT, AL_RIGHT);
    } else txt_draw(c, F_SMALL, 280, CONTENT_Y + 16, "Momentverteilung: keine Daten", COL_DIM, AL_CENTER);
    for (i = 0; i < 2; i++) {
        int y = CONTENT_Y + 10 + i * 96;
        cv_rrect(c, 570, y, 690, 84, 14, i == g_sel ? COL_PANEL2 : COL_PANEL);
        if (i == g_sel) cv_rframe(c, 570, y, 690, 84, 14, 2, COL_FAINT);
        txt_draw_vc(c, F_TITLE, 600, y, 84, btn[i], COL_FAINT, AL_LEFT);
        ui_badge(c, 1110, y + 28, "gesperrt", COL_BAD);
    }
    ui_panel(c, 570, CONTENT_Y + 206, 690, 194);
    txt_draw(c, F_BODYB, 596, CONTENT_Y + 224, "Warum gesperrt?", COL_WARN, AL_LEFT);
    txt_draw(c, F_BODY, 596, CONTENT_Y + 264, "Umschalten ist ein Steuerbefehl ans Fahrzeug.", COL_DIM, AL_LEFT);
    txt_draw(c, F_BODY, 596, CONTENT_Y + 298, "Nur mit deiner Einzelfreigabe, im Stand.", COL_DIM, AL_LEFT);
    txt_draw(c, F_BODY, 596, CONTENT_Y + 332, "Ob dieser F11 xDrive hat: unbekannt.", COL_DIM, AL_LEFT);
    if (g_info) {
        static const char *const okb[1] = {"OK"};
        ui_dialog(c, "Nicht verfügbar", "In dieser Version wird kein Befehl gesendet.", okb, 1, 0);
    }
}

static void x_icon(canvas *c, int x, int y, int s) {
    cv_rrect(c, x + s * 36 / 100, y + s / 10, s * 28 / 100, s * 8 / 10, s / 10, 0x3b4756);
    cv_rrect(c, x + s * 18 / 100, y + s * 22 / 100, s * 64 / 100, s / 12, 4, COL_ACCENT2);
    cv_rrect(c, x + s * 18 / 100, y + s * 70 / 100, s * 64 / 100, s / 12, 4, COL_SPORT);
    cv_rect(c, x + s * 48 / 100, y + s * 26 / 100, s / 25 + 1, s * 46 / 100, 0x8a96a3);
}

const app_def g_app_xdrive = {"xdrive", "xDrive", XD_VERSION,
                              "Momentverteilung vorne/hinten. Umschalten gesperrt (braucht Freigabe).",
                              APP_ALPHA | APP_LOCKED | APP_NEEDS_DATA, x_open, x_input, 0, x_draw, 0, 0, x_icon};
