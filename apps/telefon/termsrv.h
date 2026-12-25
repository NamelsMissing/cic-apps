/* termsrv.h: kleiner Webserver fuer das Telefon-Terminal. Kennt weder Bildschirm noch Uebertragungsweg:
 * das Netzwerk kommt ueber net_ops (net.h). Ablauf: ts_start -> QR-Code mit Einmalschluessel -> Telefon koppelt
 * sich -> Befehle, Ausgabe, Dateien -> ts_stop oder "Trennen" am Telefon. */
#ifndef TERMSRV_H
#define TERMSRV_H

#include "net.h"

#define TS_PORT 8480
#define TS_PAIR_MS 180000   /* Kopplung: 3 min */
#define TS_CMD_MS 30000     /* laengste Laufzeit eines Befehls */
#define TS_OUT_MAX 61440    /* laengste Ausgabe eines Befehls */
#define TS_FILE_MAX (64 << 20)
#define TS_TRIES 5          /* falsche Schluessel bis zur Sperre */

enum { TS_OFF = 0, TS_WAIT, TS_PAIRED, TS_LOCKED, TS_EXPIRED, TS_CLOSED, TS_ERROR };

typedef struct {
    int state;
    int left_s;       /* TS_WAIT: Restzeit */
    int running;      /* Befehl laeuft */
    int commands;     /* Anzahl in dieser Sitzung */
    const char *token; /* nur TS_WAIT */
    const char *last;  /* letzter Befehl */
} ts_view;

int ts_start(const net_ops *net, int port, u32 now); /* 0 = ok */
void ts_stop(void);
void ts_tick(u32 now);
void ts_get(ts_view *v, u32 now);
/* 0 = erlaubt, sonst Grund. Schutz vor Versehen (Flash, BMW-Oberflaeche, Codierung), keine Sicherheitsgrenze. */
const char *ts_blocked(const char *cmd);

extern const char g_term_page[];
extern const int g_term_page_len;

#endif
