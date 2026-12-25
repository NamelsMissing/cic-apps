/* qnx63.h: eigene Deklarationen fuer den freien CIC-Bau (QNX 6.3.2, SH4 little-endian). KEIN QNX-Header:
 * nur Namen, Zahlenwerte und Speicherlayouts, die unser Code braucht. Nachweis je Wert: docs/QNX_VALUES.md.
 * Nie mit Linux-Headern mischen: Debians GCC setzt dort 64-Bit-off_t/time_t voraus, das CIC nutzt 32 Bit. */
#ifndef CICAPPS_QNX63_H
#define CICAPPS_QNX63_H
#include <stdarg.h>
#include <stddef.h>

typedef int ssize_t;
typedef long off_t;
typedef unsigned int time_t;
typedef int pid_t;
typedef unsigned int mode_t;
typedef int clockid_t;

/* Dateien */
#define O_RDONLY 0x0000
#define O_WRONLY 0x0001
#define O_RDWR   0x0002
#define O_APPEND 0x0008
#define O_CREAT  0x0100
#define O_TRUNC  0x0200
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define F_OK 0
int open(const char *path, int flags, ...);
int close(int fd);
ssize_t read(int fd, void *buf, size_t n);
ssize_t write(int fd, const void *buf, size_t n);
off_t lseek(int fd, off_t off, int whence);
int unlink(const char *path);
int rename(const char *from, const char *to);
int access(const char *path, int mode);

/* Verzeichnisse */
typedef struct cic_dir DIR;
struct dirent {
    unsigned ino_lo, ino_hi;
    unsigned off_lo, off_hi;
    short d_reclen, d_namelen;
    char d_name[1];
};
DIR *opendir(const char *path);
struct dirent *readdir(DIR *d);
int closedir(DIR *d);

/* Fehler */
#define EOK 0
int *__get_errno_ptr(void);
#define errno (*__get_errno_ptr())

/* Speicher und Zeichenketten */
void *malloc(size_t n);
void free(void *p);
int atoi(const char *s);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
char *strrchr(const char *s, int c);

/* Zeit */
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 2
struct timespec { time_t tv_sec; long tv_nsec; };
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; const char *tm_zone; };
int clock_gettime(clockid_t id, struct timespec *t);
time_t time(time_t *t);
struct tm *localtime_r(const time_t *t, struct tm *out);
int usleep(unsigned us);

/* Prozess, Signale, Threads */
#define SIGHUP 1
#define SIGINT 2
#define SIGPIPE 13
#define SIGTERM 15
#define SIG_IGN ((void (*)(int))1)
typedef int sig_atomic_t;
void (*signal(int sig, void (*fn)(int)))(int);
pid_t getpid(void);
int setprio(pid_t pid, int prio);
#define SCHED_RR 2
struct sched_param { int sched_priority; int cic_rest[9]; }; /* zusammen 40 Bytes */
typedef int pthread_t;
typedef struct { int count; unsigned owner; } pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER { (int)0x80000000u, 0xffffffffu }
int pthread_create(pthread_t *t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_join(pthread_t t, void **ret);
pthread_t pthread_self(void);
int pthread_setschedparam(pthread_t t, int policy, const struct sched_param *p);
int pthread_mutex_lock(pthread_mutex_t *m);
int pthread_mutex_unlock(pthread_mutex_t *m);

/* Befehle ausfuehren (Telefon-Terminal) */
#define SIGKILL 9
#define WNOHANG 0x0040
#define SPAWN_SETGROUP 0x0001  /* mit pgroup 0: eigene Prozessgruppe */
#define SPAWN_SETSIGDEF 0x0004
struct inheritance { unsigned flags; pid_t pgroup; unsigned sigmask[2], sigdefault[2]; int cic_rest[26]; }; /* 88 Bytes in 6.4.1, hier groesser */
pid_t spawn(const char *path, int fd_count, const int *fd_map, const struct inheritance *inh, char *const *argv, char *const *envp);
pid_t waitpid(pid_t pid, int *status, int options);
int kill(pid_t pid, int sig);
int pipe(int fd[2]);
#define F_GETFL 3
#define F_SETFL 4
#define F_SETFD 2
#define FD_CLOEXEC 1
#define O_NONBLOCK 0x0080
int fcntl(int fd, int cmd, ...);
#define EINTR 4
#define EAGAIN 11
#define RTLD_NOW 0x0002
void *dlopen(const char *path, int mode);
void *dlsym(void *h, const char *name);

/* /proc/<pid>/as */
#define PROT_WRITE   0x00000200
#define PROT_NOCACHE 0x00000800
#define MAP_PHYS     0x00010000
#define DCMD_PROC_MAPINFO       0x40300802
#define DCMD_PROC_MAPDEBUG_BASE 0x40100803
typedef unsigned long long cic_u64 __attribute__((aligned(8))); /* GCC richtet auf SH4 nur auf 4 aus, QNX auf 8 */
typedef struct { cic_u64 vaddr, size; unsigned flags, dev; cic_u64 offset, ino, reserved; } procfs_mapinfo;
typedef struct { cic_u64 vaddr; char path[1]; } procfs_debuginfo;
int devctl(int fd, int cmd, void *data, size_t n, int *info);

/* Layout beim Uebersetzen pruefen: passt etwas nicht, bricht der Bau ab */
#define CIC_CHECK(name, cond) typedef char cic_check_##name[(cond) ? 1 : -1]
CIC_CHECK(off_t, sizeof(off_t) == 4);
CIC_CHECK(time_t, sizeof(time_t) == 4);
CIC_CHECK(dirent, offsetof(struct dirent, d_name) == 20);
CIC_CHECK(timespec, sizeof(struct timespec) == 8 && offsetof(struct timespec, tv_nsec) == 4);
CIC_CHECK(tm, sizeof(struct tm) == 44);
CIC_CHECK(sched_param, sizeof(struct sched_param) == 40);
CIC_CHECK(inheritance, offsetof(struct inheritance, pgroup) == 4 && offsetof(struct inheritance, sigdefault) == 16);
CIC_CHECK(mutex, sizeof(pthread_mutex_t) == 8);
CIC_CHECK(mapinfo, sizeof(procfs_mapinfo) == 48 && offsetof(procfs_mapinfo, flags) == 16);
CIC_CHECK(debuginfo, sizeof(procfs_debuginfo) == 16 && offsetof(procfs_debuginfo, path) == 8);
#endif
