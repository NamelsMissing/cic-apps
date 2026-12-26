/* hmi_read.h: HmiMain finden und lesen (nur lesen) - gemeinsam fuer cicapps und probe. */
#ifndef HMI_READ_H
#define HMI_READ_H

#include "knob_core.h"

/* Prozess mit ausfuehrbarer Datei "HmiMain"; 0 keiner, -1 mehrere */
int hmi_find(kc_u32 *base);
/* n Bytes ab Adresse addr aus /proc/<pid>/as lesen: gelesene Bytes oder -1 (nicht threadsicher: lseek + read) */
int hmi_read(int fd, kc_u32 addr, void *buf, kc_u32 n);
typedef struct { int maps, bad, more; } hmi_scan_info;
/* Reglerobjekte in allen beschreibbaren Bereichen suchen: KC_OK oder KC_E_* */
int hmi_scan(int fd, const kc_mem *m, const kc_layout *l, kc_ctrl *out, int *n, hmi_scan_info *info);

/* Kompatibilitaetspruefung: Bildschirm 1280x480, HmiMain vorhanden, Aufbau bekannt, Drehknopf gefunden.
 * Liest nur, zeigt nichts an, aendert nichts. Schreibt "name=wert"-Zeilen ueber say.
 * Rueckgabe 0 passt, 3 HmiMain fehlt/nicht lesbar, 4 Aufbau unbekannt, 5 Bildschirm passt nicht. */
int compat_check(void (*say)(const char *line));
void say_stdout(const char *line); /* stdout_cic.c */

#endif
