/* test_qr.c: QR-Code und SHA-256. Ohne Argument: Pruefungen; mit Text: Module als 0/1-Zeilen (Vergleich, Bild). */
#include "../apps/telefon/termsrv.h"
#include "qr.h"
#include "sha256.h"
#include "testlib.h"

static void hexcheck(const char *in, int n, const char *want) {
    u8 h[32];
    char o[65];
    int i;
    sha256((const u8 *)in, n, h);
    for (i = 0; i < 32; i++) sprintf(o + 2 * i, "%02x", h[i]);
    CHECK_STR(o, want);
}

int main(int argc, char **argv) {
    static u8 m[QR_MAX * QR_MAX];
    static char big[200];
    int n, x, y, i;
    if (argc > 1) {
        n = qr_make(argv[1], m);
        for (y = 0; y < n; y++) { for (x = 0; x < n; x++) putchar('0' + m[y * n + x]); putchar('\n'); }
        return n ? 0 : 1;
    }
    /* NIST-Beispiele, dazu die Grenze 55/56/64 Bytes */
    hexcheck("", 0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    hexcheck("abc", 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    hexcheck("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK_EQ(qr_make("abc", m), 21);
    CHECK_EQ(qr_make("http://169.254.199.99:8480/#0123456789abcdef", m), 29);
    for (i = 0; i < 106; i++) big[i] = 'x';
    CHECK_EQ(qr_make(big, m), 37);
    big[106] = 'x';
    CHECK_EQ(qr_make(big, m), 0);
    CHECK(ts_blocked("cat /dev/FS0") != 0);
    CHECK(ts_blocked("pidin -p HmiMain mem") == 0);
    CHECK(ts_blocked("ls -l /mnt/hbdebug") == 0);
    TEST_DONE();
}
