/* qr.h: QR-Code (ISO/IEC 18004), Byte-Modus, Fehlerkorrektur L, Version 1 bis 5 (bis 106 Zeichen). */
#ifndef QR_H
#define QR_H

#include "gfx.h"

#define QR_MAX 37 /* Module je Seite bei Version 5 */

/* m: QR_MAX * QR_MAX Bytes, Modul (x, y) = m[y * n + x], 1 = dunkel. Rueckgabe n oder 0 (Text zu lang). */
int qr_make(const char *text, u8 *m);
/* mit weissem Rand in das Quadrat (x, y, size) zeichnen */
void qr_draw(canvas *c, const u8 *m, int n, int x, int y, int size);

#endif
