/* gif.c: siehe gif.h */
#include "gif.h"

static int rd8(gif_t *g) { return g->pos < g->len ? g->d[g->pos++] : -1; }
static int rd16(gif_t *g) { int a = rd8(g), b = rd8(g); return a < 0 || b < 0 ? -1 : a | (b << 8); }

static int read_pal(gif_t *g, u32 *pal, int n) {
    int i;
    if (g->pos + 3 * n > g->len) return -1;
    for (i = 0; i < n; i++) {
        const u8 *p = g->d + g->pos + 3 * i;
        pal[i] = ((u32)p[0] << 16) | ((u32)p[1] << 8) | p[2];
    }
    g->pos += 3 * n;
    return 0;
}

static int skip_blocks(gif_t *g) {
    int n;
    while ((n = rd8(g)) > 0) {
        if (g->pos + n > g->len) return -1;
        g->pos += n;
    }
    return n < 0 ? -1 : 0;
}

int gif_size(const u8 *d, int len, int *w, int *h) {
    if (len < 13 || d[0] != 'G' || d[1] != 'I' || d[2] != 'F' || d[3] != '8' || (d[4] != '7' && d[4] != '9') || d[5] != 'a') return GIF_ERR;
    *w = d[6] | (d[7] << 8);
    *h = d[8] | (d[9] << 8);
    if (*w <= 0 || *h <= 0 || (long)*w * *h > GIF_MAX_PIX) return GIF_ERR;
    return GIF_OK;
}

int gif_open(gif_t *g, const u8 *d, int len, u32 *canvas) {
    int flags, i;
    g->d = d;
    g->len = len;
    g->canvas = canvas;
    g->frames = 0;
    if (gif_size(d, len, &g->w, &g->h) != GIF_OK) return GIF_ERR;
    g->pos = 10;
    flags = rd8(g);
    g->bg = rd8(g);
    rd8(g); /* Seitenverhaeltnis */
    g->gpal_n = 0;
    if (flags & 0x80) {
        g->gpal_n = 2 << (flags & 7);
        if (read_pal(g, g->gpal, g->gpal_n)) return GIF_ERR;
    }
    g->start = g->pos;
    for (i = 0; i < g->w * g->h; i++) canvas[i] = 0;
    g->prev_disposal = 0;
    return GIF_OK;
}

void gif_rewind(gif_t *g) {
    int i;
    g->pos = g->start;
    g->prev_disposal = 0;
    for (i = 0; i < g->w * g->h; i++) g->canvas[i] = 0;
}

/* LZW-Daten des Bildes lesen und Indexe ausgeben */
typedef struct {
    gif_t *g;
    int block_left, bits, nbits;
    u32 acc;
} bitrd;

static int getbits(bitrd *b, int n) {
    while (b->nbits < n) {
        int c;
        if (!b->block_left) {
            b->block_left = rd8(b->g);
            if (b->block_left <= 0) return -1;
        }
        c = rd8(b->g);
        if (c < 0) return -1;
        b->block_left--;
        b->acc |= (u32)c << b->nbits;
        b->nbits += 8;
    }
    {
        int v = (int)(b->acc & ((1u << n) - 1));
        b->acc >>= n;
        b->nbits -= n;
        return v;
    }
}

static u16 g_prefix[4096];
static u8 g_suffix[4096], g_stack[4097];

int gif_next(gif_t *g, int *delay_ms) {
    int delay = 100, trans = -1, disposal = 0;
    if (delay_ms) *delay_ms = 100;
    for (;;) {
        int c = rd8(g);
        if (c < 0 || c == 0x3B) return g->frames ? GIF_END : GIF_ERR;
        if (c == 0x21) { /* Erweiterung */
            int label = rd8(g);
            if (label == 0xF9) {
                int n = rd8(g), fl, dl;
                if (n != 4) return GIF_ERR;
                fl = rd8(g);
                dl = rd16(g);
                c = rd8(g);
                if (fl < 0 || dl < 0 || c < 0) return GIF_ERR;
                disposal = (fl >> 2) & 7;
                if (fl & 1) trans = c;
                delay = dl * 10;
                if (skip_blocks(g)) return GIF_ERR;
            } else if (label < 0 || skip_blocks(g)) return GIF_ERR;
            continue;
        }
        if (c != 0x2C) return GIF_ERR;
        {
            int x0 = rd16(g), y0 = rd16(g), w = rd16(g), h = rd16(g), fl = rd8(g), mincode, i;
            u32 lpal[256], *pal = g->gpal;
            int interlace, pass = 0, row = 0, col = 0, npix, written = 0;
            int clear, eoi, next, size, old = -1, first = 0;
            bitrd br;
            if (x0 < 0 || y0 < 0 || w <= 0 || h <= 0 || fl < 0) return GIF_ERR;
            /* Entsorgung des vorigen Bildes */
            if (g->prev_disposal == 2) {
                int yy, xx;
                for (yy = g->py; yy < g->py + g->ph && yy < g->h; yy++)
                    for (xx = g->px; xx < g->px + g->pw && xx < g->w; xx++) g->canvas[yy * g->w + xx] = 0;
            }
            if (fl & 0x80) {
                if (read_pal(g, lpal, 2 << (fl & 7))) return GIF_ERR;
                pal = lpal;
            }
            interlace = fl & 0x40;
            mincode = rd8(g);
            if (mincode < 2 || mincode > 11) return GIF_ERR;
            clear = 1 << mincode;
            eoi = clear + 1;
            size = mincode + 1;
            next = clear + 2;
            br.g = g;
            br.block_left = 0;
            br.acc = 0;
            br.nbits = 0;
            br.bits = 0;
            npix = w * h;
            for (;;) {
                int code = getbits(&br, size), in, sp = 0;
                if (code < 0 || code == eoi) break;
                if (code == clear) { size = mincode + 1; next = clear + 2; old = -1; continue; }
                in = code;
                if (old < 0) {
                    if (code >= clear) break;
                    g_stack[sp++] = (u8)code;
                    first = code;
                } else {
                    if (code >= next) {
                        if (code > next) break; /* kaputt */
                        g_stack[sp++] = (u8)first;
                        code = old;
                    }
                    while (code >= clear) {
                        if (sp >= 4096) return GIF_ERR;
                        g_stack[sp++] = g_suffix[code];
                        code = g_prefix[code];
                    }
                    g_stack[sp++] = (u8)code;
                    first = code;
                    if (next < 4096) {
                        g_prefix[next] = (u16)old;
                        g_suffix[next] = (u8)first;
                        next++;
                        if (next == (1 << size) && size < 12) size++;
                    }
                }
                old = in;
                /* Bildpunkte in umgekehrter Reihenfolge vom Stapel */
                while (sp > 0 && written < npix) {
                    int idx = g_stack[--sp], cx = x0 + col, cy = y0 + row;
                    if (idx != trans && cx < g->w && cy < g->h) g->canvas[cy * g->w + cx] = pal[idx];
                    written++;
                    if (++col >= w) {
                        col = 0;
                        if (!interlace) row++;
                        else {
                            static const int start[4] = {0, 4, 2, 1}, step[4] = {8, 8, 4, 2};
                            row += step[pass];
                            while (row >= h && pass < 3) { pass++; row = start[pass]; }
                        }
                    }
                }
                if (written >= npix) break;
            }
            /* Rest der Bilddaten ueberspringen */
            if (br.block_left > 0) {
                if (g->pos + br.block_left > g->len) return GIF_ERR;
                g->pos += br.block_left;
            }
            if (skip_blocks(g)) return GIF_ERR;
            g->prev_disposal = disposal;
            g->px = x0; g->py = y0; g->pw = w; g->ph = h;
            g->frames++;
            if (delay_ms) *delay_ms = delay < 20 ? 100 : delay;
            (void)i;
            return GIF_OK;
        }
    }
}
