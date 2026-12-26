/* main_pc.c: PC-Vorschau "cicsim". Laeuft ohne Bildschirm: simulierte Zeit, Eingaben aus einem Skript,
 * Bilder als PPM (1280x480). So entstehen die Vorschaubilder fuer den Store und die Tests.
 *
 *   cicsim [--app ID] [--src sim|none] [--scn parked|city|highway|launch|regen|cold]
 *          [--time "2026-12-25 14:30"] [--data DIR] [--info FILE] [--enable id,id,...]
 *          [--lang de|en] [--stickman MANIFEST] [--inst INSTALLED.TXT] [--result install.res]   (Auftrag: DATA/install.req)
 *          --out DIR --script "wait 500; turn 2; press; shot name; ..."
 *   cicsim --icon ID SIZE FILE.ppm
 *   cicsim [--lang de|en] --status VERLAUF FILE.ppm [knopf]   Status-Bildschirm aus einer Verlaufsdatei (status.h)
 *
 * Skriptbefehle: wait MS | turn N | press | back | long | tilt up|down|left|right | shot NAME | scn NAME
 */
#include "../app.h"
#include "../fileio.h"
#include "../fmt.h"
#include "../host.h"
#include "../icon.h"
#include "../log.h"
#include "../net.h"
#include "../status.h"
#include "../vdata.h"
#include "../vdiag.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static u32 g_ms;
static wall_time g_base;
static char g_data[256] = "preview-data";
static char g_enable[1024], g_stickman[256], g_instfile[256], g_req[300], g_res[256], g_pics[300], g_bk[300];
static kv g_info;
static u32 g_fb[CIC_W * CIC_H];

u32 host_ms(void) { return g_ms; }
int host_is_cic(void) { return 0; }
const char *host_data_dir(void) { return g_data; }
int host_overlay(int on) { (void)on; return 1; }

const char *host_info(const char *key) { return kv_get(&g_info, key, 0); }

/* gespieltes Netzwerk fuer die Bilder: niemand verbindet sich. Echter Server am PC: base/pc/term_pc.c */
static int sn_listen(int port) { (void)port; return 1; }
static int sn_accept(int fd) { (void)fd; return -1; }
static void sn_close(int fd) { (void)fd; }
static const char *sn_addr(void) { const char *a = host_info("net_addr"); return a ? a : ""; }
static void sn_entropy(u8 out[32]) { memset(out, 7, 32); }
static const char *sn_error(void) { return "-"; }
const net_ops *host_net(void) {
    static net_ops n;
    n.listen = sn_listen; n.accept = sn_accept; n.close = sn_close;
    n.addr = sn_addr; n.entropy = sn_entropy; n.error = sn_error;
    return &n;
}

static int in_manifest(const char *path, const char *id) {
    char buf[4096], pat[40];
    if (!path[0] || file_read_all(path, buf, sizeof buf) < 0) return 0;
    fmt_s(pat, sizeof pat, "app=%s|", id);
    return strstr(buf, pat) != 0;
}

const char *host_path(int which) {
    return which == HP_BACKUP ? g_bk : which == HP_STICK_MANIFEST ? g_stickman : which == HP_INSTALLED ? g_instfile : which == HP_REQUEST ? g_req : which == HP_PICTURES ? g_pics : g_res;
}

int host_app_enabled(const char *id) {
    char tmp[1024], *p, *tok;
    if (g_stickman[0] || g_instfile[0]) return in_manifest(g_stickman, id) || in_manifest(g_instfile, id);
    if (!g_enable[0]) return 1;
    str_cpy(tmp, g_enable, sizeof tmp);
    for (p = tmp; (tok = strtok(p, ",")) != 0; p = 0) if (str_eq(tok, id)) return 1;
    return 0;
}

static int days_in(int y, int m) {
    static const int d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && ((y % 4 == 0 && y % 100) || y % 400 == 0) ? 29 : d[m - 1];
}

static int weekday(int y, int m, int d) { /* 0 = Sonntag */
    static const int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y--;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

void host_time(wall_time *t) {
    u32 s = g_ms / 1000;
    *t = g_base;
    t->sec += (int)(s % 60);
    t->min += (int)((s / 60) % 60);
    t->hour += (int)(s / 3600);
    if (t->sec >= 60) { t->sec -= 60; t->min++; }
    if (t->min >= 60) { t->min -= 60; t->hour++; }
    while (t->hour >= 24) {
        t->hour -= 24;
        if (++t->day > days_in(t->year, t->mon)) { t->day = 1; if (++t->mon > 12) { t->mon = 1; t->year++; } }
    }
    t->wday = weekday(t->year, t->mon, t->day);
    t->valid = 1;
}

static int write_ppm(const char *path, const u32 *px, int w, int h) {
    FILE *f = fopen(path, "wb");
    int i;
    if (!f) { fprintf(stderr, "cicsim: %s nicht schreibbar\n", path); return -1; }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (i = 0; i < w * h; i++) {
        unsigned char rgb[3];
        rgb[0] = (unsigned char)(px[i] >> 16);
        rgb[1] = (unsigned char)(px[i] >> 8);
        rgb[2] = (unsigned char)px[i];
        fwrite(rgb, 1, 3, f);
    }
    return fclose(f);
}

static int scn_of(const char *s) {
    static const char *const n[SIM_COUNT] = {"parked", "city", "highway", "launch", "regen", "cold", "dyno"};
    int i;
    for (i = 0; i < SIM_COUNT; i++) if (str_eq(n[i], s)) return i;
    return -1;
}

static void step_to(u32 target) {
    while (g_ms < target && !shell_exit()) {
        g_ms += 20;
        vdata_update(g_ms);
        shell_tick(g_ms);
    }
}

static void send(int type, int v) {
    ev e;
    e.type = type;
    e.v = v;
    shell_event(&e, g_ms);
    vdata_update(g_ms);
    shell_tick(g_ms);
}

static int run_script(const char *script, const char *out) {
    char buf[8192], *p, *cmd;
    canvas c;
    int shots = 0;
    cv_init(&c, g_fb, CIC_W, CIC_H);
    str_cpy(buf, script, sizeof buf);
    for (p = buf; (cmd = strtok(p, ";\n")) != 0; p = 0) {
        char a[64] = "", b[64] = "";
        while (*cmd == ' ') cmd++;
        if (!*cmd) continue;
        sscanf(cmd, "%63s %63s", a, b);
        if (str_eq(a, "wait")) step_to(g_ms + (u32)atoi(b));
        else if (str_eq(a, "turn")) send(EV_TURN, atoi(b));
        else if (str_eq(a, "press")) send(EV_PRESS, 0);
        else if (str_eq(a, "back")) send(EV_BACK, 0);
        else if (str_eq(a, "long")) send(EV_BACK, 0);
        else if (str_eq(a, "tilt")) send(EV_TILT, str_eq(b, "up") ? TILT_UP : str_eq(b, "down") ? TILT_DOWN : str_eq(b, "left") ? TILT_LEFT : TILT_RIGHT);
        else if (str_eq(a, "scn")) { int s = scn_of(b); if (s >= 0) vdata_init(VSRC_SIM, s); }
        else if (str_eq(a, "noxdrive")) vdiag_sim_reset(0);
        else if (str_eq(a, "shot")) {
            char path[512];
            shell_draw(&c);
            fmt_s(path, sizeof path, "%s/%s.ppm", out, b);
            if (write_ppm(path, g_fb, CIC_W, CIC_H) != 0) return 2;
            shots++;
        } else { fprintf(stderr, "cicsim: unbekannter Befehl '%s'\n", a); return 2; }
        if (shell_exit() && !str_eq(a, "shot")) {
            printf("exit %s\n", shell_exit_name(shell_exit()));
        }
    }
    shell_stop_all();
    printf("shots %d exit %s\n", shots, shell_exit_name(shell_exit()));
    return 0;
}

static int do_icon(const char *id, int size, const char *file) {
    static u32 buf[512 * 512], argb[512 * 512];
    const app_def *a = app_find(id);
    int i;
    if (!a || !a->icon || size <= 0 || size > 512) { fprintf(stderr, "cicsim: kein Symbol fuer %s\n", id); return 2; }
    if (icon_render(a->icon, size, argb) != 0) return 2;
    for (i = 0; i < size * size; i++) buf[i] = rgb_mix(0x131920, argb[i] & 0xffffff, (int)(argb[i] >> 24) + (int)(argb[i] >> 31));
    return write_ppm(file, buf, size, size) ? 2 : 0;
}

static const char *app_name_of(const char *id) { const app_def *a = app_find(id); return a ? a->name : id; }

static int do_status(const char *in, const char *file, int button) {
    static st_view v;
    static char buf[8192];
    canvas c;
    if (file_read_all(in, buf, sizeof buf) < 0) return 2;
    v.app_name = app_name_of;
    st_parse(&v, buf);
    v.button = button;
    if (v.end == SE_FAIL) v.left_s = 57;
    cv_init(&c, g_fb, CIC_W, CIC_H);
    st_draw(&c, &v, 700);
    return write_ppm(file, g_fb, CIC_W, CIC_H) ? 2 : 0;
}

int main(int argc, char **argv) {
    const char *app = 0, *out = ".", *script = "shot frame", *tm = "2026-12-25 14:30", *info = 0;
    int src = VSRC_SIM, scn = SIM_PARKED, i;
    for (i = 1; i < argc; i++) {
        const char *o = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        if (str_eq(o, "--icon") && i + 3 < argc) return do_icon(argv[i + 1], atoi(argv[i + 2]), argv[i + 3]);
        if (str_eq(o, "--status") && i + 2 < argc) return do_status(argv[i + 1], argv[i + 2], i + 3 < argc);
        if (str_eq(o, "--app")) { app = v; i++; }
        else if (str_eq(o, "--src")) { src = str_eq(v, "none") ? VSRC_NONE : VSRC_SIM; i++; }
        else if (str_eq(o, "--scn")) { scn = scn_of(v); if (scn < 0) { fprintf(stderr, "cicsim: Szenario?\n"); return 2; } i++; }
        else if (str_eq(o, "--time")) { tm = v; i++; }
        else if (str_eq(o, "--data")) { str_cpy(g_data, v, sizeof g_data); i++; }
        else if (str_eq(o, "--info")) { info = v; i++; }
        else if (str_eq(o, "--enable")) { str_cpy(g_enable, v, sizeof g_enable); i++; }
        else if (str_eq(o, "--lang")) { int l = lang_parse(v); if (l < 0) { fprintf(stderr, "cicsim: --lang de|en\n"); return 2; } g_lang = l; i++; }
        else if (str_eq(o, "--stickman")) { str_cpy(g_stickman, v, sizeof g_stickman); i++; }
        else if (str_eq(o, "--inst")) { str_cpy(g_instfile, v, sizeof g_instfile); i++; }
        else if (str_eq(o, "--result")) { str_cpy(g_res, v, sizeof g_res); i++; }
        else if (str_eq(o, "--out")) { out = v; i++; }
        else if (str_eq(o, "--script")) { script = v; i++; }
        else if (str_eq(o, "--list")) {
            for (i = 0; i < g_napps; i++)
                printf("%s|%s|%s|%d|%s\n", g_apps[i]->id, g_apps[i]->name, g_apps[i]->version, g_apps[i]->flags, g_apps[i]->blurb);
            return 0;
        } else { fprintf(stderr, "cicsim: unbekannte Option %s\n", o); return 2; }
    }
    memset(&g_base, 0, sizeof g_base);
    if (sscanf(tm, "%d-%d-%d %d:%d", &g_base.year, &g_base.mon, &g_base.day, &g_base.hour, &g_base.min) != 5) {
        fprintf(stderr, "cicsim: --time \"JJJJ-MM-TT HH:MM\"\n");
        return 2;
    }
    if (info) kv_load(&g_info, info);
    mkdir(g_data, 0755);
    fmt_s(g_req, sizeof g_req, "%s/install.req", g_data);
    fmt_s(g_pics, sizeof g_pics, "%s/bilder", g_data);
    fmt_s(g_bk, sizeof g_bk, "%s/BACKUP", g_data);
    {
        char lp[300];
        fmt_s(lp, sizeof lp, "%s/cicsim.log", g_data);
        log_open(lp, 1 << 20);
    }
    vdata_init(src, scn);
    vdiag_init(src == VSRC_SIM ? VDT_SIM : VDT_NONE);
    vdata_update(0);
    if (app && !app_find(app) && !str_eq(app, "launcher")) { fprintf(stderr, "cicsim: App %s unbekannt\n", app); return 2; }
    shell_init(app && !str_eq(app, "launcher") ? app_find(app) : 0, 0);
    return run_script(script, out);
}
