/* gif.h: GIF-Decoder (GIF87a/89a, LZW, Animation, Transparenz, Zeilensprung) - eigener Code, ohne Gleitkomma.
 * Zeichnet jedes Bild in eine Leinwand (0x00RRGGBB), Hintergrund schwarz. Entsorgungsart 3 wird wie 1 behandelt. */
#ifndef GIF_H
#define GIF_H

#include "cic_types.h"

#define GIF_MAX_PIX (1280 * 1024)

typedef struct {
    const u8 *d;
    int len, pos, start; /* start: erstes Bild nach dem Kopf */
    int w, h, frames;
    u32 gpal[256];
    int gpal_n, bg;
    u32 *canvas;
    /* vorheriges Bild fuer die Entsorgung */
    int prev_disposal, px, py, pw, ph;
} gif_t;

enum { GIF_OK = 1, GIF_END = 0, GIF_ERR = -1 };

/* canvas muss w*h Bildpunkte fassen; gif_size liefert w/h vorab */
int gif_size(const u8 *d, int len, int *w, int *h);
int gif_open(gif_t *g, const u8 *d, int len, u32 *canvas);
/* naechstes Einzelbild; delay_ms: Anzeigedauer (mind. 20 ms). GIF_END am Ende (dann gif_rewind) */
int gif_next(gif_t *g, int *delay_ms);
void gif_rewind(gif_t *g);

#endif
