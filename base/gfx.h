/* gfx.h: Zeichenflaeche (32 Bit 0x00RRGGBB) und Grundformen mit Kantenglaettung.
 * Alle Apps zeichnen nur hierhin; das Ziel (CIC-Bildschirm oder PC-Bild) uebernimmt die Plattform. */
#ifndef GFX_H
#define GFX_H

#include "cic_types.h"

typedef struct {
    u32 *px;
    int w, h, stride;          /* stride in Bildpunkten */
    int cx0, cy0, cx1, cy1;    /* Clip-Bereich [cx0,cx1) x [cy0,cy1) */
} canvas;

void cv_init(canvas *c, u32 *buf, int w, int h);
void cv_clip(canvas *c, int x, int y, int w, int h);
void cv_unclip(canvas *c);

/* t = 0..256: Anteil von b */
u32 rgb_mix(u32 a, u32 b, int t);
u32 rgb_dim(u32 c, int pct);

void cv_fill(canvas *c, u32 col);
void cv_px(canvas *c, int x, int y, u32 col, int alpha); /* alpha 0..255, mit Clip */
void cv_rect(canvas *c, int x, int y, int w, int h, u32 col);
void cv_rect_a(canvas *c, int x, int y, int w, int h, u32 col, int alpha);
void cv_frame(canvas *c, int x, int y, int w, int h, int t, u32 col);
void cv_rrect(canvas *c, int x, int y, int w, int h, int r, u32 col);
void cv_rrect_a(canvas *c, int x, int y, int w, int h, int r, u32 col, int alpha);
void cv_rframe(canvas *c, int x, int y, int w, int h, int r, int t, u32 col);
void cv_vgrad(canvas *c, int x, int y, int w, int h, u32 top, u32 bottom);
void cv_hgrad(canvas *c, int x, int y, int w, int h, u32 left, u32 right);
void cv_disc(canvas *c, int cx, int cy, int r, u32 col);
void cv_ring(canvas *c, int cx, int cy, int ro, int ri, u32 col);
/* Bogen: Winkel in Zehntelgrad, 0 = oben, im Uhrzeigersinn, a0 < a1 (a1 darf > 3600 sein). */
void cv_arc(canvas *c, int cx, int cy, int ro, int ri, int a0, int a1, u32 col);
void cv_line(canvas *c, int x0, int y0, int x1, int y1, int thick, u32 col);
void cv_tri(canvas *c, int x0, int y0, int x1, int y1, int x2, int y2, u32 col);

#endif
