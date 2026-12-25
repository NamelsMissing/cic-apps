/* service.c: "Service" - eigenes Serviceheft: Ölwechsel, Bremsen, Filter, HU/AU mit Intervallen nach Zeit und km.
 * Zeigt, was bald faellig ist. "Heute erledigt" traegt Datum und km ein (km vom Fahrzeug oder per Hand).
 * Daten in service.ini (Stick bzw. CIC). Geht ohne Fahrzeugdaten. */
#include "app.h"
#include "icons.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "logic.h"
#include "ui.h"
#include "vdata.h"

#define SV_VERSION "0.1.1"
#define NIT 8
#define ROWS 6

static const char *const k_name_de[NIT] = {"Motoröl", "Bremsflüssigkeit", "Bremsen vorn", "Bremsen hinten", "Mikrofilter",
                                        "Luftfilter", "Kraftstofffilter / Kerzen", "HU / AU"};
static const char *const k_name_en[NIT] = {"Engine oil", "Brake fluid", "Front brakes", "Rear brakes", "Cabin filter",
                                        "Air filter", "Fuel filter / plugs", "Inspection"};
#define k_name (g_lang == LANG_EN ? k_name_en : k_name_de)
static const short k_def_m[NIT] = {24, 24, 0, 0, 24, 48, 48, 24};
static const int k_def_km[NIT] = {30000, 0, 40000, 60000, 30000, 60000, 60000, 0};

static svc_item g_it[NIT];
static int g_sel, g_top, g_det, g_row, g_edit, g_odo_manual = -1;
static ui_num g_num;

static void cfg(char *p, int n) { path_join(p, n, host_data_dir(), "service.ini"); }

static void s_open(void) {
    kv k;
    char p[256], key[24];
    int i;
    cfg(p, sizeof p);
    kv_load(&k, p);
    for (i = 0; i < NIT; i++) {
        fmt_s(key, sizeof key, "y%d", i); g_it[i].y = kv_geti(&k, key, 0);
        fmt_s(key, sizeof key, "m%d", i); g_it[i].m = kv_geti(&k, key, 1);
        fmt_s(key, sizeof key, "km%d", i); g_it[i].km = kv_geti(&k, key, -1);
        fmt_s(key, sizeof key, "ivm%d", i); g_it[i].iv_months = kv_geti(&k, key, k_def_m[i]);
        fmt_s(key, sizeof key, "ivk%d", i); g_it[i].iv_km = kv_geti(&k, key, k_def_km[i]);
    }
    g_odo_manual = kv_geti(&k, "odo", -1);
    g_sel = g_top = g_det = g_edit = 0;
}

static void save(void) {
    kv k;
    char p[256], key[24];
    int i;
    kv_clear(&k);
    for (i = 0; i < NIT; i++) {
        fmt_s(key, sizeof key, "y%d", i); kv_seti(&k, key, g_it[i].y);
        fmt_s(key, sizeof key, "m%d", i); kv_seti(&k, key, g_it[i].m);
        fmt_s(key, sizeof key, "km%d", i); kv_seti(&k, key, g_it[i].km);
        fmt_s(key, sizeof key, "ivm%d", i); kv_seti(&k, key, g_it[i].iv_months);
        fmt_s(key, sizeof key, "ivk%d", i); kv_seti(&k, key, g_it[i].iv_km);
    }
    kv_seti(&k, "odo", g_odo_manual);
    cfg(p, sizeof p);
    kv_save(&k, p);
}

static int odo_now(void) {
    int o;
    if (vget(V_ODO, &o)) return o;
    return g_odo_manual;
}

enum { D_DONE = 0, D_KM, D_IVM, D_IVK, D_BACK, D_N };

static int s_input(const ev *e) {
    svc_item *it = &g_it[g_sel];
    if (g_det) {
        if (g_edit) {
            if (e->type == EV_TURN) ui_num_turn(&g_num, e->v, host_ms());
            else if (e->type == EV_PRESS) {
                if (g_row == D_KM) { it->km = g_num.value; g_odo_manual = g_num.value; }
                else if (g_row == D_IVM) it->iv_months = g_num.value;
                else if (g_row == D_IVK) it->iv_km = g_num.value;
                save();
                g_edit = 0;
            } else if (e->type == EV_BACK) g_edit = 0;
            return 1;
        }
        if (e->type == EV_TURN) g_row = CLAMP(g_row + e->v, 0, D_N - 1);
        else if (e->type == EV_PRESS) {
            if (g_row == D_DONE) {
                wall_time t;
                host_time(&t);
                if (t.valid) { it->y = t.year; it->m = t.mon; }
                it->km = odo_now();
                save();
            } else if (g_row == D_BACK) g_det = 0;
            else {
                g_edit = 1;
                g_num.last_ms = 0;
                g_num.step = g_row == D_IVM ? 1 : g_row == D_IVK ? 1000 : 100;
                g_num.min = 0;
                g_num.max = g_row == D_IVM ? 120 : g_row == D_IVK ? 200000 : 999999;
                g_num.value = g_row == D_KM ? (it->km >= 0 ? it->km : (odo_now() > 0 ? odo_now() : 100000)) : g_row == D_IVM ? it->iv_months : it->iv_km;
            }
        } else if (e->type == EV_BACK) g_det = 0;
        return 1;
    }
    if (e->type == EV_TURN) {
        g_sel = CLAMP(g_sel + e->v, 0, NIT - 1);
        if (g_sel < g_top) g_top = g_sel;
        if (g_sel >= g_top + ROWS) g_top = g_sel - ROWS + 1;
    } else if (e->type == EV_PRESS) { g_det = 1; g_row = 0; }
    else if (e->type == EV_BACK) return 0;
    return 1;
}

static int due(int i, int *ml, int *kl) {
    wall_time t;
    host_time(&t);
    return svc_due(&g_it[i], t.valid ? t.year : 2026, t.valid ? t.mon : 1, odo_now(), ml, kl);
}

static void left_text(int st, int ml, int kl, const svc_item *it, char *b, int n) {
    char k[24];
    if (st == SVC_UNKNOWN) { str_cpy(b, TR("noch nicht eingetragen", "not entered yet"), n); return; }
    k[0] = 0;
    if (it->iv_km > 0 && kl < 999999) fmt_s(k, sizeof k, "%s%d km", kl < 0 ? "-" : "", kl < 0 ? -kl : kl);
    if (st == SVC_DUE) { fmt_s(b, n, TR("überfällig  %s", "overdue  %s"), k); return; }
    if (it->iv_months > 0 && ml < 9999) fmt_s(b, n, TR("noch %d Mon.%s%s", "%d months left%s%s"), ml, k[0] ? "  ·  " : "", k);
    else fmt_s(b, n, TR("noch %s", "%s left"), k);
}

static void s_draw(canvas *c) {
    char b[64], v[32];
    int i, ml, kl;
    cv_fill(c, COL_BG);
    if (g_det) {
        svc_item *it = &g_it[g_sel];
        const char *const lbl[D_N] = {TR("Heute erledigt", "Done today"), TR("Kilometerstand bei Erledigung", "Mileage when done"), TR("Intervall Monate", "Interval months"), TR("Intervall km", "Interval km"), TR("Zurück", "Back")};
        ui_header(c, k_name[g_sel], "Service");
        for (i = 0; i < D_N; i++) {
            v[0] = 0;
            if (i == D_DONE && it->y) fmt_s(v, sizeof v, TR("zuletzt %02d/%04d", "last %02d/%04d"), it->m, it->y);
            if (i == D_KM) { int x = g_edit && g_row == i ? g_num.value : it->km; if (x >= 0) fmt_s(v, sizeof v, "%d km", x); else str_cpy(v, "-", sizeof v); }
            if (i == D_IVM) fmt_s(v, sizeof v, "%d", g_edit && g_row == i ? g_num.value : it->iv_months);
            if (i == D_IVK) fmt_s(v, sizeof v, "%d", g_edit && g_row == i ? g_num.value : it->iv_km);
            ui_row(c, 200, CONTENT_Y + 8 + i * 62, 880, 56, lbl[i], v[0] ? v : 0, g_row == i, g_edit && g_row == i);
        }
        txt_draw(c, F_SMALL, 640, CIC_H - 26, TR("0 = kein Intervall. km kommen vom Fahrzeug, sonst von Hand.", "0 = no interval. Mileage comes from the car, otherwise enter it."), COL_FAINT, AL_CENTER);
        return;
    }
    ui_header(c, "Service", 0);
    for (i = 0; i < ROWS && g_top + i < NIT; i++) {
        int k = g_top + i, y = CONTENT_Y + 4 + i * 64, st = due(k, &ml, &kl);
        u32 col = st == SVC_DUE ? COL_BAD : st == SVC_SOON ? COL_WARN : st == SVC_OK ? COL_OK : COL_FAINT;
        cv_rrect(c, 30, y, c->w - 60, 56, 12, k == g_sel ? COL_ACCENT : COL_PANEL);
        cv_disc(c, 60, y + 28, 9, col);
        txt_draw_vc(c, F_BODYB, 84, y, 56, k_name[k], COL_TEXT, AL_LEFT);
        left_text(st, ml, kl, &g_it[k], b, sizeof b);
        txt_draw_vc(c, F_BODY, c->w - 60, y, 56, b, k == g_sel ? COL_TEXT : col, AL_RIGHT);
    }
}


const app_def g_app_service = {"service", "Service Log", SV_VERSION,
    "Eigenes Serviceheft: Öl, Bremsen, Filter, HU/AU - zeigt, was bald fällig ist.",
    0, s_open, s_input, 0, s_draw, 0, 0, icon_service, 0,
    "Your own service book with due dates."};
