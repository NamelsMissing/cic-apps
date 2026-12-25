/* icons.c: alle App-Symbole im gleichen Stil - gerundete Farbkachel mit Verlauf, weisses Motiv.
 * Koordinaten in Prozent der Symbolgroesse s. Gezeichnet wird ueberabgetastet (base/icon.c). */
#include "icons.h"
#include "imath.h"

#define P(v) ((v) * s / 100)
#define X(v) (x + P(v))
#define Y(v) (y + P(v))
#define W 0xffffff
#define SOFT(c) rgb_mix(c, W, 110) /* halbtransparentes Weiss auf der Kachel */

/* konvexes Vieleck als Faecher */
static void poly(canvas *c, const int *xy, int n, u32 col) {
    int i;
    for (i = 1; i + 1 < n; i++) cv_tri(c, xy[0], xy[1], xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3], col);
}

static void tile(canvas *c, int x, int y, int s, u32 top, u32 bot) { icon_tile(c, x, y, s, top, bot); }
/* Aussparung in Kachelfarbe: Kreis zeilenweise mit der Verlaufsfarbe der jeweiligen Zeile */
static void hole(canvas *c, int y, int s, int cx, int cy, int r, u32 top, u32 bot) {
    int j, x0 = c->cx0, y0 = c->cy0, x1 = c->cx1, y1 = c->cy1;
    for (j = cy - r - 1; j <= cy + r + 1; j++) {
        if (j < y0 || j >= y1) continue;
        c->cy0 = j;
        c->cy1 = j + 1;
        cv_disc(c, cx, cy, r, icon_tile_col(y, s, j, top, bot));
    }
    c->cx0 = x0; c->cy0 = y0; c->cx1 = x1; c->cy1 = y1;
}

/* Rundinstrument: Bogen, Fuellung bis a, Zeiger */
static void gauge(canvas *c, int cx, int cy, int r, int a, u32 bg, int thick) {
    int x1, y1;
    cv_arc(c, cx, cy, r, r - thick, 2250, 4950, SOFT(bg));
    cv_arc(c, cx, cy, r, r - thick, 2250, a, W);
    ipolar(cx, cy, r - thick - thick / 2, a, &x1, &y1);
    cv_line(c, cx, cy, x1, y1, thick * 2 / 3 + 1, W);
    cv_disc(c, cx, cy, thick, W);
}

void icon_cockpit(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x3b8cff, 0x0b46b0);
    gauge(c, X(50), Y(56), P(32), 3950, 0x2369e0, P(7));
    cv_rrect(c, X(38), Y(72), P(24), P(7), P(3), SOFT(0x0b46b0));
}

void icon_sport(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0xff5a4a, 0xa3120a);
    gauge(c, X(31), Y(54), P(19), 4300, 0xe03222, P(5));
    gauge(c, X(69), Y(54), P(19), 3500, 0xe03222, P(5));
}

void icon_timer(canvas *c, int x, int y, int s) {
    int x1, y1;
    tile(c, x, y, s, 0xffa630, 0xc45a00);
    cv_rrect(c, X(43), Y(13), P(14), P(9), P(3), W);
    cv_line(c, X(72), Y(26), X(77), Y(21), P(6), W);
    cv_ring(c, X(50), Y(56), P(30), P(24), W);
    cv_arc(c, X(50), Y(56), P(20), 0, 0, 1200, SOFT(0xe07a10));
    ipolar(X(50), Y(56), P(19), 1200, &x1, &y1);
    cv_line(c, X(50), Y(56), x1, y1, P(5), W);
    cv_disc(c, X(50), Y(56), P(5), W);
}

void icon_shiftlight(canvas *c, int x, int y, int s) {
    int i;
    tile(c, x, y, s, 0x8a5cff, 0x4318b8);
    for (i = 0; i < 5; i++) cv_disc(c, X(20 + i * 15), Y(42), P(6), i < 3 ? SOFT(0x6a3ee0) : W);
    cv_rrect(c, X(16), Y(60), P(68), P(9), P(4), W);
    cv_line(c, X(77), Y(22), X(81), Y(16), P(3), W);
    cv_line(c, X(85), Y(30), X(91), Y(28), P(3), W);
}

void icon_gmeter(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x1fc7c0, 0x067a75);
    cv_ring(c, X(50), Y(50), P(33), P(29), W);
    cv_ring(c, X(50), Y(50), P(17), P(14), SOFT(0x10a29c));
    cv_line(c, X(20), Y(50), X(80), Y(50), P(2), SOFT(0x10a29c));
    cv_line(c, X(50), Y(20), X(50), Y(80), P(2), SOFT(0x10a29c));
    cv_disc(c, X(63), Y(38), P(9), W);
}

void icon_dyno(canvas *c, int x, int y, int s) {
    static const short pts[] = {27, 70, 37, 63, 47, 52, 57, 41, 66, 34, 76, 36};
    int i;
    tile(c, x, y, s, 0xf0407a, 0x8e0c3c);
    cv_line(c, X(22), Y(20), X(22), Y(78), P(4), SOFT(0xc0285a));
    cv_line(c, X(22), Y(78), X(80), Y(78), P(4), SOFT(0xc0285a));
    for (i = 0; i + 3 < (int)(sizeof pts / sizeof pts[0]); i += 2)
        cv_line(c, X(pts[i]), Y(pts[i + 1]), X(pts[i + 2]), Y(pts[i + 3]), P(7), W);
}

void icon_ambient(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x3a4c8c, 0x121a3e);
    cv_disc(c, X(46), Y(52), P(26), W);
    hole(c, y, s, X(58), Y(42), P(23), 0x3a4c8c, 0x121a3e);
    cv_disc(c, X(74), Y(26), P(3), W);
    cv_disc(c, X(66), Y(72), P(2), W);
    cv_disc(c, X(82), Y(52), P(2), W);
}

void icon_miniview(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x6f8fb3, 0x2c4462);
    cv_rframe(c, X(14), Y(28), P(72), P(44), P(9), P(4), W);
    cv_rrect(c, X(22), Y(42), P(24), P(16), P(6), W);
    cv_rrect(c, X(52), Y(42), P(26), P(16), P(6), SOFT(0x4b6888));
}

void icon_warmup(canvas *c, int x, int y, int s) {
    int i;
    tile(c, x, y, s, 0xffb52e, 0xc76a00);
    cv_rrect(c, X(41), Y(12), P(18), P(56), P(9), W);
    cv_disc(c, X(50), Y(72), P(14), W);
    cv_rrect(c, X(47), Y(32), P(6), P(38), P(3), 0xe0480a);
    cv_disc(c, X(50), Y(72), P(8), 0xe0480a);
    for (i = 0; i < 3; i++) cv_line(c, X(64), Y(22 + i * 11), X(72), Y(22 + i * 11), P(3), W);
}

void icon_dpf(canvas *c, int x, int y, int s) {
    int i;
    tile(c, x, y, s, 0x7d8896, 0x353c46);
    cv_rrect(c, X(16), Y(38), P(68), P(34), P(9), W);
    for (i = 0; i < 5; i++) cv_rect(c, X(26 + i * 11), Y(44), P(3), P(22), 0x4a525e);
    cv_disc(c, X(30), Y(26), P(5), SOFT(0x5a6370));
    cv_disc(c, X(44), Y(19), P(4), SOFT(0x5a6370));
    cv_disc(c, X(58), Y(25), P(3), SOFT(0x5a6370));
}

void icon_faults(canvas *c, int x, int y, int s) {
    int tri[6];
    tile(c, x, y, s, 0xffd23a, 0xe08a00);
    tri[0] = X(50); tri[1] = Y(16); tri[2] = X(84); tri[3] = Y(78); tri[4] = X(16); tri[5] = Y(78);
    poly(c, tri, 3, 0x2a2108);
    cv_rrect(c, X(46), Y(36), P(8), P(24), P(4), 0xffc21a);
    cv_disc(c, X(50), Y(68), P(5), 0xffc21a);
}

void icon_service(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x34b37a, 0x0f6b40);
    cv_line(c, X(27), Y(74), X(57), Y(44), P(12), W);
    cv_ring(c, X(64), Y(36), P(19), P(8), W);
    hole(c, y, s, X(74), Y(26), P(9), 0x34b37a, 0x0f6b40);
    hole(c, y, s, X(27), Y(74), P(3), 0x34b37a, 0x0f6b40);
}

void icon_eco(canvas *c, int x, int y, int s) {
    int pt[2 * 14], i, n = 0;
    tile(c, x, y, s, 0x4cd964, 0x15813a);
    /* Blatt als Linse zwischen zwei Kreisboegen */
    for (i = 0; i <= 6; i++) { int px, py; ipolar(X(72), Y(72), P(46), 2700 + i * 150, &px, &py); pt[n++] = px; pt[n++] = py; }
    for (i = 0; i <= 6; i++) { int px, py; ipolar(X(28), Y(28), P(46), 900 + i * 150, &px, &py); pt[n++] = px; pt[n++] = py; }
    poly(c, pt, n / 2, W);
    cv_line(c, X(30), Y(70), X(64), Y(36), P(3), 0x23993f);
    cv_line(c, X(22), Y(80), X(32), Y(68), P(5), W);
}

void icon_sysinfo(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x5aa9ff, 0x1c58c4);
    cv_ring(c, X(50), Y(50), P(32), P(26), W);
    cv_disc(c, X(50), Y(34), P(5), W);
    cv_rrect(c, X(46), Y(44), P(8), P(26), P(3), W);
}

void icon_livedata(canvas *c, int x, int y, int s) {
    static const short pts[] = {16, 56, 30, 56, 38, 34, 50, 74, 60, 44, 68, 56, 84, 56};
    int i;
    tile(c, x, y, s, 0x2ec8ff, 0x0a6fa8);
    for (i = 0; i + 3 < (int)(sizeof pts / sizeof pts[0]); i += 2)
        cv_line(c, X(pts[i]), Y(pts[i + 1]), X(pts[i + 2]), Y(pts[i + 3]), P(6), W);
    cv_disc(c, X(84), Y(56), P(5), W);
}

void icon_fuel(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x36d07a, 0x0e7a40);
    cv_rrect(c, X(22), Y(20), P(34), P(58), P(6), W);
    cv_rrect(c, X(28), Y(27), P(22), P(15), P(3), 0x1a9a55);
    cv_line(c, X(56), Y(34), X(70), Y(44), P(5), W);
    cv_line(c, X(70), Y(44), X(70), Y(66), P(5), W);
    cv_disc(c, X(70), Y(68), P(4), W);
    cv_rrect(c, X(16), Y(76), P(46), P(6), P(3), W);
}

void icon_trips(canvas *c, int x, int y, int s) {
    int pin[6], i;
    tile(c, x, y, s, 0x9a6bff, 0x4a20c0);
    for (i = 0; i < 5; i++) cv_disc(c, X(26 + i * 8), Y(74 - i * 7 - (i * i) / 2), P(3), SOFT(0x7448e0));
    cv_ring(c, X(24), Y(76), P(6), P(3), W);
    cv_disc(c, X(66), Y(34), P(15), W);
    pin[0] = X(54); pin[1] = Y(40); pin[2] = X(78); pin[3] = Y(40); pin[4] = X(66); pin[5] = Y(62);
    poly(c, pin, 3, W);
    hole(c, y, s, X(66), Y(34), P(6), 0x9a6bff, 0x4a20c0);
}

void icon_photos(canvas *c, int x, int y, int s) {
    int m1[6], m2[6];
    tile(c, x, y, s, 0xff8a5c, 0xc23a5e);
    cv_rframe(c, X(16), Y(24), P(68), P(52), P(8), P(5), W);
    m1[0] = X(22); m1[1] = Y(70); m1[2] = X(42); m1[3] = Y(42); m1[4] = X(60); m1[5] = Y(70);
    m2[0] = X(46); m2[1] = Y(70); m2[2] = X(62); m2[3] = Y(52); m2[4] = X(78); m2[5] = Y(70);
    poly(c, m1, 3, W);
    poly(c, m2, 3, SOFT(0xe06060));
    cv_disc(c, X(66), Y(37), P(6), W);
}

void icon_snake(canvas *c, int x, int y, int s) {
    static const short seg[][2] = {{20, 66}, {34, 66}, {48, 66}, {48, 52}, {48, 38}, {62, 38}};
    int i;
    tile(c, x, y, s, 0x5ad18a, 0x13703f);
    for (i = 0; i < 5; i++) cv_rrect(c, X(seg[i][0]), Y(seg[i][1]), P(13), P(13), P(4), SOFT(0x2f9a5e));
    cv_rrect(c, X(seg[5][0]), Y(seg[5][1]), P(16), P(13), P(5), W);
    cv_disc(c, X(72), Y(42), P(2), 0x13703f);
    cv_disc(c, X(80), Y(70), P(6), W);
}

void icon_blocks(canvas *c, int x, int y, int s) {
    int q = P(15), g = P(2), i;
    static const short t[4][2] = {{0, 0}, {1, 0}, {2, 0}, {1, 1}};
    static const short l[4][2] = {{0, 0}, {0, 1}, {1, 1}, {2, 1}};
    tile(c, x, y, s, 0x4aa8ff, 0x2a3fd0);
    for (i = 0; i < 4; i++) cv_rrect(c, X(26) + t[i][0] * q, Y(22) + t[i][1] * q, q - g, q - g, P(3), W);
    for (i = 0; i < 4; i++) cv_rrect(c, X(26) + l[i][0] * q, Y(52) + l[i][1] * q, q - g, q - g, P(3), SOFT(0x3a70e8));
}

void icon_doom(canvas *c, int x, int y, int s) {
    int h1[6], h2[6];
    tile(c, x, y, s, 0xd8361a, 0x5a0a04);
    h1[0] = X(30); h1[1] = Y(40); h1[2] = X(16); h1[3] = Y(14); h1[4] = X(40); h1[5] = Y(30);
    h2[0] = X(70); h2[1] = Y(40); h2[2] = X(60); h2[3] = Y(30); h2[4] = X(84); h2[5] = Y(14);
    poly(c, h1, 3, W);
    poly(c, h2, 3, W);
    cv_disc(c, X(50), Y(48), P(24), W);
    cv_rrect(c, X(36), Y(58), P(28), P(20), P(6), W);
    cv_disc(c, X(41), Y(46), P(7), 0x8a1408);
    cv_disc(c, X(59), Y(46), P(7), 0x8a1408);
    cv_rect(c, X(44), Y(66), P(3), P(10), 0x8a1408);
    cv_rect(c, X(53), Y(66), P(3), P(10), 0x8a1408);
}

void icon_xdrive(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x3c4a5e, 0x141b26);
    cv_rrect(c, X(20), Y(18), P(12), P(22), P(4), W);
    cv_rrect(c, X(68), Y(18), P(12), P(22), P(4), W);
    cv_rrect(c, X(20), Y(60), P(12), P(22), P(4), W);
    cv_rrect(c, X(68), Y(60), P(12), P(22), P(4), W);
    cv_line(c, X(32), Y(29), X(68), Y(29), P(5), 0x5aa9ff);
    cv_line(c, X(32), Y(71), X(68), Y(71), P(5), 0xff5a4a);
    cv_line(c, X(50), Y(29), X(50), Y(71), P(5), W);
    cv_disc(c, X(50), Y(50), P(8), W);
}

void icon_phone(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x2fb7a8, 0x0b4f58);
    cv_rrect(c, X(30), Y(13), P(40), P(74), P(8), W);
    cv_rrect(c, X(35), Y(22), P(30), P(52), P(3), 0x0b2f36);
    cv_line(c, X(41), Y(36), X(49), Y(43), P(5), W);
    cv_line(c, X(49), Y(43), X(41), Y(50), P(5), W);
    cv_line(c, X(51), Y(55), X(59), Y(55), P(5), W);
    cv_disc(c, X(50), Y(80), P(3), 0x0b4f58);
}

void icon_manage(canvas *c, int x, int y, int s) {
    int i;
    tile(c, x, y, s, 0x8b97a6, 0x3e4856);
    for (i = 0; i < 8; i++) { /* Zaehne als Trapeze */
        int q[8], a = i * 450;
        ipolar(X(46), Y(46), P(22), a - 160, &q[0], &q[1]);
        ipolar(X(46), Y(46), P(33), a - 110, &q[2], &q[3]);
        ipolar(X(46), Y(46), P(33), a + 110, &q[4], &q[5]);
        ipolar(X(46), Y(46), P(22), a + 160, &q[6], &q[7]);
        poly(c, q, 4, W);
    }
    cv_disc(c, X(46), Y(46), P(25), W);
    hole(c, y, s, X(46), Y(46), P(10), 0x8b97a6, 0x3e4856);
    cv_disc(c, X(74), Y(74), P(16), 0x34c759);
    cv_line(c, X(74), Y(64), X(74), Y(78), P(5), W);
    {
        int a[6];
        a[0] = X(65); a[1] = Y(73); a[2] = X(83); a[3] = Y(73); a[4] = X(74); a[5] = Y(84);
        poly(c, a, 3, W);
    }
}

void icon_close(canvas *c, int x, int y, int s) {
    tile(c, x, y, s, 0x5b6673, 0x262d36);
    cv_arc(c, X(50), Y(52), P(28), P(21), 400, 3200, W);
    cv_line(c, X(50), Y(18), X(50), Y(46), P(7), W);
}
