/* sysinfo.c: "Systeminfo" - CIC-Software, Codierung (nur gelesen), Speicher, CarPlay/Plugin-Eignung.
 * Werte sammelt das Stick-Skript vor dem Start (codingtool "get", uname, ls) in sysinfo.txt.
 * Nichts einstellbar. Drehen: Seite, Druecken: zurueck. */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"

#define SI_VERSION "0.1.0"

typedef struct { const char *key, *label; } si_row;

static const si_row k_p1[] = {
    {"hmi_build", "HmiMain-Build"}, {"hmi_known", "Build bekannt"}, {"uname", "Betriebssystem"},
    {"hw", "Gerät"}, {"mem_free", "Freier Speicher"}, {"tmp_free", "Frei in /tmp"},
};
static const si_row k_p2[] = {
    {"remote_hmi", "REMOTE_HMI"}, {"terminal_ui", "TERMINAL_UI"}, {"a4a", "A4A"},
    {"cpl_installed", "CarPlay (bmw-cic-mmi)"}, {"aa_installed", "Android Auto (bmw-cic-mmi)"}, {"plugins_ok", "Plugins (Weg B) möglich"},
};
static const si_row k_p3[] = {
    {"cicapps", "CIC Apps (Stick)"}, {"stick_free", "Frei auf dem Stick"}, {"knob", "Drehknopf"},
    {"screen", "Bildschirm"}, {"started", "Gestartet"}, {"script", "Stick-Skript"},
};

static int g_page;

static void s_open(void) { g_page = 0; }

static int s_input(const ev *e) {
    if (e->type == EV_TURN) g_page = CLAMP(g_page + (e->v > 0 ? 1 : -1), 0, 2);
    else if (e->type == EV_PRESS || e->type == EV_BACK) return 0;
    return 1;
}

static const char *val(const char *key) {
    const char *v = host_info(key);
    if (str_eq(key, "plugins_ok")) {
        const char *r = host_info("remote_hmi");
        if (!r) return "--";
        return str_eq(r, "aktiv") ? "ja (REMOTE_HMI aktiv)" : "nein (REMOTE_HMI nicht aktiv)";
    }
    if (str_eq(key, "screen")) return "1280 x 480";
    return v && v[0] ? v : "--";
}

static void s_draw(canvas *c) {
    static const char *const titles[3] = {"Systeminfo: CIC", "Systeminfo: Codierung", "Systeminfo: Stick"};
    const si_row *rows = g_page == 0 ? k_p1 : g_page == 1 ? k_p2 : k_p3;
    char pg[8];
    int i;
    cv_fill(c, COL_BG);
    fmt_s(pg, sizeof pg, "%d/3", g_page + 1);
    ui_header(c, titles[g_page], pg);
    for (i = 0; i < 6; i++) {
        int y = CONTENT_Y + i * 62;
        const char *v = val(rows[i].key);
        cv_rrect(c, 30, y, c->w - 60, 56, 12, COL_PANEL);
        txt_draw_vc(c, F_BODY, 56, y, 56, rows[i].label, COL_DIM, AL_LEFT);
        txt_draw_max(c, F_BODYB, 470, y + 14, c->w - 530, v, str_eq(v, "--") ? COL_FAINT : COL_TEXT, AL_LEFT);
    }
    if (g_page == 1) txt_draw(c, F_SMALL, 640, CIC_H - 30, "Nur gelesen (codingtool get). Es wird nichts codiert.", COL_FAINT, AL_CENTER);
}

static void s_icon(canvas *c, int x, int y, int s) {
    int m = s / 2;
    cv_disc(c, x + m, y + m, s * 40 / 100, COL_ACCENT);
    cv_rrect(c, x + m - s / 18, y + s * 40 / 100, s / 9, s * 36 / 100, s / 20, 0xffffff);
    cv_disc(c, x + m, y + s * 28 / 100, s / 14, 0xffffff);
}

const app_def g_app_sysinfo = {"sysinfo", "Systeminfo", SI_VERSION,
                               "CIC-Software, Codierung (nur gelesen) und ob Plugins möglich sind.",
                               0, s_open, s_input, 0, s_draw, 0, 0, s_icon};
