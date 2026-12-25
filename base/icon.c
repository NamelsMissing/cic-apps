/* icon.c: siehe icon.h */
#include "icon.h"
#include "imath.h"
#include <stdlib.h>

#define MARK 0x01000000u /* "noch nichts gezeichnet": Zeichenfunktionen schreiben nur 24 Bit */
#define CACHE 48

void icon_tile(canvas *c, int x, int y, int s, u32 top, u32 bottom) {
    int m = s * 4 / 100, w = s - 2 * m, r = s * 22 / 100, j;
    cv_rrect(c, x + m, y + m, w, w, r, bottom);
    /* Verlauf innen, ohne die geglaetteten Randpunkte zu ueberdecken */
    for (j = 1; j < w - 1; j++) {
        int inset = 1;
        int d = j < r ? r - j : j > w - 1 - r ? j - (w - 1 - r) : 0;
        if (d) inset = r - (int)isqrt32((u32)(r * r - d * d)) + 1;
        cv_rect(c, x + m + inset, y + m + j, w - 2 * inset, 1, rgb_mix(top, bottom, j * 256 / w));
    }
}

u32 icon_tile_col(int y, int s, int py, u32 top, u32 bottom) {
    int m = s * 4 / 100, w = s - 2 * m;
    return rgb_mix(top, bottom, CLAMP(py - y - m, 0, w) * 256 / w);
}

int icon_render(icon_fn fn, int s, u32 *out) {
    int ss = s <= 128 ? 2 : 3, W = s * ss, i, j, n = W * W;
    u32 *buf;
    canvas c;
    if (s <= 0 || !fn) return -1;
    buf = (u32 *)malloc((unsigned)n * sizeof(u32));
    if (!buf) return -1;
    for (i = 0; i < n; i++) buf[i] = MARK;
    cv_init(&c, buf, W, W);
    fn(&c, 0, 0, W);
    for (j = 0; j < s; j++)
        for (i = 0; i < s; i++) {
            u32 r = 0, g = 0, b = 0, k = 0;
            int dx, dy;
            for (dy = 0; dy < ss; dy++)
                for (dx = 0; dx < ss; dx++) {
                    u32 p = buf[(j * ss + dy) * W + i * ss + dx];
                    if (p & MARK) continue;
                    r += (p >> 16) & 255; g += (p >> 8) & 255; b += p & 255; k++;
                }
            out[j * s + i] = k ? ((k * 255 / (u32)(ss * ss)) << 24) | ((r / k) << 16) | ((g / k) << 8) | (b / k) : 0;
        }
    free(buf);
    return 0;
}

static struct { icon_fn fn; int s; u32 *px; } g_cache[CACHE];
static int g_ncache;

static void blit(canvas *c, const u32 *px, int x, int y, int s) {
    int i, j;
    for (j = 0; j < s; j++)
        for (i = 0; i < s; i++) {
            u32 p = px[j * s + i], a = p >> 24;
            if (a) cv_px(c, x + i, y + j, p & 0xffffff, (int)a);
        }
}

void icon_draw(canvas *c, icon_fn fn, int x, int y, int s) {
    int k;
    u32 *px;
    if (!fn || s <= 0) return;
    for (k = 0; k < g_ncache; k++)
        if (g_cache[k].fn == fn && g_cache[k].s == s) { blit(c, g_cache[k].px, x, y, s); return; }
    px = (u32 *)malloc((unsigned)(s * s) * sizeof(u32));
    if (!px || icon_render(fn, s, px) != 0) { free(px); fn(c, x, y, s); return; } /* Notweg: direkt zeichnen */
    if (g_ncache < CACHE) {
        g_cache[g_ncache].fn = fn;
        g_cache[g_ncache].s = s;
        g_cache[g_ncache].px = px;
        g_ncache++;
        blit(c, px, x, y, s);
    } else {
        blit(c, px, x, y, s);
        free(px);
    }
}
