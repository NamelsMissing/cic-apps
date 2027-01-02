/* screen_cic.c: siehe screen_cic.h. Schnittstellen nach WISSEN_CIC.md Abschn. 3 (Prototypen selbst deklariert,
 * das QNX-6.3-SH-SDK hat keine gf-Header). Falle: lmgrGetVfb liefert {Puffer-SID, Alpha-SID, UID} - nur der
 * erste Wert ist unsere Flaeche; nur bildschirmgrosse Flaechen werden bemalt; jeder Puffer wird vor jedem
 * Update aktuell gemalt (Doppelpufferung). */
#include "screen_cic.h"
#include "../fmt.h"

typedef unsigned gf_sid_t;
typedef struct _gf_dev *gf_dev_t;
typedef struct _gf_display *gf_display_t;
typedef struct _gf_surface *gf_surface_t;
typedef struct _gf_context *gf_context_t;
#pragma pack(1)
typedef struct { unsigned ndisplays, flags; const char *description; unsigned vendor_id, device_id; int index; long reserved[3]; } gf_dev_info_t;
typedef struct { unsigned nlayers, main_layer_index; unsigned short xres, yres; unsigned format; int refresh; long reserved[6]; } gf_display_info_t;
typedef struct { gf_sid_t sid; int w, h; unsigned format, stride; unsigned char *vaddr; unsigned long long paddr; int ncolors; void *colors; unsigned flags; long reserved[6]; } gf_surface_info_t;
#pragma pack()
extern int gf_dev_attach(gf_dev_t *, const char *, gf_dev_info_t *);
extern int gf_display_attach(gf_display_t *, gf_dev_t, unsigned, gf_display_info_t *);
extern int gf_surface_attach_by_sid(gf_surface_t *, gf_dev_t, gf_sid_t);
extern void gf_surface_free(gf_surface_t);
extern gf_surface_info_t *gf_surface_get_info(gf_surface_t, gf_surface_info_t *);
extern int gf_context_create(gf_context_t *);
extern int gf_context_set_surface(gf_context_t, gf_surface_t);
extern unsigned gf_context_set_fgcolor(gf_context_t, unsigned);
extern int gf_draw_begin(gf_context_t);
extern void gf_draw_end(gf_context_t);
extern int gf_draw_rect(gf_context_t, int, int, int, int);
extern int gf_draw_flush(gf_context_t);
extern int lmgrComponentConnect(void);
extern int lmgrComponentDisconnect(void);
extern int lmgrRegisterDisplayable(int cid, int w, int h, int flags);
extern int lmgrUnregisterDisplayable(int cid);
extern int lmgrGetVfb(int cid, int out[3]);
extern int lmgrUpdateVfb(int cid);
extern int lmgrShowDisplayables(int *cids, int n, int display);

#define MAXBUF 4

static scr_log_fn g_log;
static gf_dev_t g_dev;
static gf_context_t g_cx[MAXBUF];
static gf_surface_t g_sf[MAXBUF];
static int g_sid[MAXBUF], g_nbuf, g_w, g_h, g_shown, g_registered, g_connected, g_cid;
static u32 g_rowsum[MAXBUF][CIC_H]; /* je Puffer: Pruefsumme jeder Zeile, wie zuletzt gemalt */
static u32 g_sums[CIC_H];

static void say(const char *f, int a, int b, int c, int d) {
    char line[160];
    if (!g_log) return;
    fmt_s(line, sizeof line, f, a, b, c, d);
    g_log(line);
}

static void add_surface(int sid) {
    gf_surface_t sf = 0;
    gf_surface_info_t si;
    gf_context_t cx;
    int i, rc;
    if (sid < 0 || g_nbuf >= MAXBUF) return;
    for (i = 0; i < g_nbuf; i++) if (g_sid[i] == sid) return;
    if ((rc = gf_surface_attach_by_sid(&sf, g_dev, (gf_sid_t)sid)) != 0) { say("attach sid %d -> %d", sid, rc, 0, 0); return; }
    for (i = 0; i < (int)sizeof si; i++) ((unsigned char *)&si)[i] = 0;
    gf_surface_get_info(sf, &si);
    say("sid %d: %dx%d format 0x%x", sid, si.w, si.h, (int)si.format);
    say("sid %d: stride %d vaddr %d", sid, (int)si.stride, si.vaddr ? 1 : 0, 0);
    if (si.w != g_w || si.h != g_h) { say("sid %d nicht bildschirmgross: nicht benutzt", sid, 0, 0, 0); gf_surface_free(sf); return; }
    if (gf_context_create(&cx) != 0 || gf_context_set_surface(cx, sf) != 0) { gf_surface_free(sf); return; }
    for (i = 0; i < CIC_H; i++) g_rowsum[g_nbuf][i] = 0x5a5a5a5au;
    g_sf[g_nbuf] = sf;
    g_cx[g_nbuf] = cx;
    g_sid[g_nbuf] = sid;
    g_nbuf++;
}

int scr_size(int *w, int *h) {
    gf_dev_t dev;
    gf_display_t disp;
    gf_dev_info_t di;
    gf_display_info_t dpi;
    int i;
    for (i = 0; i < (int)sizeof di; i++) ((unsigned char *)&di)[i] = 0;
    for (i = 0; i < (int)sizeof dpi; i++) ((unsigned char *)&dpi)[i] = 0;
    if (gf_dev_attach(&dev, (const char *)0, &di) != 0) return -1;
    if (gf_display_attach(&disp, dev, 0, &dpi) != 0) return -1;
    *w = dpi.xres;
    *h = dpi.yres;
    return 0;
}

int scr_open(scr_log_fn log, int cid, int *w, int *h) {
    gf_display_t disp;
    gf_dev_info_t di;
    gf_display_info_t dpi;
    int rc, i, vfb[3] = {-1, -1, -1};
    g_log = log;
    g_cid = cid;
    for (i = 0; i < (int)sizeof di; i++) ((unsigned char *)&di)[i] = 0;
    for (i = 0; i < (int)sizeof dpi; i++) ((unsigned char *)&dpi)[i] = 0;
    if ((rc = gf_dev_attach(&g_dev, (const char *)0, &di)) != 0) { say("gf_dev_attach %d", rc, 0, 0, 0); return -1; }
    if ((rc = gf_display_attach(&disp, g_dev, 0, &dpi)) != 0) { say("gf_display_attach %d", rc, 0, 0, 0); return -1; }
    g_w = dpi.xres;
    g_h = dpi.yres;
    say("Display %dx%d format 0x%x", g_w, g_h, (int)dpi.format, 0);
    if (g_w != CIC_W || g_h != CIC_H) { say("FEHLER: Bildschirm ist nicht 1280x480", 0, 0, 0, 0); return -1; }
    if ((rc = lmgrComponentConnect()) != 0) { say("lmgrComponentConnect %d", rc, 0, 0, 0); return -1; }
    g_connected = 1;
    if ((rc = lmgrRegisterDisplayable(cid, g_w, g_h, 0)) != 0) { say("lmgrRegisterDisplayable %d", rc, 0, 0, 0); return -1; }
    g_registered = 1;
    if ((rc = lmgrGetVfb(cid, vfb)) != 0) { say("lmgrGetVfb %d", rc, 0, 0, 0); return -1; }
    say("Vfb %d %d %d", vfb[0], vfb[1], vfb[2], 0);
    add_surface(vfb[0]);
    if (w) *w = g_w;
    if (h) *h = g_h;
    return g_nbuf ? 0 : -1;
}

static u32 row_sum(const u32 *p, int w) {
    u32 hsh = 2166136261u;
    int i;
    for (i = 0; i < w; i++) hsh = (hsh ^ p[i]) * 16777619u;
    return hsh;
}

static void paint(int b, const canvas *c) {
    int y;
    gf_context_t cx = g_cx[b];
    if (gf_draw_begin(cx) != 0) return;
    for (y = 0; y < c->h && y < CIC_H; y++) {
        const u32 *p = c->px + y * c->stride;
        int x = 0;
        if (g_rowsum[b][y] == g_sums[y]) continue;
        while (x < c->w) {
            int s = x;
            u32 col = p[x];
            while (x < c->w && p[x] == col) x++;
            gf_context_set_fgcolor(cx, col);
            gf_draw_rect(cx, s, y, x - 1, y);
        }
        g_rowsum[b][y] = g_sums[y];
    }
    gf_draw_flush(cx);
    gf_draw_end(cx);
}

int scr_present(const canvas *c) {
    int y, b, nb, vfb[3] = {-1, -1, -1};
    if (!g_nbuf) return -1;
    for (y = 0; y < c->h && y < CIC_H; y++) g_sums[y] = row_sum(c->px + y * c->stride, c->w);
    for (b = 0; b < g_nbuf; b++) paint(b, c);
    lmgrUpdateVfb(g_cid);
    nb = g_nbuf;
    if (lmgrGetVfb(g_cid, vfb) == 0) add_surface(vfb[0]); /* ein Wechsel kann einen neuen Puffer liefern */
    if (g_nbuf != nb) {
        for (b = nb; b < g_nbuf; b++) paint(b, c);
        lmgrUpdateVfb(g_cid);
    }
    if (!g_shown) {
        int ids[1], rc;
        ids[0] = g_cid;
        rc = lmgrShowDisplayables(ids, 1, 0);
        say("Ebene zeigen: %d (Puffer %d)", rc, g_nbuf, 0, 0);
        if (rc != 0) return -1;
        g_shown = 1;
    }
    return 0;
}

void scr_close(void) {
    int i;
    if (g_shown) {
        int hmi[1];
        hmi[0] = SCR_HMI_CID;
        say("Bildschirm zurueck an HmiMain: %d", lmgrShowDisplayables(hmi, 1, 0), 0, 0, 0);
        g_shown = 0;
    }
    for (i = 0; i < g_nbuf; i++) gf_surface_free(g_sf[i]);
    g_nbuf = 0;
    if (g_registered) { lmgrUnregisterDisplayable(g_cid); g_registered = 0; }
    if (g_connected) { lmgrComponentDisconnect(); g_connected = 0; }
}

int scr_restore_hmi(void) {
    int hmi[1], r1, r2 = -1;
    hmi[0] = SCR_HMI_CID;
    r1 = lmgrComponentConnect();
    if (r1 == 0) { r2 = lmgrShowDisplayables(hmi, 1, 0); lmgrComponentDisconnect(); }
    return r1 == 0 && r2 == 0 ? 0 : -1;
}
