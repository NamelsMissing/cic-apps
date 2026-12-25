/* doom.c: Menue-Eintrag "Doom". Das Spiel selbst ist ein eigenes Programm (apps/doom/port,
 * Engine doomgeneric GPL-2.0, Spieldaten Freedoom BSD-3) und wird vom Stick-Skript gestartet, nachdem das
 * Menue den Bildschirm freigegeben hat. NUR IM STAND. In der PC-Vorschau zeigt dieser Eintrag die Bedienung. */
#include "app.h"
#include "icons.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"

#define FD_VERSION "0.2.1"

static void d_open(void) {}

static int d_input(const ev *e) {
    if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static void d_draw(canvas *c) {
    const char *const keys[][2] = {
        {TR("Drehen", "Turn"), TR("umdrehen", "turn")}, {TR("Kippen vor / zurück", "Tilt forward / back"), TR("laufen", "walk")}, {TR("Kippen links / rechts", "Tilt left / right"), TR("seitwärts", "strafe")},
        {TR("Drücken", "Press"), TR("schießen", "fire")}, {TR("Lang drücken", "Hold"), TR("Tür / benutzen", "open / use")}, {TR("Knopf 3 s halten", "Hold 3 s"), TR("Spiel beenden", "quit game")},
    };
    int i;
    cv_fill(c, COL_BG);
    ui_header(c, "Doom", TR("nur im Stand", "parked only"));
    ui_panel(c, 20, CONTENT_Y, 520, CONTENT_H);
    cv_vgrad(c, 40, CONTENT_Y + 20, 480, 300, 0x3a0d08, 0x120403);
    txt_draw(c, F_HUGE, 280, CONTENT_Y + 60, "DOOM", 0xff5a2a, AL_CENTER);
    txt_draw(c, F_BODY, 280, CONTENT_Y + 210, TR("eigene WAD oder Freedoom", "own WAD or Freedoom"), 0xd9a08a, AL_CENTER);
    txt_draw(c, F_SMALL, 280, CONTENT_Y + 340, TR("Startet als eigenes Programm vom Stick.", "Starts as a separate program."), COL_DIM, AL_CENTER);
    ui_panel(c, 556, CONTENT_Y, 704, CONTENT_H);
    txt_draw(c, F_BODYB, 586, CONTENT_Y + 18, TR("Bedienung", "Controls"), COL_TEXT, AL_LEFT);
    for (i = 0; i < 6; i++) {
        txt_draw(c, F_BODY, 586, CONTENT_Y + 70 + i * 50, keys[i][0], COL_DIM, AL_LEFT);
        txt_draw(c, F_BODYB, 1230, CONTENT_Y + 70 + i * 50, keys[i][1], COL_TEXT, AL_RIGHT);
    }
}


const app_def g_app_doom = {"doom", "Doom", FD_VERSION,
    "Der Klassiker mit dem Drehknopf - eigene DOOM.WAD oder freie Freedoom-Daten, nur im Stand.",
    APP_PARKED | APP_EXTERNAL | APP_EXPERIMENTAL, d_open, d_input, 0, d_draw, 0, 0, icon_doom, 0,
    "The classic shooter on the controller."};
