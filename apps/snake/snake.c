/* snake.c: "Warnschlange" - Spiel fuer den Drehknopf, NUR IM STAND (Shell sperrt sonst).
 * Drehen: lenken (relativ), Kippen: Richtung, Druecken: Start/Pause, Langdruck: zurueck. Rekord auf dem Stick. */
#include "app.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "snake_game.h"
#include "ui.h"

#define SN_VERSION "0.1.0"
#define CELL 32
#define OY (CIC_H - SG_H * CELL)

static sg_game g_g;
static int g_best, g_new_best;
static u32 g_acc, g_last, g_have_last, g_flash_until, g_now;

static void cfg(char *p, int n) { path_join(p, n, host_data_dir(), "snake.ini"); }

static void n_open(void) {
    kv k;
    char p[256];
    cfg(p, sizeof p);
    kv_load(&k, p);
    g_best = kv_geti(&k, "best", 0);
    sg_init(&g_g, host_ms() * 2654435761u + 7u);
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

static int n_input(const ev *e) {
    if (e->type == EV_BACK) return 0;
    if (e->type == EV_PRESS) {
        if (g_g.state == SG_READY) g_g.state = SG_RUN;
        else if (g_g.state == SG_RUN) g_g.state = SG_PAUSE;
        else if (g_g.state == SG_PAUSE) g_g.state = SG_RUN;
        else { sg_init(&g_g, host_ms() * 2654435761u + 11u); g_g.state = SG_RUN; g_new_best = 0; }
    } else if (e->type == EV_TURN) sg_turn(&g_g, e->v);
    else if (e->type == EV_TILT) sg_set_dir(&g_g, e->v == TILT_UP ? DIR_UP : e->v == TILT_RIGHT ? DIR_RIGHT : e->v == TILT_DOWN ? DIR_DOWN : DIR_LEFT);
    return 1;
}

static void n_tick(u32 now) {
    g_now = now;
    if (!g_have_last) { g_have_last = 1; g_last = now; return; }
    if (g_g.state == SG_RUN) {
        g_acc += now - g_last;
        while (g_acc >= (u32)g_g.step_ms && g_g.state == SG_RUN) {
            int r;
            g_acc -= (u32)g_g.step_ms;
            r = sg_step(&g_g);
            if (r == SG_EV_CRASH) {
                g_flash_until = now + 600;
                if (g_g.score > g_best) { g_best = g_g.score; g_new_best = 1; save_best(); }
            }
        }
    } else g_acc = 0;
    g_last = now;
}

static void n_close(void) { if (g_g.score > g_best) { g_best = g_g.score; save_best(); } }

static void cell_xy(int gx, int gy, int *x, int *y) { *x = gx * CELL; *y = OY + gy * CELL; }

static void draw_car(canvas *c, int x, int y, int dir) {
    int horiz = dir == DIR_LEFT || dir == DIR_RIGHT;
    int w = horiz ? CELL - 2 : CELL - 8, h = horiz ? CELL - 8 : CELL - 2;
    int bx = x + (CELL - w) / 2, by = y + (CELL - h) / 2;
    cv_rrect(c, bx, by, w, h, 6, COL_ACCENT2);
    if (dir == DIR_RIGHT) cv_rect(c, bx + w - 11, by + 3, 5, h - 6, 0x0b1a2e);
    if (dir == DIR_LEFT) cv_rect(c, bx + 6, by + 3, 5, h - 6, 0x0b1a2e);
    if (dir == DIR_UP) cv_rect(c, bx + 3, by + 6, w - 6, 5, 0x0b1a2e);
    if (dir == DIR_DOWN) cv_rect(c, bx + 3, by + h - 11, w - 6, 5, 0x0b1a2e);
}

static void n_draw(canvas *c) {
    char b[48];
    int i, x, y;
    cv_fill(c, 0x0b0f0c);
    /* Kopfzeile: Punkte und Rekord */
    cv_rect(c, 0, 0, c->w, OY, COL_PANEL);
    txt_draw_vc(c, F_TITLE, 24, 0, OY, "Warnschlange", COL_TEXT, AL_LEFT);
    fmt_s(b, sizeof b, "Punkte %d", g_g.score);
    txt_draw_vc(c, F_BODYB, 760, 0, OY, b, COL_TEXT, AL_RIGHT);
    fmt_s(b, sizeof b, "Rekord %d", g_best);
    txt_draw_vc(c, F_BODY, 1000, 0, OY, b, COL_DIM, AL_RIGHT);
    fmt_s(b, sizeof b, "Anhänger %d", g_g.len - 1);
    txt_draw_vc(c, F_BODY, 1256, 0, OY, b, COL_DIM, AL_RIGHT);
    /* Strasse */
    for (y = 0; y < SG_H; y++)
        for (x = 0; x < SG_W; x++)
            if ((x + y) % 2 == 0) cv_rect(c, x * CELL, OY + y * CELL, CELL, CELL, 0x0f1410);
    for (i = 0; i < g_g.noil; i++) {
        cell_xy(g_g.oil[i].x, g_g.oil[i].y, &x, &y);
        cv_disc(c, x + CELL / 2, y + CELL / 2, CELL / 2 - 2, 0x1a1a24);
        cv_disc(c, x + CELL / 2 - 4, y + CELL / 2 - 4, 4, 0x4a3f6a);
    }
    for (i = 0; i < g_g.nwarn; i++) {
        cell_xy(g_g.warn[i].x, g_g.warn[i].y, &x, &y);
        cv_tri(c, x + CELL / 2, y + 3, x + 3, y + CELL - 4, x + CELL - 3, y + CELL - 4, (i % 2) ? COL_WARN : COL_BAD);
        cv_rect(c, x + CELL / 2 - 2, y + 11, 4, 10, 0x101010);
        cv_rect(c, x + CELL / 2 - 2, y + 23, 4, 4, 0x101010);
    }
    if (g_g.food.x >= 0) {
        cell_xy(g_g.food.x, g_g.food.y, &x, &y);
        cv_disc(c, x + CELL / 2, y + CELL / 2, CELL / 2 - 4, COL_OK);
        cv_line(c, x + 10, y + 16, x + 14, y + 21, 3, 0x0b2a14);
        cv_line(c, x + 14, y + 21, x + 23, y + 11, 3, 0x0b2a14);
    }
    for (i = g_g.len - 1; i >= 1; i--) {
        cell_xy(g_g.body[i].x, g_g.body[i].y, &x, &y);
        cv_rrect(c, x + 4, y + 4, CELL - 8, CELL - 8, 5, i % 2 ? 0x8a96a3 : 0x6b7785);
    }
    cell_xy(g_g.body[0].x, g_g.body[0].y, &x, &y);
    draw_car(c, x, y, g_g.dir);
    if (g_g.skid > 0) txt_draw(c, F_BODYB, c->w / 2, OY + 6, "Öl - rutscht!", COL_WARN, AL_CENTER);
    if (g_now < g_flash_until) cv_rect_a(c, 0, OY, c->w, c->h - OY, COL_BAD, 70);
    if (g_g.state != SG_RUN) {
        const char *t = g_g.state == SG_READY ? "Drücken: Start" : g_g.state == SG_PAUSE ? "Pause" : "Ende";
        cv_rrect_a(c, 340, 170, 600, 200, 20, 0x000000, 200);
        txt_draw(c, F_LARGE, 640, 196, t, COL_TEXT, AL_CENTER);
        if (g_g.state == SG_OVER) {
            fmt_s(b, sizeof b, g_new_best ? "Neuer Rekord: %d" : "Punkte: %d", g_g.score);
            txt_draw(c, F_BODY, 640, 270, b, g_new_best ? COL_OK : COL_DIM, AL_CENTER);
            txt_draw(c, F_BODY, 640, 310, "Drücken: neues Spiel", COL_DIM, AL_CENTER);
        } else txt_draw(c, F_BODY, 640, 290, "Drehen: lenken  ·  Lang drücken: zurück", COL_DIM, AL_CENTER);
    }
}

static void n_icon(canvas *c, int x, int y, int s) {
    int k = s / 6, i;
    for (i = 0; i < 3; i++) cv_rrect(c, x + s / 10 + i * (k + 4), y + s / 2, k, k, 4, 0x8a96a3);
    cv_rrect(c, x + s / 10 + 3 * (k + 4), y + s / 2 - 2, k + 10, k + 4, 6, COL_ACCENT2);
    cv_disc(c, x + s * 3 / 4, y + s / 4, s / 9, COL_OK);
    cv_tri(c, x + s / 4, y + s / 8, x + s / 8, y + s / 3, x + s * 3 / 8, y + s / 3, COL_WARN);
}

const app_def g_app_snake = {"snake", "Warnschlange", SN_VERSION,
                             "Touring mit Anhängern: Marken sammeln, Warnleuchten und Öl meiden.",
                             APP_PARKED, n_open, n_input, n_tick, n_draw, n_close, 0, n_icon};
