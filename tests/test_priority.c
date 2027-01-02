/* Eigene Testdaten, kein Abbild eines Fahrzeuges. */
#include "testlib.h"
#include "hmi_data.h"

static unsigned char heap[4096];
static void put(unsigned char *p, unsigned x) {
    p[0] = x; p[1] = x >> 8; p[2] = x >> 16; p[3] = x >> 24;
}
static int read_fake(void *ctx, kc_u32 addr, void *b, kc_u32 n) {
    if (addr >= sizeof heap || n > sizeof heap - addr) return -1;
    memcpy(b, heap + addr, n);
    return (int)n;
}
static void field(hd_raw *r, unsigned n) { r->ok = 1; put(r->raw, n); }
static void clear_frame(hd_map *h, hd_frame *f) {
    memset(h, 0, sizeof *h);
    memset(f, 0, sizeof *f);
    h->verified = 1;
    h->n[HC_VEHICLE] = 1;
    field(&f->sources[HI_GEAR][0], 3);
    field(&f->sources[HI_REVERSE][0], 3);
    field(&f->sources[HI_SPEED][0], 0);
    f->selected[HI_GEAR] = f->sources[HI_GEAR][0];
    f->selected[HI_REVERSE] = f->sources[HI_REVERSE][0];
    f->selected[HI_SPEED] = f->sources[HI_SPEED][0];
    h->extra[HX_REAR].n = h->extra[HX_PARK].n = h->extra[HX_VIDEO].n = 1;
    field(&f->extra[HX_REAR][0], 2); put(f->extra[HX_REAR][0].raw + 20, 2);
    field(&f->extra[HX_PARK][0], 0);
    field(&f->extra[HX_VIDEO][0], 0);
}

int main(void) {
    static hd_frame f;
    hd_map h;
    hd_values v;
    hd_raw r;
    kc_mem m = {0, read_fake, 0};
    int i, t = 0;
    unsigned el = 32 + g_hd_items[HI_GEAR].off;
    CHECK_EQ(hd_prepare(&m, 0x8040000u, &h), 0);
    CHECK_EQ(h.verified, 0);
    h.n[HC_VEHICLE] = 2;
    h.obj[HC_VEHICLE][0] = 32; h.obj[HC_VEHICLE][1] = 232;
    h.vt[HI_GEAR] = 123;
    put(heap + el, 123); put(heap + el + 200, 123);
    put(heap + el + 124, 77);
    CHECK_EQ(hd_get(&m, &h, HI_GEAR, &r), 0);
    CHECK_EQ(r.raw[0], 0);
    put(heap + el + 200 + 100, 1); put(heap + el + 200 + 124, 2);
    CHECK_EQ(hd_get(&m, &h, HI_GEAR, &r), 1); CHECK_EQ(r.raw[0], 2);
    put(heap + el + 100, 1);
    CHECK_EQ(hd_get(&m, &h, HI_GEAR, &r), -2); CHECK_EQ(r.raw[0], 0);
    put(heap + el + 124, 2);
    CHECK_EQ(hd_get(&m, &h, HI_GEAR, &r), 1);
    put(heap + el, 0);
    CHECK_EQ(hd_get(&m, &h, HI_GEAR, &r), -1);
    memset(&r, 0, sizeof r);
    put(r.raw + 4, 75); CHECK_EQ(hd_kombi_temp(&r, &t), 0);
    r.ok = 1; CHECK_EQ(hd_kombi_temp(&r, &t), 1); CHECK_EQ(t, -25);
    put(r.raw + 4, 216); put(r.raw + 8, 1);
    CHECK_EQ(hd_kombi_temp(&r, &t), 1); CHECK_EQ(t, 200);
    put(r.raw + 8, 2); CHECK_EQ(hd_kombi_temp(&r, &t), 0);
    put(r.raw + 8, 0); put(r.raw + 4, 4095); CHECK_EQ(hd_kombi_temp(&r, &t), 0);
    clear_frame(&h, &f);
    f.outside_kombi = 200; f.outside_ok = 1;
    hd_decode(&f, &v); CHECK_EQ(v.outside_x10, 200); CHECK(v.ok & HV_OUTSIDE);
    field(&f.selected[HI_OUTSIDE], 80); hd_decode(&f, &v); CHECK_EQ(v.ok & HV_OUTSIDE, 0);
    CHECK_EQ(hd_priority(&h, &f), 0);
    f.app = 11; CHECK(hd_priority(&h, &f) & HB_APP);
    f.app = -1; CHECK(hd_priority(&h, &f) & HB_UNKNOWN);
    f.app = 0;
    field(&f.sources[HI_GEAR][0], 2); CHECK(hd_priority(&h, &f) & HB_GEAR);
    field(&f.sources[HI_GEAR][0], 3);
    h.n[HC_VEHICLE] = 2;
    field(&f.sources[HI_REVERSE][1], 2); CHECK(hd_priority(&h, &f) & HB_GEAR);
    field(&f.sources[HI_SPEED][1], 1); CHECK(hd_priority(&h, &f) & HB_MOTION);
    clear_frame(&h, &f);
    put(f.extra[HX_PARK][0].raw + 4, 1); CHECK(hd_priority(&h, &f) & HB_MENU);
    put(f.extra[HX_PARK][0].raw + 4, 0);
    field(&f.extra[HX_VIDEO][0], 3); CHECK(hd_priority(&h, &f) & HB_VIDEO);
    field(&f.extra[HX_VIDEO][0], 0);
    f.extra[HX_REAR][0].ok = 0; CHECK(hd_priority(&h, &f) & HB_UNKNOWN);
    for (i = HX_REAR; i <= HX_SIDE; i++) {
        clear_frame(&h, &f);
        h.extra[i].n = 2;
        field(&f.extra[i][1], 2);
        put(f.extra[i][1].raw + 20 - 4 * (i - HX_REAR), 1);
        CHECK(hd_priority(&h, &f) & HB_CAMERA);
    }
    clear_frame(&h, &f); h.incomplete = 1;
    CHECK(hd_priority(&h, &f) & HB_UNKNOWN);
    h.incomplete = 0; h.extra[HX_PARK].overflow = 1;
    CHECK(hd_priority(&h, &f) & HB_UNKNOWN);
    TEST_DONE();
}
