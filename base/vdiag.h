/* vdiag.h: Diagnose (UDS) an andere Steuergeraete - gemeinsame Schicht fuer Fehlerspeicher und xDrive.
 *
 * Transport: NONE (heute auf dem CIC: Diagnoseweg vom CIC aus noch nicht belegt, siehe docs/DATENQUELLEN.md),
 * SIM (PC-Vorschau und Tests, simulierte Steuergeraete). Ein echter Transport setzt nur vd_transport_fn.
 *
 * Belegte Dienste (BMW-Diagnosedateien der F-Reihe, z. B. DSC dsc_01.prg / DSC_10.prg):
 *   $19 02 0C        Fehlerspeicher lesen (Status-Maske Bit 2, 3)
 *   $14 xx xx xx     Fehlerspeicher loeschen: einzelner Fehler; $14 FF FF FF = alle Fehler des Steuergeraets
 *   $22 DB E1        DSC: LMV_FUNKTION lesen (xDrive-Laengsmomentverteilung aktiv 1 / inaktiv 0)
 *   $2E DB E1 0x     DSC: LMV_FUNKTION setzen - gilt nur bis zum naechsten Klemme-15-Wechsel
 * Schreibende Dienste nur ueber die Funktionen unten, und die pruefen den Stand (vdata_parked). */
#ifndef VDIAG_H
#define VDIAG_H

#include "cic_types.h"

enum { VD_OK = 0, VD_E_NOTRANSPORT = -1, VD_E_TIMEOUT = -2, VD_E_NEG = -3, VD_E_FORMAT = -4, VD_E_MOVING = -5,
       VD_E_ARG = -6 };
enum { VDT_NONE = 0, VDT_SIM };

#define VD_ADDR_DSC 0x29
#define VD_ADDR_LMV 0x19
#define VD_DID_LMV 0xDBE1
#define VD_DTC_ALL 0xFFFFFFu
#define VD_MAX_DTC 48

/* Transport: Anfrage an Steuergeraet addr, Antwort ohne Adressbytes. Rueckgabe Laenge oder VD_E_*. */
typedef int (*vd_transport_fn)(int addr, const u8 *req, int n, u8 *resp, int max, u32 timeout_ms);

typedef struct { const char *name; int addr; } vd_ecu;
extern const vd_ecu g_vd_ecus[];
extern const int g_vd_necus;

typedef struct { u32 code; u8 status; } vd_dtc;

void vdiag_init(int transport);
void vdiag_set_transport(vd_transport_fn fn, const char *name);
int vdiag_available(void);
const char *vdiag_name(void);
int vdiag_last_nrc(void);
const char *vdiag_err(int rc);

int vd_request(int addr, const u8 *req, int n, u8 *resp, int max);
/* Fehler eines Steuergeraets lesen: Anzahl oder VD_E_* */
int vd_read_dtcs(int addr, vd_dtc *out, int max);
/* code = 0x000000..0xFFFFFE einzeln, VD_DTC_ALL alle. Nur im Stand. */
int vd_clear_dtcs(int addr, u32 code);
int vd_read_did(int addr, u16 did, u8 *out, int max);
int vd_write_did(int addr, u16 did, const u8 *data, int n); /* nur im Stand */

/* xDrive (F-Reihe): 1 aktiv, 0 inaktiv, VD_E_* (VD_E_NEG mit NRC 0x31 = Funktion fehlt -> kein xDrive) */
int vd_lmv_read(void);
int vd_lmv_set(int on); /* ausschalten nur im Stand; einschalten immer */
const char *vd_status_text(u8 status);
/* Klartext: nur Beispieltexte der Simulation (BMW-Fehlertexte duerfen nicht ins Repo), sonst "" */
const char *vd_dtc_text(int addr, u32 code);
const char *vd_ecu_name(int addr);

/* nur fuer Tests: Simulation zuruecksetzen */
void vdiag_sim_reset(int with_xdrive);

#endif
