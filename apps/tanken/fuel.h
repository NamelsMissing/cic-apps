/* fuel.h: Tankbuch-Logik (ohne Bildschirm, testbar).
 * Datei: eine Zeile je Tankvorgang "JJJJ-MM-TT;km;Zentiliter;Milli-EUR je Liter;voll(0/1)". */
#ifndef FUEL_H
#define FUEL_H

#define FUEL_MAX 200

typedef struct { int y, m, d, odo, cl, mprice, full; } fuel_entry;
typedef struct { fuel_entry e[FUEL_MAX]; int n; } fuel_log;
typedef struct {
    int spans;      /* ausgewertete Abschnitte Voll-bis-Voll */
    int km;         /* Strecke dieser Abschnitte */
    int cons_x100;  /* l/100 km x100, -1 = zu wenig Daten */
    int cost100_ct; /* Cent je 100 km, -1 = zu wenig Daten */
    int price_m;    /* mittlerer Preis Milli-EUR/l, -1 = keine Daten */
    int total_cl, total_ct, count;
} fuel_stats;

void fuel_clear(fuel_log *l);
int fuel_parse(fuel_log *l, char *text);
int fuel_line(const fuel_entry *e, char *buf, int n);
int fuel_serialize(const fuel_log *l, char *buf, int n);
int fuel_add(fuel_log *l, const fuel_entry *e); /* nach km sortiert; 0 = ok */
void fuel_del(fuel_log *l, int i);
int fuel_cost_ct(const fuel_entry *e);
void fuel_calc(const fuel_log *l, fuel_stats *s);

#endif
