/* test_knob.c: knob_core gegen ein kuenstliches "HmiMain" im Speicher (ELF mit .dynsym/Hash, Handler-Code
 * mit den erwarteten SH4-Befehlsmustern, ein CCS-Reglerobjekt mit Proxy). Prueft auch, dass Abweichungen
 * erkannt werden (fehlendes Symbol, Handler passen nicht zusammen). Alles erfunden, keine BMW-Daten. */
#include "knob_core.h"
#include "testlib.h"

#define IMG_BASE 0x08040000u
#define IMG_SIZE 0x20000u
#define HEAP_BASE 0x10000000u
#define HEAP_SIZE 0x4000u

static unsigned char img[IMG_SIZE], heap[HEAP_SIZE];
static int reads, writes;
static kc_u32 last_write_addr;

static int mem_write(void *ctx, kc_u32 addr, const void *buf, kc_u32 n) {
    (void)ctx;
    writes++;
    last_write_addr = addr;
    if (addr >= HEAP_BASE && addr + n <= HEAP_BASE + HEAP_SIZE) { memcpy(heap + (addr - HEAP_BASE), buf, n); return (int)n; }
    return -1;
}

static kc_u32 hget32(kc_u32 addr) {
    const unsigned char *b = heap + (addr - HEAP_BASE);
    return (kc_u32)b[0] | ((kc_u32)b[1] << 8) | ((kc_u32)b[2] << 16) | ((kc_u32)b[3] << 24);
}

static int mem_read(void *ctx, kc_u32 addr, void *buf, kc_u32 n) {
    (void)ctx;
    reads++;
    if (addr >= IMG_BASE && addr + n <= IMG_BASE + IMG_SIZE) { memcpy(buf, img + (addr - IMG_BASE), n); return (int)n; }
    if (addr >= HEAP_BASE && addr + n <= HEAP_BASE + HEAP_SIZE) { memcpy(buf, heap + (addr - HEAP_BASE), n); return (int)n; }
    return -1;
}

static void put32(unsigned char *m, kc_u32 off, kc_u32 v) { m[off] = v; m[off + 1] = v >> 8; m[off + 2] = v >> 16; m[off + 3] = v >> 24; }
static void put16(unsigned char *m, kc_u32 off, unsigned v) { m[off] = v; m[off + 1] = v >> 8; }
static void hput32(kc_u32 addr, kc_u32 v) { put32(heap, addr - HEAP_BASE, v); }

static const char *const syms[] = {KC_SYM_CCS_OBJ, KC_SYM_CCS_TURN, KC_SYM_CCS_PUSH, KC_SYM_CCS_ON_TURN, KC_SYM_CCS_ON_PUSH};
#define NSYM 5
#define SYMTAB 0x1000u
#define STRTAB 0x1200u
#define HASH 0x1800u
#define DYN 0x1900u
#define CODE_TURN 0x4000u
#define CODE_PUSH 0x5000u
#define VT_BASE 0x8000u
#define GATE 0x88u   /* 0x7c + 3*4 */
#define PROXYOFF 0x14u
#define M_TURN 0x754u
#define M_PUSH 0x7b4u
#define OBJ 0x10000100u
#define PROXY 0x10001000u

static kc_u32 sym_value(int i) {
    if (i == 3) return IMG_BASE + CODE_TURN;
    if (i == 4) return IMG_BASE + CODE_PUSH;
    return IMG_BASE + VT_BASE + (kc_u32)i * 0x40;
}

static void handler(kc_u32 off, unsigned member, int gate_ok) {
    /* 0: mov.l @(5,r5),r4 (0x5455) ; 2: mov.w @(10,PC),r1 (0x910a) -> Literal bei 2+4+20 = 26 */
    put16(img, off + 0, 0x5455);
    put16(img, off + 2, 0x910a);
    put16(img, off + 26, member);
    /* 40: add #0x7c,r1 ; mov.l @(3,r1),r1 ; add #-3,r1 */
    put16(img, off + 40, 0x717c);
    put16(img, off + 42, gate_ok ? 0x5113 : 0x5114);
    put16(img, off + 44, 0x71fd);
}

static void build_image(int with_push_sym, int push_gate_ok) {
    kc_u32 i, stroff = 1;
    memset(img, 0, sizeof img);
    memset(heap, 0, sizeof heap);
    /* ELF-Kopf */
    img[0] = 0x7f; img[1] = 'E'; img[2] = 'L'; img[3] = 'F'; img[4] = 1; img[5] = 1; img[6] = 1;
    put16(img, 16, 2); put16(img, 18, 42); put32(img, 20, 1);
    put32(img, 28, 52);            /* phoff */
    put16(img, 42, 32); put16(img, 44, 2);
    /* PT_LOAD und PT_DYNAMIC */
    put32(img, 52, 1); put32(img, 52 + 8, IMG_BASE); put32(img, 52 + 16, IMG_SIZE);
    put32(img, 84, 2); put32(img, 84 + 8, IMG_BASE + DYN); put32(img, 84 + 16, 5 * 8);
    put32(img, DYN + 0, 4); put32(img, DYN + 4, IMG_BASE + HASH);
    put32(img, DYN + 8, 5); put32(img, DYN + 12, IMG_BASE + STRTAB);
    put32(img, DYN + 16, 6); put32(img, DYN + 20, IMG_BASE + SYMTAB);
    put32(img, DYN + 24, 10); put32(img, DYN + 28, 0x500);
    put32(img, DYN + 32, 0);
    /* Symbole 1..NSYM, ein Hash-Eimer, Kette 1->2->...->NSYM */
    put32(img, HASH, 1); put32(img, HASH + 4, NSYM + 1); put32(img, HASH + 8, 1);
    for (i = 0; i < NSYM; i++) {
        kc_u32 s = SYMTAB + 16 * (i + 1);
        int skip = !with_push_sym && i == 4;
        const char *name = skip ? "anderes_symbol" : syms[i];
        memcpy(img + STRTAB + stroff, name, strlen(name) + 1);
        put32(img, s, stroff);
        put32(img, s + 4, sym_value((int)i));
        put16(img, s + 14, 1);
        stroff += (kc_u32)strlen(name) + 1;
        put32(img, HASH + 12 + 4 * (i + 1), i + 1 < NSYM ? i + 2 : 0);
    }
    handler(CODE_TURN, M_TURN, 1);
    handler(CODE_PUSH, M_PUSH, push_gate_ok);
    /* Reglerobjekt und Proxy */
    hput32(OBJ, sym_value(0) + 8);
    hput32(OBJ + PROXYOFF, PROXY);
    hput32(OBJ + GATE - 8, 0x11);
    hput32(OBJ + GATE - 4, 0x22);
    hput32(OBJ + GATE, 3);
    hput32(PROXY + M_TURN, sym_value(1) + 8);
    hput32(PROXY + M_PUSH, sym_value(2) + 8);
    /* Startposition (vor der ersten Botschaft) */
    hput32(OBJ + PROXYOFF + 0x14, PROXY + 0x900);
    hput32(PROXY + 0x900, (24u << 16) | 7u);
    /* keine Botschaft: Griff 0xff */
    hput32(PROXY + M_TURN + 0x7c + 8, 0xff);
    hput32(PROXY + M_PUSH + 0x7c + 8, 0xff);
}

static void turn_msg(int pos) {
    kc_u32 b = PROXY + M_TURN + 0x7c;
    hput32(b, 0x11); hput32(b + 4, 0x22); hput32(b + 8, ((kc_u32)pos << 16) | 0x01); hput32(b + 16, KC_GROUP_KNOB);
}

static void push_msg(int state, int group, int mask) {
    kc_u32 b = PROXY + M_PUSH + 0x7c;
    hput32(b, 0x11); hput32(b + 4, 0x22); hput32(b + 8, 0x02); hput32(b + 12, (kc_u32)state);
    hput32(b + 20, (kc_u32)group); hput32(b + 24, (kc_u32)mask);
}

int main(void) {
    kc_mem m;
    kc_layout l;
    kc_ctrl c[KC_MAX];
    const char *what;
    int n = 0, rc;
    kc_u32 before;
    m.ctx = 0;
    m.read = mem_read;
    m.write = 0;

    build_image(1, 1);
    rc = kc_layout_find(&m, IMG_BASE, &l, &what);
    CHECK_EQ(rc, KC_OK);
    CHECK_EQ(l.k[KC_CCS].ok, 1);
    CHECK_EQ(l.k[KC_EC].ok, 0); /* EC-Symbole fehlen: erlaubt */
    CHECK_EQ(l.k[KC_CCS].off_proxy, PROXYOFF);
    CHECK_EQ(l.k[KC_CCS].off_gate, GATE);
    CHECK_EQ(l.k[KC_CCS].off_turn, M_TURN);
    CHECK_EQ(l.k[KC_CCS].off_push, M_PUSH);
    kc_scan(&m, &l, HEAP_BASE, heap, HEAP_SIZE, c, &n, KC_MAX);
    CHECK_EQ(n, 1);
    CHECK_EQ(c[0].obj, OBJ);
    CHECK_EQ(c[0].from, 0x11);
    CHECK_EQ(c[0].to, 0x22);
    CHECK_EQ(kc_read(&m, &l, &c[0]), KC_OK);
    CHECK_EQ(c[0].pos, 7); /* Startposition */
    CHECK_EQ(c[0].received, 0);
    turn_msg(9);
    kc_read(&m, &l, &c[0]);
    CHECK_EQ(c[0].pos, 9);
    CHECK_EQ(c[0].received, 1);
    push_msg(1, KC_GROUP_KNOB, 1);
    kc_read(&m, &l, &c[0]);
    CHECK_EQ(c[0].push, 1);
    push_msg(0, KC_GROUP_KNOB, 1);
    kc_read(&m, &l, &c[0]);
    CHECK_EQ(c[0].push, 0);
    push_msg(1, 0x20, 1); /* andere Taste */
    kc_read(&m, &l, &c[0]);
    CHECK_EQ(c[0].push, 0);
    /* Botschaft von einem anderen Absender aendert nichts */
    hput32(PROXY + M_TURN + 0x7c, 0x99);
    hput32(PROXY + M_TURN + 0x7c + 8, (30u << 16) | 1u);
    kc_read(&m, &l, &c[0]);
    CHECK_EQ(c[0].pos, 9);
    /* nur lesen: Speicher nach allen Aufrufen unveraendert bis auf unsere eigenen Testaenderungen */
    before = (kc_u32)reads;
    CHECK(before > 0);
    CHECK_EQ(heap[OBJ - HEAP_BASE + GATE], 3);

    /* Stummschalten: ohne Schreib-Rueckruf nichts */
    CHECK_EQ(kc_mute(&m, &c[0]), KC_E_WRITE);
    CHECK_EQ(writes, 0);
    m.write = mem_write;
    CHECK_EQ(c[0].gate, OBJ + GATE);
    CHECK_EQ(kc_mute(&m, &c[0]), KC_OK);
    CHECK_EQ(c[0].muted, 1);
    CHECK_EQ(c[0].saved, 3);
    CHECK_EQ(hget32(OBJ + GATE), KC_SENTINEL);
    CHECK_EQ(last_write_addr, OBJ + GATE); /* nur das Gate */
    turn_msg(12);                          /* Werte kommen trotzdem an */
    kc_read(&m, &l, &c[0]);
    CHECK_EQ(c[0].pos, 12);
    hput32(OBJ + GATE, 4);                 /* HmiMain setzt neue Betriebsart */
    CHECK_EQ(kc_keep_muted(&m, &c[0]), KC_OK);
    CHECK_EQ(c[0].saved, 4);
    CHECK_EQ(hget32(OBJ + GATE), KC_SENTINEL);
    CHECK_EQ(kc_unmute(&m, &c[0]), KC_OK);
    CHECK_EQ(hget32(OBJ + GATE), 4);
    CHECK_EQ(c[0].muted, 0);
    hput32(OBJ + GATE, 7);                 /* inaktive Betriebsart: nichts schreiben */
    writes = 0;
    CHECK_EQ(kc_mute(&m, &c[0]), KC_OK);
    CHECK_EQ(c[0].muted, 0);
    CHECK_EQ(writes, 0);
    hput32(OBJ + GATE, KC_SENTINEL);       /* Rest eines abgestuerzten Laufs */
    CHECK_EQ(kc_mute(&m, &c[0]), KC_E_STATE);
    CHECK_EQ(kc_restore_gate(&m, OBJ + GATE, 5), KC_OK);
    CHECK_EQ(hget32(OBJ + GATE), 5);
    CHECK_EQ(kc_restore_gate(&m, OBJ + GATE, 9), KC_E_STATE); /* nur gueltige Betriebsarten zurueck */
    hput32(OBJ + GATE, 3);
    CHECK_EQ(kc_restore_gate(&m, OBJ + GATE, 5), KC_OK);      /* nichts von uns drin: unveraendert */
    CHECK_EQ(hget32(OBJ + GATE), 3);
    m.write = 0;

    /* Fehlerfaelle */
    build_image(0, 1);
    CHECK_EQ(kc_layout_find(&m, IMG_BASE, &l, &what), KC_E_SYM);
    build_image(1, 0);
    CHECK_EQ(kc_layout_find(&m, IMG_BASE, &l, &what), KC_E_CODE);
    build_image(1, 1);
    img[1] = 'X';
    CHECK_EQ(kc_layout_find(&m, IMG_BASE, &l, &what), KC_E_ELF);
    /* Objekt mit falschem Proxy wird nicht genommen */
    build_image(1, 1);
    kc_layout_find(&m, IMG_BASE, &l, &what);
    hput32(PROXY + M_PUSH, 0x12345678);
    n = 0;
    kc_scan(&m, &l, HEAP_BASE, heap, HEAP_SIZE, c, &n, KC_MAX);
    CHECK_EQ(n, 0);
    TEST_DONE();
}
