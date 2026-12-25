/* SPDX-License-Identifier: GPL-2.0-or-later
 * dg_cicapps.c: Plattform-Anbindung von doomgeneric (GPL-2.0) an die CIC-Apps-Basis.
 * Diese Datei wird mit doomgeneric zusammen gebaut und steht deshalb unter GPL-2.0-or-later.
 * doomgeneric selbst liegt NICHT im Repo: tools/freedoom/fetch.sh holt es (fester Commit).
 *
 * Stand: nur PC-Vorschau (CICAPPS_PC). Fuers CIC fehlen noch: Fahrzustand "Stand" (im Weg A unbekannt,
 * daher gesperrt), Drehknopf und direkter Bildspeicherzugriff (die Rechteck-Methode ist fuer Doom-Bilder
 * zu langsam). Tastenbelegung fuers CIC (geplant): Drehen = drehen, Kippen vor/zurueck = laufen,
 * Kippen links/rechts = seitwaerts, Druecken = schiessen, Langdruck = benutzen, 3 s halten = Ende.
 *
 * PC-Vorschau:  freedoom_sim -iwad freedoom1.wad -cicout DIR -cicshot MS NAME [-cicshot MS NAME ...] -cicend MS */
#include "doomgeneric.h"
#include "doomkeys.h"
#include "gfx.h"
#include "font.h"
#include "fmt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXSHOTS 8

static uint32_t g_ms;
static u32 g_fb[CIC_W * CIC_H];
static const char *g_out = ".";
static struct { uint32_t at; const char *name; int done; } g_shots[MAXSHOTS];
static int g_nshots;
static uint32_t g_end = 30000;

void DG_Init(void) {}
void DG_SleepMs(uint32_t ms) { g_ms += ms ? ms : 1; }
uint32_t DG_GetTicksMs(void) { return g_ms; }
int DG_GetKey(int *pressed, unsigned char *key) { (void)pressed; (void)key; return 0; }
void DG_SetWindowTitle(const char *title) { (void)title; }

static void frame(canvas *c) {
    int x, y, ox = (CIC_W - DOOMGENERIC_RESX) / 2, oy = 64 + (CIC_H - 64 - DOOMGENERIC_RESY) / 2;
    cv_fill(c, 0x000000);
    cv_rect(c, 0, 0, CIC_W, 62, 0x131920);
    cv_rect(c, 0, 0, 6, 62, 0x1c69d4);
    txt_draw_vc(c, F_TITLE, 28, 0, 62, "Freedoom", 0xf1f4f7, AL_LEFT);
    txt_draw_vc(c, F_BODY, CIC_W - 28, 0, 62, "PC-Vorschau  ·  nur im Stand", 0x8b97a6, AL_RIGHT);
    for (y = 0; y < DOOMGENERIC_RESY && oy + y < CIC_H; y++)
        for (x = 0; x < DOOMGENERIC_RESX; x++)
            c->px[(oy + y) * CIC_W + ox + x] = DG_ScreenBuffer[y * DOOMGENERIC_RESX + x] & 0xffffff;
}

static void write_ppm(const char *name) {
    char path[512];
    FILE *f;
    int i;
    fmt_s(path, sizeof path, "%s/%s.ppm", g_out, name);
    f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", CIC_W, CIC_H);
    for (i = 0; i < CIC_W * CIC_H; i++) {
        unsigned char rgb[3];
        rgb[0] = (unsigned char)(g_fb[i] >> 16);
        rgb[1] = (unsigned char)(g_fb[i] >> 8);
        rgb[2] = (unsigned char)g_fb[i];
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("shot %s @%u ms\n", name, (unsigned)g_ms);
}

void DG_DrawFrame(void) {
    int i;
    canvas c;
    for (i = 0; i < g_nshots; i++) {
        if (g_shots[i].done || g_ms < g_shots[i].at) continue;
        cv_init(&c, g_fb, CIC_W, CIC_H);
        frame(&c);
        write_ppm(g_shots[i].name);
        g_shots[i].done = 1;
    }
}

int main(int argc, char **argv) {
    int i;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-cicout") && i + 1 < argc) g_out = argv[++i];
        else if (!strcmp(argv[i], "-cicshot") && i + 2 < argc && g_nshots < MAXSHOTS) {
            g_shots[g_nshots].at = (uint32_t)atoi(argv[i + 1]);
            g_shots[g_nshots].name = argv[i + 2];
            g_nshots++;
            i += 2;
        } else if (!strcmp(argv[i], "-cicend") && i + 1 < argc) g_end = (uint32_t)atoi(argv[++i]);
    }
    doomgeneric_Create(argc, argv);
    while (g_ms < g_end) doomgeneric_Tick();
    return 0;
}
