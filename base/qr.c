/* qr.c: QR-Code nach ISO/IEC 18004. Nur was eine kurze Adresse braucht: Byte-Modus, Stufe L, ein Datenblock. */
#include "qr.h"

static const u8 k_data[6] = {0, 19, 34, 55, 80, 108}; /* Datenwoerter je Version, Stufe L */
static const u8 k_ecc[6] = {0, 7, 10, 15, 20, 26};

static u8 gf_mul(u8 a, u8 b) {
    int r = 0, x = a;
    for (; b; b >>= 1) {
        if (b & 1) r ^= x;
        x <<= 1;
        if (x & 0x100) x ^= 0x11d;
    }
    return (u8)r;
}

static void rs(const u8 *d, int nd, u8 *ecc, int ne) {
    u8 g[27], root = 1;
    int i, j;
    for (i = 0; i <= ne; i++) g[i] = 0;
    g[0] = 1; /* g[k] = Koeffizient der Potenz x^(ne-k) */
    for (i = 0; i < ne; i++) {
        for (j = i + 1; j > 0; j--) g[j] = (u8)(g[j] ^ gf_mul(g[j - 1], root));
        root = gf_mul(root, 2);
    }
    for (i = 0; i < ne; i++) ecc[i] = 0;
    for (i = 0; i < nd; i++) {
        u8 f = (u8)(d[i] ^ ecc[0]);
        for (j = 0; j < ne - 1; j++) ecc[j] = (u8)(ecc[j + 1] ^ gf_mul(g[j + 1], f));
        ecc[ne - 1] = gf_mul(g[ne], f);
    }
}

/* feste Muster: Wert 2 (hell) / 3 (dunkel); Datenmodule 0 / 1 */
static void put(u8 *m, int n, int x, int y, int dark) { if (x >= 0 && y >= 0 && x < n && y < n) m[y * n + x] = (u8)(2 | (dark != 0)); }

static void finder(u8 *m, int n, int cx, int cy) {
    int x, y;
    for (y = -4; y <= 4; y++)
        for (x = -4; x <= 4; x++) {
            int d = IMAX(IABS(x), IABS(y));
            put(m, n, cx + x, cy + y, d != 2 && d != 4);
        }
}

static void format_bits(u8 *m, int n, int mask) {
    int v = (1 << 3) | mask, r = v << 10, i;
    for (i = 14; i >= 10; i--) if (r & (1 << i)) r ^= 0x537 << (i - 10);
    v = ((v << 10) | r) ^ 0x5412;
    for (i = 0; i < 15; i++) {
        int b = (v >> i) & 1;
        if (i < 6) put(m, n, 8, i, b);
        else if (i < 8) put(m, n, 8, i + 1, b);
        else if (i == 8) put(m, n, 7, 8, b);
        else put(m, n, 14 - i, 8, b);
        if (i < 8) put(m, n, n - 1 - i, 8, b);
        else put(m, n, 8, n - 15 + i, b);
    }
    put(m, n, 8, n - 8, 1);
}

static int mask_bit(int k, int x, int y) {
    switch (k) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (y / 2 + x / 3) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

static int penalty(const u8 *m, int n) {
    static const u8 pat[11] = {1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0};
    int p = 0, x, y, k, dir, dark = 0;
    for (dir = 0; dir < 2; dir++)
        for (y = 0; y < n; y++) {
            int run = 0, last = -1;
            for (x = 0; x < n; x++) {
                int b = (dir ? m[x * n + y] : m[y * n + x]) & 1;
                run = b == last ? run + 1 : 1;
                last = b;
                if (run == 5) p += 3;
                else if (run > 5) p++;
                if (x + 11 <= n) {
                    int f = 1, r = 1;
                    for (k = 0; k < 11; k++) {
                        int q = (dir ? m[(x + k) * n + y] : m[y * n + x + k]) & 1;
                        if (q != pat[k]) f = 0;
                        if (q != pat[10 - k]) r = 0;
                    }
                    p += 40 * (f + r);
                }
            }
        }
    for (y = 0; y < n; y++)
        for (x = 0; x < n; x++) {
            int b = m[y * n + x] & 1;
            dark += b;
            if (x + 1 < n && y + 1 < n && b == (m[y * n + x + 1] & 1) && b == (m[(y + 1) * n + x] & 1) && b == (m[(y + 1) * n + x + 1] & 1)) p += 3;
        }
    return p + 10 * (IABS(dark * 20 - n * n * 10) / (n * n));
}

int qr_make(const char *text, u8 *m) {
    static u8 t[QR_MAX * QR_MAX];
    u8 cw[134];
    int len = 0, v, n, nd, i, x, y, bit = 0, total, up = 1, best = -1, bestp = 0, k;
    while (text[len]) len++;
    for (v = 1; v <= 5 && len + 2 > k_data[v]; v++) {}
    if (v > 5) return 0;
    n = 17 + 4 * v;
    nd = k_data[v];
    /* Modus 0100, Laenge 8 Bit, Daten, Ende 0000 -> alles um 4 Bit versetzt */
    for (i = 0; i < nd; i++) cw[i] = i < len + 2 ? 0 : (u8)((i - len) % 2 ? 0x11 : 0xec);
    cw[0] = (u8)(0x40 | (len >> 4));
    cw[1] = (u8)((len & 15) << 4);
    for (i = 0; i < len; i++) {
        cw[i + 1] = (u8)(cw[i + 1] | ((u8)text[i] >> 4));
        cw[i + 2] = (u8)(((u8)text[i] & 15) << 4);
    }
    rs(cw, nd, cw + nd, k_ecc[v]);
    total = (nd + k_ecc[v]) * 8;

    for (i = 0; i < n * n; i++) m[i] = 0;
    for (i = 8; i < n - 8; i++) { put(m, n, i, 6, i % 2 == 0); put(m, n, 6, i, i % 2 == 0); }
    if (v > 1)
        for (y = -2; y <= 2; y++)
            for (x = -2; x <= 2; x++) put(m, n, n - 7 + x, n - 7 + y, IMAX(IABS(x), IABS(y)) != 1);
    finder(m, n, 3, 3);
    finder(m, n, n - 4, 3);
    finder(m, n, 3, n - 4);
    format_bits(m, n, 0);
    for (x = n - 1; x > 0; x -= 2) {
        if (x == 6) x--;
        for (i = 0; i < n; i++) {
            y = up ? n - 1 - i : i;
            for (k = 0; k < 2; k++) {
                u8 *q = &m[y * n + x - k];
                if (*q & 2) continue;
                if (bit < total) *q = (u8)((cw[bit >> 3] >> (7 - (bit & 7))) & 1);
                bit++;
            }
        }
        up = !up;
    }
    for (k = 0; k < 9; k++) { /* alle Masken bewerten, im letzten Durchgang die beste anwenden */
        int use = k < 8 ? k : best, p;
        for (y = 0; y < n; y++)
            for (x = 0; x < n; x++) {
                u8 q = m[y * n + x];
                t[y * n + x] = q & 2 ? q : (u8)(q ^ mask_bit(use, x, y));
            }
        format_bits(t, n, use);
        if (k == 8) break;
        p = penalty(t, n);
        if (best < 0 || p < bestp) { best = k; bestp = p; }
    }
    for (i = 0; i < n * n; i++) m[i] = t[i] & 1;
    return n;
}

void qr_draw(canvas *c, const u8 *m, int n, int x, int y, int size) {
    int s = size / (n + 8), o, i, j;
    if (n <= 0 || s < 1) return;
    o = (size - n * s) / 2;
    cv_rrect(c, x, y, size, size, 12, 0xffffff);
    for (j = 0; j < n; j++)
        for (i = 0; i < n; i++) if (m[j * n + i]) cv_rect(c, x + o + i * s, y + o + j * s, s, s, 0x000000);
}
