/* trip.c: Fahrterkennung und Dateiformat. */
#include "trip.h"
#include "fileio.h"
#include "fmt.h"

void trip_init(trip_state *s) {
    s->active = 0;
    s->have_prev = 0;
    s->quiet = 0;
    s->acc = 0;
    s->moving_ms = 0;
}

static void start(trip_state *s, u32 now, const trip_sample *in) {
    trip_rec *r = &s->cur;
    s->active = 1;
    s->t_start = now;
    s->acc = 0;
    s->moving_ms = 0;
    s->quiet = 0;
    r->y = in->time_ok ? in->y : 0;
    r->m = in->time_ok ? in->m : 0;
    r->d = in->time_ok ? in->d : 0;
    r->hh = in->time_ok ? in->hh : 0;
    r->mm = in->time_ok ? in->mm : 0;
    r->dur_s = r->dist_m = r->vavg = r->vmax = r->rpm_max = 0;
    r->cool_max = -1000;
    r->batt_min = 99999;
    r->batt_max = 0;
    r->has_pos = in->pos_ok;
    r->lat0 = r->lat1 = in->pos_ok ? in->lat : 0;
    r->lon0 = r->lon1 = in->pos_ok ? in->lon : 0;
}

static int close_trip(trip_state *s, u32 end, trip_rec *done) {
    trip_rec *r = &s->cur;
    s->active = 0;
    r->dur_s = (int)((end - s->t_start) / 1000);
    r->dist_m = (int)(s->acc / 36000u);
    r->vavg = s->moving_ms ? (int)(s->acc / s->moving_ms) : 0;
    if (r->cool_max == -1000) r->cool_max = 0;
    if (r->batt_min == 99999) r->batt_min = 0;
    if (r->dist_m < TRIP_MIN_M && r->dur_s < TRIP_MIN_S) return 0;
    *done = *r;
    return 1;
}

int trip_feed(trip_state *s, u32 now, const trip_sample *in, trip_rec *done) {
    int engine = in->rpm_ok && in->rpm > 400, moving = in->speed_ok && in->speed > 0;
    int any = in->rpm_ok || in->speed_ok;
    u32 dt = s->have_prev ? now - s->t_prev : 0;
    if (!s->active) {
        s->have_prev = 1;
        s->t_prev = now;
        s->vprev = in->speed_ok ? in->speed : 0;
        if (engine || moving) start(s, now, in);
        return 0;
    }
    if (in->speed_ok && dt < 5000) {
        s->acc += (unsigned long long)(u32)(s->vprev + in->speed) * dt / 2;
        if (in->speed > 0 || s->vprev > 0) s->moving_ms += dt;
    }
    if (in->speed_ok) s->vprev = in->speed;
    s->t_prev = now;
    if (in->speed_ok && in->speed > s->cur.vmax) s->cur.vmax = in->speed;
    if (in->rpm_ok && in->rpm > s->cur.rpm_max) s->cur.rpm_max = in->rpm;
    if (in->cool_ok && in->cool > s->cur.cool_max) s->cur.cool_max = in->cool;
    if (in->batt_ok && in->batt < s->cur.batt_min) s->cur.batt_min = in->batt;
    if (in->batt_ok && in->batt > s->cur.batt_max) s->cur.batt_max = in->batt;
    if (in->pos_ok) {
        if (!s->cur.has_pos) { s->cur.has_pos = 1; s->cur.lat0 = in->lat; s->cur.lon0 = in->lon; }
        s->cur.lat1 = in->lat;
        s->cur.lon1 = in->lon;
    }
    if (engine || moving) { s->quiet = 0; return 0; }
    if (!s->quiet) { s->quiet = 1; s->t_quiet = now; }
    if (now - s->t_quiet >= TRIP_END_MS || (!any && now - s->t_quiet >= TRIP_END_MS)) return close_trip(s, s->t_quiet, done);
    return 0;
}

int trip_finish(trip_state *s, u32 now, trip_rec *done) {
    if (!s->active) return 0;
    return close_trip(s, s->quiet ? s->t_quiet : now, done);
}

int trip_line(const trip_rec *r, char *buf, int n) {
    return fmt_s(buf, n, "%04d-%02d-%02d %02d:%02d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d\n", r->y, r->m, r->d, r->hh, r->mm,
                 r->dur_s, r->dist_m, r->vavg, r->vmax, r->rpm_max, r->cool_max, r->batt_min, r->batt_max, r->has_pos,
                 r->lat0, r->lon0, r->lat1, r->lon1);
}

int trip_parse(const char *line, trip_rec *r) {
    char f[24];
    int i, v[13];
    if (csv_field(line, ';', 0, f, sizeof f) < 16) return -1;
    r->y = str_atoi(f);
    r->m = str_atoi(f + 5);
    r->d = str_atoi(f + 8);
    r->hh = str_atoi(f + 11);
    r->mm = str_atoi(f + 14);
    for (i = 0; i < 13; i++) {
        if (csv_field(line, ';', i + 1, f, sizeof f) < 1) return -1;
        v[i] = str_atoi(f);
    }
    r->dur_s = v[0]; r->dist_m = v[1]; r->vavg = v[2]; r->vmax = v[3]; r->rpm_max = v[4]; r->cool_max = v[5];
    r->batt_min = v[6]; r->batt_max = v[7]; r->has_pos = v[8]; r->lat0 = v[9]; r->lon0 = v[10]; r->lat1 = v[11]; r->lon1 = v[12];
    return 0;
}
