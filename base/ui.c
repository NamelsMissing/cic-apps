/* ui.c: Bausteine fuer alle Apps. */
#include "ui.h"
#include "fmt.h"
#include "host.h"
#include "imath.h"
#include "vdata.h"

void ui_header(canvas *c, const char *title, const char *extra) {
    wall_time t;
    char clk[16];
    cv_rect(c, 0, 0, c->w, HEADER_H, COL_PANEL);
    cv_rect(c, 0, HEADER_H - 2, c->w, 2, COL_LINE);
    cv_rect(c, 0, 0, 6, HEADER_H - 2, COL_ACCENT);
    txt_draw_vc(c, F_TITLE, 28, 0, HEADER_H - 2, title, COL_TEXT, AL_LEFT);
    host_time(&t);
    if (t.valid) fmt_s(clk, sizeof clk, "%02d:%02d", t.hour, t.min);
    else str_cpy(clk, "--:--", sizeof clk);
    txt_draw_vc(c, F_TITLE, c->w - 28, 0, HEADER_H - 2, clk, COL_TEXT, AL_RIGHT);
    if (extra && extra[0]) txt_draw_vc(c, F_BODY, c->w - 140, 0, HEADER_H - 2, extra, COL_DIM, AL_RIGHT);
}

void ui_panel(canvas *c, int x, int y, int w, int h) { cv_rrect(c, x, y, w, h, 14, COL_PANEL); }

static u32 state_col(int state) {
    return state == ST_WARN ? COL_WARN : state == ST_BAD ? COL_BAD : state == ST_NODATA ? COL_FAINT : COL_TEXT;
}

void ui_tile(canvas *c, int x, int y, int w, int h, const char *label, const char *value, const char *unit, int state) {
    int vf = h >= 130 ? F_LARGE : F_TITLE, vw, vy;
    ui_panel(c, x, y, w, h);
    if (state == ST_WARN || state == ST_BAD) cv_rrect(c, x, y, 6, h, 3, state_col(state));
    txt_draw_max(c, F_BODY, x + 18, y + 12, w - 30, label, COL_DIM, AL_LEFT);
    vy = y + h - txt_height(vf) - 10;
    vw = txt_draw(c, vf, x + 18, vy, value, state_col(state), AL_LEFT);
    if (unit && unit[0] && state != ST_NODATA)
        txt_draw(c, F_BODY, x + 26 + vw, vy + txt_height(vf) - txt_height(F_BODY) - 6, unit, COL_DIM, AL_LEFT);
}

void ui_vtile(canvas *c, int x, int y, int w, int h, int key, const char *label) {
    char b[24];
    int ok = vfmt(key, b, sizeof b);
    ui_tile(c, x, y, w, h, label ? label : vname(key), b, vunit(key), ok ? ST_OK : ST_NODATA);
}

void ui_hbar(canvas *c, int x, int y, int w, int h, int val, int max, u32 col) {
    int fw = max > 0 ? imap(val, 0, max, 0, w) : 0;
    cv_rrect(c, x, y, w, h, h / 2, COL_PANEL2);
    if (fw > 0) cv_rrect(c, x, y, IMAX(fw, h), h, h / 2, col);
}

void ui_badge(canvas *c, int x, int y, const char *txt, u32 col) {
    int w = txt_width(F_SMALL, txt) + 20;
    cv_rrect(c, x, y, w, 28, 14, rgb_dim(col, 30));
    txt_draw_vc(c, F_SMALL, x + 10, y, 28, txt, col, AL_LEFT);
}

void ui_dots(canvas *c, int cx, int y, int n, int cur) {
    int i, x = cx - (n - 1) * 11;
    for (i = 0; i < n; i++) cv_disc(c, x + i * 22, y, i == cur ? 6 : 4, i == cur ? COL_TEXT : COL_FAINT);
}

void ui_center_msg(canvas *c, const char *title, const char *line1, const char *line2, u32 col) {
    int y = CONTENT_Y + CONTENT_H / 2 - 70;
    txt_draw(c, F_TITLE, c->w / 2, y, title, col, AL_CENTER);
    if (line1) txt_draw(c, F_BODY, c->w / 2, y + 56, line1, COL_DIM, AL_CENTER);
    if (line2) txt_draw(c, F_BODY, c->w / 2, y + 92, line2, COL_DIM, AL_CENTER);
}

#define G_A0 2250
#define G_SPAN 2700

void ui_gauge(canvas *c, int cx, int cy, int r, int min, int max, int val, int valid, int red_from,
              const char *label, const char *unit, int dec, int major) {
    int t = r / 9, a, v, x0, y0, x1, y1;
    char b[24];
    cv_disc(c, cx, cy, r + 6, COL_PANEL);
    cv_arc(c, cx, cy, r, r - t, G_A0, G_A0 + G_SPAN, COL_PANEL2);
    if (red_from > min && red_from < max)
        cv_arc(c, cx, cy, r, r - t, G_A0 + imap(red_from, min, max, 0, G_SPAN), G_A0 + G_SPAN, rgb_dim(COL_SPORT, 70));
    if (valid) {
        a = imap(val, min, max, 0, G_SPAN);
        if (a > 4) cv_arc(c, cx, cy, r, r - t, G_A0, G_A0 + a, val >= red_from && red_from > min ? COL_SPORT : COL_ACCENT2);
    }
    if (major > 0) {
        for (v = min; v <= max; v += major) {
            a = G_A0 + imap(v, min, max, 0, G_SPAN);
            ipolar(cx, cy, r - t - 4, a, &x0, &y0);
            ipolar(cx, cy, r - t - 16, a, &x1, &y1);
            cv_line(c, x0, y0, x1, y1, 2, COL_DIM);
            if (r >= 120) {
                int lx, ly, lv = dec > 0 ? v / (dec == 1 ? 10 : 100) : v;
                if (max >= 2000) lv /= 1000; /* grosse Skalen in Tausend */
                fmt_s(b, sizeof b, "%d", lv);
                ipolar(cx, cy, r - t - 36, a, &lx, &ly);
                txt_draw(c, F_SMALL, lx, ly - txt_height(F_SMALL) / 2, b, COL_DIM, AL_CENTER);
            }
        }
    }
    if (valid) {
        a = G_A0 + imap(val, min, max, 0, G_SPAN);
        ipolar(cx, cy, r - t - 6, a, &x1, &y1);
        cv_line(c, cx, cy, x1, y1, r >= 120 ? 5 : 3, COL_SPORT);
    }
    cv_disc(c, cx, cy, r / 10 + 4, COL_PANEL2);
    if (valid) fmt_fixed(b, sizeof b, val, dec);
    else str_cpy(b, "--", sizeof b);
    txt_draw(c, r >= 150 ? F_LARGE : F_TITLE, cx, cy + r / 4, b, valid ? COL_TEXT : COL_FAINT, AL_CENTER);
    if (unit) txt_draw(c, F_SMALL, cx, cy + r / 4 + txt_height(r >= 150 ? F_LARGE : F_TITLE), unit, COL_DIM, AL_CENTER);
    if (label) txt_draw(c, F_BODY, cx, cy + r - 10, label, COL_DIM, AL_CENTER);
}

int ui_list_event(ui_list *l, const ev *e) {
    if (e->type == EV_TURN || (e->type == EV_TILT && (e->v == TILT_UP || e->v == TILT_DOWN))) {
        int d = e->type == EV_TURN ? e->v : (e->v == TILT_UP ? -1 : 1);
        int s = CLAMP(l->sel + d, 0, l->n - 1);
        if (s == l->sel) return LIST_NONE;
        l->sel = s;
        if (l->rows > 0) {
            if (l->sel < l->top) l->top = l->sel;
            if (l->sel >= l->top + l->rows) l->top = l->sel - l->rows + 1;
        }
        return LIST_MOVED;
    }
    if (e->type == EV_PRESS) return LIST_CHOSEN;
    return LIST_NONE;
}

void ui_row(canvas *c, int x, int y, int w, int h, const char *label, const char *value, int selected, int editing) {
    if (selected) cv_rrect(c, x, y, w, h, 10, editing ? COL_WARN : COL_ACCENT);
    txt_draw_vc(c, F_BODY, x + 20, y, h, label, selected && editing ? 0x000000 : COL_TEXT, AL_LEFT);
    if (value) txt_draw_vc(c, F_BODYB, x + w - 20, y, h, value, selected ? (editing ? 0x000000 : COL_TEXT) : COL_ACCENT2, AL_RIGHT);
}

void ui_list_draw(canvas *c, ui_list *l, int x, int y, int w, int row_h) {
    int i;
    for (i = 0; i < l->rows && l->top + i < l->n; i++)
        ui_row(c, x, y + i * row_h, w, row_h - 6, l->items[l->top + i], 0, l->top + i == l->sel, 0);
    if (l->n > l->rows && l->rows > 0) {
        int th = l->rows * row_h - 6, bh = IMAX(30, th * l->rows / l->n);
        int by = y + (th - bh) * l->top / IMAX(1, l->n - l->rows);
        cv_rrect(c, x + w + 8, y, 6, th, 3, COL_PANEL2);
        cv_rrect(c, x + w + 8, by, 6, bh, 3, COL_DIM);
    }
}

void ui_dialog(canvas *c, const char *title, const char *text, const char *const *btns, int n, int sel) {
    int w = 760, h = 270, x = (c->w - w) / 2, y = (c->h - h) / 2 + 20, i, bw;
    cv_rect_a(c, 0, 0, c->w, c->h, 0x000000, 150);
    cv_rrect(c, x, y, w, h, 18, COL_PANEL2);
    cv_rframe(c, x, y, w, h, 18, 2, COL_LINE);
    txt_draw(c, F_TITLE, x + w / 2, y + 26, title, COL_TEXT, AL_CENTER);
    if (text) txt_draw_max(c, F_BODY, x + w / 2, y + 86, w - 60, text, COL_DIM, AL_CENTER);
    if (n <= 0) return;
    bw = (w - 60 - (n - 1) * 20) / n;
    for (i = 0; i < n; i++) {
        int bx = x + 30 + i * (bw + 20), by = y + h - 92;
        cv_rrect(c, bx, by, bw, 64, 12, i == sel ? COL_ACCENT : COL_PANEL);
        txt_draw_vc(c, F_BODYB, bx + bw / 2, by, 64, btns[i], COL_TEXT, AL_CENTER);
    }
}

void ui_car_top(canvas *c, int cx, int cy, int len, int lights, int doors) {
    int w = len * 44 / 100, x = cx - w / 2, y = cy - len / 2, r = w / 4;
    int ww = w / 7, wh = len / 6;
    if (lights > 0 && (lights & (LIGHT_LOW | LIGHT_HIGH))) {
        int reach = (lights & LIGHT_HIGH) ? len / 2 : len / 3;
        cv_tri(c, x + w / 6, y + 6, x - w / 3, y - reach, x + w / 2, y - reach, 0x2a2a18);
        cv_tri(c, x + w * 5 / 6, y + 6, x + w / 2, y - reach, x + w + w / 3, y - reach, 0x2a2a18);
    }
    /* Raeder */
    cv_rrect(c, x - ww / 2, y + len * 16 / 100, ww, wh, 4, 0x05070a);
    cv_rrect(c, x + w - ww / 2, y + len * 16 / 100, ww, wh, 4, 0x05070a);
    cv_rrect(c, x - ww / 2, y + len * 70 / 100, ww, wh, 4, 0x05070a);
    cv_rrect(c, x + w - ww / 2, y + len * 70 / 100, ww, wh, 4, 0x05070a);
    /* Karosserie */
    cv_rrect(c, x, y, w, len, r, 0x3b4756);
    cv_rrect(c, x + 4, y + 4, w - 8, len - 8, r - 3, 0x4a5868);
    /* Frontscheibe, Dach, Heckscheibe (Touring: langes Dach) */
    cv_rrect(c, x + w / 8, y + len * 25 / 100, w * 3 / 4, len * 12 / 100, w / 10, 0x16202b);
    cv_rrect(c, x + w / 7, y + len * 39 / 100, w * 5 / 7, len * 44 / 100, w / 12, 0x313c49);
    cv_rrect(c, x + w / 8, y + len * 85 / 100, w * 3 / 4, len * 8 / 100, w / 12, 0x16202b);
    /* Lichter */
    cv_rrect(c, x + w / 10, y + 4, w / 4, len / 30 + 3, 3, lights > 0 && (lights & (LIGHT_LOW | LIGHT_HIGH)) ? 0xfff2b0 : 0x8a96a3);
    cv_rrect(c, x + w - w / 10 - w / 4, y + 4, w / 4, len / 30 + 3, 3, lights > 0 && (lights & (LIGHT_LOW | LIGHT_HIGH)) ? 0xfff2b0 : 0x8a96a3);
    cv_rrect(c, x + w / 10, y + len - 4 - len / 40 - 3, w / 4, len / 40 + 3, 3, lights > 0 ? 0xd0221a : 0x5a2020);
    cv_rrect(c, x + w - w / 10 - w / 4, y + len - 4 - len / 40 - 3, w / 4, len / 40 + 3, 3, lights > 0 ? 0xd0221a : 0x5a2020);
    /* offene Tueren */
    if (doors > 0) {
        int dl = len * 22 / 100;
        if (doors & DOOR_FL) cv_line(c, x, y + len * 38 / 100, x - dl * 7 / 10, y + len * 38 / 100 + dl * 7 / 10, 5, COL_WARN);
        if (doors & DOOR_FR) cv_line(c, x + w, y + len * 38 / 100, x + w + dl * 7 / 10, y + len * 38 / 100 + dl * 7 / 10, 5, COL_WARN);
        if (doors & DOOR_RL) cv_line(c, x, y + len * 58 / 100, x - dl * 6 / 10, y + len * 58 / 100 + dl * 6 / 10, 5, COL_WARN);
        if (doors & DOOR_RR) cv_line(c, x + w, y + len * 58 / 100, x + w + dl * 6 / 10, y + len * 58 / 100 + dl * 6 / 10, 5, COL_WARN);
        if (doors & DOOR_TAIL) cv_rect(c, x + w / 8, y + len + 2, w * 3 / 4, 6, COL_WARN);
    }
}

void ui_num_turn(ui_num *n, int detents, u32 now) {
    int mul = 1;
    if (n->last_ms && now - n->last_ms < 60) mul = 50;
    else if (n->last_ms && now - n->last_ms < 100) mul = 10;
    else if (n->last_ms && now - n->last_ms < 170) mul = 4;
    n->last_ms = now;
    n->value = CLAMP(n->value + detents * n->step * mul, n->min, n->max);
}
