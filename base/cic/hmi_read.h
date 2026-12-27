/* hmi_read.h: HmiMain finden und lesen (nur lesen) - gemeinsam fuer cicapps und probe. */
#ifndef HMI_READ_H
#define HMI_READ_H

#include "hmi_data.h"
#include "knob_core.h"

/* Prozess mit ausfuehrbarer Datei "HmiMain"; 0 keiner, -1 mehrere */
int hmi_find(kc_u32 *base);
/* n Bytes ab Adresse addr aus /proc/<pid>/as lesen: gelesene Bytes oder -1 (nicht threadsicher: lseek + read) */
int hmi_read(int fd, kc_u32 addr, void *buf, kc_u32 n);
typedef struct { int maps, bad, more; } hmi_scan_info;
/* jeden beschreibbaren Bereich von HmiMain blockweise (64 KB) lesen und fn geben */
typedef void (*hmi_block_fn)(void *arg, kc_u32 addr, const unsigned char *buf, kc_u32 len);
int hmi_walk(int fd, const kc_mem *m, hmi_block_fn fn, void *arg, hmi_scan_info *info);
/* Fahrzeugdaten-Objekte suchen (hmi_data.h): Anzahl gefundener Klassen */
int hmi_data_find(int fd, const kc_mem *m, kc_u32 base, hd_map *h);
/* HmiMain nur lesend oeffnen: 0 = ok; fd muss gueltig bleiben, solange m benutzt wird */
int hmi_open(kc_mem *m, int *fd, kc_u32 *base);
/* Reglerobjekte in allen beschreibbaren Bereichen suchen: KC_OK oder KC_E_* */
int hmi_scan(int fd, const kc_mem *m, const kc_layout *l, kc_ctrl *out, int *n, hmi_scan_info *info, hd_map *data);
/* data (darf 0 sein): im selben Durchlauf auch Fahrzeugdaten-Objekte suchen; vorher hd_layout, danach hd_choose */

/* Kompatibilitaetspruefung: Bildschirm 1280x480, HmiMain vorhanden, Aufbau bekannt, Drehknopf gefunden.
 * Liest nur, zeigt nichts an, aendert nichts. Schreibt "name=wert"-Zeilen ueber say.
 * Rueckgabe 0 passt, 3 HmiMain fehlt/nicht lesbar, 4 Aufbau unbekannt, 5 Bildschirm passt nicht. */
int compat_check(void (*say)(const char *line));

#endif
