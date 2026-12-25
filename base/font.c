/* font.c: Textausgabe mit den erzeugten Schriften (font_data.c). */
#include "font.h"

int utf8_next(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    int ch;
    if (!*p) return 0;
    if (*p < 0x80) { *s += 1; return *p; }
    if ((*p & 0xe0) == 0xc0 && (p[1] & 0xc0) == 0x80) {
        ch = ((p[0] & 0x1f) << 6) | (p[1] & 0x3f);
        *s += 2;
        return ch < 256 ? ch : '?';
    }
    /* laengere Folgen: ueberspringen, als '?' zeigen; Gedankenstrich als '-' */
    if ((*p & 0xf0) == 0xe0 && p[1] && p[2]) {
        ch = ((p[0] & 0x0f) << 12) | ((p[1] & 0x3f) << 6) | (p[2] & 0x3f);
        *s += 3;
        if (ch == 0x2013 || ch == 0x2014 || ch == 0x2212) return '-';
        if (ch == 0x2026) return '.';
        return '?';
    }
    *s += 1;
    return '?';
}

static const font_glyph *glyph_of(const font_def *f, int ch) {
    int i = f->index[ch & 255];
    if (i == 255) i = f->index['?'];
    if (i == 255) i = f->index[' '];
    return i == 255 ? 0 : &f->g[i];
}

int txt_width(int font, const char *s) {
    const font_def *f = g_fonts[font];
    int w = 0, ch;
    while ((ch = utf8_next(&s)) != 0) {
        const font_glyph *g = glyph_of(f, ch);
        if (g) w += g->adv;
    }
    return w;
}

int txt_height(int font) { return g_fonts[font]->height; }

static void draw_glyph(canvas *c, const font_def *f, const font_glyph *g, int x, int y, u32 col) {
    int i, j, gx = x + g->xo, gy = y + g->yo;
    unsigned int n = g->off;
    if (gx >= c->cx1 || gy >= c->cy1 || gx + g->w <= c->cx0 || gy + g->h <= c->cy0) return;
    for (j = 0; j < g->h; j++)
        for (i = 0; i < g->w; i++, n++) {
            int v = (f->bits[n >> 1] >> ((n & 1) * 4)) & 15;
            if (v) cv_px(c, gx + i, gy + j, col, v * 17);
        }
}

int txt_draw(canvas *c, int font, int x, int y, const char *s, u32 col, int align) {
    const font_def *f = g_fonts[font];
    int w = txt_width(font, s), ch;
    if (align == AL_CENTER) x -= w / 2;
    else if (align == AL_RIGHT) x -= w;
    while ((ch = utf8_next(&s)) != 0) {
        const font_glyph *g = glyph_of(f, ch);
        if (!g) continue;
        if (g->w) draw_glyph(c, f, g, x, y, col);
        x += g->adv;
    }
    return w;
}

int txt_draw_max(canvas *c, int font, int x, int y, int maxw, const char *s, u32 col, int align) {
    char buf[160];
    const char *p = s;
    int n = 0, dots = txt_width(font, "..."), w = 0, ch;
    if (txt_width(font, s) <= maxw) return txt_draw(c, font, x, y, s, col, align);
    while (n < (int)sizeof buf - 4) {
        const char *before = p;
        const font_glyph *g;
        ch = utf8_next(&p);
        if (!ch) break;
        g = glyph_of(g_fonts[font], ch);
        if (g && w + g->adv + dots > maxw) break;
        if (g) w += g->adv;
        while (before < p && n < (int)sizeof buf - 4) buf[n++] = *before++;
    }
    buf[n++] = '.';
    buf[n++] = '.';
    buf[n++] = '.';
    buf[n] = 0;
    return txt_draw(c, font, x, y, buf, col, align);
}

int txt_draw_vc(canvas *c, int font, int x, int y, int h, const char *s, u32 col, int align) {
    return txt_draw(c, font, x, y + (h - g_fonts[font]->height) / 2, s, col, align);
}
