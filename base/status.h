/* status.h: Status-Bildschirm - zeigt immer, was gerade passiert (Pruefung, Backup, Installation, Test).
 * Haengt nur von gfx/font/fmt ab, damit ihn auch das Testprogramm "probe" nutzen kann. */
#ifndef STATUS_H
#define STATUS_H

#include "gfx.h"

enum { SS_WAIT = 0, SS_RUN, SS_OK, SS_WARN, SS_FAIL };
enum { SE_NONE = 0, SE_OK, SE_FAIL };
#define ST_MAXSTEP 32

typedef struct { char id[28]; int state; char note[72]; } st_step;
typedef struct {
    char title[12];               /* check | install | test */
    st_step s[ST_MAXSTEP];
    int n;
    int end;                      /* SE_*: laeuft, fertig, abgebrochen */
    char code[20], detail[96];    /* Meldung am Ende (st_msg) */
    int button;                   /* 1 = Knopf lesbar: "Beenden" ist drueckbar */
    int left_s;                   /* schliesst von selbst in ... s, 0 = nicht anzeigen */
    const char *(*app_name)(const char *id); /* optional: Kennung -> App-Titel */
} st_view;

void st_init(st_view *v, const char *title);
/* Schritt setzen (neu anlegen, wenn unbekannt). note 0 = unveraendert */
void st_set(st_view *v, const char *id, int state, const char *note);
void st_end(st_view *v, int end, const char *code, const char *detail);
/* Verlaufsdatei des Stick-Skripts lesen, je Zeile:
 *   title=<t> | step=<id>|<wait|run|ok|warn|fail>|<notiz> | end=<ok|fail>|<code>|<text>   (letzter Stand gilt) */
void st_parse(st_view *v, const char *text);
/* wie st_parse, aber ein halb geschriebener Verlauf (weniger Schritte als zuvor) wird uebergangen */
void st_follow(st_view *v, const char *text);
const char *st_label(const st_view *v, const char *id, char *buf, int n);
void st_msg(const char *code, const char **title, const char **text);
void st_draw(canvas *c, const st_view *v, u32 now);

#endif
