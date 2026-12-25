/* gfx.c: Grundformen. Kantenglaettung ueber Abstand in 1/16 Bildpunkt (nur Ganzzahlen). */
#include "gfx.h"
#include "imath.h"

void cv_init(canvas *c, u32 *buf, int w, int h) {
    c->px = buf;
    c->w = w;
    c->h = h;
    c->stride = w;
    cv_unclip(c);
}

void cv_clip(canvas *c, int x, int y, int w, int h) {
    c->cx0 = CLAMP(x, 0, c->w);
    c->cy0 = CLAMP(y, 0, c->h);
    c->cx1 = CLAMP(x + w, 0, c->w);
    c->cy1 = CLAMP(y + h, 0, c->h);
}

void cv_unclip(canvas *c) {
    c->cx0 = 0;
    c->cy0 = 0;
    c->cx1 = c->w;
    c->cy1 = c->h;
}

u32 rgb_mix(u32 a, u32 b, int t) {
    u32 ra = (a >> 16) & 255, ga = (a >> 8) & 255, ba = a & 255;
    u32 rb = (b >> 16) & 255, gb = (b >> 8) & 255, bb = b & 255;
    u32 it;
    if (t <= 0) return a;
    if (t >= 256) return b;
    it = 256 - (u32)t;
    return (((ra * it + rb * (u32)t) >> 8) << 16) | (((ga * it + gb * (u32)t) >> 8) << 8) | ((ba * it + bb * (u32)t) >> 8);
}

u32 rgb_dim(u32 c, int pct) { return rgb_mix(0, c, pct * 256 / 100); }

void cv_fill(canvas *c, u32 col) {
    int x, y;
    for (y = 0; y < c->h; y++) {
        u32 *p = c->px + y * c->stride;
        for (x = 0; x < c->w; x++) p[x] = col;
    }
}

void cv_px(canvas *c, int x, int y, u32 col, int alpha) {
    u32 *p;
    if (alpha <= 0 || x < c->cx0 || y < c->cy0 || x >= c->cx1 || y >= c->cy1) return;
    p = c->px + y * c->stride + x;
    if (alpha >= 255) *p = col;
    else *p = rgb_mix(*p, col, alpha + (alpha >> 7));
}

void cv_rect_a(canvas *c, int x, int y, int w, int h, u32 col, int alpha) {
    int x0 = IMAX(x, c->cx0), y0 = IMAX(y, c->cy0), x1 = IMIN(x + w, c->cx1), y1 = IMIN(y + h, c->cy1), i, j;
    int t = alpha + (alpha >> 7);
    if (x0 >= x1 || y0 >= y1 || alpha <= 0) return;
    for (j = y0; j < y1; j++) {
        u32 *p = c->px + j * c->stride;
        if (alpha >= 255) for (i = x0; i < x1; i++) p[i] = col;
        else for (i = x0; i < x1; i++) p[i] = rgb_mix(p[i], col, t);
    }
}

void cv_rect(canvas *c, int x, int y, int w, int h, u32 col) { cv_rect_a(c, x, y, w, h, col, 255); }

void cv_frame(canvas *c, int x, int y, int w, int h, int t, u32 col) {
    cv_rect(c, x, y, w, t, col);
    cv_rect(c, x, y + h - t, w, t, col);
    cv_rect(c, x, y + t, t, h - 2 * t, col);
    cv_rect(c, x + w - t, y + t, t, h - 2 * t, col);
}

static int cov16(int v) { return v <= 0 ? 0 : v >= 16 ? 16 : v; }

/* Deckkraft 0..16 an einer Ecke: Bildpunkt (i,j) im Eckquadrat der Groesse r. */
static int corner_d16(int r, int i, int j) {
    int dx = r * 16 - i * 16 - 8, dy = r * 16 - j * 16 - 8;
    return (int)isqrt32((u32)(dx * dx + dy * dy));
}

static void plot4(canvas *c, int x, int y, int w, int h, int i, int j, u32 col, int a) {
    cv_px(c, x + i, y + j, col, a);
    cv_px(c, x + w - 1 - i, y + j, col, a);
    cv_px(c, x + i, y + h - 1 - j, col, a);
    cv_px(c, x + w - 1 - i, y + h - 1 - j, col, a);
}

void cv_rrect_a(canvas *c, int x, int y, int w, int h, int r, u32 col, int alpha) {
    int i, j;
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r <= 0) { cv_rect_a(c, x, y, w, h, col, alpha); return; }
    cv_rect_a(c, x, y + r, w, h - 2 * r, col, alpha);
    for (j = 0; j < r; j++) {
        cv_rect_a(c, x + r, y + j, w - 2 * r, 1, col, alpha);
        cv_rect_a(c, x + r, y + h - 1 - j, w - 2 * r, 1, col, alpha);
        for (i = 0; i < r; i++) {
            int cv = cov16(r * 16 - corner_d16(r, i, j) + 8);
            if (cv) plot4(c, x, y, w, h, i, j, col, cv * alpha / 16);
        }
    }
}

void cv_rrect(canvas *c, int x, int y, int w, int h, int r, u32 col) { cv_rrect_a(c, x, y, w, h, r, col, 255); }

void cv_rframe(canvas *c, int x, int y, int w, int h, int r, int t, u32 col) {
    int i, j;
    if (t * 2 >= w || t * 2 >= h) { cv_rrect(c, x, y, w, h, r, col); return; }
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r < t) { cv_frame(c, x, y, w, h, t, col); return; }
    cv_rect(c, x + r, y, w - 2 * r, t, col);
    cv_rect(c, x + r, y + h - t, w - 2 * r, t, col);
    cv_rect(c, x, y + r, t, h - 2 * r, col);
    cv_rect(c, x + w - t, y + r, t, h - 2 * r, col);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            int d = corner_d16(r, i, j);
            int co = cov16(r * 16 - d + 8), ci = cov16(d - (r - t) * 16 + 8), cv = IMIN(co, ci);
            if (cv) plot4(c, x, y, w, h, i, j, col, cv * 255 / 16);
        }
}

void cv_vgrad(canvas *c, int x, int y, int w, int h, u32 top, u32 bottom) {
    int j;
    if (h <= 0) return;
    for (j = 0; j < h; j++) cv_rect(c, x, y + j, w, 1, rgb_mix(top, bottom, h > 1 ? j * 256 / (h - 1) : 0));
}

void cv_hgrad(canvas *c, int x, int y, int w, int h, u32 left, u32 right) {
    int i;
    if (w <= 0) return;
    for (i = 0; i < w; i++) cv_rect(c, x + i, y, 1, h, rgb_mix(left, right, w > 1 ? i * 256 / (w - 1) : 0));
}

/* Ring/Scheibe/Bogen: ein Durchlauf mit Abstand je Bildpunkt. ri < 0: Scheibe. span < 0: voller Kreis. */
static void ring_core(canvas *c, int cx, int cy, int ro, int ri, int a0, int span, u32 col) {
    int x, y, x0 = IMAX(cx - ro - 1, c->cx0), x1 = IMIN(cx + ro + 2, c->cx1);
    int y0 = IMAX(cy - ro - 1, c->cy0), y1 = IMIN(cy + ro + 2, c->cy1);
    for (y = y0; y < y1; y++) {
        int dy = (y - cy) * 16;
        for (x = x0; x < x1; x++) {
            int dx = (x - cx) * 16, d = (int)isqrt32((u32)(dx * dx + dy * dy)), cv;
            cv = cov16(ro * 16 + 8 - d);
            if (!cv) continue;
            if (ri >= 0) cv = IMIN(cv, cov16(d - ri * 16 + 8));
            if (!cv) continue;
            if (span >= 0 && span < 3600) {
                int ang = iangle_d10(x - cx, y - cy), rel = ang - a0, dist, e;
                rel %= 3600;
                if (rel < 0) rel += 3600;
                if (rel <= span) dist = IMIN(rel, span - rel);
                else dist = -IMIN(rel - span, 3600 - rel);
                if (dist > 900) dist = 900;
                if (dist < -900) dist = -900;
                e = dist * d / 573; /* Bogenabstand in 1/16 Bildpunkt */
                cv = IMIN(cv, cov16(8 + e));
                if (!cv) continue;
            }
            cv_px(c, x, y, col, cv * 255 / 16);
        }
    }
}

void cv_disc(canvas *c, int cx, int cy, int r, u32 col) { ring_core(c, cx, cy, r, -1, 0, -1, col); }
void cv_ring(canvas *c, int cx, int cy, int ro, int ri, u32 col) { ring_core(c, cx, cy, ro, ri, 0, -1, col); }

void cv_arc(canvas *c, int cx, int cy, int ro, int ri, int a0, int a1, u32 col) {
    int span = a1 - a0;
    if (span <= 0) return;
    a0 %= 3600;
    if (a0 < 0) a0 += 3600;
    ring_core(c, cx, cy, ro, ri, a0, span >= 3600 ? -1 : span, col);
}

void cv_line(canvas *c, int x0, int y0, int x1, int y1, int thick, u32 col) {
    int pad = thick / 2 + 2, x, y;
    int bx0 = IMAX(IMIN(x0, x1) - pad, c->cx0), bx1 = IMIN(IMAX(x0, x1) + pad + 1, c->cx1);
    int by0 = IMAX(IMIN(y0, y1) - pad, c->cy0), by1 = IMIN(IMAX(y0, y1) + pad + 1, c->cy1);
    long long vx = (x1 - x0) * 16, vy = (y1 - y0) * 16, len2 = vx * vx + vy * vy;
    for (y = by0; y < by1; y++)
        for (x = bx0; x < bx1; x++) {
            long long px = (x - x0) * 16, py = (y - y0) * 16, dx, dy, dot;
            int cv;
            if (len2 > 0) {
                dot = px * vx + py * vy;
                if (dot < 0) dot = 0;
                if (dot > len2) dot = len2;
                dx = px - vx * dot / len2;
                dy = py - vy * dot / len2;
            } else {
                dx = px;
                dy = py;
            }
            cv = cov16(thick * 8 + 8 - (int)isqrt32((u32)(dx * dx + dy * dy)));
            if (cv) cv_px(c, x, y, col, cv * 255 / 16);
        }
}

static int edge(int ax, int ay, int bx, int by, int px, int py) { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); }

void cv_tri(canvas *c, int x0, int y0, int x1, int y1, int x2, int y2, u32 col) {
    int bx0 = IMAX(IMIN(x0, IMIN(x1, x2)), c->cx0), bx1 = IMIN(IMAX(x0, IMAX(x1, x2)) + 1, c->cx1);
    int by0 = IMAX(IMIN(y0, IMIN(y1, y2)), c->cy0), by1 = IMIN(IMAX(y0, IMAX(y1, y2)) + 1, c->cy1);
    int area = edge(x0, y0, x1, y1, x2, y2), x, y;
    if (!area) return;
    for (y = by0; y < by1; y++)
        for (x = bx0; x < bx1; x++) {
            int e0 = edge(x0, y0, x1, y1, x, y), e1 = edge(x1, y1, x2, y2, x, y), e2 = edge(x2, y2, x0, y0, x, y);
            if (area > 0 ? (e0 >= 0 && e1 >= 0 && e2 >= 0) : (e0 <= 0 && e1 <= 0 && e2 <= 0))
                c->px[y * c->stride + x] = col;
        }
}
