/* test_base.c: Basis - Formatierung, UTF-8, Dateien/Einstellungen, Drehknopf-Ereignisse, Mathe,
 * Zeichnen (Grenzen), Fahrzeugdaten und Stand-Sperre, Shell (Leerlauf, Sperre, Rueckkehr). */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "font.h"
#include "gfx.h"
#include "imath.h"
#include "input.h"
#include "testlib.h"
#include "vdata.h"
#include "vdiag.h"
#include <stdlib.h>
#include <unistd.h>

static void t_fmt(void) {
    char b[64];
    fmt_s(b, sizeof b, "%d|%5d|%-4d|%04d|%x|%X|%s|%c|%%", -12, 42, 7, 9, 255, 0xab, "ok", 'Z');
    CHECK_STR(b, "-12|   42|7   |0009|ff|AB|ok|Z|%");
    fmt_fixed(b, sizeof b, 1234, 1); CHECK_STR(b, "123,4");
    fmt_fixed(b, sizeof b, -5, 2); CHECK_STR(b, "-0,05");
    fmt_fixed(b, sizeof b, 1789, 3); CHECK_STR(b, "1,789");
    fmt_fixed(b, sizeof b, 42, 0); CHECK_STR(b, "42");
    fmt_val(b, sizeof b, 0, 99, 1); CHECK_STR(b, "--");
    fmt_secs(b, sizeof b, 5940, 2); CHECK_STR(b, "5,94");
    fmt_secs(b, sizeof b, 61500, 1); CHECK_STR(b, "1:01,5");
    fmt_s(b, 6, "%s", "abcdefgh"); CHECK_STR(b, "abcde");
    CHECK_EQ(str_atoi("  -301x"), -301);
    CHECK(str_starts("app=x", "app="));
}

static void t_utf8(void) {
    const char *s = "Ä°x\xe2\x80\x93";
    CHECK_EQ(utf8_next(&s), 0xC4);
    CHECK_EQ(utf8_next(&s), 0xB0);
    CHECK_EQ(utf8_next(&s), 'x');
    CHECK_EQ(utf8_next(&s), '-');
    CHECK_EQ(utf8_next(&s), 0);
    CHECK(txt_width(F_BODY, "Übersicht") > txt_width(F_BODY, "Uber"));
    CHECK(txt_width(F_BODY, "Ø") > 0);
}

static void t_files(const char *dir) {
    char p[300], buf[256];
    kv k;
    path_join(p, sizeof p, dir, "t.ini");
    kv_clear(&k);
    kv_seti(&k, "a", 5);
    kv_set(&k, "name", "Wert mit = Zeichen");
    CHECK_EQ(kv_save(&k, p), 0);
    kv_clear(&k);
    CHECK_EQ(kv_load(&k, p), 0);
    CHECK_EQ(kv_geti(&k, "a", 0), 5);
    CHECK_STR(kv_get(&k, "name", ""), "Wert mit = Zeichen");
    CHECK_EQ(kv_geti(&k, "fehlt", -7), -7);
    path_join(p, sizeof p, dir, "a.csv");
    unlink(p);
    CHECK_EQ(file_append(p, "1;2\n", 4), 0);
    CHECK_EQ(file_append(p, "3;4\n", 4), 0);
    CHECK_EQ(file_read_all(p, buf, sizeof buf), 8);
    {
        char *cur = buf, *l, f[8];
        l = line_next(&cur);
        CHECK_STR(l, "1;2");
        csv_field(l, ';', 1, f, sizeof f);
        CHECK_STR(f, "2");
        l = line_next(&cur);
        CHECK_STR(l, "3;4");
        CHECK(line_next(&cur) == 0);
    }
    CHECK_EQ(file_read_all("/nonexistent/x", buf, sizeof buf), -1);
}

static void t_knob(void) {
    knob_dec k;
    ev e[4];
    int n;
    knob_reset(&k);
    CHECK_EQ(knob_decode(&k, 100, 1, 0, e, 4), 0); /* erste Probe: schon gedrueckt zaehlt nicht */
    CHECK_EQ(knob_decode(&k, 100, 0, 50, e, 4), 0); /* loslassen nach "schon gedrueckt": kein Druck */
    n = knob_decode(&k, 102, 0, 60, e, 4);
    CHECK_EQ(n, 1); CHECK_EQ(e[0].type, EV_TURN); CHECK_EQ(e[0].v, 2);
    n = knob_decode(&k, 0xffff, 0, 70, e, 4); /* Ueberlauf 102 -> 65535: grosser Sprung = Neuzaehlen */
    CHECK_EQ(n, 0);
    n = knob_decode(&k, 0x0001, 0, 80, e, 4); /* 65535 -> 1: +2 ueber den Ueberlauf */
    CHECK_EQ(n, 1); CHECK_EQ(e[0].v, 2);
    CHECK_EQ(knob_decode(&k, 1, 1, 100, e, 4), 0);
    n = knob_decode(&k, 1, 0, 200, e, 4); /* kurz */
    CHECK_EQ(n, 1); CHECK_EQ(e[0].type, EV_PRESS);
    CHECK_EQ(knob_decode(&k, 1, 1, 300, e, 4), 0);
    CHECK_EQ(knob_decode(&k, 1, 1, 900, e, 4), 0);
    n = knob_decode(&k, 1, 1, 1100, e, 4); /* 800 ms gehalten */
    CHECK_EQ(n, 1); CHECK_EQ(e[0].type, EV_BACK);
    CHECK_EQ(knob_decode(&k, 1, 1, 1500, e, 4), 0); /* nur einmal */
    CHECK_EQ(knob_decode(&k, 1, 0, 1600, e, 4), 0); /* loslassen nach lang: kein Druck */
}

static void t_math(void) {
    int x, y;
    CHECK_EQ(isin_d10(0), 0);
    CHECK_EQ(isin_d10(900), 16384);
    CHECK_EQ(icos_d10(1800), -16384);
    CHECK_NEAR(isin_d10(300), 8192, 2);
    CHECK_NEAR(isin_d10(-450), -11585, 3);
    CHECK_EQ(iangle_d10(0, -10), 0);
    CHECK_EQ(iangle_d10(10, 0), 900);
    CHECK_EQ(iangle_d10(0, 10), 1800);
    CHECK_EQ(iangle_d10(-10, 0), 2700);
    CHECK_NEAR(iangle_d10(10, -10), 450, 1);
    ipolar(100, 100, 50, 900, &x, &y);
    CHECK_EQ(x, 150); CHECK_EQ(y, 100);
    CHECK_EQ(isqrt32(1000000), 1000);
    CHECK_EQ(isqrt32(99), 9);
    CHECK_EQ(imap(5, 0, 10, 0, 100), 50);
    CHECK_EQ(imap(-5, 0, 10, 0, 100), 0);
    CHECK_EQ(imap(50, 0, 10, 0, 100), 100);
}

static void t_gfx(void) {
    static u32 buf[64 * 32];
    canvas c;
    int i, outside = 0;
    cv_init(&c, buf, 64, 32);
    cv_fill(&c, 0x000000);
    cv_rect(&c, -10, -10, 20, 20, 0xffffff);
    CHECK_EQ(buf[0], 0xffffff);
    CHECK_EQ(buf[9 * 64 + 9], 0xffffff);
    CHECK_EQ(buf[10 * 64 + 10], 0);
    cv_clip(&c, 30, 0, 10, 32);
    cv_disc(&c, 32, 16, 40, 0x00ff00);
    for (i = 0; i < 64 * 32; i++) if ((i % 64 < 30 || i % 64 >= 40) && buf[i] == 0x00ff00) outside++;
    CHECK_EQ(outside, 0);
    cv_unclip(&c);
    /* nichts darf ausserhalb des Puffers schreiben: grosse Formen am Rand */
    cv_arc(&c, 0, 0, 500, 400, 0, 3600, 0x123456);
    cv_line(&c, -100, -100, 200, 200, 9, 0xff0000);
    cv_tri(&c, -50, 0, 100, 50, 30, -40, 0x0000ff);
    txt_draw(&c, F_HUGE, -30, -20, "88:88", 0xffffff, AL_LEFT);
    CHECK(1);
    CHECK_EQ(rgb_mix(0x000000, 0xffffff, 128), 0x7f7f7f);
}

static void t_vdata(void) {
    int v;
    char b[16];
    vdata_init(VSRC_NONE, 0);
    vdata_update(100);
    CHECK_EQ(vdata_count_valid(), 0);
    CHECK(!vget(V_SPEED, &v));
    CHECK(!vdata_parked()); /* unbekannt = faehrt */
    CHECK_EQ(vfmt(V_SPEED, b, sizeof b), 0); CHECK_STR(b, "--");
    vdata_inject(V_SPEED, 0, 1, 1000); vdata_update(1000);
    CHECK(!vdata_parked());
    vdata_inject(V_SPEED, 0, 1, 2900); vdata_update(2900);
    CHECK(!vdata_parked());
    vdata_inject(V_SPEED, 0, 1, 3100); vdata_update(3100);
    CHECK(vdata_parked()); /* 2 s lang 0 */
    vdata_inject(V_SPEED, 30, 1, 3200); vdata_update(3200);
    CHECK(!vdata_parked());
    vdata_inject(V_SPEED, 0, 1, 3300); vdata_update(3300);
    CHECK(!vdata_parked());
    vdata_update(7000); /* Wert veraltet */
    CHECK(!vget(V_SPEED, &v));
    CHECK(!vdata_parked());
    vdata_confirm_parked(1);                       /* Tempo unbekannt: Bestaetigung zaehlt */
    CHECK(vdata_parked());
    CHECK_EQ(vdata_parked_how(), PARK_CONFIRMED);
    vdata_inject(V_SPEED, 120, 1, 7100); vdata_update(7100); /* faehrt: Bestaetigung weg */
    CHECK(!vdata_parked());
    vdata_update(12000);
    CHECK(!vdata_parked());                        /* und kommt nicht von selbst wieder */
    vdata_inject(V_BATT, 14120, 1, 7000);
    vfmt(V_BATT, b, sizeof b); CHECK_STR(b, "14,1");
    vdata_inject(V_BOOST, 1650, 1, 7000);
    vfmt(V_BOOST, b, sizeof b); CHECK_STR(b, "1,65");
    vdata_inject(V_GEAR, GEAR_P, 1, 7000);
    vfmt(V_GEAR, b, sizeof b); CHECK_STR(b, "P");
    vdata_init(VSRC_SIM, SIM_LAUNCH);
    vdata_update(1000);
    CHECK(vget(V_SPEED, &v)); CHECK_EQ(v, 0);
    vdata_update(10000);
    CHECK(vget(V_SPEED, &v)); CHECK(v > 900);
}

static void park(u32 t0) { /* Stand herstellen: Tempo 0 fuer 3 s */
    u32 t;
    for (t = t0; t <= t0 + 3000; t += 500) { vdata_inject(V_SPEED, 0, 1, t); vdata_update(t); }
}

static void t_vdiag(void) {
    vd_dtc d[VD_MAX_DTC];
    int n;
    vdata_init(VSRC_NONE, 0);
    vdiag_init(VDT_NONE);
    CHECK(!vdiag_available());
    CHECK_EQ(vd_read_dtcs(0x12, d, VD_MAX_DTC), VD_E_NOTRANSPORT);
    CHECK_EQ(vd_lmv_read(), VD_E_NOTRANSPORT);
    vdiag_init(VDT_SIM);
    CHECK_EQ(vd_read_dtcs(0x12, d, VD_MAX_DTC), 2);
    CHECK_EQ(d[0].code, 0x4A1B10);
    CHECK_EQ(vd_read_dtcs(0x7F, d, VD_MAX_DTC), VD_E_TIMEOUT);       /* kein Steuergeraet */
    /* Loeschen und xDrive-Aus nur im Stand (Fahrzustand unbekannt = faehrt) */
    CHECK_EQ(vd_clear_dtcs(0x12, 0x4A1B10), VD_E_MOVING);
    CHECK_EQ(vd_lmv_set(0), VD_E_MOVING);
    park(10000);
    CHECK(vdata_parked());
    CHECK_EQ(vd_clear_dtcs(0x12, 0x4A1B10), VD_OK);                    /* einzeln */
    n = vd_read_dtcs(0x12, d, VD_MAX_DTC);
    CHECK_EQ(n, 1);
    CHECK_EQ(d[0].code, 0x29CF00);
    CHECK_EQ(vd_clear_dtcs(0x12, 0x123456), VD_E_NEG);                 /* nicht vorhanden */
    CHECK_EQ(vdiag_last_nrc(), 0x31);
    CHECK_EQ(vd_clear_dtcs(0x12, VD_DTC_ALL), VD_OK);                  /* Steuergeraet */
    CHECK_EQ(vd_read_dtcs(0x12, d, VD_MAX_DTC), 0);
    CHECK_EQ(vd_clear_dtcs(0x12, 0x1000000), VD_E_ARG);
    /* xDrive: vorhanden, aus, Fehler 480684 im DSC, wieder an */
    CHECK_EQ(vd_lmv_read(), 1);
    CHECK_EQ(vd_lmv_set(0), VD_OK);
    CHECK_EQ(vd_lmv_read(), 0);
    n = vd_read_dtcs(VD_ADDR_DSC, d, VD_MAX_DTC);
    CHECK(n >= 1);
    CHECK_EQ(d[0].code, 0x480684);
    CHECK_STR(vd_dtc_text(VD_ADDR_DSC, 0x480684), "Notlaufregler aktiv oder LMV inaktiv");
    vdata_inject(V_SPEED, 500, 1, 14000); vdata_update(14000);         /* faehrt */
    CHECK_EQ(vd_lmv_set(1), VD_OK);                                    /* einschalten geht immer */
    CHECK_EQ(vd_lmv_read(), 1);
    /* Fahrzeug ohne xDrive */
    vdiag_sim_reset(0);
    CHECK_EQ(vd_lmv_read(), VD_E_NEG);
    CHECK_EQ(vdiag_last_nrc(), 0x31);
}

static void t_lang(void) {
    char b[32];
    g_lang = LANG_EN;
    fmt_fixed(b, sizeof b, 1234, 1); CHECK_STR(b, "123.4");
    CHECK_STR(vname(V_SPEED), "Speed");
    CHECK_STR(vunit(V_RPM), "rpm");
    CHECK_STR(TR("Ja", "Yes"), "Yes");
    CHECK_STR(vd_dtc_text(VD_ADDR_DSC, 0x480684), "Limp-home control active or LMV inactive");
    g_lang = LANG_DE;
    fmt_fixed(b, sizeof b, 1234, 1); CHECK_STR(b, "123,4");
    CHECK_STR(vname(V_SPEED), "Geschwindigkeit");
    CHECK_EQ(lang_parse("en"), LANG_EN); CHECK_EQ(lang_parse("de\r"), LANG_DE); CHECK_EQ(lang_parse("fr"), -1);
}

static void t_shell(void) {
    static u32 buf[CIC_W * CIC_H];
    canvas c;
    ev e;
    u32 t;
    const app_def *snake = app_find("snake");
    cv_init(&c, buf, CIC_W, CIC_H);
    vdata_init(VSRC_NONE, 0);
    shell_init(0, 0);
    CHECK(shell_current() == &g_launcher);
    CHECK(snake != 0);
    /* Spiel ohne Geschwindigkeit: gesperrt, Druecken fuehrt zurueck */
    shell_open(snake, 10);
    shell_tick(20);
    shell_draw(&c);
    CHECK(shell_current() == snake);
    e.type = EV_PRESS; e.v = 0;
    shell_event(&e, 30);
    CHECK(shell_current() == &g_launcher);
    /* Leerlauf beendet */
    for (t = 40; t < IDLE_MS + 1000 && !shell_exit(); t += 500) { vdata_update(t); shell_tick(t); }
    CHECK_EQ(shell_exit(), EXIT_IDLE);
    /* Langdruck im Menue fragt, "Ja" beendet */
    shell_init(0, 0);
    e.type = EV_BACK; shell_event(&e, 10);
    CHECK_EQ(shell_exit(), EXIT_NONE);
    e.type = EV_TURN; e.v = -1; shell_event(&e, 20); /* auf "Ja" */
    e.type = EV_PRESS; shell_event(&e, 30);
    CHECK_EQ(shell_exit(), EXIT_USER);
    /* alle Apps oeffnen, zeichnen, mit allen Ereignissen bedienen: kein Absturz */
    {
        int i, k;
        vdata_init(VSRC_SIM, SIM_PARKED);
        for (i = 0; i < g_napps; i++) {
            shell_init(g_apps[i], 0);
            for (k = 0; k < 400; k++) {
                u32 now = (u32)k * 50;
                vdata_update(now);
                shell_tick(now);
                if (k % 7 == 0) { e.type = EV_TURN; e.v = (k % 3) - 1; shell_event(&e, now); }
                if (k % 53 == 0) { e.type = EV_PRESS; e.v = 0; shell_event(&e, now); }
                if (k % 10 == 0) shell_draw(&c);
            }
        }
        CHECK(1);
    }
}

int main(void) {
    char tmpl[] = "/tmp/cicapps-test-XXXXXX";
    char *dir = mkdtemp(tmpl);
    CHECK(dir != 0);
    test_set_data_dir(dir);
    t_fmt();
    t_utf8();
    t_files(dir);
    t_knob();
    t_math();
    t_gfx();
    t_vdata();
    t_vdiag();
    t_lang();
    t_shell();
    TEST_DONE();
}
