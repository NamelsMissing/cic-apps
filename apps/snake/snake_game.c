/* snake_game.c: Spiellogik. Zufall ueber einfachen linearen Kongruenzgenerator (kein /dev/random auf dem CIC). */
#include "snake_game.h"

static u32 rnd(sg_game *g) {
    g->rng = g->rng * 1103515245u + 12345u;
    return (g->rng >> 8) & 0xffffff;
}

int sg_occupied(const sg_game *g, int x, int y) {
    int i;
    for (i = 0; i < g->len; i++) if (g->body[i].x == x && g->body[i].y == y) return 1;
    for (i = 0; i < g->nwarn; i++) if (g->warn[i].x == x && g->warn[i].y == y) return 2;
    for (i = 0; i < g->noil; i++) if (g->oil[i].x == x && g->oil[i].y == y) return 3;
    if (g->food.x == x && g->food.y == y) return 4;
    return 0;
}

/* freies Feld, mindestens min_d Felder (Manhattan) vom Kopf entfernt */
static sg_pt free_cell(sg_game *g, int min_d) {
    sg_pt p;
    int tries;
    for (tries = 0; tries < 2000; tries++) {
        int dx, dy;
        p.x = (s16)(rnd(g) % SG_W);
        p.y = (s16)(rnd(g) % SG_H);
        dx = p.x - g->body[0].x;
        dy = p.y - g->body[0].y;
        if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) < min_d) continue;
        if (!sg_occupied(g, p.x, p.y)) return p;
    }
    p.x = -1;
    p.y = -1;
    return p;
}

void sg_init(sg_game *g, u32 seed) {
    int i;
    g->rng = seed ? seed : 1;
    g->len = 3;
    g->dir = g->next_dir = DIR_RIGHT;
    for (i = 0; i < g->len; i++) { g->body[i].x = (s16)(SG_W / 4 - i); g->body[i].y = SG_H / 2; }
    g->state = SG_READY;
    g->score = g->eaten = g->skid = g->grow = 0;
    g->step_ms = 220;
    g->nwarn = g->noil = 0;
    g->food.x = g->food.y = -1;
    g->food = free_cell(g, 5);
}

void sg_turn(sg_game *g, int d) {
    int cand;
    if (g->skid > 0 || g->state != SG_RUN) return;
    cand = (g->next_dir + (d > 0 ? 1 : 3)) % 4;
    if ((cand + 2) % 4 == g->dir) return; /* nie direkt umkehren: zweiter schneller Dreh zaehlt nicht */
    g->next_dir = cand;
}

void sg_set_dir(sg_game *g, int dir) {
    if (g->skid > 0 || g->state != SG_RUN || dir < 0 || dir > 3) return;
    if ((dir + 2) % 4 == g->dir) return;
    g->next_dir = dir;
}

int sg_step(sg_game *g) {
    static const int dx[4] = {0, 1, 0, -1}, dy[4] = {-1, 0, 1, 0};
    sg_pt h;
    int i, hit, tail_moves;
    if (g->state != SG_RUN) return SG_EV_NONE;
    if (g->skid > 0) g->skid--;
    else g->dir = g->next_dir;
    g->next_dir = g->dir;
    h.x = (s16)(g->body[0].x + dx[g->dir]);
    h.y = (s16)(g->body[0].y + dy[g->dir]);
    if (h.x < 0 || h.y < 0 || h.x >= SG_W || h.y >= SG_H) { g->state = SG_OVER; return SG_EV_CRASH; }
    tail_moves = g->grow == 0;
    for (i = 0; i < g->len - (tail_moves ? 1 : 0); i++)
        if (g->body[i].x == h.x && g->body[i].y == h.y) { g->state = SG_OVER; return SG_EV_CRASH; }
    for (i = 0; i < g->nwarn; i++)
        if (g->warn[i].x == h.x && g->warn[i].y == h.y) { g->state = SG_OVER; return SG_EV_CRASH; }
    if (g->grow > 0) { g->grow--; if (g->len < SG_MAX) g->len++; }
    for (i = g->len - 1; i > 0; i--) g->body[i] = g->body[i - 1];
    g->body[0] = h;
    hit = SG_EV_NONE;
    for (i = 0; i < g->noil; i++)
        if (g->oil[i].x == h.x && g->oil[i].y == h.y) {
            g->oil[i] = g->oil[--g->noil];
            g->skid = 4;
            hit = SG_EV_OIL;
            break;
        }
    if (g->food.x == h.x && g->food.y == h.y) {
        g->grow++;
        g->eaten++;
        g->score += 10 + g->nwarn;
        if (g->step_ms > 90) g->step_ms -= 6;
        if (g->eaten % 3 == 0 && g->nwarn < SG_WARN_MAX) { sg_pt w = free_cell(g, 5); if (w.x >= 0) g->warn[g->nwarn++] = w; }
        if (g->eaten % 4 == 0) {
            sg_pt o = free_cell(g, 4);
            if (o.x >= 0) {
                if (g->noil == SG_OIL_MAX) { for (i = 1; i < g->noil; i++) g->oil[i - 1] = g->oil[i]; g->noil--; }
                g->oil[g->noil++] = o;
            }
        }
        g->food.x = g->food.y = -1;
        g->food = free_cell(g, 3);
        hit = SG_EV_ATE;
    }
    return hit;
}
