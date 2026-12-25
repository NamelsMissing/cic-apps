/* perf.c: Messlogik. Strecke per Trapezregel aus der Geschwindigkeit. */
#include "perf.h"
#include "fmt.h"

const perf_def k_perf[PERF_RUNS] = {
    {"0-50", PK_STAND, 0, 500},     {"0-100", PK_STAND, 0, 1000},  {"0-150", PK_STAND, 0, 1500},
    {"0-200", PK_STAND, 0, 2000},   {"80-120", PK_ROLL, 800, 1200}, {"100-200", PK_ROLL, 1000, 2000},
    {"1/8 Meile", PK_DIST, 0, 201}, {"1/4 Meile", PK_DIST, 0, 402}, {"100-0", PK_BRAKE, 1000, 0},
};

void perf_reset(perf *p) {
    int i;
    p->have = 0;
    p->v_prev = 0;
    p->vmax = 0;
    p->t_prev = 0;
    p->st_armed = p->st_running = 0;
    p->st_acc = 0;
    p->st_dist_prev = 0;
    p->br_state = 0;
    p->br_acc = 0;
    p->brake_dm = -1;
    p->finished = 0;
    p->trace_n = 0;
    for (i = 0; i < PERF_RUNS; i++) {
        p->st_done[i] = 0;
        p->roll_state[i] = 0;
        p->result_ms[i] = -1;
        p->trap_kmh10[i] = 0;
    }
}

/* Zeitpunkt, an dem die Groesse x (linear von x0 bei t0 bis x1 bei t1) den Wert target erreicht */
static u32 interp(u32 t0, int x0, u32 t1, int x1, int target) {
    if (x1 == x0) return t1;
    return t0 + (u32)((long long)(target - x0) * (long long)(t1 - t0) / (x1 - x0));
}

static void done(perf *p, int i, int ms) {
    p->result_ms[i] = ms < 0 ? 0 : ms;
    p->finished |= 1u << i;
}

void perf_feed(perf *p, int v, u32 t) {
    int i, vp = p->v_prev;
    u32 tp = p->t_prev, dt;
    if (v < 0) v = 0;
    p->finished = 0;
    if (!p->have) {
        p->have = 1;
        p->v_prev = v;
        p->t_prev = t;
        p->st_armed = v == 0;
        p->br_state = v >= k_perf[8].a ? 1 : 0;
        for (i = 0; i < PERF_RUNS; i++) if (k_perf[i].kind == PK_ROLL) p->roll_state[i] = v < k_perf[i].a ? 1 : 0;
        return;
    }
    if (t <= tp) return;
    dt = t - tp;

    /* stehender Start */
    if (v == 0) {
        if (!p->st_armed) for (i = 0; i < PERF_RUNS; i++) p->st_done[i] = 0;
        p->st_armed = 1;
        p->st_running = 0;
    } else if (p->st_armed && !p->st_running) {
        p->st_armed = 0;
        p->st_running = 1;
        p->st_t0 = tp; /* letzter Stillstand */
        p->st_acc = 0;
        p->st_dist_prev = 0;
        p->vmax = 0;
        p->trace_n = 0;
        p->trace_next = tp;
    }
    if (p->st_running) {
        u32 dist;
        p->st_acc += (unsigned long long)(u32)(vp + v) * dt / 2;
        dist = (u32)(p->st_acc / 3600u); /* dm */
        if (v > p->vmax) p->vmax = v;
        for (i = 0; i < PERF_RUNS; i++) {
            if (p->st_done[i]) continue;
            if (k_perf[i].kind == PK_STAND && vp < k_perf[i].b && v >= k_perf[i].b) {
                done(p, i, (int)(interp(tp, vp, t, v, k_perf[i].b) - p->st_t0));
                p->st_done[i] = 1;
            } else if (k_perf[i].kind == PK_DIST && dist >= (u32)k_perf[i].b * 10u) {
                done(p, i, (int)(interp(tp, (int)p->st_dist_prev, t, (int)dist, k_perf[i].b * 10) - p->st_t0));
                p->trap_kmh10[i] = v;
                p->st_done[i] = 1;
            }
        }
        p->st_dist_prev = dist;
        while (p->trace_n < PERF_TRACE && t >= p->trace_next) {
            p->trace[p->trace_n++] = (short)v;
            p->trace_next += 100;
        }
        if (v + 100 < p->vmax) p->st_running = 0; /* 10 km/h langsamer als Spitze: Lauf vorbei */
    }

    /* Durchzug */
    for (i = 0; i < PERF_RUNS; i++) {
        const perf_def *d = &k_perf[i];
        if (d->kind != PK_ROLL) continue;
        if (p->roll_state[i] == 0 && v < d->a) p->roll_state[i] = 1;
        else if (p->roll_state[i] == 1 && vp < d->a && v >= d->a) {
            p->roll_state[i] = 2;
            p->roll_t0[i] = interp(tp, vp, t, v, d->a);
            if (v >= d->b) { done(p, i, (int)(interp(tp, vp, t, v, d->b) - p->roll_t0[i])); p->roll_state[i] = 0; }
        } else if (p->roll_state[i] == 2) {
            if (v >= d->b) {
                done(p, i, (int)(interp(tp, vp, t, v, d->b) - p->roll_t0[i]));
                p->roll_state[i] = 0;
            } else if (v < d->a - 30) p->roll_state[i] = 1;
        }
    }

    /* Bremsen 100-0 */
    {
        const perf_def *d = &k_perf[8];
        if (p->br_state == 0 && v >= d->a) p->br_state = 1;
        else if (p->br_state == 1 && vp >= d->a && v < d->a) {
            p->br_state = 2;
            p->br_t0 = interp(tp, vp, t, v, d->a);
            p->br_acc = (unsigned long long)(u32)(d->a + v) * (t - p->br_t0) / 2;
        } else if (p->br_state == 2) {
            p->br_acc += (unsigned long long)(u32)(vp + v) * dt / 2;
            if (v == 0) {
                done(p, 8, (int)(interp(tp, vp, t, v, 0) - p->br_t0));
                p->brake_dm = (int)(p->br_acc / 3600u);
                p->br_state = 0;
            } else if (v > vp + 20) p->br_state = v >= d->a ? 1 : 0;
        }
    }
    p->v_prev = v;
    p->t_prev = t;
}

const char *perf_state(const perf *p, int have_speed) {
    if (!have_speed) return TR("Keine Geschwindigkeit", "No speed");
    if (p->st_running) return TR("Messung läuft", "Measuring");
    if (p->st_armed) return TR("Bereit - losfahren", "Ready - go");
    return TR("Zum Start anhalten", "Stop to start");
}
