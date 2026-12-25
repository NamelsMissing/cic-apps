/* fileio.c: kleine Dateihilfen. Auf dem Stick (FAT32) geht rename(); in /tmp des CIC nicht immer -
 * darum faellt file_write_all auf direktes Schreiben zurueck. */
#include "fileio.h"
#include "fmt.h"
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int file_read_all(const char *path, char *buf, int max) {
    int fd = open(path, O_RDONLY), got = 0, r;
    if (max <= 0) return -1;
    buf[0] = 0;
    if (fd < 0) return -1;
    while (got < max - 1 && (r = (int)read(fd, buf + got, (unsigned)(max - 1 - got))) > 0) got += r;
    close(fd);
    buf[got] = 0;
    return got;
}

static int write_fd(const char *path, const char *data, int len, int flags) {
    int fd = open(path, flags, 0644), done = 0, r;
    if (fd < 0) return -1;
    while (done < len && (r = (int)write(fd, data + done, (unsigned)(len - done))) > 0) done += r;
    if (close(fd) != 0) return -1;
    return done == len ? 0 : -1;
}

int file_write_all(const char *path, const char *data, int len) {
    char tmp[256];
    fmt_s(tmp, sizeof tmp, "%s.tmp", path);
    if (write_fd(tmp, data, len, O_WRONLY | O_CREAT | O_TRUNC) == 0) {
        if (rename(tmp, path) == 0) return 0;
        unlink(path);
        if (rename(tmp, path) == 0) return 0;
        unlink(tmp);
    }
    return write_fd(path, data, len, O_WRONLY | O_CREAT | O_TRUNC);
}

int file_append(const char *path, const char *data, int len) {
    return write_fd(path, data, len, O_WRONLY | O_CREAT | O_APPEND);
}

int file_exists(const char *path) { return access(path, F_OK) == 0; }

void path_join(char *out, int n, const char *dir, const char *name) { fmt_s(out, n, "%s/%s", dir, name); }

void kv_clear(kv *k) { k->n = 0; }

static void trim(char *s) {
    int n = str_len(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\r' || s[n - 1] == '\t')) s[--n] = 0;
}

void kv_parse(kv *k, const char *text) {
    char line[128];
    const char *p = text;
    kv_clear(k);
    while (*p) {
        int n = 0;
        char *eq;
        while (*p && *p != '\n') { if (n < (int)sizeof line - 1) line[n++] = *p; p++; }
        if (*p) p++;
        line[n] = 0;
        trim(line);
        if (!line[0] || line[0] == '#') continue;
        for (eq = line; *eq && *eq != '='; eq++) {}
        if (!*eq) continue;
        *eq = 0;
        trim(line);
        kv_set(k, line, eq + 1);
    }
}

int kv_load(kv *k, const char *path) {
    char buf[KV_MAX * 100];
    kv_clear(k);
    if (file_read_all(path, buf, sizeof buf) < 0) return -1;
    kv_parse(k, buf);
    return 0;
}

int kv_save(const kv *k, const char *path) {
    char buf[KV_MAX * 100];
    int pos = 0, i;
    for (i = 0; i < k->n; i++)
        pos += fmt_s(buf + pos, (int)sizeof buf - pos, "%s=%s\n", k->it[i].key, k->it[i].val);
    if (pos >= (int)sizeof buf) return -1;
    return file_write_all(path, buf, pos);
}

const char *kv_get(const kv *k, const char *key, const char *def) {
    int i;
    for (i = 0; i < k->n; i++) if (str_eq(k->it[i].key, key)) return k->it[i].val;
    return def;
}

int kv_geti(const kv *k, const char *key, int def) {
    const char *v = kv_get(k, key, 0);
    return v && v[0] ? str_atoi(v) : def;
}

void kv_set(kv *k, const char *key, const char *val) {
    int i;
    for (i = 0; i < k->n; i++)
        if (str_eq(k->it[i].key, key)) { str_cpy(k->it[i].val, val, sizeof k->it[i].val); return; }
    if (k->n >= KV_MAX) return;
    str_cpy(k->it[k->n].key, key, sizeof k->it[k->n].key);
    str_cpy(k->it[k->n].val, val, sizeof k->it[k->n].val);
    k->n++;
}

void kv_seti(kv *k, const char *key, int v) {
    char b[16];
    fmt_s(b, sizeof b, "%d", v);
    kv_set(k, key, b);
}

char *line_next(char **cursor) {
    char *s = *cursor, *e;
    if (!s || !*s) return 0;
    for (e = s; *e && *e != '\n'; e++) {}
    if (*e) { *e = 0; *cursor = e + 1; } else *cursor = e;
    if (e > s && e[-1] == '\r') e[-1] = 0;
    return s;
}

int csv_field(const char *line, char sep, int i, char *out, int n) {
    int k = 0;
    while (i > 0 && *line) { if (*line == sep) i--; line++; }
    if (i > 0) { if (n > 0) out[0] = 0; return -1; }
    while (*line && *line != sep && k < n - 1) out[k++] = *line++;
    if (n > 0) out[k] = 0;
    return k;
}
