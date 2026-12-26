/* backup.h: Backup der installierten CIC Apps auf den Stick, bevor sich etwas aendern kann.
 *
 * Gesichert wird alles, was wir auf dem CIC aendern: Programm, INSTALLED.TXT und die App-Daten. BMW-Dateien und Flash
 * aendern wir nie, darum gehoeren sie nicht dazu.
 *   CICAPPS/BACKUP/1/ und 2/: cicapps, INSTALLED.TXT, data/...   CICAPPS/BACKUP/CURRENT.TXT: slot=1|2, core=, files=
 * INSTALLED.TXT wird je Platz zuletzt geschrieben: ist sie da, ist der Platz vollstaendig.
 * Geschrieben wird immer in den anderen Platz; CURRENT.TXT wechselt erst, wenn jede Datei zurueckgelesen und
 * verglichen ist. Ein abgebrochenes Backup zerstoert also nie das letzte gute. */
#ifndef BACKUP_H
#define BACKUP_H

enum { BK_OK = 0, BK_SAME, BK_NOTHING, BK_E_READ = -1, BK_E_WRITE = -2, BK_E_MANY = -3 };
typedef struct { int files, bytes; char name[64]; } bk_info; /* name: Datei beim Fehler */

/* ca: Installationsordner (/mnt/hbdebug/cicapps), dir: CICAPPS/BACKUP (Ordner 1/data, 2/data legt das Skript an) */
int bk_run(const char *ca, const char *dir, bk_info *info, void (*progress)(int done, int total));
/* Platz des letzten guten Backups (1/2) oder 0; core: gesicherte Version */
int bk_current(const char *dir, char *core, int n);

/* Platz, den man zurueckspielen kann (0 = keiner), core = seine Version. Nichts installiert: das letzte Backup;
 * sonst der Stand davor - das letzte Backup entspricht ja dem, was gerade installiert ist. */
int bk_restorable(const char *ca, const char *dir, char *core, int n);

#endif
