/* knob_core.c: siehe knob_core.h. Geschrieben wird nur das Gate (kc_mute/kc_keep_muted/kc_unmute/kc_restore_gate). */
#include "knob_core.h"
#include <string.h>

#define CCS_VALUES 0x7cu       /* Werte eines CCS-Mitglieds beginnen hier */
#define CCS_RANGE_PTR 0x14u    /* hinter dem Proxy-Zeiger: Zeiger auf Startposition/Anzahl */
#define CCS_RANGE_MEMBER 0x754u /* nur bei diesem Mitglieds-Versatz belegt */
#define EC_CURSOR_MEMBER 0x7c8u
#define EC_PUSH_MEMBER 0x748u
#define EC_CURSOR_VALUE 0x7eu
#define EC_PUSH_VALUE 0x7cu

static kc_u32 le32(const unsigned char *b) {
    return (kc_u32)b[0] | ((kc_u32)b[1] << 8) | ((kc_u32)b[2] << 16) | ((kc_u32)b[3] << 24);
}

static int rd32(const kc_mem *m, kc_u32 a, kc_u32 *v) {
    unsigned char b[4];
    if (m->read(m->ctx, a, b, 4) != 4) return KC_E_READ;
    *v = le32(b);
    return KC_OK;
}

const char *kc_err(int rc) {
    switch (rc) {
    case KC_OK: return "ok";
    case KC_E_READ: return "Lesefehler";
    case KC_E_ELF: return "kein gueltiges ELF/dynamic";
    case KC_E_SYM: return "Symbol fehlt";
    case KC_E_CODE: return "Handler-Code passt nicht";
    case KC_E_NONE: return "kein Reglerobjekt gefunden";
    case KC_E_WRITE: return "Schreiben/Kontrolle des Gates fehlgeschlagen";
    case KC_E_STATE: return "Gate haelt unerwarteten Wert";
    default: return "?";
    }
}

int kc_elf_open(const kc_mem *m, kc_u32 base, kc_elf *e) {
    unsigned char h[52], ph[32], dyn[8];
    kc_u32 phoff, i, lowest = 0xffffffffu, bias, dyn_at = 0, dyn_sz = 0;
    unsigned nph;
    memset(e, 0, sizeof *e);
    if (m->read(m->ctx, base, h, sizeof h) != (int)sizeof h) return KC_E_READ;
    if (h[0] != 0x7f || h[1] != 'E' || h[2] != 'L' || h[3] != 'F' || h[4] != 1 || h[5] != 1) return KC_E_ELF;
    if ((h[42] | (h[43] << 8)) != 32) return KC_E_ELF;
    phoff = le32(h + 28);
    nph = h[44] | (h[45] << 8);
    if (nph == 0 || nph > 64) return KC_E_ELF;
    for (i = 0; i < nph; i++) {
        if (m->read(m->ctx, base + phoff + 32 * i, ph, 32) != 32) return KC_E_READ;
        if (le32(ph) == 1 && (le32(ph + 8) & ~0xfffu) < lowest) lowest = le32(ph + 8) & ~0xfffu; /* PT_LOAD */
        if (le32(ph) == 2) { dyn_at = le32(ph + 8); dyn_sz = le32(ph + 16); }                       /* PT_DYNAMIC */
    }
    if (lowest == 0xffffffffu || !dyn_at || !dyn_sz) return KC_E_ELF;
    bias = base - lowest;
    for (i = 0; i + 8 <= dyn_sz; i += 8) {
        kc_u32 tag, val;
        if (m->read(m->ctx, dyn_at + bias + i, dyn, 8) != 8) return KC_E_READ;
        tag = le32(dyn);
        val = le32(dyn + 4);
        if (tag == 0) break;
        if (tag == 4 && !e->hash) e->hash = val + bias;        /* DT_HASH */
        else if (tag == 5 && !e->str) e->str = val + bias;     /* DT_STRTAB */
        else if (tag == 6 && !e->sym) e->sym = val + bias;     /* DT_SYMTAB */
        else if (tag == 10 && !e->strsz) e->strsz = val;       /* DT_STRSZ */
    }
    if (!e->hash || !e->str || !e->sym || !e->strsz) return KC_E_ELF;
    if (rd32(m, e->hash, &e->nbucket) || rd32(m, e->hash + 4, &e->nchain)) return KC_E_READ;
    if (!e->nbucket || e->nbucket > 0x100000u || e->nchain > 0x100000u) return KC_E_ELF;
    return KC_OK;
}

static kc_u32 sysv_hash(const char *s) {
    kc_u32 h = 0;
    while (*s) {
        kc_u32 top;
        h = (h << 4) + (unsigned char)*s++;
        top = h & 0xf0000000u;
        if (top) h ^= top >> 24;
        h &= ~top;
    }
    return h;
}

int kc_elf_sym(const kc_mem *m, const kc_elf *e, const char *name, kc_u32 *addr) {
    kc_u32 len = (kc_u32)strlen(name), idx, guard = 0;
    unsigned char s[16];
    char got[160];
    if (len + 1 > sizeof got) return KC_E_SYM;
    if (rd32(m, e->hash + 8 + 4 * (sysv_hash(name) % e->nbucket), &idx)) return KC_E_READ;
    while (idx) {
        kc_u32 nm;
        if (idx >= e->nchain || ++guard > e->nchain) return KC_E_ELF;
        if (m->read(m->ctx, e->sym + 16 * idx, s, 16) != 16) return KC_E_READ;
        nm = le32(s);
        if (nm + len < e->strsz && m->read(m->ctx, e->str + nm, got, len + 1) == (int)(len + 1) && memcmp(got, name, len + 1) == 0) {
            kc_u32 value = le32(s + 4);
            unsigned shndx = s[14] | (s[15] << 8);
            if (!shndx || !value) return KC_E_SYM; /* nur verwiesen, nicht definiert */
            *addr = value;
            return KC_OK;
        }
        if (rd32(m, e->hash + 8 + 4 * e->nbucket + 4 * idx, &idx)) return KC_E_READ;
    }
    return KC_E_SYM;
}

static unsigned w16(const unsigned char *c, int i) { return (unsigned)(c[i] | (c[i + 1] << 8)); }

int kc_ccs_code(const unsigned char *code, int n, kc_u32 *proxy, kc_u32 *member, kc_u32 *gate) {
    int k;
    *proxy = *member = *gate = 0;
    /* "mov.l @(d,Rm),r4" direkt gefolgt von "mov.w @(d,PC),Rn" mit Wert 0x700..0x8ff */
    for (k = 2; k + 1 < n && k < 0x200 && !*member; k += 2) {
        unsigned ins = w16(code, k), prev = w16(code, k - 2);
        int lit;
        if ((ins & 0xf000) != 0x9000 || (prev & 0xff00) != 0x5400) continue;
        lit = k + 4 + (int)(ins & 0xff) * 2;
        if (lit + 1 >= n) continue;
        if (w16(code, lit) < 0x700 || w16(code, lit) >= 0x900) continue;
        *member = w16(code, lit);
        *proxy = (prev & 0xf) * 4;
    }
    /* "add #0x7c,r1 ; mov.l @(d,r1),r1 ; add #-3,r1" -> Gate-Versatz */
    for (k = 0; k + 5 < n && !*gate; k += 2)
        if (w16(code, k) == 0x717c && (w16(code, k + 2) & 0xfff0) == 0x5110 && w16(code, k + 4) == 0x71fd)
            *gate = 0x7c + (w16(code, k + 2) & 0xf) * 4;
    return *proxy && *member && *gate ? KC_OK : KC_E_CODE;
}

int kc_ec_code(const unsigned char *code, int n, kc_u32 *gate) {
    int k;
    for (k = 0; k + 1 < n && k < 0x60; k += 2) {
        unsigned ins = w16(code, k);
        if ((ins & 0xf000) == 0x5000) { *gate = (ins & 0xf) * 4; return KC_OK; }
    }
    return KC_E_CODE;
}

static int vtab(const kc_mem *m, const kc_elf *e, const char *name, kc_u32 *vt) {
    kc_u32 a;
    int rc = kc_elf_sym(m, e, name, &a);
    if (rc == KC_OK) *vt = a + 8;
    return rc;
}

static int read_code(const kc_mem *m, const kc_elf *e, const char *name, unsigned char *buf, int n) {
    kc_u32 a;
    int rc = kc_elf_sym(m, e, name, &a);
    if (rc != KC_OK) return rc;
    return m->read(m->ctx, a & ~1u, buf, (kc_u32)n) == n ? KC_OK : KC_E_READ;
}

static int layout_ccs(const kc_mem *m, const kc_elf *e, kc_kind *k, const char **what) {
    static unsigned char code[0x800];
    kc_u32 p1, m1, g1, p2, m2, g2;
    int rc;
    *what = "CCS-Vtables";
    if ((rc = vtab(m, e, KC_SYM_CCS_OBJ, &k->vt_obj)) || (rc = vtab(m, e, KC_SYM_CCS_TURN, &k->vt_turn)) ||
        (rc = vtab(m, e, KC_SYM_CCS_PUSH, &k->vt_push)))
        return rc;
    *what = "onCCSRotaryEncoder";
    if ((rc = read_code(m, e, KC_SYM_CCS_ON_TURN, code, sizeof code)) || (rc = kc_ccs_code(code, sizeof code, &p1, &m1, &g1))) return rc;
    *what = "onCCSPushButton";
    if ((rc = read_code(m, e, KC_SYM_CCS_ON_PUSH, code, sizeof code)) || (rc = kc_ccs_code(code, sizeof code, &p2, &m2, &g2))) return rc;
    *what = "CCS-Vergleich";
    if (p1 != p2 || g1 != g2 || m1 == m2) return KC_E_CODE; /* beide Handler muessen zusammenpassen */
    k->off_proxy = p1;
    k->off_gate = g1;
    k->off_turn = m1;
    k->off_push = m2;
    k->ok = 1;
    return KC_OK;
}

static int layout_ec(const kc_mem *m, const kc_elf *e, kc_kind *k, const char **what) {
    unsigned char code[0x60];
    kc_u32 g1, g2;
    int rc;
    *what = "EC-Vtables";
    if ((rc = vtab(m, e, KC_SYM_EC_OBJ, &k->vt_obj)) || (rc = vtab(m, e, KC_SYM_EC_CURSOR, &k->vt_turn)) ||
        (rc = vtab(m, e, KC_SYM_EC_PUSH, &k->vt_push)))
        return rc;
    *what = "onErgoCommanderPush";
    if ((rc = read_code(m, e, KC_SYM_EC_ON_PUSH, code, sizeof code)) || (rc = kc_ec_code(code, sizeof code, &g1))) return rc;
    *what = "onErgoCommanderSlope";
    if ((rc = read_code(m, e, KC_SYM_EC_ON_SLOPE, code, sizeof code)) || (rc = kc_ec_code(code, sizeof code, &g2))) return rc;
    *what = "EC-Vergleich";
    if (g1 != g2 || g1 < 8 || g1 > 0x3c) return KC_E_CODE;
    k->off_gate = g1;
    k->off_proxy = g1 + 4;
    k->off_turn = EC_CURSOR_MEMBER;
    k->off_push = EC_PUSH_MEMBER;
    k->ok = 1;
    return KC_OK;
}

int kc_layout_find(const kc_mem *m, kc_u32 base, kc_layout *l, const char **what) {
    kc_elf e;
    int rc, rc_ccs, rc_ec;
    const char *w_ccs = "", *w_ec = "";
    memset(l, 0, sizeof *l);
    *what = "ELF";
    if ((rc = kc_elf_open(m, base, &e)) != KC_OK) return rc;
    rc_ccs = layout_ccs(m, &e, &l->k[KC_CCS], &w_ccs);
    rc_ec = layout_ec(m, &e, &l->k[KC_EC], &w_ec);
    if (rc_ccs != KC_OK) memset(&l->k[KC_CCS], 0, sizeof l->k[KC_CCS]);
    if (rc_ec != KC_OK) memset(&l->k[KC_EC], 0, sizeof l->k[KC_EC]);
    if (rc_ccs != KC_OK && rc_ec != KC_OK) { *what = w_ccs; return rc_ccs; }
    *what = "";
    return KC_OK;
}

static int check_obj(const kc_mem *m, const kc_layout *l, int kind, kc_u32 obj, kc_ctrl *c) {
    const kc_kind *k = &l->k[kind];
    kc_u32 p, v;
    if (!k->ok) return 0;
    if (rd32(m, obj + k->off_proxy, &p) || !p || (p & 3)) return 0;
    if (rd32(m, p + k->off_turn, &v) || v != k->vt_turn) return 0;
    if (rd32(m, p + k->off_push, &v) || v != k->vt_push) return 0;
    memset(c, 0, sizeof *c);
    c->kind = kind;
    c->obj = obj;
    c->proxy = p;
    c->gate = obj + k->off_gate;
    if (kind == KC_CCS && (rd32(m, obj + k->off_gate - 8, &c->from) || rd32(m, obj + k->off_gate - 4, &c->to))) return 0;
    return 1;
}

int kc_scan(const kc_mem *m, const kc_layout *l, kc_u32 addr, const unsigned char *buf, kc_u32 len, kc_ctrl *out, int *n, int max) {
    kc_u32 i;
    int more = 0;
    for (i = 0; i + 4 <= len; i += 4) {
        kc_u32 w = le32(buf + i);
        int kind = -1;
        kc_ctrl c;
        if (l->k[KC_CCS].ok && w == l->k[KC_CCS].vt_obj) kind = KC_CCS;
        else if (l->k[KC_EC].ok && w == l->k[KC_EC].vt_obj) kind = KC_EC;
        if (kind < 0 || !check_obj(m, l, kind, addr + i, &c)) continue;
        if (*n < max) out[(*n)++] = c;
        else more++;
    }
    return more;
}

int kc_read(const kc_mem *m, const kc_layout *l, kc_ctrl *c) {
    const kc_kind *k = &l->k[c->kind];
    unsigned char b[28];
    int i;
    if (c->kind == KC_EC) {
        if (m->read(m->ctx, c->proxy + k->off_turn + EC_CURSOR_VALUE, b, 2) != 2) return KC_E_READ;
        c->pos = (short)(b[0] | (b[1] << 8));
        if (m->read(m->ctx, c->proxy + k->off_push + EC_PUSH_VALUE, b, 4) != 4) return KC_E_READ;
        c->push = le32(b) == 1;
        return KC_OK;
    }
    if (m->read(m->ctx, c->proxy + k->off_turn + CCS_VALUES, b, 24) != 24) return KC_E_READ;
    for (i = 0; i < 6; i++) c->raw_turn[i] = le32(b + 4 * i);
    if (c->raw_turn[0] == c->from && c->raw_turn[1] == c->to && (c->raw_turn[2] & 0xff) != 0xff && c->raw_turn[4] == KC_GROUP_KNOB) {
        c->pos = (int)(c->raw_turn[2] >> 16);
        c->received = 1;
    } else if (!c->received && k->off_turn == CCS_RANGE_MEMBER) {
        kc_u32 p, v;
        if (rd32(m, c->obj + k->off_proxy + CCS_RANGE_PTR, &p) == KC_OK && p && !(p & 3) && rd32(m, p, &v) == KC_OK)
            c->pos = (int)(v & 0xffff);
    }
    if (m->read(m->ctx, c->proxy + k->off_push + CCS_VALUES, b, 28) != 28) return KC_E_READ;
    for (i = 0; i < 7; i++) c->raw_push[i] = le32(b + 4 * i);
    if (c->raw_push[0] == c->from && c->raw_push[1] == c->to && (c->raw_push[2] & 0xff) != 0xff && c->raw_push[3] != 3) {
        c->push = c->raw_push[5] == KC_GROUP_KNOB && c->raw_push[6] == 1 && (c->raw_push[3] == 1 || c->raw_push[3] == 2);
        c->tilt = (int)c->raw_push[4];
    }
    return KC_OK;
}

/* ---- Stummschalten (nur das Gate, mit Kontroll-Lesen) ---- */
static int active_mode(kc_u32 v) { return v == 3 || v == 4 || v == 5; }

static int wr32(const kc_mem *m, kc_u32 a, kc_u32 v) {
    unsigned char b[4];
    kc_u32 back;
    if (!m->write) return KC_E_WRITE;
    b[0] = (unsigned char)v; b[1] = (unsigned char)(v >> 8); b[2] = (unsigned char)(v >> 16); b[3] = (unsigned char)(v >> 24);
    if (m->write(m->ctx, a, b, 4) != 4) return KC_E_WRITE;
    if (rd32(m, a, &back) != KC_OK || back != v) return KC_E_WRITE;
    return KC_OK;
}

int kc_mute(const kc_mem *m, kc_ctrl *c) {
    kc_u32 v;
    int rc;
    if (!m->write || !c->gate) return KC_E_WRITE;
    if (rd32(m, c->gate, &v)) return KC_E_READ;
    if (v == KC_SENTINEL) return c->muted ? KC_OK : KC_E_STATE; /* von einem frueheren Lauf: --restore noetig */
    if (!active_mode(v)) return KC_OK;                         /* HmiMain ignoriert den Knopf gerade ohnehin */
    if ((rc = wr32(m, c->gate, KC_SENTINEL)) != KC_OK) return rc;
    c->saved = v;
    c->muted = 1;
    return KC_OK;
}

int kc_keep_muted(const kc_mem *m, kc_ctrl *c) {
    kc_u32 v;
    if (!c->muted) return kc_mute(m, c); /* z. B. erst spaeter in eine aktive Betriebsart gewechselt */
    if (rd32(m, c->gate, &v)) return KC_E_READ;
    if (v == KC_SENTINEL) return KC_OK;
    c->saved = v;                       /* HmiMain hat eine neue Betriebsart gesetzt: merken */
    if (!active_mode(v)) { c->muted = 0; return KC_OK; }
    return wr32(m, c->gate, KC_SENTINEL);
}

int kc_unmute(const kc_mem *m, kc_ctrl *c) {
    kc_u32 v;
    int rc;
    if (!c->muted) return KC_OK;
    if (rd32(m, c->gate, &v)) return KC_E_READ;
    if (v != KC_SENTINEL) { c->muted = 0; return KC_OK; } /* HmiMain hat selbst einen Wert gesetzt */
    if ((rc = wr32(m, c->gate, c->saved)) != KC_OK) return rc;
    c->muted = 0;
    return KC_OK;
}

int kc_restore_gate(const kc_mem *m, kc_u32 gate, kc_u32 value) {
    kc_u32 v;
    if (!active_mode(value)) return KC_E_STATE;
    if (rd32(m, gate, &v)) return KC_E_READ;
    if (v != KC_SENTINEL) return KC_OK; /* nichts von uns drin */
    return wr32(m, gate, value);
}
