/* vdata.c: Datenmodell und Simulation (nur PC-Vorschau und Tests). Die Simulation ist
 * zeitabhaengig und ohne Zufall, damit Bilder reproduzierbar sind. Alle Werte sind Beispiele. */
#include "vdata.h"
#include "fmt.h"
#include "imath.h"

typedef struct { int v; int ok; u32 t; } vval;

static vval g_v[V_COUNT];
static int g_src, g_scn, g_zero_since_set, g_parked, g_confirmed;
static int g_prev_spd, g_prev_spd_ok;
static u32 g_prev_spd_t;
static u32 g_zero_since, g_now;
static u32 g_trip_m; /* simulierte Strecke in m */
static unsigned long long g_trip_acc;
static int g_dyno_v, g_dyno_on; /* mm/s */
static u32 g_dyno_t;
static u32 g_last_t;

static const char *const k_names_de[V_COUNT] = {
    "Geschwindigkeit", "Drehzahl", "Kühlmittel", "Öl", "Außen", "Batterie", "Tank", "Reichweite",
    "Kilometerstand", "Gang", "Ladedruck", "Ansaugluft", "Drehmoment", "Leistung", "Last", "Verbrauch",
    "Abgas", "Ruß", "Asche", "Seit Regeneration", "Regeneration", "Vorderachse", "Licht", "Türen",
    "Breite", "Länge", "Längsbeschleunigung", "Querbeschleunigung"};
static const char *const k_names_en[V_COUNT] = {
    "Speed", "RPM", "Coolant", "Oil", "Outside", "Battery", "Fuel", "Range",
    "Mileage", "Gear", "Boost", "Intake air", "Torque", "Power", "Load", "Consumption",
    "Exhaust", "Soot", "Ash", "Since regeneration", "Regeneration", "Front axle", "Lights", "Doors",
    "Latitude", "Longitude", "Longitudinal accel.", "Lateral accel."};
#define k_names (g_lang == LANG_EN ? k_names_en : k_names_de)
static const char *const k_units_de[V_COUNT] = {
    "km/h", "1/min", "°C", "°C", "°C", "V", "l", "km", "km", "", "bar", "°C", "Nm", "kW", "%", "l/100",
    "°C", "g", "g", "km", "", "%", "", "", "°", "°", "g", "g"};
static const char *const k_units_en[V_COUNT] = {
    "km/h", "rpm", "°C", "°C", "°C", "V", "l", "km", "km", "", "bar", "°C", "Nm", "kW", "%", "l/100",
    "°C", "g", "g", "km", "", "%", "", "", "°", "°", "g", "g"};
#define k_units (g_lang == LANG_EN ? k_units_en : k_units_de)
/* Anzeige: Rohwert / k_div mit k_dec Nachkommastellen */
static const signed char k_dec[V_COUNT] = {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 2, 0, 0, 0, 0, 1, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 2, 2};
static const short k_div[V_COUNT] = {10, 1, 10, 10, 1, 100, 10, 1, 1, 1, 10, 10, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 10, 10};

const char *vname(int key) { return key >= 0 && key < V_COUNT ? k_names[key] : "?"; }
const char *vunit(int key) { return key >= 0 && key < V_COUNT ? k_units[key] : ""; }
int vdec(int key) { return key >= 0 && key < V_COUNT ? k_dec[key] : 0; }

int vdisp(int key, int raw) {
    int d = key >= 0 && key < V_COUNT ? k_div[key] : 1;
    if (d <= 1) return raw;
    return raw >= 0 ? (raw + d / 2) / d : -((-raw + d / 2) / d);
}

int vfmt(int key, char *buf, int n) {
    int raw;
    if (key == V_GEAR && vget(key, &raw)) {
        if (raw == GEAR_P) fmt_s(buf, n, "P");
        else if (raw == GEAR_R) fmt_s(buf, n, "R");
        else if (raw == GEAR_N) fmt_s(buf, n, "N");
        else fmt_s(buf, n, "%d", raw);
        return 1;
    }
    if (!vget(key, &raw)) { str_cpy(buf, "--", n); return 0; }
    fmt_fixed(buf, n, vdisp(key, raw), vdec(key));
    return 1;
}

static void set(int key, int v, u32 now) {
    g_v[key].v = v;
    g_v[key].ok = 1;
    g_v[key].t = now;
}

void vdata_inject(int key, int v, int ok, u32 now) {
    if (key < 0 || key >= V_COUNT) return;
    g_v[key].v = v;
    g_v[key].ok = ok;
    g_v[key].t = now;
    g_now = now;
}

void vdata_init(int source, int scenario) {
    int i;
    for (i = 0; i < V_COUNT; i++) { g_v[i].ok = 0; g_v[i].v = 0; g_v[i].t = 0; }
    g_src = source;
    g_scn = scenario >= 0 && scenario < SIM_COUNT ? scenario : SIM_PARKED;
    g_zero_since_set = 0;
    g_parked = 0;
    g_confirmed = 0;
    g_prev_spd_ok = 0;
    g_trip_m = 0;
    g_trip_acc = 0;
    g_dyno_v = 11111;
    g_dyno_on = 1;
    g_dyno_t = 0;
    g_last_t = 0;
}

int vdata_source(void) { return g_src; }
const char *vdata_source_name(void) { return g_src == VSRC_SIM ? "Simulation" : g_src == VSRC_HMI ? TR("BMW-Oberfläche", "BMW interface") : TR("keine", "none"); }

int vget(int key, int *out) {
    if (key < 0 || key >= V_COUNT || !g_v[key].ok) return 0;
    if (g_now - g_v[key].t > VDATA_STALE_MS) return 0;
    if (out) *out = g_v[key].v;
    return 1;
}

int vdata_count_valid(void) {
    int i, n = 0;
    for (i = 0; i < V_COUNT; i++) n += vget(i, 0);
    return n;
}

int vdata_speed_known(void) {
    int v;
    if (!vget(V_SPEED, &v)) return 0;
    return g_src != VSRC_HMI || v > 0; /* Tempo 0 aus der BMW-Oberflaeche zaehlt noch als unbekannt */
}
int vdata_parked_how(void) {
    if (g_parked) return PARK_MEASURED;
    if (g_confirmed && !vdata_speed_known()) return PARK_CONFIRMED;
    return PARK_NO;
}
int vdata_parked(void) { return vdata_parked_how() != PARK_NO; }
void vdata_confirm_parked(int on) { g_confirmed = on ? 1 : 0; }

/* Geschwindigkeitsprofil (km/h x10) je Szenario */
static int sim_speed(u32 t) {
    u32 p;
    switch (g_scn) {
    case SIM_CITY:
        p = t % 40000;
        if (p < 6000) return 0;
        if (p < 14000) return (int)((p - 6000) * 500 / 8000);
        if (p < 30000) return 480 + isin_d10((int)(p / 20)) * 30 / Q14;
        if (p < 36000) return (int)((36000 - p) * 480 / 6000);
        return 0;
    case SIM_DYNO: { /* Durchzug im 3. Gang: Leistung nach Drehzahl, 1900 kg, danach rollen */
        u32 dt = t > g_dyno_t ? t - g_dyno_t : 0;
        int rpm = g_dyno_v * 36 / 1000 * 40 / 10, pw;
        long long a;
        g_dyno_t = t;
        if (t < 3000) return g_dyno_v * 36 / 1000;
        if (rpm > 5200) g_dyno_on = 0;
        pw = !g_dyno_on ? 0 : rpm < 1500 ? 60000 : rpm < 4000 ? 60000 + (rpm - 1500) * 56 : 200000 - (rpm - 4000) * 30;
        a = ((long long)pw - 6LL * 680 * g_dyno_v / 1000000 * g_dyno_v / 1000 * g_dyno_v / 10000000 - 1900LL * 981 * 12 * g_dyno_v / 100000000) * 1000000 / (1900LL * g_dyno_v);
        g_dyno_v += (int)(a * (long long)dt / 1000);
        if (g_dyno_v < 5000) g_dyno_v = 5000;
        return g_dyno_v * 36 / 1000;
    }
    case SIM_HIGHWAY:
    case SIM_REGEN:
        return 1270 + isin_d10((int)(t / 40)) * 60 / Q14;
    case SIM_LAUNCH:
        p = t % 40000;
        if (p < 4000) return 0;
        if (p < 24000) { u32 a = p - 4000; return (int)(2600u * a / (a + 9500u)); }
        if (p < 31000) {
            int v = 2600 * 20000 / (20000 + 9500) - (int)(p - 24000) * 360 / 1000;
            return v > 0 ? v : 0;
        }
        return 0;
    default:
        return 0;
    }
}

static int sim_gear(int speed) {
    static const int up[8] = {0, 150, 300, 450, 600, 800, 1000, 1200};
    int g = 1, i;
    if (speed <= 0) return g_scn == SIM_PARKED || g_scn == SIM_COLD ? GEAR_P : 1;
    for (i = 0; i < 8; i++) if (speed >= up[i]) g = i + 1;
    return g;
}

static void sim_update(u32 now) {
    int spd = sim_speed(now), gear = sim_gear(spd), rpm, wob = isin_d10((int)(now / 7)) * 12 / Q14;
    int launch = g_scn == SIM_LAUNCH && spd > 0 && (now % 40000) < 24000;
    int dynorun = g_scn == SIM_DYNO;
    int cool;
    static const int ratio[9] = {0, 48, 30, 21, 16, 13, 11, 9, 8}; /* 1/min je km/h x10, grob */
    if (now > g_last_t) {
        g_trip_acc += (unsigned long long)(u32)spd * (now - g_last_t);
        g_trip_m = (u32)(g_trip_acc / 36000u); /* km/h x10 * ms -> m */
    }
    g_last_t = now;
    rpm = gear >= 1 && gear <= 8 && spd > 0 ? 800 + spd * ratio[gear] / 10 : 760 + wob;
    if (launch) rpm += 900;
    if (dynorun) { gear = 3; rpm = spd * 40 / 10; }
    if (rpm > 5200) rpm = 5200;
    set(V_SPEED, spd, now);
    set(V_RPM, rpm, now);
    cool = g_scn == SIM_COLD ? 50 + (int)IMIN(now / 350, 850u) : 890 + wob / 4;
    set(V_COOLANT, cool, now);
    set(V_OIL, g_scn == SIM_COLD ? 40 + (int)IMIN(now / 500, 900u) : 960 + wob / 3, now);
    set(V_OUTSIDE, 45, now);
    set(V_BATT, spd > 0 || rpm > 500 ? 14120 + wob : 12480, now);
    set(V_FUEL, 425 - (int)(g_trip_m / 2000), now);
    set(V_RANGE, 612 - (int)(g_trip_m / 1000), now);
    set(V_ODO, 187432 + (int)(g_trip_m / 1000), now);
    set(V_GEAR, gear, now);
    if (g_scn == SIM_COLD && spd == 0) { set(V_SPEED, 0, now); }
    set(V_BOOST, launch ? 1650 : spd > 0 ? 300 + spd / 4 : 20, now);
    set(V_INTAKE, 215 + wob, now);
    set(V_TORQUE, launch ? 560 : spd > 0 ? 180 + wob * 3 : 25, now);
    set(V_POWER, launch ? 200 : spd > 0 ? 35 + spd / 40 : 2, now);
    set(V_LOAD, launch ? 98 : spd > 0 ? 30 + wob : 17, now);
    set(V_CONS, 71 + wob / 3, now);
    set(V_EGT, g_scn == SIM_REGEN ? 610 + wob : spd > 0 ? 320 + spd / 10 : 190, now);
    set(V_SOOT, g_scn == SIM_REGEN ? 180 - (int)IMIN(now / 300, 160u) : 124, now);
    set(V_ASH, 386, now);
    set(V_REGEN_KM, g_scn == SIM_REGEN ? 0 : 312 + (int)(g_trip_m / 1000), now);
    set(V_REGEN, g_scn == SIM_REGEN, now);
    set(V_FRONT_PCT, launch ? 42 : spd > 0 ? 20 + wob : 40, now);
    set(V_LIGHTS, LIGHT_LOW, now);
    set(V_DOORS, g_scn == SIM_PARKED && (now % 20000) > 15000 ? DOOR_FL : 0, now);
    set(V_LAT, 48137154, now);
    set(V_LON, 11576124, now);
    /* Laengsbeschleunigung aus der Tempo-Aenderung, Quer als Kurvenfahrt (Beispielwerte) */
    if (g_prev_spd_ok && now - g_prev_spd_t >= 200) {
        int dv = spd - g_prev_spd, dt = (int)(now - g_prev_spd_t);
        set(V_ACC_LON, dv * 1000 * 1000 / 36 / dt * 100 / 981, now); /* (km/h x10)/ms -> mg */
        g_prev_spd = spd;
        g_prev_spd_t = now;
    } else if (!g_prev_spd_ok) {
        g_prev_spd_ok = 1;
        g_prev_spd = spd;
        g_prev_spd_t = now;
        set(V_ACC_LON, 0, now);
    } else set(V_ACC_LON, g_v[V_ACC_LON].v, now);
    set(V_ACC_LAT, g_scn == SIM_CITY && spd > 100 ? isin_d10((int)(now / 6)) * 380 / Q14 : g_scn == SIM_HIGHWAY ? isin_d10((int)(now / 9)) * 90 / Q14 : 0, now);
}

void vdata_update(u32 now) {
    int spd;
    g_now = now;
    if (g_src == VSRC_SIM) sim_update(now);
    /* Stand: Geschwindigkeit gueltig und lange genug 0 */
    if (vget(V_SPEED, &spd) && spd == 0 && g_src != VSRC_HMI) {
        if (!g_zero_since_set) { g_zero_since_set = 1; g_zero_since = now; }
        g_parked = now - g_zero_since >= PARKED_HOLD_MS;
    } else {
        g_zero_since_set = 0;
        g_parked = 0;
        if (vget(V_SPEED, &spd) && spd > 0) g_confirmed = 0; /* faehrt: Bestaetigung weg */
    }
}
