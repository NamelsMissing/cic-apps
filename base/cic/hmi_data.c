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

/* Eigene Kompatibilitaetspruefung fuer genau einen nicht verschobenen Build.
 * Keine BMW-Codebytes: kurze Vergleichssummen der relevanten Lesefunktionen. */
static int code_matches(const kc_mem *m) {
    static const char build[] = "CIC_L6_1107_Release B1107-501-1123S Build 46 - Rev:76617";
    static const struct { kc_u32 at, len, sum; } checks[] = {
        {0x894c47c,16,0x626e2541u}, {0x8d1b26c,18,0xbfdf614bu},
        {0x8b8d65e,8,0x9feb46d2u}, {0x8b8d83e,8,0x2d625dccu},
        {0x8b90186,8,0x725c8c30u}, {0x8ce4cc6,8,0x9feb46d2u},
        {0x8be30f2,8,0x4dad7faeu}, {0x8be3142,8,0x2d1b7f63u},
        {0x8b909f6,8,0x9feb46d2u}, {0x8b8eee2,8,0x9feb46d2u},
        {0x8b8f072,8,0x524c3f85u}, {0x8b8e336,8,0x9feb46d2u},
        {0x8b8e476,8,0x7378229au}, {0x8cc8d96,8,0x9feb46d2u}, {0x8cc92e2,8,0x9feb46d2u}
    };
    unsigned char b[64];
    unsigned i, j;
    if (m->read(m->ctx, 0x91286d8, b, sizeof build - 1) != (int)sizeof build - 1 ||
        memcmp(b, build, sizeof build - 1)) return 0;
    for (i = 0; i < sizeof checks / sizeof checks[0]; i++) {
        kc_u32 hash = 2166136261u;
        if (m->read(m->ctx, checks[i].at, b, checks[i].len) != (int)checks[i].len) return 0;
        for (j = 0; j < checks[i].len; j++) hash = (hash ^ b[j]) * 16777619u;
        if (hash != checks[i].sum) return 0;
    }
    return 1;
}

const char *const hd_extra_name[HX_COUNT] = {"outside_kombi", "rear", "top", "side", "park", "pdc_function", "video"};
#define EXTRA(p, e, off, len) {"_ZTV" p, "_ZTVN" p e "E", off, len}
static const struct { const char *parent, *sym; kc_u32 off, len; } extra[HX_COUNT] = {
    EXTRA("18CPxyKombiInterface", "21CKombiExternalDisplay", 0xcc4, 12),
    EXTRA("18CPxyCameraRearView", "15CRearViewStatus", 0x738, 24),
    EXTRA("17CPxyCameraTopView", "14CTopViewStatus", 0x738, 20),
    EXTRA("18CPxyCameraSideView", "15CSideViewStatus", 0x738, 16),
    EXTRA("30CPxyCANDevicesParkingFunctions", "22CParkingActivationMode", 0x7b8, 8),
    EXTRA("30CPxyCANDevicesParkingFunctions", "18CPDCStatusFunction", 0x944, 4),
    EXTRA("13CPxyVideoSink", "19CCurrentVideoSource", 0xc80, 4)
};

int hd_prepare(const kc_mem *m, kc_u32 base, hd_map *h) {
    kc_elf e;
    kc_u32 x, y;
    int i, n;
    memset(h, 0, sizeof *h);
    if (base != 0x8040000u || !code_matches(m) || kc_elf_open(m, base, &e) != KC_OK) return 0;
    n = hd_layout(m, base, h);
    if (!n) return 0;
    for (i = 0; i < HX_COUNT; i++) {
        if (kc_elf_sym(m, &e, extra[i].parent, &x) || kc_elf_sym(m, &e, extra[i].sym, &y) || !x || !y) continue;
        h->extra[i].parent = x + 8;
        h->extra[i].vt = y + 8;
    }
    if (!kc_elf_sym(m, &e, "_ZTV22CHmiApplicationManager", &x) &&
        !rd32(m, x + 8 + 0x18, &y) && y == 0x894c47cu) h->manager = x + 8;
    h->verified = 1;
    return n;
}

static void extra_scan(const kc_mem *m, hd_map *h, kc_u32 a, kc_u32 w) {
    int i;
    for (i = 0; i < HX_COUNT; i++) {
        hd_extra *x = &h->extra[i];
        kc_u32 p;
        if (!x->vt || w != x->vt || a <= extra[i].off) continue;
        if (rd32(m, a - extra[i].off, &p) || p != x->parent) continue;
        if (x->n < HD_INST) x->obj[x->n++] = a;
        else x->overflow = 1;
    }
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
        if (h->verified && w) extra_scan(m, h, addr + i, w);
        for (c = 0; c < HC_COUNT; c++) {
            kc_u32 off = g_hd_items[k_anchor[c]].off, a = addr + i;
            if (!h->cls_ok[c] || w != h->vt[k_anchor[c]]) continue;
            if (a <= off || !check(m, h, c, a - off)) h->rejected++;
            else if (h->n[c] < HD_INST) h->obj[c][h->n[c]++] = a - off;
            else h->incomplete = 1;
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

/* Pro Element genau ein zusammenhaengender Lesezugriff. Ungueltige Nutzdaten
 * nie ausgeben, auch nicht als Hexdump (enthalten ggf. alte Speicherreste). */
static int one(const kc_mem *m, kc_u32 el, kc_u32 vt, unsigned len, hd_raw *r) {
    unsigned char b[EL_DATA + HD_RAW];
    unsigned n = EL_DATA + len;
    memset(r, 0, sizeof *r);
    if (!vt || len > HD_RAW || m->read(m->ctx, el, b, n) != (int)n || le32(b) != vt)
        return r->ok = -1;
    if (le32(b + EL_VALID) != 1) return 0;
    memcpy(r->raw, b + EL_DATA, len);
    return r->ok = 1;
}

static int collect(const kc_mem *m, const hd_map *h, int item, hd_raw *src, hd_raw *r) {
    const hd_item *it = &g_hd_items[item];
    int k, c = it->cls, error = 0, conflict = 0;
    memset(r, 0, sizeof *r);
    for (k = 0; k < h->n[c]; k++) {
        int ok = one(m, h->obj[c][k] + it->off, h->vt[item], it->len, &src[k]);
        if (ok < 0) error = 1;
        if (ok != 1) continue;
        if (r->ok && memcmp(r->raw, src[k].raw, it->len)) conflict = 1;
        else *r = src[k];
    }
    if (conflict || !h->n[c] || error) {
        memset(r, 0, sizeof *r);
        r->ok = conflict ? -2 : -1;
    }
    return r->ok;
}

int hd_get(const kc_mem *m, const hd_map *h, int item, hd_raw *r) {
    hd_raw src[HD_INST];
    return collect(m, h, item, src, r);
}

int hd_kombi_temp(const hd_raw *r, int *out) {
    int t;
    unsigned unit = le32(r->raw + 8);
    if (r->ok != 1 || unit > 1 || le16(r->raw + 4) >= 0xfff) return 0;
    t = le16(r->raw + 4) * 5 - 400;
    if (unit == 1) {
        t = (t - 320) * 5;
        t = (t + (t < 0 ? -4 : 4)) / 9;
    }
    if (t < -500 || t > 700) return 0;
    *out = t;
    return 1;
}

/* Sperrgruende sammeln, nicht die erste passende Quelle als Freigabe nehmen.
 * Das ist KEIN Nachweis des Stillstands oder der Freigabe nach Verdrängung. */
unsigned hd_priority(const hd_map *h, const hd_frame *f) {
    int i, k;
    unsigned flags = 0;
    if (!h->verified || h->incomplete || f->app < 0) flags |= HB_UNKNOWN;
    if (f->app > 0) flags |= HB_APP;
    if (f->selected[HI_SPEED].ok != 1 || f->selected[HI_GEAR].ok != 1 ||
        f->selected[HI_REVERSE].ok != 1) flags |= HB_UNKNOWN;
    for (k = 0; k < h->n[HC_VEHICLE]; k++) {
        const hd_raw *g = &f->sources[HI_GEAR][k], *r = &f->sources[HI_REVERSE][k];
        const hd_raw *s = &f->sources[HI_SPEED][k], *p = &f->sources[HI_PDC][k];
        if ((g->ok == 1 && le32(g->raw) != 3) || (r->ok == 1 && le32(r->raw) == 2)) flags |= HB_GEAR;
        if (r->ok == 1 && le32(r->raw) != 1 && le32(r->raw) != 3 && le32(r->raw) != 2) flags |= HB_UNKNOWN;
        if (s->ok == 1 && le16(s->raw) != 0) flags |= HB_MOTION;
        if (p->ok == 1 && le32(p->raw) != 0) flags |= HB_PDC;
    }
    for (i = HX_REAR; i < HX_COUNT; i++) {
        int valid = 0;
        if (h->extra[i].overflow) flags |= HB_UNKNOWN;
        for (k = 0; k < h->extra[i].n; k++) {
            const hd_raw *r = &f->extra[i][k];
            unsigned a = le32(r->raw);
            if (r->ok < 0) flags |= HB_UNKNOWN;
            if (r->ok != 1) continue;
            valid++;
            if (i == HX_PARK) {
                if (le32(r->raw + 4) != 0) flags |= HB_MENU;
            } else if (i == HX_VIDEO) {
                if (a != 0) flags |= HB_VIDEO;
            } else if (i == HX_PDC) {
                /* Qualifikation ist kein Freigabesignal. */
                if (a & 0x20u) flags |= HB_PDC;
            } else if (a != 2 || le32(r->raw + extra[i].len - 4) != 2) flags |= HB_CAMERA;
        }
        if (!valid && (i == HX_REAR || i == HX_PARK || i == HX_VIDEO)) flags |= HB_UNKNOWN;
    }
    return flags;
}

static int active_app(const kc_mem *m, const hd_map *h) {
    kc_u32 vt, a;
    if (!h->verified || !h->manager || rd32(m, 0x92e1918u, &vt) || vt != h->manager ||
        rd32(m, 0x92e1918u + 0x3c, &a) || a > 0xffffu) return -1;
    return (int)a;
}

void hd_sample(const kc_mem *m, const hd_map *h, hd_frame *f) {
    int i, k, app, temp = 0, have = 0, mismatch = 0;
    memset(f, 0, sizeof *f);
    app = active_app(m, h);
    for (i = 0; i < HI_COUNT; i++)
        collect(m, h, i, f->sources[i], &f->selected[i]);
    for (i = 0; i < HX_COUNT; i++) {
        const hd_extra *x = &h->extra[i];
        for (k = 0; k < x->n; k++) {
            hd_raw *r = &f->extra[i][k];
            kc_u32 parent;
            int t;
            if (rd32(m, x->obj[k] - extra[i].off, &parent) || parent != x->parent) r->ok = -1;
            else one(m, x->obj[k], x->vt, extra[i].len, r);
            if (i == HX_TEMP && hd_kombi_temp(r, &t)) {
                if (have && t != temp) mismatch = 1;
                have = 1; temp = t;
            }
        }
    }
    f->outside_ok = mismatch || h->extra[HX_TEMP].overflow ? -1 : have;
    f->outside_kombi = temp;
    f->app = active_app(m, h);
    if (f->app != app) f->app = -1;
    f->reasons = hd_priority(h, f);
}

void hd_decode(const hd_frame *f, hd_values *v) {
    hd_raw r;
    int x;
    memset(v, 0, sizeof *v);
    if ((r = f->selected[HI_SPEED]).ok == 1 && (x = le16(r.raw)) < 400 * 64) { v->speed_x10 = x * 10 / 64; v->ok |= HV_SPEED; }
    if ((r = f->selected[HI_RPM]).ok == 1 && (x = le16(r.raw)) < 10000 * 4) { v->rpm = x / 4; v->ok |= HV_RPM; }
    if ((r = f->selected[HI_TEMP]).ok == 1) {
        if (r.raw[0] != 0xff) { v->coolant = r.raw[0] - 48; v->ok |= HV_COOLANT; }
        if (r.raw[1] != 0xff) { v->oil = r.raw[1] - 48; v->ok |= HV_OIL; }
    }
    if ((r = f->selected[HI_TORQUE]).ok == 1) {
        x = (short)le16(r.raw);
        if (x > -4000 && x < 4000) { v->torque = x / 2; v->ok |= HV_TORQUE; }
    }
    if ((r = f->selected[HI_GEAR]).ok == 1) { v->gear = (int)le32(r.raw); v->ok |= HV_GEAR; }
    if ((r = f->selected[HI_REVERSE]).ok == 1) { v->reverse = (int)le32(r.raw); v->ok |= HV_REVERSE; }
    if ((r = f->selected[HI_FUEL]).ok == 1) {
        if (r.raw[8] != 0xff) { v->fuel_l = r.raw[8]; v->ok |= HV_FUEL; }
        if ((x = le16(r.raw + 16)) < 0xfff) { v->range_km = x; v->ok |= HV_RANGE; }
    }
    if ((r = f->selected[HI_ODO]).ok == 1 && le32(r.raw) < 2000000u) { v->odo_km = (int)le32(r.raw); v->ok |= HV_ODO; }
    if ((r = f->selected[HI_OUTSIDE]).ok == 1 && r.raw[0] != 0xff) { v->outside_x10 = r.raw[0] * 5 - 400; v->ok |= HV_OUTSIDE; }
    if ((v->ok & HV_OUTSIDE) && v->outside_x10 > 700) v->ok &= ~HV_OUTSIDE;
    if (f->outside_ok < 0 || f->selected[HI_OUTSIDE].ok == -2 ||
        (f->outside_ok == 1 && (v->ok & HV_OUTSIDE) && v->outside_x10 != f->outside_kombi))
        v->ok &= ~HV_OUTSIDE;
    else if (f->outside_ok == 1) { v->outside_x10 = f->outside_kombi; v->ok |= HV_OUTSIDE; }
}

void hd_read(const kc_mem *m, const hd_map *h, hd_values *v) {
    hd_frame f;
    hd_sample(m, h, &f);
    hd_decode(&f, v);
}
