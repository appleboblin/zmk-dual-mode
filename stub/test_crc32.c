/* Host test for stub/crc32.c. Run: just test-dual-mode */
#include <stdio.h>
#include <string.h>

#include "crc32.h"

int main(void) {
    int fail = 0;
    /* Standard check value for CRC-32/ISO-HDLC (zlib.crc32) */
    const char *v = "123456789";
    if (dm_crc32((const volatile uint8_t *)v, 9) != 0xCBF43926u) { printf("FAIL check value\n"); fail++; }
    if (dm_crc32((const volatile uint8_t *)v, 0) != 0x00000000u) { printf("FAIL empty\n"); fail++; }
    /* zlib.crc32(bytes(range(256))) == 0x29058C73 */
    unsigned char b[256];
    for (int i = 0; i < 256; i++) b[i] = (unsigned char)i;
    if (dm_crc32(b, 256) != 0x29058C73u) { printf("FAIL 0..255\n"); fail++; }
    if (!fail) printf("crc32: all checks passed\n");
    return fail ? 1 : 0;
}
