/* log.c: jede Zeile mit Laufzeit in ms; Datei wird je Zeile geoeffnet und geschlossen, damit beim
 * Abziehen des Sticks moeglichst wenig verloren geht. */
#include "log.h"
#include "fileio.h"
#include "fmt.h"
#include "host.h"
#include <stdarg.h>

static char g_path[200];
static int g_max, g_written, g_full;

void log_open(const char *path, int max_bytes) {
    str_cpy(g_path, path ? path : "", sizeof g_path);
    g_max = max_bytes > 0 ? max_bytes : 262144;
    g_written = 0;
    g_full = 0;
}

void log_line(const char *f, ...) {
    char buf[320];
    int n;
    va_list ap;
    if (!g_path[0] || g_full) return;
    n = fmt_s(buf, sizeof buf, "%8u ", host_ms());
    va_start(ap, f);
    n += fmt_v(buf + n, (int)sizeof buf - n - 1, f, ap);
    va_end(ap);
    if (n > (int)sizeof buf - 2) n = (int)sizeof buf - 2;
    buf[n++] = '\n';
    buf[n] = 0;
    if (g_written + n > g_max) {
        const char *m = "LOG VOLL - weitere Zeilen verworfen\n";
        file_append(g_path, m, str_len(m));
        g_full = 1;
        return;
    }
    if (file_append(g_path, buf, n) == 0) g_written += n;
}

void log_close(void) { g_path[0] = 0; }
