/* warmlauf.c: "Warm-Up" - Oel- und Kuehlmitteltemperatur nach dem Start, Verlauf, Prognose bis betriebswarm
 * und Drehzahlempfehlung. Nur lesen. Druecken: zurueck. */
#include "app.h"
#include "icons.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "logic.h"
#include "ui.h"
#include "vdata.h"

#define WL_VERSION "0.1.1"
#define SAMPLES 360 /* 60 min alle 10 s */
#define IV_S 10
#define OIL_T 900
#define COOL_T 800

static short g_oil[SAMPLES], g_cool[SAMPLES];
static int g_n;
static u32 g_t0, g_next;
static int g_started;

static void w_open(void) { g_n = 0; g_started = 0; }

static int w_input(const ev *e) { return !(e->type == EV_PRESS || e->type == EV_BACK); }

static void w_tick(u32 now) {
    int o, k;
    if (!g_started) { g_started = 1; g_t0 = now; g_next = now; }
    if (now < g_next) return;
    g_next = now + IV_S * 1000;
    if (!vget(V_OIL, &o) && !vget(V_COOLANT, &k)) return;
    if (g_n == SAMPLES) { int i; for (i = 1; i < SAMPLES; i++) { g_oil[i - 1] = g_oil[i]; g_cool[i - 1] = g_cool[i]; } g_n--; }
    g_oil[g_n] = (short)(vget(V_OIL, &o) ? o : -1000);
    g_cool[g_n] = (short)(vget(V_COOLANT, &k) ? k : -1000);
    g_n++;
}

static void temp_bar(canvas *c, int y, const char *label, int key, int target) {
    int v, ok = vget(key, &v), w = 560;
    char b[32];
    txt_draw(c, F_BODY, 50, y, label, COL_DIM, AL_LEFT);
    vfmt(key, b, sizeof b);
    txt_draw(c, F_LARGE, 610, y - 14, b, ok ? (v >= target ? COL_OK : COL_WARN) : COL_FAINT, AL_RIGHT);
    txt_draw(c, F_BODY, 620, y + 10, "°C", COL_DIM, AL_LEFT);
    ui_hbar(c, 50, y + 46, w, 18, ok ? v : 0, 1200, ok && v >= target ? COL_OK : COL_WARN);
    cv_rect(c, 50 + w * target / 1200, y + 40, 3, 30, COL_TEXT);
}

static void graph(canvas *c, int x, int y, int w, int h) {
    int i, j;
    cv_rrect(c, x, y, w, h, 12, COL_PANEL2);
    for (j = 1; j < 4; j++) cv_rect(c, x + 8, y + h - h * j / 4, w - 16, 1, COL_LINE);
    cv_rect(c, x + 8, y + h - 8 - imap(OIL_T, 0, 1200, 0, h - 16), w - 16, 1, 0x3a5a3a);
    for (j = 0; j < 2; j++) {
        const short *s = j ? g_cool : g_oil;
        for (i = 1; i < g_n; i++) {
            int x0, x1, y0, y1;
            if (s[i - 1] < -500 || s[i] < -500) continue;
            x0 = x + 10 + (i - 1) * (w - 20) / (60 > g_n ? 60 : g_n);
            x1 = x + 10 + i * (w - 20) / (60 > g_n ? 60 : g_n);
            y0 = y + h - 8 - imap(s[i - 1], 0, 1200, 0, h - 16);
            y1 = y + h - 8 - imap(s[i], 0, 1200, 0, h - 16);
            cv_line(c, x0, y0, x1, y1, 3, j ? COL_ACCENT2 : COL_WARN);
        }
    }
    txt_draw(c, F_SMALL, x + 16, y + 10, TR("Öl", "Oil"), COL_WARN, AL_LEFT);
    txt_draw(c, F_SMALL, x + 60, y + 10, TR("Kühlmittel", "Coolant"), COL_ACCENT2, AL_LEFT);
}

static void w_draw(canvas *c) {
    int o, ok = vget(V_OIL, &o), eta;
    u32 run = g_started ? (host_ms() - g_t0) / 1000 : 0;
    char b[64];
    const char *rec;
    u32 rc;
    cv_fill(c, COL_BG);
    fmt_s(b, sizeof b, TR("seit %u:%02u", "running %u:%02u"), run / 60, run % 60);
    ui_header(c, "Warm-Up", b);
    ui_panel(c, 20, CONTENT_Y, 660, CONTENT_H);
    temp_bar(c, CONTENT_Y + 24, TR("Motoröl", "Engine oil"), V_OIL, OIL_T);
    temp_bar(c, CONTENT_Y + 124, TR("Kühlmittel", "Coolant"), V_COOLANT, COOL_T);
    if (!ok) { rec = TR("Öltemperatur unbekannt", "Oil temperature unknown"); rc = COL_FAINT; }
    else if (o < 500) { rec = TR("Kalt: unter 2500 1/min", "Cold: below 2500 rpm"); rc = COL_BAD; }
    else if (o < OIL_T) { rec = TR("Fast warm: unter 3500 1/min", "Almost warm: below 3500 rpm"); rc = COL_WARN; }
    else { rec = TR("Betriebswarm", "Warm"); rc = COL_OK; }
    txt_draw(c, F_TITLE, 50, CONTENT_Y + 236, rec, rc, AL_LEFT);
    eta = warm_eta_s(g_oil, g_n, IV_S, OIL_T);
    if (eta > 0) fmt_s(b, sizeof b, TR("Prognose: noch etwa %d min bis %d °C Öl", "Estimate: about %d min to %d °C oil"), (eta + 59) / 60, OIL_T / 10);
    else if (eta == 0) str_cpy(b, TR("Zieltemperatur erreicht", "Target temperature reached"), sizeof b);
    else str_cpy(b, TR("Prognose nach etwa 1 min Fahrt", "Estimate after about 1 min of driving"), sizeof b);
    txt_draw(c, F_BODY, 50, CONTENT_Y + 290, b, COL_DIM, AL_LEFT);
    graph(c, 700, CONTENT_Y, 560, CONTENT_H);
}


const app_def g_app_warmlauf = {"warmlauf", "Warm-Up", WL_VERSION,
    "Öl- und Kühlmitteltemperatur nach dem Start, Prognose bis betriebswarm, Drehzahltipp.",
    APP_NEEDS_DATA, w_open, w_input, w_tick, w_draw, 0, 0, icon_warmup, 0,
    "Oil and coolant temperature after a cold start."};
