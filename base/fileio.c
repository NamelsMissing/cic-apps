/* fileio.c: kleine Dateihilfen. Auf dem Stick (FAT32) geht rename(); in /tmp des CIC nicht immer -
 * darum faellt file_write_all auf direktes Schreiben zurueck. */
#include "fileio.h"
#include "fmt.h"
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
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

int file_same(const char *a, const char *b) {
    static char x[8192], y[8192];
    int fa = open(a, O_RDONLY), fb = open(b, O_RDONLY), same = -1;
    while (fa >= 0 && fb >= 0) {
        int n = 0, m = 0, r = 1, i;
        while (n < (int)sizeof x && (r = (int)read(fa, x + n, sizeof x - (unsigned)n)) > 0) n += r;
        if (r < 0) break;
        while (m < (int)sizeof y && (r = (int)read(fb, y + m, sizeof y - (unsigned)m)) > 0) m += r;
        if (r < 0) break;
        for (i = 0; i < n && i < m && x[i] == y[i]; i++) {}
        if (n != m || i != n) { same = 0; break; }
        if (n < (int)sizeof x) { same = 1; break; }
    }
    if (fa >= 0) close(fa);
    if (fb >= 0) close(fb);
    return same;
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

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static int ends_with(const char *s, const char *ext) {
    int n = str_len(s), m = str_len(ext), i;
    if (m > n) return 0;
    for (i = 0; i < m; i++) if (lower(s[n - m + i]) != lower(ext[i])) return 0;
    return 1;
}

int dir_list(const char *dir, const char *ext, char names[][DIR_NAME], int max) {
    DIR *d = opendir(dir);
    struct dirent *e;
    int n = 0, i, j;
    if (!d) return -1;
    while ((e = readdir(d)) != 0 && n < max) {
        if (e->d_name[0] == '.' || !ends_with(e->d_name, ext) || str_len(e->d_name) >= DIR_NAME) continue;
        str_cpy(names[n++], e->d_name, DIR_NAME);
    }
    closedir(d);
    for (i = 1; i < n; i++) /* Einfuegesortierung */
        for (j = i; j > 0; j--) {
            char tmp[DIR_NAME];
            int k = 0;
            while (names[j - 1][k] && lower(names[j - 1][k]) == lower(names[j][k])) k++;
            if (lower(names[j - 1][k]) <= lower(names[j][k])) break;
            str_cpy(tmp, names[j], DIR_NAME);
            str_cpy(names[j], names[j - 1], DIR_NAME);
            str_cpy(names[j - 1], tmp, DIR_NAME);
        }
    return n;
}

unsigned char *file_load(const char *path, int max, int *len) {
    int fd = open(path, O_RDONLY), got = 0, r, cap;
    unsigned char *buf;
    off_t end;
    *len = 0;
    if (fd < 0) return 0;
    end = lseek(fd, 0, SEEK_END);
    if (end <= 0 || end > max || lseek(fd, 0, SEEK_SET) != 0) { close(fd); return 0; }
    cap = (int)end;
    buf = (unsigned char *)malloc((unsigned)cap);
    if (!buf) { close(fd); return 0; }
    while (got < cap && (r = (int)read(fd, buf + got, (unsigned)(cap - got))) > 0) got += r;
    close(fd);
    if (got != cap) { free(buf); return 0; }
    *len = got;
    return buf;
}
