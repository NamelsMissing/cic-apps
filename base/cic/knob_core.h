/* knob_core.h: iDrive-Drehknopf aus HmiMains Speicher LESEN (Weg A). Plattformunabhaengig und testbar:
 * der Speicherzugriff kommt ueber einen Rueckruf (auf dem CIC: /proc/<pid>/as).
 *
 * Eigene Umsetzung nach den Erkenntnissen in WISSEN_CIC.md Abschn. 4 (Quelle: bmw-cic-mmi, nur Wissen,
 * kein Code uebernommen):
 *  - Symbole in HmiMains .dynsym: Vtables der Reglerobjekte (CMainMenuCCSController bzw.
 *    CMainMenuECController) und ihrer Proxy-Mitglieder; die Versaetze stehen im Code der Handler.
 *  - Es wird NICHTS geschrieben. Ohne Stummschalten reagiert HmiMain hinter unserer Ebene mit.
 *  - Jede Annahme wird geprueft (ELF, Symbole, beide Handler muessen uebereinstimmen, Vtables der
 *    gefundenen Objekte). Passt etwas nicht: Fehlercode, kein Raten. */
#ifndef KNOB_CORE_H
#define KNOB_CORE_H

typedef unsigned int kc_u32;

typedef struct {
    void *ctx;
    int (*read)(void *ctx, kc_u32 addr, void *buf, kc_u32 n); /* gelesene Bytes, < 0 Fehler */
} kc_mem;

enum { KC_OK = 0, KC_E_READ = -1, KC_E_ELF = -2, KC_E_SYM = -3, KC_E_CODE = -4, KC_E_NONE = -5 };
enum { KC_CCS = 0, KC_EC = 1 };

typedef struct { kc_u32 hash, sym, str, strsz, nbucket, nchain; } kc_elf;

typedef struct {
    int ok;
    kc_u32 vt_obj, vt_turn, vt_push; /* Vtable-Zeiger wie im Objekt (Symbol + 8) */
    kc_u32 off_gate, off_proxy;      /* im Reglerobjekt */
    kc_u32 off_turn, off_push;       /* Mitglieder im Proxy */
} kc_kind;

typedef struct { kc_kind k[2]; } kc_layout;

typedef struct {
    int kind;
    kc_u32 obj, proxy, from, to;
    int received; /* CCS: Position stammt aus einer Botschaft */
    int pos, push, tilt;
    kc_u32 raw_turn[6], raw_push[7];
} kc_ctrl;

#define KC_MAX 8
#define KC_GROUP_KNOB 0x1e

const char *kc_err(int rc);
int kc_elf_open(const kc_mem *m, kc_u32 base, kc_elf *e);
int kc_elf_sym(const kc_mem *m, const kc_elf *e, const char *name, kc_u32 *addr);
/* Handler-Code auswerten (code = Bytes ab Funktionsanfang) */
int kc_ccs_code(const unsigned char *code, int n, kc_u32 *proxy, kc_u32 *member, kc_u32 *gate);
int kc_ec_code(const unsigned char *code, int n, kc_u32 *gate);
/* Layout aus HmiMain lesen; *what nennt bei Fehlern den Schritt. Eine Art darf fehlen (ok = 0). */
int kc_layout_find(const kc_mem *m, kc_u32 base, kc_layout *l, const char **what);
/* Bereich [addr, addr+len) (in buf schon gelesen) nach Reglerobjekten durchsuchen */
int kc_scan(const kc_mem *m, const kc_layout *l, kc_u32 addr, const unsigned char *buf, kc_u32 len,
            kc_ctrl *out, int *n, int max);
/* Werte eines Reglers neu lesen: pos, push */
int kc_read(const kc_mem *m, const kc_layout *l, kc_ctrl *c);

/* Symbolnamen (auch fuer Tests) */
#define KC_SYM_CCS_OBJ "_ZTV22CMainMenuCCSController"
#define KC_SYM_CCS_TURN "_ZTVN24CPxyCentralControlSystem17CccsRotaryEncoderE"
#define KC_SYM_CCS_PUSH "_ZTVN24CPxyCentralControlSystem14CccsPushButtonE"
#define KC_SYM_CCS_ON_TURN "_ZN22CMainMenuCCSController18onCCSRotaryEncoderEP17CSvcFunctionProxy"
#define KC_SYM_CCS_ON_PUSH "_ZN22CMainMenuCCSController15onCCSPushButtonEP17CSvcFunctionProxy"
#define KC_SYM_EC_OBJ "_ZTV21CMainMenuECController"
#define KC_SYM_EC_CURSOR "_ZTVN21CPxyControlElementsEC18CErgoCmd1CursorAbsE"
#define KC_SYM_EC_PUSH "_ZTVN21CPxyControlElementsEC13CErgoCmd1PushE"
#define KC_SYM_EC_ON_PUSH "_ZN21CMainMenuECController19onErgoCommanderPushEP17CSvcFunctionProxy"
#define KC_SYM_EC_ON_SLOPE "_ZN21CMainMenuECController20onErgoCommanderSlopeEP17CSvcFunctionProxy"

#endif
