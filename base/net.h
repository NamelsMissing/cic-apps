/* net.h: Netzwerk und Befehlsausfuehrung der Plattform. Alles nicht blockierend: die Apps laufen in einem Takt.
 * PC: base/pc/net_pc.c, CIC: base/cic/net_cic.c. host_net() == 0: kein Netzwerk. */
#ifndef NET_H
#define NET_H

#include "cic_types.h"

enum { NET_AGAIN = -1, NET_ERR = -2 };

typedef struct {
    int (*listen)(int port);                     /* Kennung oder -1 */
    int (*accept)(int lfd);                      /* Kennung oder -1 (niemand da) */
    int (*recv)(int fd, void *buf, int n);       /* > 0 Bytes, 0 Ende, NET_AGAIN, NET_ERR */
    int (*send)(int fd, const void *buf, int n); /* >= 0 Bytes, NET_AGAIN, NET_ERR */
    void (*close)(int fd);
    const char *(*addr)(void);                   /* eigene IPv4-Adressen, durch Leerzeichen getrennt */
    void (*entropy)(u8 out[32]);
    /* ein Befehl zur Zeit, stdout und stderr zusammen */
    int (*cmd_start)(const char *cmd);           /* 0 = laeuft */
    int (*cmd_read)(char *buf, int n);           /* > 0 Bytes, 0 Ende der Ausgabe, NET_AGAIN */
    int (*cmd_wait)(int *code);                  /* 1 = beendet (code = Rueckgabewert), 0 = laeuft */
    void (*cmd_kill)(void);                      /* Befehl samt Unterprozessen beenden */
    /* Datei zum Herunterladen: nur normale Dateien */
    int (*file_open)(const char *path, u32 *size); /* Kennung oder -1 */
    int (*file_read)(int fd, void *buf, int n);
    void (*file_close)(int fd);
    const char *(*error)(void);                  /* letzter Fehler fuer das Protokoll */
} net_ops;

const net_ops *host_net(void);

#endif
