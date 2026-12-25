/* bilder.c: "Bilderrahmen" - zeigt GIF-Bilder vom Stick (CICAPPS/bilder) bildschirmfuellend.
 * Animationen laufen nur im Stand (sonst erstes Bild). Drehen: naechstes/voriges Bild, Druecken: Pause,
 * Langdruck: zurueck. Bilder kommen per Store-Seite auf den Stick ("Bilder hinzufügen"). */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "gif.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"
#include <stdlib.h>

#define BR_VERSION "0.1.0"
#define MAXPIC 64
#define MAXFILE (8 * 1024 * 1024)

static char g_names[MAXPIC][DIR_NAME];
static int g_n, g_cur, g_paused, g_err, g_anim;
static unsigned char *g_file;
static int g_len;
static gif_t g_g;
static u32 *g_canvas, g_next_frame, g_name_until, g_now;

static void unload(void) {
    free(g_file);
    free(g_canvas);
    g_file = 0;
    g_canvas = 0;
}

static void load(int i) {
    char p[300];
    int w, h, d;
    unload();
    g_err = 0;
    if (i < 0 || i >= g_n) return;
    path_join(p, sizeof p, host_path(HP_PICTURES), g_names[i]);
    g_file = file_load(p, MAXFILE, &g_len);
    if (!g_file || gif_size(g_file, g_len, &w, &h) != GIF_OK) { g_err = 1; return; }
    g_canvas = (u32 *)malloc((unsigned)(w * h) * sizeof(u32));
    if (!g_canvas || gif_open(&g_g, g_file, g_len, g_canvas) != GIF_OK || gif_next(&g_g, &d) != GIF_OK) { g_err = 1; return; }
    g_anim = 0;
    {   /* weiteres Einzelbild vorhanden? dann ist es eine Animation */
        int d2;
        gif_t probe = g_g;
        if (gif_next(&probe, &d2) == GIF_OK) g_anim = 1;
        gif_rewind(&g_g);
        gif_next(&g_g, &d);
    }
    g_next_frame = g_now + (u32)d;
    g_name_until = g_now + 2500;
}

static void b_open(void) {
    g_n = dir_list(host_path(HP_PICTURES), ".gif", g_names, MAXPIC);
    if (g_n < 0) g_n = 0;
    g_cur = 0;
    g_paused = 0;
    g_now = host_ms();
    load(0);
}

static void b_close(void) { unload(); }

static int b_input(const ev *e) {
    if (e->type == EV_TURN && g_n) { g_cur = (g_cur + (e->v > 0 ? 1 : g_n - 1)) % g_n; load(g_cur); }
    else if (e->type == EV_PRESS) g_paused ^= 1;
    else if (e->type == EV_BACK) return 0;
    return 1;
}

static void b_tick(u32 now) {
    int d;
    g_now = now;
    if (!g_canvas || g_err || !g_anim || g_paused || !vdata_parked() || now < g_next_frame) return;
    if (gif_next(&g_g, &d) != GIF_OK) { gif_rewind(&g_g); if (gif_next(&g_g, &d) != GIF_OK) { g_err = 1; return; } }
    g_next_frame = now + (u32)d;
}

static void b_draw(canvas *c) {
    char b[96];
    cv_fill(c, 0x000000);
    if (!g_n) {
        ui_header(c, "Bilderrahmen", 0);
        ui_center_msg(c, "Keine Bilder", "GIF-Dateien in CICAPPS/bilder auf dem Stick legen -", "am einfachsten über die Store-Seite.", COL_DIM);
        return;
    }
    if (g_err || !g_canvas) {
        ui_header(c, "Bilderrahmen", g_names[g_cur]);
        ui_center_msg(c, "Bild nicht lesbar", "Nur GIF bis 1280 x 1024 und 8 MB.", 0, COL_WARN);
        return;
    }
    {   /* einpassen (Seitenverhaeltnis bleibt), naechster Nachbar */
        int w = g_g.w, h = g_g.h, dw, dh, x0, y0, x, y;
        if ((long)w * c->h > (long)h * c->w) { dw = c->w; dh = h * c->w / w; } else { dh = c->h; dw = w * c->h / h; }
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        x0 = (c->w - dw) / 2;
        y0 = (c->h - dh) / 2;
        for (y = 0; y < dh; y++) {
            const u32 *src = g_canvas + (y * h / dh) * w;
            u32 *dst = c->px + (y0 + y) * c->stride + x0;
            for (x = 0; x < dw; x++) dst[x] = src[x * w / dw];
        }
    }
    if (g_now < g_name_until || g_paused) {
        fmt_s(b, sizeof b, "%s  ·  %d/%d%s", g_names[g_cur], g_cur + 1, g_n, g_paused ? "  ·  Pause" : "");
        cv_rrect_a(c, 20, c->h - 60, txt_width(F_BODY, b) + 40, 44, 14, 0x000000, 170);
        txt_draw_vc(c, F_BODY, 40, c->h - 60, 44, b, COL_TEXT, AL_LEFT);
    }
    if (g_anim && !vdata_parked()) {
        const char *t = "Animation nur im Stand";
        cv_rrect_a(c, c->w - 40 - txt_width(F_SMALL, t) - 24, 20, txt_width(F_SMALL, t) + 24, 36, 12, 0x000000, 170);
        txt_draw_vc(c, F_SMALL, c->w - 40 - txt_width(F_SMALL, t) - 12, 20, 36, t, COL_WARN, AL_LEFT);
    }
}

static void b_icon(canvas *c, int x, int y, int s) {
    cv_rrect(c, x + s / 10, y + s / 5, s * 8 / 10, s * 6 / 10, s / 14, 0xdfe6ee);
    cv_rect(c, x + s * 15 / 100, y + s * 26 / 100, s * 70 / 100, s * 48 / 100, 0x2a5ea8);
    cv_tri(c, x + s * 18 / 100, y + s * 72 / 100, x + s * 42 / 100, y + s * 42 / 100, x + s * 62 / 100, y + s * 72 / 100, 0x3f8f4e);
    cv_tri(c, x + s * 45 / 100, y + s * 72 / 100, x + s * 65 / 100, y + s * 50 / 100, x + s * 83 / 100, y + s * 72 / 100, 0x2f6f3e);
    cv_disc(c, x + s * 70 / 100, y + s * 37 / 100, s / 14, 0xf2d27a);
}

const app_def g_app_bilder = {"bilder", "Bilderrahmen", BR_VERSION,
                              "Zeigt eigene GIF-Bilder vom Stick bildschirmfüllend - Animationen nur im Stand.",
                              0, b_open, b_input, b_tick, b_draw, b_close, 0, b_icon};
