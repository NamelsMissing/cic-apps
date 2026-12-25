/* telefon.c: "Phone Terminal" - Befehle auf dem CIC vom Browser eines Telefons oder Laptops aus.
 * QR-Code scannen, Webseite oeffnet sich. Laeuft nur, solange die App offen ist. Server: termsrv.c.
 * Drehen: Knopf waehlen, Druecken: ausfuehren, Langdruck: zurueck (beendet die Sitzung). */
#include "app.h"
#include "fmt.h"
#include "host.h"
#include "icons.h"
#include "qr.h"
#include "termsrv.h"
#include "ui.h"

#define TF_VERSION "0.1.0"

enum { B_NEW = 0, B_ADDR, B_BACK };
static int g_sel, g_addr, g_started;
static u8 g_qr[QR_MAX * QR_MAX];

static int addr_get(int i, char *o, int n) { /* Adresse i; Rueckgabe Anzahl */
    const char *s = host_net() ? host_net()->addr() : "";
    int cnt = 0;
    o[0] = 0;
    while (*s) {
        int k = 0;
        while (*s == ' ') s++;
        if (!*s) break;
        for (; *s && *s != ' '; s++) if (cnt == i && k < n - 1) o[k++] = *s;
        if (cnt++ == i) o[k] = 0;
    }
    return cnt;
}

static int buttons(int *b) {
    char a[24];
    int n = 0;
    ts_view v;
    ts_get(&v, host_ms());
    b[n++] = B_NEW;
    if (v.state == TS_WAIT && addr_get(0, a, sizeof a) > 1) b[n++] = B_ADDR;
    b[n++] = B_BACK;
    return n;
}

static void t_start(void) { ts_start(host_net(), TS_PORT, host_ms()); }
static void t_open(void) { g_sel = g_addr = g_started = 0; } /* Start erst im Takt: nach der Stand-Abfrage */

static int t_input(const ev *e) {
    int b[3], n = buttons(b);
    char a[24];
    g_sel = CLAMP(g_sel, 0, n - 1);
    if (e->type == EV_BACK) return 0;
    if (e->type == EV_TURN) g_sel = CLAMP(g_sel + (e->v > 0 ? 1 : -1), 0, n - 1);
    else if (e->type == EV_PRESS) {
        ts_view v;
        if (b[g_sel] == B_BACK) return 0;
        if (b[g_sel] == B_ADDR) { g_addr = (g_addr + 1) % addr_get(0, a, sizeof a); return 1; }
        ts_get(&v, host_ms());
        if (v.state == TS_PAIRED) ts_stop();
        else t_start();
        g_sel = 0;
    }
    return 1;
}

static void t_draw(canvas *c) {
    char addr[24], url[80], line[80];
    const char *big, *small = "";
    int b[3], n = buttons(b), i, have = addr_get(g_addr, addr, sizeof addr) > 0, x = 470;
    u32 col = COL_DIM;
    ts_view v;
    ts_get(&v, host_ms());
    cv_fill(c, COL_BG);
    ui_header(c, "Phone Terminal", 0);

    cv_rrect(c, 40, CONTENT_Y + 12, 380, 380, 16, COL_PANEL);
    if (v.state == TS_WAIT && have) {
        fmt_s(url, sizeof url, "http://%s:%d/#%s", addr, TS_PORT, v.token);
        qr_draw(c, g_qr, qr_make(url, g_qr), 48, CONTENT_Y + 20, 364);
    } else icon_phone(c, 130, CONTENT_Y + 102, 200);

    switch (v.state) {
    case TS_WAIT:
        big = have ? TR("QR-Code scannen", "Scan the QR code") : TR("Kein Netzwerk", "No network");
        col = have ? COL_TEXT : COL_WARN;
        fmt_s(line, sizeof line, TR("noch %d:%02d", "%d:%02d left"), v.left_s / 60, v.left_s % 60);
        small = have ? line : TR("ENET-Kabel anschließen und App neu öffnen.", "Connect the ENET cable and reopen the app.");
        break;
    case TS_PAIRED:
        big = TR("Verbunden", "Connected");
        col = COL_OK;
        fmt_s(line, sizeof line, TR("%d Befehle", "%d commands"), v.commands);
        small = v.running ? TR("Befehl läuft ...", "Command running ...") : line;
        break;
    case TS_LOCKED: big = TR("Gesperrt: falscher Schlüssel", "Locked: wrong key"); col = COL_BAD; break;
    case TS_EXPIRED: big = TR("QR-Code abgelaufen", "QR code expired"); col = COL_WARN; break;
    case TS_ERROR: big = TR("Kein Netzwerk", "No network"); col = COL_BAD; small = TR("Details im Protokoll", "Details in the log"); break;
    default: big = TR("Getrennt", "Disconnected"); break;
    }
    txt_draw(c, F_TITLE, x, CONTENT_Y + 24, big, col, AL_LEFT);
    txt_draw(c, F_BODY, x, CONTENT_Y + 76, small, COL_DIM, AL_LEFT);
    if (v.state == TS_WAIT && have) {
        fmt_s(line, sizeof line, "%s:%d", addr, TS_PORT);
        txt_draw(c, F_BODYB, x, CONTENT_Y + 118, line, COL_ACCENT2, AL_LEFT);
    } else if (v.state == TS_PAIRED && v.last[0]) {
        txt_draw_max(c, F_BODYB, x, CONTENT_Y + 118, c->w - x - 40, v.last, COL_ACCENT2, AL_LEFT);
    }
    for (i = 0; i < n; i++) {
        const char *t = b[i] == B_BACK ? TR("Zurück", "Back") : b[i] == B_ADDR ? TR("Andere Adresse", "Other address")
                        : v.state == TS_PAIRED ? TR("Zugriff beenden", "Revoke access") : TR("Neue Sitzung", "New session");
        ui_row(c, x, CONTENT_Y + 184 + i * 68, c->w - x - 40, 60, t, "", i == g_sel, 0);
    }
}

static void t_tick(u32 now) {
    if (!g_started) { g_started = 1; t_start(); }
    ts_tick(now);
}

const app_def g_app_telefon = {"telefon", "Phone Terminal", TF_VERSION,
    "Kommandozeile des CIC im Browser des Telefons.",
    APP_PARKED | APP_ALPHA, t_open, t_input, t_tick, t_draw, ts_stop, 0, icon_phone, ts_stop,
    "Command line for the CIC in your phone's browser."};
