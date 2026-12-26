/* screen_cic.h: eigene Bildschirmebene auf dem CIC (Layer-Manager + libgf), Weg A.
 * Zeichnet nur geaenderte Zeilen, als waagrechte Laeufe per gf_draw_rect (Hardware-Fuellung).
 * Haengt nur von libgf/Layer-Manager ab (keine libc-Strukturen) - darum auch im freien Bau nutzbar. */
#ifndef SCREEN_CIC_H
#define SCREEN_CIC_H

#include "../gfx.h"

typedef void (*scr_log_fn)(const char *line);

#define SCR_HMI_CID 256 /* HmiMains Ebene */

int scr_size(int *w, int *h);   /* nur Bildschirmgroesse abfragen, keine Ebene. 0 = ok */
int scr_open(scr_log_fn log, int cid, int *w, int *h); /* 0 = ok */
void scr_present(const canvas *c);
void scr_close(void);           /* zeigt HmiMains Ebene wieder, gibt alles frei */
int scr_restore_hmi(void);      /* Notfall: nur HmiMains Ebene zeigen. 0 = ok */

#endif
