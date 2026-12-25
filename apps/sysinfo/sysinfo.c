/* sysinfo.c: "System Info" - CIC-Software, Codierung (nur gelesen), Speicher, CarPlay/Plugin-Eignung.
 * Werte sammelt das Stick-Skript vor dem Start (codingtool "get", uname, ls) in sysinfo.txt.
 * Nichts einstellbar. Drehen: Seite, Druecken: zurueck. */
#include "app.h"
#include "icons.h"
#include "fmt.h"
#include "host.h"
#include "ui.h"
#include "vdata.h"

#define SI_VERSION "0.1.1"

typedef struct { const char *key, *label; } si_row;

static const si_row k_p1_de[] = {
    {"hmi_build", "HmiMain-Build"}, {"hmi_known", "Build bekannt"}, {"uname", "Betriebssystem"},
    {"hw", "Gerät"}, {"mem_free", "Freier Speicher"}, {"tmp_free", "Frei in /tmp"},
};
static const si_row k_p1_en[] = {
    {"hmi_build", "HmiMain build"}, {"hmi_known", "Build known"}, {"uname", "Operating system"},
    {"hw", "Device"}, {"mem_free", "Free memory"}, {"tmp_free", "Free in /tmp"},
};
#define k_p1 (g_lang == LANG_EN ? k_p1_en : k_p1_de)
static const si_row k_p2_de[] = {
    {"remote_hmi", "REMOTE_HMI"}, {"terminal_ui", "TERMINAL_UI"}, {"a4a", "A4A"},
    {"cpl_installed", "CarPlay (bmw-cic-mmi)"}, {"aa_installed", "Android Auto (bmw-cic-mmi)"}, {"plugins_ok", "Plugins (Weg B) möglich"},
};
static const si_row k_p2_en[] = {
    {"remote_hmi", "REMOTE_HMI"}, {"terminal_ui", "TERMINAL_UI"}, {"a4a", "A4A"},
    {"cpl_installed", "CarPlay (bmw-cic-mmi)"}, {"aa_installed", "Android Auto (bmw-cic-mmi)"}, {"plugins_ok", "Plugins possible"},
};
#define k_p2 (g_lang == LANG_EN ? k_p2_en : k_p2_de)
static const si_row k_p3_de[] = {
    {"cicapps", "CIC Apps (Stick)"}, {"stick_free", "Frei auf dem Stick"}, {"knob", "Drehknopf"},
    {"screen", "Bildschirm"}, {"started", "Gestartet"}, {"script", "Stick-Skript"},
};
static const si_row k_p3_en[] = {
    {"cicapps", "CIC Apps (stick)"}, {"stick_free", "Free on the stick"}, {"knob", "Controller"},
    {"screen", "Screen"}, {"started", "Started"}, {"script", "Stick script"},
};
#define k_p3 (g_lang == LANG_EN ? k_p3_en : k_p3_de)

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
        return str_eq(r, "aktiv") ? TR("ja (REMOTE_HMI aktiv)", "yes (REMOTE_HMI active)")
                                  : TR("nein (REMOTE_HMI nicht aktiv)", "no (REMOTE_HMI not active)");
    }
    if (str_eq(key, "screen")) return "1280 x 480";
    if (v && str_eq(v, "ja")) return TR("ja", "yes");
    if (v && str_eq(v, "nein")) return TR("nein", "no");
    if (v && str_eq(v, "aktiv")) return TR("aktiv", "active");
    return v && v[0] ? v : "--";
}

static void s_draw(canvas *c) {
    const char *const titles[3] = {"System Info: CIC", TR("System Info: Codierung", "System Info: coding"), TR("System Info: Stick", "System Info: stick")};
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
    if (g_page == 1) txt_draw(c, F_SMALL, 640, CIC_H - 30, TR("Nur gelesen (codingtool get). Es wird nichts codiert.", "Read only (codingtool get). Nothing is coded."), COL_FAINT, AL_CENTER);
}


const app_def g_app_sysinfo = {"sysinfo", "System Info", SI_VERSION,
    "CIC-Software, Codierung (nur gelesen) und ob Plugins möglich sind.",
    0, s_open, s_input, 0, s_draw, 0, 0, icon_sysinfo, 0,
    "CIC software, coding and CarPlay status."};
