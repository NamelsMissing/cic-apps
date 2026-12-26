/* backup.c: siehe backup.h */
#include "backup.h"
#include "fileio.h"
#include "fmt.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAXF 256 /* Fault Codes legt je Loeschen eine CSV an */
#define MAXSIZE (16 * 1024 * 1024)

static char g_names[MAXF + 1][DIR_NAME];

/* ganze Datei; leere Datei: 1 Byte Speicher, Laenge 0. 0 = nicht lesbar */
static char *load(const char *path, int *len) {
    char b[2];
    char *p = (char *)file_load(path, MAXSIZE, len);
    if (p) return p;
    *len = 0;
    return file_read_all(path, b, sizeof b) == 0 ? (char *)malloc(1) : 0;
}

/* 1 = Dateien gleich */
static int same(const char *a, const char *b) {
    int la, lb, r;
    char *x = load(a, &la), *y;
    if (!x) return 0;
    y = load(b, &lb);
    r = y && la == lb && memcmp(x, y, (unsigned)la) == 0;
    free(x);
    if (y) free(y);
    return r;
}

static int copy(const char *from, const char *to, int *len) {
    char *p = load(from, len);
    int rc;
    if (!p) return BK_E_READ;
    rc = file_write_all(to, p, *len) == 0 ? BK_OK : BK_E_WRITE;
    free(p);
    if (rc == BK_OK && !same(from, to)) rc = BK_E_WRITE; /* zurueckgelesen und verglichen */
    return rc;
}

int bk_current(const char *dir, char *core, int n) {
    static kv k;
    char p[256];
    int s;
    path_join(p, sizeof p, dir, "CURRENT.TXT");
    if (n > 0) core[0] = 0;
    if (kv_load(&k, p) != 0) return 0;
    s = kv_geti(&k, "slot", 0);
    if (s != 1 && s != 2) return 0;
    str_cpy(core, kv_get(&k, "core", ""), n);
    return s;
}

/* Datei i von nd + 2: Programm, Daten, zuletzt INSTALLED.TXT */
static void paths(int i, int nd, const char *ca, const char *slot, char *from, char *to, int n) {
    if (i == 0) { path_join(from, n, ca, "bin/cicapps"); path_join(to, n, slot, "cicapps"); }
    else if (i <= nd) { fmt_s(from, n, "%s/data/%s", ca, g_names[i - 1]); fmt_s(to, n, "%s/data/%s", slot, g_names[i - 1]); }
    else { path_join(from, n, ca, "INSTALLED.TXT"); path_join(to, n, slot, "INSTALLED.TXT"); }
}

static int unchanged(const char *ca, const char *slot, int nd) {
    static char old[MAXF + 1][DIR_NAME];
    char from[256], to[256], d[256];
    int i, n;
    path_join(d, sizeof d, slot, "data");
    n = dir_list(d, "", old, MAXF + 1);
    if (n != nd) return 0;
    for (i = 0; i < nd + 2; i++) {
        paths(i, nd, ca, slot, from, to, sizeof from);
        if (!same(from, to)) return 0;
    }
    return 1;
}

int bk_restorable(const char *ca, const char *dir, char *core, int n) {
    static kv k;
    char p[256];
    int s = bk_current(dir, core, n);
    if (!s) return 0;
    path_join(p, sizeof p, ca, "INSTALLED.TXT");
    if (file_exists(p)) s = s == 1 ? 2 : 1;
    fmt_s(p, sizeof p, "%s/%d/INSTALLED.TXT", dir, s);
    if (kv_load(&k, p) != 0) { if (n > 0) core[0] = 0; return 0; }
    str_cpy(core, kv_get(&k, "core", "?"), n);
    return s;
}

int bk_run(const char *ca, const char *dir, bk_info *info, void (*progress)(int done, int total)) {
    static kv inst;
    static char old[MAXF + 1][DIR_NAME];
    char from[256], to[256], slot[200], core[24], txt[96];
    int nd, cur, i, n, len, rc;
    info->files = info->bytes = 0;
    info->name[0] = 0;
    path_join(from, sizeof from, ca, "INSTALLED.TXT");
    if (!file_exists(from)) return BK_NOTHING;
    if (kv_load(&inst, from) != 0) return BK_E_READ;
    path_join(from, sizeof from, ca, "data");
    nd = dir_list(from, "", g_names, MAXF + 1);
    if (nd < 0) nd = 0;
    if (nd > MAXF) return BK_E_MANY;
    cur = bk_current(dir, core, sizeof core);
    if (cur) {
        fmt_s(slot, sizeof slot, "%s/%d", dir, cur);
        if (unchanged(ca, slot, nd)) { info->files = nd + 2; return BK_SAME; }
    }
    fmt_s(slot, sizeof slot, "%s/%d", dir, cur == 1 ? 2 : 1);
    path_join(to, sizeof to, slot, "INSTALLED.TXT"); /* Platz gilt ab jetzt als unvollstaendig */
    unlink(to);
    if (file_exists(to)) { str_cpy(info->name, "INSTALLED.TXT", sizeof info->name); return BK_E_WRITE; }
    path_join(from, sizeof from, slot, "data"); /* alte Dateien im Zielplatz entfernen */
    n = dir_list(from, "", old, MAXF + 1);
    for (i = 0; i < n; i++) { fmt_s(to, sizeof to, "%s/%s", from, old[i]); unlink(to); }
    for (i = 0; i < nd + 2; i++) {
        if (progress) progress(i, nd + 2);
        paths(i, nd, ca, slot, from, to, sizeof from);
        if ((rc = copy(from, to, &len)) != BK_OK) {
            str_cpy(info->name, i == 0 ? "cicapps" : i <= nd ? g_names[i - 1] : "INSTALLED.TXT", sizeof info->name);
            return rc;
        }
        info->files++;
        info->bytes += len;
    }
    fmt_s(txt, sizeof txt, "slot=%d\ncore=%s\nfiles=%d\n", cur == 1 ? 2 : 1, kv_get(&inst, "core", "?"), info->files);
    path_join(to, sizeof to, dir, "CURRENT.TXT");
    if (file_write_all(to, txt, str_len(txt)) != 0) { str_cpy(info->name, "CURRENT.TXT", sizeof info->name); return BK_E_WRITE; }
    return BK_OK;
}
