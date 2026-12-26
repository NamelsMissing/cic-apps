/* host.h: Dienste der Plattform (CIC oder PC-Vorschau). Jede Plattform setzt diese Funktionen um. */
#ifndef HOST_H
#define HOST_H

#include "cic_types.h"

typedef struct { int year, mon, day, hour, min, sec, wday; int valid; } wall_time;

u32 host_ms(void);                    /* Millisekunden seit Programmstart */
void host_time(wall_time *t);         /* Ortszeit; valid = 0 wenn unbekannt */
const char *host_data_dir(void);      /* Ordner fuer App-Daten (auf dem Stick) */
int host_is_cic(void);
int host_app_enabled(const char *id); /* App auf dem Stick oder auf dem CIC installiert? */
enum { HP_STICK_MANIFEST = 0, HP_INSTALLED, HP_REQUEST, HP_RESULT, HP_PICTURES, HP_BACKUP };
const char *host_path(int which);    /* Dateien fuer Installation (pkg.h) */
const char *host_info(const char *key); /* Systeminfo (vom Stick-Skript gesammelt), 0 = unbekannt */
/* Mini-Anzeige: kleine Ebene neben HmiMain. 1 = geht, 0 = nicht unterstuetzt */
int host_overlay(int on);

#endif
