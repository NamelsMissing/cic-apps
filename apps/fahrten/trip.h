/* trip.h: Fahrterkennung (ohne Bildschirm, testbar). Eine Fahrt beginnt, sobald der Motor laeuft oder
 * das Fahrzeug rollt, und endet nach TRIP_END_MS ohne Motor und ohne Bewegung (oder ohne Daten). */
#ifndef TRIP_H
#define TRIP_H

#include "cic_types.h"

#define TRIP_END_MS 60000
#define TRIP_MIN_M 100
#define TRIP_MIN_S 60

typedef struct {
    int y, m, d, hh, mm;
    int dur_s, dist_m, vavg, vmax, rpm_max, cool_max, batt_min, batt_max; /* v: km/h x10, cool: C x10, batt: mV */
    int has_pos, lat0, lon0, lat1, lon1;
} trip_rec;

typedef struct {
    int speed_ok, speed, rpm_ok, rpm, cool_ok, cool, batt_ok, batt, pos_ok, lat, lon;
    int time_ok, y, m, d, hh, mm;
} trip_sample;

typedef struct {
    int active, have_prev;
    u32 t_start, t_prev, t_quiet, moving_ms;
    int quiet;
    unsigned long long acc; /* km/h x10 * ms */
    int vprev;
    trip_rec cur;
} trip_state;

void trip_init(trip_state *s);
/* 1 = eine Fahrt ist zu Ende und steht in done */
int trip_feed(trip_state *s, u32 now, const trip_sample *in, trip_rec *done);
/* Programmende: laufende Fahrt abschliessen. 1 = gespeichert werden soll done */
int trip_finish(trip_state *s, u32 now, trip_rec *done);
int trip_line(const trip_rec *r, char *buf, int n);
int trip_parse(const char *line, trip_rec *r);

#endif
