/* log.h: Protokoll in eine Datei (auf dem Stick), mit Groessengrenze. */
#ifndef LOG_H
#define LOG_H

void log_open(const char *path, int max_bytes);
void log_line(const char *f, ...);
void log_close(void);

#endif
