/* imath.h: Ganzzahl-Mathematik (Winkel in Zehntelgrad, Ergebnis in Q14 = *16384). */
#ifndef IMATH_H
#define IMATH_H

#include "cic_types.h"

#define Q14 16384

/* Winkel a in Zehntelgrad (beliebig, auch negativ). */
int isin_d10(int a);
int icos_d10(int a);

/* Winkel eines Bildpunkts relativ zur Mitte: 0 = oben (12 Uhr), im Uhrzeigersinn, 0..3599.
 * dx nach rechts, dy nach unten (Bildschirmkoordinaten). */
int iangle_d10(int dx, int dy);

/* Punkt auf Kreis: Winkel wie iangle_d10. */
void ipolar(int cx, int cy, int r, int a, int *x, int *y);

u32 isqrt32(u32 v);

/* Linear abbilden: v aus [a0,a1] nach [b0,b1], begrenzt. */
int imap(int v, int a0, int a1, int b0, int b1);

#endif
