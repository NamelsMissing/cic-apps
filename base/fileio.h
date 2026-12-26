/* fileio.h: Dateien (nur POSIX open/read/write), Einstellungen als key=value. */
#ifndef FILEIO_H
#define FILEIO_H

int file_read_all(const char *path, char *buf, int max); /* Laenge oder -1; buf wird 0-terminiert */
int file_write_all(const char *path, const char *data, int len); /* erst .tmp, dann umbenennen; 0 = ok */
int file_append(const char *path, const char *data, int len);     /* 0 = ok */
/* Byte-Vergleich: 1 gleich, 0 verschieden, -1 nicht lesbar */
int file_same(const char *a, const char *b);
int file_exists(const char *path);
void path_join(char *out, int n, const char *dir, const char *name);
/* Dateien eines Ordners mit Endung ext (ohne Gross/Klein), sortiert. Rueckgabe Anzahl (max), -1 = Ordner fehlt */
#define DIR_NAME 64
int dir_list(const char *dir, const char *ext, char names[][DIR_NAME], int max);
/* ganze Datei in einen neuen Speicher (malloc), Laenge in *len; 0 = Fehler oder groesser als max */
unsigned char *file_load(const char *path, int max, int *len);

#define KV_MAX 48
typedef struct { char key[24]; char val[72]; } kv_item;
typedef struct { kv_item it[KV_MAX]; int n; } kv;

void kv_clear(kv *k);
void kv_parse(kv *k, const char *text);
int kv_load(kv *k, const char *path);       /* 0 = gelesen */
int kv_save(const kv *k, const char *path); /* 0 = ok */
const char *kv_get(const kv *k, const char *key, const char *def);
int kv_geti(const kv *k, const char *key, int def);
void kv_set(kv *k, const char *key, const char *val);
void kv_seti(kv *k, const char *key, int v);

/* Zeilen einer Datei einzeln durchgehen (Text im Puffer wird veraendert). */
char *line_next(char **cursor);
/* Feld i (ab 0) einer Zeile mit Trenner sep; Rueckgabe in out. */
int csv_field(const char *line, char sep, int i, char *out, int n);

#endif
