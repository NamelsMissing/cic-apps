/* net_pc.c: net_ops am PC (Linux): echte Sockets, Befehle ueber /bin/sh. Nur fuer Tests und base/pc/term_pc.c. */
#include "../net.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int g_pid, g_rd = -1;

static int nonblock(int fd) { return fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK) | fcntl(fd, F_SETFD, FD_CLOEXEC); }

static int n_listen(int port) {
    struct sockaddr_in a;
    int fd = socket(AF_INET, SOCK_STREAM, 0), on = 1;
    if (fd < 0) return -1;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((u16)port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    if (bind(fd, (struct sockaddr *)&a, sizeof a) || listen(fd, 4) || nonblock(fd)) { close(fd); return -1; }
    return fd;
}

static int n_accept(int l) {
    int fd = accept(l, 0, 0);
    if (fd >= 0) nonblock(fd);
    return fd;
}

static int res(int r) { return r >= 0 ? r : errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? NET_AGAIN : NET_ERR; }
static int n_recv(int fd, void *b, int n) { return res((int)recv(fd, b, (size_t)n, 0)); }
static int n_send(int fd, const void *b, int n) { return res((int)send(fd, b, (size_t)n, MSG_NOSIGNAL)); }
static void n_close(int fd) { close(fd); }
static const char *n_addr(void) { return "127.0.0.1"; }

static void n_entropy(u8 out[32]) {
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0 || read(fd, out, 32) != 32) _exit(9);
    close(fd);
}

static int c_start(const char *cmd) {
    int p[2];
    if (pipe(p)) return -1;
    g_pid = fork();
    if (g_pid < 0) { close(p[0]); close(p[1]); return -1; }
    if (g_pid == 0) {
        int nul = open("/dev/null", O_RDONLY);
        setpgid(0, 0);
        dup2(nul, 0); dup2(p[1], 1); dup2(p[1], 2);
        close(p[0]); close(p[1]); close(nul);
        execl("/bin/sh", "sh", "-c", cmd, (char *)0);
        _exit(127);
    }
    setpgid(g_pid, g_pid);
    close(p[1]);
    nonblock(p[0]);
    g_rd = p[0];
    return 0;
}

static int c_read(char *b, int n) {
    int r;
    if (g_rd < 0) return 0;
    r = res((int)read(g_rd, b, (size_t)n));
    return r == NET_ERR ? 0 : r;
}

static void c_done(void) { if (g_rd >= 0) close(g_rd); g_rd = -1; g_pid = 0; }

static int g_reaped, g_code;
static int c_wait(int *code) {
    int st;
    if (g_pid && waitpid(g_pid, &st, WNOHANG) == g_pid) { g_pid = 0; g_reaped = 1; g_code = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st); }
    if (!g_reaped) return 0;
    g_reaped = 0;
    *code = g_code;
    return 1;
}

static void c_kill(void) {
    int st;
    if (g_pid > 0) { kill(-g_pid, SIGKILL); waitpid(g_pid, &st, 0); }
    g_reaped = 0;
    c_done();
}

static int c_start_clean(const char *cmd) { c_done(); g_reaped = 0; return c_start(cmd); }

static int f_open(const char *path, u32 *size) {
    struct stat st;
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_NOFOLLOW);
    if (fd < 0) return -1;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode)) { close(fd); return -1; }
    *size = (u32)st.st_size;
    return fd;
}
static int f_read(int fd, void *b, int n) { return (int)read(fd, b, (size_t)n); }
static const char *n_error(void) { return strerror(errno); }

const net_ops g_net_pc = {n_listen, n_accept, n_recv, n_send, n_close, n_addr, n_entropy, c_start_clean, c_read, c_wait, c_kill, f_open, f_read, n_close, n_error};
