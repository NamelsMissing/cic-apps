/* shell.c: verwaltet die offene App, die Stand-Sperre, das Leerlauf-Ende und Hintergrunddienste. */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "log.h"
#include "ui.h"
#include "vdata.h"

static const app_def *g_cur;
static int g_exit;
static const char *g_ext;
static u32 g_last_input;
static int g_locked_shown;

const app_def *app_find(const char *id) {
    int i;
    for (i = 0; i < g_napps; i++) if (str_eq(g_apps[i]->id, id)) return g_apps[i];
    return 0;
}

static int gate_blocks(const app_def *a) { return a && (a->flags & APP_PARKED) && !vdata_parked(); }

void shell_init(const app_def *start, u32 now) {
    g_exit = EXIT_NONE;
    g_ext = 0;
    g_last_input = now;
    g_cur = 0;
    g_locked_shown = 0;
    shell_open(start ? start : &g_launcher, now);
}

void shell_open(const app_def *a, u32 now) {
    if (!a) return;
    if (g_cur && g_cur->close) g_cur->close();
    if ((a->flags & APP_EXTERNAL) && host_is_cic()) {
        if (gate_blocks(a)) { log_line("extern %s: gesperrt (nicht im Stand)", a->id); g_cur = a; return; }
        log_line("extern %s: Menue endet, Stick-Skript startet die App", a->id);
        g_ext = a->id;
        g_cur = 0;
        shell_quit(EXIT_EXTERNAL);
        return;
    }
    g_cur = a;
    g_last_input = now;
    log_line("open %s %s", a->id, a->version);
    if (a->open) a->open();
}

const app_def *shell_current(void) { return g_cur; }

static void back_to_launcher(u32 now) {
    if (g_cur == &g_launcher) { shell_quit(EXIT_USER); return; }
    shell_open(&g_launcher, now);
}

void shell_event(const ev *e, u32 now) {
    g_last_input = now;
    if (!g_cur || g_exit) return;
    if (gate_blocks(g_cur)) {
        /* gesperrt: jede Taste fuehrt zurueck */
        if (e->type == EV_PRESS || e->type == EV_BACK) back_to_launcher(now);
        return;
    }
    if (g_cur->input && !g_cur->input(e)) back_to_launcher(now);
}

void shell_tick(u32 now) {
    int i;
    for (i = 0; i < g_napps; i++)
        if (g_apps[i]->bg && host_app_enabled(g_apps[i]->id)) g_apps[i]->bg(now);
    if (g_exit) return;
    if (now - g_last_input > IDLE_MS) {
        log_line("Leerlauf %u ms: Ende", now - g_last_input);
        shell_quit(EXIT_IDLE);
        return;
    }
    if (!g_cur) return;
    if (gate_blocks(g_cur)) {
        if (!g_locked_shown) log_line("%s pausiert: nicht im Stand", g_cur->id);
        g_locked_shown = 1;
        return;
    }
    g_locked_shown = 0;
    if (g_cur->tick) g_cur->tick(now);
}

void shell_draw(canvas *c) {
    cv_unclip(c);
    if (!g_cur) { cv_fill(c, COL_BG); return; }
    if (gate_blocks(g_cur)) {
        int spd;
        cv_fill(c, COL_BG);
        ui_header(c, g_cur->name, 0);
        ui_center_msg(c, "Nur im Stand", vget(V_SPEED, &spd) ? "Das Fahrzeug fährt." : "Fahrzustand unbekannt - gilt als Fahrt.",
                      "Drücken: zurück", COL_WARN);
        return;
    }
    if (g_cur->draw) g_cur->draw(c);
}

int shell_exit(void) { return g_exit; }

void shell_quit(int reason) {
    if (g_exit) return;
    g_exit = reason;
    if (g_cur && g_cur->close) g_cur->close();
    log_line("Ende: %s", shell_exit_name(reason));
}

const char *shell_exit_name(int reason) {
    static const char *const n[] = {"-", "Nutzer", "Leerlauf", "Stick entfernt", "Signal", "externe App", "Fehler"};
    return reason >= 0 && reason <= EXIT_ERROR ? n[reason] : "?";
}

const char *shell_external(void) { return g_ext; }
u32 shell_idle_ms(u32 now) { return now - g_last_input; }

void shell_stop_all(void) {
    int i;
    for (i = 0; i < g_napps; i++)
        if (g_apps[i]->stop && host_app_enabled(g_apps[i]->id)) g_apps[i]->stop();
}
