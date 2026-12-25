/* fmt.h: eigene Textformatierung (unabhaengig vom printf der jeweiligen libc).
 * Unterstuetzt: %d %u %x %X %s %c %% mit Breite, '0' und '-'. Ganzzahlen 32 Bit. */
#ifndef FMT_H
#define FMT_H

#include <stdarg.h>

/* Sprache der Oberflaeche: wird beim Start aus dem Stick-Manifest bzw. INSTALLED.TXT gesetzt (lang=de|en) */
enum { LANG_DE = 0, LANG_EN = 1 };
extern int g_lang;
#define TR(de, en) (g_lang == LANG_EN ? (en) : (de))
int lang_parse(const char *s); /* "en"/"de" -> LANG_*, sonst -1 */

int fmt_v(char *buf, int n, const char *f, va_list ap);
int fmt_s(char *buf, int n, const char *f, ...);

/* Festkomma mit deutschem Komma: v=1234, dec=1 -> "123,4". dec 0..3 */
void fmt_fixed(char *buf, int n, int v, int dec);
/* Wert oder "--" wenn ok == 0 */
void fmt_val(char *buf, int n, int ok, int v, int dec);
/* Dauer in ms -> "12,34 s" bzw. "1:02,3" */
void fmt_secs(char *buf, int n, int ms, int dec);

int str_eq(const char *a, const char *b);
int str_len(const char *s);
void str_cpy(char *d, const char *s, int n);
int str_atoi(const char *s);
int str_starts(const char *s, const char *prefix);

#endif
