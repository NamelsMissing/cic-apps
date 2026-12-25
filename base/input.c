/* input.c: Drehknopf-Rohwerte in Ereignisse. Kurzer Druck = beim Loslassen, Langdruck = Zurueck. */
#include "input.h"

void knob_reset(knob_dec *k) {
    k->have = 0;
    k->last_pos = 0;
    k->down = 0;
    k->long_sent = 0;
    k->down_ms = 0;
}

int knob_decode(knob_dec *k, int pos, int push, u32 now, ev *out, int max) {
    int n = 0;
    if (!k->have) {
        /* erste Probe legt nur den Ausgangspunkt fest; ein schon gedrueckter Knopf zaehlt nicht */
        k->have = 1;
        k->last_pos = pos & 0xffff;
        k->down = push ? 1 : 0;
        k->long_sent = push ? 1 : 0;
        k->down_ms = now;
        return 0;
    }
    {
        int d = (short)((pos - k->last_pos) & 0xffff);
        k->last_pos = pos & 0xffff;
        if (d && d <= KNOB_RESYNC && d >= -KNOB_RESYNC && n < max) {
            out[n].type = EV_TURN;
            out[n].v = d;
            n++;
        }
    }
    if (push && !k->down) {
        k->down = 1;
        k->down_ms = now;
        k->long_sent = 0;
    } else if (!push && k->down) {
        k->down = 0;
        if (!k->long_sent && n < max) { out[n].type = EV_PRESS; out[n].v = 0; n++; }
        k->long_sent = 0;
    } else if (push && k->down && !k->long_sent && now - k->down_ms >= LONGPRESS_MS && n < max) {
        k->long_sent = 1;
        out[n].type = EV_BACK;
        out[n].v = 0;
        n++;
    }
    return n;
}
