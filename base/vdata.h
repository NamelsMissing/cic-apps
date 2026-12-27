/* vdata.h: Fahrzeugdaten - nur lesen. Jede App fragt Werte hier ab; woher sie kommen, regelt die Quelle.
 *
 * Quellen: KEINE (Weg A heute: es ist noch kein Lesezugang bekannt), SIM (PC-Vorschau, Beispielwerte).
 * Spaeter moeglich (siehe docs/DATENQUELLEN.md): HmiMain-Speicher lesen, Diagnose lesen, RHMI (Weg B).
 * Regel: Fahrzustand unbekannt = faehrt. */
#ifndef VDATA_H
#define VDATA_H

#include "cic_types.h"

enum {
    V_SPEED = 0, /* km/h x10 */
    V_RPM,       /* 1/min */
    V_COOLANT,   /* Grad C x10 */
    V_OIL,       /* Grad C x10 */
    V_OUTSIDE,   /* Grad C x10 */
    V_BATT,      /* mV */
    V_FUEL,      /* Liter x10 */
    V_RANGE,     /* km */
    V_ODO,       /* km */
    V_GEAR,      /* GEAR_* oder 1..8 */
    V_BOOST,     /* mbar Ueberdruck */
    V_INTAKE,    /* Grad C x10 */
    V_TORQUE,    /* Nm */
    V_POWER,     /* kW */
    V_LOAD,      /* % */
    V_CONS,      /* l/100 km x10 (Durchschnitt) */
    V_EGT,       /* Abgastemperatur Grad C */
    V_SOOT,      /* Russ g x10 */
    V_ASH,       /* Asche g x10 */
    V_REGEN_KM,  /* km seit letzter Regeneration */
    V_REGEN,     /* 1 = Regeneration laeuft */
    V_FRONT_PCT, /* Momentanteil Vorderachse % (xDrive) */
    V_LIGHTS,    /* Bits LIGHT_* */
    V_DOORS,     /* Bits DOOR_* (1 = offen) */
    V_LAT,       /* Breite x1e6 */
    V_LON,       /* Laenge x1e6 */
    V_ACC_LON,   /* Laengsbeschleunigung mg (1000 = 1 g), + = schneller */
    V_ACC_LAT,   /* Querbeschleunigung mg, + = nach rechts */
    V_COUNT
};

#define GEAR_N 0
#define GEAR_R (-1)
#define GEAR_P 10
#define LIGHT_LOW 1
#define LIGHT_HIGH 2
#define LIGHT_FOG 4
#define DOOR_FL 1
#define DOOR_FR 2
#define DOOR_RL 4
#define DOOR_RR 8
#define DOOR_TAIL 16

enum { VSRC_NONE = 0, VSRC_SIM, VSRC_HMI }; /* HMI: BMW-Oberflaeche, Werte kommen ueber vdata_inject */
enum { SIM_PARKED = 0, SIM_CITY, SIM_HIGHWAY, SIM_LAUNCH, SIM_REGEN, SIM_COLD, SIM_DYNO, SIM_COUNT };

#define VDATA_STALE_MS 3000
#define PARKED_HOLD_MS 2000

void vdata_init(int source, int scenario);
void vdata_update(u32 now);
int vget(int key, int *out); /* 1 = gueltig und frisch */
int vdata_source(void);
const char *vdata_source_name(void);
int vdata_count_valid(void);
/* Stand: 1 wenn Geschwindigkeit gueltig und seit PARKED_HOLD_MS 0 ist, ODER wenn die Geschwindigkeit
 * unbekannt ist und der Nutzer den Stand bestaetigt hat (Tests ohne Datenquelle). Eine gueltige Geschwindigkeit
 * > 0 hebt die Bestaetigung sofort auf.
 * Quelle VSRC_HMI: Tempo 0 allein gilt NICHT als Stand (im Auto noch nicht geprueft): Bestaetigung noetig. */
int vdata_parked(void);
enum { PARK_NO = 0, PARK_MEASURED, PARK_CONFIRMED };
int vdata_parked_how(void);
int vdata_speed_known(void);
void vdata_confirm_parked(int on); /* gilt bis zum Programmende oder bis gueltiges Tempo > 0 */
const char *vname(int key);
const char *vunit(int key);
int vdec(int key); /* Nachkommastellen der Anzeige */
int vdisp(int key, int raw); /* Rohwert -> Anzeigewert (in Einheit vunit, mit vdec Stellen) */
int vfmt(int key, char *buf, int n); /* formatiert, "--" wenn ungueltig; Rueckgabe 1 = gueltig */

/* Fehlerspeicher und Steuerbefehle: base/vdiag.h */

/* Wert setzen: Quelle VSRC_HMI und Tests */
void vdata_inject(int key, int v, int ok, u32 now);

#endif
