/* NUR fuer die Syntaxpruefung auf dem Pi (tools/sh4check.sh). Kein echter QNX-Header: Werte sind
 * Platzhalter. Echte CIC-Builds benutzen die Header des QNX-6.3-SDK. */
#ifndef QNX_SHIM_DEVCTL_H
#define QNX_SHIM_DEVCTL_H
#ifndef EOK
#define EOK 0
#endif
int devctl(int fd, int dcmd, void *data, unsigned nbytes, int *info);
int setprio(int pid, int prio);
#endif
