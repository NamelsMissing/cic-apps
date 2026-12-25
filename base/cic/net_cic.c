/* net_cic.c: net_ops auf dem CIC (QNX 6.3). Nutzt den vorhandenen TCP/IP-Dienst des CIC ueber libsocket; die
 * Bibliothek wird erst bei Bedarf geladen, ohne sie laufen alle anderen Apps weiter.
 * Werte und Aufbau: docs/QNX_VALUES.md. VERMUTUNG bis zum Auto-Test: Bibliotheksname, Erreichbarkeit ueber ENET. */
#include "../fmt.h"
#include "../host.h"
#include "../net.h"
#include "../sha256.h"
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define SO_AF_INET 2
#define SO_STREAM 1
#define SO_LEVEL 0xffff /* SOL_SOCKET, BSD */
#define SO_REUSE 4      /* SO_REUSEADDR, BSD; Fehlschlag ist unkritisch */
typedef struct { u8 len, family; u8 port[2]; u8 addr[4]; u8 zero[8]; } sock_in;

static int (*s_socket)(int, int, int);
static int (*s_bind)(int, const void *, int);
static int (*s_listen)(int, int);
static int (*s_accept)(int, void *, void *);
static int (*s_setopt)(int, int, int, const void *, int);
static int (*s_recv)(int, void *, unsigned, int);
static int (*s_send)(int, const void *, unsigned, int);
static char g_err[80] = "-";
static int g_pid, g_rd = -1, g_reaped, g_code;

static int fail(const char *what) { fmt_s(g_err, sizeof g_err, "%s errno %d", what, errno); return -1; }

static void nonblock(int fd) {
    int f = fcntl(fd, F_GETFL);
    fcntl(fd, F_SETFL, (f < 0 ? O_RDWR : f) | O_NONBLOCK);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
}

static int load(void) {
    static void *h;
    if (h) return 0;
    if (!(h = dlopen("libsocket.so.2", RTLD_NOW)) && !(h = dlopen("libsocket.so", RTLD_NOW))) return fail("libsocket");
    *(void **)&s_socket = dlsym(h, "socket");
    *(void **)&s_bind = dlsym(h, "bind");
    *(void **)&s_listen = dlsym(h, "listen");
    *(void **)&s_accept = dlsym(h, "accept");
    *(void **)&s_setopt = dlsym(h, "setsockopt");
    *(void **)&s_recv = dlsym(h, "recv");
    *(void **)&s_send = dlsym(h, "send");
    if (!s_socket || !s_bind || !s_listen || !s_accept || !s_setopt || !s_recv || !s_send) { h = 0; return fail("dlsym"); }
    return 0;
}

static int n_listen(int port) {
    sock_in a;
    int fd, on = 1;
    if (load()) return -1;
    if ((fd = s_socket(SO_AF_INET, SO_STREAM, 0)) < 0) return fail("socket");
    memset(&a, 0, sizeof a);
    a.len = sizeof a;
    a.family = SO_AF_INET;
    a.port[0] = (u8)(port >> 8);
    a.port[1] = (u8)port;
    s_setopt(fd, SO_LEVEL, SO_REUSE, &on, sizeof on);
    if (s_bind(fd, &a, sizeof a)) { fail("bind"); close(fd); return -1; }
    if (s_listen(fd, 4)) { fail("listen"); close(fd); return -1; }
    nonblock(fd);
    return fd;
}

static int n_accept(int l) {
    int fd = s_accept(l, 0, 0);
    if (fd >= 0) nonblock(fd);
    return fd;
}

static int res(int r) { return r >= 0 ? r : errno == EAGAIN || errno == EINTR ? NET_AGAIN : NET_ERR; }
static int n_recv(int fd, void *b, int n) { return res(s_recv(fd, b, (unsigned)n, 0)); }
static int n_send(int fd, const void *b, int n) { return res(s_send(fd, b, (unsigned)n, 0)); }
static void n_close(int fd) { close(fd); }
static const char *n_addr(void) { const char *a = host_info("net_addr"); return a ? a : ""; }

/* Kein /dev/random auf dem CIC: Zaehlschleifen zwischen Uhrticks (Unterbrechungen, Cache), Uhrzeit, PID und die
 * Zeit des Tastendrucks. Schwaecher als ein echter Zufallsgeber; dazu gilt der Schluessel nur kurz, nur einmal und
 * nach 5 Fehlversuchen gar nicht mehr. */
static void n_entropy(u8 out[32]) {
    static u32 pool[72];
    struct timespec a, b;
    int i;
    for (i = 0; i < 64; i++) {
        u32 n = 0;
        clock_gettime(CLOCK_MONOTONIC, &a);
        do { clock_gettime(CLOCK_MONOTONIC, &b); n++; } while (a.tv_nsec == b.tv_nsec && a.tv_sec == b.tv_sec && n < 100000);
        pool[i] = pool[i] * 31 + n;
    }
    pool[64] ^= (u32)b.tv_nsec;
    pool[65] ^= (u32)b.tv_sec;
    pool[66] ^= (u32)time(0);
    pool[67] ^= (u32)getpid();
    pool[68] += host_ms();
    sha256((const u8 *)pool, sizeof pool, out);
    memcpy(&pool[69], out, 12);
}

static void c_done(void) { if (g_rd >= 0) close(g_rd); g_rd = -1; }

static const char *shell(void) { /* das Stick-Skript selbst laeuft unter /bin/ksh */
    static const char *const s[] = {"/bin/ksh", "/bin/sh", "/proc/boot/ksh"};
    int i;
    for (i = 0; i < 3; i++) if (access(s[i], F_OK) == 0) return s[i];
    return s[0];
}

static int c_start(const char *cmd) {
    struct inheritance inh;
    char *argv[4];
    int p[2], map[3], nul;
    c_done();
    g_reaped = 0;
    if (pipe(p)) return fail("pipe");
    if ((nul = open("/dev/null", O_RDONLY)) < 0) { fail("null"); close(p[0]); close(p[1]); return -1; }
    fcntl(p[0], F_SETFD, FD_CLOEXEC);
    memset(&inh, 0, sizeof inh);
    inh.flags = SPAWN_SETGROUP | SPAWN_SETSIGDEF; /* pgroup 0: neue Gruppe, damit c_kill alles trifft */
    memset(inh.sigdefault, 0xff, sizeof inh.sigdefault);
    argv[0] = (char *)"sh"; argv[1] = (char *)"-c"; argv[2] = (char *)cmd; argv[3] = 0;
    map[0] = nul; map[1] = map[2] = p[1];
    g_pid = spawn(shell(), 3, map, &inh, argv, 0); /* envp 0: Umgebung des Stick-Skripts */
    if (g_pid <= 0) { fail("spawn"); g_pid = 0; }
    close(nul);
    close(p[1]);
    if (!g_pid) { close(p[0]); return -1; }
    nonblock(p[0]);
    g_rd = p[0];
    return 0;
}

static int c_read(char *b, int n) {
    int r;
    if (g_rd < 0) return 0;
    r = res((int)read(g_rd, b, (unsigned)n));
    return r == NET_ERR ? 0 : r;
}

static int c_wait(int *code) {
    int st = 0;
    if (g_pid && waitpid(g_pid, &st, WNOHANG) == g_pid) { g_pid = 0; g_reaped = 1; g_code = st & 0xff ? 128 + (st & 0x7f) : (st >> 8) & 0xff; }
    if (!g_reaped) return 0;
    g_reaped = 0;
    *code = g_code;
    return 1;
}

static void c_kill(void) { /* g_pid ist immer unser eigener, noch nicht abgeholter Kindprozess */
    int st;
    if (g_pid > 1) { kill(-g_pid, SIGKILL); kill(g_pid, SIGKILL); waitpid(g_pid, &st, 0); }
    g_pid = g_reaped = 0;
    c_done();
}

static int f_open(const char *path, u32 *size) {
    DIR *d;
    off_t n;
    int fd;
    if (str_starts(path, "/dev/") || str_starts(path, "/proc/")) return -1;
    if ((d = opendir(path)) != 0) { closedir(d); return -1; }
    if ((fd = open(path, O_RDONLY)) < 0) return -1;
    n = lseek(fd, 0, SEEK_END);
    if (n < 0 || lseek(fd, 0, SEEK_SET) != 0) { close(fd); return -1; }
    *size = (u32)n;
    return fd;
}
static int f_read(int fd, void *b, int n) { return (int)read(fd, b, (unsigned)n); }
static const char *n_error(void) { return g_err; }

const net_ops *host_net(void) {
    static const net_ops n = {n_listen, n_accept, n_recv, n_send, n_close, n_addr, n_entropy, c_start, c_read, c_wait, c_kill, f_open, f_read, n_close, n_error};
    return &n;
}
