/* pkg.h: Installationsstand der Apps (ohne Bildschirm, testbar).
 *
 * Quellen:  Stick   CICAPPS/MANIFEST.TXT              stick=<ver>, app=<id>|<ver>
 *           CIC     /mnt/hbdebug/cicapps/INSTALLED.TXT core=<ver>, app=<id>|<ver>
 * Auftrag an das Stick-Skript (das kopiert und prueft): /tmp/cicapps/install.req, je Zeile
 *           core <ver> | install <id> <ver> | update <id> <ver> | uninstall <id> | uninstall-all | restore <1|2>
 * Ergebnis vom Skript: /tmp/cicapps/install.res, je Zeile "OK|ERR <aktion> <id> <text>". */
#ifndef PKG_H
#define PKG_H

#define PKG_MAX 48

enum { PK_STICK_ONLY = 0, PK_INSTALLED, PK_UPDATE, PK_NEWER, PK_INST_ONLY };
enum { PA_NONE = 0, PA_INSTALL, PA_UPDATE, PA_UNINSTALL };

typedef struct {
    char id[24], stick_ver[16], inst_ver[16];
    int status, action;
} pkg_item;

typedef struct {
    pkg_item it[PKG_MAX];
    int n;
    char stick_core[16], inst_core[16]; /* leer = keiner */
    int uninstall_all;
    int core_only; /* Programm aktualisieren, auch wenn keine App-Version neuer ist */
    int restore; /* Backup-Platz 1/2 zurueckspielen, 0 = nein */
} pkg_state;

typedef struct { int ok, err; char first_err[96]; } pkg_result;

/* -1 / 0 / 1 wie strcmp, numerisch je Teil ("0.10.0" > "0.9.3"); leer ist kleiner als alles */
int ver_cmp(const char *a, const char *b);
/* order: Kennungen in Anzeige-Reihenfolge (z. B. alle eingebauten Apps); andere werden hinten angehaengt */
void pkg_load(pkg_state *s, const char *stick_manifest, const char *installed, const char *const *order, int norder);
pkg_item *pkg_find(pkg_state *s, const char *id);
/* naechste moegliche Aktion beim Druecken auf eine Zeile */
void pkg_cycle(pkg_item *it);
/* alle installierbaren/aktualisierbaren markieren */
void pkg_select_all(pkg_state *s);
/* nur installierte Apps mit neuerer Stick-Version markieren (nie neue installieren, nie zurueckstufen).
 * Rueckgabe Anzahl Apps; ist nur das Programm neuer, 0 mit core_only = 1 */
int pkg_select_updates(pkg_state *s);
int pkg_pending(const pkg_state *s);
/* Auftrag erzeugen (mit "core", wenn noetig). Rueckgabe Laenge, 0 = nichts zu tun, -1 = Puffer zu klein */
int pkg_request(const pkg_state *s, char *buf, int n);
void pkg_parse_result(const char *text, pkg_result *r);
/* Ueberblick: "4 installiert · 2 Updates · 17 neu auf dem Stick" */
const char *pkg_summary(const pkg_state *s, char *buf, int n);
const char *pkg_status_text(const pkg_item *it, char *buf, int n);
const char *pkg_action_text(int action);
int pkg_valid_id(const char *id);

#endif
