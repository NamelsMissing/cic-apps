/* launcher.c: Startmenue auf dem Stick. Zeigt die Apps aus dem Stick-Manifest als Kacheln.
 * Drehen: Auswahl, Druecken: Start, Langdruck oder Kachel "Schliessen": Bildschirm zurueck an HmiMain. */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"

#define LAUNCHER_VERSION "0.2.0"
#define TILE_W 184
#define TILE_H 214
#define TILE_GAP 18
#define STRIP_Y 92
#define MAX_ITEMS 48

static const app_def *g_items[MAX_ITEMS]; /* 0 = Schliessen */
static int g_n, g_sel, g_first, g_ask, g_ask_sel;

static void close_icon(canvas *c, int x, int y, int s) {
    int m = s / 2, r = s * 34 / 100;
    cv_ring(c, x + m, y + m, r, r - s / 14, COL_DIM);
    cv_rect(c, x + m - s / 28, y + m - r - s / 14, s / 14, r, COL_PANEL);
    cv_rect(c, x + m - s / 40, y + m - r - s / 20, s / 20, r * 7 / 8, COL_DIM);
}

static void l_open(void) {
    int i;
    g_n = 0;
    for (i = 0; i < g_napps && g_n < MAX_ITEMS - 1; i++)
        if (host_app_enabled(g_apps[i]->id)) g_items[g_n++] = g_apps[i];
    g_items[g_n++] = &g_manager;
    g_items[g_n++] = 0; /* Schliessen */
    if (g_sel >= g_n) g_sel = 0;
    g_ask = 0;
}

static int l_input(const ev *e) {
    if (g_ask) {
        if (e->type == EV_TURN) g_ask_sel = CLAMP(g_ask_sel + (e->v > 0 ? 1 : -1), 0, 1);
        else if (e->type == EV_PRESS) {
            if (g_ask_sel == 0) return 0; /* Ja: Menue beenden */
            g_ask = 0;
        } else if (e->type == EV_BACK) g_ask = 0;
        return 1;
    }
    if (e->type == EV_TURN) g_sel = CLAMP(g_sel + e->v, 0, g_n - 1);
    else if (e->type == EV_TILT && (e->v == TILT_LEFT || e->v == TILT_RIGHT)) g_sel = CLAMP(g_sel + (e->v == TILT_RIGHT ? 1 : -1), 0, g_n - 1);
    else if (e->type == EV_PRESS) {
        if (!g_items[g_sel]) return 0;
        shell_open(g_items[g_sel], host_ms());
    } else if (e->type == EV_BACK) {
        g_ask = 1;
        g_ask_sel = 1;
    }
    return 1;
}

static void badge_row(canvas *c, int x, int y, const app_def *a) {
    char b[24];
    fmt_s(b, sizeof b, "v%s", a->version);
    ui_badge(c, x, y, b, COL_DIM);
    x += txt_width(F_SMALL, b) + 32;
    if (a == &g_manager) return;
    if (a->flags & APP_ALPHA) { ui_badge(c, x, y, "Alpha", COL_WARN); x += 86; }
    else { ui_badge(c, x, y, "Beta", COL_ACCENT2); x += 80; }
    if (a->flags & APP_PARKED) { ui_badge(c, x, y, "Nur im Stand", COL_WARN); x += 150; }
    if (a->flags & APP_LOCKED) { ui_badge(c, x, y, "Teilweise gesperrt", COL_BAD); x += 210; }
    if (a->flags & APP_EXPERIMENTAL) { ui_badge(c, x, y, "Experimentell", COL_WARN); x += 170; }
    if ((a->flags & APP_NEEDS_DATA) && vdata_count_valid() == 0) ui_badge(c, x, y, "Keine Fahrzeugdaten", COL_FAINT);
}

static void l_draw(canvas *c) {
    int i, visible = (c->w - 40) / (TILE_W + TILE_GAP);
    char extra[40];
    cv_fill(c, COL_BG);
    fmt_s(extra, sizeof extra, "Daten: %s", vdata_source_name());
    ui_header(c, "CIC Apps", extra);
    if (g_sel < g_first) g_first = g_sel;
    if (g_sel >= g_first + visible) g_first = g_sel - visible + 1;
    for (i = 0; i < visible && g_first + i < g_n; i++) {
        int k = g_first + i, x = 30 + i * (TILE_W + TILE_GAP), sel = k == g_sel, s = 120;
        const app_def *a = g_items[k];
        cv_rrect(c, x, STRIP_Y, TILE_W, TILE_H, 18, sel ? COL_PANEL2 : COL_PANEL);
        if (sel) cv_rframe(c, x, STRIP_Y, TILE_W, TILE_H, 18, 3, COL_ACCENT2);
        if (a && a->icon) a->icon(c, x + (TILE_W - s) / 2, STRIP_Y + 18, s);
        else if (!a) close_icon(c, x + (TILE_W - s) / 2, STRIP_Y + 18, s);
        txt_draw_max(c, F_BODYB, x + TILE_W / 2, STRIP_Y + TILE_H - 50, TILE_W - 16, a ? a->name : "Schließen",
                     sel ? COL_TEXT : COL_DIM, AL_CENTER);
    }
    if (g_first > 0) cv_tri(c, 12, STRIP_Y + TILE_H / 2, 24, STRIP_Y + TILE_H / 2 - 14, 24, STRIP_Y + TILE_H / 2 + 14, COL_DIM);
    if (g_first + visible < g_n)
        cv_tri(c, c->w - 12, STRIP_Y + TILE_H / 2, c->w - 24, STRIP_Y + TILE_H / 2 - 14, c->w - 24, STRIP_Y + TILE_H / 2 + 14, COL_DIM);
    {
        const app_def *a = g_items[g_sel];
        int y = STRIP_Y + TILE_H + 22;
        cv_rrect(c, 30, y, c->w - 60, CIC_H - y - 16, 16, COL_PANEL);
        if (a) {
            txt_draw(c, F_TITLE, 56, y + 18, a->name, COL_TEXT, AL_LEFT);
            txt_draw_max(c, F_BODY, 56, y + 64, c->w - 120, a->blurb, COL_DIM, AL_LEFT);
            badge_row(c, 56, y + 104, a);
        } else {
            txt_draw(c, F_TITLE, 56, y + 18, "Schließen", COL_TEXT, AL_LEFT);
            txt_draw(c, F_BODY, 56, y + 64, "Zurück zum BMW-Menü.", COL_DIM, AL_LEFT);
            ui_badge(c, 56, y + 104, "Menü v" LAUNCHER_VERSION, COL_DIM);
        }
    }
    if (g_ask) {
        static const char *const b[2] = {"Ja", "Nein"};
        ui_dialog(c, "CIC Apps schließen?", 0, b, 2, g_ask_sel);
    }
}

static void l_close(void) {}

const app_def g_launcher = {"launcher", "CIC Apps", LAUNCHER_VERSION, "Startmenü", 0,
                            l_open, l_input, 0, l_draw, l_close, 0, 0};
