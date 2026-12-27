/* boot.c: siehe boot.h */
#include "boot.h"
#include "backup.h"
#include "fmt.h"
#include "log.h"

static const boot_ops *g_o;
static st_view *g_v;

/* zeigen und mindestens ms stehen lassen; 1 = weiter, 0 = Abbruch (Stick weg, Signal) */
static int show(int ms) {
    u32 t0 = g_o->ms();
    do {
        g_o->present(g_v);
        if (g_o->quit() || !g_o->stick()) return 0;
        if (ms > 0) g_o->wait(50);
    } while (ms > 0 && (int)(g_o->ms() - t0) < ms);
    return 1;
}

/* Meldung mit "Beenden" stehen lassen */
static int fail(int rc, const char *code, const char *detail, int button) {
    u32 t0 = g_o->ms();
    ev e;
    while (g_o->event(&e)) {} /* alte Eingaben verwerfen */
    st_end(g_v, SE_FAIL, code, detail);
    g_v->button = button;
    log_line("Start: %s (%s)", code, detail);
    for (;;) {
        int left = BOOT_CLOSE_S - (int)((g_o->ms() - t0) / 1000);
        if (left <= 0 || g_o->quit() || !g_o->stick()) break;
        g_v->left_s = left;
        g_o->present(g_v);
        while (button && g_o->event(&e)) if (e.type == EV_PRESS || e.type == EV_BACK) return rc;
        g_o->wait(50);
    }
    return rc;
}

static void bk_progress(int done, int total) {
    char b[40];
    fmt_s(b, sizeof b, TR("Datei %d von %d", "File %d of %d"), done + 1, total);
    st_set(g_v, "backup", SS_RUN, b);
    g_o->present(g_v);
}

static int backup(void) {
    static bk_info bi;
    char b[72];
    int rc;
    st_set(g_v, "backup", SS_RUN, "");
    if (!show(0)) return BOOT_STOP;
    rc = bk_run(g_o->ca, g_o->backup_dir, &bi, bk_progress);
    log_line("Backup: %d, %d Dateien, %d Bytes %s", rc, bi.files, bi.bytes, bi.name);
    if (rc == BK_NOTHING) st_set(g_v, "backup", SS_OK, TR("nicht nötig: noch nichts installiert", "not needed: nothing installed yet"));
    else if (rc == BK_SAME) st_set(g_v, "backup", SS_OK, TR("aktuell und geprüft", "up to date and verified"));
    else if (rc == BK_OK) {
        fmt_s(b, sizeof b, TR("%d Dateien gesichert und verglichen", "%d files saved and verified"), bi.files);
        st_set(g_v, "backup", SS_OK, b);
    } else {
        fmt_s(b, sizeof b, TR("Fehler bei %s", "error at %s"), bi.name[0] ? bi.name : "?");
        st_set(g_v, "backup", g_o->must_backup ? SS_FAIL : SS_WARN, b);
        if (g_o->must_backup) return fail(BOOT_BACKUP, "backup", b, 1);
    }
    return BOOT_OK;
}

static int check(const char *id, int (*fn)(char *, int), int rc) {
    char note[72] = "", why[120];
    int slow = g_o->quick ? 0 : 250;
    st_set(g_v, id, SS_RUN, "");
    if (!show(slow)) return BOOT_STOP;
    if (fn(note, sizeof note) != 0) {
        st_set(g_v, id, SS_FAIL, note);
        fmt_s(why, sizeof why, "%s: %s", id, note);
        g_o->checked(0, id, why);
        return fail(rc, id, TR("Grund und Protokolle: CICAPPS/LOG auf dem Stick", "Reason and logs: CICAPPS/LOG on the stick"), 0);
    }
    st_set(g_v, id, SS_OK, note);
    return show(slow) ? BOOT_OK : BOOT_STOP;
}

int boot_run(const boot_ops *o, st_view *v) {
    char b[72];
    int rc;
    g_o = o;
    g_v = v;
    st_init(v, "check");
    st_set(v, "screen", SS_OK, "");
    st_set(v, "hmi", SS_WAIT, "");
    st_set(v, "layout", SS_WAIT, "");
    st_set(v, "knob", SS_WAIT, "");
    st_set(v, "disk", SS_WAIT, "");
    if (o->data) st_set(v, "data", SS_WAIT, "");
    st_set(v, "apps", SS_WAIT, "");
    if (!o->quick) st_set(v, "backup", SS_WAIT, "");
    if ((rc = check("hmi", o->hmi, BOOT_HMI)) != BOOT_OK) return rc;
    if ((rc = check("layout", o->layout, BOOT_LAYOUT)) != BOOT_OK) return rc;
    if ((rc = check("knob", o->knob, BOOT_LAYOUT)) != BOOT_OK) return rc;
    o->checked(1, "ok", "");
    if (o->data) {
        b[0] = 0;
        rc = o->data(b, sizeof b);
        st_set(v, "data", rc == 0 ? SS_OK : SS_WARN, b);
    }
    if (o->free_kb < 0) st_set(v, "disk", SS_WARN, TR("freier Platz unbekannt", "free space unknown"));
    else {
        fmt_s(b, sizeof b, TR("%d MB frei", "%d MB free"), o->free_kb / 1024);
        st_set(v, "disk", o->free_kb < o->need_kb ? SS_WARN : SS_OK, b);
    }
    b[0] = 0;
    rc = o->apps(b, sizeof b);
    st_set(v, "apps", rc == 0 ? SS_OK : SS_WARN, b);
    if (o->quick) return show(0) ? BOOT_OK : BOOT_STOP;
    if (!show(700)) return BOOT_STOP;
    if ((rc = backup()) != BOOT_OK) return rc;
    if (o->updates) {
        b[0] = 0;
        rc = o->updates(b, sizeof b);
        if (rc != 0) st_set(v, "update", rc > 0 ? SS_RUN : SS_WARN, b);
        if (rc > 0) {
            st_end(v, SE_OK, "update", b);
            return show(1500) ? BOOT_UPDATE : BOOT_STOP;
        }
    }
    st_end(v, SE_OK, "ready", "");
    return show(1200) ? BOOT_OK : BOOT_STOP;
}

int boot_backup(const boot_ops *o, st_view *v) {
    int rc;
    g_o = o;
    g_v = v;
    st_init(v, "install");
    if ((rc = backup()) != BOOT_OK) return rc;
    return show(400) ? BOOT_OK : BOOT_STOP;
}
