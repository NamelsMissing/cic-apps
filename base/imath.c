/* imath.c: Ganzzahl-Mathematik ueber Tabellen (tools/gen_tables.py). */
#include "imath.h"
#include "imath_tables.h"

int isin_d10(int a) {
    int sign = 1, deg, frac, v0, v1;
    a %= 3600;
    if (a < 0) a += 3600;
    if (a >= 1800) { a -= 1800; sign = -1; }
    if (a > 900) a = 1800 - a;
    deg = a / 10;
    frac = a % 10;
    v0 = k_sin_q14[deg];
    v1 = k_sin_q14[deg < 90 ? deg + 1 : 90];
    return sign * (v0 + (v1 - v0) * frac / 10);
}

int icos_d10(int a) { return isin_d10(a + 900); }

/* atan(y/x) fuer 0 <= y <= x, Zehntelgrad 0..450 */
static int atan_oct(u32 y, u32 x) {
    u32 t;
    if (!x) return 450;
    t = (y << 8) / x; /* 0..256; y,x < 2^23 */
    if (t > 256) t = 256;
    return k_atan_d10[t];
}

int iangle_d10(int dx, int dy) {
    /* mathematischer Winkel: atan2(-dy, dx), 0 = rechts, gegen den Uhrzeigersinn */
    int x = dx, y = -dy, ax = IABS(x), ay = IABS(y), m, r;
    while (ax > 0x3fffff || ay > 0x3fffff) { ax >>= 1; ay >>= 1; }
    if (!ax && !ay) return 0;
    if (ay <= ax) m = atan_oct((u32)ay, (u32)ax);
    else m = 900 - atan_oct((u32)ax, (u32)ay);
    if (x < 0) m = 1800 - m;
    if (y < 0) m = 3600 - m;
    /* nach "0 = oben, im Uhrzeigersinn" umrechnen */
    r = 900 - m;
    while (r < 0) r += 3600;
    while (r >= 3600) r -= 3600;
    return r;
}

void ipolar(int cx, int cy, int r, int a, int *x, int *y) {
    *x = cx + (r * isin_d10(a) + (Q14 / 2)) / Q14;
    *y = cy - (r * icos_d10(a) + (Q14 / 2)) / Q14;
}

u32 isqrt32(u32 v) {
    u32 r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return r;
}

int imap(int v, int a0, int a1, int b0, int b1) {
    if (a1 == a0) return b0;
    if (a1 > a0) { if (v <= a0) return b0; if (v >= a1) return b1; }
    else { if (v >= a0) return b0; if (v <= a1) return b1; }
    return b0 + (int)((long long)(v - a0) * (b1 - b0) / (a1 - a0));
}
