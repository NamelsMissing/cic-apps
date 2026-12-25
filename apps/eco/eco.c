/* eco.c: "Eco-Trainer" - bewertet die Fahrweise seit dem Start: Beschleunigen, Bremsen, Schaltdrehzahl.
 * Tipps zum schwaechsten Bereich. Druecken: neu beginnen, Langdruck: zurueck. Nur lesen. */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "logic.h"
#include "ui.h"
#include "vdata.h"

#define EC_VERSION "0.1.0"

static eco g_e;
static u32 g_next;

static void e_open(void) { eco_reset(&g_e); g_next = 0; }

static int e_input(const ev *ev_) {
    if (ev_->type == EV_PRESS) eco_reset(&g_e);
    else if (ev_->type == EV_BACK) return 0;
    return 1;
}

static void e_tick(u32 now) {
    int v, rpm, acc;
    if (now < g_next) return;
    g_next = now + 200;
    if (!vget(V_SPEED, &v) || !vget(V_RPM, &rpm)) return;
    if (!vget(V_ACC_LON, &acc)) acc = 0;
    eco_feed(&g_e, now, v, rpm, acc, 1);
}

static void ring_score(canvas *c, int cx, int cy, int r, int score, const char *label) {
    char b[8];
    u32 col = score < 0 ? COL_FAINT : score >= 80 ? COL_OK : score >= 55 ? COL_WARN : COL_BAD;
    cv_ring(c, cx, cy, r, r - r / 6, COL_PANEL2);
    if (score > 0) cv_arc(c, cx, cy, r, r - r / 6, 0, score * 36, col);
    fmt_s(b, sizeof b, score < 0 ? "--" : "%d", score);
    txt_draw(c, r > 100 ? F_HUGE : F_LARGE, cx, cy - txt_height(r > 100 ? F_HUGE : F_LARGE) / 2, b, score < 0 ? COL_FAINT : COL_TEXT, AL_CENTER);
    txt_draw(c, F_BODY, cx, cy + r + 10, label, COL_DIM, AL_CENTER);
}

static void e_draw(canvas *c) {
    int a, b, r, t;
    char hdr[32];
    const char *tip;
    eco_scores(&g_e, &a, &b, &r, &t);
    cv_fill(c, COL_BG);
    fmt_s(hdr, sizeof hdr, "%u min gewertet", g_e.drive_ms / 60000);
    ui_header(c, "Eco-Trainer", hdr);
    ring_score(c, 230, CONTENT_Y + 170, 140, t, "Gesamt");
    ring_score(c, 560, CONTENT_Y + 110, 70, a, "Beschleunigen");
    ring_score(c, 760, CONTENT_Y + 110, 70, b, "Bremsen");
    ring_score(c, 960, CONTENT_Y + 110, 70, r, "Drehzahl");
    if (t < 0) tip = "Wertung beginnt ab 5 km/h.";
    else if (a <= b && a <= r) tip = "Sanfter beschleunigen - das spart am meisten.";
    else if (b <= r) tip = "Früher vom Gas: rollen lassen statt spät bremsen.";
    else tip = "Früher hochschalten, Drehzahl niedrig halten.";
    ui_panel(c, 450, CONTENT_Y + 250, 810, 120);
    txt_draw(c, F_BODY, 476, CONTENT_Y + 264, "Tipp", COL_DIM, AL_LEFT);
    txt_draw_max(c, F_BODYB, 476, CONTENT_Y + 304, 760, tip, COL_TEXT, AL_LEFT);
    txt_draw(c, F_SMALL, 230, CIC_H - 30, "Drücken: neu beginnen", COL_FAINT, AL_CENTER);
}

static void e_icon(canvas *c, int x, int y, int s) {
    cv_disc(c, x + s / 2, y + s / 2, s * 38 / 100, 0x1d4d2b);
    cv_tri(c, x + s * 30 / 100, y + s * 70 / 100, x + s * 72 / 100, y + s * 26 / 100, x + s * 60 / 100, y + s * 66 / 100, COL_OK);
    cv_line(c, x + s * 32 / 100, y + s * 70 / 100, x + s * 50 / 100, y + s * 50 / 100, s / 26 + 1, 0x0b2a14);
}

const app_def g_app_eco = {"eco", "Eco-Trainer", EC_VERSION,
                           "Bewertet Beschleunigen, Bremsen und Schaltdrehzahl seit dem Start - mit Tipp.",
                           APP_NEEDS_DATA, e_open, e_input, e_tick, e_draw, 0, 0, e_icon};
