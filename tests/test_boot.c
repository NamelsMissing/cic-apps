/* test_boot.c: Start-Ablauf (Pruefung, Backup, Meldung mit "Beenden"), Backup-Dateien und Verlaufsdatei. */
#include "backup.h"
#include "boot.h"
#include "fileio.h"
#include "fmt.h"
#include "pkg.h"
#include "testlib.h"
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static char g_d[200], g_ca[220], g_bk[220];
static u32 g_ms, g_buf[CIC_W * CIC_H];
static int r_hmi, r_layout, r_knob, r_apps, r_upd, g_ok, g_nchecked, g_frames, g_press_at, g_unplug_at, g_presses;
static char g_seen[4000];

static void put(const char *rel, const char *txt) {
    char p[300];
    fmt_s(p, sizeof p, "%s/%s", g_d, rel);
    CHECK_EQ(file_write_all(p, txt, str_len(txt)), 0);
}
static const char *get(const char *rel) {
    static char b[4096];
    char p[300];
    fmt_s(p, sizeof p, "%s/%s", g_d, rel);
    if (file_read_all(p, b, sizeof b) < 0) return "(fehlt)";
    return b;
}
static void dirs(const char *rel) {
    char p[300];
    fmt_s(p, sizeof p, "%s/%s", g_d, rel);
    mkdir(p, 0755);
}

static int f_hmi(char *n, int m) { str_cpy(n, r_hmi ? "HmiMain fehlt" : "", m); return r_hmi; }
static int f_layout(char *n, int m) { str_cpy(n, r_layout ? "x" : "", m); return r_layout; }
static int f_knob(char *n, int m) { str_cpy(n, "", m); return r_knob; }
static int f_apps(char *n, int m) { str_cpy(n, "Apps", m); return r_apps; }
static int f_updates(char *n, int m) { str_cpy(n, "2 Apps", m); return r_upd; }
static void f_checked(int ok, const char *code, const char *why) { (void)code; (void)why; g_ok = ok; g_nchecked++; }
static void f_present(const st_view *v) {
    canvas c;
    int i;
    g_frames++;
    cv_init(&c, g_buf, CIC_W, CIC_H);
    if (g_frames < 40) st_draw(&c, v, g_ms);
    for (i = 0; i < v->n; i++) if (v->s[i].state == SS_RUN) { str_cpy(g_seen + str_len(g_seen), v->s[i].id, 30); str_cpy(g_seen + str_len(g_seen), " ", 2); }
    if (str_len(g_seen) > 3000) g_seen[0] = 0;
}
static int f_event(ev *e) {
    if (!g_press_at || (int)g_ms < g_press_at) return 0;
    g_press_at = 0;
    g_presses++;
    e->type = EV_PRESS;
    return 1;
}
static int f_stick(void) { return !g_unplug_at || (int)g_ms < g_unplug_at; }
static int f_quit(void) { return 0; }
static void f_wait(int ms) { g_ms += (u32)ms; }
static u32 f_ms(void) { return g_ms; }

static boot_ops ops(void) {
    boot_ops o;
    memset(&o, 0, sizeof o);
    o.hmi = f_hmi; o.layout = f_layout; o.knob = f_knob; o.apps = f_apps; o.checked = f_checked; o.present = f_present;
    o.event = f_event; o.stick = f_stick; o.quit = f_quit; o.wait = f_wait; o.ms = f_ms;
    o.ca = g_ca; o.backup_dir = g_bk; o.free_kb = 500000; o.need_kb = 2000; o.must_backup = 1;
    r_hmi = r_layout = r_knob = r_apps = g_ok = g_nchecked = g_frames = g_press_at = g_unplug_at = g_presses = 0;
    g_seen[0] = 0;
    g_ms = 1000;
    return o;
}

static void t_backup(void) {
    bk_info bi;
    char core[24];
    CHECK_EQ(bk_run(g_ca, g_bk, &bi, 0), BK_NOTHING);
    CHECK_EQ(bk_restorable(g_ca, g_bk, core, sizeof core), 0);
    put("ca/INSTALLED.TXT", "core=0.5.0\napp=tanken|0.1.0\n");
    put("ca/bin/cicapps", "PROGRAMM-1");
    put("ca/data/tanken.csv", "2026;1\n");
    put("ca/data/leer.ini", "");
    CHECK_EQ(bk_run(g_ca, g_bk, &bi, 0), BK_OK);
    CHECK_EQ(bi.files, 4);
    CHECK_EQ(bk_current(g_bk, core, sizeof core), 1);
    CHECK_STR(core, "0.5.0");
    CHECK_STR(get("bk/1/data/tanken.csv"), "2026;1\n");
    CHECK_STR(get("bk/1/cicapps"), "PROGRAMM-1");
    CHECK_EQ(bk_run(g_ca, g_bk, &bi, 0), BK_SAME);
    CHECK_EQ(bk_restorable(g_ca, g_bk, core, sizeof core), 0);  /* nur der heutige Stand gesichert */
    /* geaendert: neuer Stand in Platz 2, Platz 1 bleibt und ist zurueckspielbar */
    put("ca/data/tanken.csv", "2026;2\n");
    put("ca/INSTALLED.TXT", "core=0.6.0\n");
    CHECK_EQ(bk_run(g_ca, g_bk, &bi, 0), BK_OK);
    CHECK_EQ(bk_current(g_bk, core, sizeof core), 2);
    CHECK_STR(get("bk/1/data/tanken.csv"), "2026;1\n");
    CHECK_STR(get("bk/2/data/tanken.csv"), "2026;2\n");
    CHECK_EQ(bk_restorable(g_ca, g_bk, core, sizeof core), 1);
    CHECK_STR(core, "0.5.0");
    /* Schreibfehler (Zielname ist ein Ordner): letztes gutes Backup bleibt gueltig, Platz 1 gilt als unvollstaendig */
    put("ca/data/neu.csv", "x\n");
    dirs("bk/1/data/neu.csv"); dirs("bk/1/data/neu.csv/x");
    CHECK_EQ(bk_run(g_ca, g_bk, &bi, 0), BK_E_WRITE);
    CHECK_STR(bi.name, "neu.csv");
    CHECK_EQ(bk_current(g_bk, core, sizeof core), 2);
    CHECK_STR(get("bk/2/data/tanken.csv"), "2026;2\n");
    CHECK_EQ(bk_restorable(g_ca, g_bk, core, sizeof core), 0);
}

static void t_boot(void) {
    static st_view v;
    boot_ops o = ops();
    char p[300];
    /* Backup schlaegt (noch) fehl: Meldung mit Knopf, Druecken beendet, Freigabe fuer Aenderungen gab es, aber kein Menue */
    g_press_at = 9000;
    o.updates = f_updates;
    r_upd = 1;
    CHECK_EQ(boot_run(&o, &v), BOOT_BACKUP);
    r_upd = 0;
    CHECK_EQ(v.button, 1);
    CHECK_EQ(v.end, SE_FAIL);
    CHECK_EQ(g_presses, 1);
    /* Start-Stick: Backup-Fehler ist nur ein Hinweis */
    o = ops();
    o.must_backup = 0;
    CHECK_EQ(boot_run(&o, &v), BOOT_OK);
    fmt_s(p, sizeof p, "%s/bk/1/data/neu.csv/x", g_d); rmdir(p);
    fmt_s(p, sizeof p, "%s/bk/1/data/neu.csv", g_d); rmdir(p);
    /* alles gut: jeder Schritt war als "laeuft" zu sehen, dann Menue */
    o = ops();
    CHECK_EQ(boot_run(&o, &v), BOOT_OK);
    CHECK(g_ok == 1 && g_nchecked == 1);
    CHECK_EQ(v.end, SE_OK);
    CHECK(strstr(g_seen, "hmi ") && strstr(g_seen, "layout ") && strstr(g_seen, "knob ") && strstr(g_seen, "backup "));
    /* Rueckkehr nach Installation: ohne Wartezeit und ohne Backup */
    o = ops();
    o.quick = 1;
    CHECK_EQ(boot_run(&o, &v), BOOT_OK);
    CHECK_EQ(g_ms, 1000);
    CHECK(!strstr(g_seen, "backup"));
    /* Updates: erst nach dem Backup; bei Fehler, Rueckkehr oder fehlendem Backup keine */
    o = ops();
    o.updates = f_updates;
    r_upd = 1;
    CHECK_EQ(boot_run(&o, &v), BOOT_UPDATE);
    CHECK(strstr(g_seen, "backup ") != 0);
    CHECK_STR(v.code, "update");
    r_upd = 0;
    CHECK_EQ(boot_run(&o, &v), BOOT_OK);
    r_upd = -1;
    CHECK_EQ(boot_run(&o, &v), BOOT_OK);
    r_upd = 1;
    o.quick = 1;
    CHECK_EQ(boot_run(&o, &v), BOOT_OK);
    /* nicht kompatibel: Meldung bleibt stehen, schliesst nach 60 s von selbst (Knopf nicht lesbar) */
    o = ops();
    r_hmi = -1;
    CHECK_EQ(boot_run(&o, &v), BOOT_HMI);
    CHECK(g_ok == 0 && g_nchecked == 1 && v.button == 0);
    CHECK_NEAR(g_ms, 61000, 700);
    o = ops();
    r_layout = -1;
    g_unplug_at = 5000; /* Stick abziehen schliesst sofort */
    CHECK_EQ(boot_run(&o, &v), BOOT_LAYOUT);
    CHECK_NEAR(g_ms, 5000, 200);
    o = ops();
    r_knob = -1;
    CHECK_EQ(boot_run(&o, &v), BOOT_LAYOUT);
    CHECK_STR(v.code, "knob");
    /* Stick waehrend der Pruefung weg */
    o = ops();
    g_unplug_at = 1200;
    CHECK_EQ(boot_run(&o, &v), BOOT_STOP);
}

static void t_same(void) {
    static char big[20001];
    char a[300], b[300];
    fmt_s(a, sizeof a, "%s/a", g_d);
    fmt_s(b, sizeof b, "%s/b", g_d);
    memset(big, 'x', 20000);
    file_write_all(a, big, 20000); file_write_all(b, big, 20000);
    CHECK_EQ(file_same(a, b), 1);
    big[19999] = 'y'; file_write_all(b, big, 20000);
    CHECK_EQ(file_same(a, b), 0);
    file_write_all(b, big, 16384); CHECK_EQ(file_same(a, b), 0);
    file_write_all(a, "", 0); file_write_all(b, "", 0); CHECK_EQ(file_same(a, b), 1);
    unlink(b); CHECK_EQ(file_same(a, b), -1);
}

static void t_parse(void) {
    static st_view v;
    char b[120];
    st_parse(&v, "title=install\nstep=core|wait|\nstep=install:cockpit|wait|\nstep=core|run|\nstep=core|ok|12 KB\nstep=x|quatsch|\nend=fail|test_no|weil\nstep=install:coc");
    CHECK_STR(v.title, "install");
    CHECK_EQ(v.n, 2);
    CHECK_EQ(v.s[0].state, SS_OK);
    CHECK_STR(v.s[0].note, "12 KB");
    CHECK_EQ(v.s[1].state, SS_WAIT);
    CHECK_EQ(v.end, SE_FAIL);
    CHECK_STR(v.detail, "weil");
    st_follow(&v, "title=install\nstep=core|ok|\n"); /* halb geschrieben: alter Stand bleibt */
    CHECK_EQ(v.n, 2);
    st_follow(&v, "title=install\nstep=core|ok|\nstep=install:cockpit|run|\n");
    CHECK_EQ(v.s[1].state, SS_RUN);
    CHECK_STR(st_label(&v, "install:cockpit", b, sizeof b), "cockpit installieren");
}

static void t_summary(void) {
    static pkg_state s;
    char b[100];
    pkg_load(&s, "stick=0.6.0\napp=a|0.2.0\napp=b|0.1.0\napp=c|0.1.0\n", "core=0.5.0\napp=a|0.1.0\napp=b|0.1.0\n", 0, 0);
    CHECK_STR(pkg_summary(&s, b, sizeof b), "2 installiert  ·  1 Updates  ·  1 neu auf dem Stick");
    CHECK_EQ(pkg_select_updates(&s), 1);                        /* nur a: b gleich, c nicht installiert */
    CHECK(pkg_request(&s, b, sizeof b) > 0);
    CHECK_STR(b, "core 0.6.0\nupdate a 0.2.0\n");
    pkg_load(&s, "stick=0.6.0\napp=a|0.1.0\n", "core=0.5.0\napp=a|0.1.0\n", 0, 0);
    CHECK_EQ(pkg_select_updates(&s), 0);
    CHECK(pkg_request(&s, b, sizeof b) > 0);
    CHECK_STR(b, "core 0.6.0\n");                               /* nur das Programm ist neuer */
    pkg_load(&s, "stick=0.6.0\napp=a|0.1.0\napp=c|0.1.0\n", "core=0.7.0\napp=a|0.2.0\n", 0, 0);
    CHECK_EQ(pkg_select_updates(&s), 0);
    CHECK_EQ(pkg_request(&s, b, sizeof b), 0);                  /* CIC neuer als Stick: nie zurueckstufen */
    s.restore = 2;
    CHECK_EQ(pkg_request(&s, b, sizeof b), 10);
    CHECK_STR(b, "restore 2\n");
}

int main(void) {
    char cmd[260];
    str_cpy(g_d, "/tmp/cicboot-XXXXXX", sizeof g_d);
    if (!mkdtemp(g_d)) return 2;
    fmt_s(g_ca, sizeof g_ca, "%s/ca", g_d);
    fmt_s(g_bk, sizeof g_bk, "%s/bk", g_d);
    dirs("ca"); dirs("ca/bin"); dirs("ca/data"); dirs("bk"); dirs("bk/1"); dirs("bk/1/data"); dirs("bk/2"); dirs("bk/2/data");
    t_backup();
    t_boot();
    t_parse();
    t_same();
    t_summary();
    fmt_s(cmd, sizeof cmd, "rm -r '%s'", g_d);
    if (system(cmd) != 0) printf("Aufraeumen: %s\n", g_d);
    TEST_DONE();
}
