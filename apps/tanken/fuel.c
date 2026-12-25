/* fuel.c: Tankbuch-Logik. Verbrauch nur ueber Abschnitte von Volltankung zu Volltankung. */
#include "fuel.h"
#include "fileio.h"
#include "fmt.h"

void fuel_clear(fuel_log *l) { l->n = 0; }

int fuel_parse(fuel_log *l, char *text) {
    char *cur = text, *line, f[24];
    fuel_clear(l);
    while ((line = line_next(&cur)) != 0) {
        fuel_entry e;
        if (!line[0] || line[0] == '#') continue;
        if (csv_field(line, ';', 0, f, sizeof f) < 10) continue;
        e.y = str_atoi(f);
        e.m = str_atoi(f + 5);
        e.d = str_atoi(f + 8);
        if (csv_field(line, ';', 1, f, sizeof f) < 1) continue;
        e.odo = str_atoi(f);
        if (csv_field(line, ';', 2, f, sizeof f) < 1) continue;
        e.cl = str_atoi(f);
        if (csv_field(line, ';', 3, f, sizeof f) < 1) continue;
        e.mprice = str_atoi(f);
        e.full = csv_field(line, ';', 4, f, sizeof f) > 0 ? str_atoi(f) != 0 : 1;
        if (e.m < 1 || e.m > 12 || e.d < 1 || e.d > 31 || e.cl <= 0) continue;
        fuel_add(l, &e);
    }
    return l->n;
}

int fuel_line(const fuel_entry *e, char *buf, int n) {
    return fmt_s(buf, n, "%04d-%02d-%02d;%d;%d;%d;%d\n", e->y, e->m, e->d, e->odo, e->cl, e->mprice, e->full ? 1 : 0);
}

int fuel_serialize(const fuel_log *l, char *buf, int n) {
    int pos = 0, i;
    if (n > 0) buf[0] = 0;
    for (i = 0; i < l->n && pos < n; i++) pos += fuel_line(&l->e[i], buf + pos, n - pos);
    return pos < n ? pos : -1;
}

int fuel_add(fuel_log *l, const fuel_entry *e) {
    int i;
    if (l->n >= FUEL_MAX) return -1;
    for (i = l->n; i > 0 && l->e[i - 1].odo > e->odo; i--) l->e[i] = l->e[i - 1];
    l->e[i] = *e;
    l->n++;
    return 0;
}

void fuel_del(fuel_log *l, int i) {
    if (i < 0 || i >= l->n) return;
    for (; i < l->n - 1; i++) l->e[i] = l->e[i + 1];
    l->n--;
}

int fuel_cost_ct(const fuel_entry *e) { return (int)(((long long)e->cl * e->mprice + 500) / 1000); }

void fuel_calc(const fuel_log *l, fuel_stats *s) {
    int i, prev_full = -1, span_cl = 0, span_ct = 0, cl = 0, ct = 0;
    s->spans = s->km = s->total_cl = s->total_ct = 0;
    s->count = l->n;
    for (i = 0; i < l->n; i++) {
        const fuel_entry *e = &l->e[i];
        s->total_cl += e->cl;
        s->total_ct += fuel_cost_ct(e);
        if (prev_full >= 0) { span_cl += e->cl; span_ct += fuel_cost_ct(e); }
        if (e->full) {
            if (prev_full >= 0 && e->odo > l->e[prev_full].odo) {
                s->km += e->odo - l->e[prev_full].odo;
                cl += span_cl;
                ct += span_ct;
                s->spans++;
            }
            prev_full = i;
            span_cl = span_ct = 0;
        }
    }
    s->cons_x100 = s->km > 0 ? (int)(((long long)cl * 100 + s->km / 2) / s->km) : -1;
    s->cost100_ct = s->km > 0 ? (int)(((long long)ct * 100 + s->km / 2) / s->km) : -1;
    s->price_m = s->total_cl > 0 ? (int)(((long long)s->total_ct * 1000 + s->total_cl / 2) / s->total_cl) : -1;
}
