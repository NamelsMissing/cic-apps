/* status.c: siehe status.h */
#include "status.h"
#include "font.h"
#include "fmt.h"
#include "ui.h"

#define ROWS 5
#define ROW_H 50
#define TOP 78

void st_init(st_view *v, const char *title) {
    const char *(*fn)(const char *) = v->app_name;
    int i;
    for (i = 0; i < (int)sizeof *v; i++) ((char *)v)[i] = 0;
    v->app_name = fn;
    str_cpy(v->title, title, sizeof v->title);
}

void st_set(st_view *v, const char *id, int state, const char *note) {
    int i;
    for (i = 0; i < v->n && !str_eq(v->s[i].id, id); i++) {}
    if (i == v->n) {
        if (v->n >= ST_MAXSTEP) return;
        str_cpy(v->s[v->n++].id, id, sizeof v->s[0].id);
        v->s[i].note[0] = 0;
    }
    v->s[i].state = state;
    if (note) str_cpy(v->s[i].note, note, sizeof v->s[i].note);
}

void st_end(st_view *v, int end, const char *code, const char *detail) {
    v->end = end;
    str_cpy(v->code, code ? code : "", sizeof v->code);
    str_cpy(v->detail, detail ? detail : "", sizeof v->detail);
}

/* naechstes Feld bis '|' */
static const char *field(const char *p, char *out, int n) {
    int k = 0;
    while (*p && *p != '|') { if (k < n - 1) out[k++] = *p; p++; }
    out[k] = 0;
    return *p ? p + 1 : p;
}

void st_parse(st_view *v, const char *text) {
    static const char *const names[] = {"wait", "run", "ok", "warn", "fail"};
    char line[200], a[28], b[20];
    const char *p = text, *q;
    st_init(v, "check");
    while (*p) {
        int k = 0, i;
        while (*p && *p != '\n') { if (k < (int)sizeof line - 1 && *p != '\r') line[k++] = *p; p++; }
        if (!*p) break;      /* letzte Zeile noch nicht fertig geschrieben */
        p++;
        line[k] = 0;
        if (str_starts(line, "title=")) str_cpy(v->title, line + 6, sizeof v->title);
        else if (str_starts(line, "step=")) {
            q = field(line + 5, a, sizeof a);
            q = field(q, b, sizeof b);
            for (i = 0; i < 5; i++) if (a[0] && str_eq(b, names[i])) st_set(v, a, i, q);
        } else if (str_starts(line, "end=")) {
            q = field(line + 4, a, sizeof a);
            q = field(q, b, sizeof b);
            st_end(v, str_eq(a, "ok") ? SE_OK : SE_FAIL, b, q);
        }
    }
}

void st_follow(st_view *v, const char *text) {
    static st_view t;
    t.app_name = v->app_name;
    st_parse(&t, text);
    if (t.n == 0 || (t.n < v->n && str_eq(t.title, v->title))) return;
    *v = t;
}

typedef struct { const char *id, *de, *en; } st_text;

const char *st_label(const st_view *v, const char *id, char *buf, int n) {
    static const st_text t[] = {
        {"screen", "Bildschirm 1280x480", "Screen 1280x480"},
        {"hmi", "BMW-Oberfläche gefunden", "BMW interface found"},
        {"layout", "BMW-Software bekannt", "BMW software known"},
        {"knob", "Drehknopf lesbar", "Controller readable"},
        {"data", "Fahrzeugdaten", "Vehicle data"},
        {"disk", "Festplatte", "Hard disk"},
        {"apps", "Installierte Apps", "Installed apps"},
        {"backup", "Backup auf den Stick", "Backup to the stick"},
        {"update", "Updates", "Updates"},
        {"core", "Programm kopieren und vergleichen", "Copy and verify program"},
        {"restore", "Backup zurückspielen", "Restore backup"},
        {"remove", "Alles deinstallieren", "Uninstall everything"},
        {"start", "Eigenes Programm startet", "Own program starts"},
        {"system", "Systemdaten lesen", "Read system data"},
        {"compat", "Kompatibilität prüfen", "Check compatibility"},
        {"flash", "Flash auf den Stick kopieren (nur lesen)", "Copy flash to the stick (read-only)"},
        {"picture", "Testbild", "Test image"},
    };
    int i;
    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++) if (str_eq(t[i].id, id)) return TR(t[i].de, t[i].en);
    for (i = 0; id[i] && id[i] != ':'; i++) {}
    if (id[i] == ':') { /* install:cockpit */
        const char *nm = v->app_name ? v->app_name(id + i + 1) : id + i + 1;
        const char *f = str_starts(id, "uninstall") ? TR("%s deinstallieren", "Uninstall %s")
                      : str_starts(id, "update") ? TR("%s aktualisieren", "Update %s") : TR("%s installieren", "Install %s");
        fmt_s(buf, n, f, nm);
        return buf;
    }
    return id;
}

void st_msg(const char *code, const char **title, const char **text) {
    static const struct { const char *c, *t_de, *t_en, *x_de, *x_en; } m[] = {
        {"ready", "Alles bereit", "Ready", "Das Menü wird geöffnet.", "Opening the menu."},
        {"update", "Updates gefunden", "Updates found", "Installierte Apps werden jetzt aktualisiert.", "Installed apps are being updated now."},
        {"picture", "Testbild folgt", "Test image follows", "15 Sekunden Farbbalken, danach das Ergebnis.", "15 seconds of colour bars, then the result."},
        {"done", "Fertig", "Done", "Ergebnis folgt im Menü.", "The menu shows the result."},
        {"hmi", "CIC nicht kompatibel", "CIC not compatible", "BMW-Oberfläche nicht gefunden. Es wurde nichts geändert.", "BMW interface not found. Nothing was changed."},
        {"layout", "CIC nicht kompatibel", "CIC not compatible", "Diese BMW-Software ist unbekannt. Es wurde nichts geändert.", "This BMW software is unknown. Nothing was changed."},
        {"knob", "CIC nicht kompatibel", "CIC not compatible", "Drehknopf nicht gefunden. Es wurde nichts geändert.", "Controller not found. Nothing was changed."},
        {"backup", "Backup fehlgeschlagen", "Backup failed", "Stick voll oder schreibgeschützt? Es wurde nichts geändert.", "Stick full or write-protected? Nothing was changed."},
        {"test_ok", "Test fertig: CIC passt", "Test done: CIC is compatible", "Stick abziehen und den Ordner CICAPPS/LOG aufheben.", "Remove the stick and keep the folder CICAPPS/LOG."},
        {"test_no", "Test fertig: CIC passt noch nicht", "Test done: CIC not supported yet", "Stick abziehen und den Ordner CICAPPS/LOG aufheben.", "Remove the stick and keep the folder CICAPPS/LOG."},
    };
    int i;
    for (i = 0; i < (int)(sizeof m / sizeof m[0]); i++)
        if (str_eq(m[i].c, code)) { *title = TR(m[i].t_de, m[i].t_en); *text = TR(m[i].x_de, m[i].x_en); return; }
    *title = TR("Abgebrochen", "Stopped");
    *text = TR("Siehe CICAPPS/LOG auf dem Stick.", "See CICAPPS/LOG on the stick.");
}

static void mark(canvas *c, int x, int y, int state, u32 now) {
    int a;
    switch (state) {
    case SS_RUN:
        a = (int)(now * 3 % 3600);
        cv_ring(c, x, y, 14, 10, COL_LINE);
        cv_arc(c, x, y, 14, 10, a, a + 1100, COL_ACCENT2);
        break;
    case SS_OK:
        cv_disc(c, x, y, 14, COL_OK);
        cv_line(c, x - 6, y, x - 2, y + 5, 3, COL_BG);
        cv_line(c, x - 2, y + 5, x + 7, y - 5, 3, COL_BG);
        break;
    case SS_WARN:
        cv_disc(c, x, y, 14, COL_WARN);
        cv_line(c, x, y - 7, x, y + 2, 3, COL_BG);
        cv_disc(c, x, y + 7, 2, COL_BG);
        break;
    case SS_FAIL:
        cv_disc(c, x, y, 14, COL_BAD);
        cv_line(c, x - 5, y - 5, x + 5, y + 5, 3, COL_TEXT);
        cv_line(c, x - 5, y + 5, x + 5, y - 5, 3, COL_TEXT);
        break;
    default: cv_ring(c, x, y, 14, 12, COL_FAINT);
    }
}

void st_draw(canvas *c, const st_view *v, u32 now) {
    char b[120];
    const char *title, *mt, *mx;
    int i, cur = 0, done = 0, top, y;
    cv_unclip(c);
    cv_fill(c, COL_BG);
    title = str_eq(v->title, "install") ? TR("Änderungen werden ausgeführt", "Running the changes")
          : str_eq(v->title, "test") ? TR("CIC-Test", "CIC test") : TR("CIC wird geprüft", "Checking the CIC");
    cv_rect(c, 0, 0, c->w, 62, COL_PANEL);
    cv_rect(c, 0, 0, 6, 62, COL_ACCENT);
    txt_draw_vc(c, F_TITLE, 28, 0, 62, title, COL_TEXT, AL_LEFT);
    txt_draw_vc(c, F_BODY, c->w - 28, 0, 62, "CIC Apps", COL_DIM, AL_RIGHT);
    for (i = 0; i < v->n; i++) {
        if (v->s[i].state >= SS_OK) done++;
        if (v->s[i].state != SS_WAIT) cur = i;
    }
    top = cur - ROWS + 2;           /* laufender Schritt und der naechste bleiben sichtbar */
    if (top > v->n - ROWS) top = v->n - ROWS;
    if (top < 0) top = 0;
    for (i = 0; i < ROWS && top + i < v->n; i++) {
        const st_step *s = &v->s[top + i];
        u32 col = s->state == SS_WAIT ? COL_FAINT : COL_TEXT;
        y = TOP + i * ROW_H;
        cv_rrect(c, 30, y, c->w - 60, ROW_H - 6, 10, s->state == SS_RUN ? COL_PANEL2 : COL_PANEL);
        mark(c, 60, y + (ROW_H - 6) / 2, s->state, now);
        txt_draw_vc(c, F_BODYB, 92, y, ROW_H - 6, st_label(v, s->id, b, sizeof b), col, AL_LEFT);
        if (s->note[0]) {
            int lw = txt_width(F_BODYB, st_label(v, s->id, b, sizeof b));
            txt_draw_max(c, F_BODY, c->w - 50, y + (ROW_H - 6 - txt_height(F_BODY)) / 2, c->w - 180 - lw, s->note,
                         s->state == SS_WARN ? COL_WARN : s->state == SS_FAIL ? COL_BAD : COL_DIM, AL_RIGHT);
        }
    }
    y = TOP + ROWS * ROW_H + 8;
    if (v->end == SE_NONE) {
        int w = c->w - 60, fw = v->n ? w * done / v->n : 0;
        cv_rrect(c, 30, y + 10, w, 12, 6, COL_PANEL2);
        if (fw > 12) cv_rrect(c, 30, y + 10, fw, 12, 6, COL_ACCENT2);
        fmt_s(b, sizeof b, TR("Schritt %d von %d", "Step %d of %d"), done < v->n ? done + 1 : v->n, v->n);
        txt_draw(c, F_BODY, 30, y + 34, b, COL_DIM, AL_LEFT);
        txt_draw(c, F_BODY, c->w - 30, y + 34, TR("Stick nicht abziehen", "Do not remove the stick"), COL_WARN, AL_RIGHT);
        return;
    }
    st_msg(v->code, &mt, &mx);
    cv_rrect(c, 30, y, c->w - 60, 122, 14, COL_PANEL2);
    cv_rrect(c, 30, y, 8, 122, 4, v->end == SE_OK ? COL_OK : COL_BAD);
    txt_draw(c, F_TITLE, 60, y + 10, mt, v->end == SE_OK ? COL_OK : COL_BAD, AL_LEFT);
    txt_draw_max(c, F_BODY, 60, y + 52, 850, mx, COL_TEXT, AL_LEFT);
    if (v->detail[0]) txt_draw_max(c, F_SMALL, 60, y + 88, 850, v->detail, COL_DIM, AL_LEFT);
    if (v->button) {
        cv_rrect(c, c->w - 330, y + 14, 270, 56, 12, COL_ACCENT);
        txt_draw_vc(c, F_BODYB, c->w - 195, y + 14, 56, TR("Beenden", "Exit"), COL_TEXT, AL_CENTER);
    } else if (v->left_s > 0) {
        txt_draw_vc(c, F_BODYB, c->w - 60, y + 14, 56, TR("Beenden: Stick abziehen", "Exit: remove the stick"), COL_TEXT, AL_RIGHT);
    }
    if (v->left_s > 0) {
        fmt_s(b, sizeof b, TR("schließt von selbst in %d s", "closes by itself in %d s"), v->left_s);
        txt_draw(c, F_SMALL, c->w - 60, y + 88, b, COL_DIM, AL_RIGHT);
    }
}
