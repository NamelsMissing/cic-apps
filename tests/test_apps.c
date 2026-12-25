/* test_apps.c: App-Logik ohne Bildschirm - Beschleunigung, Tankbuch, Fahrtenbuch, Warnschlange. */
#include "../apps/fahrten/trip.h"
#include "../apps/snake/snake_game.h"
#include "../apps/tanken/fuel.h"
#include "../apps/timer/perf.h"
#include "../base/fileio.h"
#include "../base/gif.h"
#include "../base/pkg.h"
#include "logic.h"
#include "data/gif_expect.h"
#include "fmt.h"
#include "testlib.h"
#include <stdlib.h>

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

/* GIF: Erwartung aus Pillow (tests/data/gif_expect.h) */
static void t_gif(void) {
    static u32 canvas[64 * 48];
    gif_t g;
    int len, d, i, w, h;
    unsigned char *f = file_load("tests/data/gradient.gif", 1 << 20, &len);
    CHECK(f != 0);
    if (f) {
        CHECK_EQ(gif_size(f, len, &w, &h), GIF_OK);
        CHECK_EQ(w, 64); CHECK_EQ(h, 48);
        CHECK_EQ(gif_open(&g, f, len, canvas), GIF_OK);
        CHECK_EQ(gif_next(&g, &d), GIF_OK);          /* mit Zeilensprung */
        for (i = 0; i < ARRAY_N(k_grad_pts); i++) CHECK_EQ(canvas[k_grad_pts[i][1] * 64 + k_grad_pts[i][0]], (u32)k_grad_pts[i][2]);
        CHECK_EQ(gif_next(&g, &d), GIF_END);
        free(f);
    }
    f = file_load("tests/data/anim.gif", 1 << 20, &len);
    CHECK(f != 0);
    if (f) {
        static const int pts[5][2] = {{1, 1}, {5, 5}, {9, 9}, {0, 0}, {15, 15}};
        static const int delays[3] = {50, 120, 300};
        int fr, k;
        CHECK_EQ(gif_open(&g, f, len, canvas), GIF_OK);
        for (fr = 0; fr < 3; fr++) {
            CHECK_EQ(gif_next(&g, &d), GIF_OK);
            CHECK_EQ(d, delays[fr]);
            for (k = 0; k < 5; k++) CHECK_EQ(canvas[pts[k][1] * 16 + pts[k][0]], (u32)k_anim_pts[fr][k]);
        }
        CHECK_EQ(gif_next(&g, &d), GIF_END);
        gif_rewind(&g);
        CHECK_EQ(gif_next(&g, &d), GIF_OK);
        CHECK_EQ(canvas[1 * 16 + 1], (u32)k_anim_pts[0][0]);
        /* kaputte Daten: kein Absturz, Fehler */
        for (k = 20; k < len; k += 7) f[k] ^= 0x5A;
        if (gif_open(&g, f, len, canvas) == GIF_OK) { int n = 0; while (gif_next(&g, &d) == GIF_OK && n < 50) n++; }
        free(f);
    }
    CHECK_EQ(gif_size((const u8 *)"NOTAGIF......", 13, &w, &h), GIF_ERR);
}

static void t_dyno(void) {
    dyno d;
    int i, v = 15000, rpm;                 /* mm/s */
    u32 t = 0;
    /* konstante Radleistung 150 kW: v' = (P - Luft - Roll) / (m v), Gang mit 3,6 1/min je km/h */
    dyno_reset(&d, 1900, 680);
    for (i = 0; i < 400; i++) {
        long long acc = (long long)(150000 - dyno_power_w(1900, 680, v, 0)) * 1000000 / ((long long)1900 * v); /* mm/s^2 */
        rpm = v * 36 / 1000 * 36 / 10;      /* km/h x 36 */
        dyno_feed(&d, t, v * 36 / 1000, rpm);
        v += (int)(acc * 50 / 1000);
        t += 50;
        if (rpm > 6000) break;
    }
    CHECK_NEAR(d.peak_w, 150000, 6000);
    CHECK(d.peak_nm > 200);
    CHECK_NEAR(dyno_power_w(1900, 680, 27778, 0), 8745 + 6213, 60);    /* 100 km/h: Luft 8,7 + Rollen 6,2 kW */
    CHECK_EQ(dyno_bin_rpm(0), 1000);
}

static void t_warm(void) {
    short tt[40];
    int i;
    for (i = 0; i < 30; i++) tt[i] = (short)(200 + i * 20); /* +2 Grad je 10 s */
    CHECK_NEAR(warm_eta_s(tt, 30, 10, 900), (900 - 780) / 20 * 10, 2);
    CHECK_EQ(warm_eta_s(tt, 2, 10, 900), -1);
    for (i = 0; i < 30; i++) tt[i] = 500;
    CHECK_EQ(warm_eta_s(tt, 30, 10, 900), -1);              /* steigt nicht */
    tt[29] = 950;
    CHECK_EQ(warm_eta_s(tt, 30, 10, 900), 0);               /* erreicht */
}

static void t_service(void) {
    svc_item it = {2025, 6, 180000, 24, 30000};
    int ml, kl;
    CHECK_EQ(svc_due(&it, 2026, 12, 187000, &ml, &kl), SVC_OK);
    CHECK_EQ(ml, 6); CHECK_EQ(kl, 23000);
    CHECK_EQ(svc_due(&it, 2027, 5, 187000, &ml, &kl), SVC_SOON);
    CHECK_EQ(svc_due(&it, 2026, 12, 209000, &ml, &kl), SVC_SOON);
    CHECK_EQ(svc_due(&it, 2027, 7, 187000, &ml, &kl), SVC_DUE);
    CHECK_EQ(ml, -1);
    CHECK_EQ(svc_due(&it, 2026, 12, -1, &ml, &kl), SVC_OK);  /* km unbekannt: nur Zeit */
    it.y = 0;
    CHECK_EQ(svc_due(&it, 2026, 12, 187000, &ml, &kl), SVC_UNKNOWN);
}

static void t_eco(void) {
    eco e;
    int a, b, r, tot;
    u32 t;
    eco_reset(&e);
    for (t = 0; t <= 60000; t += 200) eco_feed(&e, t, 500, 1800, 80, 1); /* ruhig */
    eco_scores(&e, &a, &b, &r, &tot);
    CHECK_EQ(a, 100); CHECK_EQ(b, 100); CHECK_EQ(r, 100);
    for (t = 60200; t <= 70000; t += 200) eco_feed(&e, t, 800, 3500, 400, 1); /* kraeftig, hoch drehen */
    eco_scores(&e, &a, &b, &r, &tot);
    CHECK(a < 100 && r < 100 && b == 100);
    eco_reset(&e);
    eco_scores(&e, &a, &b, &r, &tot);
    CHECK_EQ(tot, -1);
}

static void t_blocks(void) {
    blocks b;
    int x, n = 0;
    bk_init(&b, 42);
    CHECK(!b.over);
    while (bk_move(&b, -1)) n++;
    CHECK(n <= 4);
    /* fast volle Reihe: eine Luecke, ein I-Stein senkrecht passt hinein */
    for (x = 0; x < BK_W - 1; x++) b.f[BK_H - 1][x] = 1;
    b.piece = 0; b.rot = 1; b.y = 0; b.x = BK_W - 1 - 2; /* I senkrecht: Zellen in Spalte x+2 */
    bk_drop(&b);
    CHECK_EQ(b.lines, 1);
    CHECK(b.score >= 100);
    for (x = 0; x < BK_W - 1; x++) CHECK_EQ(b.f[BK_H - 1][x], 0);
    /* volles Feld -> Ende */
    {
        int y, steps = 0;
        for (y = 0; y < BK_H; y++) for (x = 0; x < BK_W; x++) b.f[y][x] = (x == 0) ? 0 : 2;
        b.over = 0;
        while (bk_step(&b) >= 0 && steps++ < 100) {}
        CHECK(b.over);
    }
    CHECK(bk_interval_ms(&b) >= 100);
}

static void t_pkg(void) {
    static const char *const order[] = {"cockpit", "tanken", "fehler", "doom"};
    const char *stick = "stick=0.3.0\nhas=cockpit|0.1.1\napp=cockpit|0.1.1\napp=fehler|0.3.0\napp=doom|0.2.0\n";
    const char *inst = "core=0.2.0\napp=cockpit|0.1.0\napp=tanken|0.1.0\napp=fehler|0.3.0\napp=../x|1\n";
    pkg_state s;
    pkg_item *it;
    char req[512];
    pkg_result r;
    CHECK_EQ(ver_cmp("0.10.0", "0.9.3"), 1);
    CHECK_EQ(ver_cmp("1.0", "1.0.0"), 0);
    CHECK_EQ(ver_cmp("", "0.1"), -1);
    pkg_load(&s, stick, inst, order, 4);
    CHECK_EQ(s.n, 4);                                   /* "../x" verworfen */
    CHECK_STR(s.it[0].id, "cockpit");
    CHECK_EQ(pkg_find(&s, "cockpit")->status, PK_UPDATE);
    CHECK_EQ(pkg_find(&s, "tanken")->status, PK_INST_ONLY);
    CHECK_EQ(pkg_find(&s, "fehler")->status, PK_INSTALLED);
    CHECK_EQ(pkg_find(&s, "doom")->status, PK_STICK_ONLY);
    CHECK_EQ(pkg_request(&s, req, sizeof req), 0);      /* nichts gewaehlt */
    pkg_select_all(&s);
    CHECK_EQ(pkg_pending(&s), 2);
    CHECK(pkg_request(&s, req, sizeof req) > 0);
    CHECK(strstr(req, "core 0.3.0\n") == req);
    CHECK(strstr(req, "update cockpit 0.1.1\n") != 0);
    CHECK(strstr(req, "install doom 0.2.0\n") != 0);
    it = pkg_find(&s, "tanken");
    pkg_cycle(it);
    CHECK_EQ(it->action, PA_UNINSTALL);
    pkg_request(&s, req, sizeof req);
    CHECK(strstr(req, "uninstall tanken\n") != 0);
    it = pkg_find(&s, "cockpit");
    pkg_cycle(it); CHECK_EQ(it->action, PA_UNINSTALL);
    pkg_cycle(it); CHECK_EQ(it->action, PA_NONE);
    s.uninstall_all = 1;
    pkg_request(&s, req, sizeof req);
    CHECK_STR(req, "uninstall-all\n");
    pkg_parse_result("OK core 0.3.0\nERR install doom zu wenig Speicher\nOK install cockpit 0.1.1\n", &r);
    CHECK_EQ(r.ok, 2); CHECK_EQ(r.err, 1);
    CHECK_STR(r.first_err, "install doom zu wenig Speicher");
    CHECK(!pkg_valid_id("Cockpit")); CHECK(!pkg_valid_id("a/b")); CHECK(pkg_valid_id("schaltblitz"));
}

int main(void) {
    t_gif();
    t_dyno();
    t_warm();
    t_service();
    t_eco();
    t_blocks();
    t_pkg();
    t_perf_launch();
    t_perf_abort();
    t_fuel();
    t_trip();
    t_snake();
    TEST_DONE();
}
