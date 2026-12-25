/* tanken.c: "Fuel Log" - Tankvorgaenge mit Datum, km, Liter, Preis; Verbrauch und Kosten.
 * Daten auf dem Stick (CICAPPS/data/tanken.csv). Export als lesbare CSV. Drehen/Druecken, Langdruck: zurueck. */
#include "app.h"
#include "icons.h"
#include "fileio.h"
#include "fmt.h"
#include "fuel.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"

#define TK_VERSION "0.1.1"
enum { V_MAIN = 0, V_FORM, V_LIST };
enum { R_DATE = 0, R_ODO, R_LIT, R_PRICE, R_FULL, R_SAVE, R_CANCEL, R_N };

static fuel_log g_log;
static fuel_stats g_st;
static int g_view, g_row, g_edit, g_tank = 70, g_lsel, g_ask, g_ask_sel, g_msg;
static fuel_entry g_new;
static ui_num g_num;
static char g_msgtxt[80];

static void path_of(char *p, int n, const char *f) { path_join(p, n, host_data_dir(), f); }

static void load(void) {
    static char buf[FUEL_MAX * 48];
    char p[256];
    kv k;
    path_of(p, sizeof p, "tanken.csv");
    if (file_read_all(p, buf, sizeof buf) >= 0) fuel_parse(&g_log, buf);
    else fuel_clear(&g_log);
    path_of(p, sizeof p, "tanken.ini");
    kv_load(&k, p);
    g_tank = CLAMP(kv_geti(&k, "tank_l", 70), 20, 150);
    fuel_calc(&g_log, &g_st);
}

static int save(void) {
    static char buf[FUEL_MAX * 48];
    char p[256];
    int n = fuel_serialize(&g_log, buf, sizeof buf);
    path_of(p, sizeof p, "tanken.csv");
    fuel_calc(&g_log, &g_st);
    return n < 0 ? -1 : file_write_all(p, buf, n);
}

static void save_cfg(void) {
    kv k;
    char p[256];
    kv_clear(&k);
    kv_seti(&k, "tank_l", g_tank);
    path_of(p, sizeof p, "tanken.ini");
    kv_save(&k, p);
}

static void export_csv(void) {
    static char buf[FUEL_MAX * 80];
    char p[256], a[16], b[16], c2[16];
    int pos, i;
    pos = fmt_s(buf, sizeof buf, TR("Datum;Kilometerstand;Liter;Preis EUR/l;Kosten EUR;Voll\n", "Date;Mileage;Litres;Price EUR/l;Cost EUR;Full\n"));
    for (i = 0; i < g_log.n && pos < (int)sizeof buf - 80; i++) {
        const fuel_entry *e = &g_log.e[i];
        fmt_fixed(a, sizeof a, e->cl, 2);
        fmt_fixed(b, sizeof b, e->mprice, 3);
        fmt_fixed(c2, sizeof c2, fuel_cost_ct(e), 2);
        pos += fmt_s(buf + pos, (int)sizeof buf - pos, "%02d.%02d.%04d;%d;%s;%s;%s;%s\n", e->d, e->m, e->y, e->odo, a, b, c2, e->full ? TR("ja", "yes") : TR("nein", "no"));
    }
    path_of(p, sizeof p, "tanken_export.csv");
    if (file_write_all(p, buf, pos) == 0) str_cpy(g_msgtxt, TR("Gespeichert: CICAPPS/data/tanken_export.csv", "Saved: CICAPPS/data/tanken_export.csv"), sizeof g_msgtxt);
    else str_cpy(g_msgtxt, TR("Export fehlgeschlagen (Stick?)", "Export failed (stick?)"), sizeof g_msgtxt);
    g_msg = 1;
}

static void k_open(void) {
    load();
    g_view = V_MAIN;
    g_row = g_edit = g_ask = g_msg = 0;
}

static int days_in(int y, int m) {
    static const int d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && ((y % 4 == 0 && y % 100) || y % 400 == 0) ? 29 : d[m - 1];
}

static void date_add(fuel_entry *e, int d) {
    while (d > 0) { if (++e->d > days_in(e->y, e->m)) { e->d = 1; if (++e->m > 12) { e->m = 1; e->y++; } } d--; }
    while (d < 0) { if (--e->d < 1) { if (--e->m < 1) { e->m = 12; e->y--; } e->d = days_in(e->y, e->m); } d++; }
}

static void form_start(void) {
    wall_time t;
    int odo;
    const fuel_entry *last = g_log.n ? &g_log.e[g_log.n - 1] : 0;
    host_time(&t);
    g_new.y = t.valid ? t.year : 2026;
    g_new.m = t.valid ? t.mon : 1;
    g_new.d = t.valid ? t.day : 1;
    g_new.odo = vget(V_ODO, &odo) ? odo : last ? last->odo : 0;
    g_new.cl = last ? last->cl : g_tank * 70;
    g_new.mprice = last ? last->mprice : 1799;
    g_new.full = 1;
    g_view = V_FORM;
    g_row = 0;
    g_edit = 0;
}

static void num_for(int row) {
    g_num.last_ms = 0;
    if (row == R_ODO) { g_num.value = g_new.odo; g_num.min = 0; g_num.max = 999999; g_num.step = 1; }
    else if (row == R_LIT) { g_num.value = g_new.cl; g_num.min = 100; g_num.max = g_tank * 100 + 2000; g_num.step = 1; }
    else if (row == R_PRICE) { g_num.value = g_new.mprice; g_num.min = 500; g_num.max = 4000; g_num.step = 1; }
    else if (row == 99) { g_num.value = g_tank; g_num.min = 20; g_num.max = 150; g_num.step = 1; }
}

static int input_form(const ev *e) {
    if (g_edit) {
        if (e->type == EV_TURN) {
            if (g_row == R_DATE) date_add(&g_new, e->v);
            else {
                ui_num_turn(&g_num, e->v, host_ms());
                if (g_row == R_ODO) g_new.odo = g_num.value;
                else if (g_row == R_LIT) g_new.cl = g_num.value;
                else if (g_row == R_PRICE) g_new.mprice = g_num.value;
            }
        } else if (e->type == EV_PRESS || e->type == EV_BACK) g_edit = 0;
        return 1;
    }
    if (e->type == EV_TURN) g_row = CLAMP(g_row + e->v, 0, R_N - 1);
    else if (e->type == EV_PRESS) {
        if (g_row == R_FULL) g_new.full ^= 1;
        else if (g_row == R_SAVE) {
            if (fuel_add(&g_log, &g_new) == 0 && save() == 0) str_cpy(g_msgtxt, TR("Gespeichert.", "Saved."), sizeof g_msgtxt);
            else str_cpy(g_msgtxt, TR("Speichern fehlgeschlagen (Stick?)", "Saving failed (stick?)"), sizeof g_msgtxt);
            g_msg = 1;
            g_view = V_MAIN;
        } else if (g_row == R_CANCEL) g_view = V_MAIN;
        else { g_edit = 1; num_for(g_row); }
    } else if (e->type == EV_BACK) g_view = V_MAIN;
    return 1;
}

static int k_input(const ev *e) {
    if (g_msg) { if (e->type == EV_PRESS || e->type == EV_BACK) g_msg = 0; return 1; }
    if (g_view == V_FORM) return input_form(e);
    if (g_view == V_LIST) {
        if (g_ask) {
            if (e->type == EV_TURN) g_ask_sel = CLAMP(g_ask_sel + (e->v > 0 ? 1 : -1), 0, 1);
            else if (e->type == EV_PRESS) {
                if (g_ask_sel == 0) { fuel_del(&g_log, g_log.n - 1 - g_lsel); save(); if (g_lsel >= g_log.n) g_lsel = IMAX(0, g_log.n - 1); }
                g_ask = 0;
            } else if (e->type == EV_BACK) g_ask = 0;
            return 1;
        }
        if (e->type == EV_TURN) g_lsel = CLAMP(g_lsel + e->v, 0, IMAX(0, g_log.n - 1));
        else if (e->type == EV_PRESS && g_log.n) { g_ask = 1; g_ask_sel = 1; }
        else if (e->type == EV_BACK) g_view = V_MAIN;
        return 1;
    }
    if (g_edit) { /* Tankgroesse */
        if (e->type == EV_TURN) { ui_num_turn(&g_num, e->v, host_ms()); g_tank = g_num.value; }
        else if (e->type == EV_PRESS || e->type == EV_BACK) { g_edit = 0; save_cfg(); }
        return 1;
    }
    if (e->type == EV_TURN) g_row = CLAMP(g_row + e->v, 0, 3);
    else if (e->type == EV_PRESS) {
        if (g_row == 0) form_start();
        else if (g_row == 1) { g_view = V_LIST; g_lsel = 0; }
        else if (g_row == 2) { g_edit = 1; num_for(99); }
        else export_csv();
    } else if (e->type == EV_BACK) return 0;
    return 1;
}

static void money(char *b, int n, int ct) {
    char t[16];
    fmt_fixed(t, sizeof t, ct, 2);
    fmt_s(b, n, "%s EUR", t);
}

static void draw_stats(canvas *c, int x, int y, int w, int h) {
    char b[32], t[16];
    ui_panel(c, x, y, w, h);
    txt_draw(c, F_BODY, x + 24, y + 18, TR("Ø Verbrauch", "Ø consumption"), COL_DIM, AL_LEFT);
    if (g_st.cons_x100 >= 0) { fmt_fixed(t, sizeof t, g_st.cons_x100, 2); fmt_s(b, sizeof b, "%s", t); }
    else str_cpy(b, "--", sizeof b);
    {
        int vw = txt_draw(c, F_LARGE, x + 24, y + 48, b, g_st.cons_x100 >= 0 ? COL_TEXT : COL_FAINT, AL_LEFT);
        txt_draw(c, F_BODY, x + 34 + vw, y + 72, "l/100 km", COL_DIM, AL_LEFT);
    }
    txt_draw(c, F_BODY, x + 24, y + 134, TR("Kosten je 100 km", "Cost per 100 km"), COL_DIM, AL_LEFT);
    if (g_st.cost100_ct >= 0) money(b, sizeof b, g_st.cost100_ct); else str_cpy(b, "--", sizeof b);
    txt_draw(c, F_BODYB, x + w - 24, y + 134, b, COL_TEXT, AL_RIGHT);
    txt_draw(c, F_BODY, x + 24, y + 174, TR("Ø Preis je Liter", "Ø price per litre"), COL_DIM, AL_LEFT);
    if (g_st.price_m >= 0) { fmt_fixed(t, sizeof t, g_st.price_m, 3); fmt_s(b, sizeof b, "%s EUR", t); } else str_cpy(b, "--", sizeof b);
    txt_draw(c, F_BODYB, x + w - 24, y + 174, b, COL_TEXT, AL_RIGHT);
    txt_draw(c, F_BODY, x + 24, y + 214, TR("Getankt gesamt", "Total fuel"), COL_DIM, AL_LEFT);
    fmt_fixed(t, sizeof t, g_st.total_cl / 10, 1);
    fmt_s(b, sizeof b, "%s l", t);
    txt_draw(c, F_BODYB, x + w - 24, y + 214, b, COL_TEXT, AL_RIGHT);
    txt_draw(c, F_BODY, x + 24, y + 254, TR("Kosten gesamt", "Total cost"), COL_DIM, AL_LEFT);
    money(b, sizeof b, g_st.total_ct);
    txt_draw(c, F_BODYB, x + w - 24, y + 254, b, COL_TEXT, AL_RIGHT);
    if (g_st.spans == 0) txt_draw(c, F_SMALL, x + 24, y + h - 40, TR("Verbrauch ab zwei Volltankungen.", "Consumption after two full refuels."), COL_FAINT, AL_LEFT);
}

static void draw_form(canvas *c) {
    char b[32], t[16];
    int i;
    const char *const lbl[R_N] = {TR("Datum", "Date"), TR("Kilometerstand", "Mileage"), TR("Liter", "Litres"), TR("Preis je Liter", "Price per litre"), TR("Vollgetankt", "Full tank"), TR("Speichern", "Save"), TR("Abbrechen", "Cancel")};
    for (i = 0; i < R_N; i++) {
        int y = CONTENT_Y + i * 57;
        b[0] = 0;
        if (i == R_DATE) fmt_s(b, sizeof b, "%02d.%02d.%04d", g_new.d, g_new.m, g_new.y);
        else if (i == R_ODO) fmt_s(b, sizeof b, "%d km", g_new.odo);
        else if (i == R_LIT) { fmt_fixed(t, sizeof t, g_new.cl, 2); fmt_s(b, sizeof b, "%s l", t); }
        else if (i == R_PRICE) { fmt_fixed(t, sizeof t, g_new.mprice, 3); fmt_s(b, sizeof b, "%s EUR", t); }
        else if (i == R_FULL) str_cpy(b, g_new.full ? TR("Ja", "Yes") : TR("Nein", "No"), sizeof b);
        ui_row(c, 40, y, 760, 52, lbl[i], b[0] ? b : 0, i == g_row, g_edit && i == g_row);
    }
    {
        fuel_entry e = g_new;
        fmt_s(b, sizeof b, TR("Kosten", "Cost"));
        txt_draw(c, F_BODY, 1040, CONTENT_Y + 40, b, COL_DIM, AL_CENTER);
        money(b, sizeof b, fuel_cost_ct(&e));
        txt_draw(c, F_TITLE, 1040, CONTENT_Y + 80, b, COL_TEXT, AL_CENTER);
        if (vget(V_ODO, 0)) txt_draw(c, F_SMALL, 1040, CONTENT_Y + 140, TR("km vom Fahrzeug übernommen", "mileage taken from the car"), COL_DIM, AL_CENTER);
    }
}

static void draw_list(canvas *c) {
    char b[80], l[16], p[16];
    int i, top = g_lsel > 5 ? g_lsel - 5 : 0;
    if (!g_log.n) { ui_center_msg(c, TR("Noch keine Einträge", "No entries yet"), 0, 0, COL_DIM); return; }
    for (i = 0; i < 6 && top + i < g_log.n; i++) {
        int k = top + i;
        const fuel_entry *e = &g_log.e[g_log.n - 1 - k];
        int y = CONTENT_Y + i * 66;
        fmt_fixed(l, sizeof l, e->cl, 2);
        fmt_fixed(p, sizeof p, e->mprice, 3);
        cv_rrect(c, 30, y, c->w - 60, 58, 12, k == g_lsel ? COL_ACCENT : COL_PANEL);
        fmt_s(b, sizeof b, "%02d.%02d.%04d", e->d, e->m, e->y);
        txt_draw_vc(c, F_BODYB, 56, y, 58, b, COL_TEXT, AL_LEFT);
        fmt_s(b, sizeof b, "%d km", e->odo);
        txt_draw_vc(c, F_BODY, 300, y, 58, b, COL_TEXT, AL_LEFT);
        fmt_s(b, sizeof b, "%s l  ·  %s EUR/l%s", l, p, e->full ? TR("  ·  voll", "  ·  full") : "");
        txt_draw_vc(c, F_BODY, c->w - 60, y, 58, b, k == g_lsel ? COL_TEXT : COL_DIM, AL_RIGHT);
    }
    if (g_ask) {
        const char *const bt[2] = {TR("Löschen", "Delete"), TR("Behalten", "Keep")};
        ui_dialog(c, TR("Eintrag löschen?", "Delete entry?"), TR("Das kann nicht rückgängig gemacht werden.", "This cannot be undone."), bt, 2, g_ask_sel);
    }
}

static void k_draw(canvas *c) {
    char b[40];
    cv_fill(c, COL_BG);
    ui_header(c, g_view == V_FORM ? TR("Fuel Log: Neuer Eintrag", "Fuel Log: new refuel") : g_view == V_LIST ? TR("Fuel Log: Einträge", "Fuel Log: history") : "Fuel Log", 0);
    if (g_view == V_FORM) draw_form(c);
    else if (g_view == V_LIST) draw_list(c);
    else {
        fmt_s(b, sizeof b, "%d", g_log.n);
        ui_row(c, 30, CONTENT_Y + 10, 560, 76, TR("Tanken eintragen", "Add refuel"), 0, g_row == 0, 0);
        ui_row(c, 30, CONTENT_Y + 96, 560, 76, TR("Einträge", "Entries"), b, g_row == 1, 0);
        fmt_s(b, sizeof b, "%d l", g_tank);
        ui_row(c, 30, CONTENT_Y + 182, 560, 76, TR("Tankgröße", "Tank size"), b, g_row == 2, g_edit);
        ui_row(c, 30, CONTENT_Y + 268, 560, 76, TR("Export (CSV auf dem Stick)", "Export (CSV to the stick)"), 0, g_row == 3, 0);
        draw_stats(c, 620, CONTENT_Y, 640, CONTENT_H);
    }
    if (g_msg) {
        static const char *const ok[1] = {"OK"};
        ui_dialog(c, "Fuel Log", g_msgtxt, ok, 1, 0);
    }
}


const app_def g_app_tanken = {"tanken", "Fuel Log", TK_VERSION,
    "Tankvorgänge festhalten: Verbrauch, Kosten je 100 km, Durchschnittspreis.",
    APP_ALPHA, k_open, k_input, 0, k_draw, 0, 0, icon_fuel, 0,
    "Refuels, consumption and cost per 100 km."};
