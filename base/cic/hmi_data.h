/* hmi_data.h: Fahrzeugwerte aus HmiMains Speicher LESEN (Weg A). Plattformunabhaengig und testbar wie knob_core.
 *
 * Eigene Erkenntnisse aus HmiMain B1107-501-1123S (WISSEN_CIC.md Abschn. 16):
 *  - Die Werte liegen in drei "Proxy"-Objekten (CPxyVehicle, CPxyKombiInterface, CPxyClimate). Jeder Wert ist darin ein
 *    Element mit eigener Vtable an festem Versatz: +0x64 gueltig (1), ab +0x7c die Daten.
 *  - Umrechnungen stammen aus HmiMains eigener Datenschnittstelle (z. B. Drehzahl = Rohwert / 4).
 * Ein Objekt wird nur benutzt, wenn die Vtables ALLER bekannten Elemente an ihrem Versatz stehen: ein anderer
 * Softwarestand faellt so auf, statt falsche Werte zu liefern. Hier wird nie geschrieben. */
#ifndef HMI_DATA_H
#define HMI_DATA_H

#include "knob_core.h"

enum { HI_SPEED = 0, HI_SPEEDDISP, HI_RPM, HI_TEMP, HI_TORQUE, HI_MAXTORQUE, HI_GEAR, HI_REVERSE, HI_GEARIND, HI_PEDAL,
       HI_LIGHTS, HI_DIPPED, HI_DOORS, HI_DOORSW, HI_BACKDOOR, HI_BATTERY, HI_ACC, HI_WHEELS, HI_ODO, HI_SPORT, HI_SPORTSC,
       HI_ENGINE, HI_CLAMP, HI_PDC, HI_HANDBRAKE, HI_FUEL, HI_AVG, HI_TIME, HI_OUTSIDE, HI_SYNC, HI_AC, HI_COUNT };
enum { HC_VEHICLE = 0, HC_KOMBI, HC_CLIMATE, HC_COUNT };
#define HD_INST 4      /* Objekte je Klasse */
#define HD_RAW 36      /* gelesene Datenbytes je Element (+0x7c ...) */

typedef struct { const char *name, *sym; int cls; kc_u32 off; int len; } hd_item;
extern const hd_item g_hd_items[HI_COUNT];

/* Optionale Quellen separat: ihr Fehlen darf die drei Grundklassen nicht abschalten. */
enum { HX_TEMP, HX_REAR, HX_TOP, HX_SIDE, HX_PARK, HX_PDC, HX_VIDEO, HX_COUNT };
typedef struct {
    kc_u32 parent, vt, obj[HD_INST];
    int n, overflow;
} hd_extra;

typedef struct {
    hd_extra extra[HX_COUNT];
    kc_u32 manager;
    int verified, incomplete;
    kc_u32 vt[HI_COUNT];               /* erwarteter Vtable-Zeiger je Element */
    int cls_ok[HC_COUNT];              /* alle Symbole der Klasse gefunden */
    kc_u32 obj[HC_COUNT][HD_INST];
    int n[HC_COUNT], use[HC_COUNT];    /* use: benutztes Objekt, -1 keins */
    int rejected;                      /* Treffer, deren uebrige Elemente nicht passten */
} hd_map;

typedef struct { int ok; unsigned char raw[HD_RAW]; } hd_raw;
typedef struct {
    hd_raw sources[HI_COUNT][HD_INST], selected[HI_COUNT];
    hd_raw extra[HX_COUNT][HD_INST];
    int app, outside_kombi, outside_ok;
    unsigned reasons;  /* nie aus einer einzelnen Quelle eine Freigabe ableiten */
} hd_frame;
enum { HB_GEAR=1, HB_CAMERA=2, HB_MENU=4, HB_VIDEO=8, HB_APP=16, HB_UNKNOWN=32, HB_MOTION=64, HB_PDC=128 };
extern const char *const hd_extra_name[HX_COUNT];
int hd_prepare(const kc_mem *m, kc_u32 base, hd_map *h);
void hd_sample(const kc_mem *m, const hd_map *h, hd_frame *f);
int hd_kombi_temp(const hd_raw *r, int *out);
unsigned hd_priority(const hd_map *h, const hd_frame *f);

/* fertige Werte; ok = Bit je Feld */
typedef struct {
    unsigned ok;
    int speed_x10, rpm, coolant, oil, torque, gear, reverse, fuel_l, range_km, odo_km, outside_x10;
} hd_values;
enum { HV_SPEED = 1, HV_RPM = 2, HV_COOLANT = 4, HV_OIL = 8, HV_TORQUE = 16, HV_GEAR = 32, HV_REVERSE = 64, HV_FUEL = 512, HV_RANGE = 1024, HV_ODO = 2048, HV_OUTSIDE = 4096 };

/* Vtables ueber die Symbole suchen: Anzahl brauchbarer Klassen */
int hd_layout(const kc_mem *m, kc_u32 base, hd_map *h);
/* Speicherblock nach Objekten durchsuchen (4-Byte-Raster) */
void hd_scan(const kc_mem *m, hd_map *h, kc_u32 addr, const unsigned char *buf, kc_u32 len);
/* Bestandsaufnahme (use nur als Vergleich); aktuelle Werte immer pro Feld aus allen Instanzen. */
int hd_choose(const kc_mem *m, hd_map *h);
/* ein Element lesen: 1 gueltig, 0 kein Wert, -1 Lesefehler/fehlt, -2 widerspruechlich */
int hd_get(const kc_mem *m, const hd_map *h, int item, hd_raw *r);
void hd_decode(const hd_frame *f, hd_values *v);
void hd_read(const kc_mem *m, const hd_map *h, hd_values *v);

#endif
