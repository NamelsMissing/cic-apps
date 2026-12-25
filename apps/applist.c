/* applist.c: alle eingebauten Apps in Menue-Reihenfolge. Neue App: hier und in tools/cic_lib.py (ORDER) eintragen,
 * apps/<id>/app.ini anlegen. */
#include "app.h"

extern const app_def g_app_cockpit, g_app_sport, g_app_timer, g_app_schaltblitz, g_app_gkraft, g_app_leistung,
    g_app_ambient, g_app_miniview, g_app_warmlauf, g_app_dpf, g_app_fehler, g_app_service, g_app_eco, g_app_sysinfo,
    g_app_daten, g_app_tanken, g_app_fahrten, g_app_bilder, g_app_snake, g_app_bloecke, g_app_doom, g_app_xdrive, g_app_telefon;

const app_def *const g_apps[] = {
    &g_app_cockpit, &g_app_sport,  &g_app_timer,   &g_app_schaltblitz, &g_app_gkraft,  &g_app_leistung, &g_app_ambient,
    &g_app_miniview, &g_app_warmlauf, &g_app_dpf,  &g_app_fehler,      &g_app_service, &g_app_eco,      &g_app_sysinfo,
    &g_app_daten,   &g_app_tanken, &g_app_fahrten, &g_app_bilder,      &g_app_snake,   &g_app_bloecke,  &g_app_doom,
    &g_app_xdrive,  &g_app_telefon,
};
const int g_napps = (int)(sizeof(g_apps) / sizeof(g_apps[0]));
