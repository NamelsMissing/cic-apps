/* ui.h: gemeinsames Aussehen und Bausteine. Dunkel, ruhig, gut lesbar auf 1280x480 (CIC). */
#ifndef UI_H
#define UI_H

#include "font.h"
#include "input.h"

#define COL_BG 0x090c10
#define COL_PANEL 0x131920
#define COL_PANEL2 0x1b232d
#define COL_LINE 0x2a3441
#define COL_TEXT 0xf1f4f7
#define COL_DIM 0x8b97a6
#define COL_FAINT 0x4a5564
#define COL_ACCENT 0x1c69d4
#define COL_ACCENT2 0x5aa9ff
#define COL_OK 0x34c759
#define COL_WARN 0xff9f0a
#define COL_BAD 0xff453a
#define COL_SPORT 0xe2231a

#define HEADER_H 64
#define CONTENT_Y (HEADER_H + 8)
#define CONTENT_H (CIC_H - CONTENT_Y - 8)

/* Kopfzeile mit Titel links, Uhrzeit rechts, optional Zusatz (z. B. Seite 1/3). */
void ui_header(canvas *c, const char *title, const char *extra);
void ui_panel(canvas *c, int x, int y, int w, int h);
/* state: 0 normal, 1 Warnung, 2 kritisch, 3 keine Daten */
enum { ST_OK = 0, ST_WARN, ST_BAD, ST_NODATA };
void ui_tile(canvas *c, int x, int y, int w, int h, const char *label, const char *value, const char *unit, int state);
/* Kachel direkt aus Fahrzeugwert */
void ui_vtile(canvas *c, int x, int y, int w, int h, int key, const char *label);
void ui_hbar(canvas *c, int x, int y, int w, int h, int val, int max, u32 col);
void ui_badge(canvas *c, int x, int y, const char *txt, u32 col);
void ui_dots(canvas *c, int cx, int y, int n, int cur);
void ui_center_msg(canvas *c, const char *title, const char *line1, const char *line2, u32 col);
/* Rundinstrument: Winkel 225..495 Grad (Zehntel 2250..4950). valid = 0 -> grau, "--". */
void ui_gauge(canvas *c, int cx, int cy, int r, int min, int max, int val, int valid, int red_from,
              const char *label, const char *unit, int dec, int major);

/* Liste: Drehen waehlt, Druecken bestaetigt. */
typedef struct {
    const char *const *items;
    int n, sel, top, rows;
} ui_list;
enum { LIST_NONE = 0, LIST_MOVED, LIST_CHOSEN };
int ui_list_event(ui_list *l, const ev *e);
void ui_list_draw(canvas *c, ui_list *l, int x, int y, int w, int row_h);
/* Zeile mit Wert rechts (Einstellungen) */
void ui_row(canvas *c, int x, int y, int w, int h, const char *label, const char *value, int selected, int editing);

/* Dialog mit bis zu 3 Knoepfen; sel = gewaehlter Knopf */
void ui_dialog(canvas *c, const char *title, const char *text, const char *const *btns, int n, int sel);

/* Fahrzeug (Touring) von oben, Front nach oben. len = Laenge in Bildpunkten.
 * lights/doors: Bits aus vdata.h oder -1 = unbekannt. */
void ui_car_top(canvas *c, int cx, int cy, int len, int lights, int doors);

/* Zahl per Drehknopf aendern: schnelles Drehen = groessere Schritte */
typedef struct { int value, min, max, step, dec; const char *unit; u32 last_ms; } ui_num;
void ui_num_turn(ui_num *n, int detents, u32 now);

#endif
