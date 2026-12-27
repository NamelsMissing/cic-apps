/* app.h: Schnittstelle jeder App. Eine App ist eine Tabelle von Funktionen; alle Apps laufen im selben
 * Programm (cicapps), der Bildschirm wird einmal eingerichtet. Externe Apps (APP_EXTERNAL) sind eigene
 * Programme, die das Stick-Skript nach dem Menue startet. */
#ifndef APP_H
#define APP_H

#include "gfx.h"
#include "input.h"

#define APP_PARKED 1       /* nur im Stand (Spiele, Videos) */
#define APP_ALPHA 2        /* fruehe Fassung */
#define APP_EXPERIMENTAL 4 /* braucht eine noch unbelegte Faehigkeit des CIC */
#define APP_EXTERNAL 8     /* eigenes Programm, startet nach dem Menue */
#define APP_LOCKED 16      /* eine Funktion ist gesperrt, bis der Nutzer sie freigibt */
#define APP_NEEDS_DATA 32  /* zeigt Fahrzeugdaten; ohne Quelle nur "--" */

typedef struct app_def {
    const char *id, *name, *version, *blurb;
    int flags;
    void (*open)(void);
    int (*input)(const ev *e); /* 0 = App schliessen */
    void (*tick)(u32 now);
    void (*draw)(canvas *c);
    void (*close)(void);
    void (*bg)(u32 now);       /* optional: laeuft immer, solange cicapps laeuft */
    void (*icon)(canvas *c, int x, int y, int s);
    void (*stop)(void);        /* optional: beim Programmende (Daten sichern) */
    const char *blurb_en;      /* Kurzbeschreibung englisch (= summary aus app.ini) */
} app_def;

extern const app_def *const g_apps[];
extern const int g_napps;
extern const app_def g_launcher, g_manager;
const app_def *app_find(const char *id);
const char *app_title(const app_def *a); /* Name in der gewaehlten Sprache */
const char *app_blurb(const app_def *a);

/* ---- Shell ---- */
enum { EXIT_NONE = 0, EXIT_USER, EXIT_IDLE, EXIT_STICK, EXIT_SIGNAL, EXIT_EXTERNAL, EXIT_ERROR, EXIT_INSTALL, EXIT_REVERSE };
#define IDLE_MS 120000 /* 2 min ohne Eingabe im Menue: Bildschirm zurueck an HmiMain */

void shell_init(const app_def *start, u32 now);
void shell_event(const ev *e, u32 now);
void shell_tick(u32 now);
void shell_draw(canvas *c);
int shell_exit(void);
void shell_quit(int reason);
const char *shell_exit_name(int reason);
const char *shell_external(void);
void shell_open(const app_def *a, u32 now);
const app_def *shell_current(void);
u32 shell_idle_ms(u32 now);
void shell_stop_all(void); /* ruft stop() aller Apps; einmal beim Programmende */

#endif
