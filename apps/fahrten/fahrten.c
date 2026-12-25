/* fahrten.c: "Trip Log" - zeichnet Fahrten auf (Strecke, Dauer, Tempo, Drehzahl, Temperatur,
 * Batterie, Position wenn vorhanden). Laeuft als Hintergrunddienst, solange CIC Apps laeuft
 * (Weg A: nur mit gestecktem Stick und offenem Menue; kein Autostart). Daten auf dem Stick. */
#include "app.h"
#include "icons.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include "trip.h"
#include "ui.h"
#include "vdata.h"

#define FB_VERSION "0.1.1"
#define MAX_TRIPS 60
enum { FV_MAIN = 0, FV_LIST, FV_DETAIL };

static trip_state g_ts;
static int g_rec, g_cfg_loaded, g_view, g_row, g_sel, g_msg, g_ntrips, g_loaded;
static trip_rec g_trips[MAX_TRIPS]; /* neueste zuerst */
static char g_msgtxt[80];
static u32 g_last_bg;

static void path_of(char *p, int n, const char *f) { path_join(p, n, host_data_dir(), f); }

static void load_cfg(void) {
    kv k;
    char p[256];
    path_of(p, sizeof p, "fahrten.ini");
    kv_load(&k, p);
    g_rec = kv_geti(&k, "rec", 0) ? 1 : 0;
    g_cfg_loaded = 1;
    trip_init(&g_ts);
}

static void save_cfg(void) {
    kv k;
    char p[256];
    kv_clear(&k);
    kv_seti(&k, "rec", g_rec);
    path_of(p, sizeof p, "fahrten.ini");
    kv_save(&k, p);
}

static void push_trip(const trip_rec *r) {
    int i;
    for (i = (g_ntrips < MAX_TRIPS ? g_ntrips : MAX_TRIPS - 1); i > 0; i--) g_trips[i] = g_trips[i - 1];
    g_trips[0] = *r;
    if (g_ntrips < MAX_TRIPS) g_ntrips++;
}

static void load_trips(void) {
    static char buf[MAX_TRIPS * 4 * 100];
    char p[256], *cur = buf, *line;
    trip_rec r;
    g_ntrips = 0;
    path_of(p, sizeof p, "fahrten.csv");
    if (file_read_all(p, buf, sizeof buf) < 0) { g_loaded = 1; return; }
    while ((line = line_next(&cur)) != 0) if (trip_parse(line, &r) == 0) push_trip(&r);
    g_loaded = 1;
}

static void store(const trip_rec *r) {
    char line[200], p[256];
    int n = trip_line(r, line, sizeof line);
    path_of(p, sizeof p, "fahrten.csv");
    file_append(p, line, n);
    if (g_loaded) push_trip(r);
}

static void sample(trip_sample *s) {
    wall_time t;
    s->speed_ok = vget(V_SPEED, &s->speed);
    s->rpm_ok = vget(V_RPM, &s->rpm);
    s->cool_ok = vget(V_COOLANT, &s->cool);
    s->batt_ok = vget(V_BATT, &s->batt);
    s->pos_ok = vget(V_LAT, &s->lat) && vget(V_LON, &s->lon);
    host_time(&t);
    s->time_ok = t.valid;
    s->y = t.year; s->m = t.mon; s->d = t.day; s->hh = t.hour; s->mm = t.min;
}

static void f_bg(u32 now) {
    trip_sample s;
    trip_rec done;
    if (!g_cfg_loaded) load_cfg();
    if (!g_rec || now - g_last_bg < 200) return;
    g_last_bg = now;
    sample(&s);
    if (trip_feed(&g_ts, now, &s, &done)) store(&done);
}

static void f_stop(void) {
    trip_rec done;
    if (g_rec && trip_finish(&g_ts, host_ms(), &done)) store(&done);
}

static void export_csv(void) {
    static char buf[MAX_TRIPS * 160];
    char p[256], a[16], b[16];
    int pos, i;
    if (!g_loaded) load_trips();
    pos = fmt_s(buf, sizeof buf, TR("Start;Dauer min;Strecke km;Ø km/h;max km/h;max 1/min;max Kühlmittel °C;Batterie min V;Batterie max V\n", "Start;Duration min;Distance km;Avg km/h;Max km/h;Max rpm;Max coolant °C;Battery min V;Battery max V\n"));
    for (i = g_ntrips - 1; i >= 0 && pos < (int)sizeof buf - 160; i--) {
        const trip_rec *r = &g_trips[i];
        fmt_fixed(a, sizeof a, r->dist_m / 10, 2);
        fmt_fixed(b, sizeof b, r->batt_min / 100, 1);
        pos += fmt_s(buf + pos, (int)sizeof buf - pos, "%02d.%02d.%04d %02d:%02d;%d;%s;%d;%d;%d;%d;%s;", r->d, r->m, r->y, r->hh, r->mm,
                     r->dur_s / 60, a, r->vavg / 10, r->vmax / 10, r->rpm_max, r->cool_max / 10, b);
        fmt_fixed(b, sizeof b, r->batt_max / 100, 1);
        pos += fmt_s(buf + pos, (int)sizeof buf - pos, "%s\n", b);
    }
    path_of(p, sizeof p, "fahrten_export.csv");
    str_cpy(g_msgtxt, file_write_all(p, buf, pos) == 0 ? TR("Gespeichert: CICAPPS/data/fahrten_export.csv", "Saved: CICAPPS/data/fahrten_export.csv") : TR("Export fehlgeschlagen (Stick?)", "Export failed (stick?)"), sizeof g_msgtxt);
    g_msg = 1;
}

static void f_open(void) {
    if (!g_cfg_loaded) load_cfg();
    if (!g_loaded) load_trips();
    g_view = FV_MAIN;
    g_row = g_sel = g_msg = 0;
}

static int f_input(const ev *e) {
    if (g_msg) { if (e->type == EV_PRESS || e->type == EV_BACK) g_msg = 0; return 1; }
    if (g_view == FV_DETAIL) { if (e->type == EV_PRESS || e->type == EV_BACK) g_view = FV_LIST; return 1; }
    if (g_view == FV_LIST) {
        if (e->type == EV_TURN) g_sel = CLAMP(g_sel + e->v, 0, IMAX(0, g_ntrips - 1));
        else if (e->type == EV_PRESS && g_ntrips) g_view = FV_DETAIL;
        else if (e->type == EV_BACK) g_view = FV_MAIN;
        return 1;
    }
    if (e->type == EV_TURN) g_row = CLAMP(g_row + e->v, 0, 2);
    else if (e->type == EV_PRESS) {
        if (g_row == 0) {
            trip_rec done;
            if (g_rec && trip_finish(&g_ts, host_ms(), &done)) store(&done);
            g_rec ^= 1;
            trip_init(&g_ts);
            save_cfg();
        } else if (g_row == 1) { g_view = FV_LIST; g_sel = 0; }
        else export_csv();
    } else if (e->type == EV_BACK) return 0;
    return 1;
}

static void trip_text(const trip_rec *r, char *b, int n) {
    char km[16];
    fmt_fixed(km, sizeof km, r->dist_m / 10, 2);
    fmt_s(b, n, "%s km  ·  %d min  ·  Ø %d km/h", km, r->dur_s / 60, r->vavg / 10);
}

static void detail_rows(canvas *c, const trip_rec *r, int x, int y, int live) {
    char b[48], t[16];
    int i = 0;
#define ROW(lbl) txt_draw(c, F_BODY, x, y + i * 44, lbl, COL_DIM, AL_LEFT); txt_draw(c, F_BODYB, x + 560, y + i * 44, b, COL_TEXT, AL_RIGHT); i++
    fmt_fixed(t, sizeof t, r->dist_m / 10, 2); fmt_s(b, sizeof b, "%s km", t); ROW(TR("Strecke", "Distance"));
    fmt_s(b, sizeof b, "%d:%02d h", r->dur_s / 3600, (r->dur_s / 60) % 60); ROW(live ? TR("Dauer bisher", "Duration so far") : TR("Dauer", "Duration"));
    fmt_s(b, sizeof b, "%d / %d km/h", r->vavg / 10, r->vmax / 10); ROW(TR("Ø / max Tempo", "Ø / max speed"));
    fmt_s(b, sizeof b, TR("%d 1/min", "%d rpm"), r->rpm_max); ROW(TR("max Drehzahl", "max RPM"));
    fmt_s(b, sizeof b, "%d °C", r->cool_max / 10); ROW(TR("max Kühlmittel", "max coolant"));
    fmt_fixed(t, sizeof t, r->batt_min / 100, 1); fmt_s(b, sizeof b, "%s V", t); ROW(TR("Batterie min", "Battery min"));
    if (r->has_pos) { fmt_s(b, sizeof b, "%d,%06d / %d,%06d", r->lat1 / 1000000, r->lat1 % 1000000, r->lon1 / 1000000, r->lon1 % 1000000); ROW(TR("Position Ende", "End position")); }
#undef ROW
}

static void f_draw(canvas *c) {
    char b[80];
    int i;
    cv_fill(c, COL_BG);
    ui_header(c, g_view == FV_MAIN ? "Trip Log" : TR("Trip Log: Fahrten", "Trip Log: trips"), g_rec ? TR("Aufnahme an", "Recording on") : TR("Aufnahme aus", "Recording off"));
    if (g_view == FV_DETAIL && g_sel < g_ntrips) {
        const trip_rec *r = &g_trips[g_sel];
        fmt_s(b, sizeof b, TR("Fahrt am %02d.%02d.%04d, %02d:%02d", "Trip on %02d.%02d.%04d, %02d:%02d"), r->d, r->m, r->y, r->hh, r->mm);
        txt_draw(c, F_TITLE, 40, CONTENT_Y + 4, b, COL_TEXT, AL_LEFT);
        detail_rows(c, r, 60, CONTENT_Y + 64, 0);
    } else if (g_view == FV_LIST) {
        int top = g_sel > 5 ? g_sel - 5 : 0;
        if (!g_ntrips) ui_center_msg(c, TR("Noch keine Fahrten", "No trips yet"), 0, 0, COL_DIM);
        for (i = 0; i < 6 && top + i < g_ntrips; i++) {
            const trip_rec *r = &g_trips[top + i];
            int y = CONTENT_Y + i * 66;
            cv_rrect(c, 30, y, c->w - 60, 58, 12, top + i == g_sel ? COL_ACCENT : COL_PANEL);
            fmt_s(b, sizeof b, "%02d.%02d.%04d %02d:%02d", r->d, r->m, r->y, r->hh, r->mm);
            txt_draw_vc(c, F_BODYB, 56, y, 58, b, COL_TEXT, AL_LEFT);
            trip_text(r, b, sizeof b);
            txt_draw_vc(c, F_BODY, c->w - 60, y, 58, b, top + i == g_sel ? COL_TEXT : COL_DIM, AL_RIGHT);
        }
    } else {
        fmt_s(b, sizeof b, "%d", g_ntrips);
        ui_row(c, 30, CONTENT_Y + 10, 520, 76, TR("Aufzeichnung", "Recording"), g_rec ? TR("An", "On") : TR("Aus", "Off"), g_row == 0, 0);
        ui_row(c, 30, CONTENT_Y + 96, 520, 76, TR("Fahrten", "Trips"), b, g_row == 1, 0);
        ui_row(c, 30, CONTENT_Y + 182, 520, 76, TR("Export (CSV auf dem Stick)", "Export (CSV to the stick)"), 0, g_row == 2, 0);
        txt_draw(c, F_SMALL, 40, CONTENT_Y + 290, TR("Zeichnet nur auf, solange CIC Apps läuft.", "Records only while CIC Apps is running."), COL_FAINT, AL_LEFT);
        ui_panel(c, 580, CONTENT_Y, 680, CONTENT_H);
        if (g_ts.active) {
            trip_rec live = g_ts.cur;
            live.dur_s = (int)((host_ms() - g_ts.t_start) / 1000);
            live.dist_m = (int)(g_ts.acc / 36000u);
            live.vavg = g_ts.moving_ms ? (int)(g_ts.acc / g_ts.moving_ms) : 0;
            txt_draw(c, F_BODYB, 610, CONTENT_Y + 16, TR("Aktuelle Fahrt", "Current trip"), COL_OK, AL_LEFT);
            detail_rows(c, &live, 610, CONTENT_Y + 60, 1);
        } else if (g_ntrips) {
            txt_draw(c, F_BODYB, 610, CONTENT_Y + 16, TR("Letzte Fahrt", "Last trip"), COL_DIM, AL_LEFT);
            detail_rows(c, &g_trips[0], 610, CONTENT_Y + 60, 0);
        } else {
            txt_draw(c, F_BODY, 610, CONTENT_Y + 16, g_rec ? TR("Wartet auf Motorstart ...", "Waiting for engine start ...") : TR("Aufzeichnung ist aus.", "Recording is off."), COL_DIM, AL_LEFT);
        }
    }
    if (g_msg) {
        static const char *const ok[1] = {"OK"};
        ui_dialog(c, "Trip Log", g_msgtxt, ok, 1, 0);
    }
}


const app_def g_app_fahrten = {"fahrten", "Trip Log", FB_VERSION,
    "Zeichnet Fahrten auf: Strecke, Dauer, Tempo, Temperatur, Batterie.",
    APP_ALPHA | APP_NEEDS_DATA, f_open, f_input, 0, f_draw, 0, f_bg, icon_trips, f_stop,
    "Records your trips and exports them."};
