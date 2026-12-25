/* vdiag.c: UDS-Schicht und Simulation. Alle Fehlercodes der Simulation sind erfunden (keine Fahrzeugdaten). */
#include "vdiag.h"
#include "fmt.h"
#include "vdata.h"

/* Steuergeraete eines F10/F11 (Namen und Adressen wie in BMW-Steuergeraetelisten der Baureihe). */
const vd_ecu g_vd_ecus[] = {
    {"JBBF", 0x00}, {"ACSM", 0x01}, {"SZL", 0x02}, {"TRSVC", 0x06}, {"HC2", 0x08}, {"HKFM", 0x0D},
    {"DME", 0x12}, {"EKPM", 0x17}, {"EGS", 0x18}, {"LMV", 0x19}, {"ICM", 0x1C}, {"FRR", 0x21},
    {"DSC", 0x29}, {"EMF", 0x2A}, {"CMB", 0x36}, {"EHC", 0x38}, {"HUD", 0x3D}, {"CAS", 0x40},
    {"FZD", 0x56}, {"NIVI", 0x57}, {"KAFAS", 0x5D}, {"GWS", 0x5E}, {"KOMBI", 0x60}, {"ECALL", 0x61},
    {"CIC", 0x63}, {"PDC", 0x64}, {"ZBE", 0x67}, {"SM_FA", 0x6D}, {"SM_BF", 0x6E}, {"AHM", 0x71},
    {"FRM", 0x72}, {"CID", 0x73}, {"IHKA", 0x78}, {"FKA", 0x79},
};
const int g_vd_necus = ARRAY_N(g_vd_ecus);

static vd_transport_fn g_tp;
static const char *g_tpname; /* 0 = keine Quelle */
static int g_nrc;

/* ---- Simulation ---- */
typedef struct { int addr; int n; vd_dtc d[8]; } sim_ecu;
static sim_ecu g_sim[6];
static int g_nsim, g_sim_lmv, g_sim_xdrive;

void vdiag_sim_reset(int with_xdrive) {
    static const sim_ecu init[] = {
        {0x12, 2, {{0x4A1B10, 0x08}, {0x29CF00, 0x2C}}},
        {0x29, 1, {{0x480684, 0x08}}},
        {0x72, 1, {{0xA0B200, 0x2F}}},
        {0x63, 1, {{0xE1C400, 0x08}}},
        {0x60, 0, {{0, 0}}},
    };
    int i;
    g_nsim = ARRAY_N(init);
    for (i = 0; i < g_nsim; i++) g_sim[i] = init[i];
    g_sim_lmv = 1;
    g_sim_xdrive = with_xdrive;
}

static sim_ecu *sim_find(int addr) {
    int i;
    for (i = 0; i < g_nsim; i++) if (g_sim[i].addr == addr) return &g_sim[i];
    return 0;
}

static int neg(u8 *resp, u8 sid, u8 nrc) {
    resp[0] = 0x7F;
    resp[1] = sid;
    resp[2] = nrc;
    return 3;
}

static int sim_tp(int addr, const u8 *req, int n, u8 *resp, int max, u32 timeout_ms) {
    sim_ecu *e = sim_find(addr);
    int known = 0, i;
    (void)timeout_ms;
    for (i = 0; i < g_vd_necus; i++) if (g_vd_ecus[i].addr == addr) known = 1;
    if (!known || (addr == VD_ADDR_LMV && !g_sim_xdrive)) return VD_E_TIMEOUT; /* Geraet nicht verbaut */
    if (n < 1 || max < 8) return VD_E_FORMAT;
    switch (req[0]) {
    case 0x19:
        if (n < 3 || req[1] != 0x02) return neg(resp, 0x19, 0x12);
        resp[0] = 0x59; resp[1] = 0x02; resp[2] = 0xFF;
        {
            int k = 3;
            if (e) for (i = 0; i < e->n && k + 4 <= max; i++) {
                resp[k++] = (u8)(e->d[i].code >> 16); resp[k++] = (u8)(e->d[i].code >> 8);
                resp[k++] = (u8)e->d[i].code; resp[k++] = e->d[i].status;
            }
            return k;
        }
    case 0x14: {
        u32 code;
        if (n < 4) return neg(resp, 0x14, 0x13);
        code = ((u32)req[1] << 16) | ((u32)req[2] << 8) | req[3];
        if (e) {
            if (code == VD_DTC_ALL) e->n = 0;
            else {
                int found = 0;
                for (i = 0; i < e->n; i++)
                    if (e->d[i].code == code) { e->d[i] = e->d[--e->n]; found = 1; break; }
                if (!found) return neg(resp, 0x14, 0x31);
            }
        }
        resp[0] = 0x54;
        return 1;
    }
    case 0x22:
        if (n < 3) return neg(resp, 0x22, 0x13);
        if (addr == VD_ADDR_DSC && req[1] == 0xDB && req[2] == 0xE1) {
            if (!g_sim_xdrive) return neg(resp, 0x22, 0x31);
            resp[0] = 0x62; resp[1] = 0xDB; resp[2] = 0xE1; resp[3] = (u8)g_sim_lmv;
            return 4;
        }
        return neg(resp, 0x22, 0x31);
    case 0x2E:
        if (n < 4) return neg(resp, 0x2E, 0x13);
        if (addr == VD_ADDR_DSC && req[1] == 0xDB && req[2] == 0xE1 && g_sim_xdrive && req[3] <= 1) {
            g_sim_lmv = req[3];
            if (!g_sim_lmv) {
                sim_ecu *d = sim_find(VD_ADDR_DSC);
                int have = 0;
                for (i = 0; d && i < d->n; i++) if (d->d[i].code == 0x480684) have = 1;
                if (d && !have && d->n < 8) { d->d[d->n].code = 0x480684; d->d[d->n].status = 0x09; d->n++; }
            }
            resp[0] = 0x6E; resp[1] = 0xDB; resp[2] = 0xE1;
            return 3;
        }
        return neg(resp, 0x2E, 0x31);
    default:
        return neg(resp, req[0], 0x11);
    }
}

/* ---- Schicht ---- */
void vdiag_init(int transport) {
    g_nrc = 0;
    if (transport == VDT_SIM) { vdiag_sim_reset(1); g_tp = sim_tp; g_tpname = "Simulation"; }
    else { g_tp = 0; g_tpname = 0; }
}

void vdiag_set_transport(vd_transport_fn fn, const char *name) { g_tp = fn; g_tpname = name ? name : "?"; }
int vdiag_available(void) { return g_tp != 0; }
const char *vdiag_name(void) { return g_tpname ? g_tpname : TR("keine", "none"); }
int vdiag_last_nrc(void) { return g_nrc; }

const char *vdiag_err(int rc) {
    switch (rc) {
    case VD_OK: return "ok";
    case VD_E_NOTRANSPORT: return TR("kein Diagnosezugang", "no diagnostic connection");
    case VD_E_TIMEOUT: return TR("keine Antwort", "no response");
    case VD_E_NEG: return TR("abgelehnt", "rejected");
    case VD_E_FORMAT: return TR("unerwartete Antwort", "unexpected response");
    case VD_E_MOVING: return TR("nur im Stand", "parked only");
    case VD_E_ARG: return TR("ungültige Eingabe", "invalid input");
    default: return "?";
    }
}

int vd_request(int addr, const u8 *req, int n, u8 *resp, int max) {
    int r;
    g_nrc = 0;
    if (!g_tp) return VD_E_NOTRANSPORT;
    r = g_tp(addr, req, n, resp, max, 2000);
    if (r < 0) return r;
    if (r >= 3 && resp[0] == 0x7F) { g_nrc = resp[2]; return VD_E_NEG; }
    if (r < 1 || resp[0] != (u8)(req[0] + 0x40)) return VD_E_FORMAT;
    return r;
}

int vd_read_dtcs(int addr, vd_dtc *out, int max) {
    u8 req[3] = {0x19, 0x02, 0x0C}, resp[3 + 4 * VD_MAX_DTC];
    int r = vd_request(addr, req, 3, resp, sizeof resp), n = 0, k;
    if (r < 0) return r;
    if (r < 3 || resp[1] != 0x02) return VD_E_FORMAT;
    for (k = 3; k + 4 <= r && n < max; k += 4) {
        out[n].code = ((u32)resp[k] << 16) | ((u32)resp[k + 1] << 8) | resp[k + 2];
        out[n].status = resp[k + 3];
        n++;
    }
    return n;
}

int vd_clear_dtcs(int addr, u32 code) {
    u8 req[4], resp[8];
    int r;
    if (code > VD_DTC_ALL) return VD_E_ARG;
    if (!vdata_parked()) return VD_E_MOVING;
    req[0] = 0x14;
    req[1] = (u8)(code >> 16);
    req[2] = (u8)(code >> 8);
    req[3] = (u8)code;
    r = vd_request(addr, req, 4, resp, sizeof resp);
    return r < 0 ? r : VD_OK;
}

int vd_read_did(int addr, u16 did, u8 *out, int max) {
    u8 req[3], resp[64];
    int r, i;
    req[0] = 0x22; req[1] = (u8)(did >> 8); req[2] = (u8)did;
    r = vd_request(addr, req, 3, resp, sizeof resp);
    if (r < 0) return r;
    if (r < 3 || resp[1] != req[1] || resp[2] != req[2]) return VD_E_FORMAT;
    for (i = 3; i < r && i - 3 < max; i++) out[i - 3] = resp[i];
    return r - 3;
}

int vd_write_did(int addr, u16 did, const u8 *data, int n) {
    u8 req[16], resp[8];
    int r, i;
    if (n < 1 || n > 12) return VD_E_ARG;
    if (!vdata_parked()) return VD_E_MOVING;
    req[0] = 0x2E; req[1] = (u8)(did >> 8); req[2] = (u8)did;
    for (i = 0; i < n; i++) req[3 + i] = data[i];
    r = vd_request(addr, req, 3 + n, resp, sizeof resp);
    if (r < 0) return r;
    return r >= 3 && resp[1] == req[1] && resp[2] == req[2] ? VD_OK : VD_E_FORMAT;
}

int vd_lmv_read(void) {
    u8 v[4];
    int r = vd_read_did(VD_ADDR_DSC, VD_DID_LMV, v, sizeof v);
    if (r < 0) return r;
    if (r < 1 || v[0] > 1) return VD_E_FORMAT;
    return v[0];
}

int vd_lmv_set(int on) {
    u8 d = on ? 1 : 0, req[4], resp[8];
    int r;
    if (!on) return vd_write_did(VD_ADDR_DSC, VD_DID_LMV, &d, 1);
    /* Einschalten (Serienzustand) geht immer, auch in Fahrt */
    req[0] = 0x2E; req[1] = 0xDB; req[2] = 0xE1; req[3] = d;
    r = vd_request(VD_ADDR_DSC, req, 4, resp, sizeof resp);
    return r < 0 ? r : VD_OK;
}

const char *vd_status_text(u8 s) {
    if (s & 0x01) return TR("aktiv", "active");
    if (s & 0x08) return TR("gespeichert", "stored");
    if (s & 0x04) return TR("vorläufig", "pending");
    return "-";
}

const char *vd_dtc_text(int addr, u32 code) {
    static const struct { int addr; u32 code; const char *text, *text_en; } k[] = {
        {0x12, 0x4A1B10, "Beispiel: Ladedruck zu niedrig", "Example: boost pressure too low"},
        {0x12, 0x29CF00, "Beispiel: Glühkerze Zylinder 3", "Example: glow plug cylinder 3"},
        {0x29, 0x480684, "Notlaufregler aktiv oder LMV inaktiv", "Limp-home control active or LMV inactive"},
        {0x72, 0xA0B200, "Beispiel: Kennzeichenleuchte", "Example: licence plate lamp"},
        {0x63, 0xE1C400, "Beispiel: MOST-Botschaft fehlt", "Example: MOST message missing"},
    };
    int i;
    /* 0x480684 steht so in der DSC-Beschreibung der F-Reihe (Fehlerort nach xDrive aus) - kein Beispiel */
    if (addr == VD_ADDR_DSC && code == 0x480684) return TR(k[2].text, k[2].text_en);
    if (g_tp != sim_tp) return "";
    for (i = 0; i < ARRAY_N(k); i++) if (k[i].addr == addr && k[i].code == code) return TR(k[i].text, k[i].text_en);
    return "";
}

const char *vd_ecu_name(int addr) {
    int i;
    for (i = 0; i < g_vd_necus; i++) if (g_vd_ecus[i].addr == addr) return g_vd_ecus[i].name;
    return "?";
}
