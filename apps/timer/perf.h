/* perf.h: Messlogik fuer Beschleunigung, Durchzug, Strecke und Bremsen - ohne Bildschirm, testbar.
 * Eingabe: Geschwindigkeit (km/h x10) mit Zeitstempel (ms). Uebergaenge werden linear interpoliert. */
#ifndef PERF_H
#define PERF_H

#include "cic_types.h"

enum { PK_STAND = 0, PK_ROLL, PK_DIST, PK_BRAKE };
typedef struct { const char *name; int kind, a, b; } perf_def; /* a,b: km/h x10 bzw. b = Meter */

#define PERF_RUNS 9
#define PERF_TRACE 400 /* 40 s in 100-ms-Schritten */
extern const perf_def k_perf[PERF_RUNS];

typedef struct {
    int have, v_prev, vmax;
    u32 t_prev;
    int st_armed, st_running;
    u32 st_t0, st_dist_prev;
    unsigned long long st_acc;
    int st_done[PERF_RUNS];
    int roll_state[PERF_RUNS];
    u32 roll_t0[PERF_RUNS];
    int br_state;
    u32 br_t0;
    unsigned long long br_acc;
    int result_ms[PERF_RUNS]; /* -1 = keins */
    int trap_kmh10[PERF_RUNS];
    int brake_dm;
    u32 finished;             /* Bits der Laeufe, die im letzten perf_feed fertig wurden */
    short trace[PERF_TRACE];
    int trace_n;
    u32 trace_next;
} perf;

void perf_reset(perf *p);
void perf_feed(perf *p, int v, u32 t);
/* Text fuer den Zustand */
const char *perf_state(const perf *p, int have_speed);

#endif
