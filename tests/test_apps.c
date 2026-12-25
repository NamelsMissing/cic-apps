/* test_apps.c: App-Logik ohne Bildschirm - Beschleunigung, Tankbuch, Fahrtenbuch, Warnschlange. */
#include "../apps/fahrten/trip.h"
#include "../apps/snake/snake_game.h"
#include "../apps/tanken/fuel.h"
#include "../apps/timer/perf.h"
#include "fmt.h"
#include "testlib.h"

/* konstante Beschleunigung a (km/h je s), Abtastung dt ms: v = a * t */
static void t_perf_launch(void) {
    perf p;
    u32 t;
    int i;
    perf_reset(&p);
    for (t = 0; t <= 2000; t += 100) perf_feed(&p, 0, t); /* steht */
    for (t = 2100; t <= 40000; t += 100) perf_feed(&p, (int)((t - 2000) * 100 / 1000), t); /* 10 km/h/s */
    /* 0-100 km/h bei 10 km/h/s = 10,0 s (Start = letzter Stillstand) */
    CHECK_NEAR(p.result_ms[0], 5000, 2);
    CHECK_NEAR(p.result_ms[1], 10000, 2);
    CHECK_NEAR(p.result_ms[2], 15000, 2);
    CHECK_NEAR(p.result_ms[3], 20000, 2);
    CHECK_NEAR(p.result_ms[4], 4000, 2);  /* 80-120 */
    CHECK_NEAR(p.result_ms[5], 10000, 2); /* 100-200 */
    /* 1/4 Meile: s = a/2 t^2, a = 10/3.6 m/s^2 -> t = sqrt(2*402/2.7778) = 17,01 s */
    CHECK_NEAR(p.result_ms[7], 17013, 30);
    CHECK_NEAR(p.result_ms[6], 12031, 30); /* 1/8 Meile 201 m */
    CHECK_NEAR(p.trap_kmh10[7], 1700, 12);
    CHECK_EQ(p.result_ms[8], -1);
    /* Bremsen von 200 auf 0 mit 40 km/h je s: 100-0 dauert 2,5 s */
    for (i = 1; i <= 60; i++) perf_feed(&p, 2000 - i * 40 > 0 ? 2000 - i * 40 : 0, 40000 + (u32)i * 100);
    CHECK_NEAR(p.result_ms[8], 2500, 2);
    /* Bremsweg: v0 = 27,78 m/s, a = 11,11 m/s^2 -> 34,7 m */
    CHECK_NEAR(p.brake_dm, 347, 2);
    CHECK(p.trace_n > 100);
}

static void t_perf_abort(void) {
    perf p;
    u32 t;
    perf_reset(&p);
    for (t = 0; t <= 500; t += 100) perf_feed(&p, 0, t);
    for (t = 600; t <= 5000; t += 100) perf_feed(&p, (int)(t - 500) / 10, t); /* bis 45 km/h */
    for (t = 5100; t <= 8000; t += 100) perf_feed(&p, 300, t);               /* faellt auf 30: Lauf vorbei */
    CHECK(!p.st_running);
    CHECK(p.result_ms[0] < 0); /* 0-50 nie erreicht */
    for (t = 8100; t <= 9000; t += 100) perf_feed(&p, 600, t);
    CHECK(p.result_ms[0] < 0); /* ohne neuen Stillstand kein neuer Lauf */
}

static void t_fuel(void) {
    fuel_log l;
    fuel_stats s;
    char text[] = "2026-10-02;184210;6120;1749;1\n2026-10-21;185030;5842;1789;1\n"
                  "2026-11-28;186640;3000;1699;0\nkaputt\n2026-11-09;185870;6011;1719;1\n2026-12-03;186960;2788;1759;1\n";
    char out[512];
    fuel_entry e = {2026, 12, 20, 187390, 5320, 1789, 1};
    CHECK_EQ(fuel_parse(&l, text), 5);
    CHECK_EQ(l.e[2].odo, 185870); /* nach km sortiert */
    fuel_add(&l, &e);
    fuel_calc(&l, &s);
    /* Abschnitte: 820 km/58,42 l, 840/60,11, 1090/(30+27,88), 430/53,20 -> 3180 km, 229,61 l */
    CHECK_EQ(s.spans, 4);
    CHECK_EQ(s.km, 3180);
    CHECK_EQ(s.cons_x100, 722); /* 22961*100/3180 = 722,04 */
    CHECK_EQ(fuel_cost_ct(&e), 9517);
    CHECK_EQ(s.count, 6);
    CHECK(s.price_m > 1700 && s.price_m < 1800);
    CHECK(fuel_serialize(&l, out, sizeof out) > 0);
    CHECK(strstr(out, "2026-12-20;187390;5320;1789;1\n") != 0);
    fuel_del(&l, 0);
    CHECK_EQ(l.n, 5);
    fuel_clear(&l);
    fuel_calc(&l, &s);
    CHECK_EQ(s.cons_x100, -1);
    CHECK_EQ(s.price_m, -1);
}

static void t_trip(void) {
    trip_state s;
    trip_sample in;
    trip_rec r;
    u32 t;
    int ended = 0;
    char line[200];
    trip_rec back;
    memset(&in, 0, sizeof in);
    trip_init(&s);
    in.time_ok = 1; in.y = 2026; in.m = 12; in.d = 25; in.hh = 8; in.mm = 15;
    in.rpm_ok = in.speed_ok = in.cool_ok = in.batt_ok = 1;
    in.batt = 12400;
    for (t = 0; t < 5000; t += 200) CHECK_EQ(trip_feed(&s, t, &in, &r), 0); /* Motor aus, steht */
    CHECK(!s.active);
    in.rpm = 800;
    for (t = 5000; t < 10000; t += 200) trip_feed(&s, t, &in, &r);
    CHECK(s.active);
    in.speed = 720; in.rpm = 2000; in.cool = 900; in.batt = 14100; /* 72 km/h = 20 m/s */
    for (t = 10000; t <= 70000; t += 200) trip_feed(&s, t, &in, &r);
    in.speed = 0; in.rpm = 0;
    for (t = 70200; t < 200000 && !ended; t += 200) ended = trip_feed(&s, t, &in, &r);
    CHECK(ended);
    CHECK_NEAR(r.dist_m, 1200, 25); /* 60 s * 20 m/s */
    CHECK_EQ(r.vmax, 720);
    CHECK_NEAR(r.vavg, 720, 15);
    CHECK_EQ(r.batt_min, 12400);
    CHECK_EQ(r.batt_max, 14100);
    CHECK_NEAR(r.dur_s, 65, 1); /* Ende = Beginn der Ruhe */
    trip_line(&r, line, sizeof line);
    CHECK_EQ(trip_parse(line, &back), 0);
    CHECK_EQ(back.dist_m, r.dist_m);
    CHECK_EQ(back.hh, 8);
    /* zu kurze Fahrt wird verworfen */
    trip_init(&s);
    in.rpm = 900;
    trip_feed(&s, 0, &in, &r);
    in.rpm = 0;
    CHECK_EQ(trip_finish(&s, 20000, &r), 0);
}

static void t_snake(void) {
    sg_game g;
    int i, ev = 0;
    sg_init(&g, 12345);
    CHECK_EQ(g.len, 3);
    CHECK_EQ(g.state, SG_READY);
    CHECK_EQ(sg_step(&g), SG_EV_NONE); /* steht bis Start */
    g.state = SG_RUN;
    sg_turn(&g, 1); sg_turn(&g, 1); /* zweimal rechts = Umkehr: verboten, bleibt bei "unten" */
    CHECK_EQ(g.next_dir, DIR_DOWN);
    sg_set_dir(&g, DIR_LEFT); /* Umkehr zur Fahrtrichtung rechts: verboten */
    CHECK_EQ(g.next_dir, DIR_DOWN);
    /* Futter direkt vor den Kopf legen */
    sg_init(&g, 7);
    g.state = SG_RUN;
    g.food.x = (s16)(g.body[0].x + 1);
    g.food.y = g.body[0].y;
    CHECK_EQ(sg_step(&g), SG_EV_ATE);
    sg_step(&g);
    CHECK_EQ(g.len, 4);
    CHECK_EQ(g.score, 10);
    /* Oel: Lenken wirkungslos */
    sg_init(&g, 9);
    g.state = SG_RUN;
    g.noil = 1;
    g.oil[0].x = (s16)(g.body[0].x + 1);
    g.oil[0].y = g.body[0].y;
    g.food.x = 0; g.food.y = 0;
    CHECK_EQ(sg_step(&g), SG_EV_OIL);
    sg_turn(&g, 1);
    sg_step(&g);
    CHECK_EQ(g.dir, DIR_RIGHT);
    /* gegen den Rand */
    sg_init(&g, 3);
    g.state = SG_RUN;
    g.food.x = 0; g.food.y = 0;
    for (i = 0; i < SG_W + 2 && g.state == SG_RUN; i++) ev = sg_step(&g);
    CHECK_EQ(ev, SG_EV_CRASH);
    CHECK_EQ(g.state, SG_OVER);
    /* lange Laeufe ohne Absturz, Futter bleibt erreichbar */
    sg_init(&g, 99);
    g.state = SG_RUN;
    for (i = 0; i < 5000; i++) {
        if (g.state != SG_RUN) { sg_init(&g, (u32)i + 1); g.state = SG_RUN; }
        if (i % 5 == 0) sg_turn(&g, (i / 5) % 2 ? 1 : -1);
        sg_step(&g);
        CHECK(g.len >= 3 && g.len <= SG_MAX);
    }
}

int main(void) {
    t_perf_launch();
    t_perf_abort();
    t_fuel();
    t_trip();
    t_snake();
    TEST_DONE();
}
