/* freedoom.c: Menue-Eintrag "Freedoom". Das Spiel selbst ist ein eigenes Programm (apps/freedoom/port,
 * Engine doomgeneric GPL-2.0, Spieldaten Freedoom BSD-3) und wird vom Stick-Skript gestartet, nachdem das
 * Menue den Bildschirm freigegeben hat. NUR IM STAND. In der PC-Vorschau zeigt dieser Eintrag die Bedienung. */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"

#define FD_VERSION "0.1.0"

static void d_open(void) {}

static int d_input(const ev *e) {
    if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static void d_draw(canvas *c) {
    static const char *const keys[][2] = {
        {"Drehen", "umdrehen"}, {"Kippen vor / zurück", "laufen"}, {"Kippen links / rechts", "seitwärts"},
        {"Drücken", "schießen"}, {"Lang drücken", "Tür / benutzen"}, {"Knopf 3 s halten", "Spiel beenden"},
    };
    int i;
    cv_fill(c, COL_BG);
    ui_header(c, "Freedoom", "nur im Stand");
    ui_panel(c, 20, CONTENT_Y, 520, CONTENT_H);
    cv_vgrad(c, 40, CONTENT_Y + 20, 480, 300, 0x3a0d08, 0x120403);
    txt_draw(c, F_LARGE, 280, CONTENT_Y + 110, "FREEDOOM", 0xff5a2a, AL_CENTER);
    txt_draw(c, F_BODY, 280, CONTENT_Y + 186, "Phase 1", 0xd9a08a, AL_CENTER);
    txt_draw(c, F_SMALL, 280, CONTENT_Y + 340, "Startet als eigenes Programm vom Stick.", COL_DIM, AL_CENTER);
    ui_panel(c, 556, CONTENT_Y, 704, CONTENT_H);
    txt_draw(c, F_BODYB, 586, CONTENT_Y + 18, "Bedienung", COL_TEXT, AL_LEFT);
    for (i = 0; i < 6; i++) {
        txt_draw(c, F_BODY, 586, CONTENT_Y + 70 + i * 50, keys[i][0], COL_DIM, AL_LEFT);
        txt_draw(c, F_BODYB, 1230, CONTENT_Y + 70 + i * 50, keys[i][1], COL_TEXT, AL_RIGHT);
    }
}

static void d_icon(canvas *c, int x, int y, int s) {
    cv_rrect(c, x + s / 10, y + s / 10, s * 8 / 10, s * 8 / 10, s / 8, 0x3a0d08);
    cv_disc(c, x + s / 2, y + s * 45 / 100, s * 22 / 100, 0xff5a2a);
    cv_disc(c, x + s * 42 / 100, y + s * 40 / 100, s / 16, 0x1a0503);
    cv_disc(c, x + s * 58 / 100, y + s * 40 / 100, s / 16, 0x1a0503);
    cv_rect(c, x + s * 40 / 100, y + s * 56 / 100, s * 20 / 100, s / 20 + 1, 0x1a0503);
    cv_rect(c, x + s * 30 / 100, y + s * 74 / 100, s * 40 / 100, s / 14, 0xff5a2a);
}

const app_def g_app_freedoom = {"freedoom", "Freedoom", FD_VERSION,
                                "Freier Retro-Shooter (Freedoom, GPL-Engine) - mit dem Drehknopf, nur im Stand.",
                                APP_PARKED | APP_EXTERNAL | APP_EXPERIMENTAL, d_open, d_input, 0, d_draw, 0, 0, d_icon};
