/* applist.c: alle eingebauten Apps in Menue-Reihenfolge. Neue App: hier eintragen und apps/<id>/app.ini anlegen. */
#include "app.h"

extern const app_def g_app_cockpit, g_app_sport, g_app_timer, g_app_ambient, g_app_miniview, g_app_dpf,
    g_app_fehler, g_app_sysinfo, g_app_daten, g_app_tanken, g_app_fahrten, g_app_snake, g_app_freedoom, g_app_xdrive;

const app_def *const g_apps[] = {
    &g_app_cockpit, &g_app_sport,   &g_app_timer,   &g_app_ambient, &g_app_miniview, &g_app_dpf,      &g_app_fehler,
    &g_app_sysinfo, &g_app_daten,   &g_app_tanken,  &g_app_fahrten, &g_app_snake,    &g_app_freedoom, &g_app_xdrive,
};
const int g_napps = (int)(sizeof(g_apps) / sizeof(g_apps[0]));
