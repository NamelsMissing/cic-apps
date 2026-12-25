/* input.h: Bedienereignisse. Alle Apps muessen allein mit Drehen, Druecken und Langdruck bedienbar sein;
 * Kippen und Zurueck-Taste sind Zugaben (auf dem CIC noch VERMUTUNG). */
#ifndef INPUT_H
#define INPUT_H

#include "cic_types.h"

enum { EV_NONE = 0, EV_TURN, EV_PRESS, EV_BACK, EV_TILT };
enum { TILT_UP = 1, TILT_DOWN, TILT_LEFT, TILT_RIGHT };

typedef struct { int type, v; } ev; /* EV_TURN: v = Rasten (+ rechts), EV_TILT: v = Richtung */

#define LONGPRESS_MS 800
#define KNOB_RESYNC 30 /* groessere Spruenge sind ein Neuzaehlen des Reglers, keine Drehung */

typedef struct {
    int have, last_pos, down, long_sent;
    u32 down_ms;
} knob_dec;

void knob_reset(knob_dec *k);
/* Rohwerte -> Ereignisse. pos: Zaehler des Drehknopfs (16 Bit, laeuft ueber), push: 1 = gedrueckt.
 * Regelmaessig aufrufen, auch ohne Aenderung (fuer Langdruck). Rueckgabe: Anzahl in out. */
int knob_decode(knob_dec *k, int pos, int push, u32 now, ev *out, int max);

#endif
