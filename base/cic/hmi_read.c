/* hmi_read.c: siehe hmi_read.h. Oeffnet /proc/<pid>/as nur lesend. */
#include "hmi_read.h"
#include "screen_cic.h"
#include "../fmt.h"
#include <devctl.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/procfs.h>
#include <unistd.h>

int hmi_read(int fd, kc_u32 addr, void *buf, kc_u32 n) {
    if (addr >= 0x7fff0000u || n > 0x7fff0000u - addr) return -1;
    if (lseek(fd, (off_t)addr, SEEK_SET) == (off_t)-1) return -1;
    return (int)read(fd, buf, n);
}

/* Prozess mit ausfuehrbarer Datei "HmiMain"; 0 keiner, -1 mehrere */
int hmi_find(kc_u32 *base) {
    DIR *d = opendir("/proc");
    struct dirent *de;
    int pid = 0, seen = 0;
    if (!d) return 0;
    while ((de = readdir(d)) != 0) {
        int p = atoi(de->d_name), fd;
        char path[40];
        union { procfs_debuginfo i; char room[1100]; } u;
        if (p <= 1) continue;
        fmt_s(path, sizeof path, "/proc/%d/as", p);
        if ((fd = open(path, O_RDONLY)) < 0) continue;
        memset(&u, 0, sizeof u);
        if (devctl(fd, DCMD_PROC_MAPDEBUG_BASE, &u, sizeof u, 0) == EOK) {
            const char *s;
            u.room[sizeof u.room - 1] = 0;
            s = strrchr(u.i.path, '/');
            if (str_eq(s ? s + 1 : u.i.path, "HmiMain")) { seen++; pid = p; *base = (kc_u32)u.i.vaddr; }
        }
        close(fd);
    }
    closedir(d);
    return seen > 1 ? -1 : pid;
}

#define MAX_MAPS 2048
static procfs_mapinfo g_maps[MAX_MAPS];
static unsigned char g_scanbuf[65536];

int hmi_scan(int fd, const kc_mem *m, const kc_layout *l, kc_ctrl *out, int *n, hmi_scan_info *info) {
    int nm = 0, i, bad = 0, more = 0;
    *n = 0;
    memset(info, 0, sizeof *info);
    if (devctl(fd, DCMD_PROC_MAPINFO, g_maps, sizeof g_maps, &nm) != EOK) return KC_E_READ;
    if (nm > MAX_MAPS) nm = MAX_MAPS;
    for (i = 0; i < nm; i++) {
        kc_u32 a = (kc_u32)g_maps[i].vaddr, s = (kc_u32)g_maps[i].size, off = 0;
        unsigned f = g_maps[i].flags;
        if (!(f & PROT_WRITE) || (f & (PROT_NOCACHE | MAP_PHYS)) || g_maps[i].vaddr >= 0x7fff0000ULL || !s) continue;
        if (s > 0x7fff0000u - a) s = 0x7fff0000u - a;
        while (off < s) {
            kc_u32 len = s - off < sizeof g_scanbuf ? s - off : (kc_u32)sizeof g_scanbuf;
            if (m->read(m->ctx, a + off, g_scanbuf, len) != (int)len) { bad++; break; }
            more += kc_scan(m, l, a + off, g_scanbuf, len, out, n, KC_MAX);
            off += len;
        }
    }
    info->maps = nm;
    info->bad = bad;
    info->more = more;
    return *n ? KC_OK : KC_E_NONE;
}

static int check_read(void *ctx, kc_u32 addr, void *buf, kc_u32 n) { return hmi_read(*(int *)ctx, addr, buf, n); }

int compat_check(void (*say)(const char *line)) {
    static kc_layout l;
    static kc_ctrl ctrl[KC_MAX];
    hmi_scan_info si;
    kc_mem m;
    kc_u32 base = 0;
    const char *what = "";
    char b[160];
    int w = 0, h = 0, pid, fd, rc, n = 0;
    rc = scr_size(&w, &h);
    fmt_s(b, sizeof b, "display=%dx%d", w, h);
    say(b);
    if (rc != 0 || w != CIC_W || h != CIC_H) { say("reason=screen is not 1280x480"); return 5; }
    pid = hmi_find(&base);
    if (pid <= 0) { say(pid < 0 ? "reason=more than one HmiMain" : "reason=HmiMain not found"); return 3; }
    say("hmimain=found");
    fmt_s(b, sizeof b, "/proc/%d/as", pid);
    if ((fd = open(b, O_RDONLY)) < 0) { say("reason=HmiMain not readable"); return 3; }
    memset(&m, 0, sizeof m); /* kein write: hier kann nichts geschrieben werden */
    m.ctx = &fd;
    m.read = check_read;
    if ((rc = kc_layout_find(&m, base, &l, &what)) != KC_OK) {
        fmt_s(b, sizeof b, "reason=unknown HmiMain version (%s: %s)", what, kc_err(rc));
        say(b);
        close(fd);
        return 4;
    }
    rc = hmi_scan(fd, &m, &l, ctrl, &n, &si);
    close(fd);
    fmt_s(b, sizeof b, "controller=%d (areas %d, unreadable %d)", n, si.maps, si.bad);
    say(b);
    if (rc != KC_OK) { say("reason=iDrive controller not found"); return 4; }
    return 0;
}
