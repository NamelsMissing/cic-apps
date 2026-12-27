/* test_hmidata.c: hmi_data gegen ein kuenstliches "HmiMain" (ELF mit .dynsym/Hash, drei Objekte). Alles erfunden,
 * keine BMW-Daten. Mit Dateinamen als Argument: Symbole einer echten Datei pruefen (nur lokal, nie im Repo). */
#include "hmi_data.h"
#include "testlib.h"
#include "vdata.h"
#include <stdlib.h>

#define IMG 0x08040000u
#define IMG_SZ 0x8000u
#define HEAP 0x10000000u
#define HEAP_SZ 0x20000u
#define VT(i) (0x09000000u + 0x100u * (unsigned)(i))

static unsigned char img[IMG_SZ], heap[HEAP_SZ];
static unsigned char *g_file;
static long g_flen;

static void p32(unsigned char *b, kc_u32 v) { b[0] = v; b[1] = v >> 8; b[2] = v >> 16; b[3] = v >> 24; }
static int rd(void *ctx, kc_u32 a, void *buf, kc_u32 n) {
    (void)ctx;
    if (a >= IMG && a + n <= IMG + IMG_SZ) { memcpy(buf, img + (a - IMG), n); return (int)n; }
    if (a >= HEAP && a + n <= HEAP + HEAP_SZ) { memcpy(buf, heap + (a - HEAP), n); return (int)n; }
    return -1;
}
static kc_u32 f32(long o) { return (kc_u32)g_file[o] | ((kc_u32)g_file[o + 1] << 8) | ((kc_u32)g_file[o + 2] << 16) | ((kc_u32)g_file[o + 3] << 24); }
static int rd_file(void *ctx, kc_u32 a, void *buf, kc_u32 n) {
    int i, ph = (int)f32(28), np = g_file[44];
    (void)ctx;
    for (i = 0; i < np; i++) {
        long p = ph + 32 * i;
        if (f32(p) == 1 && a >= f32(p + 8) && a + n <= f32(p + 8) + f32(p + 16)) { memcpy(buf, g_file + f32(p + 4) + (a - f32(p + 8)), n); return (int)n; }
    }
    return -1;
}

static unsigned hash(const char *s) {
    unsigned h = 0, g;
    while (*s) { h = (h << 4) + (unsigned char)*s++; g = h & 0xf0000000u; if (g) h ^= g >> 24; h &= ~g; }
    return h;
}

/* ELF mit allen Symbolen ausser skip */
static void build(int skip) {
    unsigned i, str = 0x4000, sp = 1, sym = 0x1000, hsh = 0x200, dyn = 0x100, nb = 7;
    memset(img, 0, sizeof img);
    memcpy(img, "\177ELF\1\1\1", 7);
    p32(img + 28, 52); img[42] = 32; img[44] = 2;
    p32(img + 52, 1); p32(img + 52 + 8, IMG); p32(img + 52 + 16, IMG_SZ);
    p32(img + 84, 2); p32(img + 84 + 8, IMG + dyn); p32(img + 84 + 16, 48);
    p32(img + dyn, 4); p32(img + dyn + 4, IMG + hsh);
    p32(img + dyn + 8, 5); p32(img + dyn + 12, IMG + str);
    p32(img + dyn + 16, 6); p32(img + dyn + 20, IMG + sym);
    p32(img + dyn + 24, 10); p32(img + dyn + 28, 0x3000);
    p32(img + hsh, nb); p32(img + hsh + 4, HI_COUNT + 1);
    for (i = 0; i < HI_COUNT; i++) {
        const char *nm = (int)i == skip ? "x" : g_hd_items[i].sym;
        unsigned b = hash(nm) % nb, k = i + 1;
        strcpy((char *)img + str + sp, nm);
        p32(img + sym + 16 * k, sp);
        p32(img + sym + 16 * k + 4, VT(i));
        img[sym + 16 * k + 14] = 5;
        sp += (unsigned)strlen(nm) + 1;
        memcpy(img + hsh + 8 + 4 * nb + 4 * k, img + hsh + 8 + 4 * b, 4);
        p32(img + hsh + 8 + 4 * b, k);
    }
}

static unsigned char *el(kc_u32 obj, int i) { return heap + (obj - HEAP) + g_hd_items[i].off; }
static void object(kc_u32 obj, int cls) {
    int i;
    for (i = 0; i < HI_COUNT; i++) if (g_hd_items[i].cls == cls) p32(el(obj, i), VT(i) + 8);
}
static void value(kc_u32 obj, int i, const char *hex) {
    unsigned char *p = el(obj, i) + 0x7c;
    p32(el(obj, i) + 0x64, 1);
    for (; hex[0]; hex += 2) { unsigned x; sscanf(hex, "%2x", &x); *p++ = (unsigned char)x; }
}

int main(int argc, char **argv) {
    kc_mem m;
    hd_map h;
    hd_values v;
    hd_raw r;
    const kc_u32 A = HEAP + 0x100, B = HEAP + 0x8000, K = HEAP + 0x10000, C = HEAP + 0x14000;
    memset(&m, 0, sizeof m);
    if (argc > 1) { /* echte Datei: alle Symbole da? */
        FILE *f = fopen(argv[1], "rb");
        int i;
        if (!f) return 2;
        fseek(f, 0, SEEK_END); g_flen = ftell(f); rewind(f);
        g_file = malloc((size_t)g_flen);
        if (!g_file || fread(g_file, 1, (size_t)g_flen, f) != (size_t)g_flen) return 2;
        fclose(f);
        m.read = rd_file;
        printf("Klassen mit allen Symbolen: %d von %d\n", hd_layout(&m, IMG, &h), HC_COUNT);
        for (i = 0; i < HI_COUNT; i++) printf("%-16s 0x%x\n", g_hd_items[i].name, h.vt[i]);
        return 0;
    }
    m.read = rd;
    build(-1);
    CHECK_EQ(hd_layout(&m, IMG, &h), 3);
    CHECK_EQ(h.vt[HI_RPM], VT(HI_RPM) + 8);
    /* zwei Fahrzeugobjekte: benutzt wird das mit gueltigen Werten; dazu ein falscher Treffer */
    object(A, HC_VEHICLE);
    object(B, HC_VEHICLE);
    object(K, HC_KOMBI);
    object(C, HC_CLIMATE);
    p32(heap + 0x1f000, VT(HI_RPM) + 8);
    value(B, HI_SPEED, "4006");       /* 1600 / 64 = 25 km/h */
    value(B, HI_RPM, "401f");         /* 8000 / 4 = 2000 */
    value(B, HI_TEMP, "8a80");        /* 138 - 48 = 90, 128 - 48 = 80 */
    value(B, HI_TORQUE, "9cff");      /* -100 / 2 = -50 */
    value(B, HI_REVERSE, "02000000");
    value(B, HI_ODO, "40e20100");     /* 123456 */
    value(K, HI_FUEL, "00000000000000002a0000000000000058020000"); /* 42 l, 600 km */
    value(C, HI_OUTSIDE, "57");       /* 87 / 2 - 40 = 3,5 */
    hd_scan(&m, &h, HEAP, heap, HEAP_SZ);
    CHECK_EQ(h.n[HC_VEHICLE], 2);
    CHECK_EQ(h.rejected, 1);
    CHECK_EQ(hd_choose(&m, &h), 3);
    CHECK_EQ(h.obj[HC_VEHICLE][h.use[HC_VEHICLE]], B);
    hd_read(&m, &h, &v);
    CHECK_EQ(v.speed_x10, 250);
    CHECK_EQ(v.rpm, 2000);
    CHECK_EQ(v.coolant, 90);
    CHECK_EQ(v.oil, 80);
    CHECK_EQ(v.torque, -50);
    CHECK_EQ(v.reverse, 2);
    CHECK_EQ(v.odo_km, 123456);
    CHECK_EQ(v.fuel_l, 42);
    CHECK_EQ(v.range_km, 600);
    CHECK_EQ(v.outside_x10, 35);
    CHECK_EQ(v.ok & HV_GEAR, 0);      /* kein gueltiger Wert */
    value(B, HI_SPEED, "ffff");       /* unsinnig: wird nicht geliefert */
    value(B, HI_TEMP, "ffff");
    hd_read(&m, &h, &v);
    CHECK_EQ(v.ok & (HV_SPEED | HV_COOLANT | HV_OIL), 0);
    p32(el(B, HI_RPM), 0);            /* Objekt freigegeben */
    CHECK_EQ(hd_get(&m, &h, HI_RPM, &r), -1);
    /* anderer Softwarestand: ein Symbol fehlt oder ein Element liegt woanders -> Klasse wird nicht benutzt */
    build(HI_PDC);
    CHECK_EQ(hd_layout(&m, IMG, &h), 2);
    CHECK_EQ(h.cls_ok[HC_VEHICLE], 0);
    build(-1);
    hd_layout(&m, IMG, &h);
    memset(heap, 0, sizeof heap);
    object(A, HC_VEHICLE);
    p32(el(A, HI_CLAMP), 0x1234);
    hd_scan(&m, &h, HEAP, heap, HEAP_SZ);
    CHECK_EQ(hd_choose(&m, &h), 0);
    hd_read(&m, &h, &v);
    CHECK_EQ(v.ok, 0);
    /* Stand: Tempo 0 aus der BMW-Oberflaeche genuegt nicht, Bestaetigung noetig; Tempo > 0 hebt sie auf */
    vdata_init(VSRC_HMI, 0);
    vdata_inject(V_SPEED, 0, 1, 1000);
    vdata_update(1000);
    vdata_inject(V_SPEED, 0, 1, 9000);
    vdata_update(9000);
    CHECK_EQ(vdata_parked(), 0);
    CHECK_EQ(vdata_speed_known(), 0);
    vdata_confirm_parked(1);
    CHECK_EQ(vdata_parked(), 1);
    vdata_inject(V_SPEED, 30, 1, 9100);
    vdata_update(9100);
    CHECK_EQ(vdata_parked(), 0);
    CHECK_EQ(vdata_speed_known(), 1);
    vdata_inject(V_SPEED, 0, 1, 9200);
    vdata_update(9200);
    CHECK_EQ(vdata_parked(), 0);
    TEST_DONE();
}
