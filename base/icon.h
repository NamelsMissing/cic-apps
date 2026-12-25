/* icon.h: App-Symbole. Jedes Symbol ist eine Zeichenfunktion (Koordinaten relativ zur Groesse s).
 * icon_draw rendert sie einmal ueberabgetastet (2x/3x, glatte Kanten), merkt sich das Ergebnis mit
 * Deckkraft und blendet es auf jeden Hintergrund. */
#ifndef ICON_H
#define ICON_H

#include "gfx.h"

typedef void (*icon_fn)(canvas *c, int x, int y, int s);

/* gerundete Farbkachel mit senkrechtem Verlauf (Grundform aller Symbole) */
void icon_tile(canvas *c, int x, int y, int s, u32 top, u32 bottom);
/* Farbe der Kachel auf Hoehe py (fuer Aussparungen in Kachelfarbe) */
u32 icon_tile_col(int y, int s, int py, u32 top, u32 bottom);

/* Symbol zeichnen (mit Zwischenspeicher je Funktion und Groesse) */
void icon_draw(canvas *c, icon_fn fn, int x, int y, int s);
/* Symbol als ARGB (Deckkraft im oberen Byte) in out[s*s]; 0 = ok */
int icon_render(icon_fn fn, int s, u32 *out);

#endif
