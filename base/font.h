/* font.h: Bitmap-Schriften (4 Bit Deckkraft), Text in UTF-8 (Latin-1-Teil). */
#ifndef FONT_H
#define FONT_H

#include "gfx.h"

enum { F_SMALL = 0, F_BODY, F_BODYB, F_TITLE, F_LARGE, F_HUGE, FONT_COUNT };
enum { AL_LEFT = 0, AL_CENTER = 1, AL_RIGHT = 2 };

typedef struct {
    short adv, xo, yo;      /* Vorschub, Versatz der Bitmap zum Ursprung (oben links der Zeile) */
    unsigned char w, h;
    unsigned int off;       /* Start in Halb-Bytes */
} font_glyph;

typedef struct {
    const font_glyph *g;
    const unsigned char *bits;
    const unsigned char *index; /* Latin-1 -> Glyph, 255 = fehlt */
    int height, ascent;
} font_def;

extern const font_def *const g_fonts[FONT_COUNT];

/* y = Oberkante der Zeile. Rueckgabe: Breite in Bildpunkten. */
int txt_draw(canvas *c, int font, int x, int y, const char *s, u32 col, int align);
/* Wie txt_draw, kuerzt mit "..." auf maxw. */
int txt_draw_max(canvas *c, int font, int x, int y, int maxw, const char *s, u32 col, int align);
int txt_width(int font, const char *s);
int txt_height(int font);
/* Senkrecht in Box [y, y+h) zentriert. */
int txt_draw_vc(canvas *c, int font, int x, int y, int h, const char *s, u32 col, int align);

/* naechstes Zeichen aus UTF-8 als Latin-1 (0 = Ende) */
int utf8_next(const char **s);

#endif
