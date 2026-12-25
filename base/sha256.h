/* sha256.h: SHA-256 (FIPS 180-4), eigene Umsetzung. */
#ifndef SHA256_H
#define SHA256_H

#include "cic_types.h"

void sha256(const u8 *data, int len, u8 out[32]);

#endif
