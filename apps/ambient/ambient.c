/* ambient.c: "Ambiente" - ruhiger dunkler Bildschirm mit grosser Uhr und vier Werten.
 * Drehen: Ansicht wechseln (Uhr / Leiste), Druecken: zurueck. Nur lesen. */
#include "app.h"
#include "icons.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"

#define AMB_VERSION "0.1.1"

static int g_style;

static const char *const k_wd_de[7] = {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"};
static const char *const k_wd_en[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
#define k_wd (g_lang == LANG_EN ? k_wd_en : k_wd_de)
static const char *const k_mon_de[12] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli",
                                      "August", "September", "Oktober", "November", "Dezember"};
static const char *const k_mon_en[12] = {"January", "February", "March", "April", "May", "June", "July",
                                      "August", "September", "October", "November", "December"};
#define k_mon (g_lang == LANG_EN ? k_mon_en : k_mon_de)
static const int k_keys[4] = {V_SPEED, V_RPM, V_COOLANT, V_OUTSIDE};
static const char *const k_lbl_de[4] = {"km/h", "1/min", "Kühlmittel °C", "Außen °C"};
static const char *const k_lbl_en[4] = {"km/h", "rpm", "Coolant °C", "Outside °C"};
#define k_lbl (g_lang == LANG_EN ? k_lbl_en : k_lbl_de)

static void a_open(void) { g_style = 0; }

static int a_input(const ev *e) {
    if (e->type == EV_TURN) g_style ^= 1;
    else if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static void a_draw(canvas *c) {
    wall_time t;
    char clk[16], date[48], v[24];
    int i, dx, dy;
    host_time(&t);
    cv_fill(c, 0x000000);
    /* kleiner Versatz je Minute gegen Einbrennen */
    dx = t.valid ? (t.min % 5) * 3 - 6 : 0;
    dy = t.valid ? (t.min % 3) * 3 - 3 : 0;
    if (t.valid) {
        fmt_s(clk, sizeof clk, "%02d:%02d", t.hour, t.min);
        fmt_s(date, sizeof date, TR("%s, %d. %s", "%s, %d %s"), k_wd[t.wday % 7], t.day, k_mon[(t.mon + 11) % 12]);
    } else {
        str_cpy(clk, "--:--", sizeof clk);
        date[0] = 0;
    }
    if (g_style == 0) {
        txt_draw(c, F_HUGE, c->w / 2 + dx, 40 + dy, clk, 0xe8edf2, AL_CENTER);
        txt_draw(c, F_BODY, c->w / 2 + dx, 196 + dy, date, 0x6b7785, AL_CENTER);
        for (i = 0; i < 4; i++) {
            int x = 160 + i * 320 + dx;
            vfmt(k_keys[i], v, sizeof v);
            txt_draw(c, F_LARGE, x, 290 + dy, v, 0xc9d1da, AL_CENTER);
            txt_draw(c, F_SMALL, x, 360 + dy, k_lbl[i], 0x5b6673, AL_CENTER);
        }
    } else {
        cv_rect(c, 0, 0, c->w, 56, 0x0d1117);
        txt_draw_vc(c, F_TITLE, 24, 0, 56, clk, 0xe8edf2, AL_LEFT);
        for (i = 0; i < 4; i++) {
            char line[40];
            vfmt(k_keys[i], v, sizeof v);
            fmt_s(line, sizeof line, "%s %s", v, k_lbl[i]);
            txt_draw_vc(c, F_BODY, 330 + i * 240, 0, 56, line, 0xaab4bf, AL_LEFT);
        }
        txt_draw(c, F_BODY, c->w / 2, c->h - 60 + dy, date, 0x3a434e, AL_CENTER);
    }
}


const app_def g_app_ambient = {"ambient", "Ambient", AMB_VERSION,
    "Dunkler Bildschirm mit großer Uhr, Tempo, Drehzahl und Temperaturen.",
    APP_NEEDS_DATA, a_open, a_input, 0, a_draw, 0, 0, icon_ambient, 0,
    "Calm dark screen with a large clock."};
