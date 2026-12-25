/* snake_game.h: Spiellogik "Warnschlange" (ohne Bildschirm, testbar).
 * Ein Touring zieht Anhaenger: gruene Marken sammeln (+1 Anhaenger), Warnleuchten und Rand meiden,
 * Oel laesst kurz rutschen (Lenken wirkungslos). */
#ifndef SNAKE_GAME_H
#define SNAKE_GAME_H

#include "cic_types.h"

#define SG_W 40
#define SG_H 13
#define SG_MAX (SG_W * SG_H)
#define SG_WARN_MAX 24
#define SG_OIL_MAX 6

enum { SG_READY = 0, SG_RUN, SG_PAUSE, SG_OVER };
enum { SG_EV_NONE = 0, SG_EV_ATE, SG_EV_OIL, SG_EV_CRASH };
enum { DIR_UP = 0, DIR_RIGHT, DIR_DOWN, DIR_LEFT };

typedef struct { s16 x, y; } sg_pt;

typedef struct {
    sg_pt body[SG_MAX];
    int len, dir, next_dir, state, score, eaten, skid, step_ms, grow;
    sg_pt food;
    sg_pt warn[SG_WARN_MAX];
    int nwarn;
    sg_pt oil[SG_OIL_MAX];
    int noil;
    u32 rng;
} sg_game;

void sg_init(sg_game *g, u32 seed);
void sg_turn(sg_game *g, int d);     /* +1 rechts herum, -1 links herum (relativ) */
void sg_set_dir(sg_game *g, int dir); /* absolut (Kippen); keine Umkehr */
int sg_step(sg_game *g);             /* ein Feld weiter; SG_EV_* */
int sg_occupied(const sg_game *g, int x, int y); /* 1 Koerper, 2 Warnung, 3 Oel, 4 Marke */

#endif
