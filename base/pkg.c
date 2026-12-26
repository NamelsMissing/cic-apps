/* pkg.c: siehe pkg.h */
#include "pkg.h"
#include "fileio.h"
#include "fmt.h"

int pkg_valid_id(const char *id) {
    int n = 0;
    if (!id || !id[0]) return 0;
    for (; id[n]; n++)
        if (!((id[n] >= 'a' && id[n] <= 'z') || (id[n] >= '0' && id[n] <= '9') || id[n] == '_')) return 0;
    return n < 24;
}

static int valid_ver(const char *v) {
    int n = 0;
    if (!v || !v[0]) return 0;
    for (; v[n]; n++) if (!((v[n] >= '0' && v[n] <= '9') || v[n] == '.')) return 0;
    return n < 16;
}

int ver_cmp(const char *a, const char *b) {
    if (!a[0] || !b[0]) return a[0] ? 1 : b[0] ? -1 : 0;
    while (*a || *b) {
        int x = 0, y = 0;
        while (*a >= '0' && *a <= '9') x = x * 10 + (*a++ - '0');
        while (*b >= '0' && *b <= '9') y = y * 10 + (*b++ - '0');
        if (x != y) return x < y ? -1 : 1;
        if (*a == '.') a++;
        if (*b == '.') b++;
        if ((*a && !(*a >= '0' && *a <= '9')) || (*b && !(*b >= '0' && *b <= '9'))) break;
    }
    return 0;
}

pkg_item *pkg_find(pkg_state *s, const char *id) {
    int i;
    for (i = 0; i < s->n; i++) if (str_eq(s->it[i].id, id)) return &s->it[i];
    return 0;
}

static pkg_item *add(pkg_state *s, const char *id) {
    pkg_item *it = pkg_find(s, id);
    if (it || s->n >= PKG_MAX) return it;
    it = &s->it[s->n++];
    str_cpy(it->id, id, sizeof it->id);
    it->stick_ver[0] = it->inst_ver[0] = 0;
    it->action = PA_NONE;
    return it;
}

/* Zeilen "app=id|ver" und "<kern>=ver" lesen */
static void parse(pkg_state *s, const char *text, int inst, int create) {
    char line[96];
    const char *p = text;
    while (p && *p) {
        int k = 0;
        while (*p && *p != '\n') { if (k < (int)sizeof line - 1) line[k++] = *p; p++; }
        if (*p) p++;
        if (k && line[k - 1] == '\r') k--;
        line[k] = 0;
        if (str_starts(line, "app=")) {
            char id[24], ver[16];
            pkg_item *it;
            csv_field(line + 4, '|', 0, id, sizeof id);
            csv_field(line + 4, '|', 1, ver, sizeof ver);
            if (!pkg_valid_id(id) || !valid_ver(ver)) continue;
            it = create ? add(s, id) : pkg_find(s, id);
            if (!it) continue;
            str_cpy(inst ? it->inst_ver : it->stick_ver, ver, 16);
        } else if (!inst && str_starts(line, "stick=") && valid_ver(line + 6)) str_cpy(s->stick_core, line + 6, 16);
        else if (inst && str_starts(line, "core=") && valid_ver(line + 5)) str_cpy(s->inst_core, line + 5, 16);
    }
}

static void status_of(pkg_item *it) {
    if (!it->inst_ver[0]) it->status = PK_STICK_ONLY;
    else if (!it->stick_ver[0]) it->status = PK_INST_ONLY;
    else {
        int c = ver_cmp(it->stick_ver, it->inst_ver);
        it->status = c > 0 ? PK_UPDATE : c < 0 ? PK_NEWER : PK_INSTALLED;
    }
}

void pkg_load(pkg_state *s, const char *stick_manifest, const char *installed, const char *const *order, int norder) {
    pkg_state tmp;
    int i;
    s->n = 0;
    s->stick_core[0] = s->inst_core[0] = 0;
    s->uninstall_all = s->restore = s->core_only = 0;
    tmp.n = 0;
    tmp.stick_core[0] = tmp.inst_core[0] = 0;
    /* erst alles einsammeln, dann in Anzeige-Reihenfolge uebernehmen */
    parse(&tmp, stick_manifest, 0, 1);
    parse(&tmp, installed, 1, 1);
    str_cpy(s->stick_core, tmp.stick_core, 16);
    str_cpy(s->inst_core, tmp.inst_core, 16);
    for (i = 0; i < norder; i++) {
        pkg_item *t = pkg_find(&tmp, order[i]);
        if (t) *add(s, t->id) = *t;
    }
    for (i = 0; i < tmp.n; i++) if (!pkg_find(s, tmp.it[i].id)) *add(s, tmp.it[i].id) = tmp.it[i];
    for (i = 0; i < s->n; i++) { s->it[i].action = PA_NONE; status_of(&s->it[i]); }
}

void pkg_cycle(pkg_item *it) {
    switch (it->status) {
    case PK_STICK_ONLY: it->action = it->action == PA_NONE ? PA_INSTALL : PA_NONE; break;
    case PK_UPDATE: it->action = it->action == PA_NONE ? PA_UPDATE : it->action == PA_UPDATE ? PA_UNINSTALL : PA_NONE; break;
    default: it->action = it->action == PA_NONE ? PA_UNINSTALL : PA_NONE; break;
    }
}

void pkg_select_all(pkg_state *s) {
    int i;
    s->uninstall_all = 0;
    for (i = 0; i < s->n; i++) {
        pkg_item *it = &s->it[i];
        it->action = it->status == PK_STICK_ONLY ? PA_INSTALL : it->status == PK_UPDATE ? PA_UPDATE : PA_NONE;
    }
}

int pkg_select_updates(pkg_state *s) {
    int i, n = 0;
    s->uninstall_all = s->restore = 0;
    for (i = 0; i < s->n; i++) {
        s->it[i].action = s->it[i].status == PK_UPDATE ? PA_UPDATE : PA_NONE;
        n += s->it[i].action != PA_NONE;
    }
    s->core_only = s->inst_core[0] && s->stick_core[0] && ver_cmp(s->stick_core, s->inst_core) > 0;
    return n;
}

int pkg_pending(const pkg_state *s) {
    int i, n = s->uninstall_all + (s->restore != 0) + s->core_only;
    for (i = 0; i < s->n; i++) n += s->it[i].action != PA_NONE;
    return n;
}

int pkg_request(const pkg_state *s, char *buf, int n) {
    int pos = 0, i, need_core = s->core_only;
    if (n <= 0) return -1;
    buf[0] = 0;
    if (s->uninstall_all) return fmt_s(buf, n, "uninstall-all\n") < n ? str_len(buf) : -1;
    if (s->restore) return fmt_s(buf, n, "restore %d\n", s->restore) < n ? str_len(buf) : -1;
    for (i = 0; i < s->n; i++) if (s->it[i].action == PA_INSTALL || s->it[i].action == PA_UPDATE) need_core = 1;
    /* Kern: Apps brauchen das Programm des Sticks, wenn keins oder ein aelteres installiert ist */
    if (need_core && s->stick_core[0] && ver_cmp(s->stick_core, s->inst_core) > 0)
        pos += fmt_s(buf + pos, n - pos, "core %s\n", s->stick_core);
    for (i = 0; i < s->n && pos < n; i++) {
        const pkg_item *it = &s->it[i];
        if (it->action == PA_INSTALL) pos += fmt_s(buf + pos, n - pos, "install %s %s\n", it->id, it->stick_ver);
        else if (it->action == PA_UPDATE) pos += fmt_s(buf + pos, n - pos, "update %s %s\n", it->id, it->stick_ver);
        else if (it->action == PA_UNINSTALL) pos += fmt_s(buf + pos, n - pos, "uninstall %s\n", it->id);
    }
    return pos < n ? pos : -1;
}

void pkg_parse_result(const char *text, pkg_result *r) {
    char line[160];
    const char *p = text;
    r->ok = r->err = 0;
    r->first_err[0] = 0;
    while (p && *p) {
        int k = 0;
        while (*p && *p != '\n') { if (k < (int)sizeof line - 1) line[k++] = *p; p++; }
        if (*p) p++;
        line[k] = 0;
        if (str_starts(line, "OK ")) r->ok++;
        else if (str_starts(line, "ERR ")) {
            if (!r->err) str_cpy(r->first_err, line + 4, sizeof r->first_err);
            r->err++;
        }
    }
}

const char *pkg_summary(const pkg_state *s, char *buf, int n) {
    int i, inst = 0, upd = 0, neu = 0;
    for (i = 0; i < s->n; i++) {
        if (s->it[i].inst_ver[0]) inst++;
        if (s->it[i].status == PK_UPDATE) upd++;
        if (s->it[i].status == PK_STICK_ONLY) neu++;
    }
    fmt_s(buf, n, TR("%d installiert  ·  %d Updates  ·  %d neu auf dem Stick", "%d installed  ·  %d updates  ·  %d new on the stick"), inst, upd, neu);
    return buf;
}

const char *pkg_status_text(const pkg_item *it, char *buf, int n) {
    switch (it->status) {
    case PK_STICK_ONLY: fmt_s(buf, n, TR("nicht installiert (Stick %s)", "not installed (stick %s)"), it->stick_ver); break;
    case PK_INSTALLED: fmt_s(buf, n, TR("installiert %s", "installed %s"), it->inst_ver); break;
    case PK_UPDATE: fmt_s(buf, n, "Update %s -> %s", it->inst_ver, it->stick_ver); break;
    case PK_NEWER: fmt_s(buf, n, TR("installiert %s (neuer als Stick)", "installed %s (newer than stick)"), it->inst_ver); break;
    default: fmt_s(buf, n, TR("installiert %s (nicht auf Stick)", "installed %s (not on stick)"), it->inst_ver); break;
    }
    return buf;
}

const char *pkg_action_text(int a) {
    return a == PA_INSTALL ? TR("Installieren", "Install") : a == PA_UPDATE ? TR("Aktualisieren", "Update") : a == PA_UNINSTALL ? TR("Deinstallieren", "Uninstall") : "";
}
