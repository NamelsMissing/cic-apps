/* bloecke.c: "Blöcke" - fallende Steine fuer den Drehknopf. NUR IM STAND.
 * Drehen: links/rechts, Druecken: drehen, Kippen nach unten: fallen lassen, Kippen nach oben: drehen,
 * Langdruck: zurueck (Spiel pausiert). Rekord auf dem Stick bzw. CIC. */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "logic.h"
#include "ui.h"

#define BK_VERSION "0.1.0"
#define CELL 21

static blocks g_b;
static int g_best, g_started, g_new_best;
static u32 g_acc, g_last, g_have_last;

static const u32 k_col[8] = {0x000000, 0x3fc5e8, 0xf2d24a, 0xa45ee8, 0x4fd36a, 0xe8504a, 0x4a7ee8, 0xf29a3a};

static void cfg(char *p, int n) { path_join(p, n, host_data_dir(), "bloecke.ini"); }

static void k_open(void) {
    kv k;
    char p[256];
    cfg(p, sizeof p);
    kv_load(&k, p);
    g_best = kv_geti(&k, "best", 0);
    bk_init(&g_b, host_ms() * 2654435761u + 3u);
    g_started = 0;
    g_have_last = 0;
    g_new_best = 0;
}

static void save_best(void) {
    kv k;
    char p[256];
    kv_clear(&k);
    kv_seti(&k, "best", g_best);
    cfg(p, sizeof p);
    kv_save(&k, p);
}

static void check_best(void) { if (g_b.score > g_best) { g_best = g_b.score; g_new_best = 1; save_best(); } }

static int k_input(const ev *e) {
    if (e->type == EV_BACK) { check_best(); return 0; }
    if (!g_started || g_b.over) {
        if (e->type == EV_PRESS) {
            if (g_b.over) { bk_init(&g_b, host_ms() * 2654435761u + 9u); g_new_best = 0; }
            g_started = 1;
        }
        return 1;
    }
    if (e->type == EV_TURN) bk_move(&g_b, e->v > 0 ? 1 : -1);
    else if (e->type == EV_PRESS) bk_rotate(&g_b);
    else if (e->type == EV_TILT && e->v == TILT_DOWN) { bk_drop(&g_b); if (g_b.over) check_best(); }
    else if (e->type == EV_TILT && e->v == TILT_UP) bk_rotate(&g_b);
    else if (e->type == EV_TILT) bk_move(&g_b, e->v == TILT_RIGHT ? 1 : -1);
    return 1;
}

static void k_tick(u32 now) {
    if (!g_have_last) { g_have_last = 1; g_last = now; return; }
    if (g_started && !g_b.over) {
        g_acc += now - g_last;
        while (g_acc >= (u32)bk_interval_ms(&g_b) && !g_b.over) {
            g_acc -= (u32)bk_interval_ms(&g_b);
            if (bk_step(&g_b) < 0) check_best();
        }
    } else g_acc = 0;
    g_last = now;
}

static void cell(canvas *c, int x, int y, u32 col) {
    cv_rrect(c, x + 1, y + 1, CELL - 2, CELL - 2, 4, col);
    cv_rect(c, x + 4, y + 3, CELL - 8, 3, rgb_mix(col, 0xffffff, 90));
}

static void k_draw(canvas *c) {
    int fx = (c->w - BK_W * CELL) / 2, fy = c->h - BK_H * CELL - 10, x, y, i;
    char b[32];
    cv_fill(c, 0x07090c);
    cv_rect(c, fx - 6, fy - 6, BK_W * CELL + 12, BK_H * CELL + 12, COL_PANEL2);
    cv_rect(c, fx, fy, BK_W * CELL, BK_H * CELL, 0x0c1016);
    for (y = 0; y < BK_H; y++)
        for (x = 0; x < BK_W; x++)
            if (g_b.f[y][x]) cell(c, fx + x * CELL, fy + y * CELL, k_col[g_b.f[y][x]]);
    if (!g_b.over)
        for (i = 0; i < 4; i++) {
            int cx, cy;
            bk_cell(&g_b, g_b.piece, g_b.rot, i, &cx, &cy);
            if (g_b.y + cy >= 0) cell(c, fx + (g_b.x + cx) * CELL, fy + (g_b.y + cy) * CELL, k_col[g_b.piece + 1]);
        }
    txt_draw(c, F_TITLE, 120, 30, "Blöcke", COL_TEXT, AL_LEFT);
    txt_draw(c, F_BODY, 120, 110, "Punkte", COL_DIM, AL_LEFT);
    fmt_s(b, sizeof b, "%d", g_b.score);
    txt_draw(c, F_LARGE, 120, 140, b, COL_TEXT, AL_LEFT);
    fmt_s(b, sizeof b, "Reihen %d  ·  Stufe %d", g_b.lines, g_b.level);
    txt_draw(c, F_BODY, 120, 220, b, COL_DIM, AL_LEFT);
    fmt_s(b, sizeof b, "Rekord %d", g_best);
    txt_draw(c, F_BODY, 120, 260, b, COL_DIM, AL_LEFT);
    txt_draw(c, F_BODY, 900, 110, "Nächster", COL_DIM, AL_LEFT);
    for (i = 0; i < 4; i++) {
        int cx, cy;
        bk_cell(&g_b, g_b.next, 0, i, &cx, &cy);
        cell(c, 900 + cx * CELL, 150 + cy * CELL, k_col[g_b.next + 1]);
    }
    txt_draw(c, F_SMALL, 900, 300, "Drehen: links/rechts", COL_FAINT, AL_LEFT);
    txt_draw(c, F_SMALL, 900, 326, "Drücken: drehen", COL_FAINT, AL_LEFT);
    txt_draw(c, F_SMALL, 900, 352, "Kippen unten: fallen lassen", COL_FAINT, AL_LEFT);
    txt_draw(c, F_SMALL, 900, 378, "Lang drücken: zurück", COL_FAINT, AL_LEFT);
    if (!g_started || g_b.over) {
        cv_rrect_a(c, fx - 40, 170, BK_W * CELL + 80, 150, 18, 0x000000, 210);
        txt_draw(c, F_TITLE, c->w / 2, 196, g_b.over ? "Ende" : "Drücken: Start", COL_TEXT, AL_CENTER);
        if (g_b.over) {
            fmt_s(b, sizeof b, g_new_best ? "Neuer Rekord: %d" : "Punkte: %d", g_b.score);
            txt_draw(c, F_BODY, c->w / 2, 250, b, g_new_best ? COL_OK : COL_DIM, AL_CENTER);
        }
    }
}

static void k_icon(canvas *c, int x, int y, int s) {
    int q = s / 5;
    cv_rrect(c, x + q, y + q, q - 2, q - 2, 3, k_col[3]);
    cv_rrect(c, x + 2 * q, y + q, q - 2, q - 2, 3, k_col[3]);
    cv_rrect(c, x + 3 * q, y + q, q - 2, q - 2, 3, k_col[3]);
    cv_rrect(c, x + 2 * q, y + 2 * q, q - 2, q - 2, 3, k_col[3]);
    cv_rrect(c, x + q, y + 3 * q, q - 2, q - 2, 3, k_col[1]);
    cv_rrect(c, x + 2 * q, y + 3 * q, q - 2, q - 2, 3, k_col[1]);
    cv_rrect(c, x + 3 * q, y + 3 * q, q - 2, q - 2, 3, k_col[1]);
    cv_rrect(c, x + 4 * q - 2, y + 3 * q, q - 2, q - 2, 3, k_col[1]);
}

const app_def g_app_bloecke = {"bloecke", "Blöcke", BK_VERSION,
                               "Fallende Steine mit dem Drehknopf: Reihen füllen, Rekord jagen - nur im Stand.",
                               APP_PARKED, k_open, k_input, k_tick, k_draw, 0, 0, k_icon};
