/* hmi_data.c: siehe hmi_data.h */
#include "hmi_data.h"
#include <string.h>

#define EL_VALID 0x64u
#define EL_DATA 0x7cu

#define VEH(n) "_ZTVN11CPxyVehicle" n "E"
#define KOM(n) "_ZTVN18CPxyKombiInterface" n "E"
#define CLI(n) "_ZTVN11CPxyClimate" n "E"

const hd_item g_hd_items[HI_COUNT] = {
    {"speed", VEH("9CCarSpeed"), HC_VEHICLE, 0xbdc, 2},                  /* u16 / 64 = km/h */
    {"speed_display", VEH("20CValueSpeedIndicator"), HC_VEHICLE, 0x456c, 2}, /* u16 / 10 */
    {"rpm", VEH("12CEngineSpeed"), HC_VEHICLE, 0x4b88, 2},               /* u16 / 4 */
    {"temp", VEH("18CEngineTemperature"), HC_VEHICLE, 0x487c, 2},        /* u8 - 48: Motor, Oel */
    {"torque", VEH("18CActualValueTorque"), HC_VEHICLE, 0x510c, 2},      /* s16 / 2 = Nm */
    {"max_torque", VEH("21CActualValueMaxTorque"), HC_VEHICLE, 0x518c, 2},
    {"gearbox", VEH("8CGearBox"), HC_VEHICLE, 0xe74, 4},
    {"reverse", VEH("12CReverseGear"), HC_VEHICLE, 0x1074, 4},
    {"gear_indicator", VEH("14CGearIndicator"), HC_VEHICLE, 0x4d0c, 4},
    {"pedal", VEH("22CAngleAcceleratorPedal"), HC_VEHICLE, 0x48fc, 1},
    {"lights", VEH("12CLightStatus"), HC_VEHICLE, 0x21a8, 24},
    {"dipped_beam", VEH("11CDippedBeam"), HC_VEHICLE, 0xdec, 12},
    {"doors", VEH("12CDoorSensors"), HC_VEHICLE, 0x45ec, 8},
    {"door_switches", VEH("23CVehicleDoorSwitchState"), HC_VEHICLE, 0x3edc, 20},
    {"back_door", VEH("9CBackDoor"), HC_VEHICLE, 0x4670, 4},
    {"battery", VEH("8CBattery"), HC_VEHICLE, 0x47fc, 1},
    {"acceleration", VEH("20CAccelerationVehicle"), HC_VEHICLE, 0x18c8, 6},
    {"wheel_speed", VEH("11CWheelSpeed"), HC_VEHICLE, 0x2120, 10},
    {"mileage", VEH("10CMileageKM"), HC_VEHICLE, 0x41bc, 4},             /* u32 = km */
    {"sport_display", VEH("21CVehicleDynamicEngine"), HC_VEHICLE, 0x3bf8, 2},
    {"sport_scaling", VEH("28CVehicleDynamicEngineScaling"), HC_VEHICLE, 0x3b68, 20},
    {"engine_status", VEH("13CEngineStatus"), HC_VEHICLE, 0xff4, 4},
    {"clamp", VEH("12CClampStatus"), HC_VEHICLE, 0xb44, 28},
    {"pdc_status", VEH("10CPDCStatus"), HC_VEHICLE, 0x12a4, 4},
    {"handbrake", VEH("10CHandBrake"), HC_VEHICLE, 0x46f0, 4},
    {"fuel_range", KOM("16CRangeTankStatus"), HC_KOMBI, 0x10e0, 18},     /* +8 u8 Liter, +16 u16 km */
    {"averages", KOM("20CBordcomputerAverage"), HC_KOMBI, 0xf44, 20},
    {"time_date", KOM("9CTimeDate"), HC_KOMBI, 0xed4, 0},                /* nur zur Pruefung */
    {"outside", CLI("20CTemperatureExterior"), HC_CLIMATE, 0xf94, 1},    /* u8 / 2 - 40 = Grad C */
    {"climate_sync", CLI("12CClimateSync"), HC_CLIMATE, 0xe94, 0},       /* nur zur Pruefung */
    {"ac_status", CLI("19CAirConditionStatus"), HC_CLIMATE, 0x1430, 0},  /* nur zur Pruefung */
};

/* gesucht wird je Klasse nur dieses Element, der Rest wird am Fund geprueft */
static const int k_anchor[HC_COUNT] = {HI_RPM, HI_FUEL, HI_OUTSIDE};

static kc_u32 le32(const unsigned char *b) { return (kc_u32)b[0] | ((kc_u32)b[1] << 8) | ((kc_u32)b[2] << 16) | ((kc_u32)b[3] << 24); }
static int le16(const unsigned char *b) { return b[0] | (b[1] << 8); }

static int rd32(const kc_mem *m, kc_u32 a, kc_u32 *v) {
    unsigned char b[4];
    if (m->read(m->ctx, a, b, 4) != 4) return -1;
    *v = le32(b);
    return 0;
}

int hd_layout(const kc_mem *m, kc_u32 base, hd_map *h) {
    kc_elf e;
    int i, n = 0;
    memset(h, 0, sizeof *h);
    for (i = 0; i < HC_COUNT; i++) h->use[i] = -1;
    if (kc_elf_open(m, base, &e) != KC_OK) return 0;
    for (i = 0; i < HC_COUNT; i++) h->cls_ok[i] = 1;
    for (i = 0; i < HI_COUNT; i++) {
        kc_u32 a = 0;
        if (kc_elf_sym(m, &e, g_hd_items[i].sym, &a) != KC_OK || !a) h->cls_ok[g_hd_items[i].cls] = 0;
        else h->vt[i] = a + 8;
    }
    for (i = 0; i < HC_COUNT; i++) n += h->cls_ok[i];
    return n;
}

/* stehen alle Elemente der Klasse an ihrem Platz? */
static int check(const kc_mem *m, const hd_map *h, int cls, kc_u32 obj) {
    int i;
    for (i = 0; i < HI_COUNT; i++) {
        kc_u32 v;
        if (g_hd_items[i].cls != cls) continue;
        if (rd32(m, obj + g_hd_items[i].off, &v) != 0 || v != h->vt[i]) return 0;
    }
    return 1;
}

void hd_scan(const kc_mem *m, hd_map *h, kc_u32 addr, const unsigned char *buf, kc_u32 len) {
    kc_u32 i;
    int c;
    for (i = 0; i + 4 <= len; i += 4) {
        kc_u32 w = le32(buf + i);
        for (c = 0; c < HC_COUNT; c++) {
            kc_u32 off = g_hd_items[k_anchor[c]].off, a = addr + i;
            if (!h->cls_ok[c] || w != h->vt[k_anchor[c]]) continue;
            if (a <= off || !check(m, h, c, a - off)) h->rejected++;
            else if (h->n[c] < HD_INST) h->obj[c][h->n[c]++] = a - off;
        }
    }
}

int hd_choose(const kc_mem *m, hd_map *h) {
    int c, k, i, found = 0;
    for (c = 0; c < HC_COUNT; c++) {
        int best = -1;
        h->use[c] = -1;
        for (k = 0; k < h->n[c]; k++) {
            int valid = 0;
            for (i = 0; i < HI_COUNT; i++) {
                kc_u32 v;
                if (g_hd_items[i].cls == c && rd32(m, h->obj[c][k] + g_hd_items[i].off + EL_VALID, &v) == 0 && v == 1) valid++;
            }
            if (valid > best) { best = valid; h->use[c] = k; }
        }
        if (h->use[c] >= 0) found++;
    }
    return found;
}

int hd_get(const kc_mem *m, const hd_map *h, int item, hd_raw *r) {
    unsigned char b[EL_DATA - EL_VALID + HD_RAW];
    const hd_item *it = &g_hd_items[item];
    kc_u32 el, v;
    r->ok = 0;
    if (h->use[it->cls] < 0) return -1;
    el = h->obj[it->cls][h->use[it->cls]] + it->off;
    if (rd32(m, el, &v) != 0 || v != h->vt[item]) return -1; /* Objekt freigegeben */
    if (m->read(m->ctx, el + EL_VALID, b, sizeof b) != (int)sizeof b) return -1;
    memcpy(r->raw, b + EL_DATA - EL_VALID, HD_RAW);
    r->ok = le32(b) == 1;
    return r->ok;
}

void hd_read(const kc_mem *m, const hd_map *h, hd_values *v) {
    hd_raw r;
    int x;
    memset(v, 0, sizeof *v);
    if (hd_get(m, h, HI_SPEED, &r) == 1 && (x = le16(r.raw)) < 400 * 64) { v->speed_x10 = x * 10 / 64; v->ok |= HV_SPEED; }
    if (hd_get(m, h, HI_RPM, &r) == 1 && (x = le16(r.raw)) < 10000 * 4) { v->rpm = x / 4; v->ok |= HV_RPM; }
    if (hd_get(m, h, HI_TEMP, &r) == 1) {
        if (r.raw[0] != 0xff) { v->coolant = r.raw[0] - 48; v->ok |= HV_COOLANT; }
        if (r.raw[1] != 0xff) { v->oil = r.raw[1] - 48; v->ok |= HV_OIL; }
    }
    if (hd_get(m, h, HI_TORQUE, &r) == 1) {
        x = (short)le16(r.raw);
        if (x > -4000 && x < 4000) { v->torque = x / 2; v->ok |= HV_TORQUE; }
    }
    if (hd_get(m, h, HI_GEAR, &r) == 1) { v->gear = (int)le32(r.raw); v->ok |= HV_GEAR; }
    if (hd_get(m, h, HI_REVERSE, &r) == 1) { v->reverse = (int)le32(r.raw); v->ok |= HV_REVERSE; }
    if (hd_get(m, h, HI_FUEL, &r) == 1) {
        if (r.raw[8] != 0xff) { v->fuel_l = r.raw[8]; v->ok |= HV_FUEL; }
        if ((x = le16(r.raw + 16)) < 0xfff) { v->range_km = x; v->ok |= HV_RANGE; }
    }
    if (hd_get(m, h, HI_ODO, &r) == 1 && le32(r.raw) < 2000000u) { v->odo_km = (int)le32(r.raw); v->ok |= HV_ODO; }
    if (hd_get(m, h, HI_OUTSIDE, &r) == 1 && r.raw[0] != 0xff) { v->outside_x10 = r.raw[0] * 5 - 400; v->ok |= HV_OUTSIDE; }
}
