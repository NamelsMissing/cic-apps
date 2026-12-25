/* NUR fuer die Syntaxpruefung auf dem Pi (tools/sh4check.sh). Platzhalter, nicht die echte QNX-Struktur. */
#ifndef QNX_SHIM_PROCFS_H
#define QNX_SHIM_PROCFS_H
typedef struct { unsigned long long vaddr; char path[1]; } procfs_debuginfo;
typedef struct { unsigned long long vaddr, size; unsigned flags, dev; unsigned long long offset, ino; } procfs_mapinfo;
#define DCMD_PROC_MAPDEBUG_BASE 1
#define DCMD_PROC_MAPINFO 2
#ifndef PROT_NOCACHE
#define PROT_NOCACHE 0x800
#endif
#ifndef MAP_PHYS
#define MAP_PHYS 0x10000
#endif
#endif
