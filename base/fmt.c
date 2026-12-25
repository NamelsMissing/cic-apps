/* fmt.c: Textformatierung ohne libc-printf (auf dem CIC unbekannte ABI-Details vermeiden). */
#include "fmt.h"

int g_lang = LANG_DE;

int lang_parse(const char *s) {
    if (!s) return -1;
    if (s[0] == 'e' && s[1] == 'n' && (!s[2] || s[2] == '\r' || s[2] == '\n')) return LANG_EN;
    if (s[0] == 'd' && s[1] == 'e' && (!s[2] || s[2] == '\r' || s[2] == '\n')) return LANG_DE;
    return -1;
}

static void put(char *buf, int n, int *pos, char ch) {
    if (*pos < n - 1) buf[*pos] = ch;
    (*pos)++;
}

static void put_num(char *buf, int n, int *pos, unsigned v, int base, int upper, int neg, int width, int zero, int left) {
    char tmp[16];
    const char *dig = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    int k = 0, len, i;
    do { tmp[k++] = dig[v % (unsigned)base]; v /= (unsigned)base; } while (v && k < 15);
    len = k + (neg ? 1 : 0);
    if (!left && !zero) for (i = len; i < width; i++) put(buf, n, pos, ' ');
    if (neg) put(buf, n, pos, '-');
    if (!left && zero) for (i = len; i < width; i++) put(buf, n, pos, '0');
    while (k) put(buf, n, pos, tmp[--k]);
    if (left) for (i = len; i < width; i++) put(buf, n, pos, ' ');
}

int fmt_v(char *buf, int n, const char *f, va_list ap) {
    int pos = 0;
    if (n <= 0) return 0;
    while (*f) {
        int width = 0, zero = 0, left = 0;
        if (*f != '%') { put(buf, n, &pos, *f++); continue; }
        f++;
        if (*f == '-') { left = 1; f++; }
        if (*f == '0') { zero = 1; f++; }
        while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        if (*f == 'l') f++;
        switch (*f) {
        case 'd': {
            int v = va_arg(ap, int);
            unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v;
            put_num(buf, n, &pos, u, 10, 0, v < 0, width, zero, left);
            break;
        }
        case 'u': put_num(buf, n, &pos, va_arg(ap, unsigned), 10, 0, 0, width, zero, left); break;
        case 'x': put_num(buf, n, &pos, va_arg(ap, unsigned), 16, 0, 0, width, zero, left); break;
        case 'X': put_num(buf, n, &pos, va_arg(ap, unsigned), 16, 1, 0, width, zero, left); break;
        case 'c': put(buf, n, &pos, (char)va_arg(ap, int)); break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            int len = 0, i;
            if (!s) s = "(null)";
            while (s[len]) len++;
            if (!left) for (i = len; i < width; i++) put(buf, n, &pos, ' ');
            while (*s) put(buf, n, &pos, *s++);
            if (left) for (i = len; i < width; i++) put(buf, n, &pos, ' ');
            break;
        }
        case '%': put(buf, n, &pos, '%'); break;
        case 0: f--; break;
        default: put(buf, n, &pos, '%'); put(buf, n, &pos, *f); break;
        }
        f++;
    }
    buf[pos < n ? pos : n - 1] = 0;
    return pos;
}

int fmt_s(char *buf, int n, const char *f, ...) {
    va_list ap;
    int r;
    va_start(ap, f);
    r = fmt_v(buf, n, f, ap);
    va_end(ap);
    return r;
}

void fmt_fixed(char *buf, int n, int v, int dec) {
    static const int div[4] = {1, 10, 100, 1000};
    unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v;
    if (dec < 0) dec = 0;
    if (dec > 3) dec = 3;
    if (!dec) { fmt_s(buf, n, "%d", v); return; }
    {
        char frac[8];
        unsigned fr = u % (unsigned)div[dec];
        int i;
        for (i = dec - 1; i >= 0; i--) { frac[i] = (char)('0' + fr % 10); fr /= 10; }
        frac[dec] = 0;
        fmt_s(buf, n, "%s%u%c%s", v < 0 ? "-" : "", u / (unsigned)div[dec], g_lang == LANG_EN ? '.' : ',', frac);
    }
}

void fmt_val(char *buf, int n, int ok, int v, int dec) {
    if (!ok) { str_cpy(buf, "--", n); return; }
    fmt_fixed(buf, n, v, dec);
}

void fmt_secs(char *buf, int n, int ms, int dec) {
    int cs = ms < 0 ? 0 : ms;
    if (cs < 60000) {
        fmt_fixed(buf, n, dec == 2 ? cs / 10 : cs / 100, dec == 2 ? 2 : 1);
        return;
    }
    {
        char t[16];
        fmt_fixed(t, sizeof t, (cs % 60000) / 100, 1);
        fmt_s(buf, n, "%d:%s%s", cs / 60000, (cs % 60000) < 10000 ? "0" : "", t);
    }
}

int str_eq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

int str_len(const char *s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}

void str_cpy(char *d, const char *s, int n) {
    int i = 0;
    if (n <= 0) return;
    while (s[i] && i < n - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}

int str_atoi(const char *s) {
    int v = 0, neg = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}

int str_starts(const char *s, const char *prefix) {
    while (*prefix) if (*s++ != *prefix++) return 0;
    return 1;
}
