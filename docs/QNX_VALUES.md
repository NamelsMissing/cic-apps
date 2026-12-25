# QNX values used by the free build

The free build does not use QNX headers. `tools/qnxfree/include/qnx63.h` is our own file with only the numbers and
memory layouts our code needs. This page shows where each value was checked. No QNX source code or header is part of
this repository.

## Sources
- **A – public QNX source mirror:** `github.com/vocho/openqnx`, commit `cc95df3`. The headers identify themselves as
  QNX 6.4.1. They are publicly readable but not free software (QNX licence), so only facts were taken. The values were
  computed by an SH4 compiler with 32-bit file offsets, not copied by hand.
- **B – programs built for QNX 6.3 on the CIC:** `instmenu`, `auxsrc`, `cicaalive` and `CPPlugin.so` from the
  bmw-cic-mmi release 2026.12.19-pr2. Constants and offsets were read from the machine code; no code was taken.
- **C – official QNX 6.3.2 library reference** (qnx.com, `developers/docs/6.3.2/neutrino/lib_ref`).

The CIC runs QNX 6.3.2 and source A is newer, so everything that touches HmiMain was also checked against B.

## Values
| Value | Used as | Checked in |
|---|---|---|
| `O_RDONLY` 0, `O_RDWR` 2 | open | A, B |
| `O_WRONLY\|O_CREAT\|O_TRUNC` | 0x301 | A, B |
| `O_APPEND` | 0x008 | A; also declared in the bmw-cic-mmi plugin source |
| `SEEK_SET` 0, `SEEK_END` 2 | lseek, 32-bit `off_t` | A, B |
| `F_OK` | 0 | A |
| `DCMD_PROC_MAPDEBUG_BASE` | 0x40100803 | A, B |
| `DCMD_PROC_MAPINFO` | 0x40300802 | A, B |
| `procfs_mapinfo` | 48 bytes; vaddr 0, size 8, flags 16 | A, B |
| `procfs_debuginfo` | 16 bytes; vaddr 0, path 8 | A, B |
| `PROT_WRITE`, `PROT_NOCACHE`, `MAP_PHYS` | 0x200, 0x800, 0x10000 | A, B (mask 0x10A00) |
| `struct dirent` | `d_name` at 20 | A, B |
| `CLOCK_MONOTONIC` | 2 | A, B |
| `struct timespec` | 8 bytes; seconds 0, nanoseconds 4 | A, B |
| `struct tm` | 44 bytes, field order | A, C |
| `SIGHUP` 1, `SIGINT` 2, `SIGTERM` 15 | signal | A, B |
| `SIGPIPE` 13, `SIG_IGN` 1 | signal | A, B |
| `SCHED_RR` 2, `struct sched_param` 40 bytes | thread priority | A, B |
| `PTHREAD_MUTEX_INITIALIZER` | 0x80000000, 0xffffffff | A, B |
| `errno` | `__get_errno_ptr()` | A, B |
| `setprio`, `localtime_r` | exist in libc | C |
| `pipe`, `spawn`, `waitpid`, `kill`, `dlopen`, `dlsym` | exist in libc | B |
| `struct inheritance` | flags 0, pgroup 4, sigmask 8, sigdefault 16 | A; ours is larger than A's 88 bytes, rest zero |
| `SPAWN_SETGROUP` 1, `SPAWN_SETSIGDEF` 4 | spawn; pgroup 0 = own group | A, C |
| `spawn` with `envp` 0 | child gets the parent's environment | C |
| exit status | low byte 0 = exited, next byte = code | A |
| `WNOHANG` 0x40, `SIGKILL` 9, `O_NONBLOCK` 0x80, `F_GETFL`/`F_SETFL` 3/4, `FD_CLOEXEC` 1 | fcntl, waitpid | A |
| `EAGAIN` 11, `EINTR` 4, `RTLD_NOW` 2 | | A |
| socket address | BSD form: length byte, family byte | C (`sockaddr_in6`, `sockaddr_un`); IPv4 form assumed equal |
| `AF_INET` 2, `SOCK_STREAM` 1, `SOL_SOCKET` 0xffff, `SO_REUSEADDR` 4 | sockets | **assumed** (BSD values), to be confirmed in the car |
| `libsocket.so.2` | library name on the CIC | **assumed**; loaded only when Phone Terminal starts |
| all other libc functions | exist in libc | imported by programs in B |

## Pitfalls
- Debian's GCC predefines `_FILE_OFFSET_BITS=64` and `_TIME_BITS=64`. With Linux headers it would silently use 64-bit
  offsets and times. The build removes both and blocks Linux headers (`-nostdinc`).
- GCC for SH4 aligns 64-bit values to 4 bytes, the QNX layout to 8. `qnx63.h` sets this explicitly.
- `qnx63.h` checks every layout at compile time; the build script rejects any imported function that is not listed in
  `tools/qnxfree/stubs.txt`.

These checks show that the values are right. They do not show that the finished program runs in the car.
