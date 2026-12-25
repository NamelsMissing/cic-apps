/* logic.c: siehe logic.h */
#include "logic.h"

/* ---------------- Warmlauf ---------------- */
int warm_eta_s(const short *t, int n, int interval_s, int target10) {
    int k = n < 18 ? n : 18, i, first, last;
    long long sx = 0, sy = 0, sxx = 0, sxy = 0, den, slope_milli; /* Anstieg in 1/1000 (Grad x10) je Messung */
    if (n <= 0) return -1;
    if (t[n - 1] >= target10) return 0;
    if (k < 3 || interval_s <= 0) return -1;
    first = n - k;
    for (i = 0; i < k; i++) {
        long long x = i, y = t[first + i];
        sx += x; sy += y; sxx += x * x; sxy += x * y;
    }
    den = k * sxx - sx * sx;
    if (den <= 0) return -1;
    slope_milli = (k * sxy - sx * sy) * 1000 / den;
    if (slope_milli <= 50) return -1; /* steigt kaum: keine Prognose */
    last = t[n - 1];
    return (int)((long long)(target10 - last) * 1000 * interval_s / slope_milli);
}

/* ---------------- Leistungsmessung ---------------- */
int dyno_bin_rpm(int bin) { return 1000 + bin * 100; }

int dyno_power_w(int mass_kg, int cwa_milli, int v, int a) {
    long long pv = (long long)v;
    long long acc = (long long)mass_kg * a * pv / 1000000;                     /* m*a*v */
    long long aero = 6LL * cwa_milli * pv * pv / 1000000 * pv / 10000000;      /* 0,6*cwA*v^3 (rho 1,2) */
    long long roll = (long long)mass_kg * 981 * 12 * pv / 100000000;           /* m*g*0,012*v */
    long long p = acc + aero + roll;
    return p > 2000000000LL ? 2000000000 : (int)p;
}

void dyno_reset(dyno *d, int mass_kg, int cwa_milli) {
    int i;
    d->mass_kg = mass_kg;
    d->cwa_milli = cwa_milli;
    d->have = d->n = d->k = 0;
    for (i = 0; i < DYNO_BINS; i++) d->power_w[i] = 0;
    d->peak_w = d->peak_rpm = d->peak_nm = d->peak_nm_rpm = 0;
}

/* Zentrale Differenz ueber 4 Messpunkte (ca. 0,5 s): Beschleunigung ohne Zeitversatz, Rundung des Tempos
 * (0,1 km/h) wird ueber die lange Basis klein. Leistung zur mittleren Geschwindigkeit. */
void dyno_feed(dyno *d, u32 t, int speed10, int rpm) {
    int v = speed10 * 1000 / 36, i, a, vm, rm, p, bin, dt;
    if (d->k && t - d->ts[d->k - 1] < 150) return;
    if (d->k == 4) {
        for (i = 1; i < 4; i++) { d->ts[i - 1] = d->ts[i]; d->vs[i - 1] = d->vs[i]; d->rs[i - 1] = d->rs[i]; }
        d->k = 3;
    }
    d->ts[d->k] = t;
    d->vs[d->k] = v;
    d->rs[d->k] = rpm;
    d->k++;
    d->have = 1;
    if (d->k < 4) return;
    dt = (int)(d->ts[3] - d->ts[0]);
    if (dt <= 0) return;
    a = (d->vs[3] - d->vs[0]) * 1000 / dt;
    vm = (d->vs[1] + d->vs[2]) / 2;
    rm = (d->rs[1] + d->rs[2]) / 2;
    if (a <= 0 || rm < 1000 || rm >= dyno_bin_rpm(DYNO_BINS)) return;
    p = dyno_power_w(d->mass_kg, d->cwa_milli, vm, a);
    bin = (rm - 1000) / 100;
    if (p > d->power_w[bin]) d->power_w[bin] = p;
    d->n++;
    if (p > d->peak_w) { d->peak_w = p; d->peak_rpm = rm; }
    {
        int nm = (int)((long long)p * 95493 / 10000 / rm); /* P / (2*pi*n/60) */
        if (nm > d->peak_nm) { d->peak_nm = nm; d->peak_nm_rpm = rm; }
    }
}

/* ---------------- Service ---------------- */
int svc_due(const svc_item *it, int y, int m, int odo, int *months_left, int *km_left) {
    int st = SVC_OK, have = 0;
    *months_left = 9999;
    *km_left = 999999;
    if (!it->y) return SVC_UNKNOWN;
    if (it->iv_months > 0) {
        *months_left = (it->y * 12 + it->m - 1 + it->iv_months) - (y * 12 + m - 1);
        have = 1;
        if (*months_left < 0) st = SVC_DUE;
        else if (*months_left <= 2 && st < SVC_SOON) st = SVC_SOON;
    }
    if (it->iv_km > 0 && odo >= 0 && it->km >= 0) {
        *km_left = it->km + it->iv_km - odo;
        have = 1;
        if (*km_left < 0) st = SVC_DUE;
        else if (*km_left <= 2000 && st < SVC_SOON) st = SVC_SOON;
    }
    return have ? st : SVC_UNKNOWN;
}

/* ---------------- Eco-Trainer ---------------- */
void eco_reset(eco *e) {
    e->have = 0;
    e->total_ms = e->acc_bad_ms = e->brk_bad_ms = e->rpm_bad_ms = e->drive_ms = 0;
}

void eco_feed(eco *e, u32 t, int speed10, int rpm, int acc_mg, int diesel) {
    u32 dt;
    if (!e->have) { e->have = 1; e->t_prev = t; return; }
    dt = t - e->t_prev;
    e->t_prev = t;
    if (dt > 2000 || speed10 <= 50) return; /* Pausen und Rangieren zaehlen nicht */
    e->drive_ms += dt;
    if (acc_mg > 250) e->acc_bad_ms += dt;                        /* kraeftig beschleunigt */
    if (acc_mg < -300) e->brk_bad_ms += dt;                       /* stark gebremst */
    if (rpm > (diesel ? 2600 : 3200) && acc_mg > 50) e->rpm_bad_ms += dt; /* spaet geschaltet */
}

static int score_of(u32 bad, u32 total, int k) {
    long long s;
    if (!total) return -1;
    s = 100 - (long long)bad * 100 * k / total;
    return s < 0 ? 0 : (int)s;
}

void eco_scores(const eco *e, int *acc, int *brk, int *rpm, int *total) {
    *acc = score_of(e->acc_bad_ms, e->drive_ms, 6);
    *brk = score_of(e->brk_bad_ms, e->drive_ms, 10);
    *rpm = score_of(e->rpm_bad_ms, e->drive_ms, 4);
    *total = *acc < 0 ? -1 : (*acc + *brk + *rpm) / 3;
}

/* ---------------- Bloecke ---------------- */
/* 7 Steine, je 4 Drehungen, 4 Zellen als (x,y) in einem 4x4-Feld */
static const u8 k_shape[7][4][4][2] = {
    {{{0,1},{1,1},{2,1},{3,1}}, {{2,0},{2,1},{2,2},{2,3}}, {{0,2},{1,2},{2,2},{3,2}}, {{1,0},{1,1},{1,2},{1,3}}}, /* I */
    {{{1,0},{2,0},{1,1},{2,1}}, {{1,0},{2,0},{1,1},{2,1}}, {{1,0},{2,0},{1,1},{2,1}}, {{1,0},{2,0},{1,1},{2,1}}}, /* O */
    {{{1,0},{0,1},{1,1},{2,1}}, {{1,0},{1,1},{2,1},{1,2}}, {{0,1},{1,1},{2,1},{1,2}}, {{1,0},{0,1},{1,1},{1,2}}}, /* T */
    {{{1,0},{2,0},{0,1},{1,1}}, {{1,0},{1,1},{2,1},{2,2}}, {{1,1},{2,1},{0,2},{1,2}}, {{0,0},{0,1},{1,1},{1,2}}}, /* S */
    {{{0,0},{1,0},{1,1},{2,1}}, {{2,0},{1,1},{2,1},{1,2}}, {{0,1},{1,1},{1,2},{2,2}}, {{1,0},{0,1},{1,1},{0,2}}}, /* Z */
    {{{0,0},{0,1},{1,1},{2,1}}, {{1,0},{2,0},{1,1},{1,2}}, {{0,1},{1,1},{2,1},{2,2}}, {{1,0},{1,1},{0,2},{1,2}}}, /* J */
    {{{2,0},{0,1},{1,1},{2,1}}, {{1,0},{1,1},{1,2},{2,2}}, {{0,1},{1,1},{2,1},{0,2}}, {{0,0},{1,0},{1,1},{1,2}}}, /* L */
};

int bk_cell(const blocks *b, int piece, int rot, int i, int *cx, int *cy) {
    (void)b;
    *cx = k_shape[piece][rot & 3][i][0];
    *cy = k_shape[piece][rot & 3][i][1];
    return 1;
}

static int bk_rand(blocks *b) {
    b->rng = b->rng * 1103515245u + 12345u;
    return (int)((b->rng >> 16) % 7);
}

static int fits(const blocks *b, int piece, int rot, int x, int y) {
    int i;
    for (i = 0; i < 4; i++) {
        int cx = x + k_shape[piece][rot & 3][i][0], cy = y + k_shape[piece][rot & 3][i][1];
        if (cx < 0 || cx >= BK_W || cy >= BK_H) return 0;
        if (cy >= 0 && b->f[cy][cx]) return 0;
    }
    return 1;
}

static void spawn(blocks *b) {
    b->piece = b->next;
    b->next = bk_rand(b);
    b->rot = 0;
    b->x = 3;
    b->y = -1;
    if (!fits(b, b->piece, b->rot, b->x, b->y)) b->over = 1;
}

void bk_init(blocks *b, u32 seed) {
    int x, y;
    for (y = 0; y < BK_H; y++) for (x = 0; x < BK_W; x++) b->f[y][x] = 0;
    b->rng = seed ? seed : 1;
    b->score = b->lines = 0;
    b->level = 1;
    b->over = 0;
    b->next = bk_rand(b);
    spawn(b);
}

int bk_move(blocks *b, int dx) {
    if (b->over || !fits(b, b->piece, b->rot, b->x + dx, b->y)) return 0;
    b->x += dx;
    return 1;
}

int bk_rotate(blocks *b) {
    static const int kick[3] = {0, -1, 1};
    int r = (b->rot + 1) & 3, i;
    if (b->over) return 0;
    for (i = 0; i < 3; i++)
        if (fits(b, b->piece, r, b->x + kick[i], b->y)) { b->x += kick[i]; b->rot = r; return 1; }
    return 0;
}

static void lock_piece(blocks *b) {
    static const int pts[5] = {0, 100, 300, 500, 800};
    int i, y, cleared = 0;
    for (i = 0; i < 4; i++) {
        int cx = b->x + k_shape[b->piece][b->rot][i][0], cy = b->y + k_shape[b->piece][b->rot][i][1];
        if (cy < 0) { b->over = 1; return; }
        b->f[cy][cx] = (u8)(b->piece + 1);
    }
    for (y = BK_H - 1; y >= 0; y--) {
        int x, full = 1;
        for (x = 0; x < BK_W; x++) if (!b->f[y][x]) full = 0;
        if (!full) continue;
        {
            int yy;
            for (yy = y; yy > 0; yy--) for (x = 0; x < BK_W; x++) b->f[yy][x] = b->f[yy - 1][x];
            for (x = 0; x < BK_W; x++) b->f[0][x] = 0;
        }
        cleared++;
        y++; /* gleiche Zeile erneut pruefen */
    }
    b->lines += cleared;
    b->score += pts[cleared] * b->level;
    b->level = 1 + b->lines / 10;
    spawn(b);
}

int bk_step(blocks *b) {
    if (b->over) return -1;
    if (fits(b, b->piece, b->rot, b->x, b->y + 1)) { b->y++; return 1; }
    lock_piece(b);
    return b->over ? -1 : 0;
}

void bk_drop(blocks *b) {
    int n = 0;
    while (!b->over && fits(b, b->piece, b->rot, b->x, b->y + 1)) { b->y++; n++; }
    b->score += 2 * n;
    bk_step(b);
}

int bk_interval_ms(const blocks *b) {
    int t = 800 - (b->level - 1) * 60;
    return t < 100 ? 100 : t;
}
