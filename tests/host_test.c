/* host_test.c: Host-Dienste fuer die Tests (Zeit und Datenordner steuerbar). */
#include "host.h"
#include "fmt.h"
#include "net.h"
#include <string.h>

static u32 g_ms;
static char g_dir[256] = "/tmp";
static char g_en[512], g_paths[5][256];

void test_set_ms(unsigned ms) { g_ms = ms; }
void test_set_data_dir(const char *dir) { str_cpy(g_dir, dir, sizeof g_dir); }
void test_set_enabled(const char *csv) { str_cpy(g_en, csv, sizeof g_en); }
void test_set_path(int which, const char *p) { if (which >= 0 && which < 5) str_cpy(g_paths[which], p, 256); }
const char *host_path(int which) { return which >= 0 && which < 5 ? g_paths[which] : ""; }

const net_ops *host_net(void) { return 0; }

u32 host_ms(void) { return g_ms; }
void host_time(wall_time *t) {
    memset(t, 0, sizeof *t);
    t->year = 2026; t->mon = 12; t->day = 25; t->hour = 14; t->min = 30; t->wday = 5; t->valid = 1;
}
const char *host_data_dir(void) { return g_dir; }
int host_is_cic(void) { return 0; }
int host_overlay(int on) { (void)on; return 0; }
const char *host_info(const char *key) { (void)key; return 0; }
int host_app_enabled(const char *id) {
    char pat[40];
    if (!g_en[0]) return 1;
    fmt_s(pat, sizeof pat, ",%s,", id);
    {
        char all[520];
        fmt_s(all, sizeof all, ",%s,", g_en);
        return strstr(all, pat) != 0;
    }
}
