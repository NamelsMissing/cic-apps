/* term_pc.c: Telefon-Terminal am PC mit echtem Webserver (nur 127.0.0.1): termsim PORT [SEKUNDEN]
 * Gibt die Adresse samt Schluessel aus. Befehle laufen auf DIESEM Rechner. */
#include "../../apps/telefon/termsrv.h"
#include "../fmt.h"
#include "../host.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

extern const net_ops g_net_pc;
static u32 g_start;

static u32 mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (u32)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
u32 host_ms(void) { return mono() - g_start; }
void host_time(wall_time *t) { memset(t, 0, sizeof *t); }
const char *host_data_dir(void) { return "/tmp"; }
int host_is_cic(void) { return 0; }
int host_app_enabled(const char *id) { (void)id; return 1; }
const char *host_path(int which) { (void)which; return ""; }
const char *host_info(const char *key) { (void)key; return 0; }
int host_overlay(int on) { (void)on; return 0; }
const net_ops *host_net(void) { return &g_net_pc; }

int main(int argc, char **argv) {
    int port = argc > 1 ? atoi(argv[1]) : TS_PORT, secs = argc > 2 ? atoi(argv[2]) : 600, last = -1;
    ts_view v;
    signal(SIGPIPE, SIG_IGN);
    g_start = mono();
    if (ts_start(&g_net_pc, port, 0)) { fprintf(stderr, "termsim: Port %d nicht verfuegbar\n", port); return 2; }
    ts_get(&v, 0);
    printf("http://127.0.0.1:%d/#%s\n", port, v.token);
    fflush(stdout);
    while (host_ms() < (u32)secs * 1000) {
        ts_tick(host_ms());
        ts_get(&v, host_ms());
        if (v.state != last) { printf("state %d\n", v.state); fflush(stdout); last = v.state; }
        usleep(5000);
    }
    ts_stop();
    return 0;
}
