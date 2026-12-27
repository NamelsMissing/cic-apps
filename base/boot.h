/* boot.h: Ablauf beim Einstecken - alles sichtbar auf dem Status-Bildschirm:
 *   pruefen (Oberflaeche, Software, Drehknopf, Festplatte) -> Backup -> "Alles bereit" -> Menue
 *   App-Stick mit neueren Versionen installierter Apps: nach dem Backup erst die Updates (BOOT_UPDATE), dann Menue
 *   passt etwas nicht: Meldung mit "Beenden". Ist der Drehknopf nicht lesbar, schliesst Stick abziehen oder die Zeit.
 * Die Plattform liefert die Pruefungen und den Bildschirm; so laeuft derselbe Ablauf in den Tests. */
#ifndef BOOT_H
#define BOOT_H

#include "input.h"
#include "status.h"

enum { BOOT_OK = 0, BOOT_HMI = 3, BOOT_LAYOUT = 4, BOOT_BACKUP = 6, BOOT_STOP = 7, BOOT_UPDATE = 20 }; /* = Rueckgabe des Programms */
#define BOOT_CLOSE_S 60 /* Meldung schliesst spaetestens nach so vielen Sekunden */

typedef struct {
    /* 0 = passt; note (n Bytes) wird angezeigt, err ist der technische Grund fuers Protokoll */
    int (*hmi)(char *note, int n);
    int (*layout)(char *note, int n);
    int (*knob)(char *note, int n);      /* danach liefert event() Eingaben */
    int (*data)(char *note, int n);      /* Fahrzeugdaten gefunden? != 0 = Hinweis, kein Abbruch; darf 0 sein */
    int (*apps)(char *note, int n);      /* Ueberblick installiert/Updates/neu; != 0 = Hinweis, kein Abbruch */
    int (*updates)(char *note, int n);   /* 1 = Update-Auftrag geschrieben, 0 = nichts zu tun, -1 = Fehler; darf 0 sein */
    void (*checked)(int ok, const char *code, const char *why); /* Ergebnis merken: COMPAT.TXT und Freigabe */
    void (*present)(const st_view *v);
    int (*event)(ev *e);                 /* 1 = Ereignis geliefert */
    int (*stick)(void);                  /* 0 = Stick entfernt */
    int (*quit)(void);                   /* 1 = Programm soll enden (Signal) */
    void (*wait)(int ms);
    u32 (*ms)(void);
    const char *ca, *backup_dir;         /* backup.h */
    int free_kb, need_kb;                /* freie Festplatte, -1 = unbekannt */
    int must_backup;                     /* 1 = ohne Backup kein Menue (App-Stick), 0 = nur Warnung (Start-Stick) */
    int quick;                           /* 1 = Rueckkehr nach Installation/App: ohne Wartezeiten und Backup */
} boot_ops;

int boot_run(const boot_ops *o, st_view *v);
/* nur das Backup (direkt vor einer Installation) */
int boot_backup(const boot_ops *o, st_view *v);

#endif
