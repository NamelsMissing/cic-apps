/* logic.h: Rechenteile der Apps ohne Bildschirm (testbar in tests/test_apps.c). Alles Ganzzahl. */
#ifndef APP_LOGIC_H
#define APP_LOGIC_H

#include "cic_types.h"

/* ---- Warmlauf: Sekunden bis zur Zieltemperatur aus dem Anstieg der letzten Werte, -1 = unbekannt ---- */
int warm_eta_s(const short *temp10, int n, int interval_s, int target10);

/* ---- Leistungsmessung (Pruefstand-Schaetzung aus Tempo und Drehzahl) ---- */
#define DYNO_BINS 56 /* 1000..6500 1/min in 100er-Stufen */
typedef struct {
    int mass_kg, cwa_milli;   /* Masse mit Fahrer, cw*A in 1/1000 m^2 */
    int have, n;
    u32 ts[4];                /* letzte 4 Messpunkte (mind. 150 ms Abstand) */
    int vs[4], rs[4], k;      /* mm/s, 1/min */
    int power_w[DYNO_BINS];   /* Hoechstwert je Drehzahlstufe, 0 = keiner */
    int peak_w, peak_rpm, peak_nm, peak_nm_rpm;
} dyno;
void dyno_reset(dyno *d, int mass_kg, int cwa_milli);
void dyno_feed(dyno *d, u32 t_ms, int speed10, int rpm);
int dyno_bin_rpm(int bin);
/* physikalische Leistung in W zu Masse, Geschwindigkeit (mm/s) und Beschleunigung (mm/s^2) */
int dyno_power_w(int mass_kg, int cwa_milli, int v_mms, int a_mms2);

/* ---- Service: Faelligkeit ---- */
typedef struct { int y, m, km, iv_months, iv_km; } svc_item; /* y = 0: nie eingetragen */
enum { SVC_OK = 0, SVC_SOON, SVC_DUE, SVC_UNKNOWN };
/* months_left/km_left: noch uebrig (negativ = ueberfaellig); odo < 0 = Kilometerstand unbekannt */
int svc_due(const svc_item *it, int y, int m, int odo, int *months_left, int *km_left);

/* ---- Eco-Trainer: Wertung 0..100 je Bereich ---- */
typedef struct {
    u32 t_prev, total_ms, acc_bad_ms, brk_bad_ms, rpm_bad_ms, drive_ms;
    int have;
} eco;
void eco_reset(eco *e);
void eco_feed(eco *e, u32 t_ms, int speed10, int rpm, int acc_mg, int diesel);
void eco_scores(const eco *e, int *acc, int *brk, int *rpm, int *total);

/* ---- Bloecke (fallende Steine, 10 x 20) ---- */
#define BK_W 10
#define BK_H 20
typedef struct {
    u8 f[BK_H][BK_W];       /* 0 leer, 1..7 Farbe */
    int piece, rot, x, y, next;
    int score, lines, level, over;
    u32 rng;
} blocks;
void bk_init(blocks *b, u32 seed);
int bk_move(blocks *b, int dx);  /* 1 = bewegt */
int bk_rotate(blocks *b);        /* mit einfachem Wandstoss */
int bk_step(blocks *b);          /* Schwerkraft: 1 = gefallen, 0 = abgelegt (neuer Stein), -1 = Ende */
void bk_drop(blocks *b);         /* ganz nach unten */
int bk_cell(const blocks *b, int piece, int rot, int i, int *cx, int *cy); /* i = 0..3 */
int bk_interval_ms(const blocks *b);

#endif
