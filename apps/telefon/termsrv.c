/* termsrv.c: HTTP/1.1-Server mit wenigen festen Adressen, eine Antwort je Verbindung.
 *
 *   GET  /            Webseite
 *   POST /api/pair    Schluessel aus dem QR-Code -> Cookie (Schluessel gilt einmal)
 *   POST /api/run     Befehl starten            GET /api/out?from=N   Ausgabe ab N (X-State, X-Exit, X-Next)
 *   POST /api/stop    Befehl abbrechen          POST /api/file        Pfad -> Einmal-Kennung
 *   GET  /dl/KENNUNG  Datei                     POST /api/bye         Sitzung beenden
 *
 * Schutz: Einmalschluessel (64 Bit), Sperre nach TS_TRIES Fehlversuchen, HttpOnly-Cookie, POST nur mit passendem
 * Origin, Host nur als IP-Adresse (gegen DNS-Rebinding). HTTP ist unverschluesselt: nur im eigenen Netz nutzen. */
#include "termsrv.h"
#include "fmt.h"
#include "log.h"
#include "sha256.h"

#define NCONN 4
#define IN_MAX 4096
#define BODY_MAX 2000
#define CHUNK 6000
#define CONN_MS 15000
#define LINK_MS 60000

typedef struct {
    int fd, used, in_len, hdr_len, answered;
    u32 t_ms;
    char in[IN_MAX + 1];
    char out[CHUNK + 600];
    int out_len, out_pos;
    const char *more; /* danach aus dem Speicher senden (Webseite) */
    int more_len;
    int file;         /* danach aus einer Datei senden, -1 = keine */
    u32 file_left;
} conn;

static const net_ops *N;
static conn g_c[NCONN];
static int g_lfd = -1, g_state, g_fails, g_ncmd, g_run, g_code, g_limit, g_out_n, g_seq;
static u32 g_t0, g_cmd_t0, g_link_t0;
static char g_token[20], g_cookie[36], g_link[20], g_link_path[256], g_last[BODY_MAX + 1];
static char g_out[TS_OUT_MAX];

/* ---- Text ---- */
static char low(char ch) { return ch >= 'A' && ch <= 'Z' ? (char)(ch + 32) : ch; }

static const char *find_ci(const char *s, const char *pat) { /* pat klein geschrieben */
    int i;
    for (; *s; s++) {
        for (i = 0; pat[i] && low(s[i]) == pat[i]; i++) {}
        if (!pat[i]) return s;
    }
    return 0;
}

static int same(const char *a, const char *b, int n) { /* Laufzeit unabhaengig vom Inhalt */
    int i, d = 0;
    for (i = 0; i < n; i++) d |= a[i] ^ b[i];
    return d == 0;
}

static void hex(char *o, const u8 *d, int n) {
    int i;
    for (i = 0; i < n; i++) fmt_s(o + 2 * i, 3, "%02x", d[i]);
}

const char *ts_blocked(const char *c) {
    if (find_ci(c, "fs0") || find_ci(c, "flashctl") || find_ci(c, "flashit")) return "flash";
    if (find_ci(c, "hmimain") && (find_ci(c, "slay") || find_ci(c, "kill"))) return "HmiMain";
    if (find_ci(c, "codingtool set")) return "coding";
    if (find_ci(c, "mount -u")) return "remount";
    if (find_ci(c, "shutdown") || find_ci(c, "reboot")) return "restart";
    return 0;
}

/* ---- Sitzung ---- */
static void keys(void) {
    u8 pool[37], h[32];
    N->entropy(pool);
    g_seq++;
    pool[32] = (u8)g_seq; pool[33] = (u8)(g_seq >> 8);
    pool[34] = (u8)g_t0; pool[35] = (u8)(g_t0 >> 8); pool[36] = (u8)(g_t0 >> 16);
    sha256(pool, sizeof pool, h);
    hex(g_token, h, 8);
    hex(g_cookie, h + 8, 16);
}

static void cmd_abort(void) {
    if (g_run) { N->cmd_kill(); g_run = 0; g_code = -1; }
}

static void drop(conn *c) {
    if (!c->used) return;
    if (c->file >= 0) N->file_close(c->file);
    N->close(c->fd);
    c->used = 0;
}

static void end_session(int state) {
    cmd_abort();
    g_state = state;
    g_token[0] = g_cookie[0] = g_link[0] = 0;
    g_out_n = 0;
}

int ts_start(const net_ops *net, int port, u32 now) {
    int i;
    ts_stop();
    N = net;
    for (i = 0; i < NCONN; i++) g_c[i].used = 0;
    if (!N || (g_lfd = N->listen(port)) < 0) {
        log_line("Telefon-Terminal: Port %d: %s", port, N ? N->error() : "kein Netzwerk");
        g_lfd = -1;
        g_state = TS_ERROR;
        return -1;
    }
    g_t0 = now;
    g_fails = g_ncmd = g_limit = g_code = g_out_n = 0;
    g_last[0] = 0;
    keys();
    g_state = TS_WAIT;
    log_line("Telefon-Terminal: Port %d offen", port);
    return 0;
}

void ts_stop(void) {
    int i;
    if (!N || g_state == TS_OFF) { g_state = TS_OFF; return; }
    end_session(TS_OFF);
    for (i = 0; i < NCONN; i++) drop(&g_c[i]);
    if (g_lfd >= 0) N->close(g_lfd);
    g_lfd = -1;
    log_line("Telefon-Terminal: Ende, %d Befehle", g_ncmd);
}

void ts_get(ts_view *v, u32 now) {
    v->state = g_state;
    v->left_s = g_state == TS_WAIT ? (int)((TS_PAIR_MS - (now - g_t0) + 999) / 1000) : 0;
    v->running = g_run;
    v->commands = g_ncmd;
    v->token = g_token;
    v->last = g_last;
}

/* ---- Antworten ---- */
static void reply(conn *c, int code, const char *type, const char *extra, const char *body, int n) {
    const char *txt = code == 200 ? "OK" : code == 401 ? "Unauthorized" : code == 403 ? "Forbidden" : code == 404 ? "Not Found" : code == 409 ? "Conflict" : code == 413 ? "Too Large" : "Bad Request";
    int i, h = fmt_s(c->out, 600, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nConnection: close\r\nCache-Control: no-store\r\n"
                     "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n%s\r\n", code, txt, type, n, extra);
    c->out_len = IMIN(h, 599);
    for (i = 0; body && i < n && c->out_len < (int)sizeof c->out; i++) c->out[c->out_len++] = body[i];
    c->answered = 1;
}

static void text(conn *c, int code, const char *s) { reply(c, code, "text/plain; charset=utf-8", "", s, str_len(s)); }

/* Kopfzeile name (klein, mit ':'); 0 = fehlt */
static int header(const conn *c, const char *name, char *o, int n) {
    char pat[40];
    const char *p;
    int i = 0;
    fmt_s(pat, sizeof pat, "\n%s", name);
    o[0] = 0;
    p = find_ci(c->in, pat);
    if (!p || p >= c->in + c->hdr_len) return 0;
    p += str_len(pat);
    while (*p == ' ') p++;
    while (p[i] && p[i] != '\r' && p[i] != '\n' && i < n - 1) { o[i] = p[i]; i++; }
    o[i] = 0;
    return 1;
}

static int host_ok(const char *h) { /* nur Ziffern-Adresse */
    if (!*h) return 0;
    for (; *h; h++) if (!((*h >= '0' && *h <= '9') || *h == '.' || *h == ':')) return 0;
    return 1;
}

static int logged_in(const conn *c) {
    char ck[400];
    const char *p;
    if (g_state != TS_PAIRED || !header(c, "cookie:", ck, sizeof ck)) return 0;
    p = find_ci(ck, "cic=");
    return p && str_len(p + 4) >= 32 && same(p + 4, g_cookie, 32);
}

static void do_pair(conn *c, const char *body) {
    char ex[120];
    if (g_state != TS_WAIT) { text(c, 403, g_state == TS_LOCKED ? "locked" : "expired"); return; }
    if (str_len(body) != 16 || !same(body, g_token, 16)) {
        g_fails++;
        log_line("Telefon-Terminal: falscher Schluessel (%d)", g_fails);
        if (g_fails >= TS_TRIES) end_session(TS_LOCKED);
        text(c, 403, "wrong key");
        return;
    }
    g_token[0] = 0;
    g_state = TS_PAIRED;
    log_line("Telefon-Terminal: gekoppelt");
    fmt_s(ex, sizeof ex, "Set-Cookie: cic=%s; Path=/; HttpOnly; SameSite=Strict\r\n", g_cookie);
    reply(c, 200, "text/plain; charset=utf-8", ex, "ok", 2);
}

static void do_run(conn *c, const char *body, u32 now) {
    const char *why;
    if (g_run) { text(c, 409, "busy"); return; }
    if (!body[0]) { text(c, 400, "empty"); return; }
    if ((why = ts_blocked(body)) != 0) {
        char m[60];
        log_line("Telefon-Terminal: gesperrt (%s)", why);
        fmt_s(m, sizeof m, "blocked: %s", why);
        text(c, 403, m);
        return;
    }
    str_cpy(g_last, body, sizeof g_last);
    g_ncmd++;
    g_out_n = g_limit = g_code = 0;
    g_cmd_t0 = now;
    log_line("Befehl %d: %s", g_ncmd, g_last);
    if (N->cmd_start(g_last) != 0) { log_line("Start: %s", N->error()); text(c, 400, "start failed"); return; }
    g_run = 1;
    text(c, 200, "ok");
}

static void do_out(conn *c, const char *query) {
    char ex[160];
    const char *p = find_ci(query, "from=");
    int from = p ? CLAMP(str_atoi(p + 5), 0, g_out_n) : 0, n = IMIN(g_out_n - from, CHUNK);
    fmt_s(ex, sizeof ex, "X-State: %s\r\nX-Exit: %d\r\nX-Next: %d\r\nX-Total: %d\r\n",
          g_run ? "running" : g_limit == 1 ? "limit" : g_limit == 2 ? "timeout" : "done", g_code, from + n, g_out_n);
    reply(c, 200, "application/octet-stream", ex, g_out + from, n);
}

static void do_file(conn *c, const char *body, u32 now) {
    u32 size = 0;
    u8 h[32];
    int fd;
    if (body[0] != '/' || str_len(body) >= (int)sizeof g_link_path || ts_blocked(body)) { text(c, 400, "bad path"); return; }
    if ((fd = N->file_open(body, &size)) < 0) { text(c, 404, "no such file"); return; }
    N->file_close(fd);
    if (size > TS_FILE_MAX) { text(c, 413, "too large"); return; }
    str_cpy(g_link_path, body, sizeof g_link_path);
    N->entropy(h);
    sha256(h, 32, h);
    hex(g_link, h, 8);
    g_link_t0 = now;
    text(c, 200, g_link);
}

static void do_download(conn *c, const char *id, u32 now) {
    char ex[200], name[80];
    const char *p, *b = g_link_path;
    u32 size = 0;
    int i;
    if (!g_link[0] || now - g_link_t0 > LINK_MS || str_len(id) != 16 || !same(id, g_link, 16)) { text(c, 404, "link expired"); return; }
    g_link[0] = 0; /* gilt einmal */
    if ((c->file = N->file_open(g_link_path, &size)) < 0) { text(c, 404, "no such file"); return; }
    for (p = g_link_path; *p; p++) if (*p == '/') b = p + 1;
    for (i = 0; b[i] && i < (int)sizeof name - 1; i++) {
        char ch = low(b[i]);
        name[i] = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '_' ? b[i] : '_';
    }
    name[i] = 0;
    log_line("Datei an Telefon: %s (%u Bytes)", g_link_path, size);
    fmt_s(ex, sizeof ex, "Content-Disposition: attachment; filename=\"%s\"\r\n", name);
    reply(c, 200, "application/octet-stream", ex, 0, (int)size);
    c->file_left = size;
}

static void handle(conn *c, u32 now) {
    char host[64], org[80], want[80], *path, *q, *body = c->in + c->hdr_len;
    int post = str_starts(c->in, "POST "), auth = logged_in(c); /* vor dem Zerlegen: *q = 0 kuerzt c->in */
    header(c, "host:", host, sizeof host);
    header(c, "origin:", org, sizeof org);
    if (!host_ok(host)) { text(c, 400, "host"); return; }
    if (!post && !str_starts(c->in, "GET ")) { text(c, 400, "method"); return; }
    fmt_s(want, sizeof want, "http://%s", host);
    if (post && !str_eq(org, want)) { text(c, 403, "origin"); return; }
    path = c->in + (post ? 5 : 4);
    for (q = path; *q && *q != ' ' && *q != '\r'; q++) {}
    *q = 0;
    if (!post && str_eq(path, "/")) {
        reply(c, 200, "text/html; charset=utf-8",
              "Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; img-src data:\r\n",
              0, g_term_page_len);
        c->more = g_term_page;
        c->more_len = g_term_page_len;
        return;
    }
    if (post && str_eq(path, "/api/pair")) { do_pair(c, body); return; }
    if (!auth) { text(c, 401, "not paired"); return; }
    if (post && str_eq(path, "/api/run")) do_run(c, body, now);
    else if (post && str_eq(path, "/api/stop")) { cmd_abort(); text(c, 200, "ok"); }
    else if (post && str_eq(path, "/api/file")) do_file(c, body, now);
    else if (post && str_eq(path, "/api/bye")) { log_line("Telefon-Terminal: vom Telefon getrennt"); end_session(TS_CLOSED); text(c, 200, "ok"); }
    else if (!post && str_starts(path, "/api/out")) do_out(c, path);
    else if (!post && str_starts(path, "/dl/")) do_download(c, path + 4, now);
    else text(c, 404, "not found");
}

/* ---- Verbindungen ---- */
static void conn_read(conn *c, u32 now) {
    char len[16];
    int i, n = N->recv(c->fd, c->in + c->in_len, IN_MAX - c->in_len);
    if (n == NET_AGAIN) return;
    if (n <= 0) { drop(c); return; }
    for (i = 0; i < n; i++) if (!c->in[c->in_len + i]) { drop(c); return; } /* Nullbytes: kein HTTP */
    c->in_len += n;
    c->in[c->in_len] = 0;
    if (!c->hdr_len) {
        const char *e = find_ci(c->in, "\r\n\r\n");
        if (e) c->hdr_len = (int)(e - c->in) + 4;
    }
    if (c->hdr_len) {
        int need = header(c, "content-length:", len, sizeof len) ? str_atoi(len) : 0;
        if (need < 0 || need > BODY_MAX || c->hdr_len + need > IN_MAX) text(c, 413, "too large");
        else if (c->in_len >= c->hdr_len + need) { c->in[c->hdr_len + need] = 0; handle(c, now); }
    } else if (c->in_len >= IN_MAX) text(c, 413, "too large");
}

static void conn_write(conn *c, u32 now) {
    int k, n;
    for (k = 0; k < 12; k++) {
        if (c->out_pos == c->out_len) {
            c->out_pos = c->out_len = 0;
            if (c->file >= 0 && c->file_left) {
                n = N->file_read(c->file, c->out, (int)IMIN(c->file_left, (u32)sizeof c->out));
                if (n <= 0) { drop(c); return; }
                c->out_len = n;
                c->file_left -= (u32)n;
            } else if (c->more_len) {
                n = N->send(c->fd, c->more, c->more_len);
                if (n == NET_AGAIN) return;
                if (n < 0) { drop(c); return; }
                c->more += n;
                c->more_len -= n;
                c->t_ms = now;
                continue;
            } else { drop(c); return; }
        }
        n = N->send(c->fd, c->out + c->out_pos, c->out_len - c->out_pos);
        if (n == NET_AGAIN) return;
        if (n < 0) { drop(c); return; }
        c->out_pos += n;
        c->t_ms = now;
    }
}

static void cmd_tick(u32 now) {
    int k, n = NET_AGAIN;
    for (k = 0; k < 16 && g_out_n < TS_OUT_MAX; k++) {
        n = N->cmd_read(g_out + g_out_n, IMIN(TS_OUT_MAX - g_out_n, 4096));
        if (n <= 0) break;
        g_out_n += n;
    }
    if (g_out_n >= TS_OUT_MAX) { g_limit = 1; cmd_abort(); return; }
    if (now - g_cmd_t0 > TS_CMD_MS) { g_limit = 2; cmd_abort(); return; }
    /* fertig, sobald die Shell beendet ist und nichts mehr ansteht (ein Dienst im Hintergrund haelt die Leitung offen) */
    if ((n == 0 || n == NET_AGAIN) && N->cmd_wait(&g_code)) {
        while (g_out_n < TS_OUT_MAX && (n = N->cmd_read(g_out + g_out_n, IMIN(TS_OUT_MAX - g_out_n, 4096))) > 0) g_out_n += n;
        g_run = 0;
    }
}

void ts_tick(u32 now) {
    int i, fd;
    if (!N || g_lfd < 0) return;
    if (g_state == TS_WAIT && now - g_t0 >= TS_PAIR_MS) { log_line("Telefon-Terminal: Schluessel abgelaufen"); end_session(TS_EXPIRED); }
    for (i = 0; i < NCONN; i++) {
        conn *c = &g_c[i];
        if (c->used) continue;
        if ((fd = N->accept(g_lfd)) < 0) break;
        c->fd = fd;
        c->used = 1;
        c->in_len = c->hdr_len = c->answered = c->out_len = c->out_pos = c->more_len = 0;
        c->in[0] = 0;
        c->more = 0;
        c->file = -1;
        c->file_left = 0;
        c->t_ms = now;
    }
    if (g_run) cmd_tick(now);
    for (i = 0; i < NCONN; i++) {
        conn *c = &g_c[i];
        if (c->used && !c->answered) conn_read(c, now);
        if (c->used && c->answered) conn_write(c, now);
        if (c->used && now - c->t_ms > CONN_MS) drop(c);
    }
}
